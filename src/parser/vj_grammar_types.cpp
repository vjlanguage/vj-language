/**
 * @file vj_grammar_types.cpp
 * @brief VJ Language grammar - type expression rules
 */

#include "vj/arena.hpp"
#include "vj/parser/vj_grammar_types_impl.hpp"
#include "vj/parser/llstar_rule_impl.hpp"
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc99-extensions"
#pragma clang diagnostic ignored "-Wc99-designator"
#endif
#include "vj/token.hpp"
#include "vj/vj_grammar.hpp"
#include "vj/llstar_parser.hpp"

namespace vj::parser {


// ============================================================================
// Type Rules
// ============================================================================

/**
 * type : func_type '?'? | nullable_primary ('|' nullable_primary)*
 * nullable_primary : optional_type | type_primary
 *
 * Type AST construction is owned by llstar_parse_type_expr_direct(). The
 * grammar graph remains responsible for describing the accepted lookahead
 * shape, but must not advertise a second AST representation.
 */
GrammarRule* vj_rule_type_cpp_impl(Arena* arena) {
    GrammarRule* rule = rule_create(arena, "type", RULE_TYPE);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_type_expr_impl);

    // Function type with optional postfix '?'
    Alternative* alt1 = alternative_create(arena);
    alternative_add(alt1, element_rule_ref(arena, RULE_FUNC_TYPE));
    alternative_add(alt1, element_optional(arena, element_token(arena, TOKEN_QUESTION)));
    rule_add_alternative(rule, alt1);

    // Primary type with nullable and union composition. Keeping nullable
    // ownership in RULE_OPTIONAL_TYPE prevents the executable graph from
    // carrying a registered but unreachable duplicate production.
    Alternative* alt2 = alternative_create(arena);
    RuleElement* nullable_primary = element_choice(arena, 2, (RuleElement*[]){
        element_rule_ref(arena, RULE_OPTIONAL_TYPE),
        element_rule_ref(arena, RULE_TYPE_PRIMARY)
    });
    alternative_add(alt2, nullable_primary);
    RuleElement* union_tail = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_BIT_OR),
        nullable_primary
    });
    alternative_add(alt2, element_star(arena, union_tail));
    rule_add_alternative(rule, alt2);

    return rule;
}

/**
 * type_primary
 *   : qualified_name generic_args?
 *   | '&' type                          # reference
 *   | '*' type                          # pointer
 *   | '[' type ']'                      # slice
 *   | '[' type ';' INTEGER ']'          # array
 *   | '(' type ')'                      # parenthesized
 */
GrammarRule* vj_rule_type_primary_cpp_impl(Arena* arena) {
    GrammarRule* rule = rule_create(arena, "type_primary", RULE_TYPE_PRIMARY);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_type_expr_impl);

    // Generic named type. Keep this before the plain qualified-name form so
    // lookahead can distinguish the '<' suffix.
    Alternative* alt_generic = alternative_create(arena);
    alternative_add(alt_generic, element_rule_ref(arena, RULE_GENERIC_TYPE));
    rule_add_alternative(rule, alt_generic);

    // Plain named type.
    Alternative* alt_named = alternative_create(arena);
    alternative_add(alt_named, element_rule_ref(arena, RULE_QUALIFIED_NAME));
    rule_add_alternative(rule, alt_named);

    // Reference type: &type
    Alternative* alt_ref = alternative_create(arena);
    alternative_add(alt_ref, element_token(arena, TOKEN_BIT_AND));
    alternative_add(alt_ref, element_rule_ref(arena, RULE_TYPE));
    rule_add_alternative(rule, alt_ref);

    // Pointer type: *type
    Alternative* alt_ptr = alternative_create(arena);
    alternative_add(alt_ptr, element_rule_ref(arena, RULE_POINTER_TYPE));
    rule_add_alternative(rule, alt_ptr);

    // Array/slice type
    Alternative* alt_arr = alternative_create(arena);
    alternative_add(alt_arr, element_rule_ref(arena, RULE_ARRAY_TYPE));
    rule_add_alternative(rule, alt_arr);

    // Parenthesized type
    Alternative* alt_paren = alternative_create(arena);
    alternative_add(alt_paren, element_token(arena, TOKEN_LPAREN));
    alternative_add(alt_paren, element_rule_ref(arena, RULE_TYPE));
    alternative_add(alt_paren, element_token(arena, TOKEN_RPAREN));
    rule_add_alternative(rule, alt_paren);

    return rule;
}

/**
 * func_type : ('func' | 'fn') '(' (type (',' type)*)? ')' ('->' type)?
 */
GrammarRule* vj_rule_func_type_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    RuleElement* func_kw = element_choice(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_KW_FUNC),
        element_token(arena, TOKEN_KW_FN)
    });
    alternative_add(alt, func_kw);
    alternative_add(alt, element_token(arena, TOKEN_LPAREN));

    // Parameter types: type (',' type)*
    RuleElement* first_type = element_rule_ref(arena, RULE_TYPE);
    RuleElement* comma_type = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_COMMA),
        element_rule_ref(arena, RULE_TYPE)
    });
    RuleElement* rest_types = element_star(arena, comma_type);
    RuleElement* type_list = element_sequence(arena, 2, (RuleElement*[]){
        first_type, rest_types
    });
    alternative_add(alt, element_optional(arena, type_list));

    alternative_add(alt, element_token(arena, TOKEN_RPAREN));

    // Return type: -> type
    RuleElement* return_type = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_ARROW),
        element_rule_ref(arena, RULE_TYPE)
    });
    alternative_add(alt, element_optional(arena, return_type));

    GrammarRule* rule = rule_create(arena, "func_type", RULE_FUNC_TYPE);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_type_expr_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * array_type
 *   : '[' type ']'              # slice
 *   | '[' type ';' INTEGER ']'  # array
 */
GrammarRule* vj_rule_array_type_cpp_impl(Arena* arena) {
    GrammarRule* rule = rule_create(arena, "array_type", RULE_ARRAY_TYPE);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_type_expr_impl);

    // Slice: [type]
    Alternative* alt_slice = alternative_create(arena);
    alternative_add(alt_slice, element_token(arena, TOKEN_LBRACKET));
    alternative_add(alt_slice, element_rule_ref(arena, RULE_TYPE));
    alternative_add(alt_slice, element_token(arena, TOKEN_RBRACKET));
    alternative_set_label(alt_slice, "slice");
    rule_add_alternative(rule, alt_slice);

    // Array: [type; size]
    Alternative* alt_array = alternative_create(arena);
    alternative_add(alt_array, element_token(arena, TOKEN_LBRACKET));
    alternative_add(alt_array, element_rule_ref(arena, RULE_TYPE));
    alternative_add(alt_array, element_token(arena, TOKEN_SEMICOLON));
    alternative_add(alt_array, element_token(arena, TOKEN_INTEGER));
    alternative_add(alt_array, element_token(arena, TOKEN_RBRACKET));
    alternative_set_label(alt_array, "array");
    rule_add_alternative(rule, alt_array);

    return rule;
}

/**
 * pointer_type : '*' type
 */
GrammarRule* vj_rule_pointer_type_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_token(arena, TOKEN_STAR));
    alternative_add(alt, element_rule_ref(arena, RULE_TYPE));
    GrammarRule* rule = rule_create(arena, "pointer_type", RULE_POINTER_TYPE);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_type_expr_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * optional_type : type_primary '?'
 */
GrammarRule* vj_rule_optional_type_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_TYPE_PRIMARY));
    alternative_add(alt, element_token(arena, TOKEN_QUESTION));
    GrammarRule* rule = rule_create(arena, "optional_type", RULE_OPTIONAL_TYPE);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_type_expr_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * generic_type : qualified_name generic_args
 */
GrammarRule* vj_rule_generic_type_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_QUALIFIED_NAME));
    alternative_add(alt, element_rule_ref(arena, RULE_GENERIC_ARGS));
    GrammarRule* rule = rule_create(arena, "generic_type", RULE_GENERIC_TYPE);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_type_expr_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

}  // namespace vj::parser
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
