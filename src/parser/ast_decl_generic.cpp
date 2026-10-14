#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
#include "vj/parser/ast_decl_generic_impl.hpp"

#include <cstring>

template <typename T>
static T* ast_decl_generic_alloc_node(Arena* arena) {
    T* node = static_cast<T*>(arena_alloc(arena, sizeof(T)));
    if (node) memset(node, 0, sizeof(T));
    return node;
}

namespace vj::parser {

#define ALLOC_NODE(arena, type) ast_decl_generic_alloc_node<type>(arena)

ASTDecl* ast_func_decl_generic_impl(Arena* arena, const char* name, size_t len, ASTTypeParam* type_params, size_t type_param_count, ASTParam* params, size_t param_count, ASTStmt* body, ASTTypeExpr* return_type, bool is_variadic, ParserTokenLocation loc) {
    ASTDecl* decl = ALLOC_NODE(arena, ASTDecl);
    if (!decl) return nullptr;
    decl->type = DECL_FUNCTION;
    decl->location = loc.to_legacy();
    decl->end_location = loc.to_legacy();
    decl->as.func.name = name;
    decl->as.func.name_length = len;
    decl->as.func.type_params = type_params;
    decl->as.func.type_param_count = type_param_count;
    decl->as.func.params = params;
    decl->as.func.param_count = param_count;
    decl->as.func.body = body;
    decl->as.func.return_type = nullptr;
    decl->as.func.return_type_length = 0;
    decl->as.func.return_type_expr = return_type;
    decl->as.func.is_variadic = is_variadic;
    decl->as.func.is_operator = false;
    decl->as.func.is_activity = false;
    decl->as.func.activity_effect = nullptr;
    decl->as.func.activity_effect_length = 0;
    decl->as.func.operator_token = static_cast<ASTTokenKind>(0);
    return decl;
}

ASTDecl* ast_struct_decl_impl(Arena* arena, const char* name, size_t len, ASTTypeParam* type_params, size_t type_param_count, ASTStructFieldDecl* fields, size_t field_count, ASTDecl** methods, size_t method_count, ASTPropertyAccessor* accessors, size_t accessor_count, ParserTokenLocation loc) {
    ASTDecl* decl = ALLOC_NODE(arena, ASTDecl);
    if (!decl) return nullptr;
    decl->type = DECL_STRUCT;
    decl->location = loc.to_legacy();
    decl->end_location = loc.to_legacy();
    decl->as.struct_decl.name = name;
    decl->as.struct_decl.name_length = len;
    decl->as.struct_decl.type_params = type_params;
    decl->as.struct_decl.type_param_count = type_param_count;
    decl->as.struct_decl.fields = fields;
    decl->as.struct_decl.field_count = field_count;
    decl->as.struct_decl.methods = methods;
    decl->as.struct_decl.method_count = method_count;
    decl->as.struct_decl.accessors = accessors;
    decl->as.struct_decl.accessor_count = accessor_count;
    decl->as.struct_decl.body_end_line = 0;
    decl->as.struct_decl.inner_comments = nullptr;
    decl->as.struct_decl.inner_comment_count = 0;
    return decl;
}

#undef ALLOC_NODE

}  // namespace vj::parser
