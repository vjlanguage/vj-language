/**
 * @file vj_grammar_core.cpp
 * @brief VJ Language grammar - core rules (program, statement, identifier)
 */

#include "vj/arena.hpp"
#include "vj/parser/vj_grammar_core_impl.hpp"
#include "vj/parser/llstar_rule_impl.hpp"
#include "vj/token.hpp"
#include "vj/vj_grammar.hpp"
#include "vj/llstar_parser.hpp"

namespace vj::parser {


// ============================================================================
// Core Rules
// ============================================================================

/**
 * program : statement* EOF
 */
GrammarRule* vj_rule_program_cpp_impl(Arena* arena) {
    // program : NEWLINE* (statement NEWLINE*)* EOF
    // This handles newlines before, between, and after statements

    Alternative* alt = alternative_create(arena);
    
    // Skip leading newlines
    alternative_add(alt, element_star(arena, element_token(arena, TOKEN_NEWLINE)));
    
    // Create a sequence for (statement NEWLINE*)
    RuleElement* seq_elements[2];
    seq_elements[0] = element_rule_ref(arena, RULE_STATEMENT);
    seq_elements[1] = element_star(arena, element_token(arena, TOKEN_NEWLINE));
    RuleElement* stmt_with_nl = element_sequence(arena, 2, seq_elements);
    
    // Repeat the sequence zero or more times
    alternative_add(alt, element_star(arena, stmt_with_nl));
    
    // Match EOF
    alternative_add(alt, element_token(arena, TOKEN_EOF));
    alternative_set_action(alt, action_build_program);
    
    GrammarRule* rule = rule_create(arena, "program", RULE_PROGRAM);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * statement
 *   : var_decl
 *   | func_decl
 *   | struct_decl
 *   | enum_decl
 *   | trait_decl
 *   | impl_decl
 *   | type_alias
 *   | const_decl
 *   | import_decl
 *   | if_stmt
 *   | while_stmt
 *   | for_stmt
 *   | match_stmt
 *   | return_stmt
 *   | break_stmt
 *   | continue_stmt
 *   | defer_stmt
 *   | block
 *   | expr_stmt
 *   ;
 */
static void add_statement_alternative(Arena* arena, GrammarRule* rule, VJRuleID rule_id,
                                      const char* label) {
    Alternative* alternative = alternative_create(arena);
    alternative_add(alternative, element_rule_ref(arena, rule_id));
    alternative_set_label(alternative, label);
    rule_add_alternative(rule, alternative);
}

GrammarRule* vj_rule_statement_cpp_impl(Arena* arena) {
    GrammarRule* rule = rule_create(arena, "statement", RULE_STATEMENT);
    add_statement_alternative(arena, rule, RULE_VAR_DECL, "var_decl");
    add_statement_alternative(arena, rule, RULE_FUNC_DECL, "func_decl");
    add_statement_alternative(arena, rule, RULE_STRUCT_DECL, "struct_decl");
    add_statement_alternative(arena, rule, RULE_ENUM_DECL, "enum_decl");
    add_statement_alternative(arena, rule, RULE_TRAIT_DECL, "trait_decl");
    add_statement_alternative(arena, rule, RULE_IMPL_DECL, "impl_decl");
    add_statement_alternative(arena, rule, RULE_TYPE_ALIAS, "type_alias");
    add_statement_alternative(arena, rule, RULE_CONST_DECL, "const_decl");
    add_statement_alternative(arena, rule, RULE_IMPORT_DECL, "import_decl");
    add_statement_alternative(arena, rule, RULE_IF_STMT, "if_stmt");
    add_statement_alternative(arena, rule, RULE_WHILE_STMT, "while_stmt");
    add_statement_alternative(arena, rule, RULE_FOR_STMT, "for_stmt");
    add_statement_alternative(arena, rule, RULE_MATCH_STMT, "match_stmt");
    add_statement_alternative(arena, rule, RULE_RETURN_STMT, "return_stmt");
    add_statement_alternative(arena, rule, RULE_BREAK_STMT, "break_stmt");
    add_statement_alternative(arena, rule, RULE_CONTINUE_STMT, "continue_stmt");
    add_statement_alternative(arena, rule, RULE_DEFER_STMT, "defer_stmt");
    add_statement_alternative(arena, rule, RULE_BLOCK, "block");
    add_statement_alternative(arena, rule, RULE_EXPR_STMT, "expr_stmt");
    add_statement_alternative(arena, rule, RULE_MODULE_DECL, "module_decl");
    add_statement_alternative(arena, rule, RULE_EXPORT_DECL, "export_decl");
    add_statement_alternative(arena, rule, RULE_MACRO_DECL, "macro_decl");
    add_statement_alternative(arena, rule, RULE_COMPTIME_STMT, "comptime_stmt");
    add_statement_alternative(arena, rule, RULE_TRY_STMT, "try_stmt");
    add_statement_alternative(arena, rule, RULE_THROW_STMT, "throw_stmt");
    add_statement_alternative(arena, rule, RULE_EMPTY_STMT, "empty_stmt");
    return rule;
}

/**
 * identifier : TOKEN_IDENTIFIER | soft keyword names used in identifier positions
 */
GrammarRule* vj_rule_identifier_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    RuleElement* identifier_options[] = {
        element_token(arena, TOKEN_IDENTIFIER),
        element_token(arena, TOKEN_KW_NEW),
        element_token(arena, TOKEN_KW_GET),
        element_token(arena, TOKEN_KW_SET),
        element_token(arena, TOKEN_KW_DELETE)
    };
    RuleElement* identifier_like = element_choice(arena, 5, identifier_options);
    alternative_add(alt, identifier_like);
    alternative_set_action(alt, action_build_identifier);
    
    GrammarRule* rule = rule_create(arena, "identifier", RULE_IDENTIFIER);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * qualified_name : identifier ('::' identifier)*
 */
GrammarRule* vj_rule_qualified_name_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);
    alternative_add(alt, element_rule_ref(arena, RULE_IDENTIFIER));
    
    // ('::' identifier)*
    RuleElement* qualified_segment[] = {
        element_token(arena, TOKEN_SCOPE),
        element_rule_ref(arena, RULE_IDENTIFIER)
    };
    RuleElement* coloncolon_id = element_sequence(arena, 2, qualified_segment);
    alternative_add(alt, element_star(arena, coloncolon_id));
    
    GrammarRule* rule = rule_create(arena, "qualified_name", RULE_QUALIFIED_NAME);
    rule_add_alternative(rule, alt);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_qualified_name_impl);
    return rule;
}

/**
 * visibility
 *   : 'pub'
 *   | 'pub' '(' 'crate' ')'
 *   | 'pub' '(' 'super' ')'
 *   | 'pub' '(' 'in' qualified_name ')'
 *   | ε (empty)
 */
GrammarRule* vj_rule_visibility_cpp_impl(Arena* arena) {
    GrammarRule* rule = rule_create(arena, "visibility", RULE_VISIBILITY);
    
    // pub(crate)
    Alternative* alt1 = alternative_create(arena);
    alternative_add(alt1, element_token(arena, TOKEN_KW_PUB));
    alternative_add(alt1, element_token(arena, TOKEN_LPAREN));
    alternative_add(alt1, element_token_text(arena, TOKEN_IDENTIFIER, "crate"));
    alternative_add(alt1, element_token(arena, TOKEN_RPAREN));
    rule_add_alternative(rule, alt1);
    
    // pub(super)
    Alternative* alt2 = alternative_create(arena);
    alternative_add(alt2, element_token(arena, TOKEN_KW_PUB));
    alternative_add(alt2, element_token(arena, TOKEN_LPAREN));
    alternative_add(alt2, element_token(arena, TOKEN_KW_SUPER));
    alternative_add(alt2, element_token(arena, TOKEN_RPAREN));
    rule_add_alternative(rule, alt2);

    // pub(in module::path)
    Alternative* alt3 = alternative_create(arena);
    alternative_add(alt3, element_token(arena, TOKEN_KW_PUB));
    alternative_add(alt3, element_token(arena, TOKEN_LPAREN));
    alternative_add(alt3, element_token(arena, TOKEN_KW_IN));
    alternative_add(alt3, element_rule_ref(arena, RULE_QUALIFIED_NAME));
    alternative_add(alt3, element_token(arena, TOKEN_RPAREN));
    rule_add_alternative(rule, alt3);
    
    // pub
    Alternative* alt4 = alternative_create(arena);
    alternative_add(alt4, element_token(arena, TOKEN_KW_PUB));
    rule_add_alternative(rule, alt4);

    // empty (private by default)
    Alternative* alt5 = alternative_create(arena);
    alternative_set_label(alt5, "epsilon");
    rule_add_alternative(rule, alt5);

    return rule;
}

}  // namespace vj::parser
