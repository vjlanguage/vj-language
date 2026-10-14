#pragma once

#include "vj/ast.hpp"
#include "vj/parser/token_view.hpp"

namespace vj::parser {

ASTPattern* ast_pattern_wildcard_impl(Arena* arena, ParserTokenLocation loc);
ASTPattern* ast_pattern_literal_impl(Arena* arena, ASTExpr* value, ParserTokenLocation loc);
ASTPattern* ast_pattern_identifier_impl(Arena* arena, const char* name, size_t len, bool is_mutable, ParserTokenLocation loc);
ASTPattern* ast_pattern_array_impl(Arena* arena, ASTPattern** elements, size_t count, ASTPattern* rest, ParserTokenLocation loc);
ASTPattern* ast_pattern_tuple_impl(Arena* arena, ASTPattern** elements, size_t count, ParserTokenLocation loc);
ASTPattern* ast_pattern_struct_impl(Arena* arena, const char* type_name, size_t type_len, ASTPatternField* fields, size_t field_count, ASTPattern* rest, ParserTokenLocation loc);
ASTPattern* ast_pattern_variant_impl(Arena* arena, const char* name, size_t len, ASTPattern* inner, ParserTokenLocation loc);
ASTPattern* ast_pattern_type_impl(Arena* arena, const char* name, size_t len, ASTPattern* inner, ParserTokenLocation loc);
ASTPattern* ast_pattern_range_impl(Arena* arena, ASTExpr* start, ASTExpr* end, bool inclusive, ParserTokenLocation loc);
ASTPattern* ast_pattern_or_impl(Arena* arena, ASTPattern** patterns, size_t count, ParserTokenLocation loc);
ASTPattern* ast_pattern_guard_impl(Arena* arena, ASTPattern* inner, ASTExpr* condition, ParserTokenLocation loc);
ASTMatchArm* ast_match_arm_impl(Arena* arena, ASTPattern* pattern, ASTExpr* value, ASTStmt* body, bool is_block);

}  // namespace vj::parser
