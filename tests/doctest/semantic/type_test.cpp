/**
 * @file test_type.cpp
 * @brief Unit tests for the type system
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include "doctest/doctest.h"
#include "vj/type.hpp"
using enum TypeKind;
using enum TypeFlags;
#include "vj/arena.hpp"


#include <cstdio>
#include <cstring>

namespace vj::semantic {
bool type_struct_set_defining_module(TypeContext*, Type*, const char*);
bool type_struct_set_declaration_offset(Type*, size_t);
bool type_interface_set_defining_module(TypeContext*, Type*, const char*);
bool type_interface_set_declaration_offset(Type*, size_t);
}

// ============================================================================
// ============================================================================
// Context Initialization Tests
// ============================================================================

TEST_CASE("type_context_init") {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext ctx;
    REQUIRE_UNARY(type_context_init(&ctx, &arena));
    
    // Check all primitives are created
    REQUIRE((ctx.type_void) != (nullptr));
    REQUIRE((ctx.type_null) != (nullptr));
    REQUIRE((ctx.type_bool) != (nullptr));
    REQUIRE((ctx.type_int) != (nullptr));
    REQUIRE((ctx.type_float) != (nullptr));
    REQUIRE((ctx.type_string) != (nullptr));
    REQUIRE((ctx.type_any) != (nullptr));
    REQUIRE((ctx.type_never) != (nullptr));
    REQUIRE((ctx.type_unknown) != (nullptr));
    REQUIRE((ctx.type_error) != (nullptr));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_context_init_null") {
    Arena arena;
    arena_init(&arena, 4096);
    
    REQUIRE_FALSE(type_context_init(nullptr, &arena));
    
    TypeContext ctx;
    REQUIRE_FALSE(type_context_init(&ctx, nullptr));
    
    arena_destroy_contents(&arena);
    
}

// ============================================================================
// Primitive Type Tests
// ============================================================================

TEST_CASE("type_primitive_types") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    REQUIRE((type_void(&ctx)->kind) == (TYPE_VOID));
    REQUIRE((type_null(&ctx)->kind) == (TYPE_NULL));
    REQUIRE((type_bool(&ctx)->kind) == (TYPE_BOOL));
    REQUIRE((type_int(&ctx)->kind) == (TYPE_INT));
    REQUIRE((type_float(&ctx)->kind) == (TYPE_FLOAT));
    REQUIRE((type_string(&ctx)->kind) == (TYPE_STRING));
    REQUIRE((type_any(&ctx)->kind) == (TYPE_ANY));
    REQUIRE((type_never(&ctx)->kind) == (TYPE_NEVER));
    REQUIRE((type_unknown(&ctx)->kind) == (TYPE_UNKNOWN));
    REQUIRE((type_error(&ctx)->kind) == (TYPE_ERROR));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_primitive_types_builtin_flag") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    REQUIRE_UNARY(type_int(&ctx)->flags & TYPE_FLAG_BUILTIN);
    REQUIRE_UNARY(type_float(&ctx)->flags & TYPE_FLAG_BUILTIN);
    REQUIRE_UNARY(type_string(&ctx)->flags & TYPE_FLAG_BUILTIN);
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

// ============================================================================
// Type Kind Name Tests
// ============================================================================

TEST_CASE("type_type_kind_names") {
    REQUIRE(strcmp((type_kind_name(TYPE_VOID)), ("void")) == 0);
    REQUIRE(strcmp((type_kind_name(TYPE_NULL)), ("null")) == 0);
    REQUIRE(strcmp((type_kind_name(TYPE_BOOL)), ("bool")) == 0);
    REQUIRE(strcmp((type_kind_name(TYPE_INT)), ("int")) == 0);
    REQUIRE(strcmp((type_kind_name(TYPE_FLOAT)), ("float")) == 0);
    REQUIRE(strcmp((type_kind_name(TYPE_STRING)), ("string")) == 0);
    REQUIRE(strcmp((type_kind_name(TYPE_ARRAY)), ("array")) == 0);
    REQUIRE(strcmp((type_kind_name(TYPE_FUNCTION)), ("function")) == 0);
    REQUIRE(strcmp((type_kind_name(TYPE_STRUCT)), ("struct")) == 0);
    REQUIRE(strcmp((type_kind_name(TYPE_ANY)), ("any")) == 0);
    REQUIRE(strcmp((type_kind_name(TYPE_NEVER)), ("never")) == 0);
    REQUIRE(strcmp((type_kind_name(TYPE_UNKNOWN)), ("unknown")) == 0);
    REQUIRE(strcmp((type_kind_name(TYPE_ERROR)), ("error")) == 0);
    REQUIRE(strcmp((type_kind_name(TYPE_VAR)), ("var")) == 0);
    
}

// ============================================================================
// Type Query Tests
// ============================================================================

TEST_CASE("type_type_is_primitive") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    REQUIRE_UNARY(type_is_primitive(type_int(&ctx)));
    REQUIRE_UNARY(type_is_primitive(type_float(&ctx)));
    REQUIRE_UNARY(type_is_primitive(type_bool(&ctx)));
    REQUIRE_UNARY(type_is_primitive(type_string(&ctx)));
    REQUIRE_UNARY(type_is_primitive(type_void(&ctx)));
    REQUIRE_UNARY(type_is_primitive(type_null(&ctx)));
    
    REQUIRE_FALSE(type_is_primitive(type_any(&ctx)));
    REQUIRE_FALSE(type_is_primitive(type_error(&ctx)));

    Type const* arr = type_array(&ctx, type_int(&ctx), -1);
    REQUIRE_FALSE(type_is_primitive(arr));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_is_numeric") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    REQUIRE_UNARY(type_is_numeric(type_int(&ctx)));
    REQUIRE_UNARY(type_is_numeric(type_float(&ctx)));
    
    REQUIRE_FALSE(type_is_numeric(type_bool(&ctx)));
    REQUIRE_FALSE(type_is_numeric(type_string(&ctx)));
    REQUIRE_FALSE(type_is_numeric(type_void(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_is_function") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* func = type_function(&ctx, nullptr, 0, type_void(&ctx), false);
    REQUIRE_UNARY(type_is_function(func));
    REQUIRE_FALSE(type_is_function(type_int(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_is_array") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* arr = type_array(&ctx, type_int(&ctx), -1);
    REQUIRE_UNARY(type_is_array(arr));
    REQUIRE_FALSE(type_is_array(type_int(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_is_struct") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* s = type_struct(&ctx, "Point", 5, nullptr, 0);
    REQUIRE_UNARY(type_is_struct(s));
    REQUIRE_FALSE(type_is_struct(type_int(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

// ============================================================================
// Array Type Tests
// ============================================================================

TEST_CASE("type_array_type_dynamic") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* arr = type_array(&ctx, type_int(&ctx), -1);
    REQUIRE((arr) != (nullptr));
    REQUIRE((arr->kind) == (TYPE_ARRAY));
    REQUIRE((type_array_element(arr)) == (type_int(&ctx)));
    REQUIRE((type_array_size(arr)) == (-1));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_array_type_fixed") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* arr = type_array(&ctx, type_string(&ctx), 10);
    REQUIRE((arr) != (nullptr));
    REQUIRE((arr->kind) == (TYPE_ARRAY));
    REQUIRE((type_array_element(arr)) == (type_string(&ctx)));
    REQUIRE((type_array_size(arr)) == (10));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_array_type_nested") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    Type* inner = type_array(&ctx, type_int(&ctx), -1);
    Type const* outer = type_array(&ctx, inner, -1);

    REQUIRE((outer->kind) == (TYPE_ARRAY));
    REQUIRE((type_array_element(outer)->kind) == (TYPE_ARRAY));
    REQUIRE((type_array_element(type_array_element(outer))) == (type_int(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

// ============================================================================
// Function Type Tests
// ============================================================================

TEST_CASE("type_function_type_no_params") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* func = type_function(&ctx, nullptr, 0, type_void(&ctx), false);
    REQUIRE((func) != (nullptr));
    REQUIRE((func->kind) == (TYPE_FUNCTION));
    REQUIRE((type_function_param_count(func)) == (0));
    REQUIRE((type_function_return(func)) == (type_void(&ctx)));
    REQUIRE_FALSE(type_function_is_variadic(func));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_function_type_with_params") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    Type* params[] = { type_int(&ctx), type_string(&ctx) };
    Type const* func = type_function(&ctx, params, 2, type_bool(&ctx), false);

    REQUIRE((func) != (nullptr));
    REQUIRE((type_function_param_count(func)) == (2));
    REQUIRE((type_function_param(func, 0)) == (type_int(&ctx)));
    REQUIRE((type_function_param(func, 1)) == (type_string(&ctx)));
    REQUIRE((type_function_return(func)) == (type_bool(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_function_type_variadic") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    Type* params[] = { type_string(&ctx) };
    Type const* func = type_function(&ctx, params, 1, type_void(&ctx), true);

    REQUIRE_UNARY(type_function_is_variadic(func));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

// ============================================================================
// Struct Type Tests
// ============================================================================

TEST_CASE("type_struct_type_empty") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* s = type_struct(&ctx, "Empty", 5, nullptr, 0);
    REQUIRE((s) != (nullptr));
    REQUIRE((s->kind) == (TYPE_STRUCT));
    REQUIRE(strcmp((type_struct_name(s)), ("Empty")) == 0);
    REQUIRE((type_struct_field_count(s)) == (0));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_struct_type_with_fields") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    TypeField fields[] = {
        { "x", 1, type_int(&ctx), false, false },
        { "y", 1, type_int(&ctx), false, false },
    };

    Type const* s = type_struct(&ctx, "Point", 5, fields, 2);
    REQUIRE((s) != (nullptr));
    REQUIRE((type_struct_field_count(s)) == (2));
    
    const TypeField* fx = type_struct_field(s, 0);
    REQUIRE((fx) != (nullptr));
    REQUIRE((fx->name[0]) == ('x'));
    REQUIRE((fx->type) == (type_int(&ctx)));
    
    const TypeField* fy = type_struct_find_field(s, "y", 1);
    REQUIRE((fy) != (nullptr));
    REQUIRE((fy->type) == (type_int(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_struct_definition_module_owned") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    REQUIRE_UNARY(type_context_init(&ctx, &arena));

    Type* source = type_struct(&ctx, "Response", 8, nullptr, 0);
    Type* other = type_struct(&ctx, "Response", 8, nullptr, 0);
    REQUIRE((source) != (nullptr));
    REQUIRE((other) != (nullptr));
    char source_path[] = "/module/source.vj";
    REQUIRE_UNARY(vj::semantic::type_struct_set_defining_module(
        &ctx, source, source_path));
    REQUIRE_UNARY(vj::semantic::type_struct_set_defining_module(
        &ctx, other, "/module/other.vj"));
    REQUIRE_UNARY(vj::semantic::type_struct_set_declaration_offset(source, 0));
    REQUIRE_UNARY(vj::semantic::type_struct_set_declaration_offset(other, 37));
    REQUIRE_UNARY(source->as.structure.has_declaration_offset);
    REQUIRE_UNARY(source->as.structure.declaration_offset == 0);
    REQUIRE_UNARY(other->as.structure.declaration_offset == 37);
    REQUIRE_FALSE(vj::semantic::type_struct_set_declaration_offset(source, 37));
    source_path[1] = 'X';
    REQUIRE(strcmp((source->as.structure.defining_module_path), ("/module/source.vj")) == 0);
    REQUIRE(strcmp((other->as.structure.defining_module_path), ("/module/other.vj")) == 0);
    REQUIRE_UNARY(vj::semantic::type_struct_set_defining_module(
        &ctx, source, "/module/source.vj"));
    REQUIRE_FALSE(vj::semantic::type_struct_set_defining_module(
        &ctx, source, "/module/other.vj"));

    TypeParam parameter{"T", 1, nullptr, nullptr};
    Type* generic = type_struct_generic(&ctx, "Box", 3, nullptr, 0,
                                        &parameter, 1);
    REQUIRE((generic) != (nullptr));
    REQUIRE_UNARY(vj::semantic::type_struct_set_defining_module(
        &ctx, generic, "/module/source.vj"));
    REQUIRE_UNARY(vj::semantic::type_struct_set_declaration_offset(generic, 91));
    Type* arguments[] = {type_int(&ctx)};
    Type* instance = type_instantiate(&ctx, generic, arguments, 1);
    REQUIRE((instance) != (nullptr));
    REQUIRE((instance) != (ctx.type_error));
    REQUIRE(strcmp((instance->as.structure.defining_module_path), ("/module/source.vj")) == 0);
    REQUIRE_UNARY(instance->as.structure.has_declaration_offset);
    REQUIRE_UNARY(instance->as.structure.declaration_offset == 91);

    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_interface_definition_module_owned") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    REQUIRE_UNARY(type_context_init(&ctx, &arena));

    Type* source = type_interface(&ctx, "Service", 7, nullptr, 0, nullptr, 0,
                                  nullptr, 0, nullptr);
    Type* other = type_interface(&ctx, "Service", 7, nullptr, 0, nullptr, 0,
                                 nullptr, 0, nullptr);
    REQUIRE((source) != (nullptr));
    REQUIRE((other) != (nullptr));
    char source_path[] = "/module/source.vj";
    REQUIRE_UNARY(vj::semantic::type_interface_set_defining_module(
        &ctx, source, source_path));
    REQUIRE_UNARY(vj::semantic::type_interface_set_declaration_offset(source, 0));
    REQUIRE_UNARY(vj::semantic::type_interface_set_defining_module(
        &ctx, other, "/module/other.vj"));
    REQUIRE_UNARY(vj::semantic::type_interface_set_declaration_offset(other, 37));
    source_path[1] = 'X';
    REQUIRE(strcmp((source->as.interface_type.defining_module_path), ("/module/source.vj")) == 0);
    REQUIRE_UNARY(source->as.interface_type.has_declaration_offset);
    REQUIRE_UNARY(source->as.interface_type.declaration_offset == 0);
    REQUIRE_FALSE(vj::semantic::type_interface_set_declaration_offset(source, 37));
    REQUIRE_FALSE(vj::semantic::type_interface_set_defining_module(
        &ctx, source, "/module/other.vj"));
    REQUIRE(strcmp((other->as.interface_type.defining_module_path), ("/module/other.vj")) == 0);

    TypeParam parameter{"T", 1, nullptr, nullptr};
    Type* generic = type_interface_generic(&ctx, "Box", 3, nullptr, 0,
                                           nullptr, 0, nullptr, 0,
                                           &parameter, 1, nullptr);
    REQUIRE((generic) != (nullptr));
    REQUIRE_UNARY((generic->flags & TYPE_FLAG_GENERIC) != 0);
    REQUIRE_UNARY(vj::semantic::type_interface_set_defining_module(
        &ctx, generic, "/module/source.vj"));
    REQUIRE_UNARY(vj::semantic::type_interface_set_declaration_offset(generic, 91));
    Type* arguments[] = {type_int(&ctx)};
    Type* instance = type_instantiate(&ctx, generic, arguments, 1);
    REQUIRE((instance) != (nullptr));
    REQUIRE((instance) != (ctx.type_error));
    REQUIRE((instance) != (generic));
    REQUIRE_UNARY(instance->as.interface_type.applied_arg_count == 1);
    REQUIRE(strcmp((instance->as.interface_type.defining_module_path), ("/module/source.vj")) == 0);
    REQUIRE_UNARY(instance->as.interface_type.has_declaration_offset);
    REQUIRE_UNARY(instance->as.interface_type.declaration_offset == 91);

    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

// ============================================================================
// Union Type Tests
// ============================================================================

TEST_CASE("type_union_type_create") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    Type* variants[] = { type_int(&ctx), type_string(&ctx) };
    Type const* u = type_union(&ctx, variants, 2, nullptr, 0);

    REQUIRE((u) != (nullptr));
    REQUIRE((u->kind) == (TYPE_UNION));
    REQUIRE_UNARY(type_is_union(u));
    REQUIRE((type_union_variant_count(u)) == (2));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_union_type_single_variant") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    // Single variant should simplify to the variant itself
    Type* variants[] = { type_int(&ctx) };
    Type const* u = type_union(&ctx, variants, 1, nullptr, 0);

    REQUIRE((u) == (type_int(&ctx)));  // Should return the type directly
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_union_type_empty") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    // Empty union should be never type
    Type const* u = type_union(&ctx, nullptr, 0, nullptr, 0);
    REQUIRE((u) == (type_never(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_union_type_variant_access") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    Type* variants[] = { type_int(&ctx), type_string(&ctx), type_bool(&ctx) };
    Type const* u = type_union(&ctx, variants, 3, nullptr, 0);

    REQUIRE((type_union_variant(u, 0)) == (type_int(&ctx)));
    REQUIRE((type_union_variant(u, 1)) == (type_string(&ctx)));
    REQUIRE((type_union_variant(u, 2)) == (type_bool(&ctx)));
    REQUIRE((type_union_variant(u, 3)) == (nullptr));  // Out of bounds
    
    REQUIRE_UNARY(type_union_has_variant(u, type_int(&ctx)));
    REQUIRE_UNARY(type_union_has_variant(u, type_string(&ctx)));
    REQUIRE_FALSE(type_union_has_variant(u, type_float(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_union_type_compatibility") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    Type* variants[] = { type_int(&ctx), type_string(&ctx) };
    Type const* u = type_union(&ctx, variants, 2, nullptr, 0);

    // A variant should be compatible with its union
    REQUIRE_UNARY(type_compatible(u, type_int(&ctx)));
    REQUIRE_UNARY(type_compatible(u, type_string(&ctx)));
    REQUIRE_FALSE(type_compatible(u, type_float(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

// ============================================================================
// Pointer Type Tests
// ============================================================================

TEST_CASE("type_pointer_type_create") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* p = type_pointer(&ctx, type_int(&ctx), false);

    REQUIRE((p) != (nullptr));
    REQUIRE((p->kind) == (TYPE_POINTER));
    REQUIRE_UNARY(type_is_pointer(p));
    REQUIRE_FALSE(type_pointer_is_mutable(p));
    REQUIRE((type_pointer_pointee(p)) == (type_int(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_pointer_type_mutable") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* p = type_pointer(&ctx, type_int(&ctx), true);

    REQUIRE_UNARY(type_pointer_is_mutable(p));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_pointer_type_compatibility") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* mut_ptr = type_pointer(&ctx, type_int(&ctx), true);
    Type const* const_ptr = type_pointer(&ctx, type_int(&ctx), false);

    // Const pointer accepts mutable pointer
    REQUIRE_UNARY(type_compatible(const_ptr, mut_ptr));
    // Mutable pointer can't be assigned from const pointer (implicit in current design)
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_pointer_type_equality") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* p1 = type_pointer(&ctx, type_int(&ctx), false);
    Type const* p2 = type_pointer(&ctx, type_int(&ctx), false);
    Type const* p3 = type_pointer(&ctx, type_int(&ctx), true);
    Type const* p4 = type_pointer(&ctx, type_string(&ctx), false);

    REQUIRE_UNARY(type_equal(p1, p2));
    REQUIRE_FALSE(type_equal(p1, p3));  // Different mutability
    REQUIRE_FALSE(type_equal(p1, p4));  // Different pointee
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

// ============================================================================
// Reference Type Tests
// ============================================================================

TEST_CASE("type_reference_type_create") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* r = type_reference(&ctx, type_int(&ctx), false);

    REQUIRE((r) != (nullptr));
    REQUIRE((r->kind) == (TYPE_REFERENCE));
    REQUIRE_UNARY(type_is_reference(r));
    REQUIRE_FALSE(type_reference_is_mutable(r));
    REQUIRE((type_reference_target(r)) == (type_int(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_reference_type_mutable") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* r = type_reference(&ctx, type_int(&ctx), true);

    REQUIRE_UNARY(type_reference_is_mutable(r));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_reference_type_compatibility") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* mut_ref = type_reference(&ctx, type_int(&ctx), true);
    Type const* const_ref = type_reference(&ctx, type_int(&ctx), false);

    // Const reference accepts mutable reference
    REQUIRE_UNARY(type_compatible(const_ref, mut_ref));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_reference_type_equality") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* r1 = type_reference(&ctx, type_int(&ctx), false);
    Type const* r2 = type_reference(&ctx, type_int(&ctx), false);
    Type const* r3 = type_reference(&ctx, type_int(&ctx), true);
    Type const* r4 = type_reference(&ctx, type_string(&ctx), false);

    REQUIRE_UNARY(type_equal(r1, r2));
    REQUIRE_FALSE(type_equal(r1, r3));  // Different mutability
    REQUIRE_FALSE(type_equal(r1, r4));  // Different target
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

// ============================================================================
// Advanced Type to String Tests
// ============================================================================

TEST_CASE("type_type_to_string_union") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    Type* variants[] = { type_int(&ctx), type_string(&ctx) };
    Type const* u = type_union(&ctx, variants, 2, nullptr, 0);

    char buf[256];
    type_to_string(u, buf, sizeof(buf));
    REQUIRE(strcmp((buf), ("int | string")) == 0);
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_to_string_pointer") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* p = type_pointer(&ctx, type_int(&ctx), false);
    Type const* pm = type_pointer(&ctx, type_int(&ctx), true);

    char buf[256];
    type_to_string(p, buf, sizeof(buf));
    REQUIRE(strcmp((buf), ("*int")) == 0);
    
    type_to_string(pm, buf, sizeof(buf));
    REQUIRE(strcmp((buf), ("*mut int")) == 0);
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_to_string_reference") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* r = type_reference(&ctx, type_int(&ctx), false);
    Type const* rm = type_reference(&ctx, type_int(&ctx), true);

    char buf[256];
    type_to_string(r, buf, sizeof(buf));
    REQUIRE(strcmp((buf), ("&int")) == 0);
    
    type_to_string(rm, buf, sizeof(buf));
    REQUIRE(strcmp((buf), ("&mut int")) == 0);
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

// ============================================================================
// Type Variable Tests
// ============================================================================

TEST_CASE("type_type_var_create") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* v = type_var_new(&ctx, "T");
    REQUIRE((v) != (nullptr));
    REQUIRE((v->kind) == (TYPE_VAR));
    REQUIRE_UNARY(type_is_var(v));
    REQUIRE_FALSE(type_is_resolved(v));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_var_resolve") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    Type* v = type_var_new(&ctx, "T");
    REQUIRE_FALSE(type_is_resolved(v));
    
    REQUIRE_UNARY(type_var_resolve(v, type_int(&ctx)));
    REQUIRE_UNARY(type_is_resolved(v));
    REQUIRE((type_resolve(v)) == (type_int(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_has_unresolved_vars") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    Type* v = type_var_new(&ctx, "T");
    Type const* arr = type_array(&ctx, v, -1);

    REQUIRE_UNARY(type_has_unresolved_vars(v));
    REQUIRE_UNARY(type_has_unresolved_vars(arr));
    REQUIRE_FALSE(type_has_unresolved_vars(type_int(&ctx)));
    
    type_var_resolve(v, type_int(&ctx));
    REQUIRE_FALSE(type_has_unresolved_vars(v));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

// ============================================================================
// Type Modifier Tests
// ============================================================================

TEST_CASE("type_type_nullable_modifier") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* nullable_int = type_nullable(&ctx, type_int(&ctx));
    REQUIRE((nullable_int) != (nullptr));
    REQUIRE_UNARY(type_is_nullable(nullable_int));
    REQUIRE_FALSE(type_is_nullable(type_int(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_const_modifier") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* const_string = type_const(&ctx, type_string(&ctx));
    REQUIRE((const_string) != (nullptr));
    REQUIRE_UNARY(type_is_const(const_string));
    REQUIRE_FALSE(type_is_const(type_string(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

// ============================================================================
// Type Equality Tests
// ============================================================================

TEST_CASE("type_type_equal_primitives") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    REQUIRE_UNARY(type_equal(type_int(&ctx), type_int(&ctx)));
    REQUIRE_UNARY(type_equal(type_float(&ctx), type_float(&ctx)));
    REQUIRE_FALSE(type_equal(type_int(&ctx), type_float(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_equal_arrays") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* arr1 = type_array(&ctx, type_int(&ctx), -1);
    Type const* arr2 = type_array(&ctx, type_int(&ctx), -1);
    Type const* arr3 = type_array(&ctx, type_float(&ctx), -1);
    Type const* arr4 = type_array(&ctx, type_int(&ctx), 10);

    REQUIRE_UNARY(type_equal(arr1, arr2));
    REQUIRE_FALSE(type_equal(arr1, arr3));
    REQUIRE_FALSE(type_equal(arr1, arr4));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_equal_functions") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    Type* params1[] = { type_int(&ctx) };
    Type* params2[] = { type_int(&ctx) };
    Type* params3[] = { type_float(&ctx) };

    Type const* f1 = type_function(&ctx, params1, 1, type_bool(&ctx), false);
    Type const* f2 = type_function(&ctx, params2, 1, type_bool(&ctx), false);
    Type const* f3 = type_function(&ctx, params3, 1, type_bool(&ctx), false);
    Type const* f4 = type_function(&ctx, params1, 1, type_int(&ctx), false);

    REQUIRE_UNARY(type_equal(f1, f2));
    REQUIRE_FALSE(type_equal(f1, f3));
    REQUIRE_FALSE(type_equal(f1, f4));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_equal_recursive_structs") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    TypeField field{};
    field.name = "next";
    field.name_length = 4;
    Type* first = type_struct(&ctx, "Node", 4, &field, 1);
    Type* second = type_struct(&ctx, "Node", 4, &field, 1);
    REQUIRE((first) != (nullptr));
    REQUIRE((second) != (nullptr));
    // Construct two independently allocated recursive schemas. Equality must
    // compare their shape without recursing forever through the self edge.
    first->as.structure.fields[0].type = first;
    second->as.structure.fields[0].type = second;
    REQUIRE_UNARY(type_equal(first, second));

    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_equal_with_vars") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    Type* v = type_var_new(&ctx, "T");
    type_var_resolve(v, type_int(&ctx));
    
    REQUIRE_UNARY(type_equal(v, type_int(&ctx)));
    REQUIRE_UNARY(type_equal(type_int(&ctx), v));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

// ============================================================================
// Type Compatibility Tests
// ============================================================================

TEST_CASE("type_type_compatible_same") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    REQUIRE_UNARY(type_compatible(type_int(&ctx), type_int(&ctx)));
    REQUIRE_UNARY(type_compatible(type_string(&ctx), type_string(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_compatible_any") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    REQUIRE_UNARY(type_compatible(type_any(&ctx), type_int(&ctx)));
    REQUIRE_UNARY(type_compatible(type_any(&ctx), type_string(&ctx)));
    REQUIRE_UNARY(type_compatible(type_any(&ctx), type_any(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_compatible_int_to_float") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    // int -> float is allowed (promotion)
    REQUIRE_UNARY(type_compatible(type_float(&ctx), type_int(&ctx)));
    // float -> int is not allowed (narrowing)
    REQUIRE_FALSE(type_compatible(type_int(&ctx), type_float(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_compatible_nullable") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* nullable_int = type_nullable(&ctx, type_int(&ctx));

    // null -> int? is allowed
    REQUIRE_UNARY(type_compatible(nullable_int, type_null(&ctx)));
    // int -> int? is allowed
    REQUIRE_UNARY(type_compatible(nullable_int, type_int(&ctx)));
    // null -> int is not allowed
    REQUIRE_FALSE(type_compatible(type_int(&ctx), type_null(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

// ============================================================================
// Common Type Tests
// ============================================================================

TEST_CASE("type_type_common_same") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    REQUIRE((type_common(&ctx, type_int(&ctx), type_int(&ctx))) == (type_int(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_common_numeric") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    // int + float -> float
    REQUIRE((type_common(&ctx, type_int(&ctx), type_float(&ctx))) == (type_float(&ctx)));
    REQUIRE((type_common(&ctx, type_float(&ctx), type_int(&ctx))) == (type_float(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_common_null") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    REQUIRE((type_common(&ctx, type_null(&ctx), type_int(&ctx))) == (type_int(&ctx)));
    REQUIRE((type_common(&ctx, type_string(&ctx), type_null(&ctx))) == (type_string(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_common_error") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    // Incompatible types return error
    Type const* common = type_common(&ctx, type_int(&ctx), type_string(&ctx));
    REQUIRE_UNARY(type_is_error(common));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

// ============================================================================
// Type to String Tests
// ============================================================================

TEST_CASE("type_type_to_string_primitives") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    char buffer[256];
    
    type_to_string(type_int(&ctx), buffer, sizeof(buffer));
    REQUIRE(strcmp((buffer), ("int")) == 0);
    
    type_to_string(type_float(&ctx), buffer, sizeof(buffer));
    REQUIRE(strcmp((buffer), ("float")) == 0);
    
    type_to_string(type_string(&ctx), buffer, sizeof(buffer));
    REQUIRE(strcmp((buffer), ("string")) == 0);
    
    type_to_string(type_bool(&ctx), buffer, sizeof(buffer));
    REQUIRE(strcmp((buffer), ("bool")) == 0);
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_to_string_array") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    char buffer[256];

    Type const* arr = type_array(&ctx, type_int(&ctx), -1);
    type_to_string(arr, buffer, sizeof(buffer));
    REQUIRE(strcmp((buffer), ("[int]")) == 0);

    Type const* arr_fixed = type_array(&ctx, type_string(&ctx), 5);
    type_to_string(arr_fixed, buffer, sizeof(buffer));
    REQUIRE(strcmp((buffer), ("[string; 5]")) == 0);
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_to_string_function") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    char buffer[256];

    Type const* func = type_function(&ctx, nullptr, 0, type_void(&ctx), false);
    type_to_string(func, buffer, sizeof(buffer));
    REQUIRE(strcmp((buffer), ("() -> void")) == 0);
    
    Type* params[] = { type_int(&ctx), type_string(&ctx) };
    Type const* func2 = type_function(&ctx, params, 2, type_bool(&ctx), false);
    type_to_string(func2, buffer, sizeof(buffer));
    REQUIRE(strcmp((buffer), ("(int, string) -> bool")) == 0);
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_to_string_nullable") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    char buffer[256];

    Type const* nullable_int = type_nullable(&ctx, type_int(&ctx));
    type_to_string(nullable_int, buffer, sizeof(buffer));
    REQUIRE(strcmp((buffer), ("int?")) == 0);
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

// ============================================================================
// Type Size Tests
// ============================================================================

TEST_CASE("type_type_size_primitives") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    REQUIRE((type_size(type_void(&ctx))) == (0));
    REQUIRE((type_size(type_bool(&ctx))) == (1));
    REQUIRE((type_size(type_int(&ctx))) == (8));
    REQUIRE((type_size(type_float(&ctx))) == (8));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

TEST_CASE("type_type_alignment_primitives") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    REQUIRE((type_alignment(type_bool(&ctx))) == (1));
    REQUIRE((type_alignment(type_int(&ctx))) == (8));
    REQUIRE((type_alignment(type_float(&ctx))) == (8));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    
}

// ============================================================================
// Null Safety Tests
// ============================================================================

TEST_CASE("type_null_safety") {
    REQUIRE_FALSE(type_is_primitive(nullptr));
    REQUIRE_FALSE(type_is_numeric(nullptr));
    REQUIRE_FALSE(type_is_nullable(nullptr));
    REQUIRE_FALSE(type_is_function(nullptr));
    REQUIRE_FALSE(type_is_array(nullptr));
    REQUIRE_FALSE(type_is_struct(nullptr));
    REQUIRE_FALSE(type_is_var(nullptr));
    REQUIRE_FALSE(type_is_error(nullptr));
    // nullptr == nullptr is true (pointer equality)
    REQUIRE_UNARY(type_equal(nullptr, nullptr));
    REQUIRE_FALSE(type_compatible(nullptr, nullptr));
    REQUIRE((type_array_element(nullptr)) == (nullptr));
    REQUIRE((type_function_return(nullptr)) == (nullptr));
    REQUIRE((type_struct_name(nullptr)) == (nullptr));
    
}

TEST_CASE("type_task_result_substitution") {
    Arena* arena = arena_create(16384);
    TypeContext ctx;
    REQUIRE_UNARY(type_context_init(&ctx, arena));
    Type* variable = type_var_new(&ctx, "T");
    Type* task = vj::semantic::type_task(&ctx, variable);
    REQUIRE_UNARY(task && type_has_unresolved_vars(task));
    const char* names[] = {"T"};
    size_t lengths[] = {1};
    Type* arguments[] = {type_string(&ctx)};
    TypeSubstitution* substitution = type_substitution_create(&ctx, names, lengths, arguments, 1);
    REQUIRE_UNARY(substitution != nullptr);
    Type* concrete = type_substitute(&ctx, task, substitution);
    REQUIRE_UNARY(concrete && concrete->kind == TYPE_TASK);
    REQUIRE_UNARY(type_equal(concrete->as.task.result_type, type_string(&ctx)));
    REQUIRE_FALSE(type_has_unresolved_vars(concrete));
    REQUIRE_UNARY(type_has_unresolved_vars(task));
    Type* nullable = type_nullable(&ctx, task);
    Type* nullableConcrete = type_substitute(&ctx, nullable, substitution);
    REQUIRE_UNARY(nullableConcrete && type_is_nullable(nullableConcrete));
    REQUIRE_UNARY(type_equal(nullableConcrete->as.task.result_type, type_string(&ctx)));
    Type* nonnullable = vj::semantic::type_task(&ctx, type_string(&ctx));
    REQUIRE_UNARY(type_compatible(nullableConcrete, nonnullable));
    REQUIRE_FALSE(type_compatible(nonnullable, nullableConcrete));
    REQUIRE_FALSE(type_equal(nonnullable, nullableConcrete));
    type_context_destroy(&ctx);
    arena_destroy(arena);
    
}

TEST_CASE("type_task_result_identity") {
    Arena* arena = arena_create(16384);
    TypeContext ctx;
    REQUIRE_UNARY(type_context_init(&ctx, arena));
    Type* integer = vj::semantic::type_task(&ctx, type_int(&ctx));
    Type* same = vj::semantic::type_task(&ctx, type_int(&ctx));
    Type* floating = vj::semantic::type_task(&ctx, type_float(&ctx));
    Type* nested = vj::semantic::type_task(&ctx, integer);
    REQUIRE_UNARY(integer && same && floating && nested);
    REQUIRE((integer->kind) == (TYPE_TASK));
    REQUIRE_UNARY(type_equal(integer, same));
    REQUIRE_UNARY(type_compatible(integer, same));
    REQUIRE_FALSE(type_compatible(floating, integer));
    REQUIRE_FALSE(type_equal(nested, integer));
    REQUIRE((vj::semantic::type_task(nullptr, type_int(&ctx))) == (nullptr));
    REQUIRE((vj::semantic::type_task(&ctx, nullptr)) == (nullptr));
    char text[64];
    type_to_string(nested, text, sizeof(text));
    REQUIRE_UNARY(strcmp(text, "Task<Task<int>>") == 0);
    Type* empty = vj::semantic::type_task(&ctx, type_void(&ctx));
    REQUIRE_UNARY(empty != nullptr);
    REQUIRE_FALSE(type_equal(empty, integer));
    type_context_destroy(&ctx);
    arena_destroy(arena);
    
}

// ============================================================================
// Main
// ============================================================================

