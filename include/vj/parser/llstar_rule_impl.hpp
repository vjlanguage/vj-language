#pragma once

#include "vj/llstar_parser.hpp"

namespace vj::parser {

ASTNode* llstar_rule_parse_array_literal_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_tuple_literal_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_struct_literal_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_object_literal_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_for_stmt_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_grouping_expr_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_lambda_expr_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_interpolated_string_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_match_expr_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_comptime_expr_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_macro_call_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_type_expr_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_pattern_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_postfix_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_enum_decl_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_struct_decl_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_import_decl_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_export_decl_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_macro_decl_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_try_stmt_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_defer_stmt_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_generic_params_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_generic_args_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_impl_item_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_qualified_name_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_enum_variant_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_param_impl(LLStarParser* parser);
ASTNode* llstar_rule_parse_param_list_impl(LLStarParser* parser);

}  // namespace vj::parser
