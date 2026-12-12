/**
 * @file type_infer.c
 * @brief Type Inference Framework Implementation
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/type.hpp"
#include "vj/type_view.hpp"
using enum TypeKind;
#include "vj/token.hpp"
#include <cstdint>
#include "vj/ast.hpp"
#define type_infer_init(...) type_infer_init_c(__VA_ARGS__)
#define type_infer_destroy(...) type_infer_destroy_c(__VA_ARGS__)
#define type_infer_reset(...) type_infer_reset_c(__VA_ARGS__)
#define type_infer_fresh_var(...) type_infer_fresh_var_c(__VA_ARGS__)
#define type_infer_named_var(...) type_infer_named_var_c(__VA_ARGS__)
#define type_infer_constrain_equal(...) type_infer_constrain_equal_c(__VA_ARGS__)
#define type_infer_constrain_compatible(...) type_infer_constrain_compatible_c(__VA_ARGS__)
#define type_infer_constrain_arithmetic(...) type_infer_constrain_arithmetic_c(__VA_ARGS__)
#define type_infer_constrain_callable(...) type_infer_constrain_callable_c(__VA_ARGS__)
#define type_infer_constrain_indexable(...) type_infer_constrain_indexable_c(__VA_ARGS__)
#define type_infer_constrain_field(...) type_infer_constrain_field_c(__VA_ARGS__)
#define type_infer_constrain_element_of(...) type_infer_constrain_element_of_c(__VA_ARGS__)
#define type_infer_constrain_return_of(...) type_infer_constrain_return_of_c(__VA_ARGS__)
#define type_infer_solve(...) type_infer_solve_c(__VA_ARGS__)
#define type_infer_unify(...) type_infer_unify_c(__VA_ARGS__)
#define type_infer_occurs_check(...) type_infer_occurs_check_c(__VA_ARGS__)
#define type_infer_bind(...) type_infer_bind_c(__VA_ARGS__)
#define type_infer_lookup(...) type_infer_lookup_c(__VA_ARGS__)
#define type_infer_apply(...) type_infer_apply_c(__VA_ARGS__)
#define type_infer_compose(...) type_infer_compose_c(__VA_ARGS__)
#define type_infer_expr(...) type_infer_expr_c(__VA_ARGS__)
#define type_infer_stmt(...) type_infer_stmt_c(__VA_ARGS__)
#define type_infer_program(...) type_infer_program_c(__VA_ARGS__)
#define type_infer_var_decl(...) type_infer_var_decl_c(__VA_ARGS__)
#define type_infer_func_decl(...) type_infer_func_decl_c(__VA_ARGS__)
#define type_infer_binary(...) type_infer_binary_c(__VA_ARGS__)
#define type_infer_call(...) type_infer_call_c(__VA_ARGS__)
#define type_infer_index(...) type_infer_index_c(__VA_ARGS__)
#define type_infer_member(...) type_infer_member_c(__VA_ARGS__)
#define type_infer_ternary(...) type_infer_ternary_c(__VA_ARGS__)
#define type_infer_has_errors(...) type_infer_has_errors_c(__VA_ARGS__)
#define type_infer_error_count(...) type_infer_error_count_c(__VA_ARGS__)
#define type_infer_get_error(...) type_infer_get_error_c(__VA_ARGS__)
#define type_infer_add_error(...) type_infer_add_error_c(__VA_ARGS__)
#define type_infer_error_message(...) type_infer_error_message_c(__VA_ARGS__)
#define type_infer_print_constraints(...) type_infer_print_constraints_c(__VA_ARGS__)
#define type_infer_print_substitution(...) type_infer_print_substitution_c(__VA_ARGS__)
#define type_infer_print_errors(...) type_infer_print_errors_c(__VA_ARGS__)
#define constraint_kind_name(...) constraint_kind_name_c(__VA_ARGS__)
#define type_infer_instantiate(...) type_infer_instantiate_c(__VA_ARGS__)
#define type_infer_generalize(...) type_infer_generalize_c(__VA_ARGS__)
#include "vj/type_infer.hpp"
#undef type_infer_init
#undef type_infer_destroy
#undef type_infer_reset
#undef type_infer_fresh_var
#undef type_infer_named_var
#undef type_infer_constrain_equal
#undef type_infer_constrain_compatible
#undef type_infer_constrain_arithmetic
#undef type_infer_constrain_callable
#undef type_infer_constrain_indexable
#undef type_infer_constrain_field
#undef type_infer_constrain_element_of
#undef type_infer_constrain_return_of
#undef type_infer_solve
#undef type_infer_unify
#undef type_infer_occurs_check
#undef type_infer_bind
#undef type_infer_lookup
#undef type_infer_apply
#undef type_infer_compose
#undef type_infer_expr
#undef type_infer_stmt
#undef type_infer_program
#undef type_infer_var_decl
#undef type_infer_func_decl
#undef type_infer_binary
#undef type_infer_call
#undef type_infer_index
#undef type_infer_member
#undef type_infer_ternary
#undef type_infer_has_errors
#undef type_infer_error_count
#undef type_infer_get_error
#undef type_infer_add_error
#undef type_infer_error_message
#undef type_infer_print_constraints
#undef type_infer_print_substitution
#undef type_infer_print_errors
#undef constraint_kind_name
#undef type_infer_instantiate
#undef type_infer_generalize
#include "vj/type_infer_impl.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <functional>

namespace vj::semantic {


// ============================================================================
// Internal Helpers
// ============================================================================

static TypeConstraint* alloc_constraint(TypeInferContext* ctx) {
    TypeConstraint* c =
        static_cast<TypeConstraint*>(arena_alloc(ctx->arena, sizeof(TypeConstraint)));
    if (c) {
        memset(c, 0, sizeof(TypeConstraint));
    }
    return c;
}

static void add_constraint(TypeInferContext* ctx, TypeConstraint* c) {
    if (!ctx->constraints) {
        ctx->constraints = c;
        ctx->constraints_tail = c;
    } else {
        ctx->constraints_tail->next = c;
        ctx->constraints_tail = c;
    }
    ctx->constraint_count++;
    ctx->constraints_generated++;
}

static InferError* alloc_error(TypeInferContext* ctx) {
    InferError* err = static_cast<InferError*>(arena_alloc(ctx->arena, sizeof(InferError)));
    if (err) {
        memset(err, 0, sizeof(InferError));
    }
    return err;
}

static void add_error(TypeInferContext* ctx, InferError* err) {
    if (!ctx->errors) {
        ctx->errors = err;
        ctx->errors_tail = err;
    } else {
        ctx->errors_tail->next = err;
        ctx->errors_tail = err;
    }
    ctx->error_count++;
}

static Type* infer_merge_union_types(TypeInferContext* ctx, Type* left, Type* right) {
    if (!ctx || !left || !right) {
        return type_error(ctx ? ctx->types : nullptr);
    }
    left = type_resolve(left);
    right = type_resolve(right);
    size_t capacity = 2;
    if (left->kind == TYPE_UNION) capacity += left->as.union_type.variant_count;
    if (right->kind == TYPE_UNION) capacity += right->as.union_type.variant_count;
    Type** variants = static_cast<Type**>(arena_alloc(ctx->arena, capacity * sizeof(Type*)));
    if (!variants) return type_error(ctx->types);
    size_t count = 0;
    std::function<void(Type*)> append = [&](Type* type) {
        if (type->kind == TYPE_UNION) {
            for (size_t i = 0; i < type->as.union_type.variant_count; i++) {
                append(type->as.union_type.variants[i]);
            }
            return;
        }
        for (size_t i = 0; i < count; i++) {
            if (type_equal(variants[i], type)) return;
        }
        variants[count++] = type;
    };
    append(left);
    append(right);
    return type_union(ctx->types, variants, count, nullptr, 0);
}

// ============================================================================
// Context Management
// ============================================================================

bool type_infer_init(TypeInferContext* ctx, TypeContext* types, Arena* arena) {
    if (!ctx || !types || !arena) {
        return false;
    }

    memset(ctx, 0, sizeof(TypeInferContext));
    ctx->types = types;
    ctx->arena = arena;
    ctx->substitution.arena = arena;
    ctx->next_var_id = 1;
    ctx->allow_implicit_any = false;
    ctx->strict_null_checks = true;

    return true;
}

void type_infer_destroy(TypeInferContext* ctx) {
    if (!ctx) {
        return;
    }
    // All allocations are in arena, nothing to free
    memset(ctx, 0, sizeof(TypeInferContext));
}

void type_infer_reset(TypeInferContext* ctx) {
    if (!ctx) {
        return;
    }

    // Keep types and arena, reset everything else
    TypeContext* types = ctx->types;
    Arena* arena = ctx->arena;
    bool const allow_any = ctx->allow_implicit_any;
    bool const strict_null = ctx->strict_null_checks;

    memset(ctx, 0, sizeof(TypeInferContext));

    ctx->types = types;
    ctx->arena = arena;
    ctx->substitution.arena = arena;
    ctx->next_var_id = 1;
    ctx->allow_implicit_any = allow_any;
    ctx->strict_null_checks = strict_null;
}

// ============================================================================
// Type Variable Creation
// ============================================================================

Type* type_infer_fresh_var(TypeInferContext* ctx) {
    if (!ctx) {
        return nullptr;
    }

    Type* var = type_var_new(ctx->types, nullptr);
    if (var) {
        var->as.var.id = ctx->next_var_id++;
        ctx->vars_created++;
    }
    return var;
}

Type* type_infer_named_var(TypeInferContext* ctx, const char* name) {
    if (!ctx) {
        return nullptr;
    }

    Type* var = type_var_new(ctx->types, name);
    if (var) {
        var->as.var.id = ctx->next_var_id++;
        ctx->vars_created++;
    }
    return var;
}

// ============================================================================
// Constraint Generation
// ============================================================================

void type_infer_constrain_equal(TypeInferContext* ctx, Type* left, Type* right, Location location) {
    if (!ctx || !left || !right) {
        return;
    }

    TypeConstraint* c = alloc_constraint(ctx);
    if (!c) {
        return;
    }

    c->kind = CONSTRAINT_EQUAL;
    c->left = left;
    c->right = right;
    c->location = location;

    add_constraint(ctx, c);
}

void type_infer_constrain_compatible(TypeInferContext* ctx, Type* source, Type* target,
                                     Location location) {
    if (!ctx || !source || !target) {
        return;
    }

    TypeConstraint* c = alloc_constraint(ctx);
    if (!c) {
        return;
    }

    c->kind = CONSTRAINT_COMPATIBLE;
    c->left = source;
    c->right = target;
    c->location = location;

    add_constraint(ctx, c);
}

void type_infer_constrain_arithmetic(TypeInferContext* ctx, Type* type, Location location) {
    if (!ctx || !type) {
        return;
    }

    TypeConstraint* c = alloc_constraint(ctx);
    if (!c) {
        return;
    }

    c->kind = CONSTRAINT_ARITHMETIC;
    c->left = type;
    c->location = location;

    add_constraint(ctx, c);
}

void type_infer_constrain_callable(TypeInferContext* ctx, Type* type, Location location) {
    if (!ctx || !type) {
        return;
    }

    TypeConstraint* c = alloc_constraint(ctx);
    if (!c) {
        return;
    }

    c->kind = CONSTRAINT_CALLABLE;
    c->left = type;
    c->location = location;

    add_constraint(ctx, c);
}

void type_infer_constrain_indexable(TypeInferContext* ctx, Type* type, Location location) {
    if (!ctx || !type) {
        return;
    }

    TypeConstraint* c = alloc_constraint(ctx);
    if (!c) {
        return;
    }

    c->kind = CONSTRAINT_INDEXABLE;
    c->left = type;
    c->location = location;

    add_constraint(ctx, c);
}

void type_infer_constrain_field(TypeInferContext* ctx, Type* struct_type, const char* field_name,
                                size_t field_name_length, Type* field_type, Location location) {
    if (!ctx || !struct_type || !field_name) {
        return;
    }

    TypeConstraint* c = alloc_constraint(ctx);
    if (!c) {
        return;
    }

    c->kind = CONSTRAINT_HAS_FIELD;
    c->left = struct_type;
    c->right = field_type;
    c->location = location;
    c->data.field.field_name = field_name;
    c->data.field.field_name_length = field_name_length;
    c->data.field.field_type = field_type;

    add_constraint(ctx, c);
}

void type_infer_constrain_element_of(TypeInferContext* ctx, Type* element_type, Type* array_type,
                                     Location location) {
    if (!ctx || !element_type || !array_type) {
        return;
    }

    TypeConstraint* c = alloc_constraint(ctx);
    if (!c) {
        return;
    }

    c->kind = CONSTRAINT_ELEMENT_OF;
    c->left = element_type;
    c->right = array_type;
    c->location = location;

    add_constraint(ctx, c);
}

void type_infer_constrain_return_of(TypeInferContext* ctx, Type* return_type, Type* func_type,
                                    Location location) {
    if (!ctx || !return_type || !func_type) {
        return;
    }

    TypeConstraint* c = alloc_constraint(ctx);
    if (!c) {
        return;
    }

    c->kind = CONSTRAINT_RETURN_OF;
    c->left = return_type;
    c->right = func_type;
    c->location = location;

    add_constraint(ctx, c);
}

// ============================================================================
// Substitution Operations
// ============================================================================

bool type_infer_bind(TypeInferContext* ctx, uint32_t var_id, Type* type) {
    if (!ctx || !type) {
        return false;
    }

    // Check if already bound
    Type const* existing = type_infer_lookup(ctx, var_id);
    if (existing) {
        // Already bound - verify consistency
        return type_equal(existing, type);
    }

    SubstitutionEntry* entry =
        static_cast<SubstitutionEntry*>(arena_alloc(ctx->arena, sizeof(SubstitutionEntry)));
    if (!entry) {
        return false;
    }

    entry->var_id = var_id;
    entry->type = type;
    entry->next = ctx->substitution.entries;
    ctx->substitution.entries = entry;
    ctx->substitution.count++;

    return true;
}

Type* type_infer_lookup(TypeInferContext* ctx, uint32_t var_id) {
    if (!ctx) {
        return nullptr;
    }

    for (SubstitutionEntry const* e = ctx->substitution.entries; e; e = e->next) {
        if (e->var_id == var_id) {
            return e->type;
        }
    }
    return nullptr;
}

Type* type_infer_apply(TypeInferContext* ctx, Type* type) {
    if (!ctx || !type) {
        return type;
    }

    // Resolve type variables
    type = type_resolve(type);
    auto const type_view = vj::TypeView(type);

    if (type_view.kind() == vj::TypeKindEnum::Var) {
        Type* bound = type_infer_lookup(ctx, type_view.var_id());
        if (bound) {
            // Recursively apply to bound type
            return type_infer_apply(ctx, bound);
        }
        return type;
    }

    // Apply to compound types
    if (const auto* task = type_view.as_task()) {
        Type* result = type_infer_apply(ctx, task->result_type);
        if (result != task->result_type) {
            Type* applied = vj::semantic::type_task(ctx->types, result);
            if (!applied) return type_error(ctx->types);
            applied->flags = type->flags;
            return applied;
        }
        return type;
    }
    if (type_view.kind() == vj::TypeKindEnum::Array) {
        auto const* array = type_view.as_array();
        Type* elem = type_infer_apply(ctx, const_cast<Type*>(array->element_type));
        if (elem != array->element_type) {
            return type_array(ctx->types, elem, array->size);
        }
    } else if (type_view.kind() == vj::TypeKindEnum::Function) {
        auto const* function = type_view.as_function();
        bool changed = false;
        Type* ret = type_infer_apply(ctx, const_cast<Type*>(function->return_type));
        if (ret != function->return_type) {
            changed = true;
        }

        Type** params = nullptr;
        if (function->param_count > 0) {
            params = static_cast<Type**>(
                arena_alloc(ctx->arena, function->param_count * sizeof(Type*)));
            for (size_t i = 0; i < function->param_count; i++) {
                params[i] = type_infer_apply(ctx, const_cast<Type*>(function->param_types[i]));
                if (params[i] != function->param_types[i]) {
                    changed = true;
                }
            }
        }

        if (changed) {
            Type* applied = type_function(ctx->types, params, function->param_count, ret,
                                          function->is_variadic);
            type_function_set_min_arity(applied, function->min_arity);
            if (applied) applied->as.function.default_parameters = function->default_parameters;
            return applied;
        }
    }

    return type;
}

void type_infer_compose(TypeInferContext* ctx, const Substitution* other) {
    if (!ctx || !other) {
        return;
    }

    // Apply other's substitution to all existing bindings
    for (SubstitutionEntry* e = ctx->substitution.entries; e; e = e->next) {
        e->type = type_infer_apply(ctx, e->type);
    }

    // Add new bindings from other
    for (SubstitutionEntry const* e = other->entries; e; e = e->next) {
        if (!type_infer_lookup(ctx, e->var_id)) {
            type_infer_bind(ctx, e->var_id, e->type);
        }
    }
}

// ============================================================================
// Unification
// ============================================================================

bool type_infer_occurs_check(TypeInferContext* ctx, const Type* var, const Type* type) {
    if (!ctx || !var || !type) {
        return false;
    }
    auto const var_view = vj::TypeView(var);
    if (var_view.kind() != vj::TypeKindEnum::Var) {
        return false;
    }

    type = type_resolve((Type*)type);
    auto const type_view = vj::TypeView(type);

    if (type_view.kind() == vj::TypeKindEnum::Var) {
        return type_view.var_id() == var_view.var_id();
    }

    if (const auto* task = type_view.as_task())
        return type_infer_occurs_check(ctx, var, task->result_type);

    if (auto const* array = type_view.as_array()) {
        return type_infer_occurs_check(ctx, var, array->element_type);
    }

    if (auto const* function = type_view.as_function()) {
        if (type_infer_occurs_check(ctx, var, function->return_type)) {
            return true;
        }
        for (size_t i = 0; i < function->param_count; i++) {
            if (type_infer_occurs_check(ctx, var, function->param_types[i])) {
                return true;
            }
        }
    }

    return false;
}

bool type_infer_unify(TypeInferContext* ctx, Type* a, Type* b, Location location) {
    if (!ctx) {
        return false;
    }

    ctx->unifications_performed++;

    // Resolve type variables
    a = type_resolve(a);
    b = type_resolve(b);

    // Apply current substitution
    a = type_infer_apply(ctx, a);
    b = type_infer_apply(ctx, b);
    auto const a_view = vj::TypeView(a);
    auto const b_view = vj::TypeView(b);

    // Same type
    if (a == b) {
        return true;
    }
    if (type_equal(a, b)) {
        return true;
    }

    // Type variable on left
    if (a_view.kind() == vj::TypeKindEnum::Var) {
        // Occurs check
        if (type_infer_occurs_check(ctx, a, b)) {
            type_infer_add_error(ctx, INFER_ERROR_OCCURS_CHECK, "Infinite type detected", location,
                                 nullptr, nullptr);
            return false;
        }
        return type_infer_bind(ctx, a_view.var_id(), b);
    }

    // Type variable on right
    if (b_view.kind() == vj::TypeKindEnum::Var) {
        if (type_infer_occurs_check(ctx, b, a)) {
            type_infer_add_error(ctx, INFER_ERROR_OCCURS_CHECK, "Infinite type detected", location,
                                 nullptr, nullptr);
            return false;
        }
        return type_infer_bind(ctx, b_view.var_id(), a);
    }

    // Any type matches everything
    if (a_view.kind() == vj::TypeKindEnum::Any || b_view.kind() == vj::TypeKindEnum::Any) {
        return true;
    }

    // Error type propagates
    if (a_view.kind() == vj::TypeKindEnum::Error || b_view.kind() == vj::TypeKindEnum::Error) {
        return true;
    }

    // Unknown type
    if (a_view.kind() == vj::TypeKindEnum::Unknown || b_view.kind() == vj::TypeKindEnum::Unknown) {
        return true;
    }

    // Same primitive kinds
    if (a_view.kind() == b_view.kind()) {
        switch (a_view.kind()) {
            case vj::TypeKindEnum::Void:
            case vj::TypeKindEnum::Null:
            case vj::TypeKindEnum::Bool:
            case vj::TypeKindEnum::Int:
            case vj::TypeKindEnum::Float:
            case vj::TypeKindEnum::String:
            case vj::TypeKindEnum::Never:
                return true;

            case vj::TypeKindEnum::Task: {
                Type* left = type_infer_apply(ctx, a->as.task.result_type);
                Type* right = type_infer_apply(ctx, b->as.task.result_type);
                if (type_is_nullable(a) != type_is_nullable(b) ||
                    (!type_has_unresolved_vars(left) && !type_has_unresolved_vars(right) &&
                     !type_equal(left, right))) {
                    type_infer_add_error(ctx, INFER_ERROR_UNIFICATION,
                                         "Task result types do not match", location, a, b);
                    return false;
                }
                if (!type_infer_unify(ctx, left, right, location)) return false;
                // Ordinary inference can widen concrete nested components.
                // Binding generic arguments must still produce exact Task
                // completion types, including function results and arrays.
                left = type_infer_apply(ctx, left);
                right = type_infer_apply(ctx, right);
                if (!type_equal(left, right)) {
                    type_infer_add_error(ctx, INFER_ERROR_UNIFICATION,
                                         "Task result types do not match after inference", location, a, b);
                    return false;
                }
                return true;
            }

            case vj::TypeKindEnum::Array: {
                return type_infer_unify(ctx, a_view.as_array()->element_type,
                                        b_view.as_array()->element_type,
                                        location);
            }

            case vj::TypeKindEnum::Function: {
                auto const* a_function = a_view.as_function();
                auto const* b_function = b_view.as_function();
                if (a_function->param_count != b_function->param_count) {
                    type_infer_add_error(ctx, INFER_ERROR_ARITY,
                                         "Function parameter count mismatch", location, a, b);
                    return false;
                }

                for (size_t i = 0; i < a_function->param_count; i++) {
                    if (!type_infer_unify(ctx, a_function->param_types[i],
                                          b_function->param_types[i], location)) {
                        return false;
                    }
                }

                return type_infer_unify(ctx, a_function->return_type, b_function->return_type,
                                        location);
            }

            case vj::TypeKindEnum::Struct: {
                // Struct types must be the same struct
                auto const* a_struct = a_view.as_struct();
                auto const* b_struct = b_view.as_struct();
                if (a_struct->name_length != b_struct->name_length) {
                    type_infer_add_error(ctx, INFER_ERROR_UNIFICATION, "Struct types do not match",
                                         location, a, b);
                    return false;
                }
                if (strncmp(a_struct->name, b_struct->name, a_struct->name_length) != 0) {
                    type_infer_add_error(ctx, INFER_ERROR_UNIFICATION, "Struct types do not match",
                                         location, a, b);
                    return false;
                }
                return true;
            }

            default:
                break;
        }
    }

    // Numeric widening: int compatible with float
    if ((a_view.kind() == vj::TypeKindEnum::Int && b_view.kind() == vj::TypeKindEnum::Float) ||
        (a_view.kind() == vj::TypeKindEnum::Float && b_view.kind() == vj::TypeKindEnum::Int)) {
        return true;
    }

    // Null is compatible with nullable types
    if (a_view.kind() == vj::TypeKindEnum::Null && type_is_nullable(b)) {
        return true;
    }
    if (b_view.kind() == vj::TypeKindEnum::Null && type_is_nullable(a)) {
        return true;
    }

    type_infer_add_error(ctx, INFER_ERROR_UNIFICATION, "Types are not compatible", location, a, b);
    return false;
}

// ============================================================================
// Constraint Solving
// ============================================================================

static bool solve_single_constraint(TypeInferContext* ctx, TypeConstraint* c) { // NOLINT(readability-function-size): constraint solving keeps unification and coercion state in one pass.
    switch (c->kind) {
        case CONSTRAINT_EQUAL:
            return type_infer_unify(ctx, c->left, c->right, c->location);

        case CONSTRAINT_COMPATIBLE: {
            Type* source = type_infer_apply(ctx, c->left);
            Type* target = type_infer_apply(ctx, c->right);

            if (type_compatible(target, source)) {
                return true;
            }

            // Try unification as fallback
            return type_infer_unify(ctx, source, target, c->location);
        }

        case CONSTRAINT_COMPARABLE: {
            Type* t = type_infer_apply(ctx, c->left);
            t = type_resolve(t);
            auto const t_view = vj::TypeView(t);

            if (t_view.kind() == vj::TypeKindEnum::Var) {
                // Default to int for unbound comparable constraint
                return type_infer_bind(ctx, t_view.var_id(), type_int(ctx->types));
            }

            // Check if type is comparable (numeric or string)
            if (!type_is_numeric(t) && t_view.kind() != vj::TypeKindEnum::String) {
                type_infer_add_error(ctx, INFER_ERROR_UNIFICATION, "Expected comparable type",
                                     c->location, nullptr, t);
                return false;
            }
            return true;
        }

        case CONSTRAINT_ARITHMETIC: {
            Type* t = type_infer_apply(ctx, c->left);
            t = type_resolve(t);
            auto const t_view = vj::TypeView(t);

            if (t_view.kind() == vj::TypeKindEnum::Var) {
                // Default to int for unbound arithmetic constraint
                return type_infer_bind(ctx, t_view.var_id(), type_int(ctx->types));
            }

            if (!type_is_numeric(t)) {
                type_infer_add_error(ctx, INFER_ERROR_UNIFICATION, "Expected numeric type",
                                     c->location, nullptr, t);
                return false;
            }
            return true;
        }

        case CONSTRAINT_CALLABLE: {
            Type* t = type_infer_apply(ctx, c->left);
            t = type_resolve(t);
            auto const t_view = vj::TypeView(t);

            if (t_view.kind() == vj::TypeKindEnum::Var) {
                // Cannot determine function type without more info
                if (!ctx->allow_implicit_any) {
                    type_infer_add_error(ctx, INFER_ERROR_AMBIGUOUS, "Cannot infer function type",
                                         c->location, nullptr, nullptr);
                    return false;
                }
                return true;
            }

            if (!type_is_function(t)) {
                type_infer_add_error(ctx, INFER_ERROR_NOT_CALLABLE, "Expected function type",
                                     c->location, nullptr, t);
                return false;
            }
            return true;
        }

        case CONSTRAINT_INDEXABLE: {
            Type* t = type_infer_apply(ctx, c->left);
            t = type_resolve(t);
            auto const t_view = vj::TypeView(t);

            if (t_view.kind() == vj::TypeKindEnum::Var) {
                // Cannot determine array type without more info
                if (!ctx->allow_implicit_any) {
                    type_infer_add_error(ctx, INFER_ERROR_AMBIGUOUS, "Cannot infer array type",
                                         c->location, nullptr, nullptr);
                    return false;
                }
                return true;
            }

            if (!type_is_array(t) && t_view.kind() != vj::TypeKindEnum::String) {
                type_infer_add_error(ctx, INFER_ERROR_NOT_INDEXABLE,
                                     "Expected array or string type", c->location, nullptr, t);
                return false;
            }
            return true;
        }

        case CONSTRAINT_HAS_FIELD: {
            Type* t = type_infer_apply(ctx, c->left);
            t = type_resolve(t);
            auto const t_view = vj::TypeView(t);

            if (t_view.kind() == vj::TypeKindEnum::Var) {
                if (!ctx->allow_implicit_any) {
                    type_infer_add_error(ctx, INFER_ERROR_AMBIGUOUS, "Cannot infer struct type",
                                         c->location, nullptr, nullptr);
                    return false;
                }
                return true;
            }

            if (!type_is_struct(t)) {
                type_infer_add_error(ctx, INFER_ERROR_NO_FIELD, "Expected struct type", c->location,
                                     nullptr, t);
                return false;
            }

            const TypeField* field = type_struct_find_field(t, c->data.field.field_name,
                                                            c->data.field.field_name_length);
            if (!field) {
                type_infer_add_error(ctx, INFER_ERROR_NO_FIELD, "Field not found", c->location,
                                     nullptr, nullptr);
                return false;
            }

            // Unify field type with expected type
            return type_infer_unify(ctx, field->type, c->data.field.field_type, c->location);
        }

        case CONSTRAINT_ELEMENT_OF: {
            Type* array_t = type_infer_apply(ctx, c->right);
            array_t = type_resolve(array_t);
            auto const array_view = vj::TypeView(array_t);

            if (array_view.kind() == vj::TypeKindEnum::Var) {
                // Create array type with element
                Type* arr = type_array(ctx->types, c->left, -1);
                return type_infer_bind(ctx, array_view.var_id(), arr);
            }

            if (!type_is_array(array_t)) {
                type_infer_add_error(ctx, INFER_ERROR_NOT_INDEXABLE, "Expected array type",
                                     c->location, nullptr, array_t);
                return false;
            }

            return type_infer_unify(ctx, c->left, array_view.as_array()->element_type,
                                    c->location);
        }

        case CONSTRAINT_RETURN_OF: {
            Type* func_t = type_infer_apply(ctx, c->right);
            func_t = type_resolve(func_t);
            auto const func_view = vj::TypeView(func_t);

            if (func_view.kind() == vj::TypeKindEnum::Var) {
                // Cannot infer function from return type alone
                if (!ctx->allow_implicit_any) {
                    type_infer_add_error(ctx, INFER_ERROR_AMBIGUOUS, "Cannot infer function type",
                                         c->location, nullptr, nullptr);
                    return false;
                }
                return true;
            }

            if (!type_is_function(func_t)) {
                type_infer_add_error(ctx, INFER_ERROR_NOT_CALLABLE, "Expected function type",
                                     c->location, nullptr, func_t);
                return false;
            }

            return type_infer_unify(ctx, c->left, func_view.as_function()->return_type, c->location);
        }

        case CONSTRAINT_PARAM_OF: {
            Type* func_t = type_infer_apply(ctx, c->right);
            func_t = type_resolve(func_t);
            auto const func_view = vj::TypeView(func_t);

            if (!type_is_function(func_t)) {
                return true;  // Will be caught by CALLABLE constraint
            }

            auto const* function = func_view.as_function();
            if (c->data.param.param_index >= function->param_count) {
                type_infer_add_error(ctx, INFER_ERROR_ARITY, "Parameter index out of bounds",
                                     c->location, nullptr, nullptr);
                return false;
            }

            return type_infer_unify(ctx, c->left,
                                    function->param_types[c->data.param.param_index],
                                    c->location);
        }

        case CONSTRAINT_INSTANCE_OF:
        case CONSTRAINT_DEFAULT:
            // Not yet implemented
            return true;
    }

    return true;
}

bool type_infer_solve(TypeInferContext* ctx) {
    if (!ctx) {
        return false;
    }

    bool changed = true;
    int iterations = 0;
    const int max_iterations = 100;

    while (changed && iterations < max_iterations) {
        changed = false;
        iterations++;

        for (TypeConstraint* c = ctx->constraints; c; c = c->next) {
            size_t const prev_bindings = ctx->substitution.count;

            if (!solve_single_constraint(ctx, c)) {
                // Continue solving other constraints
            }

            if (ctx->substitution.count > prev_bindings) {
                changed = true;
            }
        }
    }

    return !type_infer_has_errors(ctx);
}

// ============================================================================
// AST Type Inference
// ============================================================================

Type* type_infer_expr(TypeInferContext* ctx, const ASTExpr* expr) { // NOLINT(readability-function-size): expression inference is one exhaustive AST-kind type dispatch.
    if (!ctx || !expr) {
        return type_error(ctx->types);
    }

    switch (expr->type) {
        case EXPR_INTEGER:
            return type_int(ctx->types);

        case EXPR_FLOAT:
            return type_float(ctx->types);

        case EXPR_STRING:
            return type_string(ctx->types);

        case EXPR_BOOL:
            return type_bool(ctx->types);

        case EXPR_NULL:
            return type_null(ctx->types);

        case EXPR_IDENTIFIER: {
            // Would need symbol table lookup
            // For now, create a fresh type variable
            return type_infer_named_var(ctx, expr->as.identifier.name);
        }

        case EXPR_BINARY:
            return type_infer_binary(ctx, expr);

        case EXPR_UNARY: {
            Type* operand_type = type_infer_expr(ctx, expr->as.unary.operand);

            switch (expr->as.unary.op) {
                case ASTTokenKind::MINUS:
                case ASTTokenKind::PLUS:
                    type_infer_constrain_arithmetic(ctx, operand_type, expr->location);
                    return operand_type;

                case ASTTokenKind::NOT:
                    type_infer_constrain_equal(ctx, operand_type, type_bool(ctx->types),
                                               expr->location);
                    return type_bool(ctx->types);

                case ASTTokenKind::BIT_NOT:
                    type_infer_constrain_equal(ctx, operand_type, type_int(ctx->types),
                                               expr->location);
                    return type_int(ctx->types);

                default:
                    return operand_type;
            }
        }

        case EXPR_GROUPING:
            return type_infer_expr(ctx, expr->as.grouping.expr);

        case EXPR_CALL:
            return type_infer_call(ctx, expr);

        case EXPR_INDEX:
            return type_infer_index(ctx, expr);

        case EXPR_MEMBER:
            return type_infer_member(ctx, expr);

        case EXPR_SCOPE_ACCESS:
            // Scope access type is resolved during type checking
            // Return unknown here and let type checker handle it
            return type_unknown(ctx->types);

        case EXPR_TERNARY:
            return type_infer_ternary(ctx, expr);

        case EXPR_ARRAY: {
            if (expr->as.array.count == 0) {
                // VLDD-007: empty `[]` without expected context is `[unknown]`,
                // matching type_check_array_literal. Do not freeze as `[any]`.
                return type_array(ctx->types, type_unknown(ctx->types), -1);
            }

            // Infer element type from first element
            Type* elem_type = type_infer_expr(ctx, expr->as.array.elements[0]);
            bool heterogeneous = false;

            for (size_t i = 1; i < expr->as.array.count; i++) {
                Type* t = type_infer_expr(ctx, expr->as.array.elements[i]);
                Type* common = type_common(ctx->types, elem_type, t);
                if (type_is_error(common)) {
                    heterogeneous = true;
                    elem_type = infer_merge_union_types(ctx, elem_type, t);
                    continue;
                }
                elem_type = common;
            }

            if (!heterogeneous) {
                for (size_t i = 1; i < expr->as.array.count; i++) {
                    Type* t = type_infer_expr(ctx, expr->as.array.elements[i]);
                    type_infer_constrain_equal(ctx, elem_type, t, expr->location);
                }
            }

            // Ordinary array literals are dynamic arrays. Fixed-size arrays are
            // expressed explicitly as [T; N] or imposed by an expected type;
            // the number of literal elements must not silently change the
            // value's type and assignment/return contract.
            return type_array(ctx->types, elem_type, -1);
        }

        case EXPR_TUPLE: {
            Type* elem_type = nullptr;
            for (size_t i = 0; i < expr->as.array.count; i++) {
                Type* item_type = type_infer_expr(ctx, expr->as.array.elements[i]);
                if (!elem_type) {
                    elem_type = item_type;
                    continue;
                }
                Type* common = type_common(ctx->types, elem_type, item_type);
                elem_type = type_is_error(common)
                                ? infer_merge_union_types(ctx, elem_type, item_type)
                                : common;
            }
            if (!elem_type) {
                elem_type = type_any(ctx->types);
            }
            return type_array(ctx->types, elem_type, (int64_t)expr->as.array.count);
        }

        case EXPR_OBJECT:
            for (size_t i = 0; i < expr->as.object_lit.field_count; i++) {
                (void)type_infer_expr(ctx, expr->as.object_lit.fields[i].value);
            }
            return type_object(ctx->types);

        case EXPR_LAMBDA: {
            // Infer lambda type
            size_t const param_count = expr->as.lambda.param_count;
            Type** param_types = nullptr;

            if (param_count > 0) {
                param_types =
                    static_cast<Type**>(arena_alloc(ctx->arena, param_count * sizeof(Type*)));
                for (size_t i = 0; i < param_count; i++) {
                    // Each parameter gets a fresh type variable
                    param_types[i] = type_infer_fresh_var(ctx);
                }
            }

            // Infer body type
            Type* body_type = nullptr;
            if (expr->as.lambda.is_expression && expr->as.lambda.body_expr) {
                body_type = type_infer_expr(ctx, expr->as.lambda.body_expr);
            } else {
                // Block body - would need to analyze return statements
                body_type = type_infer_fresh_var(ctx);
            }

            return type_function(ctx->types, param_types, param_count, body_type, false);
        }

        case EXPR_ASSIGNMENT: {
            Type* target = type_infer_expr(ctx, expr->as.assign.target);
            Type* value = type_infer_expr(ctx, expr->as.assign.value);

            type_infer_constrain_compatible(ctx, value, target, expr->location);

            return target;
        }

        default:
            return type_error(ctx->types);
    }
}

Type* type_infer_binary(TypeInferContext* ctx, const ASTExpr* expr) {
    if (!ctx || !expr || expr->type != EXPR_BINARY) {
        return type_error(ctx->types);
    }

    Type* left = type_infer_expr(ctx, expr->as.binary.left);
    Type* right = type_infer_expr(ctx, expr->as.binary.right);

    switch (expr->as.binary.op) {
        // Arithmetic operators
        case ASTTokenKind::PLUS:
        case ASTTokenKind::MINUS:
        case ASTTokenKind::STAR:
        case ASTTokenKind::SLASH:
        case ASTTokenKind::MODULO:
        case ASTTokenKind::POWER: {
            // Both operands must be numeric
            type_infer_constrain_arithmetic(ctx, left, expr->location);
            type_infer_constrain_arithmetic(ctx, right, expr->location);

            // Result type is common type
            Type* result = type_infer_fresh_var(ctx);
            type_infer_constrain_equal(ctx, result, left, expr->location); // NOLINT(readability-suspicious-call-argument)
            type_infer_constrain_equal(ctx, result, right, expr->location);

            return result;
        }

        // Comparison operators
        case ASTTokenKind::LESS:
        case ASTTokenKind::GREATER:
        case ASTTokenKind::LESS_EQUAL:
        case ASTTokenKind::GREATER_EQUAL: {
            // Operands must be comparable
            type_infer_constrain_equal(ctx, left, right, expr->location);
            return type_bool(ctx->types);
        }

        // Equality operators
        case ASTTokenKind::EQUAL:
        case ASTTokenKind::NOT_EQUAL:
            // Any types can be compared for equality
            return type_bool(ctx->types);

        // Logical operators
        case ASTTokenKind::AND:
        case ASTTokenKind::OR:
            type_infer_constrain_equal(ctx, left, type_bool(ctx->types), expr->location);
            type_infer_constrain_equal(ctx, right, type_bool(ctx->types), expr->location);
            return type_bool(ctx->types);

        // Bitwise operators
        case ASTTokenKind::BIT_AND:
        case ASTTokenKind::BIT_OR:
        case ASTTokenKind::BIT_XOR:
        case ASTTokenKind::LEFT_SHIFT:
        case ASTTokenKind::RIGHT_SHIFT:
            type_infer_constrain_equal(ctx, left, type_int(ctx->types), expr->location);
            type_infer_constrain_equal(ctx, right, type_int(ctx->types), expr->location);
            return type_int(ctx->types);

        default:
            return type_error(ctx->types);
    }
}

Type* type_infer_call(TypeInferContext* ctx, const ASTExpr* expr) {
    if (!ctx || !expr || expr->type != EXPR_CALL) {
        return type_error(ctx->types);
    }

    Type* callee = type_infer_expr(ctx, expr->as.call.callee);

    // Callee must be callable
    type_infer_constrain_callable(ctx, callee, expr->location);

    // Create return type variable
    Type* return_type = type_infer_fresh_var(ctx);
    type_infer_constrain_return_of(ctx, return_type, callee, expr->location);

    // Check arguments
    for (size_t i = 0; i < expr->as.call.arg_count; i++) {
        Type* arg_type = type_infer_expr(ctx, expr->as.call.arguments[i]);

        // Create constraint: arg_type compatible with parameter i
        TypeConstraint* c = alloc_constraint(ctx);
        if (c) {
            c->kind = CONSTRAINT_PARAM_OF;
            c->left = arg_type;
            c->right = callee;
            c->location = expr->location;
            c->data.param.param_index = i;
            add_constraint(ctx, c);
        }
    }

    return return_type;
}

Type* type_infer_index(TypeInferContext* ctx, const ASTExpr* expr) {
    if (!ctx || !expr || expr->type != EXPR_INDEX) {
        return type_error(ctx->types);
    }

    Type* array_type = type_infer_expr(ctx, expr->as.index.array);
    Type* index_type = type_infer_expr(ctx, expr->as.index.index);

    // Array must be indexable
    type_infer_constrain_indexable(ctx, array_type, expr->location);

    // Index must be int
    type_infer_constrain_equal(ctx, index_type, type_int(ctx->types), expr->location);

    // Result is element type
    Type* elem_type = type_infer_fresh_var(ctx);
    type_infer_constrain_element_of(ctx, elem_type, array_type, expr->location);

    return elem_type;
}

Type* type_infer_member(TypeInferContext* ctx, const ASTExpr* expr) {
    if (!ctx || !expr || expr->type != EXPR_MEMBER) {
        return type_error(ctx->types);
    }

    Type* object_type = type_infer_expr(ctx, expr->as.member.object);

    // Create field type variable
    Type* field_type = type_infer_fresh_var(ctx);

    type_infer_constrain_field(ctx, object_type, expr->as.member.member,
                               expr->as.member.member_length, field_type, expr->location);

    return field_type;
}

Type* type_infer_ternary(TypeInferContext* ctx, const ASTExpr* expr) {
    if (!ctx || !expr || expr->type != EXPR_TERNARY) {
        return type_error(ctx->types);
    }

    Type* cond_type = type_infer_expr(ctx, expr->as.ternary.condition);
    Type* then_type = type_infer_expr(ctx, expr->as.ternary.then_expr);
    Type* else_type = type_infer_expr(ctx, expr->as.ternary.else_expr);

    // Condition must be bool
    type_infer_constrain_equal(ctx, cond_type, type_bool(ctx->types), expr->location);

    // Both branches must have same type
    Type* result_type = type_infer_fresh_var(ctx);
    type_infer_constrain_equal(ctx, result_type, then_type, expr->location);
    type_infer_constrain_equal(ctx, result_type, else_type, expr->location);

    return result_type;
}

bool type_infer_stmt(TypeInferContext* ctx, const ASTStmt* stmt) {
    if (!ctx || !stmt) {
        return false;
    }

    switch (stmt->type) {
        case STMT_EXPRESSION:
            type_infer_expr(ctx, stmt->as.expression.expr);
            return true;

        case STMT_BLOCK:
            for (size_t i = 0; i < stmt->as.block.count; i++) {
                if (!type_infer_stmt(ctx, stmt->as.block.statements[i])) {
                    return false;
                }
            }
            return true;

        case STMT_IF: {
            Type* cond_type = type_infer_expr(ctx, stmt->as.if_stmt.condition);
            type_infer_constrain_equal(ctx, cond_type, type_bool(ctx->types), stmt->location);

            type_infer_stmt(ctx, stmt->as.if_stmt.then_branch);
            if (stmt->as.if_stmt.else_branch) {
                type_infer_stmt(ctx, stmt->as.if_stmt.else_branch);
            }
            return true;
        }

        case STMT_WHILE: {
            Type* cond_type = type_infer_expr(ctx, stmt->as.while_stmt.condition);
            type_infer_constrain_equal(ctx, cond_type, type_bool(ctx->types), stmt->location);
            type_infer_stmt(ctx, stmt->as.while_stmt.body);
            return true;
        }

        case STMT_FOR: {
            if (stmt->as.for_stmt.init) {
                type_infer_stmt(ctx, stmt->as.for_stmt.init);
            }
            if (stmt->as.for_stmt.condition) {
                Type* cond_type = type_infer_expr(ctx, stmt->as.for_stmt.condition);
                type_infer_constrain_equal(ctx, cond_type, type_bool(ctx->types), stmt->location);
            }
            if (stmt->as.for_stmt.increment) {
                type_infer_expr(ctx, stmt->as.for_stmt.increment);
            }
            type_infer_stmt(ctx, stmt->as.for_stmt.body);
            return true;
        }

        case STMT_RETURN: {
            if (stmt->as.return_stmt.value) {
                type_infer_expr(ctx, stmt->as.return_stmt.value);
            }
            return true;
        }

        case STMT_THROW: {
            if (stmt->as.throw_stmt.value) {
                type_infer_expr(ctx, stmt->as.throw_stmt.value);
            }
            return true;
        }

        case STMT_TRY: {
            // Infer types in try body
            if (stmt->as.try_catch.try_body) {
                type_infer_stmt(ctx, stmt->as.try_catch.try_body);
            }

            // Infer types in catch clauses
            for (size_t i = 0; i < stmt->as.try_catch.catch_count; i++) {
                if (stmt->as.try_catch.catch_clauses[i].body) {
                    type_infer_stmt(ctx, stmt->as.try_catch.catch_clauses[i].body);
                }
            }

            // Infer types in finally block
            if (stmt->as.try_catch.finally_body) {
                type_infer_stmt(ctx, stmt->as.try_catch.finally_body);
            }

            return true;
        }

        case STMT_BREAK:
        case STMT_CONTINUE:
        case STMT_EMPTY:
        default:
            return true;
    }
}

static bool type_infer_decl(TypeInferContext* ctx, const ASTDecl* decl) {
    if (!ctx || !decl) {
        return false;
    }

    switch (decl->type) {
        case DECL_VARIABLE: {
            if (decl->as.var.initializer) {
                type_infer_expr(ctx, decl->as.var.initializer);
            }
            return true;
        }

        case DECL_FUNCTION: {
            if (decl->as.func.body) {
                type_infer_stmt(ctx, decl->as.func.body);
            }
            return true;
        }

        default:
            return true;
    }
}

bool type_infer_program(TypeInferContext* ctx, const ASTProgram* program) {
    if (!ctx || !program) {
        return false;
    }

    // Phase 1: Generate constraints from declarations
    for (size_t i = 0; i < program->decl_count; i++) {
        type_infer_decl(ctx, program->declarations[i]);
    }

    // Phase 1b: Generate constraints from statements
    for (size_t i = 0; i < program->stmt_count; i++) {
        type_infer_stmt(ctx, program->statements[i]);
    }

    // Phase 2: Solve constraints
    return type_infer_solve(ctx);
}

Type* type_infer_var_decl(TypeInferContext* ctx, const ASTStmt* decl) {
    // This function is deprecated - use type_infer_decl instead
    (void)decl;
    return type_infer_fresh_var(ctx);
}

Type* type_infer_func_decl(TypeInferContext* ctx, const ASTStmt* func) {
    // This function is deprecated - use type_infer_decl instead
    (void)func;
    return type_infer_fresh_var(ctx);
}

// ============================================================================
// Instantiation and Generalization
// ============================================================================

Type* type_infer_instantiate(TypeInferContext* ctx, const Type* type) {
    if (!ctx || !type) {
        return nullptr;
    }

    // For now, just return the type as-is
    // Full implementation would replace bound variables with fresh ones
    return (Type*)type;
}

Type* type_infer_generalize(TypeInferContext* ctx, Type* type) {
    if (!ctx || !type) {
        return nullptr;
    }

    // For now, just return the type as-is
    // Full implementation would abstract over free type variables
    return type;
}

// ============================================================================
// Error Handling
// ============================================================================

bool type_infer_has_errors(const TypeInferContext* ctx) {
    return (ctx != nullptr) && ctx->error_count > 0;
}

size_t type_infer_error_count(const TypeInferContext* ctx) {
    return ctx ? ctx->error_count : 0;
}

const InferError* type_infer_get_error(const TypeInferContext* ctx, size_t index) {
    if (!ctx) {
        return nullptr;
    }

    size_t i = 0;
    for (InferError const* e = ctx->errors; e; e = e->next, i++) {
        if (i == index) {
            return e;
        }
    }
    return nullptr;
}

void type_infer_add_error(TypeInferContext* ctx, InferErrorCode code, const char* message,
                          Location location, const Type* expected, const Type* actual) {
    if (!ctx) {
        return;
    }

    InferError* err = alloc_error(ctx);
    if (!err) {
        return;
    }

    err->code = code;
    err->message = message;
    err->location = location;
    err->expected = expected;
    err->actual = actual;

    add_error(ctx, err);
}

const char* type_infer_error_message(InferErrorCode code) {
    switch (code) {
        case INFER_ERROR_NONE:
            return "No error";
        case INFER_ERROR_UNIFICATION:
            return "Type unification failed";
        case INFER_ERROR_OCCURS_CHECK:
            return "Infinite type detected";
        case INFER_ERROR_UNBOUND_VAR:
            return "Unbound type variable";
        case INFER_ERROR_NOT_CALLABLE:
            return "Expression is not callable";
        case INFER_ERROR_NOT_INDEXABLE:
            return "Expression is not indexable";
        case INFER_ERROR_NO_FIELD:
            return "Field not found";
        case INFER_ERROR_ARITY:
            return "Wrong number of arguments";
        case INFER_ERROR_AMBIGUOUS:
            return "Ambiguous type";
    }
    return "Unknown error";
}

// ============================================================================
// Debugging and Printing
// ============================================================================

const char* constraint_kind_name(ConstraintKind kind) {
    switch (kind) {
        case CONSTRAINT_EQUAL:
            return "EQUAL";
        case CONSTRAINT_COMPATIBLE:
            return "COMPATIBLE";
        case CONSTRAINT_ARITHMETIC:
            return "ARITHMETIC";
        case CONSTRAINT_COMPARABLE:
            return "COMPARABLE";
        case CONSTRAINT_INDEXABLE:
            return "INDEXABLE";
        case CONSTRAINT_CALLABLE:
            return "CALLABLE";
        case CONSTRAINT_HAS_FIELD:
            return "HAS_FIELD";
        case CONSTRAINT_ELEMENT_OF:
            return "ELEMENT_OF";
        case CONSTRAINT_RETURN_OF:
            return "RETURN_OF";
        case CONSTRAINT_PARAM_OF:
            return "PARAM_OF";
        case CONSTRAINT_INSTANCE_OF:
            return "INSTANCE_OF";
        case CONSTRAINT_DEFAULT:
            return "DEFAULT";
    }
    return "UNKNOWN";
}

void type_infer_print_constraints(const TypeInferContext* ctx) {
    if (!ctx) {
        return;
    }

    printf("Type Constraints (%zu):\n", ctx->constraint_count);

    size_t i = 0;
    for (TypeConstraint const* c = ctx->constraints; c; c = c->next, i++) {
        char buf1[256] = {0};
        char buf2[256] = {0};

        if (c->left) {
            type_to_string(c->left, buf1, sizeof(buf1));
        }
        if (c->right) {
            type_to_string(c->right, buf2, sizeof(buf2));
        }

        printf("  %zu. %s", i + 1, constraint_kind_name(c->kind));

        switch (c->kind) {
            case CONSTRAINT_EQUAL:
            case CONSTRAINT_COMPATIBLE:
            case CONSTRAINT_ELEMENT_OF:
            case CONSTRAINT_RETURN_OF:
                printf("(%s, %s)", buf1, buf2);
                break;
            case CONSTRAINT_HAS_FIELD:
                printf("(%s, .%.*s: %s)", buf1, (int)c->data.field.field_name_length,
                       c->data.field.field_name, buf2);
                break;
            case CONSTRAINT_PARAM_OF:
                printf("(%s, %s[%zu])", buf1, buf2, c->data.param.param_index);
                break;
            default:
                printf("(%s)", buf1);
                break;
        }

        printf(" at line %zu\n", c->location.line);
    }
}

void type_infer_print_substitution(const TypeInferContext* ctx) {
    if (!ctx) {
        return;
    }

    printf("Substitution (%zu bindings):\n", ctx->substitution.count);

    for (SubstitutionEntry const* e = ctx->substitution.entries; e; e = e->next) {
        char buf[256] = {0};
        type_to_string(e->type, buf, sizeof(buf));
        printf("  τ%u -> %s\n", e->var_id, buf);
    }
}

void type_infer_print_errors(const TypeInferContext* ctx) {
    if (!ctx) {
        return;
    }

    printf("Inference Errors (%zu):\n", ctx->error_count);

    for (InferError const* e = ctx->errors; e; e = e->next) {
        printf("  [%s] %s at line %zu\n", type_infer_error_message(e->code),
               e->message ? e->message : "", e->location.line);

        if (e->expected) {
            char buf[256] = {0};
            type_to_string(e->expected, buf, sizeof(buf));
            printf("    Expected: %s\n", buf);
        }
        if (e->actual) {
            char buf[256] = {0};
            type_to_string(e->actual, buf, sizeof(buf));
            printf("    Actual: %s\n", buf);
        }
    }
}

} // namespace vj::semantic
