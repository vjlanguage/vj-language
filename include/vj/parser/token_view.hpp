#pragma once

/**
 * @file token_view.hpp
 * @brief Typed, non-owning token view for the C++ parser surface.
 */

#include <cstddef>
#include <string_view>
#include <type_traits>

#include "vj/lexer/lexer.hpp"
#include "vj/token.hpp"

namespace vj::parser {

/**
 * The parser consumes the canonical lexer enum directly. The legacy
 * `VJTokenType` remains an explicit boundary type for ABI-facing structures;
 * it is never implicitly interchangeable with this C++ enum.
 */
using ParserTokenKind = vj::lexer::TokenType;

[[nodiscard]] constexpr ParserTokenKind parser_token_kind(VJTokenType type) noexcept {
    return static_cast<ParserTokenKind>(static_cast<int>(type));
}

static_assert(std::is_enum_v<ParserTokenKind>);
static_assert(!std::is_convertible_v<ParserTokenKind, int>);

/** A source position copied from the lexer-owned token. */
struct ParserTokenLocation {
    std::size_t line = 0;
    std::size_t column = 0;
    std::size_t offset = 0;

    [[nodiscard]] static constexpr ParserTokenLocation from_legacy(Location location) noexcept {
        return ParserTokenLocation{location.line, location.column, location.offset};
    }

    [[nodiscard]] static constexpr ParserTokenLocation from_legacy(
        ParserTokenLocation location) noexcept {
        return location;
    }

    [[nodiscard]] constexpr Location to_legacy() const noexcept {
        return Location{line, column, offset};
    }
};

/**
 * A non-owning parser token view.
 *
 * The lexeme remains owned by the lexer/source buffer and is valid only while
 * that source remains alive. Returning it by value makes that borrowing rule
 * explicit without copying parser input.
 */
struct ParserTokenView {
    ParserTokenKind type = ParserTokenKind::ERROR;
    std::string_view lexeme{};
    ParserTokenLocation location{};

    [[nodiscard]] static ParserTokenView from(const ::Token* token) noexcept {
        if (!token) {
            return {};
        }
        return ParserTokenView{
            parser_token_kind(token->type),
            token->lexeme ? std::string_view(token->lexeme, token->length)
                          : std::string_view{},
            ParserTokenLocation{token->location.line, token->location.column,
                                token->location.offset},
        };
    }

    [[nodiscard]] bool is_valid() const noexcept {
        return type != ParserTokenKind::ERROR || !lexeme.empty();
    }

    [[nodiscard]] bool is(ParserTokenKind expected) const noexcept {
        return type == expected;
    }

    [[nodiscard]] bool is(VJTokenType raw_type) const noexcept {
        return is(parser_token_kind(raw_type));
    }
};

}  // namespace vj::parser
