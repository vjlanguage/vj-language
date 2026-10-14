/**
 * @file type_compat.c
 * @brief Type Compatibility Checking Implementation for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * This file implements comprehensive type compatibility checking.
 */

#include "vj/type.hpp"
#include "vj/type_view.hpp"
using enum TypeKind;
using enum TypeFlags;
#include "vj/arena.hpp"
#include "vj/type_compat.hpp"
#include "vj/token.hpp"
#include "vj/lexer/token_type.hpp"
#include <cstdint>
#include "vj/type_compat_impl.hpp"
using enum CompatLevel;
using enum CoercionKind;
using enum CompatContext;

#include <stdio.h>
#include <string.h>

#define type_compat_init type_compat_init_impl
#define type_compat_init_with_options type_compat_init_with_options_impl
#define type_compat_destroy type_compat_destroy_impl
#define type_compat_reset_stats type_compat_reset_stats_impl
#define type_compat_check type_compat_check_impl
#define type_compat_check_context type_compat_check_context_impl
#define type_compat_assignable type_compat_assignable_impl
#define type_compat_castable type_compat_castable_impl
#define type_compat_equal type_compat_equal_impl
#define type_compat_is_subtype type_compat_is_subtype_impl
#define type_struct_implements_interface type_struct_implements_interface_impl
#define type_compat_is_supertype type_compat_is_supertype_impl
#define type_compat_join type_compat_join_impl
#define type_compat_meet type_compat_meet_impl
#define type_compat_common type_compat_common_impl
#define type_compat_check_array type_compat_check_array_impl
#define type_compat_check_function type_compat_check_function_impl
#define type_compat_check_struct type_compat_check_struct_impl
#define type_compat_get_coercion type_compat_get_coercion_impl
#define type_compat_coercion_safe type_compat_coercion_safe_impl
#define type_compat_coercion_requires_cast type_compat_coercion_requires_cast_impl
#define type_compat_coercion_name type_compat_coercion_name_impl
#define type_compat_is_arithmetic type_compat_is_arithmetic_impl
#define type_compat_is_comparable type_compat_is_comparable_impl
#define type_compat_is_equatable type_compat_is_equatable_impl
#define type_compat_is_logical type_compat_is_logical_impl
#define type_compat_is_indexable type_compat_is_indexable_impl
#define type_compat_is_callable type_compat_is_callable_impl
#define type_compat_is_iterable type_compat_is_iterable_impl
#define type_compat_is_hashable type_compat_is_hashable_impl
#define type_compat_check_binary_op type_compat_check_binary_op_impl
#define type_compat_check_unary_op type_compat_check_unary_op_impl
#define type_compat_level_name type_compat_level_name_impl
#define type_compat_context_name type_compat_context_name_impl
#define type_compat_print_result type_compat_print_result_impl
#define type_compat_print_stats type_compat_print_stats_impl
#define type_compat_result_ok type_compat_result_ok_impl
#define type_compat_result_error type_compat_result_error_impl

namespace vj::semantic {

// ============================================================================
// Internal Helpers
// ============================================================================

/**
 * @brief Resolve type through type variable chains
 */
static const Type* resolve_type(const Type* type) {
    if (!type) {
        return nullptr;
    }
    while (type->kind == TYPE_VAR && type->as.var.resolved) {
        type = type->as.var.resolved;
    }
    return type;
}

static bool type_compat_struct_field_signature_equal(const vj::TypeView& a_view,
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
        const TypeParam* a_type_param = &a_params[i];
        const TypeParam* b_type_param = &b_params[i];
        if (a_type_param->name_length != b_type_param->name_length) {
            return false;
        }
        if ((a_type_param->name == nullptr) != (b_type_param->name == nullptr)) {
            return false;
        }
        if (a_type_param->name &&
            strncmp(a_type_param->name, b_type_param->name, a_type_param->name_length) != 0) {
            return false;
        }
        if (!type_compat_equal(a_type_param->constraint, b_type_param->constraint)) {
            return false;
        }
        if (!type_compat_equal(a_type_param->default_type, b_type_param->default_type)) {
            return false;
        }
    }
    if (a_view.name() != b_view.name()) {
        return false;
    }

    for (size_t i = 0; i < a_fields.size(); i++) {
        const TypeField* a_field = &a_fields[i];
        const TypeField* b_field = nullptr;
        for (size_t j = 0; j < b_fields.size(); j++) {
            const TypeField* candidate = &b_fields[j];
            if (a_field->name_length != candidate->name_length) {
                continue;
            }
            if ((a_field->name == nullptr) != (candidate->name == nullptr)) {
                continue;
            }
            if (a_field->name &&
                strncmp(a_field->name, candidate->name, a_field->name_length) != 0) {
                continue;
            }
            b_field = candidate;
            break;
        }
        if (!b_field) {
            return false;
        }
        if (a_field->is_optional != b_field->is_optional) {
            return false;
        }
        if (a_field->is_readonly != b_field->is_readonly) {
            return false;
        }
        if (!type_compat_equal(a_field->type, b_field->type)) {
            return false;
        }
    }
    return true;
}

/**
 * @brief Check if two types have the same kind (after resolution)
 */
static bool same_kind(const Type* a, const Type* b) {
    a = resolve_type(a);
    b = resolve_type(b);
    if (!a || !b) {
        return false;
    }
    return vj::TypeView(a).kind() == vj::TypeView(b).kind();
}

// ============================================================================
// Option Presets
// ============================================================================

CompatOptions compat_options_default(void) {
    CompatOptions opts = {
        .strict_nullability = true,
        .allow_implicit_any = false,
        .allow_widening = true,
        .allow_narrowing = false,
        .structural_typing = false,
    };
    return opts;
}

CompatOptions compat_options_strict(void) {
    CompatOptions opts = {
        .strict_nullability = true,
        .allow_implicit_any = false,
        .allow_widening = false,
        .allow_narrowing = false,
        .structural_typing = false,
    };
    return opts;
}

CompatOptions compat_options_permissive(void) {
    CompatOptions opts = {
        .strict_nullability = false,
        .allow_implicit_any = true,
        .allow_widening = true,
        .allow_narrowing = true,
        .structural_typing = true,
    };
    return opts;
}

// ============================================================================
// Initialization
// ============================================================================

bool type_compat_init(TypeCompatChecker* checker, TypeContext* types, Arena* arena) {
    return type_compat_init_with_options(checker, types, arena, compat_options_default());
}

bool type_compat_init_with_options(TypeCompatChecker* checker, TypeContext* types, Arena* arena,
                                   CompatOptions options) {
    if (!checker || !types || !arena) {
        return false;
    }

    memset(checker, 0, sizeof(TypeCompatChecker));
    checker->types = types;
    checker->arena = arena;
    checker->options = options;

    return true;
}

void type_compat_destroy(TypeCompatChecker* checker) {
    if (!checker) {
        return;
    }
    memset(checker, 0, sizeof(TypeCompatChecker));
}

void type_compat_reset_stats(TypeCompatChecker* checker) {
    if (!checker) {
        return;
    }
    checker->checks_performed = 0;
    checker->compatible_count = 0;
    checker->incompatible_count = 0;
    checker->coercions_applied = 0;
}

// ============================================================================
// Result Constructors
// ============================================================================

CompatResult type_compat_result_ok(CompatLevel level, CoercionKind coercion) {
    CompatResult result = {
        .level = level,
        .coercion = coercion,
        .requires_cast = type_compat_coercion_requires_cast(coercion),
        .may_lose_data = !type_compat_coercion_safe(coercion),
        .may_fail_runtime = (coercion == COERCE_FROM_ANY),
        .reason = nullptr,
    };
    return result;
}

CompatResult type_compat_result_error(const char* reason) {
    CompatResult result = {
        .level = COMPAT_NONE,
        .coercion = COERCE_NONE,
        .requires_cast = false,
        .may_lose_data = false,
        .may_fail_runtime = false,
        .reason = reason,
    };
    return result;
}

// ============================================================================
// Coercion Properties
// ============================================================================

bool type_compat_coercion_safe(CoercionKind coercion) {
    switch (coercion) {
        case COERCE_NONE:
        case COERCE_INT_TO_FLOAT:
        case COERCE_NULL_TO_NULLABLE:
        case COERCE_TO_NULLABLE:
        case COERCE_TO_ANY:
        case COERCE_NEVER_TO_ANY:
        case COERCE_BOOL_TO_INT:
            return true;

        case COERCE_FLOAT_TO_INT:
        case COERCE_FROM_ANY:
        case COERCE_ARRAY_ELEMENT:
        case COERCE_STRUCT_WIDEN:
        case COERCE_STRING_TO_BOOL:
        case COERCE_INT_TO_BOOL:
            return false;
    }
    return false;
}

bool type_compat_coercion_requires_cast(CoercionKind coercion) {
    switch (coercion) {
        case COERCE_NONE:
        case COERCE_INT_TO_FLOAT:
        case COERCE_NULL_TO_NULLABLE:
        case COERCE_TO_NULLABLE:
        case COERCE_NEVER_TO_ANY:
        case COERCE_BOOL_TO_INT:
            return false;

        case COERCE_TO_ANY:
        case COERCE_FLOAT_TO_INT:
        case COERCE_FROM_ANY:
        case COERCE_ARRAY_ELEMENT:
        case COERCE_STRUCT_WIDEN:
        case COERCE_STRING_TO_BOOL:
        case COERCE_INT_TO_BOOL:
            return true;
    }
    return true;
}

const char* type_compat_coercion_name(CoercionKind coercion) {
    switch (coercion) {
        case COERCE_NONE:
            return "none";
        case COERCE_INT_TO_FLOAT:
            return "int_to_float";
        case COERCE_FLOAT_TO_INT:
            return "float_to_int";
        case COERCE_NULL_TO_NULLABLE:
            return "null_to_nullable";
        case COERCE_TO_NULLABLE:
            return "to_nullable";
        case COERCE_TO_ANY:
            return "to_any";
        case COERCE_FROM_ANY:
            return "from_any";
        case COERCE_ARRAY_ELEMENT:
            return "array_element";
        case COERCE_STRUCT_WIDEN:
            return "struct_widen";
        case COERCE_NEVER_TO_ANY:
            return "never_to_any";
        case COERCE_STRING_TO_BOOL:
            return "string_to_bool";
        case COERCE_INT_TO_BOOL:
            return "int_to_bool";
        case COERCE_BOOL_TO_INT:
            return "bool_to_int";
    }
    return "unknown";
}

// ============================================================================
// Type Equality
// ============================================================================

bool type_compat_equal(const Type* a, const Type* b) {
    a = resolve_type(a);
    b = resolve_type(b);

    if (a == b) {
        return true;
    }
    if (!a || !b) {
        return false;
    }
    auto const a_view = vj::TypeView(a);
    auto const b_view = vj::TypeView(b);
    if (a_view.kind() != b_view.kind()) {
        return false;
    }

    // Check flags (excluding inferred flag)
    uint32_t const mask = ~(uint32_t)TYPE_FLAG_INFERRED;
    if ((a_view.flags() & mask) != (b_view.flags() & mask)) {
        return false;
    }

    switch (static_cast<TypeKind>(a_view.kind())) {
        case TYPE_VOID:
        case TYPE_NULL:
        case TYPE_BOOL:
        case TYPE_INT:
        case TYPE_FLOAT:
        case TYPE_STRING:
        case TYPE_ANY:
        case TYPE_BYTES:
        case TYPE_OBJECT:
        case TYPE_NEVER:
        case TYPE_UNKNOWN:
        case TYPE_ERROR:
            return true;

        case TYPE_TASK:
            return type_equal(a->as.task.result_type, b->as.task.result_type);

        case TYPE_ARRAY:
            if (a_view.as_array()->size != b_view.as_array()->size) {
                return false;
            }
            return type_compat_equal(a_view.as_array()->element_type,
                                     b_view.as_array()->element_type);

        case TYPE_FUNCTION: {
            auto const* a_function = a_view.as_function();
            auto const* b_function = b_view.as_function();
            if (a_function->param_count != b_function->param_count) {
                return false;
            }
            if (a_function->is_variadic != b_function->is_variadic) {
                return false;
            }
            if (a_function->min_arity != b_function->min_arity) {
                return false;
            }
            if (!type_compat_equal(a_function->return_type, b_function->return_type)) {
                return false;
            }
            for (size_t i = 0; i < a_function->param_count; i++) {
                if (!type_compat_equal(a_function->param_types[i],
                                       b_function->param_types[i])) {
                    return false;
                }
            }
            return true;
        }

        case TYPE_STRUCT: {
            return type_compat_struct_field_signature_equal(a_view, b_view);
        }

        case TYPE_VAR:
            // Unresolved type variables are equal only if same ID
            return a_view.var_id() == b_view.var_id();
        default:
            break;
    }

    return false;
}

// ============================================================================
// Type Category Checks
// ============================================================================

bool type_compat_is_arithmetic(const Type* type) {
    type = resolve_type(type);
    if (!type) {
        return false;
    }
    auto const view = vj::TypeView(type);
    return view.kind() == vj::TypeKindEnum::Int || view.kind() == vj::TypeKindEnum::Float;
}

bool type_compat_is_comparable(const Type* type) {
    type = resolve_type(type);
    if (!type) {
        return false;
    }
    switch (vj::TypeView(type).kind()) {
        case vj::TypeKindEnum::Int:
        case vj::TypeKindEnum::Float:
        case vj::TypeKindEnum::String:
            return true;
        default:
            return false;
    }
}

bool type_compat_is_equatable(const Type* type) {
    type = resolve_type(type);
    if (!type) {
        return false;
    }
    switch (vj::TypeView(type).kind()) {
        case vj::TypeKindEnum::Bool:
        case vj::TypeKindEnum::Int:
        case vj::TypeKindEnum::Float:
        case vj::TypeKindEnum::String:
        case vj::TypeKindEnum::Null:
        case vj::TypeKindEnum::Array:
        case vj::TypeKindEnum::Struct:
            return true;
        default:
            return false;
    }
}

bool type_compat_is_logical(const Type* type) {
    type = resolve_type(type);
    if (!type) {
        return false;
    }
    return vj::TypeView(type).kind() == vj::TypeKindEnum::Bool;
}

bool type_compat_is_indexable(const Type* type) {
    type = resolve_type(type);
    if (!type) {
        return false;
    }
    auto const view = vj::TypeView(type);
    return view.kind() == vj::TypeKindEnum::Array || view.kind() == vj::TypeKindEnum::String;
}

bool type_compat_is_callable(const Type* type) {
    type = resolve_type(type);
    if (!type) {
        return false;
    }
    return vj::TypeView(type).kind() == vj::TypeKindEnum::Function;
}

bool type_compat_is_iterable(const Type* type) {
    type = resolve_type(type);
    if (!type) {
        return false;
    }
    auto const view = vj::TypeView(type);
    return view.kind() == vj::TypeKindEnum::Array || view.kind() == vj::TypeKindEnum::String;
}

bool type_compat_is_hashable(const Type* type) {
    type = resolve_type(type);
    if (!type) {
        return false;
    }
    switch (vj::TypeView(type).kind()) {
        case vj::TypeKindEnum::Bool:
        case vj::TypeKindEnum::Int:
        case vj::TypeKindEnum::Float:
        case vj::TypeKindEnum::String:
            return true;
        default:
            return false;
    }
}

// ============================================================================
// Coercion Detection
// ============================================================================

CoercionKind type_compat_get_coercion(TypeCompatChecker* checker, const Type* target,
                                      const Type* source) {
    (void)checker;  // May be used for options in future

    target = resolve_type(target);
    source = resolve_type(source);

    if (!target || !source) {
        return COERCE_NONE;
    }

    // Exact match - no coercion
    if (type_compat_equal(target, source)) {
        return COERCE_NONE;
    }

    // Int to float widening
    auto const target_view = vj::TypeView(target);
    auto const source_view = vj::TypeView(source);
    if (target_view.kind() == vj::TypeKindEnum::Float &&
        source_view.kind() == vj::TypeKindEnum::Int) {
        return COERCE_INT_TO_FLOAT;
    }

    // Float to int narrowing
    if (target_view.kind() == vj::TypeKindEnum::Int &&
        source_view.kind() == vj::TypeKindEnum::Float) {
        return COERCE_FLOAT_TO_INT;
    }

    // Null to nullable
    if (source_view.kind() == vj::TypeKindEnum::Null && type_is_nullable(target)) {
        return COERCE_NULL_TO_NULLABLE;
    }

    // T to T? (adding nullability)
    if (type_is_nullable(target) && !type_is_nullable(source)) {
        // Check if base types are equal
        Type* target_copy = (Type*)target;
        uint32_t const orig_flags = target_copy->flags;
        target_copy->flags &= ~TYPE_FLAG_NULLABLE;
        bool const eq = type_compat_equal(target, source);
        target_copy->flags = orig_flags;
        if (eq) {
            return COERCE_TO_NULLABLE;
        }
    }

    // Never to anything (bottom type)
    if (source_view.kind() == vj::TypeKindEnum::Never) {
        return COERCE_NEVER_TO_ANY;
    }

    // Anything to any
    if (target_view.kind() == vj::TypeKindEnum::Any) {
        return COERCE_TO_ANY;
    }

    // Any to anything else requires an explicit cast (`as T` / asObject).
    if (source_view.kind() == vj::TypeKindEnum::Any) {
        return COERCE_FROM_ANY;
    }

    // Bool to int
    if (target_view.kind() == vj::TypeKindEnum::Int &&
        source_view.kind() == vj::TypeKindEnum::Bool) {
        return COERCE_BOOL_TO_INT;
    }

    // Int to bool (requires cast)
    if (target_view.kind() == vj::TypeKindEnum::Bool &&
        source_view.kind() == vj::TypeKindEnum::Int) {
        return COERCE_INT_TO_BOOL;
    }

    // String to bool (requires cast)
    if (target_view.kind() == vj::TypeKindEnum::Bool &&
        source_view.kind() == vj::TypeKindEnum::String) {
        return COERCE_STRING_TO_BOOL;
    }

    return COERCE_NONE;
}

// ============================================================================
// Subtype Checking
// ============================================================================

bool type_compat_is_subtype(TypeCompatChecker* checker, const Type* target, const Type* source) {
    target = resolve_type(target);
    source = resolve_type(source);

    if (!target || !source) {
        return false;
    }

    auto const target_view = vj::TypeView(target);
    auto const source_view = vj::TypeView(source);

    // Exact equality is subtype
    if (type_compat_equal(target, source)) {
        return true;
    }

    // Never is subtype of everything (bottom type)
    if (source_view.kind() == vj::TypeKindEnum::Never) {
        return true;
    }

    // Everything is subtype of any (top type for runtime values)
    if (target_view.kind() == vj::TypeKindEnum::Any) {
        return true;
    }

    // Null is subtype of any nullable type
    if (source_view.kind() == vj::TypeKindEnum::Null && type_is_nullable(target)) {
        return true;
    }

    // Int is subtype of float (numeric hierarchy)
    if (target_view.kind() == vj::TypeKindEnum::Float &&
        source_view.kind() == vj::TypeKindEnum::Int) {
        return checker->options.allow_widening;
    }

    // T is subtype of T? (non-nullable is subtype of nullable)
    if (type_is_nullable(target) && !type_is_nullable(source)) {
        Type* target_copy = (Type*)target;
        uint32_t const orig_flags = target_copy->flags;
        target_copy->flags &= ~TYPE_FLAG_NULLABLE;
        bool const eq = type_compat_equal(target, source);
        target_copy->flags = orig_flags;
        if (eq) {
            return true;
        }
    }

    // Array covariance: [T] is subtype of [U] if T is subtype of U
    if (target_view.kind() == vj::TypeKindEnum::Array &&
        source_view.kind() == vj::TypeKindEnum::Array) {
        return type_compat_is_subtype(checker, target_view.as_array()->element_type,
                                      source_view.as_array()->element_type);
    }

    // Function subtyping: contravariant params, covariant return
    if (target_view.kind() == vj::TypeKindEnum::Function &&
        source_view.kind() == vj::TypeKindEnum::Function) {
        auto const* target_function = target_view.as_function();
        auto const* source_function = source_view.as_function();
        // Return type is covariant
        if (!type_compat_is_subtype(checker, target_function->return_type,
                                    source_function->return_type)) {
            return false;
        }

        // Parameter count must match (or source variadic)
        if (target_function->param_count != source_function->param_count) {
            return false;
        }

        // Parameters are contravariant
        for (size_t i = 0; i < target_function->param_count; i++) {
            // Note: contravariance - source param is subtype of target param
            if (!type_compat_is_subtype(checker, source_function->param_types[i],
                                        target_function->param_types[i])) {
                return false;
            }
        }
        return true;
    }

    // Struct subtyping (structural if enabled)
    if (checker->options.structural_typing &&
        target_view.kind() == vj::TypeKindEnum::Struct &&
        source_view.kind() == vj::TypeKindEnum::Struct) {
        // Source must have all fields of target with compatible types
        for (const TypeField& target_field_value : target_view.struct_fields()) {
            const TypeField* target_field = &target_field_value;
            const TypeField* source_field =
                type_struct_find_field(source, target_field->name, target_field->name_length);

            if (!source_field) {
                return false;
            }
            if (!type_compat_is_subtype(checker, target_field->type, source_field->type)) {
                return false;
            }
        }
        return true;
    }

    return false;
}

bool type_compat_is_supertype(TypeCompatChecker* checker, const Type* target, const Type* source) {
    return type_compat_is_subtype(checker, source, target); // NOLINT(readability-suspicious-call-argument)
}

// ============================================================================
// Main Compatibility Check
// ============================================================================

CompatResult type_compat_check(TypeCompatChecker* checker, const Type* target, const Type* source) {
    return type_compat_check_context(checker, target, source, COMPAT_CTX_ASSIGNMENT);
}

CompatResult type_compat_check_context(TypeCompatChecker* checker, const Type* target,
                                       const Type* source, CompatContext context) {
    if (!checker) {
        return type_compat_result_error("null checker");
    }

    checker->checks_performed++;

    target = resolve_type(target);
    source = resolve_type(source);

    if (!target || !source) {
        checker->incompatible_count++;
        return type_compat_result_error("null type");
    }
    auto const target_view = vj::TypeView(target);
    auto const source_view = vj::TypeView(source);

    // Error type propagates
    if (target_view.kind() == vj::TypeKindEnum::Error ||
        source_view.kind() == vj::TypeKindEnum::Error) {
        return type_compat_result_ok(COMPAT_EXACT, COERCE_NONE);
    }

    // Unknown type is always compatible (for type inference)
    if (target_view.kind() == vj::TypeKindEnum::Unknown ||
        source_view.kind() == vj::TypeKindEnum::Unknown) {
        return type_compat_result_ok(COMPAT_EXACT, COERCE_NONE);
    }

    // Exact equality
    if (type_compat_equal(target, source)) {
        checker->compatible_count++;
        return type_compat_result_ok(COMPAT_EXACT, COERCE_NONE);
    }

    // Check subtyping
    if (type_compat_is_subtype(checker, target, source)) {
        CoercionKind const coercion = type_compat_get_coercion(checker, target, source);
        if (coercion != COERCE_NONE) {
            checker->coercions_applied++;
        }
        checker->compatible_count++;
        return type_compat_result_ok(COMPAT_SUBTYPE, coercion);
    }

    // Check for coercions
    CoercionKind const coercion = type_compat_get_coercion(checker, target, source);
    if (coercion != COERCE_NONE) {
        bool const requires_cast = type_compat_coercion_requires_cast(coercion);

        // In cast context, explicit casts are allowed
        if (context == COMPAT_CTX_CAST) {
            checker->coercions_applied++;
            checker->compatible_count++;
            return type_compat_result_ok(COMPAT_EXPLICIT_CAST, coercion);
        }

        // In other contexts, check if implicit coercion is allowed
        if (!requires_cast) {
            checker->coercions_applied++;
            checker->compatible_count++;
            return type_compat_result_ok(COMPAT_IMPLICIT_COERCE, coercion);
        }

        // Narrowing requires explicit cast
        if (coercion == COERCE_FLOAT_TO_INT && checker->options.allow_narrowing) {
            checker->coercions_applied++;
            checker->compatible_count++;
            return type_compat_result_ok(COMPAT_EXPLICIT_CAST, coercion);
        }
    }

    // Context-specific checks
    switch (context) {
        case COMPAT_CTX_BINARY_OP:
            // For binary ops, numeric types can be mixed
            if (type_compat_is_arithmetic(target) && type_compat_is_arithmetic(source)) {
                CoercionKind const c = type_compat_get_coercion(checker, target, source);
                checker->compatible_count++;
                return type_compat_result_ok(COMPAT_IMPLICIT_COERCE, c);
            }
            break;

        case COMPAT_CTX_COMPARISON:
            // Comparisons between compatible types
            if (type_compat_is_comparable(target) && type_compat_is_comparable(source)) {
                if (same_kind(target, source)) {
                    checker->compatible_count++;
                    return type_compat_result_ok(COMPAT_EXACT, COERCE_NONE);
                }
                // Int and float can be compared
                if (type_compat_is_arithmetic(target) && type_compat_is_arithmetic(source)) {
                    checker->compatible_count++;
                    return type_compat_result_ok(COMPAT_IMPLICIT_COERCE, COERCE_INT_TO_FLOAT);
                }
            }
            break;

        case COMPAT_CTX_EQUALITY:
            // Equality between same types or null comparisons
            if (type_compat_is_equatable(target) && type_compat_is_equatable(source)) {
                if (same_kind(target, source)) {
                    checker->compatible_count++;
                    return type_compat_result_ok(COMPAT_EXACT, COERCE_NONE);
                }
                // Null can equal nullable types
                if ((target_view.kind() == vj::TypeKindEnum::Null && type_is_nullable(source)) ||
                    (source_view.kind() == vj::TypeKindEnum::Null && type_is_nullable(target))) {
                    checker->compatible_count++;
                    return type_compat_result_ok(COMPAT_IMPLICIT_COERCE, COERCE_NULL_TO_NULLABLE);
                }
            }
            break;

        case COMPAT_CTX_CONDITION:
            // Conditions need to be bool or coercible to bool
            if (target_view.kind() == vj::TypeKindEnum::Bool) {
                // Some languages allow truthy values
                if (source_view.kind() == vj::TypeKindEnum::Int ||
                    source_view.kind() == vj::TypeKindEnum::String ||
                    source_view.kind() == vj::TypeKindEnum::Array) {
                    // This would be truthy coercion, but we're strict by default
                    break;
                }
            }
            break;

        default:
            break;
    }

    // Not compatible
    checker->incompatible_count++;

    // Build reason message
    char target_str[128];
    char source_str[128];
    type_to_string(target, target_str, sizeof(target_str));
    type_to_string(source, source_str, sizeof(source_str));

    // Note: In real implementation, we'd allocate this string in the arena
    static char reason_buf[256];
    snprintf(reason_buf, sizeof(reason_buf), "cannot convert '%s' to '%s'", source_str, target_str);

    return type_compat_result_error(reason_buf);
}

bool type_compat_assignable(TypeCompatChecker* checker, const Type* target, const Type* source) {
    CompatResult const result = type_compat_check(checker, target, source);
    return static_cast<unsigned char>(result.level) > static_cast<unsigned char>(COMPAT_NONE) &&
           !result.requires_cast;
}

bool type_compat_castable(TypeCompatChecker* checker, const Type* target, const Type* source) {
    CompatResult const result = type_compat_check_context(checker, target, source, COMPAT_CTX_CAST);
    return static_cast<unsigned char>(result.level) > static_cast<unsigned char>(COMPAT_NONE);
}

// ============================================================================
// Compound Type Compatibility
// ============================================================================

CompatResult type_compat_check_array(TypeCompatChecker* checker, const Type* target,
                                     const Type* source) {
    target = resolve_type(target);
    source = resolve_type(source);

    if (!checker || !target || !source) {
        return type_compat_result_error("null argument");
    }

    auto const target_view = vj::TypeView(target);
    auto const source_view = vj::TypeView(source);
    if (target_view.kind() != vj::TypeKindEnum::Array ||
        source_view.kind() != vj::TypeKindEnum::Array) {
        return type_compat_result_error("not array types");
    }

    // Check size compatibility
    int64_t const target_size = target_view.as_array()->size;
    int64_t const source_size = source_view.as_array()->size;

    // Fixed-size arrays must match, or target must be dynamic
    if (target_size >= 0 && source_size >= 0 && target_size != source_size) {
        return type_compat_result_error("array size mismatch");
    }

    // Check element type compatibility
    CompatResult const elem_result =
        type_compat_check(checker, target_view.as_array()->element_type,
                          source_view.as_array()->element_type);

    if (elem_result.level == COMPAT_NONE) {
        return type_compat_result_error("incompatible array element types");
    }

    // If element types need coercion, propagate that
    if (elem_result.coercion != COERCE_NONE) {
        return type_compat_result_ok(COMPAT_IMPLICIT_COERCE, COERCE_ARRAY_ELEMENT);
    }

    return type_compat_result_ok(elem_result.level, COERCE_NONE);
}

CompatResult type_compat_check_function(TypeCompatChecker* checker, const Type* target,
                                        const Type* source) {
    target = resolve_type(target);
    source = resolve_type(source);

    if (!checker || !target || !source) {
        return type_compat_result_error("null argument");
    }

    auto const target_view = vj::TypeView(target);
    auto const source_view = vj::TypeView(source);
    if (target_view.kind() != vj::TypeKindEnum::Function ||
        source_view.kind() != vj::TypeKindEnum::Function) {
        return type_compat_result_error("not function types");
    }

    auto const* target_function = target_view.as_function();
    auto const* source_function = source_view.as_function();

    // Check parameter count
    size_t const target_params = target_function->param_count;
    size_t const source_params = source_function->param_count;

    // Variadic functions can accept more arguments
    if (!target_function->is_variadic && target_params != source_params) {
        return type_compat_result_error("parameter count mismatch");
    }

    // Check return type (covariant)
    CompatResult const ret_result = type_compat_check(checker, target_function->return_type,
                                                      source_function->return_type);

    if (ret_result.level == COMPAT_NONE) {
        return type_compat_result_error("incompatible return types");
    }

    // Check parameter types (contravariant)
    size_t const check_count = target_params < source_params ? target_params : source_params;
    for (size_t i = 0; i < check_count; i++) {
        // Contravariance: source param should be supertype of target param
        CompatResult const param_result = type_compat_check(
            checker, source_function->param_types[i], target_function->param_types[i]);

        if (param_result.level == COMPAT_NONE) {
            return type_compat_result_error("incompatible parameter types");
        }
    }

    return type_compat_result_ok(COMPAT_SUBTYPE, COERCE_NONE);
}

CompatResult type_compat_check_struct(TypeCompatChecker* checker, const Type* target,
                                      const Type* source) {
    target = resolve_type(target);
    source = resolve_type(source);

    if (!checker || !target || !source) {
        return type_compat_result_error("null argument");
    }

    auto const target_view = vj::TypeView(target);
    auto const source_view = vj::TypeView(source);
    if (target_view.kind() != vj::TypeKindEnum::Struct ||
        source_view.kind() != vj::TypeKindEnum::Struct) {
        return type_compat_result_error("not struct types");
    }

    // Nominal typing (default)
    if (!checker->options.structural_typing) {
        if (type_compat_equal(target, source)) {
            return type_compat_result_ok(COMPAT_EXACT, COERCE_NONE);
        }
        return type_compat_result_error("structs have different names");
    }

    // Structural typing
    // Source must have all fields of target
    for (const TypeField& target_field_value : target_view.struct_fields()) {
        const TypeField* target_field = &target_field_value;
        const TypeField* source_field =
            type_struct_find_field(source, target_field->name, target_field->name_length);

        if (!source_field) {
            return type_compat_result_error("missing required field");
        }

        CompatResult const field_result =
            type_compat_check(checker, target_field->type, source_field->type);

        if (field_result.level == COMPAT_NONE) {
            return type_compat_result_error("incompatible field type");
        }
    }

    // If source has extra fields, it's a subtype (structural widening)
    if (source_view.struct_fields().size() > target_view.struct_fields().size()) {
        return type_compat_result_ok(COMPAT_SUBTYPE, COERCE_STRUCT_WIDEN);
    }

    return type_compat_result_ok(COMPAT_EXACT, COERCE_NONE);
}

// ============================================================================
// Join/Meet Operations (Type Lattice)
// ============================================================================

Type* type_compat_join(TypeCompatChecker* checker, const Type* a, const Type* b) {
    if (!checker || !a || !b) {
        return type_error(checker ? checker->types : nullptr);
    }

    a = resolve_type(a);
    b = resolve_type(b);
    auto const a_view = vj::TypeView(a);
    auto const b_view = vj::TypeView(b);

    // Same type
    if (type_compat_equal(a, b)) {
        return (Type*)a;
    }

    // Never is bottom - join with anything is the other type
    if (a_view.kind() == vj::TypeKindEnum::Never) {
        return (Type*)b;
    }
    if (b_view.kind() == vj::TypeKindEnum::Never) {
        return (Type*)a;
    }

    // Any is top - join with anything is any
    if (a_view.kind() == vj::TypeKindEnum::Any || b_view.kind() == vj::TypeKindEnum::Any) {
        return type_any(checker->types);
    }

    // Null handling
    if (a_view.kind() == vj::TypeKindEnum::Null) {
        // Join of null and T is T?
        return type_nullable(checker->types, (Type*)b);
    }
    if (b_view.kind() == vj::TypeKindEnum::Null) {
        return type_nullable(checker->types, (Type*)a);
    }

    // Numeric types
    if (type_compat_is_arithmetic(a) && type_compat_is_arithmetic(b)) {
        // Float is wider than int
        if (a_view.kind() == vj::TypeKindEnum::Float ||
            b_view.kind() == vj::TypeKindEnum::Float) {
            return type_float(checker->types);
        }
        return type_int(checker->types);
    }

    // Nullable join: T? and U? -> join(T, U)?
    if (type_is_nullable(a) && type_is_nullable(b)) {
        // Get base types and join them
        Type* a_base = (Type*)a;
        Type* b_base = (Type*)b;
        uint32_t const a_flags = a_base->flags;
        uint32_t const b_flags = b_base->flags;
        a_base->flags &= ~TYPE_FLAG_NULLABLE;
        b_base->flags &= ~TYPE_FLAG_NULLABLE;

        Type* base_join = type_compat_join(checker, a_base, b_base);

        a_base->flags = a_flags;
        b_base->flags = b_flags;

        if (type_is_error(base_join)) {
            return base_join;
        }
        return type_nullable(checker->types, base_join);
    }

    // Array join: [T] and [U] -> [join(T, U)]
    if (a_view.kind() == vj::TypeKindEnum::Array &&
        b_view.kind() == vj::TypeKindEnum::Array) {
        Type* elem_join = type_compat_join(checker, a_view.as_array()->element_type,
                                           b_view.as_array()->element_type);
        if (type_is_error(elem_join)) {
            return elem_join;
        }

        // Size: -1 (dynamic) if sizes differ
        int64_t const size = (a_view.as_array()->size == b_view.as_array()->size)
                                 ? a_view.as_array()->size
                                 : -1;
        return type_array(checker->types, elem_join, size);
    }

    // No common supertype
    return type_error(checker->types);
}

Type* type_compat_meet(TypeCompatChecker* checker, const Type* a, const Type* b) {
    if (!checker || !a || !b) {
        return type_never(checker ? checker->types : nullptr);
    }

    a = resolve_type(a);
    b = resolve_type(b);
    auto const a_view = vj::TypeView(a);
    auto const b_view = vj::TypeView(b);

    // Same type
    if (type_compat_equal(a, b)) {
        return (Type*)a;
    }

    // Any is top - meet with anything is the other type
    if (a_view.kind() == vj::TypeKindEnum::Any) {
        return (Type*)b;
    }
    if (b_view.kind() == vj::TypeKindEnum::Any) {
        return (Type*)a;
    }

    // Never is bottom - meet with anything is never
    if (a_view.kind() == vj::TypeKindEnum::Never ||
        b_view.kind() == vj::TypeKindEnum::Never) {
        return type_never(checker->types);
    }

    // Numeric types
    if (type_compat_is_arithmetic(a) && type_compat_is_arithmetic(b)) {
        // Int is narrower than float
        if (a_view.kind() == vj::TypeKindEnum::Int ||
            b_view.kind() == vj::TypeKindEnum::Int) {
            return type_int(checker->types);
        }
        return type_float(checker->types);
    }

    // Nullable meet: T? and T -> T
    if (type_is_nullable(a) && !type_is_nullable(b)) {
        Type* a_base = (Type*)a;
        uint32_t const a_flags = a_base->flags;
        a_base->flags &= ~TYPE_FLAG_NULLABLE;
        bool const eq = type_compat_equal(a_base, b);
        a_base->flags = a_flags;
        if (eq) {
            return (Type*)b;
        }
    }
    if (type_is_nullable(b) && !type_is_nullable(a)) {
        Type* b_base = (Type*)b;
        uint32_t const b_flags = b_base->flags;
        b_base->flags &= ~TYPE_FLAG_NULLABLE;
        bool const eq = type_compat_equal(a, b_base);
        b_base->flags = b_flags;
        if (eq) {
            return (Type*)a;
        }
    }

    // No common subtype
    return type_never(checker->types);
}

Type* type_compat_common(TypeCompatChecker* checker, Type** types, size_t count) {
    if (!checker || !types || count == 0) {
        return type_error(checker ? checker->types : nullptr);
    }

    if (count == 1) {
        return types[0];
    }

    Type* result = types[0];
    for (size_t i = 1; i < count; i++) {
        result = type_compat_join(checker, result, types[i]);
        if (type_is_error(result)) {
            return result;
        }
    }

    return result;
}

// ============================================================================
// Binary/Unary Operation Checks
// ============================================================================

CompatResult type_compat_check_binary_op(TypeCompatChecker* checker, vj::lexer::TokenType op,
                                         const Type* left,
                                         const Type* right, Type** result_out) {
    if (!checker || !left || !right) {
        return type_compat_result_error("null argument");
    }

    left = resolve_type(left);
    right = resolve_type(right);
    auto const left_view = vj::TypeView(left);
    auto const right_view = vj::TypeView(right);

    Type* result = nullptr;

    switch (op) {
        // Arithmetic operators
        case vj::lexer::TokenType::PLUS:
            // String concatenation
            if (left_view.kind() == vj::TypeKindEnum::String &&
                right_view.kind() == vj::TypeKindEnum::String) {
                result = type_string(checker->types);
                break;
            }
            // Fall through for numeric
        case vj::lexer::TokenType::MINUS:
        case vj::lexer::TokenType::STAR:
        case vj::lexer::TokenType::SLASH:
        case vj::lexer::TokenType::POWER:
            if (!type_compat_is_arithmetic(left) || !type_compat_is_arithmetic(right)) {
                return type_compat_result_error("arithmetic requires numeric types");
            }
            // Result is float if either operand is float
            if (left_view.kind() == vj::TypeKindEnum::Float ||
                right_view.kind() == vj::TypeKindEnum::Float) {
                result = type_float(checker->types);
            } else {
                result = type_int(checker->types);
            }
            break;

        // Modulo follows the common numeric promotion rule: int widens to
        // float when paired with a float operand.
        case vj::lexer::TokenType::MODULO:
            if (!type_compat_is_arithmetic(left) || !type_compat_is_arithmetic(right)) {
                return type_compat_result_error("modulo requires numeric types");
            }
            result = (left_view.kind() == vj::TypeKindEnum::Float ||
                      right_view.kind() == vj::TypeKindEnum::Float)
                         ? type_float(checker->types)
                         : type_int(checker->types);
            break;

        // Integer-only operators
        case vj::lexer::TokenType::BIT_AND:
        case vj::lexer::TokenType::BIT_OR:
        case vj::lexer::TokenType::BIT_XOR:
        case vj::lexer::TokenType::LEFT_SHIFT:
        case vj::lexer::TokenType::RIGHT_SHIFT:
            if (left_view.kind() != vj::TypeKindEnum::Int ||
                right_view.kind() != vj::TypeKindEnum::Int) {
                return type_compat_result_error("operator requires integer types");
            }
            result = type_int(checker->types);
            break;

        // Comparison operators
        case vj::lexer::TokenType::LESS:
        case vj::lexer::TokenType::LESS_EQUAL:
        case vj::lexer::TokenType::GREATER:
        case vj::lexer::TokenType::GREATER_EQUAL:
            if (!type_compat_is_comparable(left) || !type_compat_is_comparable(right)) {
                return type_compat_result_error("comparison requires comparable types");
            }
            // Must be same kind or both numeric
            if (!same_kind(left, right)) {
                if (!type_compat_is_arithmetic(left) || !type_compat_is_arithmetic(right)) {
                    return type_compat_result_error("cannot compare different types");
                }
            }
            result = type_bool(checker->types);
            break;

        // Equality operators
        case vj::lexer::TokenType::EQUAL:
        case vj::lexer::TokenType::NOT_EQUAL:
            if (!type_compat_is_equatable(left) || !type_compat_is_equatable(right)) {
                return type_compat_result_error("equality requires equatable types");
            }
            result = type_bool(checker->types);
            break;

        // Logical operators
        case vj::lexer::TokenType::AND:
        case vj::lexer::TokenType::OR:
            if (!type_compat_is_logical(left) || !type_compat_is_logical(right)) {
                return type_compat_result_error("logical operators require boolean types");
            }
            result = type_bool(checker->types);
            break;

        default:
            return type_compat_result_error("unknown operator");
    }

    if (result_out) {
        *result_out = result;
    }

    // Determine if coercion was needed
    CoercionKind coercion = COERCE_NONE;
    if (type_compat_is_arithmetic(left) && type_compat_is_arithmetic(right)) {
        if (!same_kind(left, right)) {
            coercion = COERCE_INT_TO_FLOAT;
        }
    }

    return type_compat_result_ok(coercion == COERCE_NONE ? COMPAT_EXACT : COMPAT_IMPLICIT_COERCE,
                                 coercion);
}

CompatResult type_compat_check_unary_op(TypeCompatChecker* checker, vj::lexer::TokenType op,
                                        const Type* operand,
                                        Type** result_out) {
    if (!checker || !operand) {
        return type_compat_result_error("null argument");
    }

    operand = resolve_type(operand);
    auto const operand_view = vj::TypeView(operand);
    Type* result = nullptr;

    switch (op) {
        // Numeric negation
        case vj::lexer::TokenType::MINUS:
            if (!type_compat_is_arithmetic(operand)) {
                return type_compat_result_error("negation requires numeric type");
            }
            result = (Type*)operand;
            break;

        // Logical not
        case vj::lexer::TokenType::NOT:
            if (!type_compat_is_logical(operand)) {
                return type_compat_result_error("logical not requires boolean type");
            }
            result = type_bool(checker->types);
            break;

        // Bitwise not
        case vj::lexer::TokenType::BIT_NOT:
            if (operand_view.kind() != vj::TypeKindEnum::Int) {
                return type_compat_result_error("bitwise not requires integer type");
            }
            result = type_int(checker->types);
            break;

        // Increment/decrement
        case vj::lexer::TokenType::INCREMENT:
        case vj::lexer::TokenType::DECREMENT:
            if (!type_compat_is_arithmetic(operand)) {
                return type_compat_result_error("increment/decrement requires numeric type");
            }
            result = (Type*)operand;
            break;

        default:
            return type_compat_result_error("unknown operator");
    }

    if (result_out) {
        *result_out = result;
    }
    return type_compat_result_ok(COMPAT_EXACT, COERCE_NONE);
}

// ============================================================================
// Utility Functions
// ============================================================================

const char* type_compat_level_name(CompatLevel level) {
    switch (level) {
        case COMPAT_NONE:
            return "incompatible";
        case COMPAT_EXPLICIT_CAST:
            return "explicit_cast";
        case COMPAT_IMPLICIT_COERCE:
            return "implicit_coerce";
        case COMPAT_SUBTYPE:
            return "subtype";
        case COMPAT_EXACT:
            return "exact";
    }
    return "unknown";
}

const char* type_compat_context_name(CompatContext context) {
    switch (context) {
        case COMPAT_CTX_ASSIGNMENT:
            return "assignment";
        case COMPAT_CTX_RETURN:
            return "return";
        case COMPAT_CTX_ARGUMENT:
            return "argument";
        case COMPAT_CTX_BINARY_OP:
            return "binary_op";
        case COMPAT_CTX_COMPARISON:
            return "comparison";
        case COMPAT_CTX_EQUALITY:
            return "equality";
        case COMPAT_CTX_TERNARY:
            return "ternary";
        case COMPAT_CTX_ARRAY_ELEMENT:
            return "array_element";
        case COMPAT_CTX_CAST:
            return "cast";
        case COMPAT_CTX_INDEX:
            return "index";
        case COMPAT_CTX_CONDITION:
            return "condition";
    }
    return "unknown";
}

void type_compat_print_result(const CompatResult* result) {
    if (!result) {
        printf("(null result)\n");
        return;
    }

    printf("CompatResult {\n");
    printf("  level: %s\n", type_compat_level_name(result->level));
    printf("  coercion: %s\n", type_compat_coercion_name(result->coercion));
    printf("  requires_cast: %s\n", result->requires_cast ? "true" : "false");
    printf("  may_lose_data: %s\n", result->may_lose_data ? "true" : "false");
    printf("  may_fail_runtime: %s\n", result->may_fail_runtime ? "true" : "false");
    if (result->reason) {
        printf("  reason: %s\n", result->reason);
    }
    printf("}\n");
}

void type_compat_print_stats(const TypeCompatChecker* checker) {
    if (!checker) {
        printf("(null checker)\n");
        return;
    }

    printf("TypeCompatChecker Statistics:\n");
    printf("  checks_performed: %zu\n", checker->checks_performed);
    printf("  compatible_count: %zu\n", checker->compatible_count);
    printf("  incompatible_count: %zu\n", checker->incompatible_count);
    printf("  coercions_applied: %zu\n", checker->coercions_applied);

    if (checker->checks_performed > 0) {
        double const compat_rate =
            100.0 * static_cast<double>(checker->compatible_count) /
            static_cast<double>(checker->checks_performed);
        printf("  compatibility_rate: %.1f%%\n", compat_rate);
    }
}

// ============================================================================
// Interface Implementation Checking
// ============================================================================

/**
 * @brief Check if a method signature matches an interface method
 */

bool type_struct_implements_interface(TypeCompatChecker* checker, const Type* struct_type,
                                      const Type* interface_type) {
    if (!checker || !struct_type || !interface_type) {
        return false;
    }
    auto const struct_view = vj::TypeView(struct_type);
    auto const interface_view = vj::TypeView(interface_type);
    if (struct_view.kind() != vj::TypeKindEnum::Struct ||
        interface_view.kind() != vj::TypeKindEnum::Interface) {
        return false;
    }

    auto const struct_fields = struct_view.struct_fields();
    auto const interface_fields = interface_view.interface_fields();
    auto const interface_bases = interface_view.interface_bases();

    // Check all interface fields are present in the struct
    for (const TypeInterfaceField& iface_field : interface_fields) {
        bool found = false;

        // Look for matching field in struct
        for (const TypeField& struct_field : struct_fields) {

            if (struct_field.name_length == iface_field.name_length &&
                strncmp(struct_field.name, iface_field.name, iface_field.name_length) == 0) {
                // Field name matches - check type compatibility
                if (type_compatible(iface_field.type, struct_field.type)) {
                    found = true;
                    break;
                }
            }
        }

        if (!found) {
            return false;  // Missing required field
        }
    }

    // Check all interface methods are implemented
    // Note: For full method checking, we need impl block information
    // which is tracked by the semantic analyzer, not here in type_compat
    // This function performs basic structural checking

    // For now, method checking is done in semantic_analyzer's validate_impl_block
    // Here we just verify that required fields exist

    // Check base interfaces recursively
    for (const Type* base : interface_bases) {
        if (!type_struct_implements_interface(checker, struct_type, base)) {
            return false;
        }
    }

    return true;
}

} // namespace vj::semantic
