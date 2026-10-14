#include "vj/llstar_parser.hpp"
#include "vj/parser/llstar_engine_impl.hpp"

ASTNode* llstar_parse_with_rule(LLStarParser* parser, GrammarRule* rule) {
    return vj::parser::llstar_parse_with_rule_impl(parser, rule);
}
ASTNode* llstar_parse_alternative(LLStarParser* parser, Alternative* alt) {
    return vj::parser::llstar_parse_alternative_impl(parser, alt);
}
bool llstar_parse_element(LLStarParser* parser, RuleElement* element,
                          ASTNode*** children, int* child_count) {
    return vj::parser::llstar_parse_element_impl(parser, element, children, child_count);
}
int llstar_predict_alternative(LLStarParser* parser, GrammarRule* rule) {
    return vj::parser::llstar_predict_alternative_impl(parser, rule);
}
bool llstar_try_alternative(LLStarParser* parser, Alternative* alt, ASTNode** result) {
    return vj::parser::llstar_try_alternative_impl(parser, alt, result);
}
int llstar_adaptive_predict(LLStarParser* parser, DecisionState* decision) {
    return vj::parser::llstar_adaptive_predict_impl(parser, decision);
}
