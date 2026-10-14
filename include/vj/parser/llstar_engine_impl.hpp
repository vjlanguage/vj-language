#pragma once

#include "vj/llstar_parser.hpp"

namespace vj::parser {

ASTNode* llstar_parse_with_rule_impl(LLStarParser* parser, GrammarRule* rule);
ASTNode* llstar_parse_alternative_impl(LLStarParser* parser, Alternative* alt);
bool llstar_parse_element_impl(LLStarParser* parser, RuleElement* element,
                               ASTNode*** children, int* child_count);
int llstar_predict_alternative_impl(LLStarParser* parser, GrammarRule* rule);
bool llstar_try_alternative_impl(LLStarParser* parser, Alternative* alt, ASTNode** result);
int llstar_adaptive_predict_impl(LLStarParser* parser, DecisionState* decision);

}  // namespace vj::parser
