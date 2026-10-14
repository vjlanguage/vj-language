/**
 * @file grammar.cpp
 * @brief Grammar representation implementation
 */

#include <algorithm>
#include <cstdint>
#include "vj/lexer/lexer.hpp"
#include "vj/lexer/token.hpp"
#include "../utils/vj_alloc.hpp"
#include "vj/parser/grammar_impl.hpp"
#include "vj/arena.hpp"
#include "vj/token.hpp"
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <cstdarg>

struct GrammarRuleContext {
    const char* name;
    int rule_id;
    Alternative** alternatives;
    int alt_count;
    RuleDirectActionFn direct_action;
    int* first_set;
    int first_set_size;
    bool nullable;
    bool is_left_recursive;
    int alt_capacity;
    Arena* arena;
};

struct AlternativeContext {
    RuleElement** elements;
    int element_count;
    ActionFn action;
    const char* label;
    GrammarAlternativeOwnership ownership;
    int element_capacity;
    Arena* arena;
};

struct RuleElementContext {
    ElementType type;
    GrammarTokenKind token_type;
    const char* token_text;
    int rule_id;
    GrammarRule* rule_ptr;
    RuleElement* sub_element;
    RuleElement** sub_elements;
    int sub_count;
};

struct GrammarContext {
    GrammarRule** rules;
    int rule_count;
    int capacity;
    Arena* arena;
};

namespace vj::parser {

static GrammarRuleContext* rule_context(GrammarRule* rule) {
    return rule ? rule->context : nullptr;
}

static const GrammarRuleContext* rule_context(const GrammarRule* rule) {
    return rule ? rule->context : nullptr;
}


// ============================================================================
// Grammar Construction
// ============================================================================

Grammar* grammar_create_impl(Arena* arena) {
    Grammar* grammar = static_cast<Grammar*>(arena_alloc(arena, sizeof(Grammar)));
    if (!grammar) return nullptr;
    grammar->context = static_cast<GrammarContext*>(arena_alloc(arena, sizeof(GrammarContext)));
    if (!grammar->context) return nullptr;
    grammar->context->rules = static_cast<GrammarRule**>(arena_alloc(arena, sizeof(GrammarRule*) * 64));
    if (!grammar->context->rules) return nullptr;
    // Initialize sparse array to nullptr
    memset(reinterpret_cast<void*>(grammar->context->rules), 0, sizeof(GrammarRule*) * 64);
    grammar->context->rule_count = 0;
    grammar->context->capacity = 64;
    grammar->context->arena = arena;
    return grammar;
}

int grammar_add_rule_impl(Grammar* grammar, GrammarRule* rule) {
    if (!grammar || !rule) {
        return -1;
    }

    GrammarContext* context = grammar->context;
    if (!context) return -1;
    if (rule->context->rule_id < 0) {
        rule->context->rule_id = context->rule_count;
    }

    // Ensure capacity for this rule_id
    if (rule->context->rule_id >= context->capacity) {
        int new_capacity = rule->context->rule_id + 1;
        // Round up to nearest power of 2
        new_capacity = 1 << (32 - __builtin_clz(new_capacity - 1));

        GrammarRule** new_rules = static_cast<GrammarRule**>(arena_alloc(context->arena,
                                             sizeof(GrammarRule*) * new_capacity));
        if (!new_rules) return -1;
        // Initialize new array to nullptr
        memset(reinterpret_cast<void*>(new_rules), 0, sizeof(GrammarRule*) * new_capacity);

        // Copy existing rules
        for (int i = 0; i < context->capacity; i++) {
            new_rules[i] = context->rules[i];
        }

        context->rules = new_rules;
        context->capacity = new_capacity;
    }

    if (context->rules[rule->context->rule_id] != nullptr) {
        return -1;
    }

    // Add rule at its rule_id index.
    context->rules[rule->context->rule_id] = rule;

    // Update rule_count to be the highest rule_id + 1
    if (rule->context->rule_id >= context->rule_count) {
        context->rule_count = rule->context->rule_id + 1;
    }

    return rule->context->rule_id;
}

GrammarRule* grammar_find_rule_impl(Grammar* grammar, const char* name) {
    GrammarContext const* context = grammar ? grammar->context : nullptr;
    for (int i = 0; context && i < context->capacity; i++) {
        if (context->rules[i] && strcmp(context->rules[i]->context->name, name) == 0) {
            return context->rules[i];
        }
    }
    return nullptr;
}

int grammar_capacity_impl(const Grammar* grammar) {
    return grammar && grammar->context ? grammar->context->capacity : 0;
}

Arena* grammar_arena_impl(const Grammar* grammar) {
    return grammar && grammar->context ? grammar->context->arena : nullptr;
}

int grammar_rule_count_impl(const Grammar* grammar) {
    return grammar && grammar->context ? grammar->context->rule_count : 0;
}

const char* grammar_rule_name_impl(const GrammarRule* rule) {
    return rule && rule->context ? rule->context->name : nullptr;
}

int grammar_rule_id_impl(const GrammarRule* rule) {
    return rule && rule->context ? rule->context->rule_id : -1;
}

int grammar_rule_alternative_count_impl(const GrammarRule* rule) {
    return rule && rule->context ? rule->context->alt_count : 0;
}

RuleDirectActionFn grammar_rule_direct_action_impl(const GrammarRule* rule) {
    return rule && rule->context ? rule->context->direct_action : nullptr;
}

Alternative** grammar_rule_alternatives_impl(GrammarRule* rule) {
    return rule && rule->context ? rule->context->alternatives : nullptr;
}

const Alternative* const* grammar_rule_alternatives_impl(const GrammarRule* rule) {
    return rule && rule->context ? rule->context->alternatives : nullptr;
}

int alternative_element_count_impl(const Alternative* alt) {
    return alt && alt->context ? alt->context->element_count : 0;
}

RuleElement** alternative_elements_impl(Alternative* alt) {
    return alt && alt->context ? alt->context->elements : nullptr;
}

const RuleElement* const* alternative_elements_impl(const Alternative* alt) {
    return alt && alt->context ? alt->context->elements : nullptr;
}

ActionFn alternative_action_impl(const Alternative* alt) {
    return alt && alt->context ? alt->context->action : nullptr;
}

GrammarAlternativeOwnership alternative_ownership_impl(const Alternative* alt) {
    return alt && alt->context ? alt->context->ownership
                               : GrammarAlternativeOwnership::INFERRED;
}

ElementType element_type_impl(const RuleElement* element) {
    return element && element->context ? element->context->type : ElementType::TOKEN;
}

void alternative_clear_action_impl(Alternative* alt) {
    if (alt && alt->context) alt->context->action = nullptr;
}

const char* alternative_label_impl(const Alternative* alt) {
    return alt && alt->context ? alt->context->label : nullptr;
}

GrammarTokenKind element_token_type_impl(const RuleElement* element) {
    return element && element->context ? element->context->token_type : GrammarTokenKind::ERROR;
}

const char* element_token_text_impl(const RuleElement* element) {
    return element && element->context ? element->context->token_text : nullptr;
}

int element_rule_id_impl(const RuleElement* element) {
    return element && element->context ? element->context->rule_id : -1;
}

GrammarRule* element_rule_ptr_impl(const RuleElement* element) {
    return element && element->context ? element->context->rule_ptr : nullptr;
}

RuleElement* element_sub_element_impl(const RuleElement* element) {
    return element && element->context ? element->context->sub_element : nullptr;
}

RuleElement** element_sub_elements_impl(RuleElement* element) {
    return element && element->context ? element->context->sub_elements : nullptr;
}

const RuleElement* const* element_sub_elements_impl(const RuleElement* element) {
    return element && element->context ? element->context->sub_elements : nullptr;
}

int element_sub_count_impl(const RuleElement* element) {
    return element && element->context ? element->context->sub_count : 0;
}

GrammarRule* grammar_get_rule_impl(Grammar* grammar, int rule_id) {
    if (!grammar || !grammar->context || rule_id < 0 || rule_id >= grammar->context->rule_count) {
        return nullptr;
    }
    return grammar->context->rules[rule_id];
}

void grammar_destroy_impl(Grammar* grammar) {
    // If using arena, this is a no-op
    // Otherwise would need to free all allocated memory
    (void)grammar;
}

// ============================================================================
// Rule Construction
// ============================================================================

GrammarRule* rule_create_impl(Arena* arena, const char* name, int rule_id) {
    GrammarRule* rule = static_cast<GrammarRule*>(arena_alloc(arena, sizeof(GrammarRule)));
    size_t const name_len = strlen(name) + 1;
    char* name_copy = static_cast<char*>(arena_alloc(arena, name_len));
    memcpy(name_copy, name, name_len);
    rule->context = static_cast<GrammarRuleContext*>(arena_alloc(arena, sizeof(GrammarRuleContext)));
    if (!rule->context) return nullptr;
    rule->context->name = name_copy;
    rule->context->rule_id = rule_id;
    rule->context->alternatives = static_cast<Alternative**>(
        arena_alloc(arena, sizeof(Alternative*) * 32));
    if (!rule->context->alternatives) return nullptr;
    rule->context->arena = arena;
    rule->context->alt_count = 0;
    rule->context->alt_capacity = 32;
    rule->context->direct_action = nullptr;
    rule->context->first_set = nullptr;
    rule->context->first_set_size = 0;
    rule->context->nullable = false;
    rule->context->is_left_recursive = false;
    return rule;
}

void rule_add_alternative_impl(GrammarRule* rule, Alternative* alt) {
    GrammarRuleContext* context = rule ? rule->context : nullptr;
    if (!context) return;
    if (context->alt_count >= context->alt_capacity) {
        int const new_capacity = context->alt_capacity * 2;
        Alternative** grown = static_cast<Alternative**>(
            arena_alloc(context->arena, sizeof(Alternative*) * new_capacity));
        memcpy(reinterpret_cast<void*>(grown),
               reinterpret_cast<const void*>(context->alternatives),
               sizeof(Alternative*) * context->alt_count);
        context->alternatives = grown;
        context->alt_capacity = new_capacity;
    }
    context->alternatives[context->alt_count++] = alt;
}

void rule_set_direct_action_impl(GrammarRule* rule, RuleDirectActionFn action) {
    if (!rule || !rule->context) return;
    rule->context->direct_action = action;
}

GrammarRule* rule_new_impl(Arena* arena, const char* name, int alt_count, Alternative** alts) {
    GrammarRule* rule = rule_create_impl(arena, name, -1);
    rule->context->alternatives = static_cast<Alternative**>(
        arena_alloc(arena, sizeof(Alternative*) * alt_count));
    if (!rule->context->alternatives) return nullptr;
    memcpy(reinterpret_cast<void*>(rule->context->alternatives), reinterpret_cast<const void*>(alts),
           sizeof(Alternative*) * alt_count);
    rule->context->alt_count = alt_count;
    return rule;
}

// ============================================================================
// Alternative Construction
// ============================================================================

Alternative* alternative_create_impl(Arena* arena) {
    Alternative* alt = static_cast<Alternative*>(arena_alloc(arena, sizeof(Alternative)));
    alt->context = static_cast<AlternativeContext*>(arena_alloc(arena, sizeof(AlternativeContext)));
    if (!alt->context) return nullptr;
    alt->context->elements = static_cast<RuleElement**>(
        arena_alloc(arena, sizeof(RuleElement*) * 16));
    if (!alt->context->elements) return nullptr;
    alt->context->element_count = 0;
    alt->context->action = nullptr;
    alt->context->label = nullptr;
    alt->context->arena = arena;
    alt->context->element_capacity = 16;
    alt->context->ownership = GrammarAlternativeOwnership::INFERRED;
    return alt;
}

void alternative_add_impl(Alternative* alt, RuleElement* element) {
    AlternativeContext* context = alt ? alt->context : nullptr;
    if (!context) return;
    if (context->element_count >= context->element_capacity) {
        int const new_capacity = context->element_capacity * 2;
        RuleElement** grown = static_cast<RuleElement**>(
            arena_alloc(context->arena, sizeof(RuleElement*) * new_capacity));
        memcpy(reinterpret_cast<void*>(grown), reinterpret_cast<const void*>(context->elements),
               sizeof(RuleElement*) * context->element_count);
        context->elements = grown;
        context->element_capacity = new_capacity;
    }
    context->elements[context->element_count++] = element;
}

void alternative_set_action_impl(Alternative* alt, ActionFn action) {
    if (!alt || !alt->context) return;
    alt->context->action = action;
    alt->context->ownership = action ? GrammarAlternativeOwnership::AST : GrammarAlternativeOwnership::INFERRED;
}

void alternative_set_list_action_impl(Alternative* alt, ActionFn action) {
    if (!alt || !alt->context) return;
    alt->context->action = action;
    alt->context->ownership = action ? GrammarAlternativeOwnership::LIST : GrammarAlternativeOwnership::INFERRED;
}

void alternative_set_label_impl(Alternative* alt, const char* label) {
    if (alt && alt->context) alt->context->label = label;
}

// ============================================================================
// Element Construction
// ============================================================================

static RuleElement* element_create_impl(Arena* arena, ElementType type) {
    RuleElement* elem = static_cast<RuleElement*>(arena_alloc(arena, sizeof(RuleElement)));
    if (!elem) return nullptr;
    elem->context = static_cast<RuleElementContext*>(arena_alloc(arena, sizeof(RuleElementContext)));
    if (!elem->context) return nullptr;
    memset(elem->context, 0, sizeof(RuleElementContext));
    elem->context->type = type;
    return elem;
}

RuleElement* element_token_impl(Arena* arena, GrammarTokenKind type) {
    RuleElement* elem = element_create_impl(arena, ElementType::TOKEN);
    if (!elem) return nullptr;
    elem->context->token_type = type;
    return elem;
}

RuleElement* element_token_text_impl(Arena* arena, GrammarTokenKind type, const char* text) {
    RuleElement* elem = element_token_impl(arena, type);
    size_t const text_len = strlen(text) + 1;
    char* text_copy = static_cast<char*>(arena_alloc(arena, text_len));
    memcpy(text_copy, text, text_len);
    elem->context->token_text = text_copy;
    return elem;
}

RuleElement* element_rule_ref_impl(Arena* arena, int rule_id) {
    RuleElement* elem = element_create_impl(arena, ElementType::RULE_REF);
    if (!elem) return nullptr;
    elem->context->rule_id = rule_id;
    return elem;
}

RuleElement* element_rule_impl(Arena* arena, GrammarRule* rule) {
    RuleElement* elem = element_create_impl(arena, ElementType::RULE_REF);
    if (!elem) return nullptr;
    elem->context->rule_id = rule->context->rule_id;
    elem->context->rule_ptr = rule;
    return elem;
}

RuleElement* element_optional_impl(Arena* arena, RuleElement* sub) {
    RuleElement* elem = element_create_impl(arena, ElementType::OPTIONAL);
    if (!elem) return nullptr;
    elem->context->sub_element = sub;
    return elem;
}

RuleElement* element_star_impl(Arena* arena, RuleElement* sub) {
    RuleElement* elem = element_create_impl(arena, ElementType::STAR);
    if (!elem) return nullptr;
    elem->context->sub_element = sub;
    return elem;
}

RuleElement* element_plus_impl(Arena* arena, RuleElement* sub) {
    RuleElement* elem = element_create_impl(arena, ElementType::PLUS);
    if (!elem) return nullptr;
    elem->context->sub_element = sub;
    return elem;
}

RuleElement* element_sequence_impl(Arena* arena, int count, RuleElement** elements) {
    RuleElement* elem = element_create_impl(arena, ElementType::SEQUENCE);
    if (!elem) return nullptr;
    elem->context->sub_elements = static_cast<RuleElement**>(arena_alloc(arena, sizeof(RuleElement*) * count));
    if (!elem->context->sub_elements) return nullptr;
    memcpy(reinterpret_cast<void*>(elem->context->sub_elements), reinterpret_cast<const void*>(elements),
           sizeof(RuleElement*) * count);
    elem->context->sub_count = count;
    return elem;
}

RuleElement* element_choice_impl(Arena* arena, int count, RuleElement** elements) {
    RuleElement* elem = element_create_impl(arena, ElementType::CHOICE);
    if (!elem) return nullptr;
    elem->context->sub_elements = static_cast<RuleElement**>(arena_alloc(arena, sizeof(RuleElement*) * count));
    if (!elem->context->sub_elements) return nullptr;
    memcpy(reinterpret_cast<void*>(elem->context->sub_elements), reinterpret_cast<const void*>(elements),
           sizeof(RuleElement*) * count);
    elem->context->sub_count = count;
    return elem;
}

RuleElement* element_sequence_va_impl(Arena* arena, ...) {
    va_list args;
    va_start(args, arena);

    // Count elements
    va_list args_copy;
    va_copy(args_copy, args);
    int count = 0;
    while (va_arg(args_copy, RuleElement*) != nullptr) {
        count++;
    }
    va_end(args_copy);

    // Collect elements
    RuleElement** elements = static_cast<RuleElement**>(arena_alloc(arena, sizeof(RuleElement*) * count));
    for (int i = 0; i < count; i++) {
        elements[i] = va_arg(args, RuleElement*);
    }
    va_end(args);

    return element_sequence_impl(arena, count, elements);
}

RuleElement* element_choice_va_impl(Arena* arena, ...) {
    va_list args;
    va_start(args, arena);

    // Count elements
    va_list args_copy;
    va_copy(args_copy, args);
    int count = 0;
    while (va_arg(args_copy, RuleElement*) != nullptr) {
        count++;
    }
    va_end(args_copy);

    // Collect elements
    RuleElement** elements = static_cast<RuleElement**>(arena_alloc(arena, sizeof(RuleElement*) * count));
    for (int i = 0; i < count; i++) {
        elements[i] = va_arg(args, RuleElement*);
    }
    va_end(args);

    return element_choice_impl(arena, count, elements);
}

// ============================================================================
// Analysis & Queries
// ============================================================================

bool element_is_nullable_impl(RuleElement* element, Grammar* grammar) {
    switch (element->context->type) {
        case ElementType::TOKEN:
            return false;

        case ElementType::RULE_REF: {
            GrammarRule const* rule = grammar_get_rule_impl(grammar, element->context->rule_id);
            const GrammarRuleContext* context = rule_context(rule);
            return context ? context->nullable : false;
        }

        case ElementType::OPTIONAL:
        case ElementType::STAR:
            return true;

        case ElementType::PLUS:
            return element_is_nullable_impl(element->context->sub_element, grammar);

        case ElementType::SEQUENCE: {
            for (int i = 0; i < element->context->sub_count; i++) {
                if (!element_is_nullable_impl(element->context->sub_elements[i], grammar)) {
                    return false;
                }
            }
            return true;
        }

        case ElementType::CHOICE: {
            for (int i = 0; i < element->context->sub_count; i++) {
                if (element_is_nullable_impl(element->context->sub_elements[i], grammar)) {
                    return true;
                }
            }
            return false;
        }
    }

    return false;
}

void element_compute_first_impl(RuleElement* element, Grammar* grammar,
                          int* first_set, int* size) {
    switch (element->context->type) {
        case ElementType::TOKEN:
            // Check for duplicates before adding
            for (int i = 0; i < *size; i++) {
                if (first_set[i] == static_cast<int>(element->context->token_type)) {
                    return;  // Already in set
                }
            }
            if (*size < 256) {  // Protect against overflow
                first_set[(*size)++] = static_cast<int>(element->context->token_type);
            }
            break;

        case ElementType::RULE_REF: {
            GrammarRule const* rule = grammar_get_rule_impl(grammar, element->context->rule_id);
            const GrammarRuleContext* context = rule_context(rule);
            if (context && context->first_set) {
                for (int i = 0; i < context->first_set_size; i++) {
                    // Check for duplicates
                    bool found = false;
                    for (int j = 0; j < *size; j++) {
                        if (first_set[j] == context->first_set[i]) {
                            found = true;
                            break;
                        }
                    }
                    if (!found && *size < 256) {  // Protect against overflow
                        first_set[(*size)++] = context->first_set[i];
                    }
                }
            }
            break;
        }

        case ElementType::OPTIONAL:
        case ElementType::STAR:
        case ElementType::PLUS:
            element_compute_first_impl(element->context->sub_element, grammar, first_set, size);
            break;

        case ElementType::SEQUENCE:
            for (int i = 0; i < element->context->sub_count; i++) {
                element_compute_first_impl(element->context->sub_elements[i], grammar, first_set, size);
                if (!element_is_nullable_impl(element->context->sub_elements[i], grammar)) {
                    break;
                }
            }
            break;

        case ElementType::CHOICE:
            for (int i = 0; i < element->context->sub_count; i++) {
                element_compute_first_impl(element->context->sub_elements[i], grammar, first_set, size);
            }
            break;
    }
}

/**
 * @brief Helper to check for left recursion with cycle detection
 *
 * @param rule Rule to check
 * @param target_id The original rule we're checking left recursion for
 * @param grammar The grammar
 * @param visited Visited rule IDs (for cycle detection)
 * @param visited_count Number of visited rules
 * @param max_depth Maximum recursion depth
 * @return true if indirect left recursion detected
 */
static bool check_left_recursion_chain(GrammarRule* rule, int target_id, Grammar* grammar,
                                       int* visited, size_t* visited_count, size_t max_depth) {
    if (!rule || *visited_count >= max_depth) return false;

    // Check if we've visited this rule (cycle detection)
    for (size_t i = 0; i < *visited_count; i++) {
        if (visited[i] == rule->context->rule_id) {
            return false;  // Already visited, don't loop
        }
    }

    // Mark as visited
    visited[(*visited_count)++] = rule->context->rule_id;

    // Check each alternative's first element
    for (int i = 0; i < rule->context->alt_count; i++) {
        Alternative const* alt = rule->context->alternatives[i];
        if (alt->context->element_count == 0) continue;

        // Get the first non-nullable element(s)
        for (int k = 0; k < alt->context->element_count; k++) {
            RuleElement* elem = alt->context->elements[k];

            if (elem->context->type == ElementType::RULE_REF) {
                // Direct match with target
                if (elem->context->rule_id == target_id) {
                    return true;
                }

                // Indirect check: look through the referenced rule
                GrammarRule* ref_rule = grammar_get_rule_impl(grammar, elem->context->rule_id);
                if (ref_rule) {
                    if (check_left_recursion_chain(ref_rule, target_id, grammar,
                                                   visited, visited_count, max_depth)) {
                        return true;
                    }
                }
            }

            // If this element is not nullable, stop checking further elements
            if (!element_is_nullable_impl(elem, grammar)) {
                break;
            }
        }
    }

    return false;
}

bool rule_is_left_recursive_impl(GrammarRule* rule, Grammar* grammar) {
    // Direct left recursion check
    for (int i = 0; i < rule->context->alt_count; i++) {
        Alternative const* alt = rule->context->alternatives[i];
        if (alt->context->element_count > 0) {
            RuleElement const* first = alt->context->elements[0];
            if (first->context->type == ElementType::RULE_REF && first->context->rule_id == rule->context->rule_id) {
                return true;
            }
        }
    }

    // Indirect left recursion detection
    // Track visited rules to detect cycles like A → B → A
    int visited[64];  // Support up to 64 levels of indirect recursion
    size_t visited_count = 0;

    for (int i = 0; i < rule->context->alt_count; i++) {
        Alternative const* alt = rule->context->alternatives[i];
        if (alt->context->element_count == 0) continue;

        // Check the first (potentially nullable) elements
        for (int k = 0; k < alt->context->element_count; k++) {
            RuleElement* elem = alt->context->elements[k];

            if (elem->context->type == ElementType::RULE_REF && elem->context->rule_id != rule->context->rule_id) {
                GrammarRule* ref_rule = grammar_get_rule_impl(grammar, elem->context->rule_id);
                if (ref_rule) {
                    visited_count = 0;  // Reset for each starting path
                    if (check_left_recursion_chain(ref_rule, rule->context->rule_id, grammar,
                                                   visited, &visited_count, 64)) {
                        return true;
                    }
                }
            }

            if (!element_is_nullable_impl(elem, grammar)) {
                break;
            }
        }
    }

    return false;
}

// ============================================================================
// First/Follow Set Computation
// ============================================================================

static void compute_nullable(Grammar* grammar) {
    bool changed = true;
    while (changed) {
        changed = false;
        for (int i = 0; i < grammar->context->rule_count; i++) {
            GrammarRule* rule = grammar->context->rules[i];
            const GrammarRuleContext* context = rule_context(rule);
            if (!rule || (context && context->nullable)) continue;  // Skip nullptr entries

            for (int j = 0; j < rule->context->alt_count; j++) {
                Alternative const* alt = rule->context->alternatives[j];
                bool alt_nullable = true;

                for (int k = 0; k < alt->context->element_count; k++) {
                    if (!element_is_nullable_impl(alt->context->elements[k], grammar)) {
                        alt_nullable = false;
                        break;
                    }
                }

                if (alt_nullable) {
                    if (GrammarRuleContext* context = rule_context(rule)) context->nullable = true;
                    changed = true;
                    break;
                }
            }
        }
    }
}

static void compute_first_sets(Grammar* grammar) {
    // Allocate first sets
    for (int i = 0; i < grammar->context->rule_count; i++) {
        GrammarRule* rule = grammar->context->rules[i];
        if (!rule) continue;  // Skip nullptr entries
        GrammarRuleContext* context = rule_context(rule);
        if (!context) continue;
        context->first_set = static_cast<int*>(arena_alloc(grammar->context->arena, sizeof(int) * 256));
        context->first_set_size = 0;
    }

    // Fixed-point iteration
    bool changed = true;
    while (changed) {
        changed = false;

        for (int i = 0; i < grammar->context->rule_count; i++) {
            GrammarRule* rule = grammar->context->rules[i];
            if (!rule) continue;  // Skip nullptr entries
            GrammarRuleContext* context = rule_context(rule);
            if (!context) continue;
            int const old_size = context->first_set_size;

            for (int j = 0; j < rule->context->alt_count; j++) {
                Alternative const* alt = rule->context->alternatives[j];

                for (int k = 0; k < alt->context->element_count; k++) {
                    element_compute_first_impl(alt->context->elements[k], grammar,
                                        context->first_set, &context->first_set_size);

                    if (!element_is_nullable_impl(alt->context->elements[k], grammar)) {
                        break;
                    }
                }
            }

            if (context->first_set_size != old_size) {
                changed = true;
            }
        }
    }
}

void grammar_compute_sets_impl(Grammar* grammar) {
    compute_nullable(grammar);
    compute_first_sets(grammar);

    // Detect left recursion
    for (int i = 0; i < grammar->context->rule_count; i++) {
        if (!grammar->context->rules[i]) continue;  // Skip nullptr entries
        if (GrammarRuleContext* context = rule_context(grammar->context->rules[i])) {
            context->is_left_recursive = rule_is_left_recursive_impl(grammar->context->rules[i], grammar);
        }
    }
}

int grammar_predict_unique_alternative_impl(Grammar* grammar, int rule_id,
                                       GrammarTokenKind token_type) {
    GrammarRule const* rule = grammar_get_rule_impl(grammar, rule_id);
    if (!rule) return -1;

    int predicted = -1;
    for (int alternative_index = 0; alternative_index < rule->context->alt_count;
         alternative_index++) {
        Alternative const* alternative = rule->context->alternatives[alternative_index];
        if (!alternative) continue;

        int first_set[256];
        int first_set_size = 0;
        for (int element_index = 0; element_index < alternative->context->element_count;
             element_index++) {
            RuleElement* element = alternative->context->elements[element_index];
            element_compute_first_impl(element, grammar, first_set, &first_set_size);
            if (!element_is_nullable_impl(element, grammar)) break;
        }

        bool matches = false;
        for (int first_index = 0; first_index < first_set_size; first_index++) {
            if (first_set[first_index] == static_cast<int>(token_type)) {
                matches = true;
                break;
            }
        }
        if (!matches) continue;
        if (predicted >= 0) return -1;
        predicted = alternative_index;
    }
    return predicted;
}

// ============================================================================
// Validation
// ============================================================================

// Validation error structure for detailed reporting
struct ValidationError {
    const char* rule_name;
    int alt_index;
    int element_index;
    const char* message;
    struct ValidationError* next;
};

static ValidationError* validation_errors = nullptr;


// Helper function to recursively validate rule elements
static bool validate_element(RuleElement* elem, Grammar* grammar, const char* rule_name) {
    if (!elem) {
        fprintf(stderr, "Error: Rule %s has nullptr element\n", rule_name);
        return false;
    }

    if (elem->context->type == ElementType::RULE_REF) {
        if (grammar_get_rule_impl(grammar, elem->context->rule_id) == nullptr) {
            fprintf(stderr, "Error: Rule %s references undefined rule %d\n",
                   rule_name, elem->context->rule_id);
            return false;
        }
    } else if (elem->context->type == ElementType::OPTIONAL ||
               elem->context->type == ElementType::STAR ||
               elem->context->type == ElementType::PLUS) {
        return validate_element(elem->context->sub_element, grammar, rule_name);
    } else if (elem->context->type == ElementType::SEQUENCE ||
               elem->context->type == ElementType::CHOICE) {
        for (int i = 0; i < elem->context->sub_count; i++) {
            if (!validate_element(elem->context->sub_elements[i], grammar, rule_name)) {
                return false;
            }
        }
    }

    return true;
}

// Check for ambiguous alternatives (same first token)
static bool check_first_set_conflicts(GrammarRule* rule, Grammar* grammar) {
    if (rule->context->alt_count <= 1) return true;

    // Allocate temporary first sets for each alternative
    int* first_sets[32];  // Max 32 alternatives
    int first_sizes[32];

    if (rule->context->alt_count > 32) {
        fprintf(stderr, "Warning: Rule %s has >32 alternatives, skipping conflict check\n",
               rule->context->name);
        return true;
    }

    // Compute first set for each alternative
    for (int i = 0; i < rule->context->alt_count; i++) {
        first_sets[i] = static_cast<int*>(vj_heap_alloc(sizeof(int) * 64));
        first_sizes[i] = 0;

        Alternative const* alt = rule->context->alternatives[i];
        if (alt->context->element_count > 0) {
            element_compute_first_impl(alt->context->elements[0], grammar,
                                first_sets[i], &first_sizes[i]);
        }
    }

    // Check for conflicts between alternatives
    bool has_conflict = false;
    for (int i = 0; i < rule->context->alt_count && !has_conflict; i++) {
        for (int j = i + 1; j < rule->context->alt_count && !has_conflict; j++) {
            // Check if first sets overlap
            for (int k = 0; k < first_sizes[i]; k++) {
                for (int l = 0; l < first_sizes[j]; l++) {
                    if (first_sets[i][k] == first_sets[j][l]) {
                        fprintf(stderr, "Warning: Rule %s alternatives %d and %d "
                               "have overlapping first sets (token %d) - "
                               "may need LL(k>1) lookahead\n",
                               rule->context->name, i, j, first_sets[i][k]);
                        has_conflict = true;
                        break;
                    }
                }
            }
        }
    }

    // Cleanup
    for (int i = 0; i < rule->context->alt_count; i++) {
        vj_heap_free(first_sets[i]);
    }

    return !has_conflict;
}

// Validate argument list structure (for arg_list, generic_params, etc.)
static bool validate_list_rule(GrammarRule* rule, Grammar* grammar) {
    (void)grammar;
    // Check if this is a list-like rule (contains comma separators)
    bool const is_list_rule = strstr(rule->context->name, "list") != nullptr ||
                              strstr(rule->context->name, "params") != nullptr ||
                              strstr(rule->context->name, "args") != nullptr;

    if (!is_list_rule) return true;

    // For list rules, verify they have proper structure:
    // - Should have at least one alternative
    // - Should handle empty case or have epsilon production
    if (rule->context->alt_count == 0) {
        fprintf(stderr, "Error: List rule %s has no alternatives\n", rule->context->name);
        return false;
    }

    // Check for proper nullable handling
    bool has_empty_alt = false;
    for (int i = 0; i < rule->context->alt_count; i++) {
        Alternative const* alt = rule->context->alternatives[i];
        if (alt->context->element_count == 0) {
            has_empty_alt = true;
        }
    }

    (void)has_empty_alt;

    return true;  // Warnings only, don't fail
}

bool grammar_validate_impl(Grammar* grammar) {
    bool valid = true;
    validation_errors = nullptr;  // Reset error list

    // Check all rule references are valid
    for (int i = 0; i < grammar->context->rule_count; i++) {
        GrammarRule* rule = grammar->context->rules[i];
        if (!rule) continue;  // Skip nullptr entries

        for (int j = 0; j < rule->context->alt_count; j++) {
            Alternative const* alt = rule->context->alternatives[j];

            for (int k = 0; k < alt->context->element_count; k++) {
                // Add sanity check for bad pointers
                if ((uintptr_t)alt->context->elements[k] < 0x1000) {
                    fprintf(stderr, "Error: Rule %s alternative %d has invalid element pointer %p at index %d\n",
                           rule->context->name, j, (void*)alt->context->elements[k], k);
                    valid = false;
                    continue;
                }

                if (!validate_element(alt->context->elements[k], grammar, rule->context->name)) {
                    valid = false;
                }
            }
        }

        // Validate list-like rules
        if (!validate_list_rule(rule, grammar)) {
            valid = false;
        }
    }

    return valid;
}

// Strict mode validation - more thorough checks
bool grammar_validate_strict_impl(Grammar* grammar) {
    bool const valid = grammar_validate_impl(grammar);

    // Additional strict checks
    for (int i = 0; i < grammar->context->rule_count; i++) {
        GrammarRule* rule = grammar->context->rules[i];
        if (!rule) continue;

        // Check for first set conflicts
        if (!check_first_set_conflicts(rule, grammar)) {
            // This is a warning, not an error in non-strict mode
        }

        // Check for unreachable alternatives
        // (alternatives that can never be selected)
        if (rule->context->alt_count > 1) {
            for (int j = 1; j < rule->context->alt_count; j++) {
                Alternative const* alt = rule->context->alternatives[j];
                if (alt->context->element_count == 0) {
                    // Empty alternative should usually be last
                    if (j < rule->context->alt_count - 1) {
                        fprintf(stderr, "Warning: Rule %s has empty alternative "
                               "at position %d (not last) - may be unreachable\n",
                               rule->context->name, j);
                    }
                }
            }
        }

        // Check for left recursion (already computed in grammar_compute_sets)
        const GrammarRuleContext* context = rule_context(rule);
        if (context && context->is_left_recursive) {
            fprintf(stderr, "Warning: Rule %s is left-recursive "
                   "(may cause issues with LL(*) parser)\n", rule->context->name);
        }
    }

    return valid;
}

static void grammar_graph_visit_rule(Grammar* grammar, int rule_id,
                                     unsigned char* state,
                                     GrammarGraphReport* report);

struct GrammarChildShape {
    int minimum;
    int maximum;
    bool unbounded;
};

static GrammarChildShape grammar_element_child_shape(const RuleElement* element) {
    GrammarChildShape shape = {0, 0, false};
    if (!element) {
        return shape;
    }

    switch (element->context->type) {
        case ElementType::TOKEN:
            return shape;
        case ElementType::RULE_REF:
            shape.minimum = 1;
            shape.maximum = 1;
            return shape;
        case ElementType::OPTIONAL:
            shape = grammar_element_child_shape(element->context->sub_element);
            shape.minimum = 0;
            return shape;
        case ElementType::STAR:
            shape = grammar_element_child_shape(element->context->sub_element);
            shape.minimum = 0;
            shape.unbounded = shape.maximum > 0 || shape.unbounded;
            return shape;
        case ElementType::PLUS:
            shape = grammar_element_child_shape(element->context->sub_element);
            shape.unbounded = shape.maximum > 0 || shape.unbounded;
            return shape;
        case ElementType::SEQUENCE: {
            GrammarChildShape total = {0, 0, false};
            for (int i = 0; i < element->context->sub_count; ++i) {
                GrammarChildShape const child =
                    grammar_element_child_shape(element->context->sub_elements[i]);
                total.minimum += child.minimum;
                total.maximum += child.maximum;
                total.unbounded = total.unbounded || child.unbounded;
            }
            return total;
        }
        case ElementType::CHOICE: {
            if (element->context->sub_count < 1) {
                return shape;
            }
            GrammarChildShape const first = grammar_element_child_shape(element->context->sub_elements[0]);
            shape = first;
            for (int i = 1; i < element->context->sub_count; ++i) {
                GrammarChildShape const child =
                    grammar_element_child_shape(element->context->sub_elements[i]);
                shape.minimum = std::min(child.minimum, shape.minimum);
                shape.maximum = std::max(child.maximum, shape.maximum);
                shape.unbounded = shape.unbounded || child.unbounded;
            }
            return shape;
        }
    }
    return shape;
}

static GrammarChildShape grammar_alternative_child_shape(const Alternative* alt) {
    GrammarChildShape total = {0, 0, false};
    if (!alt) return total;
    for (int i = 0; i < alt->context->element_count; ++i) {
        GrammarChildShape const child = grammar_element_child_shape(alt->context->elements[i]);
        total.minimum += child.minimum;
        total.maximum += child.maximum;
        total.unbounded = total.unbounded || child.unbounded;
    }
    return total;
}

static void grammar_classify_alternative(const GrammarRule* rule,
                                         const Alternative* alt, int alt_index,
                                         GrammarGraphReport* report) {
    if (!alt || alt->context->element_count < 1) {
        return;
    }

    if (rule && grammar_rule_direct_action_impl(rule)) {
        report->ast_owner_alternative_count++;
        return;
    }

    GrammarChildShape const shape = grammar_alternative_child_shape(alt);
    bool valid_owner = true;
    switch (alternative_ownership_impl(alt)) {
        case GrammarAlternativeOwnership::AST:
            valid_owner = static_cast<bool>(alternative_action_impl(alt));
            if (valid_owner) report->ast_owner_alternative_count++;
            break;
        case GrammarAlternativeOwnership::LIST:
            valid_owner = static_cast<bool>(alternative_action_impl(alt));
            if (valid_owner) report->list_owner_alternative_count++;
            break;
        case GrammarAlternativeOwnership::INFERRED:
            if (!alternative_action_impl(alt) && shape.maximum == 0 && !shape.unbounded) {
                report->token_only_alternative_count++;
            } else if (!alternative_action_impl(alt) && shape.maximum <= 1 && !shape.unbounded) {
                report->passthrough_alternative_count++;
            } else {
                valid_owner = false;
            }
            break;
    }

    if (!valid_owner) {
        int const report_index = report->unowned_alternative_count;
        if (report_index < 64) {
            report->unowned_rule_ids[report_index] = rule ? rule->context->rule_id : -1;
            report->unowned_alternative_indices[report_index] = alt_index;
        }
        if (report->first_unowned_rule_id < 0) {
            report->first_unowned_rule_id = rule ? rule->context->rule_id : -1;
            report->first_unowned_alternative_index = alt_index;
        }
        report->unowned_alternative_count++;
    }
}

static void grammar_graph_visit_element(Grammar* grammar, RuleElement* element,
                                        unsigned char* state,
                                        GrammarGraphReport* report) {
    if (!element) {
        report->invalid_reference_count++;
        return;
    }

    switch (element->context->type) {
        case ElementType::TOKEN:
            return;
        case ElementType::RULE_REF: {
            GrammarRule const* target = grammar_get_rule_impl(grammar, element->context->rule_id);
            if (!target) {
                if (report->first_invalid_reference_rule_id < 0) {
                    report->first_invalid_reference_rule_id = element->context->rule_id;
                }
                report->invalid_reference_count++;
                return;
            }
            if (state[element->context->rule_id] == 1) {
                report->recursive_cycle_count++;
                return;
            }
            if (state[element->context->rule_id] == 0) {
                grammar_graph_visit_rule(grammar, element->context->rule_id, state, report);
            }
            return;
        }
        case ElementType::OPTIONAL:
        case ElementType::STAR:
        case ElementType::PLUS:
            grammar_graph_visit_element(grammar, element->context->sub_element, state, report);
            return;
        case ElementType::SEQUENCE:
        case ElementType::CHOICE:
            if (element->context->sub_count < 1 || !element->context->sub_elements) {
                report->invalid_reference_count++;
                return;
            }
            for (int i = 0; i < element->context->sub_count; ++i) {
                grammar_graph_visit_element(grammar, element->context->sub_elements[i], state, report);
            }
            return;
    }

    report->invalid_reference_count++;
}

static void grammar_graph_visit_rule(Grammar* grammar, int rule_id,
                                     unsigned char* state,
                                     GrammarGraphReport* report) {
    GrammarRule const* rule = grammar_get_rule_impl(grammar, rule_id);
    if (!rule) {
        if (report->first_invalid_reference_rule_id < 0) {
            report->first_invalid_reference_rule_id = rule_id;
        }
        report->invalid_reference_count++;
        return;
    }

    state[rule_id] = 1;
    report->reachable_rule_count++;

    if (rule->context->alt_count < 1 || !rule->context->alternatives) {
        if (report->first_empty_rule_id < 0) {
            report->first_empty_rule_id = rule_id;
        }
        report->empty_rule_count++;
    } else {
        for (int alt_index = 0; alt_index < rule->context->alt_count; ++alt_index) {
            Alternative const* alt = rule->context->alternatives[alt_index];
            if (!alt || alt->context->element_count < 1 || !alt->context->elements) {
                if (alt && alternative_label_impl(alt) &&
                    strcmp(alternative_label_impl(alt), "epsilon") == 0) {
                    report->epsilon_alternative_count++;
                    continue;
                }
                if (report->first_empty_alternative_rule_id < 0) {
                    report->first_empty_alternative_rule_id = rule_id;
                }
                report->empty_alternative_count++;
                continue;
            }
            grammar_classify_alternative(rule, alt, alt_index, report);
            for (int element_index = 0; element_index < alt->context->element_count; ++element_index) {
                grammar_graph_visit_element(grammar, alt->context->elements[element_index], state, report);
            }
        }
    }

    state[rule_id] = 2;
}

bool grammar_analyze_graph_impl(Grammar* grammar, int root_rule_id,
                           GrammarGraphReport* report) {
    if (!grammar || !grammar->context || !report || root_rule_id < 0 ||
        root_rule_id >= grammar->context->rule_count || !grammar_get_rule_impl(grammar, root_rule_id)) {
        return false;
    }

    memset(report, 0, sizeof(*report));
    report->root_rule_id = root_rule_id;
    report->first_unreachable_rule_id = -1;
    report->first_invalid_reference_rule_id = -1;
    report->first_empty_rule_id = -1;
    report->first_empty_alternative_rule_id = -1;
    report->first_unowned_rule_id = -1;
    report->first_unowned_alternative_index = -1;

    unsigned char* state = static_cast<unsigned char*>(
        arena_alloc(grammar->context->arena, sizeof(unsigned char) * grammar->context->rule_count));
    if (!state) {
        return false;
    }
    memset(state, 0, sizeof(unsigned char) * grammar->context->rule_count);

    for (int rule_id = 0; rule_id < grammar->context->rule_count; ++rule_id) {
        if (grammar->context->rules[rule_id]) {
            report->registered_rule_count++;
        }
    }

    grammar_graph_visit_rule(grammar, root_rule_id, state, report);

    for (int rule_id = 0; rule_id < grammar->context->rule_count; ++rule_id) {
        if (grammar->context->rules[rule_id] && state[rule_id] == 0) {
            if (report->first_unreachable_rule_id < 0) {
                report->first_unreachable_rule_id = rule_id;
            }
            report->unreachable_rule_count++;
        }
    }

    report->is_complete = report->registered_rule_count == report->reachable_rule_count &&
                          report->unreachable_rule_count == 0 &&
                          report->invalid_reference_count == 0 &&
                          report->empty_rule_count == 0 &&
                          report->empty_alternative_count == 0 &&
                          report->unowned_alternative_count == 0;
    return true;
}

bool grammar_validate_reachability_impl(Grammar* grammar, int root_rule_id) {
    GrammarGraphReport report;
    return grammar_analyze_graph_impl(grammar, root_rule_id, &report) && report.is_complete;
}

// Get validation errors as a list
const char* grammar_get_validation_errors_impl(void) {
    static char error_buf[4096];
    error_buf[0] = '\0';

    ValidationError const* err = validation_errors;
    int offset = 0;

    while (err && offset < 4000) {
        int const written =
            snprintf(error_buf + offset, sizeof(error_buf) - offset, "- %s (alt %d, elem %d): %s\n",
                     err->rule_name, err->alt_index, err->element_index, err->message);
        if (written > 0) offset += written;
        err = err->next;
    }

    return error_buf;
}

// ============================================================================
// Pretty Printing
// ============================================================================

static const char* token_type_name(GrammarTokenKind type) {
    // GrammarTokenKind is the canonical lexer enum; keep pretty printing on
    // the C++ implementation path instead of round-tripping through the C ABI.
    return vj::lexer::token_type_name_impl(type).data();
}

void element_print_impl(RuleElement* element) {
    switch (element->context->type) {
        case ElementType::TOKEN:
            if (element->context->token_text) {
                printf("'%s'", element->context->token_text);
            } else {
                printf("%s", token_type_name(element->context->token_type));
            }
            break;

        case ElementType::RULE_REF:
            if (element->context->rule_ptr) {
                printf("%s", grammar_rule_name_impl(element->context->rule_ptr));
            } else {
                printf("rule_%d", element->context->rule_id);
            }
            break;

        case ElementType::OPTIONAL:
            element_print_impl(element->context->sub_element);
            printf("?");
            break;

        case ElementType::STAR:
            element_print_impl(element->context->sub_element);
            printf("*");
            break;

        case ElementType::PLUS:
            element_print_impl(element->context->sub_element);
            printf("+");
            break;

        case ElementType::SEQUENCE:
            printf("(");
            for (int i = 0; i < element->context->sub_count; i++) {
                if (i > 0) printf(" ");
                element_print_impl(element->context->sub_elements[i]);
            }
            printf(")");
            break;

        case ElementType::CHOICE:
            printf("(");
            for (int i = 0; i < element->context->sub_count; i++) {
                if (i > 0) printf(" | ");
                element_print_impl(element->context->sub_elements[i]);
            }
            printf(")");
            break;
    }
}

void alternative_print_impl(Alternative* alt) {
    for (int i = 0; i < alt->context->element_count; i++) {
        if (i > 0) printf(" ");
        element_print_impl(alt->context->elements[i]);
    }
    if (alternative_label_impl(alt)) {
        printf("  # %s", alternative_label_impl(alt));
    }
}

void rule_print_impl(GrammarRule* rule) {
    printf("%s\n", rule->context->name);
    for (int i = 0; i < rule->context->alt_count; i++) {
        printf("  %s ", i == 0 ? ":" : "|");
        alternative_print_impl(rule->context->alternatives[i]);
        printf("\n");
    }
    printf("  ;\n");
}

void grammar_print_impl(Grammar* grammar) {
    printf("grammar {\n\n");
    for (int i = 0; i < grammar->context->rule_count; i++) {
        if (!grammar->context->rules[i]) continue;  // Skip nullptr entries
        rule_print_impl(grammar->context->rules[i]);
        printf("\n");
    }
    printf("}\n");
}

}  // namespace vj::parser
