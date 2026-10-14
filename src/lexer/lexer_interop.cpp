/**
 * @file src/lexer/lexer_interop.cpp
 * @brief extern "C" wrappers providing the C ABI for the C++20 Lexer.
 *
 * Stage 9 ownership warning: this is a non-canonical C ABI bridge. Check the
 * VJ Language C++ source-layer root cause in src/lexer/lexer.cpp and lexer_impl.hpp
 * first; only edit this file when the exported C ABI glue or forwarding
 * contract is the broken surface.
 * Compatibility-maintained only: keep this bridge synchronized with the
 * canonical owner when ABI forwarding changes, but do not land primary
 * behavior fixes here.
 *
 * Maps the public C API declared in include/vj/lexer.hpp and
 * include/vj/keywords.hpp to the C++ vj::lexer::Lexer class implemented
 * in src/lexer/lexer.cpp.
 *
 * Layout contract:
 *   sizeof(::Lexer) == sizeof(vj::lexer::Lexer)  (verified by static_assert)
 * This means reinterpret_cast<vj::lexer::Lexer*>(c_ptr) is safe for the
 * stateful functions (lexer_next_token, etc.).
 *
 * Token conversion: vj::lexer::Token  ──►  ::Token
 *   - type:   enum class TokenType : int  →  VJTokenType (same value)
 *   - value:  string_view (data/size)     →  const char* lexeme + size_t length
 *   - line/column/offset: uint32_t        →  size_t (widened, no data loss)
 */

#include "vj/lexer.hpp"     // ::Lexer, ::Token, VJTokenType, lexer_init, …
#include "vj/keywords.hpp"  // keyword_lookup declaration
#include "vj/lexer/lexer.hpp"
#include "vj/lexer/lexer_impl.hpp"
#include "vj/token.hpp"

#include <cstddef>  // size_t

// ---------------------------------------------------------------------------
// Layout verification — must match ::Lexer from include/vj/lexer.hpp
// ---------------------------------------------------------------------------
static_assert(sizeof(vj::lexer::Lexer) == sizeof(::Lexer),
              "Memory layout mismatch: vj::lexer::Lexer and C ::Lexer must be the same size.");

// ---------------------------------------------------------------------------
// Token conversion helper
// ---------------------------------------------------------------------------
static ::Token to_c_token(const vj::lexer::Token& t) noexcept {
    ::Token c{};
    c.type = static_cast<VJTokenType>(vj::lexer::to_c_token_type(t.type));
    c.lexeme = t.value.data();
    c.length = t.value.size();
    c.location.line = static_cast<size_t>(t.line);
    c.location.column = static_cast<size_t>(t.column);
    c.location.offset = static_cast<size_t>(t.offset);
    return c;
}

// ---------------------------------------------------------------------------
// Native C++ lexer entrypoints.
// ---------------------------------------------------------------------------

void lexer_init(::Lexer* lexer, const char* source) {
    // Construct a vj::lexer::Lexer in-place at the address of the C struct.
    // Safe because static_assert above guarantees same size and both structs
    // have identical field layout (verified in lexer.hpp comment).
    new (lexer) vj::lexer::Lexer(source);
}

bool lexer_is_at_end(const ::Lexer* lexer) {
    return reinterpret_cast<const vj::lexer::Lexer*>(lexer)->is_at_end();
}

::Token lexer_next_token(::Lexer* lexer) {
    vj::lexer::Token const t = reinterpret_cast<vj::lexer::Lexer*>(lexer)->next_token();
    return to_c_token(t);
}

::Token lexer_continue_string(::Lexer* lexer) {
    vj::lexer::Token const t = reinterpret_cast<vj::lexer::Lexer*>(lexer)->continue_string();
    return to_c_token(t);
}

bool lexer_in_interpolation(const ::Lexer* lexer) {
    return reinterpret_cast<const vj::lexer::Lexer*>(lexer)->in_interpolation();
}

// keyword_lookup — the native C++ entrypoint for lexer keyword classification.
VJTokenType keyword_lookup(const char* text, size_t length) {
    return static_cast<VJTokenType>(
        static_cast<int>(vj::lexer::keyword_lookup_impl(std::string_view(text, length))));
}
