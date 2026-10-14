/**
 * @file src/lexer/token.cpp
 * @brief C++20 implementation of token utility functions.
 *
 * This file contains ONLY `vj::lexer` namespace symbols — no `extern "C"`.
 * The C ABI wrappers live in token_interop.cpp.
 *
 */

#include "vj/lexer/lexer.hpp"
#include "vj/lexer/token.hpp"
#include <string_view>

namespace vj::lexer {

// ---------------------------------------------------------------------------
// token_type_name_impl
// All strings are string-literal constants; no allocation, no indirection.
// ---------------------------------------------------------------------------
std::string_view token_type_name_impl(TokenType t) noexcept { // NOLINT(readability-function-size): token names are one exhaustive enum mapping.
    switch (t) {
        // Keywords
        case TokenType::KW_IF:
            return "if";
        case TokenType::KW_ELSE:
            return "else";
        case TokenType::KW_ELIF:
            return "elif";
        case TokenType::KW_WHILE:
            return "while";
        case TokenType::KW_FOR:
            return "for";
        case TokenType::KW_IN:
            return "in";
        case TokenType::KW_BREAK:
            return "break";
        case TokenType::KW_CONTINUE:
            return "continue";
        case TokenType::KW_RETURN:
            return "return";
        case TokenType::KW_FUNC:
            return "func";
        case TokenType::KW_FN:
            return "fn";
        case TokenType::KW_STRUCT:
            return "struct";
        case TokenType::KW_ENUM:
            return "enum";
        case TokenType::KW_IMPL:
            return "impl";
        case TokenType::KW_INTERFACE:
            return "interface";
        case TokenType::KW_TYPE:
            return "type";
        case TokenType::KW_LET:
            return "let";
        case TokenType::KW_MUT:
            return "mut";
        case TokenType::KW_CONST:
            return "const";
        case TokenType::KW_TRUE:
            return "true";
        case TokenType::KW_FALSE:
            return "false";
        case TokenType::KW_NULL:
            return "null";
        case TokenType::KW_UNDEFINED:
            return "undefined";
        case TokenType::KW_IMPORT:
            return "import";
        case TokenType::KW_EXPORT:
            return "export";
        case TokenType::KW_FROM:
            return "from";
        case TokenType::KW_AS:
            return "as";
        case TokenType::KW_PUB:
            return "pub";
        case TokenType::KW_MOD:
            return "mod";
        case TokenType::KW_USE:
            return "use";
        case TokenType::KW_TRY:
            return "try";
        case TokenType::KW_CATCH:
            return "catch";
        case TokenType::KW_FINALLY:
            return "finally";
        case TokenType::KW_THROW:
            return "throw";
        case TokenType::KW_TYPEOF:
            return "typeof";
        case TokenType::KW_INSTANCEOF:
            return "instanceof";
        case TokenType::KW_NEW:
            return "new";
        case TokenType::KW_DELETE:
            return "delete";
        case TokenType::KW_THIS:
            return "this";
        case TokenType::KW_SUPER:
            return "super";
        case TokenType::KW_OPERATOR:
            return "operator";
        case TokenType::KW_COMPTIME:
            return "comptime";
        case TokenType::KW_MACRO:
            return "macro";
        case TokenType::KW_MATCH:
            return "match";
        case TokenType::KW_GET:
            return "get";
        case TokenType::KW_SET:
            return "set";
        case TokenType::KW_STATIC:
            return "static";
        case TokenType::KW_READONLY:
            return "readonly";
        case TokenType::KW_DEFER:
            return "defer";
        case TokenType::KW_ASYNC:
            return "async";
        case TokenType::KW_AWAIT:
            return "await";
        case TokenType::KW_ACTIVITY:
            return "activity";
        case TokenType::KW_EFFECT:
            return "effect";

        // Preprocessor directives
        case TokenType::PP_IF:
            return "#if";
        case TokenType::PP_ELSE:
            return "#else";
        case TokenType::PP_ELIF:
            return "#elif";
        case TokenType::PP_ENDIF:
            return "#endif";
        case TokenType::PP_DEFINE:
            return "#define";
        case TokenType::PP_UNDEF:
            return "#undef";

        // Operators
        case TokenType::PLUS:
            return "+";
        case TokenType::MINUS:
            return "-";
        case TokenType::STAR:
            return "*";
        case TokenType::SLASH:
            return "/";
        case TokenType::MODULO:
            return "%";
        case TokenType::POWER:
            return "**";
        case TokenType::EQUAL:
            return "==";
        case TokenType::NOT_EQUAL:
            return "!=";
        case TokenType::LESS:
            return "<";
        case TokenType::GREATER:
            return ">";
        case TokenType::LESS_EQUAL:
            return "<=";
        case TokenType::GREATER_EQUAL:
            return ">=";
        case TokenType::AND:
            return "&&";
        case TokenType::OR:
            return "||";
        case TokenType::NOT:
            return "!";
        case TokenType::BIT_AND:
            return "&";
        case TokenType::BIT_OR:
            return "|";
        case TokenType::BIT_XOR:
            return "^";
        case TokenType::BIT_NOT:
            return "~";
        case TokenType::LEFT_SHIFT:
            return "<<";
        case TokenType::RIGHT_SHIFT:
            return ">>";
        case TokenType::ASSIGN:
            return "=";
        case TokenType::PLUS_ASSIGN:
            return "+=";
        case TokenType::MINUS_ASSIGN:
            return "-=";
        case TokenType::STAR_ASSIGN:
            return "*=";
        case TokenType::SLASH_ASSIGN:
            return "/=";
        case TokenType::MODULO_ASSIGN:
            return "%=";
        case TokenType::INCREMENT:
            return "++";
        case TokenType::DECREMENT:
            return "--";
        case TokenType::DOT:
            return ".";
        case TokenType::DOT_DOT:
            return "..";
        case TokenType::DOT_DOT_EQ:
            return "..=";
        case TokenType::ELLIPSIS:
            return "...";
        case TokenType::ARROW:
            return "->";
        case TokenType::FAT_ARROW:
            return "=>";
        case TokenType::SCOPE:
            return "::";

        // Delimiters
        case TokenType::LPAREN:
            return "(";
        case TokenType::RPAREN:
            return ")";
        case TokenType::LBRACE:
            return "{";
        case TokenType::RBRACE:
            return "}";
        case TokenType::LBRACKET:
            return "[";
        case TokenType::RBRACKET:
            return "]";
        case TokenType::SEMICOLON:
            return ";";
        case TokenType::COLON:
            return ":";
        case TokenType::COMMA:
            return ",";
        case TokenType::QUESTION:
            return "?";
        case TokenType::QUESTION_DOT:
            return "?.";
        case TokenType::QUESTION_QUESTION:
            return "??";
        case TokenType::QUESTION_COLON:
            return "?:";
        case TokenType::AT:
            return "@";

        // Literals
        case TokenType::INTEGER:
            return "integer";
        case TokenType::FLOAT:
            return "float";
        case TokenType::HEX:
            return "hex";
        case TokenType::BINARY:
            return "binary";
        case TokenType::OCTAL:
            return "octal";
        case TokenType::STRING:
            return "string";
        case TokenType::STRING_PART:
            return "string_part";
        case TokenType::INTERP_START:
            return "${";
        case TokenType::INTERP_END:
            return "}(interp)";
        case TokenType::CHAR:
            return "char";
        case TokenType::IDENTIFIER:
            return "identifier";

        // Comments
        case TokenType::LINE_COMMENT:
            return "line_comment";
        case TokenType::BLOCK_COMMENT:
            return "block_comment";

        // Special
        case TokenType::NEWLINE:
            return "NEWLINE";
        case TokenType::EOF_:
            return "EOF";
        case TokenType::ERROR:
            return "ERROR";
        case TokenType::INDENT:
            return "INDENT";
        case TokenType::DEDENT:
            return "DEDENT";
    }
    return "UNKNOWN";
}

// ---------------------------------------------------------------------------
// token_should_insert_semicolon_impl
// ---------------------------------------------------------------------------
bool token_should_insert_semicolon_impl(TokenType t) noexcept {
    switch (t) {
        case TokenType::IDENTIFIER:
        case TokenType::INTEGER:
        case TokenType::FLOAT:
        case TokenType::HEX:
        case TokenType::BINARY:
        case TokenType::OCTAL:
        case TokenType::STRING:
        case TokenType::CHAR:
        case TokenType::RPAREN:
        case TokenType::RBRACKET:
        case TokenType::RBRACE:
        case TokenType::KW_TRUE:
        case TokenType::KW_FALSE:
        case TokenType::KW_NULL:
        case TokenType::KW_RETURN:
        case TokenType::KW_BREAK:
        case TokenType::KW_CONTINUE:
            return true;
        default:
            return false;
    }
}

// ---------------------------------------------------------------------------
// token_is_keyword_impl
// ---------------------------------------------------------------------------
bool token_is_keyword_impl(TokenType t) noexcept {
    return t >= TokenType::KW_IF && t <= TokenType::KW_EFFECT;
}

OperatorOverloadArity token_operator_overload_arity_impl(TokenType t) noexcept {
    switch (t) {
        case TokenType::MINUS:
            return OperatorOverloadArity::UnaryOrBinary;
        case TokenType::NOT:
        case TokenType::BIT_NOT:
            return OperatorOverloadArity::Unary;
        case TokenType::PLUS:
        case TokenType::STAR:
        case TokenType::SLASH:
        case TokenType::MODULO:
        case TokenType::POWER:
        case TokenType::EQUAL:
        case TokenType::NOT_EQUAL:
        case TokenType::LESS:
        case TokenType::GREATER:
        case TokenType::LESS_EQUAL:
        case TokenType::GREATER_EQUAL:
        case TokenType::BIT_AND:
        case TokenType::BIT_OR:
        case TokenType::BIT_XOR:
        case TokenType::LEFT_SHIFT:
        case TokenType::RIGHT_SHIFT:
        case TokenType::LBRACKET:
            return OperatorOverloadArity::Binary;
        default:
            return OperatorOverloadArity::Invalid;
    }
}

bool token_is_overloadable_operator_impl(TokenType t) noexcept {
    return token_operator_overload_arity_impl(t) != OperatorOverloadArity::Invalid;
}

bool token_operator_overload_requires_bool_result_impl(TokenType t) noexcept {
    switch (t) {
        case TokenType::NOT:
        case TokenType::EQUAL:
        case TokenType::NOT_EQUAL:
        case TokenType::LESS:
        case TokenType::GREATER:
        case TokenType::LESS_EQUAL:
        case TokenType::GREATER_EQUAL:
            return true;
        default:
            return false;
    }
}

}  // namespace vj::lexer
