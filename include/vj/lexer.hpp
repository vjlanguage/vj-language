/**
 * @file lexer.hpp
 * @brief Lexical analyzer for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * This module provides the lexical analyzer (lexer) for vjlanguage.
 * It converts source code into a stream of tokens that can be processed
 * by the parser.
 * 
 * @see token.hpp for token definitions
 * @see llstar_parser.hpp for syntax analysis
 */

#ifndef VJ_LEXER_HPP
#define VJ_LEXER_HPP

#include "token.hpp"
#include <stdbool.h>

/**
 * @brief Lexer state structure
 * 
 * Holds the current state of the lexer during tokenization.
 * The lexer maintains pointers to track position in the source code
 * and provides line/column information for error reporting.
 */
struct Lexer {
    const char* source;         /**< Pointer to the beginning of source code */
    const char* start;          /**< Pointer to start of current token */
    const char* current;        /**< Current position in source code */
    size_t line;                /**< Current line number (1-based) */
    size_t column;              /**< Current column number (1-based) */
    VJTokenType last_token_type;  /**< Type of the last token scanned */
    bool had_error;             /**< Error flag for lexical errors */
    
    // String interpolation state
    int interp_depth;           /**< Nesting depth of ${} in strings (0 = not in interp) */
    char interp_quote;          /**< Quote character used for current interpolated string */
    int interp_brace_depth;     /**< Brace depth within interpolation expression */
    bool at_line_start;         /**< Whether the next token starts a physical line */
    bool layout_pending;        /**< Whether a line-ending colon opens a layout block */
    int layout_depth;           /**< Active indentation stack depth */
    int pending_dedents;        /**< Layout DEDENT tokens waiting to be emitted */
    int indent_stack[32];       /**< Four-space indentation levels */
    bool synthetic_indent[32];  /**< Internal parent baselines; never emit DEDENT */
    int line_indent;            /**< Indentation of the current physical line */
    int layout_header_indent;   /**< Parent indentation captured when a layout header ends */
    bool workflow_header_candidate; /**< Contextual workflow header before ':' */
    char interp_saved_quotes[512];
    int interp_saved_braces[512];
};

/**
 * @defgroup LexerAPI Lexer API
 * @brief Public interface for the lexer
 * @{
 */

/**
 * @brief Initialize a lexer with source code
 * 
 * @param lexer Pointer to the Lexer structure to initialize
 * @param source Null-terminated string containing the source code
 * 
 * @note The source string must remain valid for the lifetime of the lexer
 * 
 * @code
 * Lexer lexer;
 * lexer_init(&lexer, "let x = 42;");
 * @endcode
 */
void lexer_init(Lexer* lexer, const char* source);

/**
 * @brief Scan and return the next token from the source
 * 
 * @param lexer Pointer to an initialized Lexer
 * @return Token The next token in the input stream
 * 
 * @note Returns TOKEN_EOF when the end of input is reached
 * @note Returns TOKEN_ERROR for invalid tokens
 */
Token lexer_next_token(Lexer* lexer);

/**
 * @brief Continue scanning an interpolated string
 * 
 * Called by the parser after reading TOKEN_INTERP_END to continue
 * scanning the rest of the interpolated string.
 * 
 * @param lexer Pointer to the Lexer
 * @return The next token (TOKEN_STRING_PART, TOKEN_INTERP_START, or TOKEN_STRING)
 */
Token lexer_continue_string(Lexer* lexer);

/**
 * @brief Check if we're currently inside string interpolation
 * 
 * @param lexer Pointer to the Lexer
 * @return true if inside interpolation, false otherwise
 */
bool lexer_in_interpolation(const Lexer* lexer);

/**
 * @brief Check if the lexer has reached the end of input
 * 
 * @param lexer Pointer to the Lexer to check
 * @return true if at end of input, false otherwise
 */
bool lexer_is_at_end(const Lexer* lexer);

/** @} */ // end of LexerAPI group

#endif // VJ_LEXER_H
