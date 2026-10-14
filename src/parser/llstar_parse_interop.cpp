#include "vj/llstar_parser.hpp"
#include "vj/parser/llstar_parse_impl.hpp"

ASTNode* llstar_parse_program(LLStarParser* parser) {
    return vj::parser::llstar_parse_program_impl(parser);
}
ASTNode* llstar_parse_rule(LLStarParser* parser, int rule_id) {
    return vj::parser::llstar_parse_rule_impl(parser, rule_id);
}
ASTNode* llstar_parse_statement(LLStarParser* parser) {
    return vj::parser::llstar_parse_statement_impl(parser);
}
ASTNode* llstar_parse_expression(LLStarParser* parser) {
    return vj::parser::llstar_parse_expression_impl(parser);
}
ASTNode* llstar_parse_declaration(LLStarParser* parser) {
    return vj::parser::llstar_parse_declaration_impl(parser);
}
