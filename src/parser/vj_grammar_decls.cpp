/**
 * @file vj_grammar_decls.cpp
 * @brief VJ Language grammar - declaration rules
 */

#include "vj/arena.hpp"
#include "vj/parser/vj_grammar_decls_impl.hpp"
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
// Declaration Rules
// ============================================================================

/**
 * var_decl : visibility ('let' ('mut')? | 'mut') identifier (':' type)? ('=' expr)? ';'?
 */
GrammarRule* vj_rule_var_decl_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_VISIBILITY));

    // 'let' ('mut')? | 'mut'
    RuleElement* let_mut = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_KW_LET),
        element_token(arena, TOKEN_KW_MUT)
    });
    RuleElement* let_or_mut = element_choice(arena, 3, (RuleElement*[]){
        let_mut,
        element_token(arena, TOKEN_KW_LET),
        element_token(arena, TOKEN_KW_MUT)
    });
    alternative_add(alt, let_or_mut);

    alternative_add(alt, element_rule_ref(arena, RULE_IDENTIFIER));

    // (':' type)?
    RuleElement* type_annotation = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_COLON),
        element_rule_ref(arena, RULE_TYPE)
    });
    alternative_add(alt, element_optional(arena, type_annotation));

    // ('=' expr)?
    RuleElement* initializer = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_ASSIGN),
        element_rule_ref(arena, RULE_EXPR)
    });
    alternative_add(alt, element_optional(arena, initializer));

    alternative_add(alt, element_optional(arena, element_token(arena, TOKEN_SEMICOLON)));
    alternative_set_action(alt, action_build_var_decl);

    GrammarRule* rule = rule_create(arena, "var_decl", RULE_VAR_DECL);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * var_decl_no_semi : visibility ('let' ('mut')? | 'mut') identifier (':' type)? ('=' expr)?
 *
 * Like var_decl but without trailing semicolon - used in for loop init clause.
 */
GrammarRule* vj_rule_var_decl_no_semi_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_VISIBILITY));

    // 'let' ('mut')? | 'mut'
    RuleElement* let_mut = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_KW_LET),
        element_token(arena, TOKEN_KW_MUT)
    });
    RuleElement* let_or_mut = element_choice(arena, 3, (RuleElement*[]){
        let_mut,
        element_token(arena, TOKEN_KW_LET),
        element_token(arena, TOKEN_KW_MUT)
    });
    alternative_add(alt, let_or_mut);

    alternative_add(alt, element_rule_ref(arena, RULE_IDENTIFIER));

    // (':' type)?
    RuleElement* type_annotation = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_COLON),
        element_rule_ref(arena, RULE_TYPE)
    });
    alternative_add(alt, element_optional(arena, type_annotation));

    // ('=' expr)?
    RuleElement* initializer = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_ASSIGN),
        element_rule_ref(arena, RULE_EXPR)
    });
    alternative_add(alt, element_optional(arena, initializer));

    // Note: No semicolon here - that's the whole point!
    alternative_set_action(alt, action_build_var_decl);

    GrammarRule* rule = rule_create(arena, "var_decl_no_semi", RULE_VAR_DECL_NO_SEMI);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * func_decl : visibility 'func' identifier generic_params? param_list ('->' type)? block
 */
GrammarRule* vj_rule_func_decl_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_VISIBILITY));
    RuleElement* func_kw = element_choice(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_KW_FUNC),
        element_token(arena, TOKEN_KW_FN)
    });
    alternative_add(alt, func_kw);
    alternative_add(alt, element_rule_ref(arena, RULE_IDENTIFIER));

    // generic_params? - optional type parameters
    alternative_add(alt, element_optional(arena, element_rule_ref(arena, RULE_GENERIC_PARAMS)));

    alternative_add(alt, element_rule_ref(arena, RULE_PARAM_LIST));

    // ('->' type)?
    RuleElement* return_type = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_ARROW),
        element_rule_ref(arena, RULE_TYPE)
    });
    alternative_add(alt, element_optional(arena, return_type));

    alternative_add(alt, element_rule_ref(arena, RULE_BLOCK));
    alternative_set_action(alt, action_build_func_decl);

    GrammarRule* rule = rule_create(arena, "func_decl", RULE_FUNC_DECL);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * param_list : '(' (param (',' param)*)? ')'
 */
GrammarRule* vj_rule_param_list_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_token(arena, TOKEN_LPAREN));

    // (param (',' param)*)?
    RuleElement* first_param = element_rule_ref(arena, RULE_PARAM);
    RuleElement* comma_param = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_COMMA),
        element_rule_ref(arena, RULE_PARAM)
    });
    RuleElement* rest_params = element_star(arena, comma_param);
    RuleElement* param_list = element_sequence(arena, 2, (RuleElement*[]){
        first_param, rest_params
    });
    alternative_add(alt, element_optional(arena, param_list));

    alternative_add(alt, element_token(arena, TOKEN_RPAREN));
    alternative_set_list_action(alt, action_build_param_list);

    GrammarRule* rule = rule_create(arena, "param_list", RULE_PARAM_LIST);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_param_list_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * param : identifier ':' type '...'? ('=' expr)?
 */
GrammarRule* vj_rule_param_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_IDENTIFIER));
    alternative_add(alt, element_token(arena, TOKEN_COLON));
    alternative_add(alt, element_rule_ref(arena, RULE_TYPE));
    alternative_add(alt, element_optional(arena, element_token(arena, TOKEN_ELLIPSIS)));
    RuleElement* default_value_elements[] = {
        element_token(arena, TOKEN_ASSIGN),
        element_rule_ref(arena, RULE_EXPR),
    };
    alternative_add(alt, element_optional(
        arena, element_sequence(arena, 2, default_value_elements)));
    alternative_set_action(alt, action_build_param);

    GrammarRule* rule = rule_create(arena, "param", RULE_PARAM);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_param_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * struct_decl : visibility 'struct' identifier generic_params? '{' struct_member* '}'
 */
GrammarRule* vj_rule_struct_decl_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_VISIBILITY));
    alternative_add(alt, element_token(arena, TOKEN_KW_STRUCT));
    alternative_add(alt, element_rule_ref(arena, RULE_IDENTIFIER));

    // generic_params? - optional type parameters
    alternative_add(alt, element_optional(arena, element_rule_ref(arena, RULE_GENERIC_PARAMS)));

    alternative_add(alt, element_token(arena, TOKEN_LBRACE));
    alternative_add(alt, element_star(arena, element_token(arena, TOKEN_NEWLINE)));

    RuleElement* member_with_newlines = element_sequence(arena, 2, (RuleElement*[]){
        element_rule_ref(arena, RULE_STRUCT_MEMBER),
        element_star(arena, element_token(arena, TOKEN_NEWLINE))
    });
    alternative_add(alt, element_star(arena, member_with_newlines));
    alternative_add(alt, element_token(arena, TOKEN_RBRACE));
    alternative_set_action(alt, action_build_struct_decl);

    GrammarRule* rule = rule_create(arena, "struct_decl", RULE_STRUCT_DECL);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_struct_decl_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * struct_member : struct_field | func_decl
 *
 * `func_decl` owns both named methods and `func operator...` methods. Decorators,
 * accessors, and static members are intentionally absent until those features
 * gain semantic ownership; unsupported syntax must not appear as a registered
 * but unreachable grammar rule.
 */
GrammarRule* vj_rule_struct_member_cpp_impl(Arena* arena) {
    GrammarRule* rule = rule_create(arena, "struct_member", RULE_STRUCT_MEMBER);
    Alternative* field = alternative_create(arena);
    alternative_add(field, element_rule_ref(arena, RULE_STRUCT_FIELD));
    rule_add_alternative(rule, field);
    Alternative* method = alternative_create(arena);
    alternative_add(method, element_rule_ref(arena, RULE_FUNC_DECL));
    rule_add_alternative(rule, method);
    return rule;
}

/**
 * struct_field : visibility readonly? identifier ':' type ('=' expr)? ','?
 */
GrammarRule* vj_rule_struct_field_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_VISIBILITY));
    alternative_add(alt, element_optional(arena, element_token(arena, TOKEN_KW_READONLY)));
    alternative_add(alt, element_rule_ref(arena, RULE_IDENTIFIER));
    alternative_add(alt, element_token(arena, TOKEN_COLON));
    alternative_add(alt, element_rule_ref(arena, RULE_TYPE));
    RuleElement* default_elements[] = {
        element_token(arena, TOKEN_ASSIGN),
        element_rule_ref(arena, RULE_EXPR),
    };
    alternative_add(alt, element_optional(arena,
        element_sequence(arena, 2, default_elements)));
    alternative_add(alt, element_optional(arena, element_token(arena, TOKEN_COMMA)));
    alternative_set_action(alt, action_build_struct_field);

    GrammarRule* rule = rule_create(arena, "struct_field", RULE_STRUCT_FIELD);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * enum_decl : visibility 'enum' identifier generic_params? '{' enum_variant* '}'
 */
GrammarRule* vj_rule_enum_decl_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_VISIBILITY));
    alternative_add(alt, element_token(arena, TOKEN_KW_ENUM));
    alternative_add(alt, element_rule_ref(arena, RULE_IDENTIFIER));
    alternative_add(alt, element_optional(arena, element_rule_ref(arena, RULE_GENERIC_PARAMS)));
    alternative_add(alt, element_token(arena, TOKEN_LBRACE));
    alternative_add(alt, element_star(arena, element_token(arena, TOKEN_NEWLINE)));
    RuleElement* variant_with_newlines = element_sequence(arena, 2, (RuleElement*[]){
        element_rule_ref(arena, RULE_ENUM_VARIANT),
        element_star(arena, element_token(arena, TOKEN_NEWLINE))
    });
    alternative_add(alt, element_star(arena, variant_with_newlines));
    alternative_add(alt, element_token(arena, TOKEN_RBRACE));

    GrammarRule* rule = rule_create(arena, "enum_decl", RULE_ENUM_DECL);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_enum_decl_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * enum_variant : identifier (tuple_payload | struct_payload)? ','?
 */
GrammarRule* vj_rule_enum_variant_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_IDENTIFIER));

    // Tuple variant: ( type (',' type)* )?
    RuleElement* first_type = element_rule_ref(arena, RULE_TYPE);
    RuleElement* comma_type = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_COMMA),
        element_rule_ref(arena, RULE_TYPE)
    });
    RuleElement* rest_types = element_star(arena, comma_type);
    RuleElement* type_list = element_sequence(arena, 2, (RuleElement*[]){
        first_type, rest_types
    });

    RuleElement* tuple_variant = element_sequence(arena, 3, (RuleElement*[]){
        element_token(arena, TOKEN_LPAREN),
        type_list,
        element_token(arena, TOKEN_RPAREN)
    });
    RuleElement* struct_field_with_newlines = element_sequence(arena, 2, (RuleElement*[]){
        element_rule_ref(arena, RULE_STRUCT_FIELD),
        element_star(arena, element_token(arena, TOKEN_NEWLINE))
    });
    RuleElement* struct_variant = element_sequence(arena, 4, (RuleElement*[]){
        element_token(arena, TOKEN_LBRACE),
        element_star(arena, element_token(arena, TOKEN_NEWLINE)),
        element_star(arena, struct_field_with_newlines),
        element_token(arena, TOKEN_RBRACE)
    });
    RuleElement* payload = element_choice(arena, 2, (RuleElement*[]){
        tuple_variant,
        struct_variant
    });
    alternative_add(alt, element_optional(arena, payload));

    alternative_add(alt, element_optional(arena, element_token(arena, TOKEN_COMMA)));

    GrammarRule* rule = rule_create(arena, "enum_variant", RULE_ENUM_VARIANT);
    rule_add_alternative(rule, alt);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_enum_variant_impl);
    return rule;
}

/**
 * trait_decl : visibility 'interface' identifier generic_params?
 *              (':' type (',' type)*)? '{' trait_item* '}'
 */
GrammarRule* vj_rule_trait_decl_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_VISIBILITY));
    alternative_add(alt, element_token(arena, TOKEN_KW_INTERFACE));
    alternative_add(alt, element_rule_ref(arena, RULE_IDENTIFIER));

    // generic_params? - optional type parameters
    alternative_add(alt, element_optional(arena, element_rule_ref(arena, RULE_GENERIC_PARAMS)));

    RuleElement* additional_base = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_COMMA),
        element_rule_ref(arena, RULE_TYPE),
    });
    RuleElement* base_interfaces = element_sequence(arena, 3, (RuleElement*[]){
        element_token(arena, TOKEN_COLON),
        element_rule_ref(arena, RULE_TYPE),
        element_star(arena, additional_base),
    });
    alternative_add(alt, element_optional(arena, base_interfaces));

    alternative_add(alt, element_token(arena, TOKEN_LBRACE));
    // trait_item* - zero or more trait items (methods and fields)
    alternative_add(alt, element_star(arena, element_rule_ref(arena, RULE_TRAIT_ITEM)));
    alternative_add(alt, element_token(arena, TOKEN_RBRACE));
    alternative_set_action(alt, action_build_trait_decl);

    GrammarRule* rule = rule_create(arena, "trait_decl", RULE_TRAIT_DECL);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * impl_decl : 'impl' generic_params? type ('for' type)? '{' impl_item* '}'
 */
GrammarRule* vj_rule_impl_decl_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_token(arena, TOKEN_KW_IMPL));

    // generic_params? - optional type parameters
    alternative_add(alt, element_optional(arena, element_rule_ref(arena, RULE_GENERIC_PARAMS)));

    alternative_add(alt, element_rule_ref(arena, RULE_TYPE));

    // ('for' type)?
    RuleElement* for_type = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_KW_FOR),
        element_rule_ref(arena, RULE_TYPE)
    });
    alternative_add(alt, element_optional(arena, for_type));

    alternative_add(alt, element_token(arena, TOKEN_LBRACE));
    // impl_item* - zero or more impl items (method implementations)
    alternative_add(alt, element_star(arena, element_rule_ref(arena, RULE_IMPL_ITEM)));
    alternative_add(alt, element_token(arena, TOKEN_RBRACE));
    alternative_set_action(alt, action_build_impl_decl);

    GrammarRule* rule = rule_create(arena, "impl_decl", RULE_IMPL_DECL);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * type_alias : visibility 'type' identifier generic_params? '=' type ';'?
 */
GrammarRule* vj_rule_type_alias_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_VISIBILITY));
    alternative_add(alt, element_token(arena, TOKEN_KW_TYPE));
    alternative_add(alt, element_rule_ref(arena, RULE_IDENTIFIER));

    // generic_params? - optional type parameters
    alternative_add(alt, element_optional(arena, element_rule_ref(arena, RULE_GENERIC_PARAMS)));

    alternative_add(alt, element_token(arena, TOKEN_ASSIGN));
    alternative_add(alt, element_rule_ref(arena, RULE_TYPE));
    alternative_add(alt, element_optional(arena, element_token(arena, TOKEN_SEMICOLON)));
    alternative_set_action(alt, action_build_type_alias_decl);

    GrammarRule* rule = rule_create(arena, "type_alias", RULE_TYPE_ALIAS);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * const_decl : visibility 'const' identifier (':' type)? '=' expr ';'?
 */
GrammarRule* vj_rule_const_decl_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_VISIBILITY));
    alternative_add(alt, element_token(arena, TOKEN_KW_CONST));
    alternative_add(alt, element_rule_ref(arena, RULE_IDENTIFIER));
    RuleElement* type_annotation = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_COLON),
        element_rule_ref(arena, RULE_TYPE)
    });
    alternative_add(alt, element_optional(arena, type_annotation));
    alternative_add(alt, element_token(arena, TOKEN_ASSIGN));
    alternative_add(alt, element_rule_ref(arena, RULE_EXPR));
    alternative_add(alt, element_optional(arena, element_token(arena, TOKEN_SEMICOLON)));
    alternative_set_action(alt, action_build_const_decl);

    GrammarRule* rule = rule_create(arena, "const_decl", RULE_CONST_DECL);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * import_decl : 'import' qualified_name ('as' identifier)? ';'
 */
GrammarRule* vj_rule_import_decl_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_token(arena, TOKEN_KW_IMPORT));
    alternative_add(alt, element_rule_ref(arena, RULE_QUALIFIED_NAME));

    // ('as' identifier)?
    RuleElement* as_clause = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_KW_AS),
        element_rule_ref(arena, RULE_IDENTIFIER)
    });
    alternative_add(alt, element_optional(arena, as_clause));

    alternative_add(alt, element_token(arena, TOKEN_SEMICOLON));

    GrammarRule* rule = rule_create(arena, "import_decl", RULE_IMPORT_DECL);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_import_decl_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * module_decl : 'mod' identifier '{' NEWLINE* (module_item NEWLINE*)* '}'
 * module_item : var_decl | func_decl | struct_decl | enum_decl | trait_decl
 *             | impl_decl | type_alias | const_decl | import_decl
 *             | module_decl | export_decl | macro_decl
 */
GrammarRule* vj_rule_module_decl_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_token(arena, TOKEN_KW_MOD));
    alternative_add(alt, element_rule_ref(arena, RULE_IDENTIFIER));
    alternative_add(alt, element_token(arena, TOKEN_LBRACE));
    alternative_add(alt, element_star(arena, element_token(arena, TOKEN_NEWLINE)));

    RuleElement* module_item = element_choice(arena, 12, (RuleElement*[]){
        element_rule_ref(arena, RULE_VAR_DECL),
        element_rule_ref(arena, RULE_FUNC_DECL),
        element_rule_ref(arena, RULE_STRUCT_DECL),
        element_rule_ref(arena, RULE_ENUM_DECL),
        element_rule_ref(arena, RULE_TRAIT_DECL),
        element_rule_ref(arena, RULE_IMPL_DECL),
        element_rule_ref(arena, RULE_TYPE_ALIAS),
        element_rule_ref(arena, RULE_CONST_DECL),
        element_rule_ref(arena, RULE_IMPORT_DECL),
        element_rule_ref(arena, RULE_MODULE_DECL),
        element_rule_ref(arena, RULE_EXPORT_DECL),
        element_rule_ref(arena, RULE_MACRO_DECL),
    });
    RuleElement* item_with_newlines = element_sequence(arena, 2, (RuleElement*[]){
        module_item,
        element_star(arena, element_token(arena, TOKEN_NEWLINE)),
    });
    alternative_add(alt, element_star(arena, item_with_newlines));
    alternative_add(alt, element_token(arena, TOKEN_RBRACE));
    alternative_set_action(alt, action_build_module_decl);

    GrammarRule* rule = rule_create(arena, "module_decl", RULE_MODULE_DECL);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * export_decl
 *   : 'export' '*' ('as' identifier)? 'from' STRING ';'?
 *   | 'export' '{' export_spec (',' export_spec)* ','? '}' ('from' STRING)? ';'?
 *   | 'export' exportable_decl
 */
GrammarRule* vj_rule_export_decl_cpp_impl(Arena* arena) {
    GrammarRule* rule = rule_create(arena, "export_decl", RULE_EXPORT_DECL);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_export_decl_impl);

    Alternative* all = alternative_create(arena);
    alternative_add(all, element_token(arena, TOKEN_KW_EXPORT));
    alternative_add(all, element_token(arena, TOKEN_STAR));
    RuleElement* all_alias = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_KW_AS), element_rule_ref(arena, RULE_IDENTIFIER)});
    alternative_add(all, element_optional(arena, all_alias));
    alternative_add(all, element_token(arena, TOKEN_KW_FROM));
    alternative_add(all, element_token(arena, TOKEN_STRING));
    alternative_add(all, element_optional(arena, element_token(arena, TOKEN_SEMICOLON)));
    alternative_set_label(all, "all");
    rule_add_alternative(rule, all);

    RuleElement* export_spec = element_sequence(arena, 2, (RuleElement*[]){
        element_rule_ref(arena, RULE_IDENTIFIER),
        element_optional(arena, element_sequence(arena, 2, (RuleElement*[]){
            element_token(arena, TOKEN_KW_AS), element_rule_ref(arena, RULE_IDENTIFIER)}))});
    Alternative* named = alternative_create(arena);
    alternative_add(named, element_token(arena, TOKEN_KW_EXPORT));
    alternative_add(named, element_token(arena, TOKEN_LBRACE));
    alternative_add(named, export_spec);
    alternative_add(named, element_star(arena, element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_COMMA), export_spec})));
    alternative_add(named, element_optional(arena, element_token(arena, TOKEN_COMMA)));
    alternative_add(named, element_token(arena, TOKEN_RBRACE));
    alternative_add(named, element_optional(arena, element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_KW_FROM), element_token(arena, TOKEN_STRING)})));
    alternative_add(named, element_optional(arena, element_token(arena, TOKEN_SEMICOLON)));
    alternative_set_label(named, "named");
    rule_add_alternative(rule, named);

    const int declaration_rules[] = {
        RULE_VAR_DECL, RULE_FUNC_DECL, RULE_STRUCT_DECL, RULE_ENUM_DECL,
        RULE_TRAIT_DECL, RULE_TYPE_ALIAS, RULE_CONST_DECL,
    };
    for (int const declaration_rule : declaration_rules) {
        Alternative* declaration = alternative_create(arena);
        alternative_add(declaration, element_token(arena, TOKEN_KW_EXPORT));
        alternative_add(declaration, element_rule_ref(arena, declaration_rule));
        alternative_set_label(declaration, "declaration");
        rule_add_alternative(rule, declaration);
    }
    return rule;
}

/** macro_decl : 'macro' identifier '(' identifiers? ')' block */
GrammarRule* vj_rule_macro_decl_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);
    alternative_add(alt, element_token(arena, TOKEN_KW_MACRO));
    alternative_add(alt, element_rule_ref(arena, RULE_IDENTIFIER));
    alternative_add(alt, element_token(arena, TOKEN_LPAREN));
    RuleElement* params = element_sequence(arena, 2, (RuleElement*[]){
        element_rule_ref(arena, RULE_IDENTIFIER),
        element_star(arena, element_sequence(arena, 2, (RuleElement*[]){
            element_token(arena, TOKEN_COMMA), element_rule_ref(arena, RULE_IDENTIFIER)}))});
    alternative_add(alt, element_optional(arena, params));
    alternative_add(alt, element_token(arena, TOKEN_RPAREN));
    alternative_add(alt, element_rule_ref(arena, RULE_BLOCK));
    GrammarRule* rule = rule_create(arena, "macro_decl", RULE_MACRO_DECL);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_macro_decl_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * generic_params : '<' type_param (',' type_param)* '>'
 * type_param : identifier (':' type ('+' type)*)? ('=' type)?
 *
 * The rule shape mirrors the direct parser's constraint and default ownership.
 */
GrammarRule* vj_rule_generic_params_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_token(arena, TOKEN_LESS));

    // type_param = identifier (':' type ('+' type)*)? ('=' type)?
    // First type_param
    RuleElement* constraint_tail = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_PLUS), element_rule_ref(arena, RULE_TYPE)
    });
    RuleElement* constraint = element_sequence(arena, 3, (RuleElement*[]){
        element_token(arena, TOKEN_COLON), element_rule_ref(arena, RULE_TYPE),
        element_star(arena, constraint_tail)
    });
    RuleElement* default_type = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_ASSIGN), element_rule_ref(arena, RULE_TYPE)
    });
    RuleElement* first_type_param = element_sequence(arena, 3, (RuleElement*[]){
        element_rule_ref(arena, RULE_IDENTIFIER), element_optional(arena, constraint),
        element_optional(arena, default_type)
    });

    // (',' type_param)*
    RuleElement* comma_constraint = element_sequence(arena, 3, (RuleElement*[]){
        element_token(arena, TOKEN_COLON), element_rule_ref(arena, RULE_TYPE),
        element_star(arena, element_sequence(arena, 2, (RuleElement*[]){
            element_token(arena, TOKEN_PLUS), element_rule_ref(arena, RULE_TYPE)
        }))
    });
    RuleElement* comma_default = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_ASSIGN), element_rule_ref(arena, RULE_TYPE)
    });
    RuleElement* comma_type_param = element_sequence(arena, 4, (RuleElement*[]){
        element_token(arena, TOKEN_COMMA),
        element_rule_ref(arena, RULE_IDENTIFIER),
        element_optional(arena, comma_constraint), element_optional(arena, comma_default)
    });
    RuleElement* rest_type_params = element_star(arena, comma_type_param);

    RuleElement* type_param_list = element_sequence(arena, 2, (RuleElement*[]){
        first_type_param, rest_type_params
    });
    alternative_add(alt, type_param_list);

    alternative_add(alt, element_token(arena, TOKEN_GREATER));
    GrammarRule* rule = rule_create(arena, "generic_params", RULE_GENERIC_PARAMS);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_generic_params_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * generic_args : '<' type (',' type)* '>'
 *
 * Used for type instantiation like List<int>, HashMap<string, int>
 */
GrammarRule* vj_rule_generic_args_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_token(arena, TOKEN_LESS));

    // type (',' type)*
    RuleElement* first_type = element_rule_ref(arena, RULE_TYPE);
    RuleElement* comma_type = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_COMMA),
        element_rule_ref(arena, RULE_TYPE)
    });
    RuleElement* rest_types = element_star(arena, comma_type);
    RuleElement* type_list = element_sequence(arena, 2, (RuleElement*[]){
        first_type, rest_types
    });
    alternative_add(alt, type_list);

    alternative_add(alt, element_token(arena, TOKEN_GREATER));
    GrammarRule* rule = rule_create(arena, "generic_args", RULE_GENERIC_ARGS);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_generic_args_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * trait_item : method_sig | field_sig
 * method_sig : 'func' identifier param_list ('->' type)? ';'
 * field_sig : 'readonly'? identifier ':' type ';'
 */
GrammarRule* vj_rule_trait_item_cpp_impl(Arena* arena) {
    GrammarRule* rule = rule_create(arena, "trait_item", RULE_TRAIT_ITEM);

    // Method signature: func identifier param_list ('->' type)? ';'
    Alternative* alt_method = alternative_create(arena);
    RuleElement* method_kw = element_choice(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_KW_FUNC),
        element_token(arena, TOKEN_KW_FN)
    });
    alternative_add(alt_method, method_kw);
    alternative_add(alt_method, element_rule_ref(arena, RULE_IDENTIFIER));
    alternative_add(alt_method, element_rule_ref(arena, RULE_PARAM_LIST));

    // ('->' type)?
    RuleElement* return_type = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_ARROW),
        element_rule_ref(arena, RULE_TYPE)
    });
    alternative_add(alt_method, element_optional(arena, return_type));
    alternative_add(alt_method, element_token(arena, TOKEN_SEMICOLON));
    alternative_set_action(alt_method, action_build_trait_item);
    rule_add_alternative(rule, alt_method);

    // Field signature: readonly? identifier ':' type ';'
    Alternative* alt_field = alternative_create(arena);
    alternative_add(alt_field, element_optional(arena, element_token(arena, TOKEN_KW_READONLY)));
    alternative_add(alt_field, element_rule_ref(arena, RULE_IDENTIFIER));
    alternative_add(alt_field, element_token(arena, TOKEN_COLON));
    alternative_add(alt_field, element_rule_ref(arena, RULE_TYPE));
    alternative_add(alt_field, element_token(arena, TOKEN_SEMICOLON));
    alternative_set_action(alt_field, action_build_trait_item);
    rule_add_alternative(rule, alt_field);

    return rule;
}

/**
 * impl_item : visibility? func_decl
 *
 * Function declaration within an impl block. Essentially just a function with block body.
 */
GrammarRule* vj_rule_impl_item_cpp_impl(Arena* arena) {
    GrammarRule* rule = rule_create(arena, "impl_item", RULE_IMPL_ITEM);

    Alternative* alt = alternative_create(arena);

    // Optional visibility
    alternative_add(alt, element_rule_ref(arena, RULE_VISIBILITY));

    // func identifier param_list ('->' type)? block
    RuleElement* impl_func_kw = element_choice(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_KW_FUNC),
        element_token(arena, TOKEN_KW_FN)
    });
    alternative_add(alt, impl_func_kw);
    alternative_add(alt, element_rule_ref(arena, RULE_IDENTIFIER));

    // generic_params? - optional type parameters for generic methods
    alternative_add(alt, element_optional(arena, element_rule_ref(arena, RULE_GENERIC_PARAMS)));

    alternative_add(alt, element_rule_ref(arena, RULE_PARAM_LIST));

    // ('->' type)?
    RuleElement* return_type = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_ARROW),
        element_rule_ref(arena, RULE_TYPE)
    });
    alternative_add(alt, element_optional(arena, return_type));

    alternative_add(alt, element_rule_ref(arena, RULE_BLOCK));
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_impl_item_impl);

    rule_add_alternative(rule, alt);
    return rule;
}

}  // namespace vj::parser
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
