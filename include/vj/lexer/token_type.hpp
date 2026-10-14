#pragma once

/**
 * @file token_type.hpp
 * @brief Canonical C++20 lexer token enum.
 *
 * The ordinal order is part of the explicit C interop contract and mirrors
 * VJTokenType in include/vj/token.hpp.
 */

namespace vj::lexer {

enum class TokenType : int {
    KW_IF, KW_ELSE, KW_ELIF, KW_WHILE, KW_FOR, KW_IN, KW_BREAK, KW_CONTINUE,
    KW_RETURN, KW_FUNC, KW_FN, KW_STRUCT, KW_ENUM, KW_IMPL, KW_INTERFACE,
    KW_TYPE, KW_LET, KW_MUT, KW_CONST, KW_TRUE, KW_FALSE, KW_NULL,
    KW_UNDEFINED, KW_IMPORT, KW_EXPORT, KW_FROM, KW_AS, KW_PUB, KW_MOD,
    KW_USE, KW_TRY, KW_CATCH, KW_FINALLY, KW_THROW, KW_TYPEOF, KW_INSTANCEOF,
    KW_NEW, KW_DELETE, KW_THIS, KW_SUPER, KW_OPERATOR, KW_COMPTIME, KW_MACRO,
    KW_MATCH, KW_GET, KW_SET, KW_STATIC, KW_READONLY, KW_DEFER, KW_ASYNC,
    KW_AWAIT, KW_ACTIVITY, KW_EFFECT,
    PP_IF, PP_ELSE, PP_ELIF, PP_ENDIF, PP_DEFINE, PP_UNDEF,
    PLUS, MINUS, STAR, SLASH, MODULO, POWER, EQUAL, NOT_EQUAL, LESS, GREATER,
    LESS_EQUAL, GREATER_EQUAL, AND, OR, NOT, BIT_AND, BIT_OR, BIT_XOR, BIT_NOT,
    LEFT_SHIFT, RIGHT_SHIFT, ASSIGN, PLUS_ASSIGN, MINUS_ASSIGN, STAR_ASSIGN,
    SLASH_ASSIGN, MODULO_ASSIGN, INCREMENT, DECREMENT, DOT, DOT_DOT,
    DOT_DOT_EQ, ELLIPSIS, ARROW, FAT_ARROW, SCOPE,
    LPAREN, RPAREN, LBRACE, RBRACE, LBRACKET, RBRACKET, SEMICOLON, COLON,
    COMMA, QUESTION, QUESTION_DOT, QUESTION_QUESTION, QUESTION_COLON, AT,
    INTEGER, FLOAT, HEX, BINARY, OCTAL, STRING, STRING_PART, INTERP_START,
    INTERP_END, CHAR, IDENTIFIER,
    LINE_COMMENT, BLOCK_COMMENT,
    NEWLINE, EOF_, ERROR, INDENT, DEDENT,
};

[[nodiscard]] constexpr TokenType from_c_token_type(int value) noexcept {
    return static_cast<TokenType>(value);
}

[[nodiscard]] constexpr int to_c_token_type(TokenType type) noexcept {
    return static_cast<int>(type);
}

}  // namespace vj::lexer
