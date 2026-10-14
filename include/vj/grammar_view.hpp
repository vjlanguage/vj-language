#pragma once

/**
 * @file grammar_view.hpp
 * @brief C++20 typed grammar construction and prediction overloads.
 *
 * Kept separate from grammar.hpp because legacy parser headers are sometimes
 * included inside an enclosing extern "C" block by C-compatible fixtures;
 * overloads cannot be declared from within that linkage specification.
 */

#include "vj/grammar.hpp"

RuleElement* element_token(Arena* arena, GrammarTokenKind type);
RuleElement* element_token_text(Arena* arena, GrammarTokenKind type, const char* text);
int grammar_predict_unique_alternative(Grammar* grammar, int rule_id,
                                       GrammarTokenKind token_type);
