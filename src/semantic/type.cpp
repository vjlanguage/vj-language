/**
 * @file type.cpp
 * @brief Type System Implementation for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include "vj/arena.hpp"
#include <algorithm>
#include <cstdint>
#include <stdint.h>
#include <limits>
#include <span>
#include <utility>
#include <vector>
#define type_context_init(...) type_context_init_c(__VA_ARGS__)
#define type_context_destroy(...) type_context_destroy_c(__VA_ARGS__)
#define type_void(...) type_void_c(__VA_ARGS__)
#define type_null(...) type_null_c(__VA_ARGS__)
#define type_bool(...) type_bool_c(__VA_ARGS__)
#define type_int(...) type_int_c(__VA_ARGS__)
#define type_float(...) type_float_c(__VA_ARGS__)
#define type_string(...) type_string_c(__VA_ARGS__)
#define type_any(...) type_any_c(__VA_ARGS__)
#define type_object(...) type_object_c(__VA_ARGS__)
#define type_never(...) type_never_c(__VA_ARGS__)
#define type_unknown(...) type_unknown_c(__VA_ARGS__)
#define type_error(...) type_error_c(__VA_ARGS__)
#define type_array(...) type_array_c(__VA_ARGS__)
#define type_function(...) type_function_c(__VA_ARGS__)
#define type_function_set_min_arity(...) type_function_set_min_arity_c(__VA_ARGS__)
#define type_function_min_arity(...) type_function_min_arity_c(__VA_ARGS__)
#define type_struct(...) type_struct_c(__VA_ARGS__)
#define type_struct_generic(...) type_struct_generic_c(__VA_ARGS__)
#define type_interface(...) type_interface_c(__VA_ARGS__)
#define type_interface_generic(...) type_interface_generic_c(__VA_ARGS__)
#define type_interface_id(...) type_interface_id_c(__VA_ARGS__)
#define type_var_new(...) type_var_new_c(__VA_ARGS__)
#define type_union(...) type_union_c(__VA_ARGS__)
#define type_pointer(...) type_pointer_c(__VA_ARGS__)
#define type_reference(...) type_reference_c(__VA_ARGS__)
#define type_alias(...) type_alias_c(__VA_ARGS__)
#define type_alias_resolve(...) type_alias_resolve_c(__VA_ARGS__)
#define type_substitution_create(...) type_substitution_create_c(__VA_ARGS__)
#define type_substitution_lookup(...) type_substitution_lookup_c(__VA_ARGS__)
#define type_instantiate(...) type_instantiate_c(__VA_ARGS__)
#define type_instantiation_cache_init(...) type_instantiation_cache_init_c(__VA_ARGS__)
#define type_instantiation_cache_clear(...) type_instantiation_cache_clear_c(__VA_ARGS__)
#define type_instantiation_cache_stats(...) type_instantiation_cache_stats_c(__VA_ARGS__)
#define type_substitute(...) type_substitute_c(__VA_ARGS__)
#define type_is_generic(...) type_is_generic_c(__VA_ARGS__)
#define type_satisfies_constraint(...) type_satisfies_constraint_c(__VA_ARGS__)
#define type_struct_add_interface(...) type_struct_add_interface_c(__VA_ARGS__)
#define type_struct_implements(...) type_struct_implements_c(__VA_ARGS__)
#define type_struct_type_params(...) type_struct_type_params_c(__VA_ARGS__)
#define type_struct_type_param_count(...) type_struct_type_param_count_c(__VA_ARGS__)
#define type_nullable(...) type_nullable_c(__VA_ARGS__)
#define type_const(...) type_const_c(__VA_ARGS__)
#define type_is_primitive(...) type_is_primitive_c(__VA_ARGS__)
#define type_is_numeric(...) type_is_numeric_c(__VA_ARGS__)
#define type_is_nullable(...) type_is_nullable_c(__VA_ARGS__)
#define type_is_const(...) type_is_const_c(__VA_ARGS__)
#define type_is_function(...) type_is_function_c(__VA_ARGS__)
#define type_is_array(...) type_is_array_c(__VA_ARGS__)
#define type_is_struct(...) type_is_struct_c(__VA_ARGS__)
#define type_is_union(...) type_is_union_c(__VA_ARGS__)
#define type_is_pointer(...) type_is_pointer_c(__VA_ARGS__)
#define type_is_reference(...) type_is_reference_c(__VA_ARGS__)
#define type_is_var(...) type_is_var_c(__VA_ARGS__)
#define type_is_resolved(...) type_is_resolved_c(__VA_ARGS__)
#define type_is_error(...) type_is_error_c(__VA_ARGS__)
#define type_is_unknown(...) type_is_unknown_c(__VA_ARGS__)
#define type_equal(...) type_equal_c(__VA_ARGS__)
#define type_compatible(...) type_compatible_c(__VA_ARGS__)
#define type_common(...) type_common_c(__VA_ARGS__)
#define type_kind_name(...) type_kind_name_c(__VA_ARGS__)
#define type_to_string(...) type_to_string_c(__VA_ARGS__)
#define type_print(...) type_print_c(__VA_ARGS__)
#define type_size(...) type_size_c(__VA_ARGS__)
#define type_alignment(...) type_alignment_c(__VA_ARGS__)
#define type_var_resolve(...) type_var_resolve_c(__VA_ARGS__)
#define type_resolve(...) type_resolve_c(__VA_ARGS__)
#define type_has_unresolved_vars(...) type_has_unresolved_vars_c(__VA_ARGS__)
#define type_array_element(...) type_array_element_c(__VA_ARGS__)
#define type_function_return(...) type_function_return_c(__VA_ARGS__)
#define type_function_param_count(...) type_function_param_count_c(__VA_ARGS__)
#define type_function_param(...) type_function_param_c(__VA_ARGS__)
#define type_function_is_variadic(...) type_function_is_variadic_c(__VA_ARGS__)
#define type_function_compatible(...) type_function_compatible_c(__VA_ARGS__)
#define type_function_matches_signature(...) type_function_matches_signature_c(__VA_ARGS__)
#define type_function_generic(...) type_function_generic_c(__VA_ARGS__)
#define type_struct_name(...) type_struct_name_c(__VA_ARGS__)
#define type_struct_field_count(...) type_struct_field_count_c(__VA_ARGS__)
#define type_struct_field(...) type_struct_field_c(__VA_ARGS__)
#define type_struct_find_field(...) type_struct_find_field_c(__VA_ARGS__)
#define type_union_variant_count(...) type_union_variant_count_c(__VA_ARGS__)
#define type_union_variant(...) type_union_variant_c(__VA_ARGS__)
#define type_union_has_variant(...) type_union_has_variant_c(__VA_ARGS__)
#define type_pointer_pointee(...) type_pointer_pointee_c(__VA_ARGS__)
#define type_pointer_is_nullable(...) type_pointer_is_nullable_c(__VA_ARGS__)
#define type_pointer_is_mutable(...) type_pointer_is_mutable_c(__VA_ARGS__)
#define type_reference_target(...) type_reference_target_c(__VA_ARGS__)
#define type_reference_is_mutable(...) type_reference_is_mutable_c(__VA_ARGS__)
#include "vj/type.hpp"
#include "vj/type_view.hpp"
using enum TypeKind;
using enum TypeFlags;
#undef type_context_init
#undef type_context_destroy
#undef type_void
#undef type_null
#undef type_bool
#undef type_int
#undef type_float
#undef type_string
#undef type_any
#undef type_object
#undef type_never
#undef type_unknown
#undef type_error
#undef type_array
#undef type_function
#undef type_function_set_min_arity
#undef type_function_min_arity
#undef type_struct
#undef type_struct_generic
#undef type_interface
#undef type_interface_generic
#undef type_interface_id
#undef type_var_new
#undef type_union
#undef type_pointer
#undef type_reference
#undef type_alias
#undef type_alias_resolve
#undef type_substitution_create
#undef type_substitution_lookup
#undef type_instantiate
#undef type_instantiation_cache_init
#undef type_instantiation_cache_clear
#undef type_instantiation_cache_stats
#undef type_substitute
#undef type_is_generic
#undef type_satisfies_constraint
#undef type_struct_add_interface
#undef type_struct_implements
#undef type_struct_type_params
#undef type_struct_type_param_count
#undef type_nullable
#undef type_const
#undef type_is_primitive
#undef type_is_numeric
#undef type_is_nullable
#undef type_is_const
#undef type_is_function
#undef type_is_array
#undef type_is_struct
#undef type_is_union
#undef type_is_pointer
#undef type_is_reference
#undef type_is_var
#undef type_is_resolved
#undef type_is_error
#undef type_is_unknown
#undef type_equal
#undef type_compatible
#undef type_common
#undef type_kind_name
#undef type_to_string
#undef type_print
#undef type_size
#undef type_alignment
#undef type_var_resolve
#undef type_resolve
#undef type_has_unresolved_vars
#undef type_array_element
#undef type_function_return
#undef type_function_param_count
#undef type_function_param
#undef type_function_is_variadic
#undef type_function_compatible
#undef type_function_matches_signature
#undef type_function_generic
#undef type_struct_name
#undef type_struct_field_count
#undef type_struct_field
#undef type_struct_find_field
#undef type_union_variant_count
#undef type_union_variant
#undef type_union_has_variant
#undef type_pointer_pointee
#undef type_pointer_is_nullable
#undef type_pointer_is_mutable
#undef type_reference_target
#undef type_reference_is_mutable
#include "vj/ast.hpp"
#include "vj/type_impl.hpp"
#include "vj/type_substitution_graph.hpp"


#include <stdio.h>
#include <stdlib.h>
#include <string.h>


// Forward declarations
namespace vj::semantic {
static bool type_struct_implements_interface_basic(const Type* interface_type,
                                                   const Type* struct_type);
}
namespace vj::semantic {

void type_field_set_default(TypeField& field, const ASTExpr* expression) {
    field.default_kind = TypeField::DefaultKind::None;
    field.default_integer = 0;
    field.default_float = 0.0;
    field.default_string = nullptr;
    field.default_string_length = 0;
    field.default_boolean = false;
    if (!expression) return;

    const ASTExpr* literal = expression;
    bool negate = false;
    for (;;) {
        while (literal && literal->type == ASTExprType::EXPR_GROUPING)
            literal = literal->as.grouping.expr;
        if (!literal || literal->type != ASTExprType::EXPR_UNARY) break;
        if (!literal->as.unary.prefix ||
            (literal->as.unary.op != ASTTokenKind::PLUS &&
             literal->as.unary.op != ASTTokenKind::MINUS)) {
            field.default_kind = TypeField::DefaultKind::Unsupported;
            return;
        }
        if (literal->as.unary.op == ASTTokenKind::MINUS) negate = !negate;
        literal = literal->as.unary.operand;
    }
    if (!literal) {
        field.default_kind = TypeField::DefaultKind::Unsupported;
        return;
    }

    switch (literal->type) {
        case ASTExprType::EXPR_NULL:
            if (!negate) field.default_kind = TypeField::DefaultKind::Null;
            break;
        case ASTExprType::EXPR_BOOL:
            if (!negate) {
                field.default_kind = TypeField::DefaultKind::Boolean;
                field.default_boolean = literal->as.bool_lit.value;
            }
            break;
        case ASTExprType::EXPR_INTEGER:
            if (!literal->as.integer_lit.requires_unary_minus &&
                (!negate || literal->as.integer_lit.value !=
                    std::numeric_limits<long long>::min())) {
                field.default_kind = TypeField::DefaultKind::Integer;
                field.default_integer = negate ? -literal->as.integer_lit.value
                                              : literal->as.integer_lit.value;
            }
            break;
        case ASTExprType::EXPR_FLOAT:
            field.default_kind = TypeField::DefaultKind::Float;
            field.default_float = negate ? -literal->as.float_lit.value
                                         : literal->as.float_lit.value;
            break;
        case ASTExprType::EXPR_STRING:
            if (!negate) {
                field.default_kind = TypeField::DefaultKind::String;
                field.default_string = literal->as.string_lit.value;
                field.default_string_length = literal->as.string_lit.length;
            }
            break;
        default:
            break;
    }
    if (field.default_kind == TypeField::DefaultKind::None)
        field.default_kind = TypeField::DefaultKind::Unsupported;
}


// ============================================================================
// Internal Helpers
// ============================================================================

bool type_struct_same_declaration(const Type* left, const Type* right) {
    if (!left || !right || left->kind != TYPE_STRUCT || right->kind != TYPE_STRUCT) return false;
    if (left == right) return true;
    const auto& a = left->as.structure;
    const auto& b = right->as.structure;
    if (a.definition_declaration && b.definition_declaration)
        return a.definition_declaration == b.definition_declaration;
    return a.defining_module_path && b.defining_module_path &&
        a.has_declaration_offset && b.has_declaration_offset &&
        a.declaration_offset == b.declaration_offset &&
        strcmp(a.defining_module_path, b.defining_module_path) == 0;
}

static bool type_struct_has_owner(const Type* type) {
    return type->as.structure.definition_declaration || type->as.structure.defining_module_path ||
        type->as.structure.has_declaration_offset;
}

static bool type_struct_application_valid(const Type* type) {
    const auto& structure = type->as.structure;
    constexpr size_t max_applied_arguments = 1u << 20;
    if (structure.applied_arg_count > max_applied_arguments) return false;
    if (structure.applied_arg_count && !structure.applied_args) return false;
    for (size_t index = 0; index < structure.applied_arg_count; ++index) {
        if (!structure.applied_args[index]) return false;
    }
    return true;
}

struct QualifiedTypeView final {
    const Type* type = nullptr;
    uint32_t flags = 0;
};

static QualifiedTypeView qualified_type_view(const Type* type) {
    constexpr uint32_t qualifiers = type_flag_bits(TYPE_FLAG_NULLABLE) | TYPE_FLAG_CONST |
                                    TYPE_FLAG_REFERENCE | TYPE_FLAG_OPTIONAL;
    uint32_t inherited = 0;
    for (size_t depth = 0; type && depth < 1024; ++depth) {
        inherited |= type->flags & qualifiers;
        if (type->kind == TYPE_VAR && type->as.var.resolved) {
            type = type->as.var.resolved;
        } else if (type->kind == TYPE_ALIAS && type->as.alias.aliased_type) {
            type = type->as.alias.aliased_type;
        } else {
            return {type, (type->flags & ~TYPE_FLAG_INFERRED) | inherited};
        }
    }
    return {};
}

static bool equal_operands(QualifiedTypeView left, QualifiedTypeView right);
static bool terminal_constraint_satisfied(TypeContext* context, QualifiedTypeView value,
                                 QualifiedTypeView required);

static bool type_struct_signature_equal(const vj::TypeView& a_view,
                                        const vj::TypeView& b_view) {
    auto const a_fields = a_view.struct_fields();
    auto const b_fields = b_view.struct_fields();
    auto const a_params = a_view.struct_type_parameters();
    auto const b_params = b_view.struct_type_parameters();
    if (a_fields.size() != b_fields.size()) {
        return false;
    }
    if (a_params.size() != b_params.size()) {
        return false;
    }
    for (size_t i = 0; i < a_params.size(); i++) {
        const TypeParam* a_param = &a_params[i];
        const TypeParam* b_param = &b_params[i];
        if (a_param->name_length != b_param->name_length) {
            return false;
        }
        if ((a_param->name == nullptr) != (b_param->name == nullptr)) {
            return false;
        }
        if (a_param->name &&
            strncmp(a_param->name, b_param->name, a_param->name_length) != 0) {
            return false;
        }
        if (!vj::semantic::type_equal(a_param->constraint, b_param->constraint)) {
            return false;
        }
        if (!vj::semantic::type_equal(a_param->default_type, b_param->default_type)) {
            return false;
        }
    }

    if (a_view.name() != b_view.name()) {
        return false;
    }

    for (size_t i = 0; i < a_fields.size(); i++) {
        const TypeField* a_field = &a_fields[i];
        bool found = false;
        for (size_t j = 0; j < b_fields.size(); j++) {
            const TypeField* b_field = &b_fields[j];
            if (a_field->name_length != b_field->name_length) {
                continue;
            }
            if ((a_field->name == nullptr) != (b_field->name == nullptr)) {
                continue;
            }
            if (a_field->name &&
                strncmp(a_field->name, b_field->name, a_field->name_length) == 0) {
                if (a_field->is_optional != b_field->is_optional) {
                    return false;
                }
                if (a_field->is_readonly != b_field->is_readonly) {
                    return false;
                }
                if (!vj::semantic::type_equal(a_field->type, b_field->type)) {
                    return false;
                }
                found = true;
                break;
            }
        }
        if (!found) {
            return false;
        }
    }

    return true;
}

static Type* type_alloc(TypeContext* ctx, TypeKind kind) {
    if (!ctx || !ctx->arena) {
        return nullptr;
    }

    Type* type = static_cast<Type*>(arena_alloc(ctx->arena, sizeof(Type)));
    if (!type) {
        return nullptr;
    }

    memset(type, 0, sizeof(Type));
    type->kind = kind;
    type->id = ctx->next_type_id++;

    // Register type in context
    if (ctx->type_count >= ctx->type_capacity) {
        size_t const new_capacity = ctx->type_capacity == 0 ? 64 : ctx->type_capacity * 2;
        Type** new_types =
            static_cast<Type**>(arena_alloc(ctx->arena, new_capacity * sizeof(Type*)));
        if (!new_types) {
            return nullptr;
        }

        if (ctx->types) {
            memcpy(reinterpret_cast<void*>(new_types), reinterpret_cast<const void*>(ctx->types),
                   ctx->type_count * sizeof(Type*));
        }
        ctx->types = new_types;
        ctx->type_capacity = new_capacity;
    }
    ctx->types[ctx->type_count++] = type;

    return type;
}

static Type* create_primitive(TypeContext* ctx, TypeKind kind) {
    Type* type = type_alloc(ctx, kind);
    if (type) {
        type->flags = type_flag_bits(TypeFlags::TYPE_FLAG_BUILTIN);
    }
    return type;
}

// ============================================================================
// Type Context Management
// ============================================================================

bool type_context_init(TypeContext* ctx, Arena* arena) {
    if (!ctx || !arena) {
        return false;
    }

    memset(ctx, 0, sizeof(TypeContext));
    ctx->arena = arena;
    ctx->next_type_id = 1;
    ctx->next_var_id = 1;

    // Create primitive types
    ctx->type_void = create_primitive(ctx, TYPE_VOID);
    ctx->type_null = create_primitive(ctx, TYPE_NULL);
    ctx->type_bool = create_primitive(ctx, TYPE_BOOL);
    ctx->type_int = create_primitive(ctx, TYPE_INT);
    ctx->type_float = create_primitive(ctx, TYPE_FLOAT);
    ctx->type_string = create_primitive(ctx, TYPE_STRING);
    ctx->type_bytes = create_primitive(ctx, TYPE_BYTES);
    ctx->type_any = create_primitive(ctx, TYPE_ANY);
    ctx->type_object = create_primitive(ctx, TYPE_OBJECT);
    ctx->type_never = create_primitive(ctx, TYPE_NEVER);
    ctx->type_unknown = create_primitive(ctx, TYPE_UNKNOWN);
    ctx->type_error = create_primitive(ctx, TYPE_ERROR);

    // Verify all primitives created
    return (ctx->type_void != nullptr) && (ctx->type_null != nullptr) &&
           (ctx->type_bool != nullptr) && (ctx->type_int != nullptr) &&
           (ctx->type_float != nullptr) && (ctx->type_string != nullptr) && (ctx->type_bytes != nullptr) &&
           (ctx->type_any != nullptr) && (ctx->type_object != nullptr) &&
           (ctx->type_never != nullptr) && (ctx->type_unknown != nullptr) &&
           (ctx->type_error != nullptr);
}

void type_context_destroy(TypeContext* ctx) {
    if (!ctx) {
        return;
    }
    // Arena handles memory cleanup, just reset pointers
    memset(ctx, 0, sizeof(TypeContext));
}

// ============================================================================
// Primitive Type Accessors
// ============================================================================

Type* type_void(TypeContext* ctx) {
    return ctx ? ctx->type_void : nullptr;
}

Type* type_null(TypeContext* ctx) {
    return ctx ? ctx->type_null : nullptr;
}

Type* type_bool(TypeContext* ctx) {
    return ctx ? ctx->type_bool : nullptr;
}

Type* type_int(TypeContext* ctx) {
    return ctx ? ctx->type_int : nullptr;
}

Type* type_float(TypeContext* ctx) {
    return ctx ? ctx->type_float : nullptr;
}

Type* type_string(TypeContext* ctx) {
    return ctx ? ctx->type_string : nullptr;
}

Type* type_any(TypeContext* ctx) {
    return ctx ? ctx->type_any : nullptr;
}

Type* type_object(TypeContext* ctx) {
    return ctx ? ctx->type_object : nullptr;
}

Type* type_never(TypeContext* ctx) {
    return ctx ? ctx->type_never : nullptr;
}

Type* type_unknown(TypeContext* ctx) {
    return ctx ? ctx->type_unknown : nullptr;
}

Type* type_error(TypeContext* ctx) {
    return ctx ? ctx->type_error : nullptr;
}

// ============================================================================
// Compound Type Constructors
// ============================================================================

Type* type_task(TypeContext* ctx, Type* result_type) {
    if (!ctx || !result_type) return nullptr;
    Type* task = type_alloc(ctx, TYPE_TASK);
    if (task) task->as.task.result_type = result_type;
    return task;
}

Type* type_array(TypeContext* ctx, Type* element_type, int64_t size) {
    if (!ctx || !element_type) {
        return nullptr;
    }

    Type* type = type_alloc(ctx, TYPE_ARRAY);
    if (!type) {
        return nullptr;
    }

    type->as.array.element_type = element_type;
    type->as.array.size = size;

    return type;
}

Type* type_function(TypeContext* ctx, Type** param_types, size_t param_count, Type* return_type,
                    bool is_variadic) {
    if (!ctx) {
        return nullptr;
    }

    Type* type = type_alloc(ctx, TYPE_FUNCTION);
    if (!type) {
        return nullptr;
    }

    // Copy parameter types
    if (param_count > 0 && param_types) {
        type->as.function.param_types =
            static_cast<Type**>(arena_alloc(ctx->arena, param_count * sizeof(Type*)));
        if (!type->as.function.param_types) {
            return nullptr;
        }
        memcpy(reinterpret_cast<void*>(type->as.function.param_types),
               reinterpret_cast<const void*>(param_types), param_count * sizeof(Type*));
    } else {
        type->as.function.param_types = nullptr;
    }

    type->as.function.param_count = param_count;
    type->as.function.default_parameters = nullptr;
    type->as.function.min_arity = is_variadic && param_count > 0
                                      ? param_count - 1
                                      : param_count;
    type->as.function.return_type = return_type ? return_type : ctx->type_void;
    type->as.function.is_variadic = is_variadic;
    type->as.function.type_params = nullptr;
    type->as.function.type_param_count = 0;
    type->as.function.type_param_variables = nullptr;

    return type;
}

void type_function_set_min_arity(Type* type, size_t min_arity) {
    Type* resolved = vj::semantic::type_resolve(type);
    if (!resolved || resolved->kind != TYPE_FUNCTION) return;
    resolved->as.function.min_arity = min_arity <= resolved->as.function.param_count
                                          ? min_arity
                                          : resolved->as.function.param_count;
}

size_t type_function_min_arity(const Type* type) {
    const Type* resolved = vj::semantic::type_resolve((Type*)type);
    return resolved && resolved->kind == TYPE_FUNCTION
               ? resolved->as.function.min_arity
               : 0;
}

Type* type_struct(TypeContext* ctx, const char* name, size_t name_length, TypeField* fields,
                  size_t field_count) {
    if (!ctx) {
        return nullptr;
    }

    Type* type = type_alloc(ctx, TYPE_STRUCT);
    if (!type) {
        return nullptr;
    }

    // Copy name
    if (name && name_length > 0) {
        char* name_copy = static_cast<char*>(arena_alloc(ctx->arena, name_length + 1));
        if (!name_copy) {
            return nullptr;
        }
        memcpy(name_copy, name, name_length);
        name_copy[name_length] = '\0';
        type->as.structure.name = name_copy;
        type->as.structure.name_length = name_length;
    }

    // Copy fields
    if (field_count > 0 && fields) {
        type->as.structure.fields =
            static_cast<TypeField*>(arena_alloc(ctx->arena, field_count * sizeof(TypeField)));
        if (!type->as.structure.fields) {
            return nullptr;
        }
        memcpy(type->as.structure.fields, fields, field_count * sizeof(TypeField));
    } else {
        type->as.structure.fields = nullptr;
    }
    type->as.structure.field_count = field_count;
    type->as.structure.type_params = nullptr;
    type->as.structure.type_param_count = 0;
    type->as.structure.applied_args = nullptr;
    type->as.structure.applied_arg_count = 0;
    type->as.structure.methods = nullptr;
    type->as.structure.method_count = 0;
    type->as.structure.implemented_interfaces = nullptr;
    type->as.structure.implemented_interface_count = 0;

    return type;
}

bool type_struct_set_defining_module(TypeContext* ctx, Type* type, const char* module_path) {
    if (!ctx || !ctx->arena || !type || type->kind != TYPE_STRUCT ||
        !module_path || !module_path[0]) {
        return false;
    }
    if (type->as.structure.defining_module_path) {
        return strcmp(type->as.structure.defining_module_path, module_path) == 0;
    }
    const size_t length = strlen(module_path);
    char* owned_path = static_cast<char*>(arena_alloc(ctx->arena, length + 1));
    if (!owned_path) return false;
    memcpy(owned_path, module_path, length + 1);
    type->as.structure.defining_module_path = owned_path;
    return true;
}

bool type_struct_set_definition_declaration(Type* type, const ASTDecl* declaration) {
    if (!type || type->kind != TYPE_STRUCT || !declaration ||
        (declaration->type != ASTDeclType::DECL_STRUCT && declaration->type != ASTDeclType::DECL_ENUM)) return false;
    auto& owner = type->as.structure.definition_declaration;
    if (owner && owner != declaration) return false;
    auto& enumeration = type->as.structure.enum_declaration;
    if (declaration->type == ASTDeclType::DECL_ENUM) {
        if (enumeration && enumeration != &declaration->as.enum_decl) return false;
        enumeration = &declaration->as.enum_decl;
    } else if (enumeration) {
        return false;
    }
    owner = declaration;
    return true;
}

bool type_struct_set_declaration_offset(Type* type, size_t offset) {
    if (!type || type->kind != TYPE_STRUCT) return false;
    if (type->as.structure.has_declaration_offset) {
        return type->as.structure.declaration_offset == offset;
    }
    type->as.structure.declaration_offset = offset;
    type->as.structure.has_declaration_offset = true;
    return true;
}

bool type_interface_set_defining_module(TypeContext* ctx, Type* type,
                                        const char* module_path) {
    if (!ctx || !ctx->arena || !type || type->kind != TYPE_INTERFACE ||
        !module_path || !module_path[0]) return false;
    if (type->as.interface_type.defining_module_path) {
        return strcmp(type->as.interface_type.defining_module_path, module_path) == 0;
    }
    const size_t length = strlen(module_path);
    char* owned_path = static_cast<char*>(arena_alloc(ctx->arena, length + 1));
    if (!owned_path) return false;
    memcpy(owned_path, module_path, length + 1);
    type->as.interface_type.defining_module_path = owned_path;
    return true;
}

bool type_interface_set_declaration_offset(Type* type, size_t offset) {
    if (!type || type->kind != TYPE_INTERFACE) return false;
    if (type->as.interface_type.has_declaration_offset) {
        return type->as.interface_type.declaration_offset == offset;
    }
    type->as.interface_type.declaration_offset = offset;
    type->as.interface_type.has_declaration_offset = true;
    return true;
}

Type* type_interface(TypeContext* ctx, const char* name, size_t name_length, // NOLINT(readability-function-size): interface type construction initializes one coupled semantic layout.
                     TypeInterfaceMethod* methods, size_t method_count, TypeInterfaceField* fields,
                     size_t field_count, Type** base_interfaces, size_t base_count,
                     ASTInterfaceDecl* decl) {
    if (!ctx) {
        return nullptr;
    }

    Type* type = type_alloc(ctx, TYPE_INTERFACE);
    if (!type) {
        return nullptr;
    }

    // Copy name
    if (name && name_length > 0) {
        char* name_copy = static_cast<char*>(arena_alloc(ctx->arena, name_length + 1));
        if (!name_copy) {
            return nullptr;
        }
        memcpy(name_copy, name, name_length);
        name_copy[name_length] = '\0';
        type->as.interface_type.name = name_copy;
        type->as.interface_type.name_length = name_length;
    } else {
        type->as.interface_type.name = nullptr;
        type->as.interface_type.name_length = 0;
    }

    // Copy methods
    if (method_count > 0 && methods) {
        type->as.interface_type.methods = static_cast<TypeInterfaceMethod*>(
            arena_alloc(ctx->arena, method_count * sizeof(TypeInterfaceMethod)));
        if (!type->as.interface_type.methods) {
            return nullptr;
        }
        memcpy(type->as.interface_type.methods, methods,
               method_count * sizeof(TypeInterfaceMethod));
        for (size_t i = 0; i < method_count; ++i) {
            TypeInterfaceMethod& method = type->as.interface_type.methods[i];
            if (method.param_count == 0 || !method.param_types) {
                continue;
            }
            Type** param_copy = static_cast<Type**>(
                arena_alloc(ctx->arena, method.param_count * sizeof(Type*)));
            if (!param_copy) {
                return nullptr;
            }
            memcpy(param_copy, method.param_types, method.param_count * sizeof(Type*));
            method.param_types = param_copy;
        }
    } else {
        type->as.interface_type.methods = nullptr;
    }
    type->as.interface_type.method_count = method_count;

    // Copy fields
    if (field_count > 0 && fields) {
        type->as.interface_type.fields = static_cast<TypeInterfaceField*>(
            arena_alloc(ctx->arena, field_count * sizeof(TypeInterfaceField)));
        if (!type->as.interface_type.fields) {
            return nullptr;
        }
        memcpy(type->as.interface_type.fields, fields, field_count * sizeof(TypeInterfaceField));
    } else {
        type->as.interface_type.fields = nullptr;
    }
    type->as.interface_type.field_count = field_count;

    // Copy base interfaces
    if (base_count > 0 && base_interfaces) {
        type->as.interface_type.base_interfaces =
            static_cast<Type**>(arena_alloc(ctx->arena, base_count * sizeof(Type*)));
        if (!type->as.interface_type.base_interfaces) {
            return nullptr;
        }
        memcpy(reinterpret_cast<void*>(type->as.interface_type.base_interfaces),
               reinterpret_cast<const void*>(base_interfaces), base_count * sizeof(Type*));
    } else {
        type->as.interface_type.base_interfaces = nullptr;
    }
    type->as.interface_type.base_count = base_count;

    type->as.interface_type.type_params = nullptr;
    type->as.interface_type.type_param_count = 0;
    type->as.interface_type.decl = decl;
    type->as.interface_type.applied_args = nullptr;
    type->as.interface_type.applied_arg_count = 0;
    type->as.interface_type.generic_abi = false;

    return type;
}

Type* type_interface_generic(TypeContext* ctx, const char* name, size_t name_length, // NOLINT(readability-function-size): generic interface construction preserves one complete type-parameter contract.
                             TypeInterfaceMethod* methods, size_t method_count,
                             TypeInterfaceField* fields, size_t field_count,
                             Type** base_interfaces, size_t base_count,
                             TypeParam* type_params, size_t type_param_count,
                             ASTInterfaceDecl* decl) {
    Type* type = vj::semantic::type_interface(ctx, name, name_length, methods, method_count, fields,
                                field_count, base_interfaces, base_count, decl);
    if (!type) {
        return nullptr;
    }

    if (type_param_count == 0 || !type_params) {
        return type;
    }

    type->as.interface_type.type_params = static_cast<TypeParam*>(
        arena_alloc(ctx->arena, type_param_count * sizeof(TypeParam)));
    if (!type->as.interface_type.type_params) {
        return nullptr;
    }
    memcpy(type->as.interface_type.type_params, type_params,
           type_param_count * sizeof(TypeParam));
    for (size_t i = 0; i < type_param_count; ++i) {
        type->as.interface_type.type_params[i].ordinal = static_cast<uint32_t>(i);
        if (!type_params[i].name || type_params[i].name_length == 0) {
            continue;
        }
        char* param_name = static_cast<char*>(
            arena_alloc(ctx->arena, type_params[i].name_length + 1));
        if (!param_name) {
            return nullptr;
        }
        memcpy(param_name, type_params[i].name, type_params[i].name_length);
        param_name[type_params[i].name_length] = '\0';
        type->as.interface_type.type_params[i].name = param_name;
    }
    type->as.interface_type.type_param_count = type_param_count;
    type->as.interface_type.generic_abi = true;
    type->flags |= TYPE_FLAG_GENERIC;
    return type;
}

uint32_t type_interface_id(const Type* interface_type) {
    if (!interface_type || interface_type->kind != TYPE_INTERFACE) {
        return 0;
    }

    // Generic substitution creates a fresh Type object for every applied
    // interface. Runtime dispatch must identify the declared interface, not
    // the allocation-local substituted instance. A declaration pointer is
    // not a valid identity here: separately compiled modules and compiler
    // workers allocate equivalent AST declarations at different addresses,
    // which would make cached interface wrappers fail later type checks.
    const std::string_view name = vj::TypeView(interface_type).name();
    if (!name.empty()) {
        uint32_t hash = UINT32_C(2166136261);
        for (unsigned char character : name) {
            hash ^= character;
            hash *= UINT32_C(16777619);
        }
        uint32_t const stable_id = hash & UINT32_C(0x7fff);
        return stable_id == 0 ? 1 : stable_id;
    }
    return interface_type->id;
}

Type* type_union(TypeContext* ctx, Type** variants, size_t variant_count, const char* name,
                 size_t name_length) {
    if (!ctx) {
        return nullptr;
    }
    if (variant_count == 0 || !variants) {
        return ctx->type_never;  // Empty union is never
    }
    if (variant_count == 1 && !name) {
        return variants[0];  // Single unnamed variant is just that type
    }

    Type* type = type_alloc(ctx, TYPE_UNION);
    if (!type) {
        return nullptr;
    }

    // Copy variants
    type->as.union_type.variants =
        static_cast<Type**>(arena_alloc(ctx->arena, variant_count * sizeof(Type*)));
    if (!type->as.union_type.variants) {
        return nullptr;
    }
    memcpy(reinterpret_cast<void*>(type->as.union_type.variants),
           reinterpret_cast<const void*>(variants), variant_count * sizeof(Type*));
    type->as.union_type.variant_count = variant_count;

    // Copy name if provided
    if (name && name_length > 0) {
        char* name_copy = static_cast<char*>(arena_alloc(ctx->arena, name_length + 1));
        if (!name_copy) {
            return nullptr;
        }
        memcpy(name_copy, name, name_length);
        name_copy[name_length] = '\0';
        type->as.union_type.name = name_copy;
        type->as.union_type.name_length = name_length;
    } else {
        type->as.union_type.name = nullptr;
        type->as.union_type.name_length = 0;
    }

    return type;
}

Type* type_pointer(TypeContext* ctx, Type* pointee_type, bool is_mutable) {
    if (!ctx || !pointee_type) {
        return nullptr;
    }

    Type* type = type_alloc(ctx, TYPE_POINTER);
    if (!type) {
        return nullptr;
    }

    type->as.pointer.pointee_type = pointee_type;
    type->as.pointer.is_mutable = is_mutable;

    return type;
}

Type* type_reference(TypeContext* ctx, Type* referenced_type, bool is_mutable) {
    if (!ctx || !referenced_type) {
        return nullptr;
    }

    Type* type = type_alloc(ctx, TYPE_REFERENCE);
    if (!type) {
        return nullptr;
    }

    type->as.reference.referenced_type = referenced_type;
    type->as.reference.is_mutable = is_mutable;

    return type;
}

Type* type_var_new(TypeContext* ctx, const char* name) {
    if (!ctx) {
        return nullptr;
    }

    Type* type = type_alloc(ctx, TYPE_VAR);
    if (!type) {
        return nullptr;
    }

    const char* stable_name = nullptr;
    if (name) {
        size_t const name_length = strlen(name);
        char* copy = static_cast<char*>(arena_alloc(ctx->arena, name_length + 1));
        if (!copy) {
            return nullptr;
        }
        memcpy(copy, name, name_length);
        copy[name_length] = '\0';
        stable_name = copy;
    }

    type->as.var.id = ctx->next_var_id++;
    type->as.var.origin = type;
    type->as.var.resolved = nullptr;
    type->as.var.name = stable_name;

    return type;
}

Type* type_alias(TypeContext* ctx, const char* name, size_t name_length, Type* aliased_type,
                 TypeParam* type_params, size_t type_param_count) {
    if (!ctx) {
        return nullptr;
    }

    Type* type = type_alloc(ctx, TYPE_ALIAS);
    if (!type) {
        return nullptr;
    }

    // Copy name
    if (name && name_length > 0) {
        char* name_copy = static_cast<char*>(arena_alloc(ctx->arena, name_length + 1));
        if (name_copy) {
            memcpy(name_copy, name, name_length);
            name_copy[name_length] = '\0';
            type->as.alias.name = name_copy;
        } else {
            type->as.alias.name = name;
        }
    } else {
        type->as.alias.name = nullptr;
    }
    type->as.alias.name_length = name_length;
    type->as.alias.aliased_type = aliased_type;

    // Copy type parameters if any
    if (type_params && type_param_count > 0) {
        TypeParam* params_copy =
            static_cast<TypeParam*>(arena_alloc(ctx->arena, sizeof(TypeParam) * type_param_count));
        if (params_copy) {
            memcpy(params_copy, type_params, sizeof(TypeParam) * type_param_count);
            for (size_t i = 0; i < type_param_count; ++i)
                params_copy[i].ordinal = static_cast<uint32_t>(i);
            type->as.alias.type_params = params_copy;
            type->as.alias.type_param_count = type_param_count;
            type->flags |= TYPE_FLAG_GENERIC;
        } else {
            type->as.alias.type_params = nullptr;
            type->as.alias.type_param_count = 0;
        }
    } else {
        type->as.alias.type_params = nullptr;
        type->as.alias.type_param_count = 0;
    }

    type->as.alias.is_resolved = (aliased_type != nullptr);

    return type;
}

Type* type_alias_resolve(Type* type) {
    if (!type) {
        return nullptr;
    }

    // Follow alias chain to get the underlying type
    // Limit depth to prevent infinite loops in case of circular aliases
    int depth = 0;
    const int max_depth = 100;

    while (type && type->kind == TYPE_ALIAS && depth < max_depth) {
        if (!type->as.alias.aliased_type) {
            // Unresolved alias
            return type;
        }
        type = type->as.alias.aliased_type;
        depth++;
    }

    return type;
}

// ============================================================================
// Generic Type Support (Monomorphization)
// ============================================================================

Type* type_struct_generic(TypeContext* ctx, const char* name, size_t name_length, TypeField* fields,
                          size_t field_count, TypeParam* type_params, size_t type_param_count) {
    if (!ctx) {
        return nullptr;
    }

    Type* type = type_alloc(ctx, TYPE_STRUCT);
    if (!type) {
        return nullptr;
    }

    // Copy name
    if (name && name_length > 0) {
        char* name_copy = static_cast<char*>(arena_alloc(ctx->arena, name_length + 1));
        if (!name_copy) {
            return nullptr;
        }
        memcpy(name_copy, name, name_length);
        name_copy[name_length] = '\0';
        type->as.structure.name = name_copy;
        type->as.structure.name_length = name_length;
    }

    // Copy fields
    if (field_count > 0 && fields) {
        type->as.structure.fields =
            static_cast<TypeField*>(arena_alloc(ctx->arena, field_count * sizeof(TypeField)));
        if (!type->as.structure.fields) {
            return nullptr;
        }
        memcpy(type->as.structure.fields, fields, field_count * sizeof(TypeField));
    } else {
        type->as.structure.fields = nullptr;
    }
    type->as.structure.field_count = field_count;

    // Copy type parameters
    if (type_param_count > 0 && type_params) {
        type->as.structure.type_params =
            static_cast<TypeParam*>(arena_alloc(ctx->arena, type_param_count * sizeof(TypeParam)));
        if (!type->as.structure.type_params) {
            return nullptr;
        }
        memcpy(type->as.structure.type_params, type_params, type_param_count * sizeof(TypeParam));
        for (size_t i = 0; i < type_param_count; i++) {
            type->as.structure.type_params[i].ordinal = static_cast<uint32_t>(i);
            if (!type_params[i].name || type_params[i].name_length == 0) {
                continue;
            }
            char* param_name = static_cast<char*>(
                arena_alloc(ctx->arena, type_params[i].name_length + 1));
            if (!param_name) {
                return nullptr;
            }
            memcpy(param_name, type_params[i].name, type_params[i].name_length);
            param_name[type_params[i].name_length] = '\0';
            type->as.structure.type_params[i].name = param_name;
        }
        type->flags |= TYPE_FLAG_GENERIC;
    } else {
        type->as.structure.type_params = nullptr;
    }
    type->as.structure.type_param_count = type_param_count;
    type->as.structure.applied_args = nullptr;
    type->as.structure.applied_arg_count = 0;
    type->as.structure.methods = nullptr;
    type->as.structure.method_count = 0;
    type->as.structure.implemented_interfaces = nullptr;
    type->as.structure.implemented_interface_count = 0;

    return type;
}

TypeSubstitution* type_substitution_create(TypeContext* ctx, const char** param_names,
                                           size_t* param_name_lengths, Type** param_types,
                                           size_t count) {
    if (!ctx || count == 0) {
        return nullptr;
    }

    TypeSubstitution* subst =
        static_cast<TypeSubstitution*>(arena_alloc(ctx->arena, sizeof(TypeSubstitution)));
    if (!subst) {
        return nullptr;
    }

    subst->parameter_variables = nullptr;

    subst->param_names =
        static_cast<const char**>(arena_alloc(ctx->arena, count * sizeof(const char*)));
    subst->param_name_lengths =
        static_cast<size_t*>(arena_alloc(ctx->arena, count * sizeof(size_t)));
    subst->param_types = static_cast<Type**>(arena_alloc(ctx->arena, count * sizeof(Type*)));

    if (!subst->param_names || !subst->param_name_lengths || !subst->param_types) {
        return nullptr;
    }

    memcpy(const_cast<void*>(reinterpret_cast<const void*>(subst->param_names)),
           reinterpret_cast<const void*>(param_names), count * sizeof(const char*));
    memcpy(subst->param_name_lengths, param_name_lengths, count * sizeof(size_t));
    memcpy(reinterpret_cast<void*>(subst->param_types), reinterpret_cast<const void*>(param_types),
           count * sizeof(Type*));
    subst->count = count;

    return subst;
}

TypeSubstitution* type_substitution_for_variables(TypeContext* ctx,
    const Type* const* variables, Type* const* replacements, size_t count) {
    if (!ctx || !ctx->arena || !count || !variables || !replacements ||
        count > SIZE_MAX / sizeof(Type*)) return nullptr;
    for (size_t index = 0; index < count; ++index) {
        const auto* variable = variables[index];
        if (!variable || variable->kind != TYPE_VAR || !variable->as.var.origin ||
            variable->as.var.origin->kind != TYPE_VAR ||
            variable->as.var.origin->as.var.origin != variable->as.var.origin ||
            !replacements[index]) return nullptr;
        for (size_t previous = 0; previous < index; ++previous)
            if (variables[previous]->as.var.origin == variable->as.var.origin) return nullptr;
    }
    auto* substitution = static_cast<TypeSubstitution*>(arena_alloc(ctx->arena, sizeof(TypeSubstitution)));
    if (!substitution) return nullptr;
    *substitution = {};
    auto** keys = static_cast<const Type**>(arena_alloc(ctx->arena, count * sizeof(Type*)));
    auto** values = static_cast<Type**>(arena_alloc(ctx->arena, count * sizeof(Type*)));
    if (!keys || !values) return nullptr;
    for (size_t index = 0; index < count; ++index) {
        keys[index] = variables[index]->as.var.origin;
        values[index] = replacements[index];
    }
    substitution->parameter_variables = keys;
    substitution->param_types = values;
    substitution->count = count;
    return substitution;
}

Type* type_substitution_lookup(const TypeSubstitution* subst, const char* name,
                               size_t name_length) {
    if (!subst || !name || subst->parameter_variables) {
        return nullptr;
    }

    for (size_t i = 0; i < subst->count; i++) {
        if (subst->param_name_lengths[i] == name_length &&
            strncmp(subst->param_names[i], name, name_length) == 0) {
            return subst->param_types[i];
        }
    }
    return nullptr;
}

template<class T>
T* TypeSubstitutionGraph::copy(const T* input, size_t count) {
    if (!count) return nullptr;
    if (!input || count > SIZE_MAX / sizeof(T)) { failure(); return nullptr; }
    auto* output = static_cast<T*>(arena_alloc(context_.arena, count * sizeof(T)));
    if (!output) { failure(); return nullptr; }
    memcpy(output, input, count * sizeof(T));
    return output;
}

Type* TypeSubstitutionGraph::failure() {
    failed_ = true;
    return context_.type_error;
}

Type* TypeSubstitutionGraph::replacement(Type* variable) const {
    if (substitution_.parameter_variables) {
        for (size_t index = 0; index < substitution_.count; ++index)
            if (variable->as.var.origin == substitution_.parameter_variables[index])
                return substitution_.param_types[index];
        return nullptr;
    }
    if (!variable->as.var.name) return nullptr;
    auto* value = type_substitution_lookup(&substitution_, variable->as.var.name,
        strlen(variable->as.var.name));
    if (!value && variable->as.var.name[0] == '$' && variable->as.var.name[1])
        value = type_substitution_lookup(&substitution_, variable->as.var.name + 1,
            strlen(variable->as.var.name + 1));
    return value;
}

bool TypeSubstitutionGraph::edges(Type* type, std::pmr::vector<Type*>& children, bool& changed,
                                 std::size_t edge_budget) const {
    const auto valid_pointer = [](const Type* value) {
        const auto address = reinterpret_cast<std::uintptr_t>(value);
        return value && address >= alignof(Type) && address % alignof(Type) == 0;
    };
    if (!valid_pointer(type)) return false;
    const auto append = [&](Type* child, bool required = true) {
        if (!child) return !required;
        if (!valid_pointer(child) || children.size()>=edge_budget) return false;
        children.push_back(child);
        return true;
    };
    const auto references = [&](Type* const* values, size_t count) {
        if (count > (1u << 20) || (count && !values)) return false;
        for (size_t index = 0; index < count; ++index)
            if (!append(values[index])) return false;
        return true;
    };
    const auto parameters = [&](const TypeParam* values, size_t count) {
        if (count > (1u << 20) || (count && !values)) return false;
        for (size_t index = 0; index < count; ++index) {
            if (!append(values[index].constraint, false) ||
                !append(values[index].default_type, false)) return false;
        }
        return true;
    };
    switch (type->kind) {
        case TYPE_VOID: case TYPE_NULL: case TYPE_BOOL: case TYPE_INT: case TYPE_FLOAT:
        case TYPE_STRING: case TYPE_ANY: case TYPE_BYTES: case TYPE_OBJECT:
        case TYPE_NEVER: case TYPE_UNKNOWN: case TYPE_ERROR: return true;
        case TYPE_VAR: {
            auto* value = replacement(type);
            if (value) { changed = value != type; return true; }
            if (type->as.var.resolved && type->as.var.resolved != type) {
                changed = true;
                return append(type->as.var.resolved);
            }
            return true;
        }
        case TYPE_TASK: return append(type->as.task.result_type);
        case TYPE_ARRAY: return append(type->as.array.element_type);
        case TYPE_FUNCTION: {
            const auto& value = type->as.function;
            return append(value.return_type) && references(value.param_types, value.param_count) &&
                parameters(value.type_params, value.type_param_count);
        }
        case TYPE_STRUCT: {
            const auto& value = type->as.structure;
            if (value.field_count > (1u << 20) || (value.field_count && !value.fields) ||
                value.method_count > (1u << 20) || (value.method_count && !value.methods)) {
                return false;
            }
            for (size_t index = 0; index < value.field_count; ++index)
                if (!append(value.fields[index].type)) return false;
            for (size_t index = 0; index < value.method_count; ++index)
                if (!append(value.methods[index].function_type)) return false;
            return parameters(value.type_params, value.type_param_count) &&
                references(value.applied_args, value.applied_arg_count) &&
                references(value.implemented_interfaces, value.implemented_interface_count) &&
                references(value.checked_enum_constructors, value.checked_enum_constructor_count);
        }
        case TYPE_INTERFACE: {
            const auto& value = type->as.interface_type;
            if (value.method_count > (1u << 20) || (value.method_count && !value.methods) ||
                value.field_count > (1u << 20) || (value.field_count && !value.fields)) return false;
            changed = !value.generic_abi && (value.type_param_count || value.applied_arg_count);
            for (size_t index = 0; index < value.method_count; ++index)
                if (!append(value.methods[index].return_type) ||
                    !references(value.methods[index].param_types, value.methods[index].param_count)) return false;
            for (size_t index = 0; index < value.field_count; ++index)
                if (!append(value.fields[index].type)) return false;
            return parameters(value.type_params, value.type_param_count) &&
                references(value.base_interfaces, value.base_count) &&
                references(value.applied_args, value.applied_arg_count);
        }
        case TYPE_UNION: return references(type->as.union_type.variants, type->as.union_type.variant_count);
        case TYPE_POINTER: return append(type->as.pointer.pointee_type);
        case TYPE_REFERENCE: return append(type->as.reference.referenced_type);
        case TYPE_ALIAS:
            return append(type->as.alias.aliased_type) &&
                parameters(type->as.alias.type_params, type->as.alias.type_param_count);
    }
    return false;
}

bool TypeSubstitutionGraph::prepare(Type* root) {
    if (affected_.contains(root)) return !failed_;
    if (!environment_checked_) {
        if (substitution_.count > (1u << 20) || (substitution_.count && !substitution_.param_types) ||
            (!substitution_.parameter_variables && substitution_.count &&
                (!substitution_.param_names || !substitution_.param_name_lengths))) {
            failure(); return false;
        }
        if (substitution_.parameter_variables) {
            std::unordered_set<const Type*> keys;
            for (size_t index = 0; index < substitution_.count; ++index) {
                const auto* key = substitution_.parameter_variables[index];
                if (!key || key->kind != TYPE_VAR || key->as.var.origin != key ||
                    !substitution_.param_types[index] || !keys.insert(key).second) {
                    failure(); return false;
                }
            }
        }
        environment_checked_ = true;
    }
    std::vector<Type*> pending{root};
    std::vector<const Type*> changed;
    std::pmr::vector<Type*> children;
    for (size_t position = 0; position < pending.size(); ++position) {
        auto* type = pending[position];
        if (affected_.contains(type)) continue;
        if (affected_.size() >= (1u << 20)) { failure(); return false; }
        affected_.emplace(type, false);
        children.clear();
        bool seed = false;
        if (!edges(type, children, seed, (1u<<20)-edge_count_)) { failure(); return false; }
        for (auto* child : children) {
            if (edge_count_++ >= (1u << 20)) { failure(); return false; }
            parents_[child].push_back(type);
            const auto previous = affected_.find(child);
            if (previous != affected_.end()) seed = seed || previous->second;
            else pending.push_back(child);
        }
        if (seed) { affected_[type] = true; changed.push_back(type); }
    }
    // Reverse-edge propagation marks complete recursive components without
    // expanding them or constructing provisional arena nodes.
    for (size_t position = 0; position < changed.size(); ++position) {
        const auto found = parents_.find(changed[position]);
        if (found == parents_.end()) continue;
        for (const auto* parent : found->second) {
            if (affected_[parent]) continue;
            affected_[parent] = true;
            changed.push_back(parent);
        }
    }
    return true;
}

Type* TypeSubstitutionGraph::resolve(Type* type) {
    const auto address = reinterpret_cast<std::uintptr_t>(type);
    if (!type || address < alignof(Type) || address % alignof(Type) != 0) return nullptr;
    if (failed_) return context_.type_error;
    if (!prepare(type)) return context_.type_error;
    auto* result = resolve_impl(type, 0);
    return failed_ ? context_.type_error : result;
}

bool TypeSubstitutionGraph::capture_resolutions(
    std::pmr::unordered_map<const Type*, const Type*>& output) const {
    if (failed_) return false;
    auto* resource = output.get_allocator().resource();
    std::pmr::unordered_map<const Type*, const Type*> captured(output, resource);
    std::pmr::vector<Type*> pending(resource);
    std::pmr::unordered_set<const Type*> seen(resource);
    constexpr std::size_t limit=1u<<20;
    const auto bind=[&](const Type* source,const Type* result) {
        if (!source || !result) return false;
        const auto [at,inserted]=captured.emplace(source,result);
        return inserted || at->second==result;
    };
    const auto enqueue=[&](const Type* type) {
        if (!type) return false;
        if (seen.contains(type)) return true;
        if (seen.size()>=limit) return false;
        seen.insert(type);pending.push_back(const_cast<Type*>(type));return true;
    };
    for (const auto& [source,result]:nodes_)
        if (!bind(source,result) || !enqueue(result)) return false;
    for (const auto& [source,result]:output) {
        (void)source;
        if (!enqueue(result)) return false;
    }
    std::size_t edge_count=0;
    std::pmr::vector<Type*> children(resource);
    for (std::size_t index=0;index<pending.size();++index) {
        auto* type=pending[index];
        if (!bind(type,type)) return false;
        children.clear();bool changed=false;
        if (!edges(type,children,changed,limit-edge_count)) return false;
        edge_count+=children.size();
        for (const auto* child:children) if (!enqueue(child)) return false;
    }
    output=std::move(captured);
    return true;
}

bool TypeSubstitutionGraph::references(Type**& output, Type* const* input, size_t count, size_t depth) {
    output = copy<Type*>(input, count);
    if (failed_) return false;
    for (size_t index = 0; index < count; ++index) {
        if (!input[index]) { failure(); return false; }
        output[index] = resolve_impl(input[index], depth + 1);
    }
    return !failed_;
}

bool TypeSubstitutionGraph::parameters(TypeParam*& output, const TypeParam* input, size_t count, size_t depth) {
    output = copy(input, count);
    if (failed_) return false;
    for (size_t index = 0; index < count; ++index) {
        // Absence is valid parameter metadata, not a missing required type
        // node. Present edges passed shape preflight and use the same folder.
        output[index].constraint = input[index].constraint
            ? resolve_impl(input[index].constraint, depth + 1) : nullptr;
        output[index].default_type = input[index].default_type
            ? resolve_impl(input[index].default_type, depth + 1) : nullptr;
    }
    return !failed_;
}

Type* TypeSubstitutionGraph::resolve_impl(Type* type, size_t depth) {
    const auto address = reinterpret_cast<std::uintptr_t>(type);
    if (!type || address < alignof(Type) || address % alignof(Type) != 0) return failure();
    if (failed_) return context_.type_error;
    if (const auto found = nodes_.find(type); found != nodes_.end()) return found->second;
    if (const auto affected = affected_.find(type); affected != affected_.end() && !affected->second) {
        nodes_.emplace(type, type);
        return type;
    }
    if (depth > 512 || nodes_.size() >= (1u << 20)) return failure();
    switch (type->kind) {
        case TYPE_VOID: case TYPE_NULL: case TYPE_BOOL: case TYPE_INT: case TYPE_FLOAT:
        case TYPE_STRING: case TYPE_ANY: case TYPE_BYTES: case TYPE_OBJECT:
        case TYPE_NEVER: case TYPE_UNKNOWN: case TYPE_ERROR:
            nodes_.emplace(type, type);
            return type;
        case TYPE_VAR: {
            if (!resolving_variables_.insert(type).second) return failure();
            Type* replacement = this->replacement(type);
            // Replacement values belong to the supplied environment, not the
            // template being traversed. Applying that environment to itself
            // would capture unrelated parameters or expand self bindings.
            if (!replacement && type->as.var.resolved && type->as.var.resolved != type)
                replacement = resolve_impl(type->as.var.resolved, depth + 1);
            if (!replacement) replacement = type;
            if (replacement != type) {
                if (type->flags & TYPE_FLAG_NULLABLE) replacement = type_nullable(&context_, replacement);
                if (replacement && (type->flags & TYPE_FLAG_CONST)) replacement = type_const(&context_, replacement);
            }
            resolving_variables_.erase(type);
            if (!replacement) return failure();
            nodes_.emplace(type, replacement);
            return replacement;
        }
        default: break;
    }

    auto* result = type_alloc(&context_, type->kind);
    if (!result) return failure();
    const auto identity = result->id;
    *result = *type;
    result->id = identity;
    // Publish the construction anchor before any outgoing edge is traversed.
    // A recursive reference reuses this node; source nodes remain immutable.
    nodes_.emplace(type, result);
    switch (type->kind) {
        case TYPE_TASK:
            if (!type->as.task.result_type) return failure();
            result->as.task.result_type = resolve_impl(type->as.task.result_type, depth + 1);
            break;
        case TYPE_ARRAY:
            if (!type->as.array.element_type) return failure();
            result->as.array.element_type = resolve_impl(type->as.array.element_type, depth + 1);
            break;
        case TYPE_FUNCTION: {
            const auto& source = type->as.function; auto& target = result->as.function;
            if (!source.return_type || !references(target.param_types, source.param_types, source.param_count, depth) ||
                !parameters(target.type_params, source.type_params, source.type_param_count, depth)) return failure();
            target.return_type = resolve_impl(source.return_type, depth + 1);
            break;
        }
        case TYPE_STRUCT: {
            const auto& source = type->as.structure; auto& target = result->as.structure;
            target.fields = copy(source.fields, source.field_count);
            if (failed_) return failure();
            for (size_t index = 0; index < source.field_count; ++index) {
                if (!source.fields[index].type) return failure();
                target.fields[index].type = resolve_impl(source.fields[index].type, depth + 1);
            }
            target.methods = copy(source.methods, source.method_count);
            if (failed_) return failure();
            for (size_t index = 0; index < source.method_count; ++index) {
                if (!source.methods || !source.methods[index].name ||
                    !source.methods[index].name_length ||
                    !source.methods[index].function_type) return failure();
                target.methods[index].function_type =
                    resolve_impl(source.methods[index].function_type, depth + 1);
            }
            if (!parameters(target.type_params, source.type_params, source.type_param_count, depth) ||
                !references(target.applied_args, source.applied_args, source.applied_arg_count, depth) ||
                !references(target.implemented_interfaces, source.implemented_interfaces, source.implemented_interface_count, depth) ||
                !references(target.checked_enum_constructors, source.checked_enum_constructors, source.checked_enum_constructor_count, depth)) return failure();
            break;
        }
        case TYPE_INTERFACE: {
            const auto& source = type->as.interface_type; auto& target = result->as.interface_type;
            target.methods = copy(source.methods, source.method_count);
            target.fields = copy(source.fields, source.field_count);
            if (failed_) return failure();
            for (size_t index = 0; index < source.method_count; ++index) {
                if (!source.methods[index].return_type ||
                    !references(target.methods[index].param_types, source.methods[index].param_types,
                        source.methods[index].param_count, depth)) return failure();
                target.methods[index].return_type = resolve_impl(source.methods[index].return_type, depth + 1);
            }
            for (size_t index = 0; index < source.field_count; ++index) {
                if (!source.fields[index].type) return failure();
                target.fields[index].type = resolve_impl(source.fields[index].type, depth + 1);
            }
            if (!references(target.base_interfaces, source.base_interfaces, source.base_count, depth) ||
                !references(target.applied_args, source.applied_args, source.applied_arg_count, depth) ||
                !parameters(target.type_params, source.type_params, source.type_param_count, depth)) return failure();
            target.generic_abi = source.generic_abi || source.type_param_count || source.applied_arg_count;
            break;
        }
        case TYPE_UNION:
            if (!references(result->as.union_type.variants, type->as.union_type.variants,
                type->as.union_type.variant_count, depth)) return failure();
            break;
        case TYPE_POINTER:
            if (!type->as.pointer.pointee_type) return failure();
            result->as.pointer.pointee_type = resolve_impl(type->as.pointer.pointee_type, depth + 1);
            break;
        case TYPE_REFERENCE:
            if (!type->as.reference.referenced_type) return failure();
            result->as.reference.referenced_type = resolve_impl(type->as.reference.referenced_type, depth + 1);
            break;
        case TYPE_ALIAS:
            if (!type->as.alias.aliased_type || !parameters(result->as.alias.type_params,
                type->as.alias.type_params, type->as.alias.type_param_count, depth)) return failure();
            result->as.alias.aliased_type = resolve_impl(type->as.alias.aliased_type, depth + 1);
            break;
        default: return failure();
    }
    if (failed_) return context_.type_error;
    const auto same_references = [](Type* const* left, Type* const* right, size_t count) {
        for (size_t index = 0; index < count; ++index)
            if (left[index] != right[index]) return false;
        return true;
    };
    const auto same_parameters = [](const TypeParam* left, const TypeParam* right, size_t count) {
        for (size_t index = 0; index < count; ++index)
            if (left[index].constraint != right[index].constraint ||
                left[index].default_type != right[index].default_type) return false;
        return true;
    };
    const auto same_methods = [](const TypeStructMethod* left,
                                 const TypeStructMethod* right, size_t count) {
        for (size_t index = 0; index < count; ++index) {
            if (left[index].name != right[index].name ||
                left[index].name_length != right[index].name_length ||
                left[index].function_type != right[index].function_type) return false;
        }
        return true;
    };
    bool unchanged = false;
    switch (type->kind) {
        case TYPE_TASK: unchanged = result->as.task.result_type == type->as.task.result_type; break;
        case TYPE_ARRAY: unchanged = result->as.array.element_type == type->as.array.element_type; break;
        case TYPE_FUNCTION:
            unchanged = result->as.function.return_type == type->as.function.return_type &&
                same_references(result->as.function.param_types, type->as.function.param_types, type->as.function.param_count) &&
                same_parameters(result->as.function.type_params, type->as.function.type_params, type->as.function.type_param_count);
            break;
        case TYPE_STRUCT:
            unchanged = same_references(result->as.structure.applied_args, type->as.structure.applied_args, type->as.structure.applied_arg_count) &&
                same_methods(result->as.structure.methods, type->as.structure.methods, type->as.structure.method_count) &&
                same_references(result->as.structure.implemented_interfaces, type->as.structure.implemented_interfaces, type->as.structure.implemented_interface_count) &&
                same_references(result->as.structure.checked_enum_constructors, type->as.structure.checked_enum_constructors, type->as.structure.checked_enum_constructor_count) &&
                same_parameters(result->as.structure.type_params, type->as.structure.type_params, type->as.structure.type_param_count);
            for (size_t index = 0; unchanged && index < type->as.structure.field_count; ++index)
                unchanged = result->as.structure.fields[index].type == type->as.structure.fields[index].type;
            break;
        case TYPE_INTERFACE:
            unchanged = result->as.interface_type.generic_abi == type->as.interface_type.generic_abi &&
                same_references(result->as.interface_type.base_interfaces, type->as.interface_type.base_interfaces, type->as.interface_type.base_count) &&
                same_references(result->as.interface_type.applied_args, type->as.interface_type.applied_args, type->as.interface_type.applied_arg_count) &&
                same_parameters(result->as.interface_type.type_params, type->as.interface_type.type_params, type->as.interface_type.type_param_count);
            for (size_t index = 0; unchanged && index < type->as.interface_type.method_count; ++index)
                unchanged = result->as.interface_type.methods[index].return_type == type->as.interface_type.methods[index].return_type &&
                    result->as.interface_type.methods[index].is_variadic == type->as.interface_type.methods[index].is_variadic &&
                    same_references(result->as.interface_type.methods[index].param_types, type->as.interface_type.methods[index].param_types, type->as.interface_type.methods[index].param_count);
            for (size_t index = 0; unchanged && index < type->as.interface_type.field_count; ++index)
                unchanged = result->as.interface_type.fields[index].type == type->as.interface_type.fields[index].type;
            break;
        case TYPE_UNION: unchanged = same_references(result->as.union_type.variants, type->as.union_type.variants, type->as.union_type.variant_count); break;
        case TYPE_POINTER: unchanged = result->as.pointer.pointee_type == type->as.pointer.pointee_type; break;
        case TYPE_REFERENCE: unchanged = result->as.reference.referenced_type == type->as.reference.referenced_type; break;
        case TYPE_ALIAS:
            unchanged = result->as.alias.aliased_type == type->as.alias.aliased_type &&
                same_parameters(result->as.alias.type_params, type->as.alias.type_params, type->as.alias.type_param_count);
            break;
        default: break;
    }
    if (unchanged) {
        nodes_[type] = type;
        return type;
    }
    return result;
}

Type* type_substitute(TypeContext* ctx, Type* type, const TypeSubstitution* subst) {
    if (!ctx || !type || !subst || !subst->count) return type;
    TypeSubstitutionGraph graph(*ctx, *subst);
    return graph.resolve(type);
}

// ============================================================================
// Instantiation Cache
// ============================================================================

#define INSTANTIATION_CACHE_BUCKETS 64

static size_t instantiation_cache_hash(Type* generic_type, Type** type_args, size_t arg_count) {
    // Simple hash combining generic type pointer and type argument pointers
    size_t hash = (size_t)generic_type;
    for (size_t i = 0; i < arg_count; i++) {
        hash = (hash * 31) + (size_t)type_args[i];
    }
    return hash;
}

bool type_instantiation_cache_init(TypeContext* ctx) {
    if (!ctx || !ctx->arena) {
        return false;
    }

    ctx->instantiation_cache = static_cast<TypeInstantiationCache*>(
        arena_alloc(ctx->arena, sizeof(TypeInstantiationCache)));
    if (!ctx->instantiation_cache) {
        return false;
    }

    ctx->instantiation_cache->buckets = static_cast<TypeInstantiationCacheEntry**>(arena_alloc(
        ctx->arena, INSTANTIATION_CACHE_BUCKETS * sizeof(TypeInstantiationCacheEntry*)));
    if (!ctx->instantiation_cache->buckets) {
        return false;
    }

    memset(reinterpret_cast<void*>(ctx->instantiation_cache->buckets), 0,
           INSTANTIATION_CACHE_BUCKETS * sizeof(TypeInstantiationCacheEntry*));
    ctx->instantiation_cache->bucket_count = INSTANTIATION_CACHE_BUCKETS;
    ctx->instantiation_cache->entry_count = 0;

    return true;
}

void type_instantiation_cache_clear(TypeContext* ctx) {
    if (!ctx || !ctx->instantiation_cache) {
        return;
    }

    // Just reset buckets - arena handles memory
    memset(reinterpret_cast<void*>(ctx->instantiation_cache->buckets), 0,
           ctx->instantiation_cache->bucket_count * sizeof(TypeInstantiationCacheEntry*));
    ctx->instantiation_cache->entry_count = 0;
}

void type_instantiation_cache_stats(TypeContext* ctx, size_t* hit_count, size_t* entry_count) {
    if (!ctx || !ctx->instantiation_cache) {
        if (hit_count) {
            *hit_count = 0;
        }
        if (entry_count) {
            *entry_count = 0;
        }
        return;
    }
    // Note: We don't track hit_count currently, would need a counter
    if (hit_count) {
        *hit_count = 0;
    }
    if (entry_count) {
        *entry_count = ctx->instantiation_cache->entry_count;
    }
}

static Type* instantiation_cache_lookup(TypeContext* ctx, Type* generic_type, Type** type_args,
                                        size_t arg_count) {
    if (!ctx || !ctx->instantiation_cache) {
        return nullptr;
    }

    size_t const hash = instantiation_cache_hash(generic_type, type_args, arg_count);
    size_t const bucket = hash % ctx->instantiation_cache->bucket_count;

    TypeInstantiationCacheEntry const* entry = ctx->instantiation_cache->buckets[bucket];
    while (entry) {
        if (entry->generic_type == generic_type && entry->arg_count == arg_count) {
            bool match = true;
            for (size_t i = 0; i < arg_count; i++) {
                if (entry->type_args[i] != type_args[i]) {
                    match = false;
                    break;
                }
            }
            if (match) {
                return entry->instantiated_type;
            }
        }
        entry = entry->next;
    }
    return nullptr;
}

static void instantiation_cache_insert(TypeContext* ctx, Type* generic_type, Type** type_args,
                                       size_t arg_count, Type* instantiated_type) {
    if (!ctx || !ctx->instantiation_cache) {
        return;
    }

    // Initialize cache if not done yet
    if (!ctx->instantiation_cache->buckets) {
        type_instantiation_cache_init(ctx);
        if (!ctx->instantiation_cache->buckets) {
            return;
        }
    }

    TypeInstantiationCacheEntry* entry = static_cast<TypeInstantiationCacheEntry*>(
        arena_alloc(ctx->arena, sizeof(TypeInstantiationCacheEntry)));
    if (!entry) {
        return;
    }

    entry->generic_type = generic_type;
    entry->arg_count = arg_count;
    entry->instantiated_type = instantiated_type;

    // Copy type args
    entry->type_args = static_cast<Type**>(arena_alloc(ctx->arena, arg_count * sizeof(Type*)));
    if (!entry->type_args) {
        return;
    }
    memcpy(reinterpret_cast<void*>(entry->type_args), reinterpret_cast<const void*>(type_args),
           arg_count * sizeof(Type*));

    size_t const hash = instantiation_cache_hash(generic_type, type_args, arg_count);
    size_t const bucket = hash % ctx->instantiation_cache->bucket_count;

    entry->next = ctx->instantiation_cache->buckets[bucket];
    ctx->instantiation_cache->buckets[bucket] = entry;
    ctx->instantiation_cache->entry_count++;
}

bool CheckedParameterEnvironment::prove(TypeContext* context, const Type* value, const Type* required,
               ProofState& state) const {
    if (!context || !value || !required) return false;
    const auto prove_operand = [&](auto&& self, QualifiedTypeView actual,
                                   QualifiedTypeView target) -> bool {
        if (!context || !actual.type || !target.type || !state.remaining || state.active.size() >= 256)
            return false;
        --state.remaining;
        const Type* value = actual.type;
        const Type* required = target.type;
        const ProofKey key{value->kind == TYPE_VAR ? value->as.var.origin : value,
            required->kind == TYPE_VAR ? required->as.var.origin : required, actual.flags, target.flags};
        if (std::find(state.active.begin(), state.active.end(), key) != state.active.end()) return false;
        state.active.push_back(key);
        struct Restore { ProofState& state; ~Restore() { state.active.pop_back(); } } restore{state};
        if (required->kind == TYPE_ANY || required->kind == TYPE_UNKNOWN) return true;
        if ((actual.flags & TYPE_FLAG_NULLABLE) && !(target.flags & TYPE_FLAG_NULLABLE)) return false;
        if (required->kind == TYPE_UNION) {
            if (!required->as.union_type.variant_count || required->as.union_type.variant_count > (1u << 20) ||
                !required->as.union_type.variants) return false;
            for (size_t index = 0; index < required->as.union_type.variant_count; ++index) {
                if (!state.remaining) return false;
                auto component = qualified_type_view(required->as.union_type.variants[index]);
                component.flags |= target.flags & TYPE_FLAG_NULLABLE;
                if (!self(self, actual, component)) return false;
            }
            return true;
        }
        if (value->kind == TYPE_INTERFACE && required->kind == TYPE_INTERFACE) {
            const auto& bases = value->as.interface_type;
            if (bases.base_count > (1u << 20) || (bases.base_count && !bases.base_interfaces)) return false;
            for (size_t index = 0; index < bases.base_count; ++index) {
                if (!state.remaining) return false;
                --state.remaining;
                if (!bases.base_interfaces[index]) return false;
            }
            if (value == required) return true;
            for (size_t index = 0; index < bases.base_count; ++index) {
                if (!state.remaining) return false;
                if (self(self, qualified_type_view(bases.base_interfaces[index]), target)) return true;
            }
            return false;
        }
        if (value->kind != TYPE_VAR)
            return required->kind != TYPE_VAR && terminal_constraint_satisfied(context, actual, target);
        const auto* variable = value->as.var.origin;
        if (!variable || variable->kind != TYPE_VAR || variable->as.var.origin != variable) return false;
        if (required->kind == TYPE_VAR && required->as.var.origin == variable) return true;
        if (const auto found = bounds_.find(variable); found != bounds_.end()) {
            const auto bound = qualified_type_view(found->second);
            if (!bound.type) return false;
            if (bound.type->kind == TYPE_UNION) {
                const auto& values = bound.type->as.union_type;
                if (!values.variant_count || values.variant_count > (1u << 20) || !values.variants) return false;
                for (size_t index = 0; index < values.variant_count; ++index) {
                    if (!state.remaining) return false;
                    auto component = qualified_type_view(values.variants[index]);
                    component.flags |= bound.flags & TYPE_FLAG_NULLABLE;
                    if (self(self, component, target)) return true;
                }
                return false;
            }
            return self(self, bound, target);
        }
        return false;
    };
    return prove_operand(prove_operand, qualified_type_view(value), qualified_type_view(required));
}

CheckedParameterEnvironment::CheckedParameterEnvironment(std::span<const CheckedParameterBound> facts) {
    if (facts.size()>(1u<<20)) {valid_=false;return;}
    for (const auto& fact:facts) {
        if (!fact.variable || !fact.constraint || fact.variable->kind!=TypeKind::TYPE_VAR ||
            fact.variable->as.var.origin!=fact.variable) {valid_=false;return;}
        const auto [entry,inserted]=bounds_.emplace(fact.variable,fact.constraint);
        if (!inserted && !type_equal(entry->second,fact.constraint)) {valid_=false;return;}
    }
}

bool CheckedParameterEnvironment::satisfies(TypeContext* context,const Type* value,const Type* required) const {
        if (!valid_) return false;
        ProofState state;
        return prove(context,value,required,state);
    }

Type* type_instantiate(TypeContext* ctx, Type* generic_type, Type** type_args, size_t arg_count,
                      std::span<const CheckedParameterBound> assumptions) { // NOLINT(readability-function-size): generic instantiation couples validation, substitution, and cache ownership.
    if (!ctx || !generic_type) {
        return ctx ? ctx->type_error : nullptr;
    }

    const bool is_struct = generic_type->kind == TYPE_STRUCT;
    const bool is_interface = generic_type->kind == TYPE_INTERFACE;
    const bool is_alias = generic_type->kind == TYPE_ALIAS;
    if (!is_struct && !is_interface && !is_alias) {
        return ctx->type_error;
    }

    if (!(generic_type->flags & TYPE_FLAG_GENERIC)) {
        // Not a generic type, return as-is
        return generic_type;
    }

    TypeParam const* type_params = nullptr;
    size_t param_count = 0;
    if (is_struct) {
        type_params = generic_type->as.structure.type_params;
        param_count = generic_type->as.structure.type_param_count;
    } else if (is_interface) {
        type_params = generic_type->as.interface_type.type_params;
        param_count = generic_type->as.interface_type.type_param_count;
    } else {
        type_params = generic_type->as.alias.type_params;
        param_count = generic_type->as.alias.type_param_count;
    }

    // Support default type parameters: if fewer args provided, fill from defaults
    std::vector<Type*> effective_args_storage;
    Type** effective_args = type_args;
    size_t effective_count = arg_count;

    if (arg_count < param_count) {
        // Check if remaining parameters have defaults
        for (size_t i = arg_count; i < param_count; i++) {
            if (!type_params[i].default_type) {
                // Missing type argument with no default
                return ctx->type_error;
            }
        }

        // Build effective args array with defaults filled in
        effective_args_storage.resize(param_count);
        effective_args = effective_args_storage.data();

        for (size_t i = 0; i < param_count; i++) {
            if (i < arg_count) {
                effective_args[i] = type_args[i];
            } else {
                Type* default_type = type_params[i].default_type;
                // Defaults may reference an earlier parameter (`U = T`).
                // Materialize that reference against the already resolved
                // prefix instead of carrying the generic variable into the
                // concrete application.
                if (default_type && i > 0) {
                    std::vector<const char*> prefix_names(i);
                    std::vector<size_t> prefix_lengths(i);
                    for (size_t prefix_index = 0; prefix_index < i; ++prefix_index) {
                        prefix_names[prefix_index] = type_params[prefix_index].name;
                        prefix_lengths[prefix_index] = type_params[prefix_index].name_length;
                    }
                    TypeSubstitution const* prefix_substitution = type_substitution_create(
                        ctx, prefix_names.data(), prefix_lengths.data(), effective_args, i);
                    if (!prefix_substitution) {
                        return ctx->type_error;
                    }
                    default_type = type_substitute(ctx, default_type, prefix_substitution);
                }
                effective_args[i] = default_type;
            }
        }
        effective_count = param_count;
    } else if (arg_count > param_count) {
        // Too many type arguments
        return ctx->type_error;
    }

    const CheckedParameterEnvironment environment(assumptions);
    if (!environment.valid()) return ctx->type_error;
    // Validate assumptions before any instantiation-cache lookup.
    for (size_t i = 0; i < effective_count; i++) {
        Type const* constraint = type_params[i].constraint;
        if (constraint) {
            if (!environment.satisfies(ctx, effective_args[i], constraint)) {
                // Record detailed constraint error for the caller to surface
                ctx->last_constraint_error.has_error = true;

                char type_str[128] = {0};
                char constraint_str[128] = {0};
                type_to_string(effective_args[i], type_str, sizeof(type_str));
                type_to_string(constraint, constraint_str, sizeof(constraint_str));

                const char* param_name = type_params[i].name;
                const char* generic_name = generic_type->as.alias.name;
                if (is_struct) {
                    generic_name = generic_type->as.structure.name;
                } else if (is_interface) {
                    generic_name = generic_type->as.interface_type.name;
                }

                snprintf(ctx->last_constraint_error.message,
                         sizeof(ctx->last_constraint_error.message),
                         "Type '%s' does not satisfy constraint '%s' for parameter '%s' of generic "
                         "type '%s'",
                         type_str, constraint_str, param_name ? param_name : "?",
                         generic_name ? generic_name : "?");

                return ctx->type_error;
            }
        }
    }

    // Check cache first
    Type* cached = instantiation_cache_lookup(ctx, generic_type, effective_args, effective_count);
    // Do not reuse a partially substituted generic shell. Older resolution
    // paths can populate the cache before the complete field graph is
    // available; returning that shell leaks `$T` into concrete callers.
    bool cached_enum_metadata_matches = true;
    if (!is_alias && is_struct && generic_type->as.structure.enum_declaration) {
        cached_enum_metadata_matches = cached && cached->kind == TYPE_STRUCT &&
            cached->as.structure.checked_enum_constructor_count ==
                generic_type->as.structure.checked_enum_constructor_count &&
            (generic_type->as.structure.checked_enum_constructor_count == 0 ||
             (generic_type->as.structure.checked_enum_constructors &&
              cached->as.structure.checked_enum_constructors));
        for (size_t index = 0;
             cached_enum_metadata_matches &&
             index < generic_type->as.structure.checked_enum_constructor_count;
             ++index) {
            Type* const source_constructor =
                generic_type->as.structure.checked_enum_constructors[index];
            Type* const cached_constructor = cached->as.structure.checked_enum_constructors[index];
            if (source_constructor == generic_type) {
                cached_enum_metadata_matches = cached_constructor == cached;
            } else {
                cached_enum_metadata_matches = source_constructor &&
                    source_constructor->kind == TYPE_FUNCTION && cached_constructor &&
                    cached_constructor->kind == TYPE_FUNCTION &&
                    cached_constructor->as.function.type_param_count == 0 &&
                    cached_constructor->as.function.return_type == cached;
            }
        }
    }
    if (!is_alias && cached && !type_has_unresolved_vars(cached) &&
        cached_enum_metadata_matches) {
        return cached;
    }

    // Build substitution map
    std::vector<const char*> param_names(param_count);
    std::vector<size_t> param_lengths(param_count);

    for (size_t i = 0; i < param_count; i++) {
        param_names[i] = type_params[i].name;
        param_lengths[i] = type_params[i].name_length;
    }

    TypeSubstitution const* subst =
        type_substitution_create(ctx, param_names.data(), param_lengths.data(), effective_args,
                                 effective_count);
    if (!subst) {
        return ctx->type_error;
    }

    // Substitute and cache result
    Type* result = is_alias
                       ? type_substitute(ctx, generic_type->as.alias.aliased_type, subst)
                       : type_substitute(ctx, generic_type, subst);
    if (result && result != ctx->type_error) {
        if (is_struct && (result == generic_type || (result->flags & TYPE_FLAG_GENERIC))) {
            TypeStruct const specialized = result->as.structure;
            result = type_struct(ctx, specialized.name, specialized.name_length,
                                 specialized.fields, specialized.field_count);
            if (result && specialized.method_count > 0) {
                if (!specialized.methods) return ctx->type_error;
                auto* methods = static_cast<TypeStructMethod*>(arena_alloc(
                    ctx->arena, specialized.method_count * sizeof(TypeStructMethod)));
                if (!methods) return ctx->type_error;
                memcpy(methods, specialized.methods,
                       specialized.method_count * sizeof(TypeStructMethod));
                result->as.structure.methods = methods;
                result->as.structure.method_count = specialized.method_count;
            }
            if (result) result->as.structure.definition_declaration = generic_type->as.structure.definition_declaration;
            if (result && generic_type->as.structure.defining_module_path &&
                !type_struct_set_defining_module(
                    ctx, result, generic_type->as.structure.defining_module_path)) {
                return ctx->type_error;
            }
            if (result && generic_type->as.structure.has_declaration_offset &&
                !type_struct_set_declaration_offset(
                    result, generic_type->as.structure.declaration_offset)) {
                return ctx->type_error;
            }
        }
        if (is_interface && (result == generic_type || (result->flags & TYPE_FLAG_GENERIC))) {
            result = type_interface(ctx, result->as.interface_type.name,
                                    result->as.interface_type.name_length,
                                    result->as.interface_type.methods,
                                    result->as.interface_type.method_count,
                                    result->as.interface_type.fields,
                                    result->as.interface_type.field_count,
                                    result->as.interface_type.base_interfaces,
                                    result->as.interface_type.base_count,
                                    result->as.interface_type.decl);
            if (result && generic_type->as.interface_type.defining_module_path &&
                !type_interface_set_defining_module(
                    ctx, result, generic_type->as.interface_type.defining_module_path)) {
                return ctx->type_error;
            }
            if (result && generic_type->as.interface_type.has_declaration_offset &&
                !type_interface_set_declaration_offset(
                    result, generic_type->as.interface_type.declaration_offset)) {
                return ctx->type_error;
            }
        }
        if (is_interface && result && result->kind == TYPE_INTERFACE) {
            result->as.interface_type.type_params = generic_type->as.interface_type.type_params;
            result->as.interface_type.type_param_count =
                generic_type->as.interface_type.type_param_count;
            if (effective_count > 0) {
                Type** applied_args = static_cast<Type**>(
                    arena_alloc(ctx->arena, effective_count * sizeof(Type*)));
                if (!applied_args) return ctx->type_error;
                memcpy(reinterpret_cast<void*>(applied_args), reinterpret_cast<const void*>(effective_args),
                       effective_count * sizeof(Type*));
                result->as.interface_type.applied_args = applied_args;
                result->as.interface_type.applied_arg_count = effective_count;
            }
            result->as.interface_type.generic_abi = true;
        }
        if (is_struct && result && result->kind == TYPE_STRUCT) {
            result->as.structure.enum_declaration = generic_type->as.structure.enum_declaration;
            result->as.structure.type_params = generic_type->as.structure.type_params;
            result->as.structure.type_param_count =
                generic_type->as.structure.type_param_count;
            Type** applied_args = static_cast<Type**>(
                arena_alloc(ctx->arena, effective_count * sizeof(Type*)));
            if (!applied_args) {
                return ctx->type_error;
            }
            memcpy(reinterpret_cast<void*>(applied_args), reinterpret_cast<const void*>(effective_args),
                   effective_count * sizeof(Type*));
            result->as.structure.applied_args = applied_args;
            result->as.structure.applied_arg_count = effective_count;

            if (generic_type->as.structure.enum_declaration &&
                generic_type->as.structure.checked_enum_constructor_count) {
                const auto constructor_count =
                    generic_type->as.structure.checked_enum_constructor_count;
                if (constructor_count != generic_type->as.structure.enum_declaration->variant_count ||
                    !generic_type->as.structure.checked_enum_constructors ||
                    constructor_count > SIZE_MAX / sizeof(Type*)) return ctx->type_error;
                auto** constructors = static_cast<Type**>(
                    arena_alloc(ctx->arena, constructor_count * sizeof(Type*)));
                if (!constructors) return ctx->type_error;
                for (size_t index = 0; index < constructor_count; ++index) {
                    Type* const source_constructor =
                        generic_type->as.structure.checked_enum_constructors[index];
                    if (!source_constructor) return ctx->type_error;
                    if (source_constructor == generic_type) {
                        constructors[index] = result;
                        continue;
                    }
                    if (source_constructor->kind != TYPE_FUNCTION ||
                        source_constructor->as.function.type_param_count != param_count) {
                        return ctx->type_error;
                    }
                    std::vector<Type*> parameters(source_constructor->as.function.param_count);
                    for (size_t parameter = 0; parameter < parameters.size(); ++parameter) {
                        parameters[parameter] = type_substitute(
                            ctx, source_constructor->as.function.param_types[parameter], subst);
                        if (!parameters[parameter] || parameters[parameter] == ctx->type_error)
                            return ctx->type_error;
                    }
                    Type* specialized = type_function(
                        ctx, parameters.data(), parameters.size(), result,
                        source_constructor->as.function.is_variadic);
                    if (!specialized) return ctx->type_error;
                    type_function_set_min_arity(
                        specialized, source_constructor->as.function.min_arity);
                    constructors[index] = specialized;
                }
                result->as.structure.checked_enum_constructors = constructors;
                result->as.structure.checked_enum_constructor_count = constructor_count;
            }

            // Generic struct instantiation must retain the interface ownership
            // registered on the generic declaration. Without substituting and
            // copying these interfaces, `Counter<int>` loses its
            // `Transform<int>` implementation and cannot be converted to the
            // corresponding generic interface at module or union boundaries.
            auto const implemented_interfaces =
                vj::TypeView{generic_type}.struct_implemented_interfaces();
            for (const Type* implemented : implemented_interfaces) {
                Type* specialized =
                    type_substitute(ctx, const_cast<Type*>(implemented), subst);
                if (!type_struct_add_interface(ctx, result, specialized)) {
                    return ctx->type_error;
                }
            }
        }
        if (!is_alias && !type_has_unresolved_vars(result)) {
            instantiation_cache_insert(ctx, generic_type, effective_args, effective_count, result);
        }
    }

    return result;
}

Type* type_instantiate(TypeContext* ctx, Type* generic_type,
                       std::span<Type* const> type_args) {
    return type_instantiate(ctx, generic_type,
                            const_cast<Type**>(type_args.data()), type_args.size());
}

bool type_is_generic(const Type* type) {
    if (!type) {
        return false;
    }
    return (type->flags & TYPE_FLAG_GENERIC) != 0;
}

static bool terminal_constraint_satisfied(TypeContext* ctx, QualifiedTypeView actual, QualifiedTypeView target) {
    const Type* type = actual.type;
    const Type* constraint = target.type;
    if (!ctx || !type || !constraint) {
        return false;
    }

    const bool constraint_nullable = (target.flags & TYPE_FLAG_NULLABLE) != 0;

    // Handle interface constraints
    if (constraint->kind == TYPE_INTERFACE) {
        // Check if constraint is a built-in interface that primitives can satisfy
        const std::string_view interface_name = vj::TypeView(constraint).name();
        size_t const name_len = interface_name.size();

        // Check if primitive types satisfy built-in interfaces by name
        if (type_is_primitive(type)) {
            // int, float, string are Comparable
            if (name_len == 10 && interface_name == "Comparable") {
                return type->kind == TYPE_INT || type->kind == TYPE_FLOAT ||
                       type->kind == TYPE_STRING;
            }

            // int, string are Hashable
            if (name_len == 8 && interface_name == "Hashable") {
                return type->kind == TYPE_INT || type->kind == TYPE_STRING;
            }

            // int, string, bool are Equatable
            if (name_len == 9 && interface_name == "Equatable") {
                return type->kind == TYPE_INT || type->kind == TYPE_STRING ||
                       type->kind == TYPE_BOOL;
            }

            // Primitive types don't satisfy other interfaces
            return false;
        }

        // If type is a struct, check if it implements the interface
        if (type->kind == TYPE_STRUCT) {
            // First check explicit impl registration
            if (type_struct_implements(type, constraint)) {
                return true;
            }
            // Fall back to structural matching against the type's method set.
            return type_struct_implements_interface_basic(constraint, type);
        }

        // Other types don't implement interfaces
        return false;
    }

    // A nominal bound includes both its declaration and applied arguments.
    if (constraint->kind == TYPE_STRUCT) {
        if (type->kind != TYPE_STRUCT) {
            return false;
        }

        if (constraint_nullable) {
            actual.flags &= ~TYPE_FLAG_NULLABLE;
            target.flags &= ~TYPE_FLAG_NULLABLE;
        }
        return type_struct_same_declaration(type, constraint) && equal_operands(actual, target);
    }

    // Handle primitive type constraints
    if (type_is_primitive(constraint)) {
        return type->kind == constraint->kind;
    }

    // An unsupported or erroneous requirement cannot authorize execution.
    return false;
}

bool type_satisfies_constraint(TypeContext* ctx, const Type* type, const Type* constraint) {
    const CheckedParameterEnvironment environment(std::span<const CheckedParameterBound>{});
    return environment.satisfies(ctx, type, constraint);
}

TypeParam* type_struct_type_params(const Type* type) {
    if (!type || type->kind != TYPE_STRUCT) {
        return nullptr;
    }
    return const_cast<TypeParam*>(vj::TypeView(type).struct_type_parameters().data());
}

size_t type_struct_type_param_count(const Type* type) {
    if (!type || type->kind != TYPE_STRUCT) {
        return 0;
    }
    return vj::TypeView(type).struct_type_parameters().size();
}

bool type_struct_add_interface(TypeContext* ctx, Type* struct_type, Type* interface_type) {
    if (!ctx || !struct_type || !interface_type) {
        return false;
    }
    if (struct_type->kind != TYPE_STRUCT) {
        return false;
    }
    if (interface_type->kind != TYPE_INTERFACE) {
        return false;
    }

    // Check if interface is already registered
    for (size_t i = 0; i < struct_type->as.structure.implemented_interface_count; i++) {
        if (struct_type->as.structure.implemented_interfaces[i] == interface_type) {
            return true;  // Already registered
        }
    }

    // A relation array must share the target Type's arena lifetime. A local
    // alias can resolve to a foreign node, so spelling/symbol-table membership
    // is not an ownership proof. Existing relations above require no write.
    bool target_owned = false;
    const auto address = reinterpret_cast<uintptr_t>(struct_type);
    for (const ArenaBlock* block = ctx->arena ? ctx->arena->current : nullptr;
         block; block = block->next) {
        const auto begin = reinterpret_cast<uintptr_t>(block->memory);
        if (address >= begin && address - begin <= block->used &&
            sizeof(Type) <= block->used - (address - begin)) {
            target_owned = true;
            break;
        }
    }
    if (!target_owned) return false;

    // Allocate or expand the interfaces array
    size_t const new_count = struct_type->as.structure.implemented_interface_count + 1;
    Type** new_interfaces = static_cast<Type**>(arena_alloc(ctx->arena, new_count * sizeof(Type*)));
    if (!new_interfaces) {
        return false;
    }

    // Copy existing interfaces
    if (struct_type->as.structure.implemented_interface_count > 0) {
        memcpy(reinterpret_cast<void*>(new_interfaces),
               reinterpret_cast<const void*>(struct_type->as.structure.implemented_interfaces),
               struct_type->as.structure.implemented_interface_count * sizeof(Type*));
    }

    // Add new interface
    new_interfaces[new_count - 1] = interface_type;
    struct_type->as.structure.implemented_interfaces = new_interfaces;
    struct_type->as.structure.implemented_interface_count = new_count;

    return true;
}

bool type_struct_add_method(TypeContext* ctx, Type* struct_type, const char* name,
                            size_t name_length, Type* function_type) {
    const Type* resolved_function = function_type ? type_resolve(function_type) : nullptr;
    if (!ctx || !ctx->arena || !struct_type || struct_type->kind != TYPE_STRUCT ||
        !name || name_length == 0 || !function_type ||
        !resolved_function || resolved_function->kind != TYPE_FUNCTION) {
        return false;
    }
    const auto address = reinterpret_cast<uintptr_t>(struct_type);
    bool target_owned = false;
    for (const ArenaBlock* block = ctx->arena->current; block; block = block->next) {
        const auto begin = reinterpret_cast<uintptr_t>(block->memory);
        if (address >= begin && address - begin <= block->used &&
            sizeof(Type) <= block->used - (address - begin)) {
            target_owned = true;
            break;
        }
    }
    if (!target_owned) return false;

    TypeStruct& structure = struct_type->as.structure;
    for (size_t index = 0; index < structure.method_count; ++index) {
        const TypeStructMethod& existing = structure.methods[index];
        if (existing.name_length == name_length && existing.name &&
            memcmp(existing.name, name, name_length) == 0 &&
            existing.function_type == function_type) {
            return true;
        }
    }
    if (structure.method_count >= SIZE_MAX / sizeof(TypeStructMethod)) return false;
    auto* methods = static_cast<TypeStructMethod*>(arena_alloc(
        ctx->arena, (structure.method_count + 1) * sizeof(TypeStructMethod)));
    if (!methods) return false;
    if (structure.method_count > 0) {
        memcpy(methods, structure.methods,
               structure.method_count * sizeof(TypeStructMethod));
    }
    auto* owned_name = static_cast<char*>(arena_alloc(ctx->arena, name_length + 1));
    if (!owned_name) return false;
    memcpy(owned_name, name, name_length);
    owned_name[name_length] = '\0';
    methods[structure.method_count] = {owned_name, name_length, function_type};
    structure.methods = methods;
    structure.method_count++;
    return true;
}

static bool type_interface_inheritance_contains(const Type* candidate,
                                                const Type* target,
                                                std::vector<const Type*>& visited) {
    if (!candidate || !target || candidate->kind != TYPE_INTERFACE ||
        target->kind != TYPE_INTERFACE) return false;
    const auto candidate_view = vj::TypeView(candidate);
    const auto target_view = vj::TypeView(target);
    if (candidate == target ||
        (candidate_view.interface_declaration() && target_view.interface_declaration() &&
         candidate_view.interface_declaration() == target_view.interface_declaration()) ||
        (!candidate_view.name().empty() && candidate_view.name() == target_view.name())) return true;
    if (std::find(visited.begin(), visited.end(), candidate) != visited.end()) return false;
    visited.push_back(candidate);
    for (const Type* base : candidate_view.interface_bases())
        if (type_interface_inheritance_contains(base, target, visited)) return true;
    return false;
}

static bool type_struct_implements_method_set(const Type* struct_type,
                                              const Type* interface_type,
                                              std::vector<const Type*>& visited) {
    if (!struct_type || struct_type->kind != TYPE_STRUCT ||
        !interface_type || interface_type->kind != TYPE_INTERFACE) return false;
    if (std::find(visited.begin(), visited.end(), interface_type) != visited.end()) return true;
    visited.push_back(interface_type);

    const auto structure = vj::TypeView(struct_type);
    const auto interface = vj::TypeView(interface_type);
    for (const TypeInterfaceMethod& required : interface.interface_methods()) {
        if (!required.name || required.name_length == 0 || !required.return_type ||
            (required.param_count > 0 && !required.param_types)) return false;

        const TypeStructMethod* implementation = nullptr;
        for (const TypeStructMethod& candidate : structure.struct_methods()) {
            if (!candidate.name || candidate.name_length != required.name_length ||
                memcmp(candidate.name, required.name, required.name_length) != 0) continue;
            // The runtime builds vtables by qualified method name, so overloads
            // with the same name cannot select a unique implementation.
            if (implementation) return false;
            implementation = &candidate;
        }
        if (!implementation) return false;

        const Type* signature_type = type_resolve(implementation->function_type);
        const auto* signature = signature_type && signature_type->kind == TYPE_FUNCTION
            ? &signature_type->as.function : nullptr;
        if (!signature || signature->type_param_count != 0 ||
            signature->is_variadic != required.is_variadic || !signature->return_type ||
            !type_equal(signature->return_type, required.return_type)) return false;

        size_t parameter_offset = 0;
        if (signature->param_count == required.param_count + 1) {
            const Type* receiver = signature->param_types
                ? type_resolve(signature->param_types[0]) : nullptr;
            if (!receiver || !vj::semantic::type_struct_same_declaration(receiver, struct_type))
                return false;
            const auto receiver_args = vj::TypeView(receiver).struct_applied_arguments();
            const auto struct_args = structure.struct_applied_arguments();
            if (receiver_args.size() != struct_args.size()) return false;
            for (size_t index = 0; index < receiver_args.size(); ++index)
                if (!type_equal(receiver_args[index], struct_args[index])) return false;
            parameter_offset = 1;
        } else if (signature->param_count != required.param_count) {
            return false;
        }
        if (signature->param_count > 0 && !signature->param_types) return false;
        for (size_t index = 0; index < required.param_count; ++index) {
            if (!type_equal(signature->param_types[index + parameter_offset],
                            required.param_types[index])) return false;
        }
    }

    for (const Type* base : interface.interface_bases())
        if (!type_struct_implements_method_set(struct_type, base, visited)) return false;
    return true;
}

bool type_struct_implements(const Type* struct_type, const Type* interface_type) {
    if (!struct_type || struct_type->kind != TYPE_STRUCT ||
        !interface_type || interface_type->kind != TYPE_INTERFACE) return false;

    // Explicit conformance also satisfies the base interfaces it inherits.
    const auto implemented_interfaces = vj::TypeView(struct_type).struct_implemented_interfaces();
    for (const Type* impl : implemented_interfaces) {
        std::vector<const Type*> visited;
        if (type_interface_inheritance_contains(impl, interface_type, visited)) return true;
    }

    const auto interface = vj::TypeView(interface_type);
    if (interface.interface_methods().empty() && interface.interface_bases().empty()) return false;

    std::vector<const Type*> visited;
    return type_struct_implements_method_set(struct_type, interface_type, visited);
}

// ============================================================================
// Type Modifiers
// ============================================================================

Type* type_nullable(TypeContext* ctx, Type* base) {
    if (!ctx || !base) {
        return nullptr;
    }

    // Create a copy with nullable flag
    Type* type = type_alloc(ctx, base->kind);
    if (!type) {
        return nullptr;
    }

    *type = *base;
    type->id = ctx->next_type_id - 1;  // Already incremented
    type->flags |= TYPE_FLAG_NULLABLE;

    return type;
}

Type* type_const(TypeContext* ctx, Type* base) {
    if (!ctx || !base) {
        return nullptr;
    }

    // Create a copy with const flag
    Type* type = type_alloc(ctx, base->kind);
    if (!type) {
        return nullptr;
    }

    *type = *base;
    type->id = ctx->next_type_id - 1;
    type->flags |= TYPE_FLAG_CONST;

    return type;
}

// ============================================================================
// Type Queries
// ============================================================================

bool type_is_primitive(const Type* type) {
    if (!type) {
        return false;
    }
    switch (type->kind) {
        case TYPE_VOID:
        case TYPE_NULL:
        case TYPE_BOOL:
        case TYPE_INT:
        case TYPE_FLOAT:
        case TYPE_STRING:
            return true;
        default:
            return false;
    }
}

bool type_is_numeric(const Type* type) {
    if (!type) {
        return false;
    }
    return type->kind == TYPE_INT || type->kind == TYPE_FLOAT;
}

bool type_is_nullable(const Type* type) {
    if (!type) {
        return false;
    }
    return (type->flags & TYPE_FLAG_NULLABLE) != 0;
}

bool type_is_const(const Type* type) {
    if (!type) {
        return false;
    }
    return (type->flags & TYPE_FLAG_CONST) != 0;
}

bool type_is_function(const Type* type) {
    if (!type) {
        return false;
    }
    return type->kind == TYPE_FUNCTION;
}

bool type_is_array(const Type* type) {
    if (!type) {
        return false;
    }
    return type->kind == TYPE_ARRAY;
}

bool type_is_struct(const Type* type) {
    if (!type) {
        return false;
    }
    return type->kind == TYPE_STRUCT;
}

bool type_is_union(const Type* type) {
    if (!type) {
        return false;
    }
    return type->kind == TYPE_UNION;
}

bool type_is_pointer(const Type* type) {
    if (!type) {
        return false;
    }
    return type->kind == TYPE_POINTER;
}

bool type_is_reference(const Type* type) {
    if (!type) {
        return false;
    }
    return type->kind == TYPE_REFERENCE;
}

bool type_is_var(const Type* type) {
    if (!type) {
        return false;
    }
    return type->kind == TYPE_VAR;
}

bool type_is_resolved(const Type* type) {
    if (!type) {
        return false;
    }
    if (type->kind == TYPE_VAR) {
        return type->as.var.resolved != nullptr;
    }
    return type->kind != TYPE_UNKNOWN;
}

bool type_is_error(const Type* type) {
    if (!type) {
        return false;
    }
    return type->kind == TYPE_ERROR;
}

bool type_is_unknown(const Type* type) {
    if (!type) {
        return false;
    }
    Type const* resolved = type_resolve(const_cast<Type*>(type));
    return resolved->kind == TYPE_UNKNOWN;
}

// ============================================================================
// Type Comparison
// ============================================================================

struct EqualityPair final {
    const Type* left;
    const Type* right;
    uint32_t left_flags;
    uint32_t right_flags;
    bool operator==(const EqualityPair&) const = default;
};

static thread_local std::vector<EqualityPair> g_type_equal_stack;

// Operands and their effective qualifiers were checked by type_equal.
static bool type_equal_impl(const Type* a, const Type* b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
        case TYPE_VOID:
        case TYPE_NULL:
        case TYPE_BOOL:
        case TYPE_INT:
        case TYPE_FLOAT:
        case TYPE_STRING:
        case TYPE_BYTES:
        case TYPE_ANY:
        case TYPE_OBJECT:
        case TYPE_NEVER:
        case TYPE_UNKNOWN:
        case TYPE_ERROR:
            return true;  // Primitives are equal if kind matches

        case TYPE_TASK:
            return type_equal(a->as.task.result_type, b->as.task.result_type);

        case TYPE_ARRAY:
            if (a->as.array.size != b->as.array.size) {
                return false;
            }
            return type_equal(a->as.array.element_type, b->as.array.element_type);

        case TYPE_FUNCTION:
            if (a->as.function.param_count != b->as.function.param_count) {
                return false;
            }
            if (a->as.function.is_variadic != b->as.function.is_variadic) {
                return false;
            }
            if (a->as.function.min_arity != b->as.function.min_arity) {
                return false;
            }
            if (!type_equal(a->as.function.return_type, b->as.function.return_type)) {
                return false;
            }
            for (size_t i = 0; i < a->as.function.param_count; i++) {
                if (!type_equal(a->as.function.param_types[i], b->as.function.param_types[i])) {
                    return false;
                }
            }
            return true;

        case TYPE_STRUCT: {
            const auto& left = a->as.structure;
            const auto& right = b->as.structure;
            if (left.applied_arg_count != right.applied_arg_count) return false;
            for (size_t index = 0; index < left.applied_arg_count; ++index) {
                if (!type_equal(left.applied_args[index], right.applied_args[index])) return false;
            }
            if (type_struct_has_owner(a) || type_struct_has_owner(b)) {
                // Nominal declarations are the identity boundary. Packed
                // interfaces and promoted source may materialize the same
                // declaration into different arenas; once their authenticated
                // owner and applied arguments match, field graph pointers
                // are representation details rather than a second type.
                return type_struct_same_declaration(a, b);
            }
            return type_struct_signature_equal(vj::TypeView{a}, vj::TypeView{b});
        }

        case TYPE_UNION:
            // Union equality: same variants in same order
            if (a->as.union_type.variant_count != b->as.union_type.variant_count) {
                return false;
            }
            for (size_t i = 0; i < a->as.union_type.variant_count; i++) {
                if (!type_equal(a->as.union_type.variants[i], b->as.union_type.variants[i])) {
                    return false;
                }
            }
            return true;

        case TYPE_POINTER:
            if (a->as.pointer.is_mutable != b->as.pointer.is_mutable) {
                return false;
            }
            return type_equal(a->as.pointer.pointee_type, b->as.pointer.pointee_type);

        case TYPE_REFERENCE:
            if (a->as.reference.is_mutable != b->as.reference.is_mutable) {
                return false;
            }
            return type_equal(a->as.reference.referenced_type, b->as.reference.referenced_type);

        case TYPE_VAR:
            // Unresolved type variables are equal only if same variable
            return a->as.var.origin && a->as.var.origin == b->as.var.origin;

        case TYPE_ALIAS:
            // Type aliases should have been resolved above
            // If we get here, both are unresolved aliases - compare by name
            if (a->as.alias.name_length != b->as.alias.name_length) {
                return false;
            }
            if (a->as.alias.name && b->as.alias.name) {
                return strncmp(a->as.alias.name, b->as.alias.name, a->as.alias.name_length) == 0;
            }
            return a->as.alias.name == b->as.alias.name;

        case TYPE_INTERFACE:
            // Interface types are equal if they have the same name
            return vj::TypeView{a}.name() == vj::TypeView{b}.name();
    }

    return false;
}

static bool equal_operands(QualifiedTypeView left, QualifiedTypeView right) {
    if (!left.type || !right.type || left.flags != right.flags) return false;
    const Type* a = left.type;
    const Type* b = right.type;
    if ((a->kind == TYPE_STRUCT && !type_struct_application_valid(a)) ||
        (b->kind == TYPE_STRUCT && !type_struct_application_valid(b))) return false;
    if (a == b) return true;

    // Most semantic comparisons are between already-resolved scalar types or
    // between different non-recursive categories.  Those cases cannot enter
    // an alias/type-variable cycle and do not need the thread-local recursion
    // guard or a temporary pair allocation.  Keep the recursive path below
    // for aliases, variables, and structural types where cycle protection is
    // part of the equality contract.
    const auto recursive_kind = [](TypeKind kind) {
        return kind == TYPE_ALIAS || kind == TYPE_VAR || kind == TYPE_TASK ||
               kind == TYPE_ARRAY || kind == TYPE_FUNCTION || kind == TYPE_STRUCT ||
               kind == TYPE_UNION || kind == TYPE_POINTER || kind == TYPE_REFERENCE ||
               kind == TYPE_INTERFACE;
    };
    const bool a_recursive = recursive_kind(a->kind);
    const bool b_recursive = recursive_kind(b->kind);
    if (!a_recursive && !b_recursive) {
        return a->kind == b->kind;
    }

    const EqualityPair pair{a, b, left.flags, right.flags};
    for (const auto& active : g_type_equal_stack) {
        if (active == pair) {
            // Recursive structural types are equal until a deeper field
            // proves a mismatch. Returning true here terminates cycles such
            // as Node { next: Node? } without treating pointer identity as
            // the type contract.
            return true;
        }
    }
    g_type_equal_stack.push_back(pair);
    struct RestorePair { ~RestorePair() { g_type_equal_stack.pop_back(); } } restore;
    return type_equal_impl(a, b);
}

bool type_equal(const Type* a, const Type* b) {
    if (!a || !b) return a == b;
    return equal_operands(qualified_type_view(a), qualified_type_view(b));
}

/** Check structural method-set conformance, including inherited interfaces. */
static bool type_struct_implements_interface_basic(const Type* interface_type,
                                                   const Type* struct_type) {
    if (!interface_type || !struct_type) {
        return false;
    }
    if (interface_type->kind != TYPE_INTERFACE || struct_type->kind != TYPE_STRUCT) {
        return false;
    }
    if (!type_struct_implements(struct_type, interface_type)) {
        return false;
    }

    auto const interface_view = vj::TypeView{interface_type};
    auto const interface_bases = interface_view.interface_bases();

    // Check base interfaces recursively
    for (const Type* base : interface_bases) {
        if (!type_struct_implements_interface_basic(base, struct_type)) {
            return false;
        }
    }

    return true;
}

static bool type_accepts_null(const Type* type) {
    if (!type) {
        return false;
    }
    if (type_is_nullable(type)) {
        return true;
    }

    if (type->kind == TYPE_VAR && type->as.var.resolved) {
        return type_accepts_null(type->as.var.resolved);
    }
    if (type->kind == TYPE_ALIAS && type->as.alias.aliased_type) {
        return type_accepts_null(type->as.alias.aliased_type);
    }
    if (type->kind == TYPE_UNION) {
        for (size_t i = 0; i < type->as.union_type.variant_count; ++i) {
            const Type* variant = type->as.union_type.variants[i];
            if (variant && variant->kind == TYPE_NULL) {
                return true;
            }
        }
    }
    return false;
}

bool type_compatible(const Type* target, const Type* source) { // NOLINT(readability-function-size): compatibility is one exhaustive semantic type relation.
    if (!target || !source) {
        return false;
    }

    // Check the nullable wrapper before resolving aliases.  Resolving a
    // nullable alias can expose its underlying union and otherwise discard
    // the nullable flag that makes `null` assignable here.
    if (source->kind == TYPE_NULL) {
        if (type_accepts_null(target)) {
            return true;
        }
    }

    // Exact match
    if (type_equal(target, source)) {
        return true;
    }

    // Resolve TYPE_VAR chains iteratively (cycle-safe via type_resolve limit).
    {
        const Type* rt = type_resolve(const_cast<Type*>(target));
        const Type* rs = type_resolve(const_cast<Type*>(source));
        if (rt != target || rs != source) {
            return (rt == rs) || type_compatible(rt, rs);
        }
    }

    // any is the gradual top type for *writes*: every concrete value may flow
    // into any. Implicit any -> T is forbidden (Hard shutoff / VJLANG-GRAMMAR-045);
    // use `value as T` or asObject to narrow.
    if (target->kind == TYPE_ANY) {
        return true;
    }
    // object is compatible with itself.
    if (source->kind == TYPE_OBJECT && target->kind == TYPE_OBJECT) {
        return true;
    }

    // Unknown type compatibility (VLDD-002 strict open-object fields):
    // - Unknown as TARGET remains an inference binder.
    // - Unknown as SOURCE is not implicitly assignable to concrete T.
    //   Open-object field reads project as unknown; narrow with `as T`.
    // - Unknown→any and unknown→unknown remain compatible.
    if (target->kind == TYPE_UNKNOWN) {
        return true;
    }
    if (source->kind == TYPE_UNKNOWN) {
        return target->kind == TYPE_ANY;
    }

    // Never is the bottom type: an expression that cannot complete normally
    // is compatible with every expected value type.
    if (source->kind == TYPE_NEVER) {
        return true;
    }

    // Null is compatible with nullable types
    if (source->kind == TYPE_NULL && type_is_nullable(target)) {
        return true;
    }

    // Int is compatible with float (implicit promotion)
    if (target->kind == TYPE_FLOAT && source->kind == TYPE_INT) {
        return true;
    }

    // Nullable compatibility: T is compatible with T?
    if (type_is_nullable(target) && !type_is_nullable(source)) {
        Type* target_base = const_cast<Type*>(target);  // Remove const for temp modification
        uint32_t const orig_flags = target_base->flags;
        target_base->flags &= ~TYPE_FLAG_NULLABLE;
        bool const compatible = type_compatible(target_base, source);
        target_base->flags = orig_flags;
        return compatible;
    }

    // Task result identities are invariant; numeric/container promotions do
    // not turn one scheduled computation into a different completion contract.
    if (target->kind == TYPE_TASK && source->kind == TYPE_TASK)
        return (!type_is_nullable(source) || type_is_nullable(target)) &&
               type_equal(target->as.task.result_type, source->as.task.result_type);

    // Array covariance: [T] is compatible with [any]
    if (target->kind == TYPE_ARRAY && source->kind == TYPE_ARRAY) {
        Type const* source_elem = type_resolve(source->as.array.element_type);
        // VLDD-007: open empty collectors are typed `[unknown]` and adopt the
        // expected `[T]` in assignment/argument contexts. This is container
        // refinement, not scalar unknown→T (VLDD-002 still forbids open-object
        // field reads assigning to concrete T without `as T`).
        if (source_elem && source_elem->kind == TYPE_UNKNOWN) {
            return true;
        }
        return type_compatible(target->as.array.element_type, source->as.array.element_type);
    }

    // Union compatibility: a variant type is compatible with a union containing it
    if (target->kind == TYPE_UNION) {
        // A union source is compatible when every one of its variants is
        // accepted by the target. This is required for aliases such as
        // `int | string` flowing into `(int | string)?`.
        if (source->kind == TYPE_UNION) {
            for (size_t source_index = 0;
                 source_index < source->as.union_type.variant_count; source_index++) {
                bool source_variant_accepted = false;
                for (size_t target_index = 0;
                     target_index < target->as.union_type.variant_count; target_index++) {
                    if (type_compatible(target->as.union_type.variants[target_index],
                                        source->as.union_type.variants[source_index])) {
                        source_variant_accepted = true;
                        break;
                    }
                }
                if (!source_variant_accepted) {
                    return false;
                }
            }
            return true;
        }

        // Check if source is one of the variants
        for (size_t i = 0; i < target->as.union_type.variant_count; i++) {
            if (type_compatible(target->as.union_type.variants[i], source)) {
                return true;
            }
        }
    }

    // Pointer compatibility
    if (target->kind == TYPE_POINTER && source->kind == TYPE_POINTER) {
        // Const pointer accepts mutable pointer
        if (!target->as.pointer.is_mutable && source->as.pointer.is_mutable) {
            return type_compatible(target->as.pointer.pointee_type,
                                   source->as.pointer.pointee_type);
        }
        // Same mutability required for mutable target
        if (target->as.pointer.is_mutable == source->as.pointer.is_mutable) {
            return type_compatible(target->as.pointer.pointee_type,
                                   source->as.pointer.pointee_type);
        }
    }

    // Reference compatibility
    if (target->kind == TYPE_REFERENCE && source->kind == TYPE_REFERENCE) {
        // Const reference accepts mutable reference
        if (!target->as.reference.is_mutable && source->as.reference.is_mutable) {
            return type_compatible(target->as.reference.referenced_type,
                                   source->as.reference.referenced_type);
        }
        // Same mutability required for mutable target
        if (target->as.reference.is_mutable == source->as.reference.is_mutable) {
            return type_compatible(target->as.reference.referenced_type,
                                   source->as.reference.referenced_type);
        }
    }

    // Struct compatibility must preserve named ownership while allowing a generic
    // payload type after substitution to compare with its applied runtime type.
    if (target->kind == TYPE_STRUCT && source->kind == TYPE_STRUCT) {
        if ((type_struct_has_owner(target) || type_struct_has_owner(source)) &&
            !type_struct_same_declaration(target, source)) return false;
        const auto target_view = vj::TypeView{target};
        const auto source_view = vj::TypeView{source};
        const auto target_args = target_view.struct_applied_arguments();
        const auto source_args = source_view.struct_applied_arguments();
        const auto target_fields = target_view.struct_fields();
        const auto source_fields = source_view.struct_fields();
        const auto target_params = target_view.struct_type_parameters();
        if (target_args.empty() && source_args.empty() && target_params.empty() &&
            source_view.struct_type_parameters().empty()) {
            return false;
        }
        const std::string_view target_name = target_view.name();
        const std::string_view source_name = source_view.name();
        if (target_name.empty() || source_name.empty() || target_name != source_name) {
            return false;
        }
        if (!target_args.empty() && !source_args.empty()) {
            if (target_args.size() != source_args.size()) {
                return false;
            }
            for (size_t i = 0; i < target_args.size(); ++i) {
                if (target_args[i] && target_args[i]->kind == TYPE_VAR &&
                    !target_args[i]->as.var.resolved) {
                    continue;
                }
                if (!type_compatible(target_args[i], source_args[i])) {
                    return false;
                }
            }
        }

        // A bare generic target (for example `Box`) denotes the same nominal
        // type as its defaulted/applied source (`Box<int>`). Compare fields
        // after binding unresolved target parameters to the source arguments;
        // otherwise `$T` is compared literally with `int` and valid default
        // generic initializers are rejected.
        if (target_args.empty() && !source_args.empty() &&
            target_params.size() == source_args.size()) {
            if (target_fields.size() != source_fields.size()) {
                return false;
            }
            for (size_t i = 0; i < target_fields.size(); ++i) {
                const TypeField* target_field = &target_fields[i];
                const TypeField* source_field = nullptr;
                for (size_t j = 0; j < source_fields.size(); ++j) {
                    const TypeField* candidate = &source_fields[j];
                    if (target_field->name_length == candidate->name_length &&
                        target_field->name && candidate->name &&
                        strncmp(target_field->name, candidate->name,
                                target_field->name_length) == 0) {
                        source_field = candidate;
                        break;
                    }
                }
                if (!source_field) {
                    return false;
                }

                const Type* target_field_type = type_resolve(target_field->type);
                if (target_field_type && target_field_type->kind == TYPE_VAR &&
                    !target_field_type->as.var.resolved) {
                    size_t parameter_index = target_params.size();
                    for (size_t p = 0; p < target_params.size(); ++p) {
                        const TypeParam* parameter = &target_params[p];
                        if (parameter->name && target_field_type->as.var.name &&
                            parameter->name_length == strlen(target_field_type->as.var.name) &&
                            strncmp(parameter->name, target_field_type->as.var.name,
                                    parameter->name_length) == 0) {
                            parameter_index = p;
                            break;
                        }
                    }
                    if (parameter_index == target_params.size() ||
                        !type_compatible(source_args[parameter_index], source_field->type)) {
                        return false;
                    }
                } else if (!type_compatible(target_field_type, source_field->type)) {
                    return false;
                }
            }
            return true;
        }

        // A generic applied parameter can reach this point as a nominal shell
        // before its declaration fields are materialized. The applied arguments
        // still establish the contract; a bare generic source cannot satisfy a
        // concrete application because doing so would erase payload types for
        // enum constructors such as Result::Ok.
        if (target_fields.empty() && !target_args.empty()) {
            return !source_args.empty();
        }
        if (source_fields.empty() && !source_args.empty()) {
            return true;
        }
        if (target_fields.size() != source_fields.size()) {
            return false;
        }
        for (size_t i = 0; i < target_fields.size(); ++i) {
            const TypeField* target_field = &target_fields[i];
            const TypeField* source_field = nullptr;
            for (size_t j = 0; j < source_fields.size(); ++j) {
                const TypeField* candidate = &source_fields[j];
                if (target_field->name_length == candidate->name_length &&
                    target_field->name && candidate->name &&
                    strncmp(target_field->name, candidate->name,
                            target_field->name_length) == 0) {
                    source_field = candidate;
                    break;
                }
            }
            if (!source_field || !type_compatible(target_field->type, source_field->type)) {
                return false;
            }
        }
        return true;
    }

    // Interface compatibility uses the checked method sets carried by the types.
    if (target->kind == TYPE_INTERFACE && source->kind == TYPE_STRUCT) {
        return type_struct_implements_interface_basic(target, source);
    }

    // Interface-to-interface compatibility (inheritance)
    if (target->kind == TYPE_INTERFACE && source->kind == TYPE_INTERFACE) {
        // Check if source interface extends target interface
        for (const Type* base : vj::TypeView{source}.interface_bases()) {
            if (type_compatible(target, base)) {
                return true;
            }
        }
    }

    // Function type compatibility (for lambdas and function types)
    if (target->kind == TYPE_FUNCTION && source->kind == TYPE_FUNCTION) {
        const TypeFunction* target_fn = &target->as.function;
        const TypeFunction* source_fn = &source->as.function;

        // Parameter count must match (unless variadic)
        if (target_fn->param_count != source_fn->param_count && !target_fn->is_variadic &&
            !source_fn->is_variadic) {
            return false;
        }

        // Check return type compatibility
        // Unknown return type is compatible with any type (for inference)
        if (!type_is_unknown(source_fn->return_type) && !type_is_unknown(target_fn->return_type)) {
            if (!type_compatible(target_fn->return_type, source_fn->return_type)) {
                return false;
            }
        }

        // Check parameter types
        size_t const check_count = target_fn->param_count < source_fn->param_count
                                       ? target_fn->param_count
                                       : source_fn->param_count;
        for (size_t i = 0; i < check_count; i++) {
            // Unknown param type is compatible with any type (for inference)
            if (type_is_unknown(source_fn->param_types[i]) ||
                type_is_unknown(target_fn->param_types[i])) {
                continue;
            }
            // For parameters, use contravariance: target param compatible with source param
            if (!type_compatible(source_fn->param_types[i], target_fn->param_types[i])) {
                return false;
            }
        }

        return true;
    }

    return false;
}

Type* type_common(TypeContext* ctx, const Type* a, const Type* b) {
    if (!ctx || !a || !b) {
        return type_error(ctx);
    }

    // Exact match
    if (type_equal(a, b)) {
        return const_cast<Type*>(a);
    }

    // Numeric promotion
    if (type_is_numeric(a) && type_is_numeric(b)) {
        // Float wins over int
        if (a->kind == TYPE_FLOAT || b->kind == TYPE_FLOAT) {
            return ctx->type_float;
        }
        return ctx->type_int;
    }

    // Null handling
    if (a->kind == TYPE_NULL) {
        return const_cast<Type*>(b);
    }
    if (b->kind == TYPE_NULL) {
        return const_cast<Type*>(a);
    }

    // Unknown is an unbound inference placeholder: the other side wins.
    if (a->kind == TYPE_UNKNOWN) {
        return const_cast<Type*>(b);
    }
    if (b->kind == TYPE_UNKNOWN) {
        return const_cast<Type*>(a);
    }

    // Any absorbs all
    if (a->kind == TYPE_ANY || b->kind == TYPE_ANY) {
        return ctx->type_any;
    }

    // Two open objects share the object type.
    if (a->kind == TYPE_OBJECT && b->kind == TYPE_OBJECT) {
        return ctx->type_object;
    }
    // Mixing an open object with a non-object value is dynamically typed.
    if (a->kind == TYPE_OBJECT || b->kind == TYPE_OBJECT) {
        return ctx->type_any;
    }

    // Arrays remain indexable when their element types differ: merge the
    // element types instead of producing a union of whole array types.
    // This keeps nested literals such as [[1, 2], ["vj"]] usable through
    // two levels of indexing while preserving fixed-size information only
    // when both operands agree on it.
    if (a->kind == TYPE_ARRAY && b->kind == TYPE_ARRAY) {
        Type* left_element = a->as.array.element_type;
        Type* right_element = b->as.array.element_type;
        Type* element = type_common(ctx, left_element, right_element);
        if (element->kind == TYPE_ERROR) {
            Type* variants[2] = {left_element, right_element};
            element = type_union(ctx, variants, 2, nullptr, 0);
        }
        int64_t const size = a->as.array.size == b->as.array.size ? a->as.array.size : -1;
        return type_array(ctx, element, size);
    }

    return type_error(ctx);
}

// ============================================================================
// Type Utilities
// ============================================================================

const char* type_kind_name(TypeKind kind) {
    switch (kind) {
        case TYPE_VOID:
            return "void";
        case TYPE_NULL:
            return "null";
        case TYPE_BOOL:
            return "bool";
        case TYPE_INT:
            return "int";
        case TYPE_FLOAT:
            return "float";
        case TYPE_STRING:
            return "string";
        case TYPE_TASK:
            return "Task";
        case TYPE_BYTES:
            return "Bytes";
        case TYPE_ARRAY:
            return "array";
        case TYPE_FUNCTION:
            return "function";
        case TYPE_STRUCT:
            return "struct";
        case TYPE_INTERFACE:
            return "interface";
        case TYPE_UNION:
            return "union";
        case TYPE_POINTER:
            return "pointer";
        case TYPE_REFERENCE:
            return "reference";
        case TYPE_ANY:
            return "any";
        case TYPE_OBJECT:
            return "object";
        case TYPE_NEVER:
            return "never";
        case TYPE_UNKNOWN:
            return "unknown";
        case TYPE_ERROR:
            return "error";
        case TYPE_VAR:
            return "var";
        case TYPE_ALIAS:
            return "alias";
    }
    return "unknown";
}

size_t type_to_string(const Type* type, char* buffer, size_t size) {
    if (!type || !buffer || size == 0) {
        return 0;
    }

    size_t written = 0;

    switch (type->kind) {
        case TYPE_VOID:
        case TYPE_NULL:
        case TYPE_BOOL:
        case TYPE_INT:
        case TYPE_FLOAT:
        case TYPE_STRING:
        case TYPE_BYTES:
        case TYPE_ANY:
        case TYPE_OBJECT:
        case TYPE_NEVER:
        case TYPE_UNKNOWN:
        case TYPE_ERROR:
            written = snprintf(buffer, size, "%s", type_kind_name(type->kind));
            break;

        case TYPE_TASK: {
            char result[256];
            type_to_string(type->as.task.result_type, result, sizeof(result));
            written = snprintf(buffer, size, "Task<%s>", result);
            break;
        }

        case TYPE_ARRAY: {
            char elem_buf[256];
            type_to_string(type->as.array.element_type, elem_buf, sizeof(elem_buf));
            if (type->as.array.size >= 0) {
                written =
                    snprintf(buffer, size, "[%s; %lld]", elem_buf, (long long)type->as.array.size);
            } else {
                written = snprintf(buffer, size, "[%s]", elem_buf);
            }
            break;
        }

        case TYPE_FUNCTION: {
            size_t pos = 0;
            pos += snprintf(buffer + pos, size - pos, "(");
            for (size_t i = 0; i < type->as.function.param_count; i++) {
                if (i > 0) {
                    pos += snprintf(buffer + pos, size - pos, ", ");
                }
                char param_buf[256];
                type_to_string(type->as.function.param_types[i], param_buf, sizeof(param_buf));
                pos += snprintf(buffer + pos, size - pos, "%s", param_buf);
            }
            if (type->as.function.is_variadic) {
                pos += snprintf(buffer + pos, size - pos, ", ...");
            }
            pos += snprintf(buffer + pos, size - pos, ") -> ");
            char ret_buf[256];
            type_to_string(type->as.function.return_type, ret_buf, sizeof(ret_buf));
            pos += snprintf(buffer + pos, size - pos, "%s", ret_buf);
            written = pos;
            break;
        }

        case TYPE_STRUCT: {
            size_t pos = 0;
            const auto type_view = vj::TypeView(type);
            const std::string_view type_name = type_view.name();
            if (!type_name.empty()) {
                pos = (size_t)snprintf(buffer, size, "%.*s", (int)type_name.size(),
                                       type_name.data());
            } else {
                pos = (size_t)snprintf(buffer, size, "struct");
            }
            const auto applied_args = type_view.struct_applied_arguments();
            if (!applied_args.empty() && pos < size - 1) {
                pos += (size_t)snprintf(buffer + pos, size - pos, "<");
                for (size_t i = 0; i < applied_args.size() && pos < size - 1; i++) {
                    if (i > 0) {
                        pos += (size_t)snprintf(buffer + pos, size - pos, ", ");
                    }
                    if (!applied_args[i] || pos >= size - 1) {
                        pos += (size_t)snprintf(buffer + pos, size - pos, "unknown");
                        continue;
                    }
                    char arg_buf[256];
                    type_to_string(const_cast<Type*>(applied_args[i]), arg_buf, sizeof(arg_buf));
                    pos += (size_t)snprintf(buffer + pos, size - pos, "%s", arg_buf);
                }
                if (pos < size - 1) {
                    pos += (size_t)snprintf(buffer + pos, size - pos, ">");
                }
            }
            written = pos;
            break;
        }

        case TYPE_INTERFACE: {
            size_t pos = 0;
            const auto type_view = vj::TypeView(type);
            const std::string_view type_name = type_view.name();
            if (!type_name.empty()) {
                pos = (size_t)snprintf(buffer, size, "%.*s", (int)type_name.size(),
                                       type_name.data());
            } else {
                pos = (size_t)snprintf(buffer, size, "interface");
            }
            const auto applied_args = type_view.interface_applied_arguments();
            if (!applied_args.empty() && pos < size - 1) {
                pos += (size_t)snprintf(buffer + pos, size - pos, "<");
                for (size_t i = 0; i < applied_args.size() && pos < size - 1; i++) {
                    if (i > 0) {
                        pos += (size_t)snprintf(buffer + pos, size - pos, ", ");
                    }
                    if (!applied_args[i] || pos >= size - 1) {
                        pos += (size_t)snprintf(buffer + pos, size - pos, "unknown");
                        continue;
                    }
                    char arg_buf[256];
                    type_to_string(const_cast<Type*>(applied_args[i]), arg_buf, sizeof(arg_buf));
                    pos += (size_t)snprintf(buffer + pos, size - pos, "%s", arg_buf);
                }
                if (pos < size - 1) {
                    pos += (size_t)snprintf(buffer + pos, size - pos, ">");
                }
            }
            written = pos;
            break;
        }

        case TYPE_UNION: {
            size_t pos = 0;
            for (size_t i = 0; i < type->as.union_type.variant_count; i++) {
                if (i > 0) {
                    pos += snprintf(buffer + pos, size - pos, " | ");
                }
                char var_buf[256];
                type_to_string(type->as.union_type.variants[i], var_buf, sizeof(var_buf));
                pos += snprintf(buffer + pos, size - pos, "%s", var_buf);
            }
            written = pos;
            break;
        }

        case TYPE_POINTER: {
            char pointee_buf[256];
            type_to_string(type->as.pointer.pointee_type, pointee_buf, sizeof(pointee_buf));
            if (type->as.pointer.is_mutable) {
                written = snprintf(buffer, size, "*mut %s", pointee_buf);
            } else {
                written = snprintf(buffer, size, "*%s", pointee_buf);
            }
            break;
        }

        case TYPE_REFERENCE: {
            char target_buf[256];
            type_to_string(type->as.reference.referenced_type, target_buf, sizeof(target_buf));
            if (type->as.reference.is_mutable) {
                written = snprintf(buffer, size, "&mut %s", target_buf);
            } else {
                written = snprintf(buffer, size, "&%s", target_buf);
            }
            break;
        }

        case TYPE_VAR:
            if (type->as.var.resolved) {
                written = type_to_string(type->as.var.resolved, buffer, size);
            } else if (type->as.var.name) {
                written = snprintf(buffer, size, "$%s", type->as.var.name);
            } else {
                written = snprintf(buffer, size, "$%u", type->as.var.id);
            }
            break;

        case TYPE_ALIAS:
            if (type->as.alias.name) {
                written = snprintf(buffer, size, "%.*s", (int)type->as.alias.name_length,
                                   type->as.alias.name);
            } else if (type->as.alias.aliased_type) {
                written = type_to_string(type->as.alias.aliased_type, buffer, size);
            } else {
                written = snprintf(buffer, size, "<unresolved alias>");
            }
            break;
    }

    // Add nullable suffix
    if (type_is_nullable(type) && written < size - 1) {
        buffer[written++] = '?';
        buffer[written] = '\0';
    }

    return written;
}

void type_print(const Type* type) {
    char buffer[512];
    type_to_string(type, buffer, sizeof(buffer));
    printf("%s", buffer);
}

size_t type_size(const Type* type) {
    if (!type) {
        return 0;
    }

    switch (type->kind) {
        case TYPE_TASK:
        case TYPE_BYTES:
            // No legacy native layout is published for the new checked handle.
            return 0;
        case TYPE_VOID:
        case TYPE_NULL:
        case TYPE_NEVER:
            return 0;
        case TYPE_BOOL:
            return 1;
        case TYPE_FLOAT:
        case TYPE_INT:
            return 8;  // 64-bit numeric value
        case TYPE_STRING:
        case TYPE_ARRAY:
            return sizeof(void*) + sizeof(size_t);  // Pointer + count
        case TYPE_FUNCTION:
            return sizeof(void*);  // Function pointer
        case TYPE_STRUCT: {
            size_t total = 0;
            for (const TypeField& field : vj::TypeView(type).struct_fields()) {
                total += type_size(field.type);
            }
            return total;
        }
        case TYPE_UNION: {
            // Union size is the max of all variants plus tag
            size_t max_size = 0;
            for (size_t i = 0; i < type->as.union_type.variant_count; i++) {
                size_t const var_size = type_size(type->as.union_type.variants[i]);
                max_size = std::max(var_size, max_size);
            }
            return sizeof(int) + max_size;  // Tag + max variant size
        }
        case TYPE_POINTER:
        case TYPE_REFERENCE:
            return sizeof(void*);
        case TYPE_INTERFACE:
            // Interface type is a fat pointer (vtable + data pointer)
            return sizeof(void*) * 2;
        case TYPE_ANY:
        case TYPE_OBJECT:
            return sizeof(void*) + sizeof(int);  // Pointer + type tag
        case TYPE_UNKNOWN:
        case TYPE_ERROR:
        case TYPE_VAR:
            return 0;
        case TYPE_ALIAS:
            // Resolve the alias and get size of underlying type
            return type->as.alias.aliased_type ? type_size(type->as.alias.aliased_type) : 0;
    }
    return 0;
}

size_t type_alignment(const Type* type) {
    if (!type) {
        return 1;
    }

    switch (type->kind) {
        case TYPE_TASK:
        case TYPE_BYTES:
            return 1; // Physical layout belongs to the checked runtime owner.
        case TYPE_BOOL:
        case TYPE_VOID:
        case TYPE_NULL:
        case TYPE_NEVER:
            return 1;
        case TYPE_INT:
        case TYPE_FLOAT:
            return 8;
        case TYPE_STRING:
        case TYPE_ARRAY:
        case TYPE_FUNCTION:
        case TYPE_ANY:
        case TYPE_OBJECT:
        case TYPE_POINTER:
        case TYPE_REFERENCE:
        case TYPE_INTERFACE:
            return sizeof(void*);
        case TYPE_STRUCT: {
            size_t max_align = 1;
            for (const TypeField& field : vj::TypeView(type).struct_fields()) {
                size_t const align = type_alignment(field.type);
                max_align = std::max(align, max_align);
            }
            return max_align;
        }
        case TYPE_UNION: {
            size_t max_align = sizeof(int);  // Tag alignment
            for (size_t i = 0; i < type->as.union_type.variant_count; i++) {
                size_t const align = type_alignment(type->as.union_type.variants[i]);
                max_align = std::max(align, max_align);
            }
            return max_align;
        }
        case TYPE_UNKNOWN:
        case TYPE_ERROR:
        case TYPE_VAR:
            return 1;
        case TYPE_ALIAS:
            // Resolve the alias and get alignment of underlying type
            return type->as.alias.aliased_type ? type_alignment(type->as.alias.aliased_type) : 1;
    }
    return 1;
}

// ============================================================================
// Type Inference Support
// ============================================================================

bool type_var_resolve(Type* type_var, Type* resolved) {
    if (!type_var || type_var->kind != TYPE_VAR) {
        return false;
    }

    // Already resolved to same type
    if (type_var->as.var.resolved == resolved) {
        return true;
    }

    // Already resolved to different type
    if (type_var->as.var.resolved != nullptr) {
        return type_equal(type_var->as.var.resolved, resolved);
    }

    // Cycle prevention: walk the resolved chain of 'resolved' and ensure
    // it does not lead back to type_var, which would create an infinite loop.
    {
        Type const* chain = resolved;
        int limit = 1024;
        while (chain && chain->kind == TYPE_VAR && chain->as.var.resolved && --limit > 0) {
            if (chain == type_var) {
                return false;  // Would form a cycle
            }
            chain = chain->as.var.resolved;
        }
        if (chain == type_var) {
            return false;  // Chain ends at type_var itself
        }
    }

    type_var->as.var.resolved = resolved;
    return true;
}

Type* type_resolve(Type* type) {
    if (!type) {
        return nullptr;
    }

    // Iteration limit guards against type cycles (e.g. alias/var loops).
    int limit = 1024;
    while (type && --limit > 0) {
        if (type->kind == TYPE_VAR && type->as.var.resolved) {
            type = type->as.var.resolved;
            continue;
        }
        if (type->kind == TYPE_ALIAS && type->as.alias.aliased_type) {
            type = type->as.alias.aliased_type;
            continue;
        }
        break;
    }

    return type;
}

bool type_has_unresolved_vars(const Type* type) {
    if (!type) return false;
    std::vector<const Type*> pending{type};
    std::unordered_set<const Type*> visited;
    while (!pending.empty()) {
        const Type* current = pending.back(); pending.pop_back();
        if (!current) return true;
        std::unordered_set<const Type*> transparent;
        while (current->kind == TYPE_ALIAS || current->kind == TYPE_VAR) {
            if (!transparent.insert(current).second) return true;
            current = current->kind == TYPE_ALIAS
                ? current->as.alias.aliased_type : current->as.var.resolved;
            if (!current) return true;
        }
        if (!visited.insert(current).second) continue;
        if (visited.size() > (1U << 20)) return true;
        switch (current->kind) {
            case TYPE_TASK: pending.push_back(current->as.task.result_type); break;
            case TYPE_ARRAY: pending.push_back(current->as.array.element_type); break;
            case TYPE_POINTER: pending.push_back(current->as.pointer.pointee_type); break;
            case TYPE_REFERENCE: pending.push_back(current->as.reference.referenced_type); break;
            case TYPE_FUNCTION:
                pending.push_back(current->as.function.return_type);
                if (current->as.function.param_count && !current->as.function.param_types) return true;
                for (size_t i = 0; i < current->as.function.param_count; ++i)
                    pending.push_back(current->as.function.param_types[i]);
                break;
            case TYPE_STRUCT:
                if ((current->as.structure.field_count && !current->as.structure.fields) ||
                    (current->as.structure.applied_arg_count && !current->as.structure.applied_args)) return true;
                for (const auto& field : vj::TypeView(current).struct_fields()) pending.push_back(field.type);
                for (size_t i = 0; i < current->as.structure.applied_arg_count; ++i)
                    pending.push_back(current->as.structure.applied_args[i]);
                break;
            case TYPE_INTERFACE: {
                const auto& interface = current->as.interface_type;
                if ((interface.method_count && !interface.methods) || (interface.field_count && !interface.fields) ||
                    (interface.base_count && !interface.base_interfaces) ||
                    (interface.applied_arg_count && !interface.applied_args)) return true;
                for (size_t i = 0; i < interface.method_count; ++i) {
                    const auto& method = interface.methods[i];
                    pending.push_back(method.return_type);
                    if (method.param_count && !method.param_types) return true;
                    for (size_t parameter = 0; parameter < method.param_count; ++parameter)
                        pending.push_back(method.param_types[parameter]);
                }
                for (size_t i = 0; i < interface.field_count; ++i) pending.push_back(interface.fields[i].type);
                for (size_t i = 0; i < interface.base_count; ++i) pending.push_back(interface.base_interfaces[i]);
                for (size_t i = 0; i < interface.applied_arg_count; ++i) pending.push_back(interface.applied_args[i]);
                break;
            }
            case TYPE_UNION:
                if (current->as.union_type.variant_count && !current->as.union_type.variants) return true;
                for (size_t i = 0; i < current->as.union_type.variant_count; ++i)
                    pending.push_back(current->as.union_type.variants[i]);
                break;
            default: break;
        }
    }
    return false;
}

// ============================================================================
// Array Type Utilities
// ============================================================================

Type* type_array_element(const Type* type) {
    if (!type || vj::TypeView(type).kind() != vj::TypeKindEnum::Array) {
        return nullptr;
    }
    return vj::TypeView(type).as_array()->element_type;
}

int64_t type_array_size(const Type* type) {
    if (!type || vj::TypeView(type).kind() != vj::TypeKindEnum::Array) {
        return 0;
    }
    return vj::TypeView(type).as_array()->size;
}

// ============================================================================
// Function Type Utilities
// ============================================================================

Type* type_function_return(const Type* type) {
    if (!type || vj::TypeView(type).kind() != vj::TypeKindEnum::Function) {
        return nullptr;
    }
    return vj::TypeView(type).as_function()->return_type;
}

size_t type_function_param_count(const Type* type) {
    if (!type || vj::TypeView(type).kind() != vj::TypeKindEnum::Function) {
        return 0;
    }
    return vj::TypeView(type).as_function()->param_count;
}

Type* type_function_param(const Type* type, size_t index) {
    if (!type || vj::TypeView(type).kind() != vj::TypeKindEnum::Function) {
        return nullptr;
    }
    auto const params = vj::TypeView(type).function_parameters();
    if (index >= params.size()) {
        return nullptr;
    }
    return const_cast<Type*>(params[index]);
}

bool type_function_is_variadic(const Type* type) {
    if (!type || vj::TypeView(type).kind() != vj::TypeKindEnum::Function) {
        return false;
    }
    return vj::TypeView(type).as_function()->is_variadic;
}

// ============================================================================
// Struct Type Utilities
// ============================================================================

const char* type_struct_name(const Type* type) {
    if (!type || vj::TypeView(type).kind() != vj::TypeKindEnum::Struct) {
        return nullptr;
    }
    return vj::TypeView(type).name().data();
}

size_t type_struct_field_count(const Type* type) {
    if (!type || vj::TypeView(type).kind() != vj::TypeKindEnum::Struct) {
        return 0;
    }
    return vj::TypeView(type).struct_fields().size();
}

const TypeField* type_struct_field(const Type* type, size_t index) {
    if (!type || vj::TypeView(type).kind() != vj::TypeKindEnum::Struct) {
        return nullptr;
    }
    auto const fields = vj::TypeView(type).struct_fields();
    if (index >= fields.size()) {
        return nullptr;
    }
    return &fields[index];
}

const TypeField* type_struct_find_field(const Type* type, const char* name, size_t name_length) {
    if (!type || vj::TypeView(type).kind() != vj::TypeKindEnum::Struct || !name) {
        return nullptr;
    }

    for (const TypeField& field : vj::TypeView(type).struct_fields()) {
        const TypeField* field_ptr = &field;
        if (field.name_length == name_length && strncmp(field.name, name, name_length) == 0) {
            return field_ptr;
        }
    }

    return nullptr;
}

// ============================================================================
// Union Type Utilities
// ============================================================================

size_t type_union_variant_count(const Type* type) {
    if (!type || type->kind != TYPE_UNION) {
        return 0;
    }
    return type->as.union_type.variant_count;
}

Type* type_union_variant(const Type* type, size_t index) {
    if (!type || type->kind != TYPE_UNION) {
        return nullptr;
    }
    if (index >= type->as.union_type.variant_count) {
        return nullptr;
    }
    return type->as.union_type.variants[index];
}

bool type_union_has_variant(const Type* union_type, const Type* variant_type) {
    if (!union_type || union_type->kind != TYPE_UNION || !variant_type) {
        return false;
    }

    for (size_t i = 0; i < union_type->as.union_type.variant_count; i++) {
        if (type_equal(union_type->as.union_type.variants[i], variant_type)) {
            return true;
        }
    }

    return false;
}

// ============================================================================
// Pointer Type Utilities
// ============================================================================

Type* type_pointer_pointee(const Type* type) {
    if (!type || type->kind != TYPE_POINTER) {
        return nullptr;
    }
    return type->as.pointer.pointee_type;
}

bool type_pointer_is_nullable(const Type* type) {
    if (!type || type->kind != TYPE_POINTER) {
        return false;
    }
    return (type->flags & TYPE_FLAG_NULLABLE) != 0;
}

bool type_pointer_is_mutable(const Type* type) {
    if (!type || type->kind != TYPE_POINTER) {
        return false;
    }
    return type->as.pointer.is_mutable;
}

// ============================================================================
// Reference Type Utilities
// ============================================================================

Type* type_reference_target(const Type* type) {
    if (!type || type->kind != TYPE_REFERENCE) {
        return nullptr;
    }
    return type->as.reference.referenced_type;
}

bool type_reference_is_mutable(const Type* type) {
    if (!type || type->kind != TYPE_REFERENCE) {
        return false;
    }
    return type->as.reference.is_mutable;
}

// ============================================================================
// Lambda/Function Type Compatibility
// ============================================================================

bool type_function_compatible(const Type* target, const Type* source) {
    if (!target || !source) {
        return false;
    }

    target = type_resolve(const_cast<Type*>(target));
    source = type_resolve(const_cast<Type*>(source));

    if (target->kind != TYPE_FUNCTION || source->kind != TYPE_FUNCTION) {
        return false;
    }

    // Check parameter count (variadic functions can accept more)
    if (!target->as.function.is_variadic &&
        target->as.function.param_count != source->as.function.param_count) {
        return false;
    }

    // Check return type (must be exactly equal for now - we could add covariance later)
    Type const* target_ret = target->as.function.return_type;
    Type const* source_ret = source->as.function.return_type;
    if (!type_equal(target_ret, source_ret)) {
        return false;
    }

    // Check parameter types (must be exactly equal for now - contravariance would be more complex)
    size_t const check_count = target->as.function.param_count < source->as.function.param_count
                                   ? target->as.function.param_count
                                   : source->as.function.param_count;

    for (size_t i = 0; i < check_count; i++) {
        Type const* target_param = target->as.function.param_types[i];
        Type const* source_param = source->as.function.param_types[i];

        // Parameters must match exactly
        if (!type_equal(target_param, source_param)) {
            return false;
        }
    }

    return true;
}

bool type_function_matches_signature(const Type* func_type, Type** param_types, size_t param_count,
                                     Type* return_type) {
    if (!func_type || func_type->kind != TYPE_FUNCTION) {
        return false;
    }

    func_type = type_resolve(const_cast<Type*>(func_type));

    // Check parameter count
    if (func_type->as.function.param_count != param_count) {
        return false;
    }

    // Check return type
    if (return_type && !type_equal(func_type->as.function.return_type, return_type)) {
        return false;
    }

    // Check parameter types
    if (param_types) {
        for (size_t i = 0; i < param_count; i++) {
            if (!type_equal(func_type->as.function.param_types[i], param_types[i])) {
                return false;
            }
        }
    }

    return true;
}

Type* type_function_generic(TypeContext* ctx, TypeParam* type_params, size_t type_param_count,
                            Type** param_types, size_t param_count, Type* return_type,
                            bool is_variadic) {
    if (!ctx) {
        return nullptr;
    }

    Type* func_type = type_function(ctx, param_types, param_count, return_type, is_variadic);
    if (!func_type) {
        return nullptr;
    }

    // Store type parameters if generic
    if (type_param_count > 0 && type_params) {
        func_type->flags |= TYPE_FLAG_GENERIC;

        // Copy type parameters
        func_type->as.function.type_params =
            static_cast<TypeParam*>(arena_alloc(ctx->arena, type_param_count * sizeof(TypeParam)));
        if (func_type->as.function.type_params) {
            memcpy(func_type->as.function.type_params, type_params,
                   type_param_count * sizeof(TypeParam));
            for (size_t i = 0; i < type_param_count; ++i)
                func_type->as.function.type_params[i].ordinal = static_cast<uint32_t>(i);
            func_type->as.function.type_param_count = type_param_count;
        }
    }

    return func_type;
}

} // namespace vj::semantic
