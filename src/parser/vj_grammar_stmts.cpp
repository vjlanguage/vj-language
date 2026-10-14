/**
 * @file vj_grammar_stmts.cpp
 * @brief VJ Language grammar - statement rules
 */

#include "vj/arena.hpp"
#include "vj/parser/vj_grammar_stmts_impl.hpp"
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
// Statement Rules
// ============================================================================

/**
 * if_stmt : 'if' expr block ('else' (if_stmt | block))?
 */
GrammarRule* vj_rule_if_stmt_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_token(arena, TOKEN_KW_IF));
    alternative_add(alt, element_rule_ref(arena, RULE_EXPR));
    alternative_add(alt, element_rule_ref(arena, RULE_BLOCK));

    // ('else' (if_stmt | block))?
    RuleElement* else_branch = element_choice(arena, 2, (RuleElement*[]){
        element_rule_ref(arena, RULE_IF_STMT),
        element_rule_ref(arena, RULE_BLOCK)
    });
    RuleElement* else_clause = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_KW_ELSE),
        else_branch
    });
    alternative_add(alt, element_optional(arena, else_clause));

    alternative_set_action(alt, action_build_if_stmt);

    GrammarRule* rule = rule_create(arena, "if_stmt", RULE_IF_STMT);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * while_stmt : 'while' expr block
 */
GrammarRule* vj_rule_while_stmt_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_token(arena, TOKEN_KW_WHILE));
    alternative_add(alt, element_rule_ref(arena, RULE_EXPR));
    alternative_add(alt, element_rule_ref(arena, RULE_BLOCK));
    alternative_set_action(alt, action_build_while_stmt);

    GrammarRule* rule = rule_create(arena, "while_stmt", RULE_WHILE_STMT);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * for_stmt
 *   : 'for' '(' for_init ';' expr ';' expr ')' block     # C-style
 *   | 'for' pattern 'in' expr block                       # for-in
 */
GrammarRule* vj_rule_for_stmt_cpp_impl(Arena* arena) {
    GrammarRule* rule = rule_create(arena, "for_stmt", RULE_FOR_STMT);

    // C-style for loop
    Alternative* alt1 = alternative_create(arena);
    alternative_add(alt1, element_token(arena, TOKEN_KW_FOR));
    alternative_add(alt1, element_token(arena, TOKEN_LPAREN));
    alternative_add(alt1, element_rule_ref(arena, RULE_FOR_INIT));
    alternative_add(alt1, element_token(arena, TOKEN_SEMICOLON));
    alternative_add(alt1, element_rule_ref(arena, RULE_EXPR));
    alternative_add(alt1, element_token(arena, TOKEN_SEMICOLON));
    alternative_add(alt1, element_rule_ref(arena, RULE_EXPR));
    alternative_add(alt1, element_token(arena, TOKEN_RPAREN));
    alternative_add(alt1, element_rule_ref(arena, RULE_BLOCK));
    alternative_set_label(alt1, "c_style");
    rule_add_alternative(rule, alt1);

    // for-in loop
    Alternative* alt2 = alternative_create(arena);
    alternative_add(alt2, element_token(arena, TOKEN_KW_FOR));
    alternative_add(alt2, element_rule_ref(arena, RULE_PATTERN));
    alternative_add(alt2, element_token(arena, TOKEN_KW_IN));
    alternative_add(alt2, element_rule_ref(arena, RULE_EXPR));
    alternative_add(alt2, element_rule_ref(arena, RULE_BLOCK));
    alternative_set_action(alt2, action_build_for_in);
    alternative_set_label(alt2, "for_in");
    rule_add_alternative(rule, alt2);

    // The executable owner handles optional init/condition/increment slots
    // explicitly; the declarative productions remain inventory contracts.
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_for_stmt_impl);

    return rule;
}

/**
 * for_init
 *   : var_decl_no_semi  // Use version without semicolon
 *   | expr
 *   | ε
 */
GrammarRule* vj_rule_for_init_cpp_impl(Arena* arena) {
    GrammarRule* rule = rule_create(arena, "for_init", RULE_FOR_INIT);

    // var_decl_no_semi (without semicolon - for loop will add it)
    Alternative* alt1 = alternative_create(arena);
    alternative_add(alt1, element_rule_ref(arena, RULE_VAR_DECL_NO_SEMI));
    rule_add_alternative(rule, alt1);

    // expr
    Alternative* alt2 = alternative_create(arena);
    alternative_add(alt2, element_rule_ref(arena, RULE_EXPR));
    rule_add_alternative(rule, alt2);

    // empty
    Alternative* alt3 = alternative_create(arena);
    alternative_set_label(alt3, "epsilon");
    rule_add_alternative(rule, alt3);

    return rule;
}

/**
 * match_stmt : 'match' expr '{' match_arm* '}'
 */
GrammarRule* vj_rule_match_stmt_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_token(arena, TOKEN_KW_MATCH));
    alternative_add(alt, element_rule_ref(arena, RULE_EXPR));
    alternative_add(alt, element_token(arena, TOKEN_LBRACE));
    alternative_add(alt, element_star(arena, element_rule_ref(arena, RULE_MATCH_ARM)));
    alternative_add(alt, element_token(arena, TOKEN_RBRACE));
    alternative_set_action(alt, action_build_match_stmt);

    GrammarRule* rule = rule_create(arena, "match_stmt", RULE_MATCH_STMT);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * match_arm : pattern (if expr)? '=>' (expr | block) ','?
 */
GrammarRule* vj_rule_match_arm_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_PATTERN));

    // (if expr)? - guard
    RuleElement* guard = element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_KW_IF),
        element_rule_ref(arena, RULE_EXPR)
    });
    alternative_add(alt, element_optional(arena, guard));

    alternative_add(alt, element_token(arena, TOKEN_FAT_ARROW));

    // expr | block
    RuleElement* body = element_choice(arena, 2, (RuleElement*[]){
        element_rule_ref(arena, RULE_EXPR),
        element_rule_ref(arena, RULE_BLOCK)
    });
    alternative_add(alt, body);

    alternative_add(alt, element_optional(arena, element_token(arena, TOKEN_COMMA)));
    alternative_set_action(alt, action_build_match_arm);

    GrammarRule* rule = rule_create(arena, "match_arm", RULE_MATCH_ARM);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * return_stmt : 'return' expr? ';'?
 */
GrammarRule* vj_rule_return_stmt_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_token(arena, TOKEN_KW_RETURN));
    alternative_add(alt, element_optional(arena, element_rule_ref(arena, RULE_EXPR)));
    alternative_add(alt, element_optional(arena, element_token(arena, TOKEN_SEMICOLON)));
    alternative_set_action(alt, action_build_return_stmt);

    GrammarRule* rule = rule_create(arena, "return_stmt", RULE_RETURN_STMT);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * break_stmt : 'break' ';'
 */
GrammarRule* vj_rule_break_stmt_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_token(arena, TOKEN_KW_BREAK));
    alternative_add(alt, element_token(arena, TOKEN_SEMICOLON));
    alternative_set_action(alt, action_build_break_stmt);

    GrammarRule* rule = rule_create(arena, "break_stmt", RULE_BREAK_STMT);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * continue_stmt : 'continue' ';'
 */
GrammarRule* vj_rule_continue_stmt_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_token(arena, TOKEN_KW_CONTINUE));
    alternative_add(alt, element_token(arena, TOKEN_SEMICOLON));
    alternative_set_action(alt, action_build_continue_stmt);

    GrammarRule* rule = rule_create(arena, "continue_stmt", RULE_CONTINUE_STMT);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * defer_stmt : 'defer' block
 */
GrammarRule* vj_rule_defer_stmt_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_token(arena, TOKEN_KW_DEFER));
    RuleElement* body = element_choice(arena, 2, (RuleElement*[]){
        element_rule_ref(arena, RULE_BLOCK),
        element_rule_ref(arena, RULE_EXPR_STMT),
    });
    alternative_add(alt, body);

    GrammarRule* rule = rule_create(arena, "defer_stmt", RULE_DEFER_STMT);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_defer_stmt_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * expr_stmt : expr ';'?
 */
GrammarRule* vj_rule_expr_stmt_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_rule_ref(arena, RULE_EXPR));
    alternative_add(alt, element_optional(arena, element_token(arena, TOKEN_SEMICOLON)));
    alternative_set_action(alt, action_build_expr_stmt);

    GrammarRule* rule = rule_create(arena, "expr_stmt", RULE_EXPR_STMT);
    rule_add_alternative(rule, alt);
    return rule;
}

/**
 * block : '{' NEWLINE* (statement NEWLINE*)* '}'
 */
GrammarRule* vj_rule_block_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);

    alternative_add(alt, element_token(arena, TOKEN_LBRACE));

    // Skip leading newlines
    alternative_add(alt, element_star(arena, element_token(arena, TOKEN_NEWLINE)));

    // Create sequence for (statement NEWLINE*)
    RuleElement* seq_elements[2];
    seq_elements[0] = element_rule_ref(arena, RULE_STATEMENT);
    seq_elements[1] = element_star(arena, element_token(arena, TOKEN_NEWLINE));
    RuleElement* stmt_with_nl = element_sequence(arena, 2, seq_elements);

    // Repeat zero or more times
    alternative_add(alt, element_star(arena, stmt_with_nl));

    // A block may end with newlines after its final statement. Keep this
    // trailing separator outside the statement repetition so the closing
    // brace is consumed by the block owner rather than its enclosing rule.
    alternative_add(alt, element_star(arena, element_token(arena, TOKEN_NEWLINE)));

    alternative_add(alt, element_token(arena, TOKEN_RBRACE));
    alternative_set_action(alt, action_build_block);

    GrammarRule* rule = rule_create(arena, "block", RULE_BLOCK);
    rule_add_alternative(rule, alt);
    return rule;
}

/** comptime_stmt : 'comptime' (block | expr ';'?) */
GrammarRule* vj_rule_comptime_stmt_cpp_impl(Arena* arena) {
    GrammarRule* rule = rule_create(arena, "comptime_stmt", RULE_COMPTIME_STMT);
    Alternative* block = alternative_create(arena);
    alternative_add(block, element_token(arena, TOKEN_KW_COMPTIME));
    alternative_add(block, element_rule_ref(arena, RULE_BLOCK));
    alternative_set_label(block, "block");
    rule_add_alternative(rule, block);
    Alternative* expression = alternative_create(arena);
    alternative_add(expression, element_token(arena, TOKEN_KW_COMPTIME));
    alternative_add(expression, element_rule_ref(arena, RULE_EXPR));
    alternative_add(expression, element_optional(arena, element_token(arena, TOKEN_SEMICOLON)));
    alternative_set_label(expression, "expression");
    rule_add_alternative(rule, expression);
    return rule;
}

/** try_stmt : 'try' block catch_clause* ('finally' block)? */
GrammarRule* vj_rule_try_stmt_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);
    alternative_add(alt, element_token(arena, TOKEN_KW_TRY));
    alternative_add(alt, element_rule_ref(arena, RULE_BLOCK));
    RuleElement* catch_clause = element_sequence(arena, 7, (RuleElement*[]){
        element_token(arena, TOKEN_KW_CATCH), element_token(arena, TOKEN_LPAREN),
        element_rule_ref(arena, RULE_IDENTIFIER),
        element_optional(arena, element_sequence(arena, 2, (RuleElement*[]){
            element_token(arena, TOKEN_COLON), element_rule_ref(arena, RULE_TYPE)})),
        element_token(arena, TOKEN_RPAREN), element_rule_ref(arena, RULE_BLOCK),
        element_star(arena, element_token(arena, TOKEN_NEWLINE))});
    alternative_add(alt, element_star(arena, catch_clause));
    alternative_add(alt, element_optional(arena, element_sequence(arena, 2, (RuleElement*[]){
        element_token(arena, TOKEN_KW_FINALLY), element_rule_ref(arena, RULE_BLOCK)})));
    GrammarRule* rule = rule_create(arena, "try_stmt", RULE_TRY_STMT);
    rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_try_stmt_impl);
    rule_add_alternative(rule, alt);
    return rule;
}

/** throw_stmt : 'throw' expr ';'? */
GrammarRule* vj_rule_throw_stmt_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);
    alternative_add(alt, element_token(arena, TOKEN_KW_THROW));
    alternative_add(alt, element_rule_ref(arena, RULE_EXPR));
    alternative_add(alt, element_optional(arena, element_token(arena, TOKEN_SEMICOLON)));
    GrammarRule* rule = rule_create(arena, "throw_stmt", RULE_THROW_STMT);
    rule_add_alternative(rule, alt);
    return rule;
}

/** empty_stmt : ';' */
GrammarRule* vj_rule_empty_stmt_cpp_impl(Arena* arena) {
    Alternative* alt = alternative_create(arena);
    alternative_add(alt, element_token(arena, TOKEN_SEMICOLON));
    GrammarRule* rule = rule_create(arena, "empty_stmt", RULE_EMPTY_STMT);
    rule_add_alternative(rule, alt);
    return rule;
}

}  // namespace vj::parser
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
