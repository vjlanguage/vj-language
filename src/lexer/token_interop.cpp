/**
 * @file src/lexer/token_interop.cpp
 * @brief extern "C" wrappers exposing the C++ token utilities to legacy C code.
 *
 * Stage 9 ownership warning: this is a non-canonical C ABI bridge. Check the
 * VJ Language C++ source-layer root cause in src/lexer/token.cpp and token.hpp first;
 * only edit this file when the exported C ABI glue or forwarding contract is
 * the broken surface.
 * Compatibility-maintained only: keep this bridge synchronized with the
 * canonical owner when ABI forwarding changes, but do not land primary
 * behavior fixes here.
 *
 * This file is the ONLY place that defines C ABI symbols for the token module.
 * All logic lives in token.cpp (vj::lexer namespace); this file only forwards.
 *
 * C ABI wrappers for token.cpp.
 */

#include "vj/lexer/lexer.hpp"  // from_c_token_type
#include "vj/lexer/token.hpp"  // _impl functions

#include "vj/token.hpp"          // VJTokenType declarations

const char* token_type_to_string(VJTokenType type) {
    auto sv = vj::lexer::token_type_name_impl(vj::lexer::from_c_token_type(static_cast<int>(type)));
    return sv.data();  // points to a string literal — lifetime is static
}

bool token_should_insert_semicolon(VJTokenType type) {
    return vj::lexer::token_should_insert_semicolon_impl(
        vj::lexer::from_c_token_type(static_cast<int>(type)));
}

VJOperatorOverloadArity token_operator_overload_arity(VJTokenType type) {
    switch (vj::lexer::token_operator_overload_arity_impl(
        vj::lexer::from_c_token_type(static_cast<int>(type)))) {
        case vj::lexer::OperatorOverloadArity::Unary:
            return VJ_OPERATOR_OVERLOAD_UNARY;
        case vj::lexer::OperatorOverloadArity::Binary:
            return VJ_OPERATOR_OVERLOAD_BINARY;
        case vj::lexer::OperatorOverloadArity::UnaryOrBinary:
            return VJ_OPERATOR_OVERLOAD_UNARY_OR_BINARY;
        case vj::lexer::OperatorOverloadArity::Invalid:
            return VJ_OPERATOR_OVERLOAD_INVALID;
    }
    return VJ_OPERATOR_OVERLOAD_INVALID;
}

bool token_is_overloadable_operator(VJTokenType type) {
    return vj::lexer::token_is_overloadable_operator_impl(
        vj::lexer::from_c_token_type(static_cast<int>(type)));
}

bool token_operator_overload_requires_bool_result(VJTokenType type) {
    return vj::lexer::token_operator_overload_requires_bool_result_impl(
        vj::lexer::from_c_token_type(static_cast<int>(type)));
}

const char* token_type_to_string(vj::lexer::TokenType type) {
    return vj::lexer::token_type_name_impl(type).data();
}

bool token_should_insert_semicolon(vj::lexer::TokenType type) {
    return vj::lexer::token_should_insert_semicolon_impl(type);
}

vj::lexer::OperatorOverloadArity token_operator_overload_arity(vj::lexer::TokenType type) {
    return vj::lexer::token_operator_overload_arity_impl(type);
}

bool token_is_overloadable_operator(vj::lexer::TokenType type) {
    return vj::lexer::token_is_overloadable_operator_impl(type);
}

bool token_operator_overload_requires_bool_result(vj::lexer::TokenType type) {
    return vj::lexer::token_operator_overload_requires_bool_result_impl(type);
}
