/**
 * @file token_stream.hpp
 * @brief Buffered token stream with arbitrary lookahead for LL(*) parsing
 * @author VJ Language Team
 * @version 0.1.0
 * @date 2026
 * 
 * This module provides a buffered token stream interface that supports
 * arbitrary lookahead, marking, and rewinding - essential for LL(*) parsing.
 * 
 * Key features:
 * - Arbitrary lookahead: LA(k) for any k
 * - Mark/rewind: Save and restore parser position
 * - Efficient buffering: Only fetch tokens as needed
 * - Thread-safe markers: Multiple save points supported
 */

#ifndef VJ_TOKEN_STREAM_HPP
#define VJ_TOKEN_STREAM_HPP

#include "token.hpp"
#include "lexer.hpp"
#include "vj/arena.hpp"
#include "preprocessor.hpp"
#include <stddef.h>
#include <stdbool.h>

// ============================================================================
// Token Stream Types
// ============================================================================

/**
 * @brief Initial buffer capacity for token stream
 */
#define TOKEN_STREAM_INITIAL_CAPACITY 256

/**
 * @brief Initial capacity for the marker stack
 */
#define TOKEN_STREAM_INITIAL_MARKER_CAPACITY 32

/**
 * @brief Extra tokens to prefetch on buffer miss (improves LA(k) cache hits)
 */
#define TOKEN_STREAM_PREFETCH 32

/**
 * @brief Buffered token stream with lookahead support
 * 
 * The token stream maintains a circular buffer of tokens and fetches
 * from the lexer on demand. It supports arbitrary lookahead and
 * backtracking through mark/rewind operations.
 */
struct TokenStreamContext;

struct TokenStream {
    Token* buffer;              /**< Circular token buffer */
    size_t position;            /**< Current position in stream (absolute) */
    /** Remaining buffer/ownership state is parser-private in TokenStreamContext. */
    TokenStreamContext* context; /**< Token-stream-private C++ state */
    
};

// ============================================================================
// Token Stream API
// ============================================================================

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Create a new token stream
 * 
 * @param lexer Initialized lexer to read tokens from
 * @param arena Memory arena for allocations
 * @return Newly created token stream, or NULL on failure
 * 
 * @code
 * TokenStream* stream = token_stream_create(lexer, arena);
 * Token* token = token_stream_LA(stream, 1);
 * token_stream_consume(stream);
 * token_stream_destroy(stream);
 * @endcode
 */
TokenStream* token_stream_create(Lexer* lexer, Arena* arena);
TokenStream* token_stream_create_with_preprocessor(Lexer* lexer, Arena* arena, Preprocessor* pp);

/**
 * @brief Initialize a pre-allocated token stream
 * 
 * @param stream Token stream to initialize
 * @param lexer Initialized lexer to read tokens from
 * @param arena Memory arena for allocations
 * @return true on success, false on failure
 */
bool token_stream_init(TokenStream* stream, Lexer* lexer, Arena* arena);
bool token_stream_init_with_preprocessor(TokenStream* stream, Lexer* lexer, Arena* arena,
                                         Preprocessor* pp);

/**
 * @brief Destroy a token stream and free resources
 * 
 * @param stream Token stream to destroy
 */
void token_stream_destroy(TokenStream* stream);

/**
 * @brief Destroy contents but not the stream struct itself
 * 
 * @param stream Token stream whose contents to destroy
 */
void token_stream_destroy_contents(TokenStream* stream);

/**
 * @brief Look ahead k tokens without consuming
 * 
 * @param stream Token stream
 * @param k Number of tokens to look ahead (1 = current token, 2 = next, etc.)
 * @return Pointer to the k-th token ahead, or NULL on error
 * 
 * @note LA(1) returns the current token, LA(2) the next token, etc.
 * @note Returns EOF token if past end of input
 * 
 * @code
 * Token* current = token_stream_LA(stream, 1);
 * Token* next = token_stream_LA(stream, 2);
 * if (current->type == TOKEN_IDENTIFIER && next->type == TOKEN_LPAREN) {
 *     // Function call
 * }
 * @endcode
 */
Token* token_stream_LA(TokenStream* stream, int k);

/**
 * @brief Get the current token (equivalent to LA(1))
 * 
 * @param stream Token stream
 * @return Pointer to current token
 */
Token* token_stream_current(TokenStream* stream);

/**
 * @brief Consume the current token and advance to next
 * 
 * @param stream Token stream
 * 
 * @code
 * if (token_stream_LA(stream, 1)->type == TOKEN_SEMICOLON) {
 *     token_stream_consume(stream);
 * }
 * @endcode
 */
void token_stream_consume(TokenStream* stream);

/**
 * @brief Mark the current position for later rewind
 * 
 * @param stream Token stream
 * @return Marker index (>= 0 on success, -1 on failure)
 * 
 * @note Markers must be released with token_stream_release() when done
 * @note Marker storage grows on demand with parser speculation depth
 * 
 * @code
 * int marker = token_stream_mark(stream);
 * if (try_parse_expr(stream)) {
 *     token_stream_release(stream, marker);
 * } else {
 *     token_stream_rewind(stream, marker);
 * }
 * @endcode
 */
int token_stream_mark(TokenStream* stream);

/**
 * @brief Rewind to a previously marked position
 * 
 * @param stream Token stream
 * @param marker Marker returned by token_stream_mark()
 * 
 * @note After rewinding, the marker is automatically released
 */
void token_stream_rewind(TokenStream* stream, int marker);

/**
 * @brief Release a marker without rewinding
 * 
 * @param stream Token stream
 * @param marker Marker returned by token_stream_mark()
 * 
 * @note Should be called when speculative parsing succeeds
 */
void token_stream_release(TokenStream* stream, int marker);

/**
 * @brief Seek to an absolute position in the stream
 * 
 * @param stream Token stream
 * @param position Absolute position to seek to
 * @return true on success, false if position is invalid
 * 
 * @note Position must be >= min_position (determined by active markers)
 */
bool token_stream_seek(TokenStream* stream, size_t position);

/**
 * @brief Get the current absolute position
 * 
 * @param stream Token stream
 * @return Current absolute position
 */
size_t token_stream_position(const TokenStream* stream);

/**
 * @brief Check if at end of input
 * 
 * @param stream Token stream
 * @return true if current token is EOF
 */
bool token_stream_is_eof(const TokenStream* stream);

/**
 * @brief Get the number of tokens currently buffered
 * 
 * @param stream Token stream
 * @return Number of tokens in buffer
 */
size_t token_stream_size(const TokenStream* stream);

/**
 * @brief Reset the stream to beginning
 * 
 * @param stream Token stream
 * 
 * @note This only works if all tokens are still buffered
 * @note Fails if tokens have been released due to marker cleanup
 */
bool token_stream_reset(TokenStream* stream);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif // VJ_TOKEN_STREAM_H
