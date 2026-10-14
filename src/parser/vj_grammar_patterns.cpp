/**
 * @file vj_grammar_patterns.cpp
 * @brief VJ Language grammar - pattern matching rules
 */

#include "vj/arena.hpp"
#include "vj/parser/vj_grammar_patterns_impl.hpp"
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
// Pattern Rules
// ============================================================================

/**
 * pattern : or_pattern
 */
GrammarRule* vj_rule_pattern_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);
    alternative_add(alt, element_rule_ref(arena, RULE_OR_PATTERN));
    
    GrammarRule* rule = rule_create(arena, "pattern", RULE_PATTERN);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_pattern_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * or_pattern : pattern_primary ('|' pattern_primary)*
 */
GrammarRule* vj_rule_or_pattern_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);
    
    alternative_add(alt, element_rule_ref(arena, RULE_PATTERN_PRIMARY));
    
    // ('|' pattern_primary)*
    RuleElement* or_right = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_BIT_OR),
        element_rule_ref(arena, RULE_PATTERN_PRIMARY)
    });
    alternative_add(alt, element_star(arena, or_right));
    
    GrammarRule* rule = rule_create(arena, "or_pattern", RULE_OR_PATTERN);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_pattern_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * pattern_primary
 *   : '_'                               # wildcard
 *   | identifier                        # binding
 *   | literal                           # literal
 *   | tuple_pattern                     # tuple
 *   | array_pattern                     # array/slice
 *   | struct_pattern                    # struct
 *   | enum_pattern                      # enum variant
 *   | '(' pattern ')'                   # parenthesized
 */
GrammarRule* vj_rule_pattern_primary_cpp_impl(Arena* arena) {
    GrammarRule* rule = rule_create(arena, "pattern_primary", RULE_PATTERN_PRIMARY);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_pattern_impl);
    
    // Wildcard: _
    Alternative* alt_wildcard = alternative_create(arena);
    alternative_add(alt_wildcard, element_token_text(arena, TOKEN_IDENTIFIER, "_"));
    alternative_set_label(alt_wildcard, "wildcard");
    rule_add_alternative(rule, alt_wildcard);
    
    // Enum pattern (try before simple identifier since it includes qualified names)
    Alternative* alt_enum = alternative_create(arena);
    alternative_add(alt_enum, element_rule_ref(arena, RULE_ENUM_PATTERN));
    rule_add_alternative(rule, alt_enum);
    
    // Struct pattern (try before simple identifier)
    Alternative* alt_struct = alternative_create(arena);
    alternative_add(alt_struct, element_rule_ref(arena, RULE_STRUCT_PATTERN));
    rule_add_alternative(rule, alt_struct);
    
    // Binding: identifier (try after qualified patterns)
    Alternative* alt_binding = alternative_create(arena);
    alternative_add(alt_binding, element_rule_ref(arena, RULE_IDENTIFIER));
    alternative_set_label(alt_binding, "binding");
    rule_add_alternative(rule, alt_binding);
    
    // Literal or Range pattern: literal ( (.. | ..=) literal )?
    // This handles both plain literals and range patterns in one alternative
    Alternative* alt_literal_or_range = alternative_create(arena);
    alternative_add(alt_literal_or_range, element_rule_ref(arena, RULE_LITERAL));
    
    // Optional range suffix: (.. | ..=) literal
    RuleElement* range_op = element_choice(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_DOT_DOT),
        element_token(arena, TOKEN_DOT_DOT_EQ)
    });
    RuleElement* range_suffix = element_sequence(arena, 2, (RuleElement*[]){
        range_op,
        element_rule_ref(arena, RULE_LITERAL)
    });
    alternative_add(alt_literal_or_range, element_optional(arena, range_suffix));
    
    alternative_set_label(alt_literal_or_range, "literal_or_range");
    rule_add_alternative(rule, alt_literal_or_range);
    
    // Tuple pattern
    Alternative* alt_tuple = alternative_create(arena);
    alternative_add(alt_tuple, element_rule_ref(arena, RULE_TUPLE_PATTERN));
    rule_add_alternative(rule, alt_tuple);
    
    // Array pattern
    Alternative* alt_array = alternative_create(arena);
    alternative_add(alt_array, element_rule_ref(arena, RULE_ARRAY_PATTERN));
    rule_add_alternative(rule, alt_array);
    
    // Parenthesized pattern
    Alternative* alt_paren = alternative_create(arena);
    alternative_add(alt_paren, element_token(arena, TOKEN_LPAREN));
    alternative_add(alt_paren, element_rule_ref(arena, RULE_PATTERN));
    alternative_add(alt_paren, element_token(arena, TOKEN_RPAREN));
    rule_add_alternative(rule, alt_paren);
    
    return rule;
}

/**
 * tuple_pattern : '(' pattern (',' pattern)+ ','? ')'
 */
GrammarRule* vj_rule_tuple_pattern_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);
    
    alternative_add(alt, element_token(arena, TOKEN_LPAREN));
    alternative_add(alt, element_rule_ref(arena, RULE_PATTERN));
    
    // (',' pattern)+
    RuleElement* comma_pattern = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_COMMA),
        element_rule_ref(arena, RULE_PATTERN)
    });
    alternative_add(alt, element_plus(arena, comma_pattern));
    
    alternative_add(alt, element_optional(arena, element_token(arena, TOKEN_COMMA)));
    alternative_add(alt, element_token(arena, TOKEN_RPAREN));
    GrammarRule* rule = rule_create(arena, "tuple_pattern", RULE_TUPLE_PATTERN);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_pattern_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * array_pattern
 *   : '[' ']'                                    # empty
 *   : '[' pattern (',' pattern)* ','? ']'        # fixed
 *   : '[' pattern (',' pattern)* ',' '...' identifier ','? ']'
 *   : '[' '...' identifier ','? ']'
 */
GrammarRule* vj_rule_array_pattern_cpp_impl(Arena* arena) {
    GrammarRule* rule = rule_create(arena, "array_pattern", RULE_ARRAY_PATTERN);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_pattern_impl);
    
    // Empty: []
    Alternative* alt_empty = alternative_create(arena);
    alternative_add(alt_empty, element_token(arena, TOKEN_LBRACKET));
    alternative_add(alt_empty, element_token(arena, TOKEN_RBRACKET));
    alternative_set_label(alt_empty, "empty");
    rule_add_alternative(rule, alt_empty);
    
    // Prefix plus final rest binding: [pattern, pattern, ...rest]
    Alternative* alt_rest = alternative_create(arena);
    alternative_add(alt_rest, element_token(arena, TOKEN_LBRACKET));
    alternative_add(alt_rest, element_rule_ref(arena, RULE_PATTERN));
    
    RuleElement* comma_pattern = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_COMMA),
        element_rule_ref(arena, RULE_PATTERN)
    });
    alternative_add(alt_rest, element_star(arena, comma_pattern));
    alternative_add(alt_rest, element_token(arena, TOKEN_COMMA));
    alternative_add(alt_rest, element_token(arena, TOKEN_ELLIPSIS));
    alternative_add(alt_rest, element_rule_ref(arena, RULE_IDENTIFIER));
    alternative_add(alt_rest, element_optional(arena, element_token(arena, TOKEN_COMMA)));
    alternative_add(alt_rest, element_token(arena, TOKEN_RBRACKET));
    alternative_set_label(alt_rest, "rest");
    rule_add_alternative(rule, alt_rest);

    // Rest-only: [...rest]
    Alternative* alt_rest_only = alternative_create(arena);
    alternative_add(alt_rest_only, element_token(arena, TOKEN_LBRACKET));
    alternative_add(alt_rest_only, element_token(arena, TOKEN_ELLIPSIS));
    alternative_add(alt_rest_only, element_rule_ref(arena, RULE_IDENTIFIER));
    alternative_add(alt_rest_only, element_optional(arena, element_token(arena, TOKEN_COMMA)));
    alternative_add(alt_rest_only, element_token(arena, TOKEN_RBRACKET));
    alternative_set_label(alt_rest_only, "rest_only");
    rule_add_alternative(rule, alt_rest_only);
    
    // Fixed: [pattern, pattern]
    Alternative* alt_fixed = alternative_create(arena);
    alternative_add(alt_fixed, element_token(arena, TOKEN_LBRACKET));
    alternative_add(alt_fixed, element_rule_ref(arena, RULE_PATTERN));
    alternative_add(alt_fixed, element_star(arena, comma_pattern));
    alternative_add(alt_fixed, element_optional(arena, element_token(arena, TOKEN_COMMA)));
    alternative_add(alt_fixed, element_token(arena, TOKEN_RBRACKET));
    alternative_set_label(alt_fixed, "fixed");
    rule_add_alternative(rule, alt_fixed);
    
    return rule;
}

/**
 * struct_pattern : qualified_name? '{' (field_pattern (',' field_pattern)* ','?)? '}'
 * field_pattern  : identifier (':' pattern)?
 */
GrammarRule* vj_rule_struct_pattern_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);
    
    alternative_add(alt, element_optional(arena, element_rule_ref(arena, RULE_QUALIFIED_NAME)));
    alternative_add(alt, element_token(arena, TOKEN_LBRACE));
    
    RuleElement* field = element_sequence(arena, 2, (RuleElement*[]){
        element_rule_ref(arena, RULE_IDENTIFIER),
        element_optional(arena, element_sequence(arena, 2, (RuleElement*[]){
            element_token(arena, TOKEN_COLON),
            element_rule_ref(arena, RULE_PATTERN)
        }))
    });
    RuleElement* comma_field = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_COMMA),
        field
    });
    RuleElement* rest_fields = element_star(arena, comma_field);
    RuleElement* trailing_comma = element_optional(arena, element_token(arena, TOKEN_COMMA));
    RuleElement* field_list = element_sequence(arena, 3, (RuleElement*[]){
        field, rest_fields, trailing_comma
    });
    alternative_add(alt, element_optional(arena, field_list));
    
    alternative_add(alt, element_token(arena, TOKEN_RBRACE));
    GrammarRule* rule = rule_create(arena, "struct_pattern", RULE_STRUCT_PATTERN);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_pattern_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * enum_pattern : qualified_name ('(' pattern (',' pattern)* ')')?
 */
GrammarRule* vj_rule_enum_pattern_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);
    
    alternative_add(alt, element_rule_ref(arena, RULE_QUALIFIED_NAME));
    
    // Tuple variant: ( pattern (',' pattern)* )?
    RuleElement* first_pattern = element_rule_ref(arena, RULE_PATTERN);
    RuleElement* comma_pattern = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_COMMA),
        element_rule_ref(arena, RULE_PATTERN)
    });
    RuleElement* rest_patterns = element_star(arena, comma_pattern);
    RuleElement* pattern_list = element_sequence(arena, 2, (RuleElement*[]){
        first_pattern, rest_patterns
    });
    
    RuleElement* tuple_variant = element_sequence(arena, 3, (RuleElement*[]){
        element_token(arena, TOKEN_LPAREN),
        element_optional(arena, pattern_list),
        element_token(arena, TOKEN_RPAREN)
    });
    alternative_add(alt, element_optional(arena, tuple_variant));
    
    GrammarRule* rule = rule_create(arena, "enum_pattern", RULE_ENUM_PATTERN);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_pattern_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

}  // namespace vj::parser
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
