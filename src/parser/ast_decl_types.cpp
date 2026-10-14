#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
#include "vj/parser/ast_decl_types_impl.hpp"

#include <cstring>

using enum Visibility;

template <typename T>
static T* ast_decl_types_alloc_node(Arena* arena) {
    T* node = static_cast<T*>(arena_alloc(arena, sizeof(T)));
    if (node) memset(node, 0, sizeof(T));
    return node;
}

namespace vj::parser {

#define ALLOC_NODE(arena, type) ast_decl_types_alloc_node<type>(arena)

ASTDecl* ast_macro_decl_impl(Arena* arena, const char* name, size_t name_len, ASTParam* params, size_t param_count, ASTStmt* body, ParserTokenLocation loc) {
    ASTDecl* decl = ALLOC_NODE(arena, ASTDecl);
    if (!decl) return nullptr;
    decl->type = DECL_MACRO; decl->location = loc.to_legacy(); decl->end_location = loc.to_legacy();
    decl->as.macro.name = name; decl->as.macro.name_length = name_len;
    decl->as.macro.params = params; decl->as.macro.param_count = param_count; decl->as.macro.body = body;
    return decl;
}
ASTDecl* ast_enum_decl_impl(Arena* arena, const char* name, size_t name_len, ASTTypeParam* type_params, size_t type_param_count, ASTEnumVariant* variants, size_t variant_count, ParserTokenLocation loc) {
    ASTDecl* decl = ALLOC_NODE(arena, ASTDecl);
    if (!decl) return nullptr;
    decl->type = DECL_ENUM; decl->location = loc.to_legacy(); decl->end_location = loc.to_legacy();
    decl->visibility.level = VISIBILITY_PRIVATE; decl->visibility.module_path = nullptr; decl->visibility.module_path_length = 0;
    decl->as.enum_decl.name = name; decl->as.enum_decl.name_length = name_len;
    decl->as.enum_decl.type_params = type_params; decl->as.enum_decl.type_param_count = type_param_count;
    decl->as.enum_decl.variants = variants; decl->as.enum_decl.variant_count = variant_count;
    return decl;
}
ASTDecl* ast_impl_decl_impl(Arena* arena, const char* type_name, size_t type_name_len, ASTTypeParam* type_params, size_t type_param_count, ASTTypeExpr* target_type, const char* interface_name, size_t interface_name_len, ASTTypeExpr* interface_type, ASTDecl** methods, size_t method_count, ParserTokenLocation loc) {
    ASTDecl* decl = ALLOC_NODE(arena, ASTDecl);
    if (!decl) return nullptr;
    decl->type = DECL_IMPL; decl->location = loc.to_legacy(); decl->end_location = loc.to_legacy();
    decl->as.impl.type_name = type_name; decl->as.impl.type_name_length = type_name_len;
    decl->as.impl.type_params = type_params; decl->as.impl.type_param_count = type_param_count;
    decl->as.impl.target_type = target_type; decl->as.impl.interface_name = interface_name;
    decl->as.impl.interface_name_length = interface_name_len; decl->as.impl.interface_type = interface_type;
    decl->as.impl.methods = methods; decl->as.impl.method_count = method_count;
    return decl;
}
ASTDecl* ast_interface_decl_impl(Arena* arena, const char* name, size_t name_len, ASTTypeParam* type_params, size_t type_param_count, ASTTypeExpr** base_interfaces, size_t base_count, ASTInterfaceMethod* methods, size_t method_count, ASTInterfaceField* fields, size_t field_count, ParserTokenLocation loc) {
    ASTDecl* decl = ALLOC_NODE(arena, ASTDecl);
    if (!decl) return nullptr;
    decl->type = DECL_INTERFACE; decl->location = loc.to_legacy(); decl->end_location = loc.to_legacy();
    decl->visibility.level = VISIBILITY_PRIVATE; decl->visibility.module_path = nullptr; decl->visibility.module_path_length = 0;
    decl->as.interface_decl.name = name; decl->as.interface_decl.name_length = name_len;
    decl->as.interface_decl.type_params = type_params; decl->as.interface_decl.type_param_count = type_param_count;
    decl->as.interface_decl.base_interfaces = base_interfaces; decl->as.interface_decl.base_count = base_count;
    decl->as.interface_decl.methods = methods; decl->as.interface_decl.method_count = method_count;
    decl->as.interface_decl.fields = fields; decl->as.interface_decl.field_count = field_count;
    return decl;
}
ASTDecl* ast_type_alias_decl_impl(Arena* arena, const char* name, size_t name_len, ASTTypeParam* type_params, size_t type_param_count, ASTTypeExpr* aliased_type, ParserTokenLocation loc) {
    ASTDecl* decl = ALLOC_NODE(arena, ASTDecl);
    if (!decl) return nullptr;
    decl->type = DECL_TYPE_ALIAS; decl->location = loc.to_legacy(); decl->end_location = loc.to_legacy();
    decl->visibility.level = VISIBILITY_PRIVATE; decl->visibility.module_path = nullptr; decl->visibility.module_path_length = 0;
    decl->as.type_alias.name = name; decl->as.type_alias.name_length = name_len;
    decl->as.type_alias.type_params = type_params; decl->as.type_alias.type_param_count = type_param_count;
    decl->as.type_alias.aliased_type = aliased_type;
    return decl;
}
ASTDecl* ast_module_decl_impl(Arena* arena, const char* name, size_t name_len, ASTDecl** declarations, size_t decl_count, ParserTokenLocation loc) {
    ASTDecl* decl = ALLOC_NODE(arena, ASTDecl);
    if (!decl) return nullptr;
    decl->type = DECL_MODULE; decl->location = loc.to_legacy(); decl->end_location = loc.to_legacy();
    decl->visibility.level = VISIBILITY_PRIVATE; decl->visibility.module_path = nullptr; decl->visibility.module_path_length = 0;
    decl->as.module.name = name; decl->as.module.name_length = name_len;
    decl->as.module.declarations = declarations; decl->as.module.decl_count = decl_count;
    return decl;
}

#undef ALLOC_NODE

}  // namespace vj::parser
