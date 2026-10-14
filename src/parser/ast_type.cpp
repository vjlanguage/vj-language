#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
#include "vj/parser/ast_type_impl.hpp"
#include <cstring>

using enum ASTTypeExprKind;

template <typename T>
static T* ast_type_alloc_node(Arena* arena) {
    T* node = static_cast<T*>(arena_alloc(arena, sizeof(T)));
    if (node) memset(node, 0, sizeof(T));
    return node;
}

namespace vj::parser {

#define ALLOC_NODE(arena, type) ast_type_alloc_node<type>(arena)

// Type Expression Constructors
// ============================================================================

ASTTypeExpr* ast_type_primitive_impl(Arena* arena, const char* name, size_t len, ParserTokenLocation loc) {
    ASTTypeExpr* type = ALLOC_NODE(arena, ASTTypeExpr);
    if (!type) {
        return nullptr;
    }

    type->kind = AST_TYPE_PRIMITIVE;
    type->location = loc.to_legacy();
    type->as.named.name = name;
    type->as.named.length = len;
    return type;
}

ASTTypeExpr* ast_type_named_impl(Arena* arena, const char* name, size_t len, ParserTokenLocation loc) {
    ASTTypeExpr* type = ALLOC_NODE(arena, ASTTypeExpr);
    if (!type) {
        return nullptr;
    }

    type->kind = AST_TYPE_NAMED;
    type->location = loc.to_legacy();
    type->as.named.name = name;
    type->as.named.length = len;
    return type;
}

ASTTypeExpr* ast_type_generic_param_impl(Arena* arena, const char* name, size_t len, ParserTokenLocation loc) {
    ASTTypeExpr* type = ALLOC_NODE(arena, ASTTypeExpr);
    if (!type) {
        return nullptr;
    }

    type->kind = AST_TYPE_GENERIC_PARAM;
    type->location = loc.to_legacy();
    type->as.named.name = name;
    type->as.named.length = len;
    return type;
}

static bool generic_param_name_matches(const ASTTypeExpr* type, const ASTTypeParam* param) {
    return (type != nullptr) && (param != nullptr) && type->as.named.length == param->name_length &&
           memcmp(type->as.named.name, param->name, param->name_length) == 0;
}

void ast_bind_generic_type_params_impl(ASTTypeExpr* type, ASTTypeParam* params, size_t param_count) {
    if (!type || !params || param_count == 0) return;

    if (type->kind == AST_TYPE_NAMED) {
        for (size_t i = 0; i < param_count; i++) {
            if (generic_param_name_matches(type, &params[i])) {
                type->kind = AST_TYPE_GENERIC_PARAM;
                return;
            }
        }
        return;
    }

    switch (type->kind) {
        case AST_TYPE_APPLIED:
            ast_bind_generic_type_params_impl(type->as.applied.base, params, param_count);
            for (size_t i = 0; i < type->as.applied.arg_count; i++) {
                ast_bind_generic_type_params_impl(type->as.applied.type_args[i], params, param_count);
            }
            break;
        case AST_TYPE_ARRAY:
            ast_bind_generic_type_params_impl(type->as.array.element_type, params, param_count);
            break;
        case AST_TYPE_FUNCTION:
            for (size_t i = 0; i < type->as.function.param_count; i++) {
                ast_bind_generic_type_params_impl(type->as.function.param_types[i], params, param_count);
            }
            ast_bind_generic_type_params_impl(type->as.function.return_type, params, param_count);
            break;
        case AST_TYPE_NULLABLE:
            ast_bind_generic_type_params_impl(type->as.nullable.inner, params, param_count);
            break;
        case AST_TYPE_UNION:
            for (size_t i = 0; i < type->as.union_type.member_count; i++) {
                ast_bind_generic_type_params_impl(type->as.union_type.members[i], params, param_count);
            }
            break;
        case AST_TYPE_POINTER:
            ast_bind_generic_type_params_impl(type->as.pointer.pointee, params, param_count);
            break;
        default:
            break;
    }
}

void ast_bind_generic_type_param_metadata_impl(ASTTypeParam* params, size_t param_count) {
    if (!params) return;
    for (size_t i = 0; i < param_count; i++) {
        ast_bind_generic_type_params_impl(params[i].constraint, params, param_count);
        ast_bind_generic_type_params_impl(params[i].default_type, params, param_count);
    }
}

void ast_bind_generic_type_param_metadata_in_scope_impl(ASTTypeParam* params, size_t param_count,
                                                   ASTTypeParam* outer_params,
                                                   size_t outer_param_count) {
    if (!params) return;
    for (size_t i = 0; i < param_count; i++) {
        ast_bind_generic_type_params_impl(params[i].constraint, params, param_count);
        ast_bind_generic_type_params_impl(params[i].default_type, params, param_count);
        ast_bind_generic_type_params_impl(params[i].constraint, outer_params, outer_param_count);
        ast_bind_generic_type_params_impl(params[i].default_type, outer_params, outer_param_count);
    }
}

void ast_bind_generic_type_params_to_decl_impl(ASTDecl* decl, ASTTypeParam* params,
                                          size_t param_count) {
    if (!decl || decl->type != DECL_FUNCTION) return;
    ast_bind_generic_type_param_metadata_impl(decl->as.func.type_params,
                                         decl->as.func.type_param_count);
    for (size_t i = 0; i < decl->as.func.param_count; i++) {
        ast_bind_generic_type_params_impl(decl->as.func.params[i].type_expr, params, param_count);
    }
    ast_bind_generic_type_params_impl(decl->as.func.return_type_expr, params, param_count);
    ast_bind_generic_type_param_metadata_in_scope_impl(
        decl->as.func.type_params, decl->as.func.type_param_count, params, param_count);
}

ASTTypeExpr* ast_type_applied_impl(Arena* arena, ASTTypeExpr* base, ASTTypeExpr** type_args,
                              size_t arg_count, ParserTokenLocation loc) {
    ASTTypeExpr* type = ALLOC_NODE(arena, ASTTypeExpr);
    if (!type) {
        return nullptr;
    }

    type->kind = AST_TYPE_APPLIED;
    type->location = loc.to_legacy();
    type->as.applied.base = base;
    type->as.applied.type_args = type_args;
    type->as.applied.arg_count = arg_count;
    return type;
}

ASTTypeExpr* ast_type_array_impl(Arena* arena, ASTTypeExpr* element_type, ParserTokenLocation loc) {
    return ast_type_fixed_array_impl(arena, element_type, -1, loc);
}

ASTTypeExpr* ast_type_fixed_array_impl(Arena* arena, ASTTypeExpr* element_type,
                                  int64_t size, ParserTokenLocation loc) {
    ASTTypeExpr* type = ALLOC_NODE(arena, ASTTypeExpr);
    if (!type) {
        return nullptr;
    }

    type->kind = AST_TYPE_ARRAY;
    type->location = loc.to_legacy();
    type->as.array.element_type = element_type;
    type->as.array.size = size;
    return type;
}

ASTTypeExpr* ast_type_function_impl(Arena* arena, ASTTypeExpr** param_types, size_t param_count,
                               ASTTypeExpr* return_type, bool is_variadic, ParserTokenLocation loc, const char** param_names,
                               size_t* param_name_lengths) {
    ASTTypeExpr* type = ALLOC_NODE(arena, ASTTypeExpr);
    if (!type) {
        return nullptr;
    }

    type->kind = AST_TYPE_FUNCTION;
    type->location = loc.to_legacy();
    type->as.function.param_types = param_types;
    type->as.function.param_count = param_count;
    type->as.function.is_variadic = is_variadic;
    type->as.function.return_type = return_type;
    type->as.function.param_names = param_names;
    type->as.function.param_name_lengths = param_name_lengths;
    return type;
}

ASTTypeExpr* ast_type_nullable_impl(Arena* arena, ASTTypeExpr* inner, ParserTokenLocation loc) {
    ASTTypeExpr* type = ALLOC_NODE(arena, ASTTypeExpr);
    if (!type) {
        return nullptr;
    }

    type->kind = AST_TYPE_NULLABLE;
    type->location = loc.to_legacy();
    type->as.nullable.inner = inner;
    return type;
}

ASTTypeExpr* ast_type_union_impl(Arena* arena, ASTTypeExpr** members, size_t count, ParserTokenLocation loc) {
    ASTTypeExpr* type = ALLOC_NODE(arena, ASTTypeExpr);
    if (!type) {
        return nullptr;
    }

    type->kind = AST_TYPE_UNION;
    type->location = loc.to_legacy();
    type->as.union_type.members = members;
    type->as.union_type.member_count = count;
    return type;
}

ASTTypeExpr* ast_type_pointer_expr_impl(Arena* arena, ASTTypeExpr* pointee, ParserTokenLocation loc) {
    ASTTypeExpr* type = ALLOC_NODE(arena, ASTTypeExpr);
    if (!type) {
        return nullptr;
    }

    type->kind = AST_TYPE_POINTER;
    type->location = loc.to_legacy();
    type->as.pointer.pointee = pointee;
    return type;
}

ASTTypeExpr* ast_type_reference_expr_impl(Arena* arena, ASTTypeExpr* referenced, ParserTokenLocation loc) {
    ASTTypeExpr* type = ALLOC_NODE(arena, ASTTypeExpr);
    if (!type) {
        return nullptr;
    }

    type->kind = AST_TYPE_REFERENCE;
    type->location = loc.to_legacy();
    type->as.pointer.pointee = referenced;
    return type;
}

// ============================================================================
// Type Parameter Constructor
// ============================================================================

ASTTypeParam* ast_type_param_impl(Arena* arena, const char* name, size_t len, ASTTypeExpr* constraint,
                             ASTTypeExpr* default_type) {
    ASTTypeParam* param = ALLOC_NODE(arena, ASTTypeParam);
    if (!param) {
        return nullptr;
    }

    param->name = name;
    param->name_length = len;
    param->constraint = constraint;
    param->default_type = default_type;
    return param;
}

// ============================================================================


#undef ALLOC_NODE

}  // namespace vj::parser
