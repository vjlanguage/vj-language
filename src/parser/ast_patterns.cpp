#include "vj/arena.hpp"
#include "vj/ast.hpp"
#include "vj/parser/ast_patterns_impl.hpp"

#include <cstring>

using enum ASTPatternKind;

template <typename T>
static T* ast_patterns_alloc_node(Arena* arena) {
    T* node = static_cast<T*>(arena_alloc(arena, sizeof(T)));
    if (node) memset(node, 0, sizeof(T));
    return node;
}

namespace vj::parser {

#define ALLOC_NODE(arena, type) ast_patterns_alloc_node<type>(arena)

ASTPattern* ast_pattern_wildcard_impl(Arena* arena, ParserTokenLocation loc) {
    ASTPattern* pattern = ALLOC_NODE(arena, ASTPattern);
    if (!pattern) return nullptr;
    pattern->kind = PATTERN_WILDCARD;
    pattern->location = loc.to_legacy();
    return pattern;
}

ASTPattern* ast_pattern_literal_impl(Arena* arena, ASTExpr* value, ParserTokenLocation loc) {
    ASTPattern* pattern = ALLOC_NODE(arena, ASTPattern);
    if (!pattern) return nullptr;
    pattern->kind = PATTERN_LITERAL;
    pattern->location = loc.to_legacy();
    pattern->as.literal.value = value;
    return pattern;
}

ASTPattern* ast_pattern_identifier_impl(Arena* arena, const char* name, size_t len, bool is_mutable,
                                        ParserTokenLocation loc) {
    ASTPattern* pattern = ALLOC_NODE(arena, ASTPattern);
    if (!pattern) return nullptr;
    pattern->kind = PATTERN_IDENTIFIER;
    pattern->location = loc.to_legacy();
    pattern->as.identifier.name = name;
    pattern->as.identifier.name_length = len;
    pattern->as.identifier.is_mutable = is_mutable;
    return pattern;
}

ASTPattern* ast_pattern_array_impl(Arena* arena, ASTPattern** elements, size_t count, ASTPattern* rest,
                                    ParserTokenLocation loc) {
    ASTPattern* pattern = ALLOC_NODE(arena, ASTPattern);
    if (!pattern) return nullptr;
    pattern->kind = PATTERN_ARRAY;
    pattern->location = loc.to_legacy();
    pattern->as.array.elements = elements;
    pattern->as.array.element_count = count;
    pattern->as.array.rest = rest;
    return pattern;
}

ASTPattern* ast_pattern_tuple_impl(Arena* arena, ASTPattern** elements, size_t count, ParserTokenLocation loc) {
    ASTPattern* pattern = ALLOC_NODE(arena, ASTPattern);
    if (!pattern) return nullptr;
    pattern->kind = PATTERN_TUPLE;
    pattern->location = loc.to_legacy();
    pattern->as.array.elements = elements;
    pattern->as.array.element_count = count;
    pattern->as.array.rest = nullptr;
    return pattern;
}

ASTPattern* ast_pattern_struct_impl(Arena* arena, const char* type_name, size_t type_len,
                                    ASTPatternField* fields, size_t field_count, ASTPattern* rest,
                                    ParserTokenLocation loc) {
    ASTPattern* pattern = ALLOC_NODE(arena, ASTPattern);
    if (!pattern) return nullptr;
    pattern->kind = PATTERN_STRUCT;
    pattern->location = loc.to_legacy();
    pattern->as.struct_pattern.type_name = type_name;
    pattern->as.struct_pattern.type_name_length = type_len;
    pattern->as.struct_pattern.fields = fields;
    pattern->as.struct_pattern.field_count = field_count;
    pattern->as.struct_pattern.rest = rest;
    return pattern;
}

ASTPattern* ast_pattern_variant_impl(Arena* arena, const char* name, size_t len, ASTPattern* inner,
                                     ParserTokenLocation loc) {
    ASTPattern* pattern = ALLOC_NODE(arena, ASTPattern);
    if (!pattern) return nullptr;
    pattern->kind = PATTERN_VARIANT;
    pattern->location = loc.to_legacy();
    pattern->as.variant.name = name;
    pattern->as.variant.name_length = len;
    pattern->as.variant.inner = inner;
    pattern->as.variant.is_type_pattern = false;
    return pattern;
}

ASTPattern* ast_pattern_type_impl(Arena* arena, const char* name, size_t len, ASTPattern* inner,
                                  ParserTokenLocation loc) {
    ASTPattern* pattern = ast_pattern_variant_impl(arena, name, len, inner, loc);
    if (pattern) pattern->as.variant.is_type_pattern = true;
    return pattern;
}

ASTPattern* ast_pattern_range_impl(Arena* arena, ASTExpr* start, ASTExpr* end, bool inclusive,
                                   ParserTokenLocation loc) {
    ASTPattern* pattern = ALLOC_NODE(arena, ASTPattern);
    if (!pattern) return nullptr;
    pattern->kind = PATTERN_RANGE;
    pattern->location = loc.to_legacy();
    pattern->as.range.start = start;
    pattern->as.range.end = end;
    pattern->as.range.inclusive = inclusive;
    return pattern;
}

ASTPattern* ast_pattern_or_impl(Arena* arena, ASTPattern** patterns, size_t count, ParserTokenLocation loc) {
    ASTPattern* pattern = ALLOC_NODE(arena, ASTPattern);
    if (!pattern) return nullptr;
    pattern->kind = PATTERN_OR;
    pattern->location = loc.to_legacy();
    pattern->as.or_pattern.patterns = patterns;
    pattern->as.or_pattern.pattern_count = count;
    return pattern;
}

ASTPattern* ast_pattern_guard_impl(Arena* arena, ASTPattern* inner, ASTExpr* condition, ParserTokenLocation loc) {
    ASTPattern* pattern = ALLOC_NODE(arena, ASTPattern);
    if (!pattern) return nullptr;
    pattern->kind = PATTERN_GUARD;
    pattern->location = loc.to_legacy();
    pattern->as.guard.pattern = inner;
    pattern->as.guard.condition = condition;
    return pattern;
}

ASTMatchArm* ast_match_arm_impl(Arena* arena, ASTPattern* pattern, ASTExpr* value, ASTStmt* body,
                                bool is_block) {
    ASTMatchArm* arm = ALLOC_NODE(arena, ASTMatchArm);
    if (!arm) return nullptr;
    arm->pattern = pattern;
    arm->value = value;
    arm->body = body;
    arm->is_block = is_block;
    if (pattern) arm->location = pattern->location;
    return arm;
}

#undef ALLOC_NODE

}  // namespace vj::parser
