/**
 * @file regex.h
 * @brief Regular expression library for VJ language
 *
 * Provides pattern matching using a simple regex engine.
 * Supports basic regex features:
 * - Character classes: [abc], [^abc], [a-z], \d, \w, \s
 * - Quantifiers: *, +, ?, {n}, {n,}, {n,m}
 * - Anchors: ^, $
 * - Alternation: |
 * - Groups: ()
 * - Escapes: \., \\, etc.
 */

#ifndef VJ_REGEX_HPP
#define VJ_REGEX_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "vj/value.hpp"
#include "vj/collections.hpp"

// ============================================================================
// Forward Declarations
// ============================================================================

struct VjVM;
struct VjRegex;
struct VjMatch;

// ============================================================================
// Regex Compilation
// ============================================================================

/**
 * Regex flags.
 */
enum VjRegexFlags : int {
    VJ_REGEX_NONE        = 0,
    VJ_REGEX_IGNORE_CASE = 1 << 0,  /**< Case-insensitive matching */
    VJ_REGEX_MULTILINE   = 1 << 1,  /**< ^ and $ match line boundaries */
    VJ_REGEX_DOTALL      = 1 << 2,  /**< . matches newlines */
    VJ_REGEX_GLOBAL      = 1 << 3,  /**< Find all matches */
};

/**
 * Compiled regex pattern.
 */
struct VjRegex {
    char* pattern;           /**< Original pattern string */
    size_t pattern_len;      /**< Pattern length */
    uint32_t flags;          /**< Regex flags */
    void* compiled;          /**< Internal compiled form */
    char* error;             /**< Error message if compilation failed */
};

struct VjMatchGroup {
    const char* start;
    size_t length;
};

/**
 * Match result.
 */
struct VjMatch {
    const char* start;       /**< Start of match in input */
    size_t length;           /**< Length of match */
    size_t group_count;      /**< Number of capture groups */
    VjMatchGroup groups[10]; /**< Capture groups (max 10) */
};

/**
 * Compile a regex pattern.
 * @param pattern The regex pattern string
 * @param flags Regex flags
 * @return Compiled regex, or NULL on error
 */
VjRegex* vj_regex_compile(const char* pattern, uint32_t flags);

/**
 * Free a compiled regex.
 */
void vj_regex_free(VjRegex* regex);

/**
 * Get the error message from a failed compilation.
 */
const char* vj_regex_error(const VjRegex* regex);

// ============================================================================
// Matching
// ============================================================================

/**
 * Test if the regex matches the string.
 * @param regex Compiled regex
 * @param str String to match against
 * @return true if the pattern matches anywhere in the string
 */
bool vj_regex_test(const VjRegex* regex, const char* str);

/**
 * Find the first match in the string.
 * @param regex Compiled regex
 * @param str String to search
 * @param match Output match result
 * @return true if a match was found
 */
bool vj_regex_match(const VjRegex* regex, const char* str, VjMatch* match);

/**
 * Find all matches in the string.
 * @param regex Compiled regex
 * @param str String to search
 * @return Array of match strings
 */
VjArray* vj_regex_find_all(const VjRegex* regex, const char* str);

/**
 * Replace first match in string.
 * @param regex Compiled regex
 * @param str Input string
 * @param replacement Replacement string
 * @return New string with replacement, or NULL on error
 */
char* vj_regex_replace(const VjRegex* regex, const char* str, const char* replacement);

/**
 * Replace all matches in string.
 * @param regex Compiled regex
 * @param str Input string
 * @param replacement Replacement string
 * @return New string with all replacements, or NULL on error
 */
char* vj_regex_replace_all(const VjRegex* regex, const char* str, const char* replacement);

/**
 * Split string by regex pattern.
 * @param regex Compiled regex
 * @param str String to split
 * @return Array of substrings
 */
VjArray* vj_regex_split(const VjRegex* regex, const char* str);

// ============================================================================
// Stdlib Registration
// ============================================================================

/**
 * Register regex library functions with VM.
 */
void vj_stdlib_register_regex(VjVM* vm);

// ============================================================================
// Stdlib Functions
// ============================================================================

VjValue vj_stdlib_regex_new(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_stdlib_regex_test(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_stdlib_regex_free(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_stdlib_regex_match(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_stdlib_regex_find_all(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_stdlib_regex_replace(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_stdlib_regex_replace_all(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_stdlib_regex_split(VjVM* vm, VjValue* args, int arg_count);

#endif /* VJ_REGEX_H */
