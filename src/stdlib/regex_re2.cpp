/**
 * @file regex_re2.cpp
 * @brief RE2-backed implementation of the vj_regex_* public API.
 *
 * Compiled and linked only when -DVJ_USE_RE2 is set.
 * Provides the same C ABI as the NFA engine in regex.c so callers never
 * need to change.
 */

#ifdef VJ_USE_RE2

#include "vj/regex.hpp"
#include "vj/regex_stdlib_impl.hpp"
#include "vj/collections.hpp"
#include "vj/value.hpp"

#include "re2/re2.h"

#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// ============================================================================
// Internal helpers
// ============================================================================

/* Build RE2::Options from VjRegexFlags */
static RE2::Options make_re2_options(uint32_t flags) {
    RE2::Options opts;
    opts.set_log_errors(false);
    if (flags & VJ_REGEX_IGNORE_CASE)
        opts.set_case_sensitive(false);
    if (flags & VJ_REGEX_DOTALL)
        opts.set_dot_nl(true);
    if (flags & VJ_REGEX_MULTILINE)
        opts.set_one_line(false);
    return opts;
}

/* Each compiled VjRegex stores a heap-allocated RE2 in ->compiled */
static inline RE2* get_re2(const VjRegex* r) {
    return static_cast<RE2*>(r->compiled);
}

// ============================================================================
// Public API — extern "C" so C code can call directly
// ============================================================================

#include "../utils/vj_alloc.hpp"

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

VjRegex* vj_regex_compile(const char* pattern, uint32_t flags) {
    if (!pattern)
        return nullptr;

    VjRegex* regex = static_cast<VjRegex*>(vj_heap_calloc(1, sizeof(VjRegex)));
    if (!regex)
        return nullptr;

    regex->pattern = vj_heap_strdup(pattern);
    regex->pattern_len = strlen(pattern);
    regex->flags = flags;

    RE2::Options opts = make_re2_options(flags);
    RE2* re2 = new (std::nothrow) RE2(pattern, opts);

    if (!re2 || !re2->ok()) {
        if (re2) {
            regex->error = vj_heap_strdup(re2->error().c_str());
            delete re2;
        }
        /* compiled stays NULL — callers check vj_regex_error() */
        return regex;
    }

    regex->compiled = re2;
    return regex;
}

void vj_regex_free(VjRegex* regex) {
    if (!regex)
        return;
    vj_heap_free(regex->pattern);
    vj_heap_free(regex->error);
    delete get_re2(regex); /* safe even if compiled == NULL (delete nullptr is a no-op) */
    vj_heap_free(regex);
}

const char* vj_regex_error(const VjRegex* regex) {
    return regex ? regex->error : nullptr;
}

bool vj_regex_test(const VjRegex* regex, const char* str) {
    if (!regex || !regex->compiled || !str)
        return false;
    return RE2::PartialMatch(str, *get_re2(regex));
}

bool vj_regex_match(const VjRegex* regex, const char* str, VjMatch* match) {
    if (!regex || !regex->compiled || !str)
        return false;

    RE2* re = get_re2(regex);
    re2::StringPiece input(str);

    /* Up to 10 capture groups + the whole-match slot (index 0) */
    int ngroups = re->NumberOfCapturingGroups() + 1;
    if (ngroups > 11)
        ngroups = 11;

    std::vector<re2::StringPiece> submatch(ngroups);
    bool ok = re->Match(input, 0, (int)input.size(), RE2::UNANCHORED, submatch.data(), ngroups);
    if (!ok)
        return false;

    if (match) {
        match->start = submatch[0].data();
        match->length = submatch[0].size();
        match->group_count = static_cast<size_t>(ngroups - 1);
        for (int i = 1; i < ngroups && i <= 10; i++) {
            match->groups[i - 1].start = submatch[i].data();
            match->groups[i - 1].length = submatch[i].size();
        }
    }
    return true;
}

static VjArray* list_to_array_and_free(VjList* list) {
    if (!list)
        return nullptr;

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

VjArray* vj_regex_find_all(const VjRegex* regex, const char* str) {
    VjList* results = vj_list_new(8);
    if (!regex || !regex->compiled || !str || !results)
        return list_to_array_and_free(results);

    RE2* re = get_re2(regex);
    std::string text(str);
    size_t pos = 0;

    while (pos <= text.size()) {
        re2::StringPiece whole(text);
        re2::StringPiece match;
        const bool ok = re->Match(whole, static_cast<int>(pos), static_cast<int>(text.size()),
                                  RE2::UNANCHORED, &match, 1);
        if (!ok)
            break;

        const size_t begin = static_cast<size_t>(match.data() - text.data());
        const size_t end = begin + match.size();

        if (match.empty()) {
            // Avoid infinite loop on empty matches.
            if (pos >= text.size())
                break;
            pos++;
            continue;
        }

        std::string s(match.data(), match.size());
        vj_list_push(results, vj_string_value(s.c_str()));

        pos = end;
    }
    return list_to_array_and_free(results);
}

char* vj_regex_replace(const VjRegex* regex, const char* str, const char* replacement) {
    if (!regex || !regex->compiled || !str || !replacement)
        return nullptr;

    std::string s(str);
    RE2::Replace(&s, *get_re2(regex), replacement);
    return vj_heap_strdup(s.c_str());
}

char* vj_regex_replace_all(const VjRegex* regex, const char* str, const char* replacement) {
    if (!regex || !regex->compiled || !str || !replacement)
        return nullptr;

    std::string s(str);
    RE2::GlobalReplace(&s, *get_re2(regex), replacement);
    return vj_heap_strdup(s.c_str());
}

VjArray* vj_regex_split(const VjRegex* regex, const char* str) {
    VjList* results = vj_list_new(8);
    if (!regex || !regex->compiled || !str || !results)
        return list_to_array_and_free(results);

    RE2* re = get_re2(regex);
    std::string text(str);
    size_t pos = 0;
    size_t last_end = 0;

    while (pos <= text.size()) {
        re2::StringPiece whole(text);
        re2::StringPiece match;
        const bool ok = re->Match(whole, static_cast<int>(pos), static_cast<int>(text.size()),
                                  RE2::UNANCHORED, &match, 1);
        if (!ok)
            break;

        const size_t begin = static_cast<size_t>(match.data() - text.data());
        const size_t end = begin + match.size();

        if (match.empty()) {
            if (pos >= text.size())
                break;
            pos++;
            continue;
        }

        std::string part = text.substr(last_end, begin - last_end);
        vj_list_push(results, vj_string_value(part.c_str()));

        last_end = end;
        pos = end;
    }

    // Remaining tail (may be empty string).
    std::string tail = text.substr(last_end);
    vj_list_push(results, vj_string_value(tail.c_str()));

    return list_to_array_and_free(results);
}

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

#endif /* VJ_USE_RE2 */
