/**
 * @file error_suggest.hpp
 * @brief Syntax error suggestion system for vjlanguage parser
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * This module provides intelligent suggestions for fixing common syntax errors.
 * It analyzes the parser context and token patterns to provide helpful hints.
 */

#ifndef VJ_ERROR_SUGGEST_HPP
#define VJ_ERROR_SUGGEST_HPP

#include "token.hpp"
#include <stdbool.h>
#include <stddef.h>

// ============================================================================
// Error Categories
// ============================================================================

/**
 * @brief Categories of syntax errors for suggestion lookup
 */
enum ErrorCategory : int {
    ERROR_CAT_MISSING_TOKEN,      // Missing expected token
    ERROR_CAT_UNEXPECTED_TOKEN,   // Unexpected token encountered
    ERROR_CAT_MISMATCHED_PAIR,    // Unmatched delimiter pair
    ERROR_CAT_INVALID_SYNTAX,     // General syntax error
    ERROR_CAT_CONTEXT_ERROR,      // Context-dependent error (e.g., break outside loop)
    ERROR_CAT_TYPO,               // Likely typo or similar token confusion
};

/**
 * @brief Suggestion confidence level
 */
enum SuggestionConfidence : int {
    CONFIDENCE_LOW = 1,           // May not be accurate
    CONFIDENCE_MEDIUM = 2,        // Reasonably confident
    CONFIDENCE_HIGH = 3,          // Very likely correct
};

// ============================================================================
// Suggestion Result
// ============================================================================

/**
 * @brief Maximum length of a suggestion message
 */
#define SUGGESTION_MAX_LENGTH 256

/**
 * @brief Maximum number of suggestions for a single error
 */
#define MAX_SUGGESTIONS 3

/**
 * @brief A single error suggestion
 */
struct ErrorSuggestion {
    char message[SUGGESTION_MAX_LENGTH];  // Suggestion text
    SuggestionConfidence confidence;       // How confident we are
    bool has_fix;                          // Whether we have an automatic fix
    const char* fix_text;                  // Text to insert/replace (if has_fix)
};

/**
 * @brief Result containing multiple possible suggestions
 */
struct SuggestionResult {
    ErrorSuggestion suggestions[MAX_SUGGESTIONS];
    size_t count;                          // Number of suggestions
    ErrorCategory category;                // Error category
};

// ============================================================================
// Suggestion Context
// ============================================================================

/**
 * @brief Context for generating suggestions
 */
struct SuggestionContext {
    VJTokenType expected;           // What token was expected
    VJTokenType found;              // What token was actually found
    VJTokenType previous;           // The previous token
    const char* found_lexeme;     // Lexeme of the found token
    size_t found_length;          // Length of found lexeme
    int loop_depth;               // Current loop nesting depth
    int func_depth;               // Current function nesting depth
    bool in_expression;           // Currently parsing an expression
    bool at_statement_start;      // At the start of a statement
};

// ============================================================================
// Suggestion API
// ============================================================================

extern "C" {

/**
 * @brief Initialize suggestion context with default values
 * 
 * @param ctx Context to initialize
 */
void suggestion_context_init(SuggestionContext* ctx);

/**
 * @brief Get suggestions for a missing token error
 * 
 * Called when parser_consume fails because expected token is not present.
 * 
 * @param ctx Context describing the error situation
 * @param result Output for suggestions
 */
void suggest_for_missing_token(const SuggestionContext* ctx, SuggestionResult* result);

/**
 * @brief Get suggestions for an unexpected token error
 * 
 * Called when an unexpected token is encountered.
 * 
 * @param ctx Context describing the error situation
 * @param result Output for suggestions
 */
void suggest_for_unexpected_token(const SuggestionContext* ctx, SuggestionResult* result);

/**
 * @brief Get suggestions for context-dependent errors
 * 
 * E.g., break outside loop, return outside function.
 * 
 * @param ctx Context describing the error situation
 * @param error_code Specific error code
 * @param result Output for suggestions
 */
void suggest_for_context_error(const SuggestionContext* ctx, int error_code, SuggestionResult* result);

/**
 * @brief Get suggestion for a general parsing error
 * 
 * Analyzes context to provide best possible suggestion.
 * 
 * @param ctx Context describing the error situation
 * @param error_message Original error message
 * @param result Output for suggestions
 */
void suggest_for_error(const SuggestionContext* ctx, const char* error_message, SuggestionResult* result);

// ============================================================================
// Common Error Patterns
// ============================================================================

/**
 * @brief Check if token looks like a typo of another
 * 
 * @param found The token type found
 * @param found_lexeme The lexeme of found token
 * @param found_length Length of found lexeme
 * @param expected The expected token type
 * @return true if likely a typo
 */
bool is_likely_typo(VJTokenType found, const char* found_lexeme, size_t found_length, 
                    VJTokenType expected);

/**
 * @brief Get the matching closing delimiter for an opening one
 * 
 * @param opening Opening delimiter token type
 * @return Closing delimiter type, or TOKEN_ERROR if not a delimiter
 */
VJTokenType get_matching_delimiter(VJTokenType opening);

/**
 * @brief Check if two token types are commonly confused
 * 
 * @param a First token type
 * @param b Second token type
 * @return true if commonly confused
 */
bool are_commonly_confused(VJTokenType a, VJTokenType b);

/**
 * @brief Get human-readable name for a token type
 * 
 * More user-friendly than token_type_to_string.
 * 
 * @param type Token type
 * @return Human-readable name
 */
const char* token_friendly_name(VJTokenType type);

// ============================================================================
// Suggestion Formatting
// ============================================================================

/**
 * @brief Format a suggestion for display
 * 
 * @param suggestion The suggestion to format
 * @param buffer Output buffer
 * @param buffer_size Size of output buffer
 * @return Number of characters written
 */
size_t format_suggestion(const ErrorSuggestion* suggestion, char* buffer, size_t buffer_size);

/**
 * @brief Format all suggestions in a result
 * 
 * @param result The suggestion result
 * @param buffer Output buffer
 * @param buffer_size Size of output buffer
 * @return Number of characters written
 */
size_t format_suggestions(const SuggestionResult* result, char* buffer, size_t buffer_size);

}  // extern "C"

#endif // VJ_ERROR_SUGGEST_H
