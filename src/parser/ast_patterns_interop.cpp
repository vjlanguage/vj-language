#include "vj/ast.hpp"
#include "vj/parser/ast_patterns_impl.hpp"
#include "vj/parser/token_view.hpp"

ASTPattern* ast_pattern_wildcard(Arena* arena, Location loc) { return vj::parser::ast_pattern_wildcard_impl(arena, vj::parser::ParserTokenLocation::from_legacy(loc)); }
ASTPattern* ast_pattern_literal(Arena* arena, ASTExpr* value, Location loc) { return vj::parser::ast_pattern_literal_impl(arena, value, vj::parser::ParserTokenLocation::from_legacy(loc)); }
ASTPattern* ast_pattern_identifier(Arena* arena, const char* name, size_t len, bool is_mutable, Location loc) { return vj::parser::ast_pattern_identifier_impl(arena, name, len, is_mutable, vj::parser::ParserTokenLocation::from_legacy(loc)); }
ASTPattern* ast_pattern_array(Arena* arena, ASTPattern** elements, size_t count, ASTPattern* rest, Location loc) { return vj::parser::ast_pattern_array_impl(arena, elements, count, rest, vj::parser::ParserTokenLocation::from_legacy(loc)); }
ASTPattern* ast_pattern_tuple(Arena* arena, ASTPattern** elements, size_t count, Location loc) { return vj::parser::ast_pattern_tuple_impl(arena, elements, count, vj::parser::ParserTokenLocation::from_legacy(loc)); }
ASTPattern* ast_pattern_struct(Arena* arena, const char* type_name, size_t type_len, ASTPatternField* fields, size_t field_count, ASTPattern* rest, Location loc) { return vj::parser::ast_pattern_struct_impl(arena, type_name, type_len, fields, field_count, rest, vj::parser::ParserTokenLocation::from_legacy(loc)); }
ASTPattern* ast_pattern_variant(Arena* arena, const char* name, size_t len, ASTPattern* inner, Location loc) { return vj::parser::ast_pattern_variant_impl(arena, name, len, inner, vj::parser::ParserTokenLocation::from_legacy(loc)); }
ASTPattern* ast_pattern_type(Arena* arena, const char* name, size_t len, ASTPattern* inner, Location loc) { return vj::parser::ast_pattern_type_impl(arena, name, len, inner, vj::parser::ParserTokenLocation::from_legacy(loc)); }
ASTPattern* ast_pattern_range(Arena* arena, ASTExpr* start, ASTExpr* end, bool inclusive, Location loc) { return vj::parser::ast_pattern_range_impl(arena, start, end, inclusive, vj::parser::ParserTokenLocation::from_legacy(loc)); }
ASTPattern* ast_pattern_or(Arena* arena, ASTPattern** patterns, size_t count, Location loc) { return vj::parser::ast_pattern_or_impl(arena, patterns, count, vj::parser::ParserTokenLocation::from_legacy(loc)); }
ASTPattern* ast_pattern_guard(Arena* arena, ASTPattern* inner, ASTExpr* condition, Location loc) { return vj::parser::ast_pattern_guard_impl(arena, inner, condition, vj::parser::ParserTokenLocation::from_legacy(loc)); }
ASTMatchArm* ast_match_arm(Arena* arena, ASTPattern* pattern, ASTExpr* value, ASTStmt* body, bool is_block) { return vj::parser::ast_match_arm_impl(arena, pattern, value, body, is_block); }
