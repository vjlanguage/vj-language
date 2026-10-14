/**
 * @file vj_grammar_exprs.cpp
 * @brief VJ Language grammar - expression rules (precedence hierarchy)
 */

#include "vj/arena.hpp"
#include "vj/parser/vj_grammar_exprs_impl.hpp"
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
// Expression Rules (Precedence Hierarchy)
// ============================================================================

/**
 * expr : assign_expr
 */
GrammarRule* vj_rule_expr_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);
    alternative_add(alt, element_rule_ref(arena, RULE_ASSIGN_EXPR));

    GrammarRule* rule = rule_create(arena, "expr", RULE_EXPR);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * assign_expr
 *   : logic_or ('=' | '+=' | '-=' | '*=' | '/=' | '%=') assign_expr
 *   | logic_or
 */
GrammarRule* vj_rule_assign_expr_cpp_impl(Arena* arena) {
    GrammarRule* rule = rule_create(arena, "assign_expr", RULE_ASSIGN_EXPR);

    // logic_or op assign_expr (right-associative)
    Alternative* alt1 = alternative_create(arena);
    alternative_add(alt1, element_rule_ref(arena, RULE_LOGIC_OR));

    RuleElement* assign_op = element_choice(arena, 6, (RuleElement*[]){
        element_token(arena, TOKEN_ASSIGN),
        element_token(arena, TOKEN_PLUS_ASSIGN),
        element_token(arena, TOKEN_MINUS_ASSIGN),
        element_token(arena, TOKEN_STAR_ASSIGN),
        element_token(arena, TOKEN_SLASH_ASSIGN),
        element_token(arena, TOKEN_MODULO_ASSIGN)
    });
    alternative_add(alt1, assign_op);
    alternative_add(alt1, element_rule_ref(arena, RULE_ASSIGN_EXPR));
    alternative_set_action(alt1, action_build_binary_chain);
    rule_add_alternative(rule, alt1);

    // logic_or (no assignment)
    Alternative* alt2 = alternative_create(arena);
    alternative_add(alt2, element_rule_ref(arena, RULE_LOGIC_OR));
    rule_add_alternative(rule, alt2);

    return rule;
}

/**
 * logic_or : logic_and ('||' logic_and)*
 */
GrammarRule* vj_rule_logic_or_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_LOGIC_AND));

    // ('||' logic_and)*
    RuleElement* or_right = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_OR),
        element_rule_ref(arena, RULE_LOGIC_AND)
    });
    alternative_add(alt, element_star(arena, or_right));
    alternative_set_action(alt, action_build_binary_chain);

    GrammarRule* rule = rule_create(arena, "logic_or", RULE_LOGIC_OR);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * logic_and : equality ('&&' equality)*
 */
GrammarRule* vj_rule_logic_and_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_EQUALITY));

    // ('&&' equality)*
    RuleElement* and_right = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_AND),
        element_rule_ref(arena, RULE_EQUALITY)
    });
    alternative_add(alt, element_star(arena, and_right));
    alternative_set_action(alt, action_build_binary_chain);

    GrammarRule* rule = rule_create(arena, "logic_and", RULE_LOGIC_AND);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * equality : comparison (('==' | '!=') comparison)*
 */
GrammarRule* vj_rule_equality_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_COMPARISON));

    // (('==' | '!=') comparison)*
    RuleElement* eq_op = element_choice(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_EQUAL),
        element_token(arena, TOKEN_NOT_EQUAL)
    });
    RuleElement* eq_right = element_sequence(arena, 2, (RuleElement*[]){
        eq_op,
        element_rule_ref(arena, RULE_COMPARISON)
    });
    alternative_add(alt, element_star(arena, eq_right));
    alternative_set_action(alt, action_build_binary_chain);

    GrammarRule* rule = rule_create(arena, "equality", RULE_EQUALITY);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * comparison : bit_or (('<' | '<=' | '>' | '>=') bit_or)*
 */
GrammarRule* vj_rule_comparison_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_BIT_OR));

    // (('<' | '<=' | '>' | '>=') bit_or)*
    RuleElement* cmp_op = element_choice(arena, 4, (RuleElement*[]){
        element_token(arena, TOKEN_LESS),
        element_token(arena, TOKEN_LESS_EQUAL),
        element_token(arena, TOKEN_GREATER),
        element_token(arena, TOKEN_GREATER_EQUAL)
    });
    RuleElement* cmp_right = element_sequence(arena, 2, (RuleElement*[]){
        cmp_op,
        element_rule_ref(arena, RULE_BIT_OR)
    });
    alternative_add(alt, element_star(arena, cmp_right));
    alternative_set_action(alt, action_build_binary_chain);

    GrammarRule* rule = rule_create(arena, "comparison", RULE_COMPARISON);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * bit_or : bit_xor ('|' bit_xor)*
 */
GrammarRule* vj_rule_bit_or_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_BIT_XOR));

    // ('|' bit_xor)*
    RuleElement* or_right = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_BIT_OR),
        element_rule_ref(arena, RULE_BIT_XOR)
    });
    alternative_add(alt, element_star(arena, or_right));
    alternative_set_action(alt, action_build_binary_chain);

    GrammarRule* rule = rule_create(arena, "bit_or", RULE_BIT_OR);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * bit_xor : bit_and ('^' bit_and)*
 */
GrammarRule* vj_rule_bit_xor_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_BIT_AND));

    // ('^' bit_and)*
    RuleElement* xor_right = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_BIT_XOR),
        element_rule_ref(arena, RULE_BIT_AND)
    });
    alternative_add(alt, element_star(arena, xor_right));
    alternative_set_action(alt, action_build_binary_chain);

    GrammarRule* rule = rule_create(arena, "bit_xor", RULE_BIT_XOR);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * bit_and : shift ('&' shift)*
 */
GrammarRule* vj_rule_bit_and_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_SHIFT));

    // ('&' shift)*
    RuleElement* and_right = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_BIT_AND),
        element_rule_ref(arena, RULE_SHIFT)
    });
    alternative_add(alt, element_star(arena, and_right));
    alternative_set_action(alt, action_build_binary_chain);

    GrammarRule* rule = rule_create(arena, "bit_and", RULE_BIT_AND);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * shift : additive (('<<' | '>>') additive)*
 */
GrammarRule* vj_rule_shift_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_ADDITIVE));

    // (('<<' | '>>') additive)*
    RuleElement* shift_op = element_choice(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_LEFT_SHIFT),
        element_token(arena, TOKEN_RIGHT_SHIFT)
    });
    RuleElement* shift_right = element_sequence(arena, 2, (RuleElement*[]){
        shift_op,
        element_rule_ref(arena, RULE_ADDITIVE)
    });
    alternative_add(alt, element_star(arena, shift_right));
    alternative_set_action(alt, action_build_binary_chain);

    GrammarRule* rule = rule_create(arena, "shift", RULE_SHIFT);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * additive : multiplicative (('+' | '-') multiplicative)*
 */
GrammarRule* vj_rule_additive_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_MULTIPLICATIVE));

    // (('+' | '-') multiplicative)*
    RuleElement* add_op = element_choice(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_PLUS),
        element_token(arena, TOKEN_MINUS)
    });
    RuleElement* add_right = element_sequence(arena, 2, (RuleElement*[]){
        add_op,
        element_rule_ref(arena, RULE_MULTIPLICATIVE)
    });
    alternative_add(alt, element_star(arena, add_right));
    alternative_set_action(alt, action_build_binary_chain);

    GrammarRule* rule = rule_create(arena, "additive", RULE_ADDITIVE);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * multiplicative : unary (('*' | '/' | '%') unary)*
 */
GrammarRule* vj_rule_multiplicative_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_UNARY));

    // (('*' | '/' | '%') unary)*
    RuleElement* mul_op = element_choice(arena, 3, (RuleElement*[]){
        element_token(arena, TOKEN_STAR),
        element_token(arena, TOKEN_SLASH),
        element_token(arena, TOKEN_MODULO)
    });
    RuleElement* mul_right = element_sequence(arena, 2, (RuleElement*[]){
        mul_op,
        element_rule_ref(arena, RULE_UNARY)
    });
    alternative_add(alt, element_star(arena, mul_right));
    alternative_set_action(alt, action_build_binary_chain);

    GrammarRule* rule = rule_create(arena, "multiplicative", RULE_MULTIPLICATIVE);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * unary
 *   : ('-' | '!' | '~' | '&' | '*') unary
 *   | postfix
 */
GrammarRule* vj_rule_unary_cpp_impl(Arena* arena) {
    GrammarRule* rule = rule_create(arena, "unary", RULE_UNARY);

    // Unary prefix operators
    Alternative* alt1 = alternative_create(arena);
    RuleElement* unary_op = element_choice(arena, 5, (RuleElement*[]){
        element_token(arena, TOKEN_MINUS),
        element_token(arena, TOKEN_NOT),
        element_token(arena, TOKEN_BIT_NOT),
        element_token(arena, TOKEN_BIT_AND),  // address-of
        element_token(arena, TOKEN_STAR)      // dereference
    });
    alternative_add(alt1, unary_op);
    alternative_add(alt1, element_rule_ref(arena, RULE_UNARY));
    alternative_set_action(alt1, action_build_unary);
    rule_add_alternative(rule, alt1);

    // Postfix
    Alternative* alt2 = alternative_create(arena);
    alternative_add(alt2, element_rule_ref(arena, RULE_POSTFIX));
    rule_add_alternative(rule, alt2);

    return rule;
}

/**
 * postfix
 *   : primary ('(' args ')' | '[' expr ']' | '.' identifier)*
 */
GrammarRule* vj_rule_postfix_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_PRIMARY));

    // Postfix operators: call, index, field access

    // arg_list: expr (',' expr)*
    RuleElement* additional_args = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_COMMA),
        element_rule_ref(arena, RULE_EXPR)
    });

    RuleElement* arg_list = element_sequence(arena, 2, (RuleElement*[]){
        element_rule_ref(arena, RULE_EXPR),
        element_star(arena, additional_args)
    });

    // call: '(' arg_list? ')'
    RuleElement* call = element_sequence(arena, 3, (RuleElement*[]){
        element_token(arena, TOKEN_LPAREN),
        element_optional(arena, arg_list),
        element_token(arena, TOKEN_RPAREN)
    });

    RuleElement* index = element_sequence(arena, 3, (RuleElement*[]){
        element_token(arena, TOKEN_LBRACKET),
        element_rule_ref(arena, RULE_EXPR),
        element_token(arena, TOKEN_RBRACKET)
    });

    RuleElement* field = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_DOT),
        element_rule_ref(arena, RULE_IDENTIFIER)
    });

    RuleElement* postfix_op = element_choice(arena, 3, (RuleElement*[]){
        call, index, field
    });

    alternative_add(alt, element_star(arena, postfix_op));

    GrammarRule* rule = rule_create(arena, "postfix", RULE_POSTFIX);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_postfix_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * primary
 *   : literal
 *   | identifier
 *   | '(' expr ')'
 *   | array_literal
 *   | tuple_literal
 *   | struct_literal
 *   | if_expr
 *   | match_expr
 *   | lambda_expr
 */
GrammarRule* vj_rule_primary_cpp_impl(Arena* arena) {
    GrammarRule* rule = rule_create(arena, "primary", RULE_PRIMARY);

    // Literal
    Alternative* alt_lit = alternative_create(arena);
    alternative_add(alt_lit, element_rule_ref(arena, RULE_LITERAL));
    alternative_set_label(alt_lit, "literal");
    rule_add_alternative(rule, alt_lit);

    // Identifier
    Alternative* alt_id = alternative_create(arena);
    // Soft keyword names are valid in member/declaration slots, not as bare
    // value expressions. Keeping primary strict also prevents history-based
    // identifier actions from binding an earlier unrelated identifier.
    alternative_add(alt_id, element_token(arena, TOKEN_IDENTIFIER));
    alternative_set_action(alt_id, action_build_identifier);
    alternative_set_label(alt_id, "identifier");
    rule_add_alternative(rule, alt_id);

    // Current struct-method receiver. `super` is intentionally not an expression.
    Alternative* alt_this = alternative_create(arena);
    alternative_add(alt_this, element_token(arena, TOKEN_KW_THIS));
    alternative_set_label(alt_this, "this_receiver");
    rule_add_alternative(rule, alt_this);

    // Parenthesized expression
    Alternative* alt_paren = alternative_create(arena);
    alternative_add(alt_paren, element_rule_ref(arena, RULE_GROUPING_EXPR));
    alternative_set_label(alt_paren, "grouping_expr");
    rule_add_alternative(rule, alt_paren);

    // Array literal
    Alternative* alt_array = alternative_create(arena);
    alternative_add(alt_array, element_rule_ref(arena, RULE_ARRAY_LITERAL));
    alternative_set_label(alt_array, "array_literal");
    rule_add_alternative(rule, alt_array);

    // Tuple literal (if not covered by paren expr)
    Alternative* alt_tuple = alternative_create(arena);
    alternative_add(alt_tuple, element_rule_ref(arena, RULE_TUPLE_LITERAL));
    alternative_set_label(alt_tuple, "tuple_literal");
    rule_add_alternative(rule, alt_tuple);

    // Struct literal
    Alternative* alt_struct = alternative_create(arena);
    alternative_add(alt_struct, element_rule_ref(arena, RULE_STRUCT_LITERAL));
    alternative_set_label(alt_struct, "struct_literal");
    rule_add_alternative(rule, alt_struct);

    // Match expression. The statement grammar owns the arm and pattern
    // contract; the LL(*) direct primary path unwraps its expression
    // statement result when this rule is used in an expression context.
    Alternative* alt_match = alternative_create(arena);
    alternative_add(alt_match, element_rule_ref(arena, RULE_MATCH_EXPR));
    alternative_set_label(alt_match, "match_expr");
    rule_add_alternative(rule, alt_match);

    Alternative* alt_lambda = alternative_create(arena);
    alternative_add(alt_lambda, element_rule_ref(arena, RULE_LAMBDA_EXPR));
    alternative_set_label(alt_lambda, "lambda_expr");
    rule_add_alternative(rule, alt_lambda);

    Alternative* alt_interpolation = alternative_create(arena);
    alternative_add(alt_interpolation, element_rule_ref(arena, RULE_INTERPOLATED_STRING));
    alternative_set_label(alt_interpolation, "interpolated_string");
    rule_add_alternative(rule, alt_interpolation);

    Alternative* alt_comptime = alternative_create(arena);
    alternative_add(alt_comptime, element_rule_ref(arena, RULE_COMPTIME_EXPR));
    alternative_set_label(alt_comptime, "comptime_expr");
    rule_add_alternative(rule, alt_comptime);

    Alternative* alt_macro = alternative_create(arena);
    alternative_add(alt_macro, element_rule_ref(arena, RULE_MACRO_CALL));
    alternative_set_label(alt_macro, "macro_call");
    rule_add_alternative(rule, alt_macro);

    Alternative* alt_object = alternative_create(arena);
    alternative_add(alt_object, element_rule_ref(arena, RULE_OBJECT_LITERAL));
    alternative_set_label(alt_object, "object_literal");
    rule_add_alternative(rule, alt_object);

    return rule;
}

/**
 * literal
 *   : INTEGER_LITERAL
 *   | FLOAT_LITERAL
 *   | STRING_LITERAL
 *   | CHAR_LITERAL
 *   | 'true'
 *   | 'false'
 *   | 'null'
 *   | 'undefined'
 */
GrammarRule* vj_rule_literal_cpp_impl(Arena* arena) {
    GrammarRule* rule = rule_create(arena, "literal", RULE_LITERAL);

    Alternative* alt_int = alternative_create(arena);
    alternative_add(alt_int, element_token(arena, TOKEN_INTEGER));
    alternative_set_action(alt_int, action_build_literal);
    rule_add_alternative(rule, alt_int);

    Alternative* alt_hex = alternative_create(arena);
    alternative_add(alt_hex, element_token(arena, TOKEN_HEX));
    alternative_set_action(alt_hex, action_build_literal);
    rule_add_alternative(rule, alt_hex);

    Alternative* alt_binary = alternative_create(arena);
    alternative_add(alt_binary, element_token(arena, TOKEN_BINARY));
    alternative_set_action(alt_binary, action_build_literal);
    rule_add_alternative(rule, alt_binary);

    Alternative* alt_octal = alternative_create(arena);
    alternative_add(alt_octal, element_token(arena, TOKEN_OCTAL));
    alternative_set_action(alt_octal, action_build_literal);
    rule_add_alternative(rule, alt_octal);

    Alternative* alt_float = alternative_create(arena);
    alternative_add(alt_float, element_token(arena, TOKEN_FLOAT));
    alternative_set_action(alt_float, action_build_literal);
    rule_add_alternative(rule, alt_float);

    Alternative* alt_string = alternative_create(arena);
    alternative_add(alt_string, element_token(arena, TOKEN_STRING));
    alternative_set_action(alt_string, action_build_literal);
    rule_add_alternative(rule, alt_string);

    Alternative* alt_char = alternative_create(arena);
    alternative_add(alt_char, element_token(arena, TOKEN_CHAR));
    alternative_set_action(alt_char, action_build_literal);
    rule_add_alternative(rule, alt_char);

    Alternative* alt_true = alternative_create(arena);
    alternative_add(alt_true, element_token(arena, TOKEN_KW_TRUE));
    alternative_set_action(alt_true, action_build_literal);
    rule_add_alternative(rule, alt_true);

    Alternative* alt_false = alternative_create(arena);
    alternative_add(alt_false, element_token(arena, TOKEN_KW_FALSE));
    alternative_set_action(alt_false, action_build_literal);
    rule_add_alternative(rule, alt_false);

    Alternative* alt_null = alternative_create(arena);
    alternative_add(alt_null, element_token(arena, TOKEN_KW_NULL));
    alternative_set_action(alt_null, action_build_literal);
    rule_add_alternative(rule, alt_null);

    Alternative* alt_undefined = alternative_create(arena);
    alternative_add(alt_undefined, element_token(arena, TOKEN_KW_UNDEFINED));
    alternative_set_action(alt_undefined, action_build_literal);
    rule_add_alternative(rule, alt_undefined);

    return rule;
}

/**
 * array_literal : '[' (array_element (',' array_element)* ','?)? ']'
 * array_element : '...' expr | expr
 */
GrammarRule* vj_rule_array_literal_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_token(arena, TOKEN_LBRACKET));

    RuleElement* spread_element = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_ELLIPSIS),
        element_rule_ref(arena, RULE_EXPR)
    });
    RuleElement* array_element = element_choice(arena, 2, (RuleElement*[]){
        spread_element,
        element_rule_ref(arena, RULE_EXPR)
    });
    RuleElement* comma_element = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_COMMA),
        array_element
    });
    RuleElement* rest_elements = element_star(arena, comma_element);
    RuleElement* trailing_comma = element_optional(arena, element_token(arena, TOKEN_COMMA));
    RuleElement* element_list = element_sequence(arena, 3, (RuleElement*[]){
        array_element, rest_elements, trailing_comma
    });
    alternative_add(alt, element_optional(arena, element_list));

    alternative_add(alt, element_token(arena, TOKEN_RBRACKET));

    GrammarRule* rule = rule_create(arena, "array_literal", RULE_ARRAY_LITERAL);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_array_literal_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * tuple_literal : '(' expr ',' expr* ','? ')'
 *
 * The comma is the tuple marker, so `(value,)` is a valid one-element tuple
 * while `(value)` remains a grouping expression.
 */
GrammarRule* vj_rule_tuple_literal_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_token(arena, TOKEN_LPAREN));
    alternative_add(alt, element_rule_ref(arena, RULE_EXPR));

    // (',' expr)+
    RuleElement* comma_expr = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_COMMA),
        element_rule_ref(arena, RULE_EXPR)
    });
    alternative_add(alt, element_plus(arena, comma_expr));

    alternative_add(alt, element_optional(arena, element_token(arena, TOKEN_COMMA)));
    alternative_add(alt, element_token(arena, TOKEN_RPAREN));

    GrammarRule* rule = rule_create(arena, "tuple_literal", RULE_TUPLE_LITERAL);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_tuple_literal_impl);
    rule_add_alternative(rule, alt);

    Alternative* one_element = alternative_create(arena);
    alternative_add(one_element, element_token(arena, TOKEN_LPAREN));
    alternative_add(one_element, element_rule_ref(arena, RULE_EXPR));
    alternative_add(one_element, element_token(arena, TOKEN_COMMA));
    alternative_add(one_element, element_token(arena, TOKEN_RPAREN));
    rule_add_alternative(rule, one_element);
    return rule;
}

/**
 * struct_literal : identifier '{' (identifier ':' expr (',' identifier ':' expr)* ','?)? '}'
 */
GrammarRule* vj_rule_struct_literal_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    // The default LL(*) parser currently accepts a concrete named type here,
    // not arbitrary array/function/optional type syntax.
    alternative_add(alt, element_rule_ref(arena, RULE_IDENTIFIER));
    alternative_add(alt, element_token(arena, TOKEN_LBRACE));
    alternative_add(alt, element_star(arena, element_token(arena, TOKEN_NEWLINE)));

    // field initializers: identifier ':' expr
    RuleElement* field_init = element_sequence(arena, 3, (RuleElement*[]){
        element_rule_ref(arena, RULE_IDENTIFIER),
        element_token(arena, TOKEN_COLON),
        element_rule_ref(arena, RULE_EXPR)
    });

    // (',' identifier ':' expr)*
    RuleElement* comma_field = element_sequence(arena, 3, (RuleElement*[]){
        element_token(arena, TOKEN_COMMA),
        element_star(arena, element_token(arena, TOKEN_NEWLINE)),
        field_init
    });
    RuleElement* rest_fields = element_star(arena, comma_field);
    RuleElement* trailing_comma = element_optional(arena, element_token(arena, TOKEN_COMMA));
    RuleElement* trailing_newlines = element_star(arena, element_token(arena, TOKEN_NEWLINE));

    RuleElement* field_list = element_sequence(arena, 4, (RuleElement*[]){
        field_init, rest_fields, trailing_comma, trailing_newlines
    });
    alternative_add(alt, element_optional(arena, field_list));

    alternative_add(alt, element_token(arena, TOKEN_RBRACE));

    GrammarRule* rule = rule_create(arena, "struct_literal", RULE_STRUCT_LITERAL);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_struct_literal_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * object_literal : '{' NEWLINE* (object_field (',' NEWLINE* object_field)* ','?)? NEWLINE* '}'
 * object_field : '...' expr | key ':' expr | identifier
 */
GrammarRule* vj_rule_object_literal_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);
    alternative_add(alt, element_token(arena, TOKEN_LBRACE));
    alternative_add(alt, element_star(arena, element_token(arena, TOKEN_NEWLINE)));

    RuleElement* key = element_choice(arena, 2, (RuleElement*[]){
        element_rule_ref(arena, RULE_IDENTIFIER),
        element_token(arena, TOKEN_STRING),
    });
    RuleElement* named_field = element_sequence(arena, 3, (RuleElement*[]){
        key, element_token(arena, TOKEN_COLON), element_rule_ref(arena, RULE_EXPR),
    });
    RuleElement* shorthand_field = element_sequence(arena, 1, (RuleElement*[]){
        element_rule_ref(arena, RULE_IDENTIFIER),
    });
    RuleElement* spread_field = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_ELLIPSIS),
        element_rule_ref(arena, RULE_EXPR),
    });
    RuleElement* field = element_choice(arena, 3, (RuleElement*[]){
        spread_field,
        named_field,
        shorthand_field,
    });
    RuleElement* next_field = element_sequence(arena, 3, (RuleElement*[]){
        element_token(arena, TOKEN_COMMA),
        element_star(arena, element_token(arena, TOKEN_NEWLINE)),
        field,
    });
    RuleElement* fields = element_sequence(arena, 3, (RuleElement*[]){
        field,
        element_star(arena, next_field),
        element_optional(arena, element_token(arena, TOKEN_COMMA)),
    });
    alternative_add(alt, element_optional(arena, fields));
    alternative_add(alt, element_star(arena, element_token(arena, TOKEN_NEWLINE)));
    alternative_add(alt, element_token(arena, TOKEN_RBRACE));

    GrammarRule* rule = rule_create(arena, "object_literal", RULE_OBJECT_LITERAL);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_object_literal_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/** grouping_expr : '(' NEWLINE* expr NEWLINE* ')' */
GrammarRule* vj_rule_grouping_expr_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);
    alternative_add(alt, element_token(arena, TOKEN_LPAREN));
    alternative_add(alt, element_star(arena, element_token(arena, TOKEN_NEWLINE)));
    alternative_add(alt, element_rule_ref(arena, RULE_EXPR));
    alternative_add(alt, element_star(arena, element_token(arena, TOKEN_NEWLINE)));
    alternative_add(alt, element_token(arena, TOKEN_RPAREN));
    GrammarRule* rule = rule_create(arena, "grouping_expr", RULE_GROUPING_EXPR);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_grouping_expr_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/** lambda_expr : '(' lambda_params? ')' '=>' (block | expr) */
GrammarRule* vj_rule_lambda_expr_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);
    alternative_add(alt, element_token(arena, TOKEN_LPAREN));
    RuleElement* annotation = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_COLON), element_rule_ref(arena, RULE_TYPE),
    });
    RuleElement* lambda_param = element_sequence(arena, 2, (RuleElement*[]){
        element_rule_ref(arena, RULE_IDENTIFIER), element_optional(arena, annotation),
    });
    RuleElement* next_param = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_COMMA), lambda_param,
    });
    RuleElement* params = element_sequence(arena, 2, (RuleElement*[]){
        lambda_param, element_star(arena, next_param),
    });
    alternative_add(alt, element_optional(arena, params));
    alternative_add(alt, element_token(arena, TOKEN_RPAREN));
    alternative_add(alt, element_token(arena, TOKEN_FAT_ARROW));
    alternative_add(alt, element_choice(arena, 2, (RuleElement*[]){
        element_rule_ref(arena, RULE_BLOCK), element_rule_ref(arena, RULE_EXPR),
    }));
    GrammarRule* rule = rule_create(arena, "lambda_expr", RULE_LAMBDA_EXPR);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_lambda_expr_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/** interpolated_string : STRING_PART? ('${' expr '}' (STRING_PART | STRING)?)+ */
GrammarRule* vj_rule_interpolated_string_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);
    alternative_add(alt, element_optional(arena, element_token(arena, TOKEN_STRING_PART)));
    RuleElement* continuation = element_choice(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_STRING_PART), element_token(arena, TOKEN_STRING),
    });
    RuleElement* interpolation = element_sequence(arena, 4, (RuleElement*[]){
        element_token(arena, TOKEN_INTERP_START),
        element_rule_ref(arena, RULE_EXPR),
        element_token(arena, TOKEN_INTERP_END),
        element_optional(arena, continuation),
    });
    alternative_add(alt, element_plus(arena, interpolation));
    GrammarRule* rule = rule_create(arena, "interpolated_string", RULE_INTERPOLATED_STRING);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_interpolated_string_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/** match_expr : match_stmt */
GrammarRule* vj_rule_match_expr_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);
    alternative_add(alt, element_rule_ref(arena, RULE_MATCH_STMT));
    GrammarRule* rule = rule_create(arena, "match_expr", RULE_MATCH_EXPR);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_match_expr_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/** comptime_expr : 'comptime' (block | expr) */
GrammarRule* vj_rule_comptime_expr_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);
    alternative_add(alt, element_token(arena, TOKEN_KW_COMPTIME));
    alternative_add(alt, element_choice(arena, 2, (RuleElement*[]){
        element_rule_ref(arena, RULE_BLOCK), element_rule_ref(arena, RULE_EXPR),
    }));
    GrammarRule* rule = rule_create(arena, "comptime_expr", RULE_COMPTIME_EXPR);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_comptime_expr_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/** macro_call : '@' identifier ('(' (expr (',' expr)*)? ')')? */
GrammarRule* vj_rule_macro_call_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);
    alternative_add(alt, element_token(arena, TOKEN_AT));
    alternative_add(alt, element_rule_ref(arena, RULE_IDENTIFIER));
    RuleElement* next_arg = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_COMMA), element_rule_ref(arena, RULE_EXPR),
    });
    RuleElement* args = element_sequence(arena, 2, (RuleElement*[]){
        element_rule_ref(arena, RULE_EXPR), element_star(arena, next_arg),
    });
    RuleElement* call_args = element_sequence(arena, 3, (RuleElement*[]){
        element_token(arena, TOKEN_LPAREN),
        element_optional(arena, args),
        element_token(arena, TOKEN_RPAREN),
    });
    alternative_add(alt, element_optional(arena, call_args));
    GrammarRule* rule = rule_create(arena, "macro_call", RULE_MACRO_CALL);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_macro_call_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

}  // namespace vj::parser
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
