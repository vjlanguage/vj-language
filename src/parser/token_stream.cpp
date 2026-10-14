/**
 * @file token_stream.cpp
 * @brief Buffered token stream for LL(*) parsing — C++20 compilation
 *
 * Migration of src/parser/token_stream.c (338 LOC).
 * The token-stream logic is owned by the C++ namespace; public C entrypoints
 * are isolated in token_stream_interop.cpp.
 *
 * C++20 changes vs token_stream.c:
 *  - C-style void* casts replaced with static_cast<T*>
 *  - NULL → nullptr
 *  - assert.h → cassert
 *  - string.h → cstring
 *  - stdlib.h → cstdlib
 *  - GC disabled (same as C version — Phase 6.2.13 optimization)
 */

#include "vj/parser/token_stream_impl.hpp"

#include <cassert>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include "vj/token.hpp"
#include "vj/lexer.hpp"
#include "vj/preprocessor.hpp"
#include "vj/arena.hpp"

struct TokenStreamContext {
    size_t capacity;
    size_t size;
    size_t buffer_start;
    Lexer* lexer;
    Arena* arena;
    Preprocessor* preprocessor;
    bool eof_reached;
    size_t eof_position;
    bool continue_interpolated_string;
    bool language_macro_name_expected;
    int* markers;
    int marker_count;
    int marker_capacity;
    size_t min_position;
    Token* macro_token_buf;
    size_t macro_token_count;
    size_t macro_token_pos;
    size_t macro_token_capacity;
};

namespace vj::parser {

static TokenStreamContext* stream_context(TokenStream* stream) {
    return stream ? stream->context : nullptr;
}

static const TokenStreamContext* stream_context(const TokenStream* stream) {
    return stream ? stream->context : nullptr;
}

ParserTokenView token_stream_current_view_impl(TokenStream* stream) noexcept {
    return ParserTokenView::from(token_stream_current_impl(stream));
}

const Lexer* token_stream_lexer_impl(const TokenStream* stream) noexcept {
    return stream_context(stream) ? stream_context(stream)->lexer : nullptr;
}

static Token token_stream_emit_token(TokenStream* stream, Token tok) {
    if (!stream) return tok;
    TokenStreamContext* context = stream_context(stream);
    if (context && context->language_macro_name_expected && tok.type != TOKEN_NEWLINE) {
        context->language_macro_name_expected = false;
    }
    if (context && (tok.type == TOKEN_KW_MACRO || tok.type == TOKEN_AT)) {
        context->language_macro_name_expected = true;
    }
    return tok;
}

static void token_stream_buffer_expanded_tokens_impl(TokenStream* stream, const char* expanded_text,
                                                     ParserTokenLocation loc,
                                                     bool* language_macro_name_expected) {
    TokenStreamContext* context = stream_context(stream);
    if (!context) return;
    Lexer macro_lexer;
    lexer_init(&macro_lexer, expanded_text);
    macro_lexer.line = loc.line;
    macro_lexer.column = loc.column;

    for (;;) {
        Token tok = lexer_next_token(&macro_lexer);
        if (tok.type == TOKEN_EOF) {
            break;
        }
        if (tok.type == TOKEN_NEWLINE || tok.type == TOKEN_ERROR) {
            continue;
        }

        bool const preserve_language_macro_name = (language_macro_name_expected != nullptr) &&
                                                  *language_macro_name_expected &&
                                                  tok.type == TOKEN_IDENTIFIER;
        if (language_macro_name_expected && *language_macro_name_expected &&
            tok.type != TOKEN_NEWLINE) {
            *language_macro_name_expected = false;
        }

        if (tok.type == TOKEN_IDENTIFIER && stream_context(stream)->preprocessor &&
            !preserve_language_macro_name) {
            char id_buf[256];
            size_t const id_len = tok.length < sizeof(id_buf) - 1 ? tok.length : sizeof(id_buf) - 1;
            memcpy(id_buf, tok.lexeme, id_len);
            id_buf[id_len] = '\0';

            PreprocessorMacro const* inner_macro =
                preprocessor_find_macro(stream_context(stream)->preprocessor, id_buf);
            if (inner_macro && inner_macro->is_function_like) {
                const char* mp = macro_lexer.current;
                while (*mp && (*mp == ' ' || *mp == '\t')) {
                    mp++;
                }
                if (*mp == '(') {
                    const char* arg_start = mp;
                    mp++;
                    int depth = 1;
                    while (*mp && depth > 0) {
                        if (*mp == '(') {
                            depth++;
                        } else if (*mp == ')') {
                            depth--;
                        }
                        mp++;
                    }

                    size_t const inv_len = id_len + static_cast<size_t>(mp - arg_start);
                    char* invocation = static_cast<char*>(
                        arena_alloc(stream_context(stream)->arena, inv_len + 1));
                    memcpy(invocation, id_buf, id_len);
                    memcpy(invocation + id_len, arg_start, static_cast<size_t>(mp - arg_start));
                    invocation[inv_len] = '\0';

                    char const* inner_expanded =
                        preprocessor_expand(stream_context(stream)->preprocessor, invocation);
                    if (inner_expanded) {
                        macro_lexer.current = mp;
                        macro_lexer.start = mp;
                        token_stream_buffer_expanded_tokens_impl(
                            stream, inner_expanded, loc, language_macro_name_expected);
                        continue;
                    }
                }
            } else if (inner_macro && !inner_macro->is_function_like) {
                char const* inner_expanded = preprocessor_expand(stream_context(stream)->preprocessor, id_buf);
                if (inner_expanded && strcmp(inner_expanded, id_buf) != 0) {
                    token_stream_buffer_expanded_tokens_impl(
                        stream, inner_expanded, loc, language_macro_name_expected);
                    continue;
                }
            }
        }

        tok.location = loc.to_legacy();
        if (language_macro_name_expected &&
            (tok.type == TOKEN_KW_MACRO || tok.type == TOKEN_AT)) {
            *language_macro_name_expected = true;
        }

        if (context->macro_token_count >= context->macro_token_capacity) {
            size_t const new_cap =
                context->macro_token_capacity == 0 ? 32 : context->macro_token_capacity * 2;
            Token* new_buf = static_cast<Token*>(
                arena_alloc(stream_context(stream)->arena, new_cap * sizeof(Token)));
            if (context->macro_token_buf && context->macro_token_count > 0) {
                memcpy(new_buf, context->macro_token_buf,
                       context->macro_token_count * sizeof(Token));
            }
            context->macro_token_buf = new_buf;
            context->macro_token_capacity = new_cap;
        }

        if (!context->macro_token_buf) {
            return;
        }
        context->macro_token_buf[context->macro_token_count++] = tok;
    }
}
static void token_stream_buffer_expanded_tokens(TokenStream* stream, const char* expanded_text,
                                                ParserTokenLocation loc) {
    bool language_macro_name_expected = false;
    token_stream_buffer_expanded_tokens_impl(stream, expanded_text, loc,
                                             &language_macro_name_expected);
}

namespace {
enum class MacroExpansionResult : unsigned char { NOT_EXPANDED, RETRY, TOKEN_READY };
}  // namespace

static MacroExpansionResult token_stream_expand_identifier(TokenStream* stream, Token tok,
                                                           const char* name, size_t name_len,
                                                           Token* expanded_token) {
    TokenStreamContext* context = stream_context(stream);
    if (!context) return MacroExpansionResult::NOT_EXPANDED;
    PreprocessorMacro const* macro = preprocessor_find_macro(stream_context(stream)->preprocessor, name);
    if (!macro) return MacroExpansionResult::NOT_EXPANDED;
    if (macro->is_function_like) {
        const char* src = stream_context(stream)->lexer->current;
        while (*src && (*src == ' ' || *src == '\t')) src++;
        if (*src != '(') return MacroExpansionResult::NOT_EXPANDED;
        const char* args_start = src++;
        int depth = 1;
        while (*src && depth > 0) {
            if (*src == '(') {
                depth++;
            } else if (*src == ')') {
                depth--;
            }
            src++;
        }
        size_t const args_len = static_cast<size_t>(src - args_start);
        size_t const inv_len = name_len + args_len;
        char* invocation = static_cast<char*>(arena_alloc(stream_context(stream)->arena, inv_len + 1));
        memcpy(invocation, name, name_len);
        memcpy(invocation + name_len, args_start, args_len);
        invocation[inv_len] = '\0';
        char const* expanded = preprocessor_expand(stream_context(stream)->preprocessor, invocation);
        if (!expanded || expanded[0] == '\0') return MacroExpansionResult::NOT_EXPANDED;
        stream_context(stream)->lexer->current = src;
        stream_context(stream)->lexer->start = src;
        context->macro_token_count = 0;
        context->macro_token_pos = 0;
        token_stream_buffer_expanded_tokens(
            stream, expanded, ParserTokenLocation::from_legacy(tok.location));
    } else {
        const char* macro_value = macro->value;
        if (!macro_value || macro_value[0] == '\0') return MacroExpansionResult::NOT_EXPANDED;
        context->macro_token_count = 0;
        context->macro_token_pos = 0;
        token_stream_buffer_expanded_tokens(
            stream, macro_value, ParserTokenLocation::from_legacy(tok.location));
    }
    if (context->macro_token_count == 0) return MacroExpansionResult::RETRY;
    *expanded_token = context->macro_token_buf[context->macro_token_pos++];
    if (context->macro_token_pos >= context->macro_token_count) {
        context->macro_token_pos = 0;
        context->macro_token_count = 0;
    }
    return expanded_token->type == TOKEN_ERROR ? MacroExpansionResult::RETRY
                                                : MacroExpansionResult::TOKEN_READY;
}

static Token token_stream_next_token(TokenStream* stream) {
    TokenStreamContext* context = stream_context(stream);
    for (;;) {
        if (context->macro_token_buf && context->macro_token_pos < context->macro_token_count) {
            Token const tok = context->macro_token_buf[context->macro_token_pos++];
            if (context->macro_token_pos >= context->macro_token_count) {
                context->macro_token_pos = 0;
                context->macro_token_count = 0;
            }
            if (tok.type != TOKEN_ERROR) {
                return token_stream_emit_token(stream, tok);
            }
            continue;
        }

        TokenStreamContext* context = stream_context(stream);
        Token const tok = context && context->continue_interpolated_string
                              ? lexer_continue_string(stream_context(stream)->lexer)
                              : lexer_next_token(stream_context(stream)->lexer);
        if (context) context->continue_interpolated_string = tok.type == TOKEN_INTERP_END;

        if (!stream_context(stream)->preprocessor) {
            return token_stream_emit_token(stream, tok);
        }

        if (tok.type == TOKEN_PP_DEFINE || tok.type == TOKEN_PP_UNDEF ||
            tok.type == TOKEN_PP_IF || tok.type == TOKEN_PP_ELIF ||
            tok.type == TOKEN_PP_ELSE || tok.type == TOKEN_PP_ENDIF) {
            preprocessor_process_directive(stream_context(stream)->preprocessor, stream_context(stream)->lexer, &tok);

            const char* p = stream_context(stream)->lexer->current;
            while (*p) {
                if (*p == '\n') {
                    const char* back = p - 1;
                    while (back > stream_context(stream)->lexer->current && (*back == ' ' || *back == '\t')) {
                        back--;
                    }
                    if (back >= stream_context(stream)->lexer->current && *back == '\\') {
                        p++;
                        stream_context(stream)->lexer->line++;
                        stream_context(stream)->lexer->column = 1;
                        continue;
                    }
                    break;
                }
                p++;
            }

            stream_context(stream)->lexer->current = p;
            if (*p == '\n') {
                stream_context(stream)->lexer->current = p + 1;
                stream_context(stream)->lexer->line++;
                stream_context(stream)->lexer->column = 1;
            }
            stream_context(stream)->lexer->start = stream_context(stream)->lexer->current;
            continue;
        }

        if (stream_context(stream)->preprocessor && preprocessor_is_skipping(stream_context(stream)->preprocessor)) {
            if (tok.type == TOKEN_EOF) {
                return token_stream_emit_token(stream, tok);
            }
            continue;
        }

        bool const preserve_language_macro_name =
            context && context->language_macro_name_expected && tok.type == TOKEN_IDENTIFIER;
        if (context && context->language_macro_name_expected && tok.type != TOKEN_NEWLINE) {
            context->language_macro_name_expected = false;
        }

        if (tok.type == TOKEN_IDENTIFIER && !preserve_language_macro_name) {
            char name_buf[256];
            size_t name_len = tok.length;
            if (name_len >= sizeof(name_buf)) {
                name_len = sizeof(name_buf) - 1;
            }
            memcpy(name_buf, tok.lexeme, name_len);
            name_buf[name_len] = '\0';

            Token expanded_token = {};
            MacroExpansionResult const expansion = token_stream_expand_identifier(
                stream, tok, name_buf, name_len, &expanded_token);
            if (expansion == MacroExpansionResult::TOKEN_READY) {
                return token_stream_emit_token(stream, expanded_token);
            }
            if (expansion == MacroExpansionResult::RETRY) {
                continue;
            }
        }

        if (tok.type != TOKEN_ERROR) {
            return token_stream_emit_token(stream, tok);
        }
    }
}

// ============================================================================
// Internal Helpers
// ============================================================================

/// Convert absolute position to circular buffer index
static size_t position_to_index(const TokenStream* stream, size_t position) {
    size_t const offset = position - stream_context(stream)->buffer_start;
    return offset % stream_context(stream)->capacity;
}

/// Ensure the buffer can hold at least `required` total slots
static bool ensure_capacity(TokenStream* stream, size_t required) {
    if (required <= stream_context(stream)->capacity) {
        return true;
    }

    size_t new_capacity = stream_context(stream)->capacity;
    while (new_capacity < required) {
        new_capacity *= 2;
    }

    auto* new_buffer =
        static_cast<Token*>(arena_alloc(stream_context(stream)->arena, new_capacity * sizeof(Token)));
    if (!new_buffer) {
        return false;
    }

    // Linearize circular buffer into new flat buffer
    for (size_t i = 0; i < stream_context(stream)->size; i++) {
        size_t const old_idx = position_to_index(stream, stream_context(stream)->buffer_start + i);
        new_buffer[i] = stream->buffer[old_idx];
    }

    stream->buffer = new_buffer;
    stream_context(stream)->capacity = new_capacity;

    return true;
}

static bool ensure_marker_capacity(TokenStream* stream, int required) {
    if (!stream) {
        return false;
    }
    TokenStreamContext* context = stream_context(stream);
    if (!context) return false;
    if (required <= context->marker_capacity) {
        return true;
    }

    int new_capacity =
        context->marker_capacity > 0 ? context->marker_capacity : TOKEN_STREAM_INITIAL_MARKER_CAPACITY;
    while (new_capacity < required) {
        new_capacity *= 2;
    }

    auto* new_markers = static_cast<int*>(arena_alloc(stream_context(stream)->arena, static_cast<size_t>(new_capacity) * sizeof(int)));
    if (!new_markers) {
        return false;
    }

    for (int i = 0; i < new_capacity; i++) {
        new_markers[i] = -1;
    }
    if (context->markers && context->marker_count > 0) {
        memcpy(new_markers, context->markers, static_cast<size_t>(context->marker_count) * sizeof(int));
    }

    context->markers = new_markers;
    context->marker_capacity = new_capacity;
    return true;
}

/// Fetch `count` more tokens from the lexer into the buffer
static bool fetch_tokens(TokenStream* stream, size_t count) {
    TokenStreamContext* context = stream_context(stream);
    if (context && context->eof_reached) {
        return true;
    }

    if (!ensure_capacity(stream, stream_context(stream)->size + count)) {
        return false;
    }

    for (size_t i = 0; i < count; i++) {
        if (context && context->eof_reached) {
            break;
        }

        Token const token = token_stream_next_token(stream);

        size_t const idx = position_to_index(stream, stream_context(stream)->buffer_start + stream_context(stream)->size);
        stream->buffer[idx] = token;
        stream_context(stream)->size++;

        if (token.type == TOKEN_EOF) {
            if (context) {
                context->eof_reached = true;
                context->eof_position = stream_context(stream)->buffer_start + stream_context(stream)->size - 1;
            }
        }
    }

    return true;
}

/// Fill the buffer so that at least k tokens ahead are available
static bool sync(TokenStream* stream, int k) {
    assert(k > 0);

    size_t const target_position = stream->position + static_cast<size_t>(k) - 1;
    size_t const buffer_end = stream_context(stream)->buffer_start + stream_context(stream)->size;

    if (target_position >= buffer_end) {
        size_t const needed = target_position - buffer_end + 1;
        size_t const fetch_count = needed + TOKEN_STREAM_PREFETCH;
        return fetch_tokens(stream, fetch_count);
    }

    return true;
}

/// Update minimum retained position (GC disabled — always keep all tokens)
static inline void update_min_position(TokenStream* stream) {
    TokenStreamContext* context = stream_context(stream);
    if (!context) return;
    context->min_position = stream_context(stream)->buffer_start;
}

/// Release tokens before min_position (GC disabled — no-op for Phase 6.2.13)

// ============================================================================
// Public API
// ============================================================================

TokenStream* token_stream_create_impl(Lexer* lexer, Arena* arena) {
    auto* stream = static_cast<TokenStream*>(arena_alloc(arena, sizeof(TokenStream)));
    if (!stream) {
        return nullptr;
    }

    if (!token_stream_init_impl(stream, lexer, arena)) {
        return nullptr;
    }

    return stream;
}

TokenStream* token_stream_create_with_preprocessor_impl(Lexer* lexer, Arena* arena, Preprocessor* pp) {
    auto* stream = static_cast<TokenStream*>(arena_alloc(arena, sizeof(TokenStream)));
    if (!stream) {
        return nullptr;
    }

    if (!token_stream_init_with_preprocessor_impl(stream, lexer, arena, pp)) {
        return nullptr;
    }

    return stream;
}

bool token_stream_init_impl(TokenStream* stream, Lexer* lexer, Arena* arena) {
    return token_stream_init_with_preprocessor_impl(stream, lexer, arena, nullptr);
}

bool token_stream_init_with_preprocessor_impl(TokenStream* stream, Lexer* lexer, Arena* arena,
                                              Preprocessor* pp) {
    if (!stream || !lexer || !arena) {
        return false;
    }

    stream->context = static_cast<TokenStreamContext*>(arena_alloc(arena, sizeof(TokenStreamContext)));
    if (!stream->context) return false;
    TokenStreamContext* context = stream->context;
    context->capacity = TOKEN_STREAM_INITIAL_CAPACITY;
    context->size = 0;
    context->buffer_start = 0;
    context->lexer = lexer;
    context->arena = arena;
    context->preprocessor = pp;

    stream->buffer = static_cast<Token*>(arena_alloc(arena, context->capacity * sizeof(Token)));
    if (!stream->buffer) {
        return false;
    }

    stream->position = 0;
    context->eof_reached = false;
    context->eof_position = 0;
    context->continue_interpolated_string = false;
    context->language_macro_name_expected = false;
    context->markers = nullptr;
    context->marker_count = 0;
    context->marker_capacity = 0;
    context->min_position = 0;
    context->macro_token_buf = nullptr;
    context->macro_token_count = 0;
    context->macro_token_pos = 0;
    context->macro_token_capacity = 0;

    return ensure_marker_capacity(stream, TOKEN_STREAM_INITIAL_MARKER_CAPACITY);
}

void token_stream_destroy_impl(TokenStream* stream) {
    if (stream) {
        token_stream_destroy_contents_impl(stream);
    }
}

void token_stream_destroy_contents_impl(TokenStream* stream) {
    if (stream) {
        TokenStreamContext* context = stream_context(stream);
        stream->buffer = nullptr;
        if (context) {
            context->size = 0;
            context->capacity = 0;
            context->buffer_start = 0;
            context->lexer = nullptr;
            context->arena = nullptr;
            context->preprocessor = nullptr;
            context->markers = nullptr;
            context->marker_count = 0;
            context->marker_capacity = 0;
        }
    }
}

Token* token_stream_LA_impl(TokenStream* stream, int k) {
    if (!stream || k <= 0) {
        return nullptr;
    }

    if (k == 1) {
        const TokenStreamContext* context = stream_context(stream);
        if (context && context->eof_reached && stream->position >= context->eof_position) {
            size_t const idx = position_to_index(stream, context->eof_position);
            return &stream->buffer[idx];
        }
        if (stream->position >= stream_context(stream)->buffer_start &&
            stream->position < stream_context(stream)->buffer_start + stream_context(stream)->size) {
            size_t const idx = position_to_index(stream, stream->position);
            return &stream->buffer[idx];
        }
    }

    if (!sync(stream, k)) {
        return nullptr;
    }

    size_t const target_position = stream->position + static_cast<size_t>(k) - 1;

    const TokenStreamContext* context = stream_context(stream);
    if (context && context->eof_reached && target_position >= context->eof_position) {
        size_t const idx = position_to_index(stream, context->eof_position);
        return &stream->buffer[idx];
    }

    if (target_position < stream_context(stream)->buffer_start ||
        target_position >= stream_context(stream)->buffer_start + stream_context(stream)->size) {
        return nullptr;
    }

    size_t const idx = position_to_index(stream, target_position);
    return &stream->buffer[idx];
}

Token* token_stream_current_impl(TokenStream* stream) {
    return token_stream_LA_impl(stream, 1);
}

void token_stream_consume_impl(TokenStream* stream) {
    if (!stream) {
        return;
    }

    const TokenStreamContext* context = stream_context(stream);
    if (context && context->eof_reached && stream->position >= context->eof_position) {
        return;
    }

    stream->position++;
    // GC disabled: update_min_position / gc_buffer are no-ops
}

int token_stream_mark_impl(TokenStream* stream) {
    if (!stream) {
        return -1;
    }

    TokenStreamContext* context = stream_context(stream);
    if (!context || !ensure_marker_capacity(stream, context->marker_count + 1)) {
        return -1;
    }

    int const marker_idx = context->marker_count++;
    context->markers[marker_idx] = static_cast<int>(stream->position);

    return marker_idx;
}

void token_stream_rewind_impl(TokenStream* stream, int marker) {
    TokenStreamContext* context = stream_context(stream);
    if (!stream || !context || marker < 0 || marker >= context->marker_count) {
        return;
    }

    stream->position = static_cast<size_t>(context->markers[marker]);
    context->marker_count = marker;
}

void token_stream_release_impl(TokenStream* stream, int marker) {
    TokenStreamContext* context = stream_context(stream);
    if (!stream || !context || marker < 0 || marker >= context->marker_count) {
        return;
    }

    context->marker_count--;
    if (marker < context->marker_count) {
        context->markers[marker] = context->markers[context->marker_count];
    }
}

bool token_stream_seek_impl(TokenStream* stream, size_t position) {
    if (!stream) {
        return false;
    }

    const TokenStreamContext* context = stream_context(stream);
    if (context && position < context->min_position) {
        return false;
    }

    if (context && context->eof_reached && position > context->eof_position) {
        position = context->eof_position;
    }

    stream->position = position;
    return true;
}

size_t token_stream_position_impl(const TokenStream* stream) {
    return stream ? stream->position : 0;
}

bool token_stream_is_eof_impl(const TokenStream* stream) {
    if (!stream) {
        return true;
    }

    Token const* current = token_stream_LA_impl(const_cast<TokenStream*>(stream), 1);
    return (current != nullptr) && current->type == TOKEN_EOF;
}

size_t token_stream_size_impl(const TokenStream* stream) {
    return stream ? stream_context(stream)->size : 0;
}

bool token_stream_reset_impl(TokenStream* stream) {
    if (!stream) {
        return false;
    }

    if (stream_context(stream)->buffer_start > 0) {
        return false;
    }

    stream->position = 0;
    update_min_position(stream);

    return true;
}

}  // namespace vj::parser
