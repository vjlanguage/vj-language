#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
#include "vj/parser/ast_expr_impl.hpp"

#include <cstring>

template <typename T>
static T* ast_expr_alloc_node(Arena* arena) {
    T* node = static_cast<T*>(arena_alloc(arena, sizeof(T)));
    if (node) memset(node, 0, sizeof(T));
    return node;
}

namespace vj::parser {

#define ALLOC_NODE(arena, type) ast_expr_alloc_node<type>(arena)

#define MAKE_EXPR(kind) \
    ASTExpr* expr = ALLOC_NODE(arena, ASTExpr); \
    if (!expr) return nullptr; \
    expr->type = kind; \
    expr->location = loc.to_legacy()

ASTExpr* ast_integer_lit_impl(Arena* arena, long long value, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_INTEGER);
    expr->as.integer_lit.value = value;
    expr->as.integer_lit.requires_unary_minus = false;
    return expr;
}
ASTExpr* ast_float_lit_impl(Arena* arena, double value, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_FLOAT);
    expr->as.float_lit.value = value;
    return expr;
}
ASTExpr* ast_string_lit_impl(Arena* arena, const char* value, size_t length, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_STRING);
    expr->as.string_lit.value = value;
    expr->as.string_lit.length = length;
    return expr;
}
ASTExpr* ast_interpolated_str_impl(Arena* arena, ASTInterpPart* parts, size_t part_count, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_INTERPOLATED);
    expr->as.interpolated.parts = parts;
    expr->as.interpolated.part_count = part_count;
    return expr;
}
ASTExpr* ast_bool_lit_impl(Arena* arena, bool value, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_BOOL);
    expr->as.bool_lit.value = value;
    return expr;
}
ASTExpr* ast_null_lit_impl(Arena* arena, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_NULL);
    return expr;
}
ASTExpr* ast_identifier_impl(Arena* arena, const char* name, size_t length, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_IDENTIFIER);
    expr->as.identifier.name = name;
    expr->as.identifier.length = length;
    return expr;
}
ASTExpr* ast_binary_expr_impl(Arena* arena, ASTExpr* left, ASTTokenKind op, ASTExpr* right, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_BINARY);
    expr->as.binary.left = left;
    expr->as.binary.op = op;
    expr->as.binary.right = right;
    return expr;
}
ASTExpr* ast_unary_expr_impl(Arena* arena, ASTTokenKind op, ASTExpr* operand, bool prefix, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_UNARY);
    expr->as.unary.op = op;
    expr->as.unary.operand = operand;
    expr->as.unary.prefix = prefix;
    return expr;
}
ASTExpr* ast_ternary_expr_impl(Arena* arena, ASTExpr* cond, ASTExpr* then_e, ASTExpr* else_e, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_TERNARY);
    expr->as.ternary.condition = cond;
    expr->as.ternary.then_expr = then_e;
    expr->as.ternary.else_expr = else_e;
    return expr;
}
ASTExpr* ast_grouping_expr_impl(Arena* arena, ASTExpr* inner, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_GROUPING);
    expr->as.grouping.expr = inner;
    return expr;
}
ASTExpr* ast_call_expr_impl(Arena* arena, ASTExpr* callee, ASTExpr** args, size_t arg_count, ParserTokenLocation loc) {
    return ast_call_expr_with_type_args_impl(arena, callee, nullptr, 0, args, arg_count, loc);
}
ASTExpr* ast_call_expr_with_type_args_impl(Arena* arena, ASTExpr* callee, ASTTypeExpr** type_args,
                                           size_t type_arg_count, ASTExpr** args, size_t arg_count,
                                           ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_CALL);
    expr->as.call.callee = callee;
    expr->as.call.type_args = type_args;
    expr->as.call.type_arg_count = type_arg_count;
    expr->as.call.arguments = args;
    expr->as.call.arg_count = arg_count;
    return expr;
}
ASTExpr* ast_index_expr_impl(Arena* arena, ASTExpr* array, ASTExpr* index, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_INDEX);
    expr->as.index.array = array;
    expr->as.index.index = index;
    return expr;
}
ASTExpr* ast_member_expr_impl(Arena* arena, ASTExpr* object, const char* member, size_t len, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_MEMBER);
    expr->as.member.checked_operation = ASTMemberOperation::None;
    expr->as.member.object = object;
    expr->as.member.member = member;
    expr->as.member.member_length = len;
    return expr;
}
ASTExpr* ast_scope_expr_impl(Arena* arena, ASTExpr* object, const char* name, size_t len, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_SCOPE_ACCESS);
    expr->as.scope.checked_binding = nullptr;
    expr->as.scope.object = object;
    expr->as.scope.name = name;
    expr->as.scope.name_length = len;
    return expr;
}
ASTExpr* ast_array_lit_impl(Arena* arena, ASTExpr** elements, size_t count, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_ARRAY);
    expr->as.array.elements = elements;
    expr->as.array.count = count;
    expr->as.array.is_spread = nullptr;
    if (count > 0) {
        expr->as.array.is_spread = static_cast<bool*>(arena_alloc(arena, count * sizeof(bool)));
        if (expr->as.array.is_spread) {
            for (size_t i = 0; i < count; i++) expr->as.array.is_spread[i] = false;
        }
    }
    return expr;
}
ASTExpr* ast_tuple_lit_impl(Arena* arena, ASTExpr** elements, size_t count, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_TUPLE);
    expr->as.array.elements = elements;
    expr->as.array.count = count;
    return expr;
}
ASTExpr* ast_struct_lit_impl(Arena* arena, const char* type_name, size_t type_name_length,
                            ASTStructField* fields, size_t field_count, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_STRUCT);
    expr->as.struct_lit.type_name = type_name;
    expr->as.struct_lit.type_name_length = type_name_length;
    expr->as.struct_lit.fields = fields;
    expr->as.struct_lit.field_count = field_count;
    return expr;
}
ASTExpr* ast_object_lit_impl(Arena* arena, ASTStructField* fields, size_t field_count, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_OBJECT);
    expr->as.object_lit.fields = fields;
    expr->as.object_lit.field_count = field_count;
    return expr;
}
ASTExpr* ast_assign_expr_impl(Arena* arena, ASTExpr* target, ASTTokenKind op, ASTExpr* value, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_ASSIGNMENT);
    expr->as.assign.target = target;
    expr->as.assign.op = op;
    expr->as.assign.value = value;
    return expr;
}
ASTExpr* ast_destruct_assign_expr_impl(Arena* arena, ASTPattern* pattern, ASTExpr* value, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_DESTRUCT_ASSIGN);
    expr->as.destruct_assign.pattern = pattern;
    expr->as.destruct_assign.value = value;
    return expr;
}
ASTExpr* ast_lambda_expr_impl(Arena* arena, ASTParam* params, size_t param_count, ASTExpr* body_expr,
                             ASTStmt* body_block, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_LAMBDA);
    expr->as.lambda.params = params;
    expr->as.lambda.param_count = param_count;
    expr->as.lambda.body_expr = body_expr;
    expr->as.lambda.body_block = body_block;
    expr->as.lambda.is_expression = body_expr != nullptr;
    expr->as.lambda.captures = nullptr;
    expr->as.lambda.capture_count = 0;
    expr->as.lambda.inferred_type = nullptr;
    return expr;
}
ASTExpr* ast_comptime_expr_impl(Arena* arena, ASTExpr* value, ASTStmt* block, bool is_block, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_COMPTIME);
    expr->as.comptime.expr = value;
    expr->as.comptime.materialized = nullptr;
    expr->as.comptime.block = block;
    expr->as.comptime.is_block = is_block;
    return expr;
}
ASTExpr* ast_macro_call_expr_impl(Arena* arena, const char* name, size_t len, ASTExpr** args,
                                  size_t arg_count, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_MACRO_CALL);
    expr->as.macro_call.name = name;
    expr->as.macro_call.name_length = len;
    expr->as.macro_call.args = args;
    expr->as.macro_call.arg_count = arg_count;
    return expr;
}
ASTExpr* ast_match_expr_impl(Arena* arena, ASTExpr* subject, ASTMatchArm* arms, size_t arm_count, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_MATCH);
    expr->as.match.subject = subject;
    expr->as.match.arms = arms;
    expr->as.match.arm_count = arm_count;
    return expr;
}
ASTExpr* ast_cast_expr_impl(Arena* arena, ASTExpr* operand, ASTTypeExpr* target_type, ParserTokenLocation loc) {
    MAKE_EXPR(EXPR_CAST);
    expr->as.cast.operand = operand;
    expr->as.cast.target_type = target_type;
    return expr;
}

ASTExpr* make_binary_expr(Arena* arena, ASTExpr* left, ASTTokenKind op,
                          ASTExpr* right, ParserTokenLocation location) {
    return ast_binary_expr_impl(arena, left, op, right, location);
}

ASTExpr* make_unary_expr(Arena* arena, ASTTokenKind op, ASTExpr* operand,
                         bool prefix, ParserTokenLocation location) {
    return ast_unary_expr_impl(arena, op, operand, prefix, location);
}

ASTExpr* make_assign_expr(Arena* arena, ASTExpr* target, ASTTokenKind op,
                          ASTExpr* value, ParserTokenLocation location) {
    return ast_assign_expr_impl(arena, target, op, value, location);
}

#undef MAKE_EXPR
#undef ALLOC_NODE

}  // namespace vj::parser
