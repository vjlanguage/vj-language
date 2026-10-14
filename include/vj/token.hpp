/**
 * @file token.hpp
 * @brief Token definitions for the vjlanguage lexer
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * This header defines all token types used by the vjlanguage lexer.
 * Tokens are the fundamental building blocks produced by lexical analysis.
 * 
 * @see lexer.hpp for the lexer implementation
 */

#ifndef VJ_TOKEN_HPP
#define VJ_TOKEN_HPP

#include <stddef.h>
#include <stdbool.h>
#include "vj/lexer/token.hpp"

/**
 * @brief Enumeration of all token types in vjlanguage
 * 
 * This enum defines every possible token type that the lexer can produce.
 * Tokens are grouped into categories:
 * - Keywords (if, else, while, func, etc.)
 * - Operators (+, -, *, /, ==, etc.)
 * - Delimiters (parentheses, braces, semicolons)
 * - Literals (integers, floats, strings)
 * - Special tokens (EOF, error, newline)
 * 
 * Note: Named VJTokenType to avoid conflicts with Windows API TokenType
 */
enum VJTokenType {
    // Keywords
    TOKEN_KW_IF,           // if
    TOKEN_KW_ELSE,         // else
    TOKEN_KW_ELIF,         // elif
    TOKEN_KW_WHILE,        // while
    TOKEN_KW_FOR,          // for
    TOKEN_KW_IN,           // in (for-in loops)
    TOKEN_KW_BREAK,        // break
    TOKEN_KW_CONTINUE,     // continue
    TOKEN_KW_RETURN,       // return
    TOKEN_KW_FUNC,         // func
    TOKEN_KW_FN,           // fn (alias for func)
    TOKEN_KW_STRUCT,       // struct
    TOKEN_KW_ENUM,         // enum
    TOKEN_KW_IMPL,         // impl
    TOKEN_KW_INTERFACE,    // interface
    TOKEN_KW_TYPE,         // type
    TOKEN_KW_LET,          // let
    TOKEN_KW_MUT,          // mut
    TOKEN_KW_CONST,        // const
    TOKEN_KW_TRUE,         // true
    TOKEN_KW_FALSE,        // false
    TOKEN_KW_NULL,         // null
    TOKEN_KW_UNDEFINED,    // undefined
    TOKEN_KW_IMPORT,       // import
    TOKEN_KW_EXPORT,       // export
    TOKEN_KW_FROM,         // from
    TOKEN_KW_AS,           // as
    TOKEN_KW_PUB,          // pub (public visibility)
    TOKEN_KW_MOD,          // mod (module declaration)
    TOKEN_KW_USE,          // use (use statement)
    TOKEN_KW_TRY,          // try
    TOKEN_KW_CATCH,        // catch
    TOKEN_KW_FINALLY,      // finally
    TOKEN_KW_THROW,        // throw
    TOKEN_KW_TYPEOF,       // typeof
    TOKEN_KW_INSTANCEOF,   // instanceof
    TOKEN_KW_NEW,          // new
    TOKEN_KW_DELETE,       // delete
    TOKEN_KW_THIS,         // this
    TOKEN_KW_SUPER,        // super
    TOKEN_KW_OPERATOR,     // operator (for operator overloading)
    TOKEN_KW_COMPTIME,     // comptime (compile-time evaluation)
    TOKEN_KW_MACRO,        // macro
    TOKEN_KW_MATCH,        // match (pattern matching)
    TOKEN_KW_GET,          // get (property getter)
    TOKEN_KW_SET,          // set (property setter)
    TOKEN_KW_STATIC,       // static (static methods/fields)
    TOKEN_KW_READONLY,     // readonly (readonly fields)
    TOKEN_KW_DEFER,        // defer (defer statement - execute on scope exit)
    TOKEN_KW_ASYNC,        // async (async function modifier)
    TOKEN_KW_AWAIT,        // await (await expression)
    TOKEN_KW_ACTIVITY,     // activity declaration
    TOKEN_KW_EFFECT,       // activity effect clause

    // Preprocessor Directives
    TOKEN_PP_IF,           // #if
    TOKEN_PP_ELSE,         // #else
    TOKEN_PP_ELIF,         // #elif
    TOKEN_PP_ENDIF,        // #endif
    TOKEN_PP_DEFINE,       // #define
    TOKEN_PP_UNDEF,        // #undef
    
    // Operators
    TOKEN_PLUS,           // +
    TOKEN_MINUS,          // -
    TOKEN_STAR,           // *
    TOKEN_SLASH,          // /
    TOKEN_MODULO,         // %
    TOKEN_POWER,          // **
    TOKEN_EQUAL,          // ==
    TOKEN_NOT_EQUAL,      // !=
    TOKEN_LESS,           // <
    TOKEN_GREATER,        // >
    TOKEN_LESS_EQUAL,     // <=
    TOKEN_GREATER_EQUAL,  // >=
    TOKEN_AND,            // &&
    TOKEN_OR,             // ||
    TOKEN_NOT,            // !
    TOKEN_BIT_AND,        // &
    TOKEN_BIT_OR,         // |
    TOKEN_BIT_XOR,        // ^
    TOKEN_BIT_NOT,        // ~
    TOKEN_LEFT_SHIFT,     // <<
    TOKEN_RIGHT_SHIFT,    // >>
    TOKEN_ASSIGN,         // =
    TOKEN_PLUS_ASSIGN,    // +=
    TOKEN_MINUS_ASSIGN,   // -=
    TOKEN_STAR_ASSIGN,    // *=
    TOKEN_SLASH_ASSIGN,   // /=
    TOKEN_MODULO_ASSIGN,  // %=
    TOKEN_INCREMENT,      // ++
    TOKEN_DECREMENT,      // --
    TOKEN_DOT,            // .
    TOKEN_DOT_DOT,        // .. (range exclusive)
    TOKEN_DOT_DOT_EQ,     // ..= (range inclusive)
    TOKEN_ELLIPSIS,       // ...
    TOKEN_ARROW,          // ->
    TOKEN_FAT_ARROW,      // =>
    TOKEN_SCOPE,          // ::
    
    // Delimiters
    TOKEN_LPAREN,         // (
    TOKEN_RPAREN,         // )
    TOKEN_LBRACE,         // {
    TOKEN_RBRACE,         // }
    TOKEN_LBRACKET,       // [
    TOKEN_RBRACKET,       // ]
    TOKEN_SEMICOLON,      // ;
    TOKEN_COLON,          // :
    TOKEN_COMMA,          // ,
    TOKEN_QUESTION,       // ?
    TOKEN_QUESTION_DOT,   // ?. (safe navigation / optional chaining)
    TOKEN_QUESTION_QUESTION, // ?? (null coalescing)
    TOKEN_QUESTION_COLON, // ?: (elvis operator)
    TOKEN_AT,             // @
    
    // Literals
    TOKEN_INTEGER,        // 42, 1_000_000
    TOKEN_FLOAT,          // 3.14, 2.5e10
    TOKEN_HEX,            // 0xFF, 0x1A2B
    TOKEN_BINARY,         // 0b1010
    TOKEN_OCTAL,          // 0o755
    TOKEN_STRING,         // "hello", 'world'
    TOKEN_STRING_PART,    // String part in interpolation: "Hello, " in "Hello, ${name}!"
    TOKEN_INTERP_START,   // ${ - start of interpolation
    TOKEN_INTERP_END,     // } - end of interpolation (context-sensitive)
    TOKEN_CHAR,           // 'a'
    TOKEN_IDENTIFIER,     // variable_name, camelCase
    
    // Comments
    TOKEN_LINE_COMMENT,   // // line comment
    TOKEN_BLOCK_COMMENT,  // /* block comment */
    
    // Special
    TOKEN_NEWLINE,       // newline character
    TOKEN_EOF,           // end of file
    TOKEN_ERROR,         // error token
    TOKEN_INDENT,        // start of an indentation block
    TOKEN_DEDENT,        // end of an indentation block
};

// Source location
struct Location {
    size_t line;
    size_t column;
    size_t offset;
};

// Token structure
struct Token {
    VJTokenType type;
    const char* lexeme;
    size_t length;
    Location location;
};

enum VJOperatorOverloadArity {
    VJ_OPERATOR_OVERLOAD_INVALID = 0,
    VJ_OPERATOR_OVERLOAD_UNARY = 1,
    VJ_OPERATOR_OVERLOAD_BINARY = 2,
    VJ_OPERATOR_OVERLOAD_UNARY_OR_BINARY = 3,
};

// Token utilities
const char* token_type_to_string(VJTokenType type);
bool token_should_insert_semicolon(VJTokenType type);
VJOperatorOverloadArity token_operator_overload_arity(VJTokenType type);
bool token_is_overloadable_operator(VJTokenType type);
bool token_operator_overload_requires_bool_result(VJTokenType type);

const char* token_type_to_string(vj::lexer::TokenType type);
bool token_should_insert_semicolon(vj::lexer::TokenType type);
vj::lexer::OperatorOverloadArity token_operator_overload_arity(vj::lexer::TokenType type);
bool token_is_overloadable_operator(vj::lexer::TokenType type);
bool token_operator_overload_requires_bool_result(vj::lexer::TokenType type);

#endif // VJ_TOKEN_H
