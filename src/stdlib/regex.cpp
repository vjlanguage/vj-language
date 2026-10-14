/**
 * @file regex.cpp
 * @brief Regular expression library implementation
 *
 * Default backend: self-implemented NFA engine (supports all platforms).
 * When VJ_USE_RE2 is defined, the public vj_regex_* API is provided by
 * regex_re2.cpp instead; this file only provides the stdlib binding
 * helpers (vj_stdlib_regex_*) which call the public API.
 *
 * NFA backend supports:
 * - Literals, character classes, predefined classes (\d \w \s …)
 * - Quantifiers: * + ? {n} {n,m}
 * - Anchors: ^ $
 * - Alternation: |
 * - Groups: ()
 * - Dot: .
 */

#include "../utils/vj_alloc.hpp"
#include "../runtime/vj_regex_engine_alias.hpp"
#include "vj/regex.hpp"
#include "vj/regex_stdlib_impl.hpp"

#include <cstdlib>
#include <cstdint>

#include <cstring>
#include <cctype>

#if !defined(VJ_USE_RE2) && (!defined(VJ_NATIVE_REGEX_ABI) || defined(VJ_NATIVE_REGEX_ENGINE_ONLY))
#define vj_regex_compile vj_regex_compile_impl
#define vj_regex_free vj_regex_free_impl
#define vj_regex_error vj_regex_error_impl
#define vj_regex_test vj_regex_test_impl
#define vj_regex_match vj_regex_match_impl
#define vj_regex_find_all vj_regex_find_all_impl
#define vj_regex_replace vj_regex_replace_impl
#define vj_regex_replace_all vj_regex_replace_all_impl
#define vj_regex_split vj_regex_split_impl

namespace vj::stdlib {
/* ================================================================
 * NFA engine — compiled only when re2 backend is NOT selected
 * ================================================================ */
// ============================================================================
// NFA State Types
// ============================================================================

enum class StateType : uint8_t {
    STATE_LITERAL,        // Match single character
    STATE_DOT,            // Match any character
    STATE_CLASS,          // Character class [abc]
    STATE_NCLASS,         // Negated class [^abc]
    STATE_DIGIT,          // \d
    STATE_NON_DIGIT,      // \D
    STATE_WORD,           // \w
    STATE_NON_WORD,       // \W
    STATE_SPACE,          // \s
    STATE_NON_SPACE,      // \S
    STATE_START,          // ^ anchor
    STATE_END,            // $ anchor
    STATE_SPLIT,          // Epsilon split (for | and quantifiers)
    STATE_MATCH,          // Final match state
};

using enum StateType;

struct State {
    StateType type;
    char literal = 0;              // For STATE_LITERAL
    struct {
        char chars[128];           // Bitmap for character class
    } char_class{};
    struct State* next;            // Next state
    struct State* alt;             // Alternative (for split)
    int visited;                   // For traversal
};

// Patch list - explicitly owns links to State* slots that need patching.
// The old implementation overlaid a State** with a linked-list node union;
// keeping the target slot explicit makes the parser C++-safe without changing
// the NFA's fragment semantics.
struct PatchList {
    State** target = nullptr;
    PatchList* next = nullptr;
};

struct Fragment {
    State* start;
    PatchList* out;      // List of dangling pointers to patch
};

// ============================================================================
// Compiled Regex Internal Structure
// ============================================================================

struct CompiledRegex {
    State* start;
    int state_count;
    State** states;
};

#if !defined(VJ_NATIVE_REGEX_ABI) && !defined(VJ_NATIVE_REGEX_ENGINE_ONLY)
static VjArray* list_to_array_and_free(VjList* list);
#endif

// ============================================================================
// State Allocation
// ============================================================================

static State* state_new(StateType type) {
    State* s = static_cast<State*>(vj_heap_calloc(1, sizeof(State)));
    if (s) {
        s->type = type;
    }
    return s;
}

// ============================================================================
// Patch List Operations
// ============================================================================

static PatchList* list1(State** outp) {
    PatchList* l = static_cast<PatchList*>(vj_heap_alloc(sizeof(PatchList)));
    if (!l) return nullptr;
    *l = PatchList{outp, nullptr};
    return l;
}

static PatchList* append(PatchList* l1, PatchList* l2) {
    if (!l1) return l2;
    if (!l2) return l1;

    PatchList* p = l1;
    while (p->next) {
        p = p->next;
    }
    p->next = l2;
    return l1;
}

static void patch(PatchList* l, State* s) {
    while (l) {
        PatchList* next = l->next;
        if (l->target) {
            *l->target = s;
        }
        vj_heap_free(l);
        l = next;
    }
}

// ============================================================================
// Character Class Helpers
// ============================================================================

static bool is_word_char(char c) {
    return (isalnum((unsigned char)c) != 0) || c == '_';
}

static bool is_space_char(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

static bool char_in_class(const State* s, char c, bool ignore_case) {
    char test = c;
    if (ignore_case) test = (char)tolower((unsigned char)c);
    return s->char_class.chars[(unsigned char)test] != 0;
}

// ============================================================================
// State Matching
// ============================================================================

static bool state_matches_char(const State* s, char c, bool ignore_case, bool dotall) {
    switch (s->type) {
        case STATE_LITERAL:
            if (ignore_case) {
                return tolower((unsigned char)s->literal) == tolower((unsigned char)c);
            }
            return s->literal == c;

        case STATE_DOT:
            return dotall || c != '\n';

        case STATE_CLASS:
            return char_in_class(s, c, ignore_case);

        case STATE_NCLASS:
            return !char_in_class(s, c, ignore_case);

        case STATE_DIGIT:
            return isdigit((unsigned char)c) != 0;

        case STATE_NON_DIGIT:
            return isdigit((unsigned char)c) == 0;

        case STATE_WORD:
            return is_word_char(c);

        case STATE_NON_WORD:
            return !is_word_char(c);

        case STATE_SPACE:
            return is_space_char(c);

        case STATE_NON_SPACE:
            return !is_space_char(c);

        default:
            return false;
    }
}

// ============================================================================
// NFA Simulation (Thompson's algorithm)
// ============================================================================

struct StateList {
    State** states;
    int count;
    int capacity;
};

static StateList* state_list_new(int cap) {
    StateList* list = static_cast<StateList*>(vj_heap_alloc(sizeof(StateList)));
    if (!list) return nullptr;
    list->states = static_cast<decltype(list->states)>(vj_heap_alloc(sizeof(State*) * cap));
    list->count = 0;
    list->capacity = cap;
    return list;
}

static void state_list_free(StateList* list) {
    if (list) {
        vj_heap_free(reinterpret_cast<void*>(list->states));
        vj_heap_free(list);
    }
}

static void state_list_clear(StateList* list) {
    list->count = 0;
}

static void add_state(StateList* list, State* s, int* generation) {
    if (!s || s->visited == *generation) return;
    s->visited = *generation;

    // Handle epsilon transitions
    if (s->type == STATE_SPLIT) {
        add_state(list, s->next, generation);
        add_state(list, s->alt, generation);
        return;
    }

    // Add to list
    if (list->count < list->capacity) {
        list->states[list->count++] = s;
    }
}

static bool nfa_match(CompiledRegex* compiled, const char* str, size_t len,
                      uint32_t flags, size_t* match_len) {
    if (!compiled || !compiled->start) return false;

    bool const ignore_case = (flags & VJ_REGEX_IGNORE_CASE) != 0;
    bool const dotall = (flags & VJ_REGEX_DOTALL) != 0;

    int const max_states = compiled->state_count + 10;
    StateList* current = state_list_new(max_states);
    StateList* next = state_list_new(max_states);
    if (!current || !next) {
        state_list_free(current);
        state_list_free(next);
        return false;
    }

    static int generation = 0;
    generation++;

    add_state(current, compiled->start, &generation);

    size_t i;
    size_t last_match = 0;
    bool matched = false;

    for (i = 0; i <= len; i++) {
        char const c = (i < len) ? str[i] : '\0';

        // Check for match state
        for (int j = 0; j < current->count; j++) {
            if (current->states[j]->type == STATE_MATCH) {
                matched = true;
                last_match = i;
            }
        }

        if (i == len) break;

        generation++;
        state_list_clear(next);

        for (int j = 0; j < current->count; j++) {
            State const* s = current->states[j];

            // Handle anchors
            if (s->type == STATE_START) {
                bool at_start = (i == 0);
                if (flags & VJ_REGEX_MULTILINE) {
                    at_start = at_start || (i > 0 && str[i-1] == '\n');
                }
                if (at_start) {
                    add_state(next, s->next, &generation);
                }
                continue;
            }

            if (s->type == STATE_END) {
                bool at_end = (c == '\0');
                if (flags & VJ_REGEX_MULTILINE) {
                    at_end = at_end || c == '\n';
                }
                if (at_end) {
                    add_state(next, s->next, &generation);
                }
                continue;
            }

            // Match character
            if (state_matches_char(s, c, ignore_case, dotall)) {
                add_state(next, s->next, &generation);
            }
        }

        // Swap lists
        StateList* tmp = current;
        current = next;
        next = tmp;

        if (current->count == 0) break;
    }

    // Final check for match state
    for (int j = 0; j < current->count; j++) {
        if (current->states[j]->type == STATE_MATCH) {
            matched = true;
            last_match = i;
        }
    }

    state_list_free(current);
    state_list_free(next);

    if (matched && match_len) {
        *match_len = last_match;
    }

    return matched;
}

// ============================================================================
// Regex Compilation (Simple Recursive Descent)
// ============================================================================

struct Parser {
    const char* pattern;
    size_t pos;
    size_t len;
    char* error;
    State** all_states;
    int state_count;
    int state_capacity;
};

static void parser_add_state(Parser* p, State* s) {
    if (p->state_count >= p->state_capacity) {
        p->state_capacity *= 2;
        p->all_states = static_cast<decltype(p->all_states)>(vj_heap_realloc(
            reinterpret_cast<void*>(p->all_states), sizeof(State*) * p->state_capacity));
    }
    if (p->all_states) {
        p->all_states[p->state_count++] = s;
    }
}

static Fragment parse_regex(Parser* p);

static char parser_peek(Parser* p) {
    return p->pos < p->len ? p->pattern[p->pos] : '\0';
}

static char parser_advance(Parser* p) {
    return p->pos < p->len ? p->pattern[p->pos++] : '\0';
}

static Fragment fragment_single(Parser* p, StateType type) {
    State* s = state_new(type);
    if (!s) return Fragment{nullptr, nullptr};
    parser_add_state(p, s);
    Fragment f;
    f.start = s;
    f.out = list1(&s->next);
    return f;
}

static Fragment fragment_literal(Parser* p, char c) {
    State* s = state_new(STATE_LITERAL);
    if (!s) return Fragment{nullptr, nullptr};
    s->literal = c;
    parser_add_state(p, s);
    Fragment f;
    f.start = s;
    f.out = list1(&s->next);
    return f;
}

static Fragment parse_char_class(Parser* p) {
    bool negated = false;
    if (parser_peek(p) == '^') {
        negated = true;
        parser_advance(p);
    }

    State* s = state_new(negated ? STATE_NCLASS : STATE_CLASS);
    if (!s) return Fragment{nullptr, nullptr};
    parser_add_state(p, s);
    memset(s->char_class.chars, 0, sizeof(s->char_class.chars));

    while (parser_peek(p) != ']' && parser_peek(p) != '\0') {
        char const c = parser_advance(p);

        // Handle ranges like a-z
        if (parser_peek(p) == '-' && p->pos + 1 < p->len && p->pattern[p->pos + 1] != ']') {
            parser_advance(p); // consume '-'
            char const end = parser_advance(p);
            for (char i = c; i <= end; i++) {
                s->char_class.chars[(unsigned char)i] = 1;
            }
        } else if (c == '\\') {
            // Handle escape in class
            char const escaped = parser_advance(p);
            switch (escaped) {
                case 'd':
                    for (char i = '0'; i <= '9'; i++) s->char_class.chars[(unsigned char)i] = 1;
                    break;
                case 'w':
                    for (char i = 'a'; i <= 'z'; i++) s->char_class.chars[(unsigned char)i] = 1;
                    for (char i = 'A'; i <= 'Z'; i++) s->char_class.chars[(unsigned char)i] = 1;
                    for (char i = '0'; i <= '9'; i++) s->char_class.chars[(unsigned char)i] = 1;
                    s->char_class.chars[(unsigned char)'_'] = 1;
                    break;
                case 's':
                    s->char_class.chars[(unsigned char)' '] = 1;
                    s->char_class.chars[(unsigned char)'\t'] = 1;
                    s->char_class.chars[(unsigned char)'\n'] = 1;
                    s->char_class.chars[(unsigned char)'\r'] = 1;
                    break;
                default:
                    s->char_class.chars[(unsigned char)escaped] = 1;
                    break;
            }
        } else {
            s->char_class.chars[(unsigned char)c] = 1;
        }
    }

    if (parser_peek(p) == ']') {
        parser_advance(p);
    }

    Fragment f;
    f.start = s;
    f.out = list1(&s->next);
    return f;
}

static Fragment parse_escape(Parser* p) {
    char const c = parser_advance(p);
    switch (c) {
        case 'd': return fragment_single(p, STATE_DIGIT);
        case 'D': return fragment_single(p, STATE_NON_DIGIT);
        case 'w': return fragment_single(p, STATE_WORD);
        case 'W': return fragment_single(p, STATE_NON_WORD);
        case 's': return fragment_single(p, STATE_SPACE);
        case 'S': return fragment_single(p, STATE_NON_SPACE);
        case 'n': return fragment_literal(p, '\n');
        case 'r': return fragment_literal(p, '\r');
        case 't': return fragment_literal(p, '\t');
        default:  return fragment_literal(p, c);
    }
}

static Fragment parse_atom(Parser* p) {
    char const c = parser_peek(p);

    if (c == '\\') {
        parser_advance(p);
        return parse_escape(p);
    }

    if (c == '.') {
        parser_advance(p);
        return fragment_single(p, STATE_DOT);
    }

    if (c == '^') {
        parser_advance(p);
        return fragment_single(p, STATE_START);
    }

    if (c == '$') {
        parser_advance(p);
        return fragment_single(p, STATE_END);
    }

    if (c == '[') {
        parser_advance(p);
        return parse_char_class(p);
    }

    if (c == '(') {
        parser_advance(p);
        Fragment f = parse_regex(p);
        if (parser_peek(p) == ')') {
            parser_advance(p);
        }
        return f;
    }

    // Regular character
    parser_advance(p);
    return fragment_literal(p, c);
}

static Fragment parse_quantified(Parser* p) {
    Fragment atom = parse_atom(p);

    char const c = parser_peek(p);

    if (c == '*') {
        parser_advance(p);
        // a* = split(->a, ->out) where a loops back to split
        State* split = state_new(STATE_SPLIT);
        parser_add_state(p, split);
        split->next = atom.start;  // Try matching a
        patch(atom.out, split);    // a loops back to split

        Fragment f;
        f.start = split;
        f.out = list1(&split->alt);  // Output is the skip path
        return f;
    }

    if (c == '+') {
        parser_advance(p);
        // a+ = a -> split(->a, ->out)
        State* split = state_new(STATE_SPLIT);
        parser_add_state(p, split);
        split->next = atom.start;  // Loop back to a
        patch(atom.out, split);    // a goes to split

        Fragment f;
        f.start = atom.start;      // Must match at least once
        f.out = list1(&split->alt); // Output is the exit path
        return f;
    }

    if (c == '?') {
        parser_advance(p);
        // a? = split(->a, ->out), both paths merge
        State* split = state_new(STATE_SPLIT);
        parser_add_state(p, split);
        split->next = atom.start;  // Try matching a

        Fragment f;
        f.start = split;
        f.out = append(atom.out, list1(&split->alt));  // Both exits
        return f;
    }

    return atom;
}

static Fragment parse_concat(Parser* p) {
    Fragment result;
    result.start = nullptr;
    result.out = nullptr;

    while (parser_peek(p) != '\0' && parser_peek(p) != '|' && parser_peek(p) != ')') {
        Fragment const f = parse_quantified(p);

        if (result.start == nullptr) {
            result = f;
        } else {
            // Concatenate: patch result's outputs to f's start
            patch(result.out, f.start);
            result.out = f.out;
        }
    }

    if (result.start == nullptr) {
        // Empty, create epsilon transition
        State* s = state_new(STATE_SPLIT);
        parser_add_state(p, s);
        s->next = nullptr;
        s->alt = nullptr;
        result.start = s;
        result.out = list1(&s->next);
    }

    return result;
}

static Fragment parse_regex(Parser* p) {
    Fragment left = parse_concat(p);

    while (parser_peek(p) == '|') {
        parser_advance(p);
        Fragment const right = parse_concat(p);

        // Alternation: split -> left or right
        State* split = state_new(STATE_SPLIT);
        parser_add_state(p, split);
        split->next = left.start;
        split->alt = right.start;

        Fragment f;
        f.start = split;
        f.out = append(left.out, right.out);  // Both branches are outputs
        left = f;
    }

    return left;
}

// ============================================================================
// Public API Implementation
// ============================================================================

VjRegex* vj_regex_compile(const char* pattern, uint32_t flags) {
    if (!pattern) return nullptr;

    VjRegex* regex = static_cast<VjRegex*>(vj_heap_calloc(1, sizeof(VjRegex)));
    if (!regex) return nullptr;

    regex->pattern = vj_heap_strdup(pattern);
    regex->pattern_len = strlen(pattern);
    regex->flags = flags;

    Parser p = {
        .pattern = pattern,
        .pos = 0,
        .len = strlen(pattern),
        .error = nullptr,
        .all_states = static_cast<State**>(vj_heap_alloc(sizeof(State*) * 64)),
        .state_count = 0,
        .state_capacity = 64,
    };

    if (!p.all_states) {
        vj_regex_free(regex);
        return nullptr;
    }

    Fragment const f = parse_regex(&p);

    // Add match state and patch all outputs to it
    State* match = state_new(STATE_MATCH);
    parser_add_state(&p, match);
    patch(f.out, match);

    // Create compiled regex
    CompiledRegex* compiled = static_cast<CompiledRegex*>(vj_heap_alloc(sizeof(CompiledRegex)));
    if (!compiled) { // NOLINT(clang-analyzer-unix.Malloc): every parser state is freed below.
        for (int i = 0; i < p.state_count; i++) { // NOLINT(clang-analyzer-unix.Malloc): all parser states are released below.
            vj_heap_free(p.all_states[i]);
        }
        vj_heap_free(reinterpret_cast<void*>(p.all_states));
        vj_regex_free(regex);
        return nullptr;
    }

    compiled->start = f.start;
    compiled->states = p.all_states;
    compiled->state_count = p.state_count;

    regex->compiled = compiled;

    return regex;
}

void vj_regex_free(VjRegex* regex) {
    if (!regex) return;

    vj_heap_free(regex->pattern);
    vj_heap_free(regex->error);

    if (regex->compiled) {
        CompiledRegex* compiled = static_cast<CompiledRegex*>(regex->compiled);
        for (int i = 0; i < compiled->state_count; i++) {
            vj_heap_free(compiled->states[i]);
        }
        vj_heap_free(reinterpret_cast<void*>(compiled->states));
        vj_heap_free(compiled);
    }

    vj_heap_free(regex);
}

const char* vj_regex_error(const VjRegex* regex) {
    return regex ? regex->error : nullptr;
}

bool vj_regex_test(const VjRegex* regex, const char* str) {
    if (!regex || !regex->compiled || !str) return false;

    CompiledRegex* compiled = static_cast<CompiledRegex*>(regex->compiled);
    size_t const len = strlen(str);

    // Try matching at each position
    for (size_t i = 0; i <= len; i++) {
        size_t match_len;
        if (nfa_match(compiled, str + i, len - i, regex->flags, &match_len)) {
            return true;
        }
    }

    return false;
}

bool vj_regex_match(const VjRegex* regex, const char* str, VjMatch* match) {
    if (!regex || !regex->compiled || !str) return false;

    CompiledRegex* compiled = static_cast<CompiledRegex*>(regex->compiled);
    size_t const len = strlen(str);

    for (size_t i = 0; i <= len; i++) {
        size_t match_len;
        if (nfa_match(compiled, str + i, len - i, regex->flags, &match_len)) {
            if (match) {
                match->start = str + i;
                match->length = match_len;
                match->group_count = 0;  // Simplified - no group capture yet
            }
            return true;
        }
    }

    return false;
}

#if !defined(VJ_NATIVE_REGEX_ABI) && !defined(VJ_NATIVE_REGEX_ENGINE_ONLY)

VjArray* vj_regex_find_all(const VjRegex* regex, const char* str) {
    VjList* results = vj_list_new(8);
    if (!regex || !regex->compiled || !str || !results) return list_to_array_and_free(results);

    CompiledRegex* compiled = static_cast<CompiledRegex*>(regex->compiled);
    size_t len = strlen(str);
    size_t pos = 0;

    while (pos <= len) {
        size_t match_len;
        if (nfa_match(compiled, str + pos, len - pos, regex->flags, &match_len)) {
            // Create string for match
            if (match_len > 0) {
                char* match_str = static_cast<char*>(vj_heap_alloc(match_len + 1));
                if (match_str) {
                    memcpy(match_str, str + pos, match_len);
                    match_str[match_len] = '\0';
                    vj_list_push(results, vj_string_value(match_str));
                    vj_heap_free(match_str);
                }
                pos += match_len;
            } else {
                pos++;
            }
        } else {
            pos++;
        }
    }

    return list_to_array_and_free(results);
}

#endif /* !VJ_NATIVE_REGEX_ABI */

char* vj_regex_replace(const VjRegex* regex, const char* str, const char* replacement) {
    if (!regex || !regex->compiled || !str || !replacement) return nullptr;

    CompiledRegex* compiled = static_cast<CompiledRegex*>(regex->compiled);
    size_t const len = strlen(str);
    size_t const repl_len = strlen(replacement);

    for (size_t i = 0; i <= len; i++) {
        size_t match_len;
        if (nfa_match(compiled, str + i, len - i, regex->flags, &match_len)) {
            // Build result: before + replacement + after
            size_t const result_len = i + repl_len + (len - i - match_len);
            char* result = static_cast<char*>(vj_heap_alloc(result_len + 1));
            if (!result) return nullptr;

            memcpy(result, str, i);
            memcpy(result + i, replacement, repl_len);
            memcpy(result + i + repl_len, str + i + match_len, len - i - match_len);
            result[result_len] = '\0';

            return result;
        }
    }

    // No match, return copy
    return vj_heap_strdup(str);
}

char* vj_regex_replace_all(const VjRegex* regex, const char* str, const char* replacement) {
    if (!regex || !regex->compiled || !str || !replacement) return nullptr;

    CompiledRegex* compiled = static_cast<CompiledRegex*>(regex->compiled);
    size_t const len = strlen(str);
    size_t const repl_len = strlen(replacement);

    // Estimate result size
    size_t capacity = (len * 2) + 1;
    char* result = static_cast<char*>(vj_heap_alloc(capacity));
    if (!result) return nullptr;

    size_t result_pos = 0;
    size_t pos = 0;

    while (pos <= len) {
        size_t match_len;
        if (nfa_match(compiled, str + pos, len - pos, regex->flags, &match_len) && match_len > 0) {
            // Ensure capacity
            while (result_pos + repl_len + (len - pos) >= capacity) {
                capacity *= 2;
                char* new_result = static_cast<char*>(vj_heap_realloc(result, capacity));
                if (!new_result) {
                    vj_heap_free(result);
                    return nullptr;
                }
                result = new_result;
            }

            // Add replacement
            memcpy(result + result_pos, replacement, repl_len);
            result_pos += repl_len;
            pos += match_len;
        } else {
            if (pos < len) {
                result[result_pos++] = str[pos];
            }
            pos++;
        }
    }

    result[result_pos] = '\0';
    return result;
}

#if !defined(VJ_NATIVE_REGEX_ABI) && !defined(VJ_NATIVE_REGEX_ENGINE_ONLY)

VjArray* vj_regex_split(const VjRegex* regex, const char* str) {
    VjList* results = vj_list_new(8);
    if (!regex || !regex->compiled || !str || !results) return list_to_array_and_free(results);

    CompiledRegex* compiled = static_cast<CompiledRegex*>(regex->compiled);
    size_t len = strlen(str);
    size_t last_end = 0;
    size_t pos = 0;

    while (pos <= len) {
        size_t match_len;
        if (nfa_match(compiled, str + pos, len - pos, regex->flags, &match_len) && match_len > 0) {
            // Add substring before match
            if (pos > last_end || last_end == 0) {
                size_t substr_len = pos - last_end;
                char* substr = static_cast<char*>(vj_heap_alloc(substr_len + 1));
                if (substr) {
                    memcpy(substr, str + last_end, substr_len);
                    substr[substr_len] = '\0';
                    vj_list_push(results, vj_string_value(substr));
                    vj_heap_free(substr);
                }
            }

            last_end = pos + match_len;
            pos = last_end;
        } else {
            pos++;
        }
    }

    // Add final part
    if (last_end <= len) {
        size_t substr_len = len - last_end;
        char* substr = static_cast<char*>(vj_heap_alloc(substr_len + 1));
        if (substr) {
            memcpy(substr, str + last_end, substr_len);
            substr[substr_len] = '\0';
            vj_list_push(results, vj_string_value(substr));
            vj_heap_free(substr);
        }
    }

    return list_to_array_and_free(results);
}

#endif /* !VJ_NATIVE_REGEX_ABI */

/* ================================================================
 * End of NFA engine (VJ_USE_RE2 not defined)
 * ================================================================ */
} // namespace vj::stdlib

#undef vj_regex_compile
#undef vj_regex_free
#undef vj_regex_error
#undef vj_regex_test
#undef vj_regex_match
#undef vj_regex_find_all
#undef vj_regex_replace
#undef vj_regex_replace_all
#undef vj_regex_split
#endif /* !VJ_USE_RE2 && (!VJ_NATIVE_REGEX_ABI || VJ_NATIVE_REGEX_ENGINE_ONLY) */

#if !defined(VJ_NATIVE_REGEX_ABI) && !defined(VJ_NATIVE_REGEX_ENGINE_ONLY)

#define vj_stdlib_regex_new vj_stdlib_regex_new_impl
#define vj_stdlib_regex_test vj_stdlib_regex_test_impl
#define vj_stdlib_regex_free vj_stdlib_regex_free_impl
#define vj_stdlib_regex_match vj_stdlib_regex_match_impl
#define vj_stdlib_regex_find_all vj_stdlib_regex_find_all_impl
#define vj_stdlib_regex_replace vj_stdlib_regex_replace_impl
#define vj_stdlib_regex_replace_all vj_stdlib_regex_replace_all_impl
#define vj_stdlib_regex_split vj_stdlib_regex_split_impl
#define vj_stdlib_regex_cleanup vj_stdlib_regex_cleanup_impl

namespace vj::stdlib {

static VjArray* list_to_array_and_free(VjList* list) {
    if (!list) return nullptr;

    VjArray* arr = vj_array_new(list->count);
    if (!arr) {
        vj_list_free(list);
        return nullptr;
    }

    for (size_t i = 0; i < list->count; i++) {
        vj_array_push(arr, list->items[i]);
    }

    vj_list_free(list);
    return arr;
}

// ============================================================================
// Stdlib Functions
// ============================================================================

#define VJ_REGEX_HANDLE_MAX 1024
static VjRegex* g_regex_handles[VJ_REGEX_HANDLE_MAX];

static int64_t alloc_regex_handle(VjRegex* regex) {
    if (!regex) return -1;
    for (int64_t i = 1; i < VJ_REGEX_HANDLE_MAX; i++) {
        if (!g_regex_handles[i]) {
            g_regex_handles[i] = regex;
            return i;
        }
    }
    return -1;
}

static VjValue wrap_regex(VjRegex* regex) {
    if (!regex) return vj_null_value();
    int64_t handle = alloc_regex_handle(regex);
    if (handle < 0) {
        vj_regex_free(regex);
        return vj_null_value();
    }
    return vj_value_int(handle);
}

static VjRegex* unwrap_regex(VjValue value) {
    int64_t handle = -1;
    if (vj_is_int(value)) {
        handle = vj_as_int(value);
    } else if (vj_is_double(value)) {
        handle = (int64_t)vj_as_double(value);
    } else {
        return nullptr;
    }
    if (handle <= 0 || handle >= VJ_REGEX_HANDLE_MAX) return nullptr;
    return g_regex_handles[handle];
}

static int64_t unwrap_regex_handle(VjValue value) {
    if (vj_is_int(value)) {
        return vj_as_int(value);
    }
    if (vj_is_double(value)) {
        return (int64_t)vj_as_double(value);
    }
    return -1;
}

VjValue vj_stdlib_regex_new(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    if (arg_count < 1 || !vj_is_string(args[0])) {
        return vj_null_value();
    }

    const char* pattern = vj_as_cstring(args[0]);
    uint32_t flags = 0;

    if (arg_count >= 2) {
        if (vj_is_int(args[1])) {
            flags = (uint32_t)vj_as_int(args[1]);
        } else if (vj_is_string(args[1])) {
            const char* flag_str = vj_as_cstring(args[1]);
            for (size_t i = 0; flag_str[i]; i++) {
                switch (flag_str[i]) {
                    case 'i': flags |= VJ_REGEX_IGNORE_CASE; break;
                    case 'm': flags |= VJ_REGEX_MULTILINE; break;
                    case 's': flags |= VJ_REGEX_DOTALL; break;
                    case 'g': flags |= VJ_REGEX_GLOBAL; break;
                }
            }
        }
    }

    return wrap_regex(vj_regex_compile(pattern, flags));
}

VjValue vj_stdlib_regex_test(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    if (arg_count < 2) return vj_bool_value(false);

    VjRegex* regex = unwrap_regex(args[0]);
    if (!regex || !vj_is_string(args[1])) return vj_bool_value(false);

    return vj_bool_value(vj_regex_test(regex, vj_as_cstring(args[1])));
}

VjValue vj_stdlib_regex_free(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    if (arg_count < 1) return vj_bool_value(false);

    int64_t handle = unwrap_regex_handle(args[0]);
    if (handle <= 0 || handle >= VJ_REGEX_HANDLE_MAX) {
        return vj_bool_value(false);
    }

    VjRegex* regex = g_regex_handles[handle];
    if (!regex) return vj_bool_value(false);

    vj_regex_free(regex);
    g_regex_handles[handle] = nullptr;
    return vj_bool_value(true);
}

void vj_stdlib_regex_cleanup(void) {
    for (int64_t handle = 1; handle < VJ_REGEX_HANDLE_MAX; handle++) {
        if (g_regex_handles[handle]) {
            vj_regex_free(g_regex_handles[handle]);
            g_regex_handles[handle] = nullptr;
        }
    }
}

VjValue vj_stdlib_regex_match(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    if (arg_count < 2) return vj_null_value();

    VjRegex* regex = unwrap_regex(args[0]);
    if (!regex || !vj_is_string(args[1])) return vj_null_value();

    VjMatch match;
    if (vj_regex_match(regex, vj_as_cstring(args[1]), &match)) {
        char* result = static_cast<char*>(vj_heap_alloc(match.length + 1));
        if (result) {
            memcpy(result, match.start, match.length);
            result[match.length] = '\0';
            VjValue val = vj_string_value(result);
            vj_heap_free(result);
            return val;
        }
    }

    return vj_null_value();
}

VjValue vj_stdlib_regex_find_all(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    if (arg_count < 2) return vj_null_value();

    VjRegex* regex = unwrap_regex(args[0]);
    if (!regex || !vj_is_string(args[1])) return vj_null_value();

    VjArray* arr = vj_regex_find_all(regex, vj_as_cstring(args[1]));
    return arr ? vj_value_array(arr) : vj_null_value();
}

VjValue vj_stdlib_regex_replace(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    if (arg_count < 3) return vj_null_value();

    VjRegex* regex = unwrap_regex(args[0]);
    if (!regex || !vj_is_string(args[1]) || !vj_is_string(args[2])) {
        return vj_null_value();
    }

    char* result = vj_regex_replace(regex, vj_as_cstring(args[1]), vj_as_cstring(args[2]));
    if (result) {
        VjValue val = vj_string_value(result);
        vj_heap_free(result);
        return val;
    }

    return vj_null_value();
}

VjValue vj_stdlib_regex_replace_all(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    if (arg_count < 3) return vj_null_value();

    VjRegex* regex = unwrap_regex(args[0]);
    if (!regex || !vj_is_string(args[1]) || !vj_is_string(args[2])) {
        return vj_null_value();
    }

    char* result = vj_regex_replace_all(regex, vj_as_cstring(args[1]), vj_as_cstring(args[2]));
    if (result) {
        VjValue val = vj_string_value(result);
        vj_heap_free(result);
        return val;
    }

    return vj_null_value();
}

VjValue vj_stdlib_regex_split(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    if (arg_count < 2) return vj_null_value();

    VjRegex* regex = unwrap_regex(args[0]);
    if (!regex || !vj_is_string(args[1])) return vj_null_value();

    VjArray* arr = vj_regex_split(regex, vj_as_cstring(args[1]));
    return arr ? vj_value_array(arr) : vj_null_value();
}

// Registration is implemented in src/vm/vm_stdlib_regex.c so regex.c stays
// usable in non-VM unit tests without pulling VM link dependencies.

} // namespace vj::stdlib

#undef vj_stdlib_regex_new
#undef vj_stdlib_regex_test
#undef vj_stdlib_regex_free
#undef vj_stdlib_regex_match
#undef vj_stdlib_regex_find_all
#undef vj_stdlib_regex_replace
#undef vj_stdlib_regex_replace_all
#undef vj_stdlib_regex_split
#undef vj_stdlib_regex_cleanup

#endif /* !VJ_NATIVE_REGEX_ABI */
