#pragma once

#include "vj/llstar_parser.hpp"

namespace vj::parser {

ASTNode* llstar_parse_program_impl(LLStarParser* parser);
ASTNode* llstar_parse_rule_impl(LLStarParser* parser, int rule_id);
ASTNode* llstar_parse_statement_impl(LLStarParser* parser);
ASTNode* llstar_parse_expression_impl(LLStarParser* parser);
ASTNode* llstar_parse_declaration_impl(LLStarParser* parser);

}  // namespace vj::parser
