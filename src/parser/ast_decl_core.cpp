#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
#include "vj/parser/ast_decl_core_impl.hpp"

#include <cstring>

using enum ASTPatternKind;

template <typename T>
static T* ast_decl_core_alloc_node(Arena* arena) {
    T* node = static_cast<T*>(arena_alloc(arena, sizeof(T)));
    if (node) memset(node, 0, sizeof(T));
    return node;
}

namespace vj::parser {

#define ALLOC_NODE(arena, type) ast_decl_core_alloc_node<type>(arena)

ASTDecl* ast_var_decl_impl(Arena* arena, const char* name, size_t len, ASTExpr* init, bool is_mutable, ParserTokenLocation loc) {
    ASTDecl* decl = ALLOC_NODE(arena, ASTDecl);
    if (!decl) return nullptr;
    decl->type = DECL_VARIABLE;
    decl->location = loc.to_legacy();
    decl->end_location = loc.to_legacy();
    decl->as.var.name = name;
    decl->as.var.name_length = len;
    decl->as.var.initializer = init;
    decl->as.var.is_workflow_input = false;
    decl->as.var.is_mutable = is_mutable;
    decl->as.var.binding_kind = is_mutable ? ASTBindingKind::AST_BINDING_MUT : ASTBindingKind::AST_BINDING_LET;
    decl->as.var.type_name = nullptr;
    decl->as.var.type_name_length = 0;
    decl->as.var.type_expr = nullptr;
    return decl;
}

void ast_decl_set_binding_kind_impl(ASTDecl* decl, ASTBindingKind kind) {
    if (!decl) return;
    if (decl->type == DECL_VARIABLE) {
        decl->as.var.binding_kind = kind;
        decl->as.var.is_mutable = kind == ASTBindingKind::AST_BINDING_MUT;
    } else if (decl->type == DECL_DESTRUCTURE) {
        decl->as.destruct.binding_kind = kind;
        decl->as.destruct.is_mutable = kind == ASTBindingKind::AST_BINDING_MUT;
    }
}

ASTDecl* ast_func_decl_impl(Arena* arena, const char* name, size_t len, ASTParam* params, size_t param_count, ASTStmt* body, const char* ret_type, size_t ret_type_len, bool is_variadic, bool is_operator, ASTTokenKind operator_token, const char* original_keyword, size_t original_keyword_len, ParserTokenLocation loc) {
    ASTDecl* decl = ALLOC_NODE(arena, ASTDecl);
    if (!decl) return nullptr;
    decl->type = DECL_FUNCTION;
    decl->location = loc.to_legacy();
    decl->end_location = loc.to_legacy();
    decl->as.func.name = name;
    decl->as.func.name_length = len;
    decl->as.func.type_params = nullptr;
    decl->as.func.type_param_count = 0;
    decl->as.func.params = params;
    decl->as.func.param_count = param_count;
    decl->as.func.body = body;
    decl->as.func.return_type = ret_type;
    decl->as.func.return_type_length = ret_type_len;
    decl->as.func.return_type_expr = nullptr;
    decl->as.func.is_variadic = is_variadic;
    decl->as.func.is_operator = is_operator;
    decl->as.func.operator_token = operator_token;
    decl->as.func.original_keyword = original_keyword;
    decl->as.func.original_keyword_length = original_keyword_len;
    return decl;
}

ASTDecl* ast_destruct_decl_impl(Arena* arena, ASTPattern* pattern, ASTExpr* init, bool is_mutable, ParserTokenLocation loc) {
    ASTDecl* decl = ALLOC_NODE(arena, ASTDecl);
    if (!decl) return nullptr;
    decl->type = DECL_DESTRUCTURE;
    decl->location = loc.to_legacy();
    decl->end_location = loc.to_legacy();
    decl->as.destruct.pattern = pattern;
    decl->as.destruct.initializer = init;
    decl->as.destruct.is_mutable = is_mutable;
    decl->as.destruct.binding_kind = is_mutable ? ASTBindingKind::AST_BINDING_MUT : ASTBindingKind::AST_BINDING_LET;
    return decl;
}

bool ast_pattern_allowed_in_context_impl(const ASTPattern* pattern, ASTPatternContext context, const ASTPattern** invalid_pattern) {
    if (!pattern || context == ASTPatternContext::PATTERN_CONTEXT_MATCH) return true;
    if (context == ASTPatternContext::PATTERN_CONTEXT_CATCH) {
        const bool allowed = pattern->kind == PATTERN_IDENTIFIER || pattern->kind == PATTERN_WILDCARD;
        if (!allowed && invalid_pattern) *invalid_pattern = pattern;
        return allowed;
    }
    switch (pattern->kind) {
        case PATTERN_WILDCARD:
        case PATTERN_IDENTIFIER: return true;
        case PATTERN_ARRAY:
        case PATTERN_TUPLE:
            for (size_t i = 0; i < pattern->as.array.element_count; i++)
                if (!ast_pattern_allowed_in_context_impl(pattern->as.array.elements[i], context, invalid_pattern)) return false;
            return ast_pattern_allowed_in_context_impl(pattern->as.array.rest, context, invalid_pattern);
        case PATTERN_STRUCT:
            for (size_t i = 0; i < pattern->as.struct_pattern.field_count; i++)
                if (!ast_pattern_allowed_in_context_impl(pattern->as.struct_pattern.fields[i].pattern, context, invalid_pattern)) return false;
            return ast_pattern_allowed_in_context_impl(pattern->as.struct_pattern.rest, context, invalid_pattern);
        case PATTERN_LITERAL:
        case PATTERN_VARIANT:
        case PATTERN_RANGE:
        case PATTERN_OR:
        case PATTERN_GUARD:
            if (invalid_pattern) *invalid_pattern = pattern;
            return false;
    }
    if (invalid_pattern) *invalid_pattern = pattern;
    return false;
}

static size_t ast_pattern_binding_count_impl(const ASTPattern* pattern) {
    if (!pattern) return 0;
    switch (pattern->kind) {
        case PATTERN_IDENTIFIER: return 1;
        case PATTERN_ARRAY:
        case PATTERN_TUPLE: {
            size_t count = ast_pattern_binding_count_impl(pattern->as.array.rest);
            for (size_t i = 0; i < pattern->as.array.element_count; i++) count += ast_pattern_binding_count_impl(pattern->as.array.elements[i]);
            return count;
        }
        case PATTERN_STRUCT: {
            size_t count = ast_pattern_binding_count_impl(pattern->as.struct_pattern.rest);
            for (size_t i = 0; i < pattern->as.struct_pattern.field_count; i++) {
                const ASTPatternField* field = &pattern->as.struct_pattern.fields[i];
                count += field->pattern ? ast_pattern_binding_count_impl(field->pattern) : 1;
            }
            return count;
        }
        case PATTERN_VARIANT: return ast_pattern_binding_count_impl(pattern->as.variant.inner);
        case PATTERN_OR: return pattern->as.or_pattern.pattern_count ? ast_pattern_binding_count_impl(pattern->as.or_pattern.patterns[0]) : 0;
        case PATTERN_GUARD: return ast_pattern_binding_count_impl(pattern->as.guard.pattern);
        case PATTERN_WILDCARD:
        case PATTERN_LITERAL:
        case PATTERN_RANGE: return 0;
    }
    return 0;
}

static const ASTPattern* ast_pattern_binding_at_impl(const ASTPattern* pattern, size_t* index, const char** name, size_t* name_length) {
    if (!pattern || !index || !name || !name_length) return nullptr;
    switch (pattern->kind) {
        case PATTERN_IDENTIFIER:
            if (*index == 0) { *name = pattern->as.identifier.name; *name_length = pattern->as.identifier.name_length; return pattern; }
            (*index)--;
            return nullptr;
        case PATTERN_ARRAY:
        case PATTERN_TUPLE:
            for (size_t i = 0; i < pattern->as.array.element_count; i++) {
                const ASTPattern* found = ast_pattern_binding_at_impl(pattern->as.array.elements[i], index, name, name_length);
                if (found) return found;
            }
            return ast_pattern_binding_at_impl(pattern->as.array.rest, index, name, name_length);
        case PATTERN_STRUCT:
            for (size_t i = 0; i < pattern->as.struct_pattern.field_count; i++) {
                const ASTPatternField* field = &pattern->as.struct_pattern.fields[i];
                if (field->pattern) {
                    const ASTPattern* found = ast_pattern_binding_at_impl(field->pattern, index, name, name_length);
                    if (found) return found;
                } else if (*index == 0) {
                    *name = field->name; *name_length = field->name_length; return pattern;
                } else (*index)--;
            }
            return ast_pattern_binding_at_impl(pattern->as.struct_pattern.rest, index, name, name_length);
        case PATTERN_VARIANT: return ast_pattern_binding_at_impl(pattern->as.variant.inner, index, name, name_length);
        case PATTERN_OR: return pattern->as.or_pattern.pattern_count ? ast_pattern_binding_at_impl(pattern->as.or_pattern.patterns[0], index, name, name_length) : nullptr;
        case PATTERN_GUARD: return ast_pattern_binding_at_impl(pattern->as.guard.pattern, index, name, name_length);
        case PATTERN_WILDCARD:
        case PATTERN_LITERAL:
        case PATTERN_RANGE: return nullptr;
    }
    return nullptr;
}

bool ast_pattern_has_duplicate_bindings_impl(const ASTPattern* pattern, const ASTPattern** duplicate_pattern) {
    const size_t count = ast_pattern_binding_count_impl(pattern);
    for (size_t i = 0; i < count; i++) {
        size_t left_index = i; const char* left_name = nullptr; size_t left_length = 0;
        if (!ast_pattern_binding_at_impl(pattern, &left_index, &left_name, &left_length)) continue;
        for (size_t j = i + 1; j < count; j++) {
            size_t right_index = j; const char* right_name = nullptr; size_t right_length = 0;
            const ASTPattern* right = ast_pattern_binding_at_impl(pattern, &right_index, &right_name, &right_length);
            if (right && left_length == right_length && memcmp(left_name, right_name, left_length) == 0) {
                if (duplicate_pattern) *duplicate_pattern = right;
                return true;
            }
        }
    }
    return false;
}

#undef ALLOC_NODE

}  // namespace vj::parser
