/**
 * @file test_type.cpp
 * @brief Unit tests for the type system
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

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
// Test Framework
// ============================================================================

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) [[maybe_unused]] static bool test_##name(void)

#define RUN_TEST(name) do { \
    printf("  Testing %s... ", #name); \
    if (test_##name()) { \
        printf("PASSED\n"); \
        tests_passed++; \
    } else { \
        printf("FAILED\n"); \
        tests_failed++; \
    } \
} while (0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("\n    ASSERT FAILED: %s (line %d)\n", #cond, __LINE__); \
        return false; \
    } \
} while (0)

#define ASSERT_EQ(a, b) do { \
    if ((a) != (b)) { \
        printf("\n    ASSERT_EQ FAILED: %s != %s (line %d)\n", #a, #b, __LINE__); \
        return false; \
    } \
} while (0)

#define ASSERT_NE(a, b) do { \
    if ((a) == (b)) { \
        printf("\n    ASSERT_NE FAILED: %s == %s (line %d)\n", #a, #b, __LINE__); \
        return false; \
    } \
} while (0)

#define ASSERT_TRUE(cond) ASSERT(cond)
#define ASSERT_FALSE(cond) ASSERT(!(cond))
#define ASSERT_STREQ(a, b) ASSERT(strcmp((a), (b)) == 0)

// ============================================================================
// Context Initialization Tests
// ============================================================================

TEST(context_init) {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext ctx;
    ASSERT_TRUE(type_context_init(&ctx, &arena));
    
    // Check all primitives are created
    ASSERT_NE(ctx.type_void, nullptr);
    ASSERT_NE(ctx.type_null, nullptr);
    ASSERT_NE(ctx.type_bool, nullptr);
    ASSERT_NE(ctx.type_int, nullptr);
    ASSERT_NE(ctx.type_float, nullptr);
    ASSERT_NE(ctx.type_string, nullptr);
    ASSERT_NE(ctx.type_any, nullptr);
    ASSERT_NE(ctx.type_never, nullptr);
    ASSERT_NE(ctx.type_unknown, nullptr);
    ASSERT_NE(ctx.type_error, nullptr);
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(context_init_null) {
    Arena arena;
    arena_init(&arena, 4096);
    
    ASSERT_FALSE(type_context_init(nullptr, &arena));
    
    TypeContext ctx;
    ASSERT_FALSE(type_context_init(&ctx, nullptr));
    
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Primitive Type Tests
// ============================================================================

TEST(primitive_types) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    ASSERT_EQ(type_void(&ctx)->kind, TYPE_VOID);
    ASSERT_EQ(type_null(&ctx)->kind, TYPE_NULL);
    ASSERT_EQ(type_bool(&ctx)->kind, TYPE_BOOL);
    ASSERT_EQ(type_int(&ctx)->kind, TYPE_INT);
    ASSERT_EQ(type_float(&ctx)->kind, TYPE_FLOAT);
    ASSERT_EQ(type_string(&ctx)->kind, TYPE_STRING);
    ASSERT_EQ(type_any(&ctx)->kind, TYPE_ANY);
    ASSERT_EQ(type_never(&ctx)->kind, TYPE_NEVER);
    ASSERT_EQ(type_unknown(&ctx)->kind, TYPE_UNKNOWN);
    ASSERT_EQ(type_error(&ctx)->kind, TYPE_ERROR);
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(primitive_types_builtin_flag) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    ASSERT(type_int(&ctx)->flags & TYPE_FLAG_BUILTIN);
    ASSERT(type_float(&ctx)->flags & TYPE_FLAG_BUILTIN);
    ASSERT(type_string(&ctx)->flags & TYPE_FLAG_BUILTIN);
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Type Kind Name Tests
// ============================================================================

TEST(type_kind_names) {
    ASSERT_STREQ(type_kind_name(TYPE_VOID), "void");
    ASSERT_STREQ(type_kind_name(TYPE_NULL), "null");
    ASSERT_STREQ(type_kind_name(TYPE_BOOL), "bool");
    ASSERT_STREQ(type_kind_name(TYPE_INT), "int");
    ASSERT_STREQ(type_kind_name(TYPE_FLOAT), "float");
    ASSERT_STREQ(type_kind_name(TYPE_STRING), "string");
    ASSERT_STREQ(type_kind_name(TYPE_ARRAY), "array");
    ASSERT_STREQ(type_kind_name(TYPE_FUNCTION), "function");
    ASSERT_STREQ(type_kind_name(TYPE_STRUCT), "struct");
    ASSERT_STREQ(type_kind_name(TYPE_ANY), "any");
    ASSERT_STREQ(type_kind_name(TYPE_NEVER), "never");
    ASSERT_STREQ(type_kind_name(TYPE_UNKNOWN), "unknown");
    ASSERT_STREQ(type_kind_name(TYPE_ERROR), "error");
    ASSERT_STREQ(type_kind_name(TYPE_VAR), "var");
    return true;
}

// ============================================================================
// Type Query Tests
// ============================================================================

TEST(type_is_primitive) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    ASSERT_TRUE(type_is_primitive(type_int(&ctx)));
    ASSERT_TRUE(type_is_primitive(type_float(&ctx)));
    ASSERT_TRUE(type_is_primitive(type_bool(&ctx)));
    ASSERT_TRUE(type_is_primitive(type_string(&ctx)));
    ASSERT_TRUE(type_is_primitive(type_void(&ctx)));
    ASSERT_TRUE(type_is_primitive(type_null(&ctx)));
    
    ASSERT_FALSE(type_is_primitive(type_any(&ctx)));
    ASSERT_FALSE(type_is_primitive(type_error(&ctx)));

    Type const* arr = type_array(&ctx, type_int(&ctx), -1);
    ASSERT_FALSE(type_is_primitive(arr));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_is_numeric) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    ASSERT_TRUE(type_is_numeric(type_int(&ctx)));
    ASSERT_TRUE(type_is_numeric(type_float(&ctx)));
    
    ASSERT_FALSE(type_is_numeric(type_bool(&ctx)));
    ASSERT_FALSE(type_is_numeric(type_string(&ctx)));
    ASSERT_FALSE(type_is_numeric(type_void(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_is_function) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* func = type_function(&ctx, nullptr, 0, type_void(&ctx), false);
    ASSERT_TRUE(type_is_function(func));
    ASSERT_FALSE(type_is_function(type_int(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_is_array) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* arr = type_array(&ctx, type_int(&ctx), -1);
    ASSERT_TRUE(type_is_array(arr));
    ASSERT_FALSE(type_is_array(type_int(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_is_struct) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* s = type_struct(&ctx, "Point", 5, nullptr, 0);
    ASSERT_TRUE(type_is_struct(s));
    ASSERT_FALSE(type_is_struct(type_int(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Array Type Tests
// ============================================================================

TEST(array_type_dynamic) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* arr = type_array(&ctx, type_int(&ctx), -1);
    ASSERT_NE(arr, nullptr);
    ASSERT_EQ(arr->kind, TYPE_ARRAY);
    ASSERT_EQ(type_array_element(arr), type_int(&ctx));
    ASSERT_EQ(type_array_size(arr), -1);
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(array_type_fixed) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* arr = type_array(&ctx, type_string(&ctx), 10);
    ASSERT_NE(arr, nullptr);
    ASSERT_EQ(arr->kind, TYPE_ARRAY);
    ASSERT_EQ(type_array_element(arr), type_string(&ctx));
    ASSERT_EQ(type_array_size(arr), 10);
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(array_type_nested) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    Type* inner = type_array(&ctx, type_int(&ctx), -1);
    Type const* outer = type_array(&ctx, inner, -1);

    ASSERT_EQ(outer->kind, TYPE_ARRAY);
    ASSERT_EQ(type_array_element(outer)->kind, TYPE_ARRAY);
    ASSERT_EQ(type_array_element(type_array_element(outer)), type_int(&ctx));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Function Type Tests
// ============================================================================

TEST(function_type_no_params) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* func = type_function(&ctx, nullptr, 0, type_void(&ctx), false);
    ASSERT_NE(func, nullptr);
    ASSERT_EQ(func->kind, TYPE_FUNCTION);
    ASSERT_EQ(type_function_param_count(func), 0);
    ASSERT_EQ(type_function_return(func), type_void(&ctx));
    ASSERT_FALSE(type_function_is_variadic(func));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(function_type_with_params) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    Type* params[] = { type_int(&ctx), type_string(&ctx) };
    Type const* func = type_function(&ctx, params, 2, type_bool(&ctx), false);

    ASSERT_NE(func, nullptr);
    ASSERT_EQ(type_function_param_count(func), 2);
    ASSERT_EQ(type_function_param(func, 0), type_int(&ctx));
    ASSERT_EQ(type_function_param(func, 1), type_string(&ctx));
    ASSERT_EQ(type_function_return(func), type_bool(&ctx));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(function_type_variadic) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    Type* params[] = { type_string(&ctx) };
    Type const* func = type_function(&ctx, params, 1, type_void(&ctx), true);

    ASSERT_TRUE(type_function_is_variadic(func));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Struct Type Tests
// ============================================================================

TEST(struct_type_empty) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* s = type_struct(&ctx, "Empty", 5, nullptr, 0);
    ASSERT_NE(s, nullptr);
    ASSERT_EQ(s->kind, TYPE_STRUCT);
    ASSERT_STREQ(type_struct_name(s), "Empty");
    ASSERT_EQ(type_struct_field_count(s), 0);
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(struct_type_with_fields) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    TypeField fields[] = {
        { "x", 1, type_int(&ctx), false, false },
        { "y", 1, type_int(&ctx), false, false },
    };

    Type const* s = type_struct(&ctx, "Point", 5, fields, 2);
    ASSERT_NE(s, nullptr);
    ASSERT_EQ(type_struct_field_count(s), 2);
    
    const TypeField* fx = type_struct_field(s, 0);
    ASSERT_NE(fx, nullptr);
    ASSERT_EQ(fx->name[0], 'x');
    ASSERT_EQ(fx->type, type_int(&ctx));
    
    const TypeField* fy = type_struct_find_field(s, "y", 1);
    ASSERT_NE(fy, nullptr);
    ASSERT_EQ(fy->type, type_int(&ctx));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(struct_definition_module_owned) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    ASSERT_TRUE(type_context_init(&ctx, &arena));

    Type* source = type_struct(&ctx, "Response", 8, nullptr, 0);
    Type* other = type_struct(&ctx, "Response", 8, nullptr, 0);
    ASSERT_NE(source, nullptr);
    ASSERT_NE(other, nullptr);
    char source_path[] = "/module/source.vj";
    ASSERT_TRUE(vj::semantic::type_struct_set_defining_module(
        &ctx, source, source_path));
    ASSERT_TRUE(vj::semantic::type_struct_set_defining_module(
        &ctx, other, "/module/other.vj"));
    ASSERT_TRUE(vj::semantic::type_struct_set_declaration_offset(source, 0));
    ASSERT_TRUE(vj::semantic::type_struct_set_declaration_offset(other, 37));
    ASSERT_TRUE(source->as.structure.has_declaration_offset);
    ASSERT_TRUE(source->as.structure.declaration_offset == 0);
    ASSERT_TRUE(other->as.structure.declaration_offset == 37);
    ASSERT_FALSE(vj::semantic::type_struct_set_declaration_offset(source, 37));
    source_path[1] = 'X';
    ASSERT_STREQ(source->as.structure.defining_module_path, "/module/source.vj");
    ASSERT_STREQ(other->as.structure.defining_module_path, "/module/other.vj");
    ASSERT_TRUE(vj::semantic::type_struct_set_defining_module(
        &ctx, source, "/module/source.vj"));
    ASSERT_FALSE(vj::semantic::type_struct_set_defining_module(
        &ctx, source, "/module/other.vj"));

    TypeParam parameter{"T", 1, nullptr, nullptr};
    Type* generic = type_struct_generic(&ctx, "Box", 3, nullptr, 0,
                                        &parameter, 1);
    ASSERT_NE(generic, nullptr);
    ASSERT_TRUE(vj::semantic::type_struct_set_defining_module(
        &ctx, generic, "/module/source.vj"));
    ASSERT_TRUE(vj::semantic::type_struct_set_declaration_offset(generic, 91));
    Type* arguments[] = {type_int(&ctx)};
    Type* instance = type_instantiate(&ctx, generic, arguments, 1);
    ASSERT_NE(instance, nullptr);
    ASSERT_NE(instance, ctx.type_error);
    ASSERT_STREQ(instance->as.structure.defining_module_path, "/module/source.vj");
    ASSERT_TRUE(instance->as.structure.has_declaration_offset);
    ASSERT_TRUE(instance->as.structure.declaration_offset == 91);

    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(interface_definition_module_owned) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    ASSERT_TRUE(type_context_init(&ctx, &arena));

    Type* source = type_interface(&ctx, "Service", 7, nullptr, 0, nullptr, 0,
                                  nullptr, 0, nullptr);
    Type* other = type_interface(&ctx, "Service", 7, nullptr, 0, nullptr, 0,
                                 nullptr, 0, nullptr);
    ASSERT_NE(source, nullptr);
    ASSERT_NE(other, nullptr);
    char source_path[] = "/module/source.vj";
    ASSERT_TRUE(vj::semantic::type_interface_set_defining_module(
        &ctx, source, source_path));
    ASSERT_TRUE(vj::semantic::type_interface_set_declaration_offset(source, 0));
    ASSERT_TRUE(vj::semantic::type_interface_set_defining_module(
        &ctx, other, "/module/other.vj"));
    ASSERT_TRUE(vj::semantic::type_interface_set_declaration_offset(other, 37));
    source_path[1] = 'X';
    ASSERT_STREQ(source->as.interface_type.defining_module_path, "/module/source.vj");
    ASSERT_TRUE(source->as.interface_type.has_declaration_offset);
    ASSERT_TRUE(source->as.interface_type.declaration_offset == 0);
    ASSERT_FALSE(vj::semantic::type_interface_set_declaration_offset(source, 37));
    ASSERT_FALSE(vj::semantic::type_interface_set_defining_module(
        &ctx, source, "/module/other.vj"));
    ASSERT_STREQ(other->as.interface_type.defining_module_path, "/module/other.vj");

    TypeParam parameter{"T", 1, nullptr, nullptr};
    Type* generic = type_interface_generic(&ctx, "Box", 3, nullptr, 0,
                                           nullptr, 0, nullptr, 0,
                                           &parameter, 1, nullptr);
    ASSERT_NE(generic, nullptr);
    ASSERT_TRUE((generic->flags & TYPE_FLAG_GENERIC) != 0);
    ASSERT_TRUE(vj::semantic::type_interface_set_defining_module(
        &ctx, generic, "/module/source.vj"));
    ASSERT_TRUE(vj::semantic::type_interface_set_declaration_offset(generic, 91));
    Type* arguments[] = {type_int(&ctx)};
    Type* instance = type_instantiate(&ctx, generic, arguments, 1);
    ASSERT_NE(instance, nullptr);
    ASSERT_NE(instance, ctx.type_error);
    ASSERT_NE(instance, generic);
    ASSERT_TRUE(instance->as.interface_type.applied_arg_count == 1);
    ASSERT_STREQ(instance->as.interface_type.defining_module_path,
                 "/module/source.vj");
    ASSERT_TRUE(instance->as.interface_type.has_declaration_offset);
    ASSERT_TRUE(instance->as.interface_type.declaration_offset == 91);

    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Union Type Tests
// ============================================================================

TEST(union_type_create) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    Type* variants[] = { type_int(&ctx), type_string(&ctx) };
    Type const* u = type_union(&ctx, variants, 2, nullptr, 0);

    ASSERT_NE(u, nullptr);
    ASSERT_EQ(u->kind, TYPE_UNION);
    ASSERT_TRUE(type_is_union(u));
    ASSERT_EQ(type_union_variant_count(u), 2);
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(union_type_single_variant) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    // Single variant should simplify to the variant itself
    Type* variants[] = { type_int(&ctx) };
    Type const* u = type_union(&ctx, variants, 1, nullptr, 0);

    ASSERT_EQ(u, type_int(&ctx));  // Should return the type directly
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(union_type_empty) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    // Empty union should be never type
    Type const* u = type_union(&ctx, nullptr, 0, nullptr, 0);
    ASSERT_EQ(u, type_never(&ctx));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(union_type_variant_access) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    Type* variants[] = { type_int(&ctx), type_string(&ctx), type_bool(&ctx) };
    Type const* u = type_union(&ctx, variants, 3, nullptr, 0);

    ASSERT_EQ(type_union_variant(u, 0), type_int(&ctx));
    ASSERT_EQ(type_union_variant(u, 1), type_string(&ctx));
    ASSERT_EQ(type_union_variant(u, 2), type_bool(&ctx));
    ASSERT_EQ(type_union_variant(u, 3), nullptr);  // Out of bounds
    
    ASSERT_TRUE(type_union_has_variant(u, type_int(&ctx)));
    ASSERT_TRUE(type_union_has_variant(u, type_string(&ctx)));
    ASSERT_FALSE(type_union_has_variant(u, type_float(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(union_type_compatibility) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    Type* variants[] = { type_int(&ctx), type_string(&ctx) };
    Type const* u = type_union(&ctx, variants, 2, nullptr, 0);

    // A variant should be compatible with its union
    ASSERT_TRUE(type_compatible(u, type_int(&ctx)));
    ASSERT_TRUE(type_compatible(u, type_string(&ctx)));
    ASSERT_FALSE(type_compatible(u, type_float(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Pointer Type Tests
// ============================================================================

TEST(pointer_type_create) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* p = type_pointer(&ctx, type_int(&ctx), false);

    ASSERT_NE(p, nullptr);
    ASSERT_EQ(p->kind, TYPE_POINTER);
    ASSERT_TRUE(type_is_pointer(p));
    ASSERT_FALSE(type_pointer_is_mutable(p));
    ASSERT_EQ(type_pointer_pointee(p), type_int(&ctx));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(pointer_type_mutable) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* p = type_pointer(&ctx, type_int(&ctx), true);

    ASSERT_TRUE(type_pointer_is_mutable(p));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(pointer_type_compatibility) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* mut_ptr = type_pointer(&ctx, type_int(&ctx), true);
    Type const* const_ptr = type_pointer(&ctx, type_int(&ctx), false);

    // Const pointer accepts mutable pointer
    ASSERT_TRUE(type_compatible(const_ptr, mut_ptr));
    // Mutable pointer can't be assigned from const pointer (implicit in current design)
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(pointer_type_equality) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* p1 = type_pointer(&ctx, type_int(&ctx), false);
    Type const* p2 = type_pointer(&ctx, type_int(&ctx), false);
    Type const* p3 = type_pointer(&ctx, type_int(&ctx), true);
    Type const* p4 = type_pointer(&ctx, type_string(&ctx), false);

    ASSERT_TRUE(type_equal(p1, p2));
    ASSERT_FALSE(type_equal(p1, p3));  // Different mutability
    ASSERT_FALSE(type_equal(p1, p4));  // Different pointee
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Reference Type Tests
// ============================================================================

TEST(reference_type_create) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* r = type_reference(&ctx, type_int(&ctx), false);

    ASSERT_NE(r, nullptr);
    ASSERT_EQ(r->kind, TYPE_REFERENCE);
    ASSERT_TRUE(type_is_reference(r));
    ASSERT_FALSE(type_reference_is_mutable(r));
    ASSERT_EQ(type_reference_target(r), type_int(&ctx));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(reference_type_mutable) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* r = type_reference(&ctx, type_int(&ctx), true);

    ASSERT_TRUE(type_reference_is_mutable(r));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(reference_type_compatibility) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* mut_ref = type_reference(&ctx, type_int(&ctx), true);
    Type const* const_ref = type_reference(&ctx, type_int(&ctx), false);

    // Const reference accepts mutable reference
    ASSERT_TRUE(type_compatible(const_ref, mut_ref));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(reference_type_equality) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* r1 = type_reference(&ctx, type_int(&ctx), false);
    Type const* r2 = type_reference(&ctx, type_int(&ctx), false);
    Type const* r3 = type_reference(&ctx, type_int(&ctx), true);
    Type const* r4 = type_reference(&ctx, type_string(&ctx), false);

    ASSERT_TRUE(type_equal(r1, r2));
    ASSERT_FALSE(type_equal(r1, r3));  // Different mutability
    ASSERT_FALSE(type_equal(r1, r4));  // Different target
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Advanced Type to String Tests
// ============================================================================

TEST(type_to_string_union) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    Type* variants[] = { type_int(&ctx), type_string(&ctx) };
    Type const* u = type_union(&ctx, variants, 2, nullptr, 0);

    char buf[256];
    type_to_string(u, buf, sizeof(buf));
    ASSERT_STREQ(buf, "int | string");
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_to_string_pointer) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* p = type_pointer(&ctx, type_int(&ctx), false);
    Type const* pm = type_pointer(&ctx, type_int(&ctx), true);

    char buf[256];
    type_to_string(p, buf, sizeof(buf));
    ASSERT_STREQ(buf, "*int");
    
    type_to_string(pm, buf, sizeof(buf));
    ASSERT_STREQ(buf, "*mut int");
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_to_string_reference) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* r = type_reference(&ctx, type_int(&ctx), false);
    Type const* rm = type_reference(&ctx, type_int(&ctx), true);

    char buf[256];
    type_to_string(r, buf, sizeof(buf));
    ASSERT_STREQ(buf, "&int");
    
    type_to_string(rm, buf, sizeof(buf));
    ASSERT_STREQ(buf, "&mut int");
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Type Variable Tests
// ============================================================================

TEST(type_var_create) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* v = type_var_new(&ctx, "T");
    ASSERT_NE(v, nullptr);
    ASSERT_EQ(v->kind, TYPE_VAR);
    ASSERT_TRUE(type_is_var(v));
    ASSERT_FALSE(type_is_resolved(v));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_var_resolve) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    Type* v = type_var_new(&ctx, "T");
    ASSERT_FALSE(type_is_resolved(v));
    
    ASSERT_TRUE(type_var_resolve(v, type_int(&ctx)));
    ASSERT_TRUE(type_is_resolved(v));
    ASSERT_EQ(type_resolve(v), type_int(&ctx));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_has_unresolved_vars) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    Type* v = type_var_new(&ctx, "T");
    Type const* arr = type_array(&ctx, v, -1);

    ASSERT_TRUE(type_has_unresolved_vars(v));
    ASSERT_TRUE(type_has_unresolved_vars(arr));
    ASSERT_FALSE(type_has_unresolved_vars(type_int(&ctx)));
    
    type_var_resolve(v, type_int(&ctx));
    ASSERT_FALSE(type_has_unresolved_vars(v));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Type Modifier Tests
// ============================================================================

TEST(type_nullable_modifier) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* nullable_int = type_nullable(&ctx, type_int(&ctx));
    ASSERT_NE(nullable_int, nullptr);
    ASSERT_TRUE(type_is_nullable(nullable_int));
    ASSERT_FALSE(type_is_nullable(type_int(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_const_modifier) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* const_string = type_const(&ctx, type_string(&ctx));
    ASSERT_NE(const_string, nullptr);
    ASSERT_TRUE(type_is_const(const_string));
    ASSERT_FALSE(type_is_const(type_string(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Type Equality Tests
// ============================================================================

TEST(type_equal_primitives) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    ASSERT_TRUE(type_equal(type_int(&ctx), type_int(&ctx)));
    ASSERT_TRUE(type_equal(type_float(&ctx), type_float(&ctx)));
    ASSERT_FALSE(type_equal(type_int(&ctx), type_float(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_equal_arrays) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* arr1 = type_array(&ctx, type_int(&ctx), -1);
    Type const* arr2 = type_array(&ctx, type_int(&ctx), -1);
    Type const* arr3 = type_array(&ctx, type_float(&ctx), -1);
    Type const* arr4 = type_array(&ctx, type_int(&ctx), 10);

    ASSERT_TRUE(type_equal(arr1, arr2));
    ASSERT_FALSE(type_equal(arr1, arr3));
    ASSERT_FALSE(type_equal(arr1, arr4));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_equal_functions) {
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

    ASSERT_TRUE(type_equal(f1, f2));
    ASSERT_FALSE(type_equal(f1, f3));
    ASSERT_FALSE(type_equal(f1, f4));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_equal_recursive_structs) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    TypeField field{};
    field.name = "next";
    field.name_length = 4;
    Type* first = type_struct(&ctx, "Node", 4, &field, 1);
    Type* second = type_struct(&ctx, "Node", 4, &field, 1);
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    // Construct two independently allocated recursive schemas. Equality must
    // compare their shape without recursing forever through the self edge.
    first->as.structure.fields[0].type = first;
    second->as.structure.fields[0].type = second;
    ASSERT_TRUE(type_equal(first, second));

    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_equal_with_vars) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    Type* v = type_var_new(&ctx, "T");
    type_var_resolve(v, type_int(&ctx));
    
    ASSERT_TRUE(type_equal(v, type_int(&ctx)));
    ASSERT_TRUE(type_equal(type_int(&ctx), v));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Type Compatibility Tests
// ============================================================================

TEST(type_compatible_same) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    ASSERT_TRUE(type_compatible(type_int(&ctx), type_int(&ctx)));
    ASSERT_TRUE(type_compatible(type_string(&ctx), type_string(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_compatible_any) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    ASSERT_TRUE(type_compatible(type_any(&ctx), type_int(&ctx)));
    ASSERT_TRUE(type_compatible(type_any(&ctx), type_string(&ctx)));
    ASSERT_TRUE(type_compatible(type_any(&ctx), type_any(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_compatible_int_to_float) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    // int -> float is allowed (promotion)
    ASSERT_TRUE(type_compatible(type_float(&ctx), type_int(&ctx)));
    // float -> int is not allowed (narrowing)
    ASSERT_FALSE(type_compatible(type_int(&ctx), type_float(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_compatible_nullable) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);

    Type const* nullable_int = type_nullable(&ctx, type_int(&ctx));

    // null -> int? is allowed
    ASSERT_TRUE(type_compatible(nullable_int, type_null(&ctx)));
    // int -> int? is allowed
    ASSERT_TRUE(type_compatible(nullable_int, type_int(&ctx)));
    // null -> int is not allowed
    ASSERT_FALSE(type_compatible(type_int(&ctx), type_null(&ctx)));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Common Type Tests
// ============================================================================

TEST(type_common_same) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    ASSERT_EQ(type_common(&ctx, type_int(&ctx), type_int(&ctx)), type_int(&ctx));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_common_numeric) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    // int + float -> float
    ASSERT_EQ(type_common(&ctx, type_int(&ctx), type_float(&ctx)), type_float(&ctx));
    ASSERT_EQ(type_common(&ctx, type_float(&ctx), type_int(&ctx)), type_float(&ctx));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_common_null) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    ASSERT_EQ(type_common(&ctx, type_null(&ctx), type_int(&ctx)), type_int(&ctx));
    ASSERT_EQ(type_common(&ctx, type_string(&ctx), type_null(&ctx)), type_string(&ctx));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_common_error) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    // Incompatible types return error
    Type const* common = type_common(&ctx, type_int(&ctx), type_string(&ctx));
    ASSERT_TRUE(type_is_error(common));
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Type to String Tests
// ============================================================================

TEST(type_to_string_primitives) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    char buffer[256];
    
    type_to_string(type_int(&ctx), buffer, sizeof(buffer));
    ASSERT_STREQ(buffer, "int");
    
    type_to_string(type_float(&ctx), buffer, sizeof(buffer));
    ASSERT_STREQ(buffer, "float");
    
    type_to_string(type_string(&ctx), buffer, sizeof(buffer));
    ASSERT_STREQ(buffer, "string");
    
    type_to_string(type_bool(&ctx), buffer, sizeof(buffer));
    ASSERT_STREQ(buffer, "bool");
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_to_string_array) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    char buffer[256];

    Type const* arr = type_array(&ctx, type_int(&ctx), -1);
    type_to_string(arr, buffer, sizeof(buffer));
    ASSERT_STREQ(buffer, "[int]");

    Type const* arr_fixed = type_array(&ctx, type_string(&ctx), 5);
    type_to_string(arr_fixed, buffer, sizeof(buffer));
    ASSERT_STREQ(buffer, "[string; 5]");
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_to_string_function) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    char buffer[256];

    Type const* func = type_function(&ctx, nullptr, 0, type_void(&ctx), false);
    type_to_string(func, buffer, sizeof(buffer));
    ASSERT_STREQ(buffer, "() -> void");
    
    Type* params[] = { type_int(&ctx), type_string(&ctx) };
    Type const* func2 = type_function(&ctx, params, 2, type_bool(&ctx), false);
    type_to_string(func2, buffer, sizeof(buffer));
    ASSERT_STREQ(buffer, "(int, string) -> bool");
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_to_string_nullable) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    char buffer[256];

    Type const* nullable_int = type_nullable(&ctx, type_int(&ctx));
    type_to_string(nullable_int, buffer, sizeof(buffer));
    ASSERT_STREQ(buffer, "int?");
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Type Size Tests
// ============================================================================

TEST(type_size_primitives) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    ASSERT_EQ(type_size(type_void(&ctx)), 0);
    ASSERT_EQ(type_size(type_bool(&ctx)), 1);
    ASSERT_EQ(type_size(type_int(&ctx)), 8);
    ASSERT_EQ(type_size(type_float(&ctx)), 8);
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_alignment_primitives) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext ctx;
    type_context_init(&ctx, &arena);
    
    ASSERT_EQ(type_alignment(type_bool(&ctx)), 1);
    ASSERT_EQ(type_alignment(type_int(&ctx)), 8);
    ASSERT_EQ(type_alignment(type_float(&ctx)), 8);
    
    type_context_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Null Safety Tests
// ============================================================================

TEST(null_safety) {
    ASSERT_FALSE(type_is_primitive(nullptr));
    ASSERT_FALSE(type_is_numeric(nullptr));
    ASSERT_FALSE(type_is_nullable(nullptr));
    ASSERT_FALSE(type_is_function(nullptr));
    ASSERT_FALSE(type_is_array(nullptr));
    ASSERT_FALSE(type_is_struct(nullptr));
    ASSERT_FALSE(type_is_var(nullptr));
    ASSERT_FALSE(type_is_error(nullptr));
    // nullptr == nullptr is true (pointer equality)
    ASSERT_TRUE(type_equal(nullptr, nullptr));
    ASSERT_FALSE(type_compatible(nullptr, nullptr));
    ASSERT_EQ(type_array_element(nullptr), nullptr);
    ASSERT_EQ(type_function_return(nullptr), nullptr);
    ASSERT_EQ(type_struct_name(nullptr), nullptr);
    return true;
}

TEST(task_result_substitution) {
    Arena* arena = arena_create(16384);
    TypeContext ctx;
    ASSERT_TRUE(type_context_init(&ctx, arena));
    Type* variable = type_var_new(&ctx, "T");
    Type* task = vj::semantic::type_task(&ctx, variable);
    ASSERT_TRUE(task && type_has_unresolved_vars(task));
    const char* names[] = {"T"};
    size_t lengths[] = {1};
    Type* arguments[] = {type_string(&ctx)};
    TypeSubstitution* substitution = type_substitution_create(&ctx, names, lengths, arguments, 1);
    ASSERT_TRUE(substitution != nullptr);
    Type* concrete = type_substitute(&ctx, task, substitution);
    ASSERT_TRUE(concrete && concrete->kind == TYPE_TASK);
    ASSERT_TRUE(type_equal(concrete->as.task.result_type, type_string(&ctx)));
    ASSERT_FALSE(type_has_unresolved_vars(concrete));
    ASSERT_TRUE(type_has_unresolved_vars(task));
    Type* nullable = type_nullable(&ctx, task);
    Type* nullableConcrete = type_substitute(&ctx, nullable, substitution);
    ASSERT_TRUE(nullableConcrete && type_is_nullable(nullableConcrete));
    ASSERT_TRUE(type_equal(nullableConcrete->as.task.result_type, type_string(&ctx)));
    Type* nonnullable = vj::semantic::type_task(&ctx, type_string(&ctx));
    ASSERT_TRUE(type_compatible(nullableConcrete, nonnullable));
    ASSERT_FALSE(type_compatible(nonnullable, nullableConcrete));
    ASSERT_FALSE(type_equal(nonnullable, nullableConcrete));
    type_context_destroy(&ctx);
    arena_destroy(arena);
    return true;
}

TEST(task_result_identity) {
    Arena* arena = arena_create(16384);
    TypeContext ctx;
    ASSERT_TRUE(type_context_init(&ctx, arena));
    Type* integer = vj::semantic::type_task(&ctx, type_int(&ctx));
    Type* same = vj::semantic::type_task(&ctx, type_int(&ctx));
    Type* floating = vj::semantic::type_task(&ctx, type_float(&ctx));
    Type* nested = vj::semantic::type_task(&ctx, integer);
    ASSERT_TRUE(integer && same && floating && nested);
    ASSERT_EQ(integer->kind, TYPE_TASK);
    ASSERT_TRUE(type_equal(integer, same));
    ASSERT_TRUE(type_compatible(integer, same));
    ASSERT_FALSE(type_compatible(floating, integer));
    ASSERT_FALSE(type_equal(nested, integer));
    ASSERT_EQ(vj::semantic::type_task(nullptr, type_int(&ctx)), nullptr);
    ASSERT_EQ(vj::semantic::type_task(&ctx, nullptr), nullptr);
    char text[64];
    type_to_string(nested, text, sizeof(text));
    ASSERT_TRUE(strcmp(text, "Task<Task<int>>") == 0);
    Type* empty = vj::semantic::type_task(&ctx, type_void(&ctx));
    ASSERT_TRUE(empty != nullptr);
    ASSERT_FALSE(type_equal(empty, integer));
    type_context_destroy(&ctx);
    arena_destroy(arena);
    return true;
}

// ============================================================================
// Main
// ============================================================================

static void run_type_context_tests(void) {
    printf("Context Initialization Tests:\n");
    RUN_TEST(context_init);
    RUN_TEST(context_init_null);

}

static void run_type_query_tests(void) {
    printf("\nPrimitive Type Tests:\n");
    RUN_TEST(primitive_types);
    RUN_TEST(primitive_types_builtin_flag);

    printf("\nType Kind Name Tests:\n");
    RUN_TEST(type_kind_names);

    printf("\nType Query Tests:\n");
    RUN_TEST(type_is_primitive);
    RUN_TEST(type_is_numeric);
    RUN_TEST(type_is_function);
    RUN_TEST(type_is_array);
    RUN_TEST(type_is_struct);

}

static void run_type_container_tests(void) {
    printf("\nArray Type Tests:\n");
    RUN_TEST(array_type_dynamic);
    RUN_TEST(array_type_fixed);
    RUN_TEST(array_type_nested);

}

static void run_type_function_tests(void) {
    printf("\nFunction Type Tests:\n");
    RUN_TEST(function_type_no_params);
    RUN_TEST(function_type_with_params);
    RUN_TEST(function_type_variadic);
}

static void run_type_struct_tests(void) {
    printf("\nStruct Type Tests:\n");
    RUN_TEST(struct_type_empty);
    RUN_TEST(struct_type_with_fields);
    RUN_TEST(struct_definition_module_owned);
    RUN_TEST(interface_definition_module_owned);

}

static void run_type_union_tests(void) {
    printf("\nUnion Type Tests:\n");
    RUN_TEST(union_type_create);
    RUN_TEST(union_type_single_variant);
    RUN_TEST(union_type_empty);
    RUN_TEST(union_type_variant_access);
    RUN_TEST(union_type_compatibility);

}

static void run_type_pointer_tests(void) {
    printf("\nPointer Type Tests:\n");
    RUN_TEST(pointer_type_create);
    RUN_TEST(pointer_type_mutable);
    RUN_TEST(pointer_type_compatibility);
    RUN_TEST(pointer_type_equality);

}

static void run_type_reference_tests(void) {
    printf("\nReference Type Tests:\n");
    RUN_TEST(reference_type_create);
    RUN_TEST(reference_type_mutable);
    RUN_TEST(reference_type_compatibility);
    RUN_TEST(reference_type_equality);
}

static void run_type_string_and_variable_tests(void) {
    printf("\nAdvanced Type to String Tests:\n");
    RUN_TEST(type_to_string_union);
    RUN_TEST(type_to_string_pointer);
    RUN_TEST(type_to_string_reference);

    printf("\nType Variable Tests:\n");
    RUN_TEST(type_var_create);
    RUN_TEST(type_var_resolve);
    RUN_TEST(type_has_unresolved_vars);

}

static void run_type_modifier_tests(void) {
    printf("\nType Modifier Tests:\n");
    RUN_TEST(type_nullable_modifier);
    RUN_TEST(type_const_modifier);

}

static void run_type_equality_tests(void) {
    printf("\nType Equality Tests:\n");
    RUN_TEST(type_equal_primitives);
    RUN_TEST(type_equal_arrays);
    RUN_TEST(type_equal_functions);
    RUN_TEST(type_equal_recursive_structs);
    RUN_TEST(type_equal_with_vars);
}

static void run_type_compatibility_core_tests(void) {
    printf("\nType Compatibility Tests:\n");
    RUN_TEST(type_compatible_same);
    RUN_TEST(type_compatible_any);
    RUN_TEST(type_compatible_int_to_float);
    RUN_TEST(type_compatible_nullable);

    printf("\nCommon Type Tests:\n");
    RUN_TEST(type_common_same);
    RUN_TEST(type_common_numeric);
    RUN_TEST(type_common_null);
    RUN_TEST(type_common_error);

}

static void run_type_format_tests(void) {
    printf("\nType to String Tests:\n");
    RUN_TEST(type_to_string_primitives);
    RUN_TEST(type_to_string_array);
    RUN_TEST(type_to_string_function);
    RUN_TEST(type_to_string_nullable);

    printf("\nType Size Tests:\n");
    RUN_TEST(type_size_primitives);
    RUN_TEST(type_alignment_primitives);

}

static void run_type_safety_tests(void) {
    printf("\nNull Safety Tests:\n");
    RUN_TEST(null_safety);
}

int main(void) {
    printf("Running Type System Tests\n");
    printf("=========================\n\n");

    RUN_TEST(task_result_identity);
    RUN_TEST(task_result_substitution);
    run_type_context_tests();
    run_type_query_tests();
    run_type_container_tests();
    run_type_function_tests();
    run_type_struct_tests();
    run_type_union_tests();
    run_type_pointer_tests();
    run_type_reference_tests();
    run_type_string_and_variable_tests();
    run_type_modifier_tests();
    run_type_equality_tests();
    run_type_compatibility_core_tests();
    run_type_format_tests();
    run_type_safety_tests();
    
    printf("\n=========================\n");
    printf("Tests passed: %d\n", tests_passed);
    printf("Tests failed: %d\n", tests_failed);
    printf("Total: %d\n", tests_passed + tests_failed);
    
    return tests_failed > 0 ? 1 : 0;
}
