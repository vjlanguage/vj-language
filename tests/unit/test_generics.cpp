/**
 * @file test_generics.cpp
 * @brief Unit tests for generic type system (Week 13 test.hpp migration)
 *
 * Build: zig build test-generics
 * Rollback: -Duse_cpp_generics_tests=false
 */

#include "test.h"
#include "test.hpp"

#include "vj/arena.hpp"
#include "vj/type.hpp"
using enum TypeKind;
using enum TypeFlags;


#include <cstring>

namespace {

struct GenericsFixture : vj::test::TestFixture {
private:
    Arena test_arena{};
    TypeContext ctx{};

public:
    void SetUp() override {
        arena_init(&test_arena, static_cast<size_t>(1024) * 1024);
        type_context_init(&ctx, &test_arena);
    }

    void TearDown() override {
        type_context_destroy(&ctx);
        arena_destroy_contents(&test_arena);
    }

    TypeContext& context() { return ctx; }
};

}  // namespace

// Test: Create a generic struct type
TEST(test_generic_struct_creation) {
    vj::test::FixtureRunner<GenericsFixture> fx;
    TypeContext& ctx = fx->context();

    // Create type parameter T
    TypeParam params[1];
    params[0].name = "T";
    params[0].name_length = 1;
    params[0].constraint = nullptr;
    params[0].default_type = nullptr;

    // Create a field of type T (represented as a type variable)
    Type* t_var = type_var_new(&ctx, "T");
    TypeField fields[1];
    fields[0].name = "value";
    fields[0].name_length = 5;
    fields[0].type = t_var;
    fields[0].is_optional = false;
    fields[0].is_readonly = false;

    // Create Box<T> struct
    Type const* box_generic = type_struct_generic(&ctx, "Box", 3, fields, 1, params, 1);

    EXPECT(box_generic != nullptr);
    EXPECT(box_generic->kind == TYPE_STRUCT);
    EXPECT(type_is_generic(box_generic));
    EXPECT(type_struct_type_param_count(box_generic) == 1);

    TypeParam const* box_params = type_struct_type_params(box_generic);
    EXPECT(box_params != nullptr);
    EXPECT(strncmp(box_params[0].name, "T", 1) == 0);
}

// Test: Instantiate generic struct with concrete type
TEST(test_generic_struct_instantiation) {
    vj::test::FixtureRunner<GenericsFixture> fx;
    TypeContext& ctx = fx->context();

    // Create type parameter T
    TypeParam params[1];
    params[0].name = "T";
    params[0].name_length = 1;
    params[0].constraint = nullptr;
    params[0].default_type = nullptr;

    // Create a field of type T
    Type* t_var = type_var_new(&ctx, "T");
    TypeField fields[1];
    fields[0].name = "value";
    fields[0].name_length = 5;
    fields[0].type = t_var;
    fields[0].is_optional = false;
    fields[0].is_readonly = false;

    // Create Box<T> struct
    Type* box_generic = type_struct_generic(&ctx, "Box", 3, fields, 1, params, 1);

    // Instantiate Box<int>
    Type* type_args[1] = {type_int(&ctx)};
    Type const* box_int = type_instantiate(&ctx, box_generic, type_args, 1);

    EXPECT(box_int != nullptr);
    EXPECT(box_int->kind == TYPE_STRUCT);
    EXPECT(!type_is_generic(box_int));  // Instantiated type is not generic

    // Check field type is now int
    const TypeField* field = type_struct_field(box_int, 0);
    EXPECT(field != nullptr);
    EXPECT(field->type == type_int(&ctx));
}

// Test: Type substitution
TEST(test_type_substitution) {
    vj::test::FixtureRunner<GenericsFixture> fx;
    TypeContext& ctx = fx->context();

    // Create substitution: T -> int
    const char* param_names[] = {"T"};
    size_t param_lengths[] = {1};
    Type* param_types[] = {type_int(&ctx)};

    TypeSubstitution const* subst =
        type_substitution_create(&ctx, param_names, param_lengths, param_types, 1);
    EXPECT(subst != nullptr);

    // Lookup T
    Type const* result = type_substitution_lookup(subst, "T", 1);
    EXPECT(result == type_int(&ctx));

    // Lookup non-existent U
    result = type_substitution_lookup(subst, "U", 1);
    EXPECT(result == nullptr);
}

// Test: Substitute in array type
TEST(test_substitute_array) {
    vj::test::FixtureRunner<GenericsFixture> fx;
    TypeContext& ctx = fx->context();

    // Create []T (dynamic array of T)
    Type* t_var = type_var_new(&ctx, "T");
    Type* array_t = type_array(&ctx, t_var, -1);

    // Create substitution: T -> string
    const char* param_names[] = {"T"};
    size_t param_lengths[] = {1};
    Type* param_types[] = {type_string(&ctx)};

    TypeSubstitution const* subst =
        type_substitution_create(&ctx, param_names, param_lengths, param_types, 1);

    // Substitute: []T -> []string
    Type const* array_string = type_substitute(&ctx, array_t, subst);

    EXPECT(array_string != nullptr);
    EXPECT(array_string->kind == TYPE_ARRAY);
    EXPECT(type_array_element(array_string) == type_string(&ctx));
}

// Test: Substitute in function type
TEST(test_substitute_function) {
    vj::test::FixtureRunner<GenericsFixture> fx;
    TypeContext& ctx = fx->context();

    // Create (T) -> T
    Type* t_var = type_var_new(&ctx, "T");
    Type* params[] = {t_var};
    Type* func_t = type_function(&ctx, params, 1, t_var, false);

    // Create substitution: T -> float
    const char* param_names[] = {"T"};
    size_t param_lengths[] = {1};
    Type* param_types[] = {type_float(&ctx)};

    TypeSubstitution const* subst =
        type_substitution_create(&ctx, param_names, param_lengths, param_types, 1);

    // Substitute: (T) -> T => (float) -> float
    Type const* func_float = type_substitute(&ctx, func_t, subst);

    EXPECT(func_float != nullptr);
    EXPECT(func_float->kind == TYPE_FUNCTION);
    EXPECT(type_function_return(func_float) == type_float(&ctx));
    EXPECT(type_function_param(func_float, 0) == type_float(&ctx));
}

TEST(test_substitute_outer_type_preserves_generic_function) {
    vj::test::FixtureRunner<GenericsFixture> fx;
    TypeContext& ctx = fx->context();

    Type* outer_t = type_var_new(&ctx, "T");
    Type* local_u = type_var_new(&ctx, "U");
    TypeParam local_param = {"U", 1, type_any(&ctx), nullptr};
    Type* params[] = {outer_t, local_u};
    Type* method = type_function_generic(&ctx, &local_param, 1, params, 2, local_u, false);

    const char* names[] = {"T"};
    size_t lengths[] = {1};
    Type* replacements[] = {type_string(&ctx)};
    TypeSubstitution const* subst = type_substitution_create(&ctx, names, lengths, replacements, 1);
    Type const* specialized = type_substitute(&ctx, method, subst);

    EXPECT(specialized != nullptr);
    EXPECT(specialized->kind == TYPE_FUNCTION);
    EXPECT((specialized->flags & TYPE_FLAG_GENERIC) != 0);
    EXPECT(specialized->as.function.type_param_count == 1);
    EXPECT(specialized->as.function.type_params[0].constraint == type_any(&ctx));
    EXPECT(type_function_param(specialized, 0) == type_string(&ctx));
    EXPECT(type_function_param(specialized, 1) == local_u);
    EXPECT(type_function_return(specialized) == local_u);
}

TEST(test_substitute_alias_parameter_metadata) {
    vj::test::FixtureRunner<GenericsFixture> fx;
    TypeContext& ctx = fx->context();

    Type* type_var = type_var_new(&ctx, "T");
    TypeParam alias_param = {"T", 1, type_any(&ctx), type_var};
    Type* alias = type_alias(&ctx, "Alias", 5, type_var, &alias_param, 1);
    EXPECT(alias != nullptr);

    const char* names[] = {"T"};
    size_t lengths[] = {1};
    Type* replacements[] = {type_int(&ctx)};
    TypeSubstitution const* subst = type_substitution_create(&ctx, names, lengths, replacements, 1);
    Type const* specialized = type_substitute(&ctx, alias, subst);

    EXPECT(specialized != nullptr);
    EXPECT(specialized->kind == TYPE_ALIAS);
    EXPECT(specialized->as.alias.aliased_type->kind == TYPE_INT);
    EXPECT(specialized->as.alias.type_params[0].constraint->kind == TYPE_ANY);
    EXPECT(specialized->as.alias.type_params[0].default_type->kind == TYPE_INT);
}

TEST(test_instantiate_generic_alias) {
    vj::test::FixtureRunner<GenericsFixture> fx;
    TypeContext& ctx = fx->context();

    Type* type_var = type_var_new(&ctx, "T");
    TypeParam alias_param = {"T", 1, nullptr, nullptr};
    Type* alias = type_alias(&ctx, "List", 4,
                             type_array(&ctx, type_var, -1), &alias_param, 1);
    Type* args[] = {type_string(&ctx)};
    Type const* specialized = type_instantiate(&ctx, alias, args, 1);

    EXPECT(specialized != nullptr);
    EXPECT(specialized->kind == TYPE_ARRAY);
    EXPECT(type_array_element(specialized) == type_string(&ctx));
}

// Test: Wrong number of type arguments
TEST(test_instantiate_wrong_arg_count) {
    vj::test::FixtureRunner<GenericsFixture> fx;
    TypeContext& ctx = fx->context();

    // Create Pair<A, B>
    TypeParam params[2];
    params[0].name = "A";
    params[0].name_length = 1;
    params[0].constraint = nullptr;
    params[0].default_type = nullptr;
    params[1].name = "B";
    params[1].name_length = 1;
    params[1].constraint = nullptr;
    params[1].default_type = nullptr;

    Type* a_var = type_var_new(&ctx, "A");
    Type* b_var = type_var_new(&ctx, "B");
    TypeField fields[2];
    fields[0].name = "first";
    fields[0].name_length = 5;
    fields[0].type = a_var;
    fields[0].is_optional = false;
    fields[0].is_readonly = false;
    fields[1].name = "second";
    fields[1].name_length = 6;
    fields[1].type = b_var;
    fields[1].is_optional = false;
    fields[1].is_readonly = false;

    Type* pair_generic = type_struct_generic(&ctx, "Pair", 4, fields, 2, params, 2);

    // Try to instantiate with only 1 argument (should fail - no defaults)
    Type* type_args[1] = {type_int(&ctx)};
    Type const* result = type_instantiate(&ctx, pair_generic, type_args, 1);

    EXPECT(result == type_error(&ctx));
}

// Test: Instantiation cache returns same instance
TEST(test_instantiation_cache) {
    vj::test::FixtureRunner<GenericsFixture> fx;
    TypeContext& ctx = fx->context();

    // Initialize cache
    type_instantiation_cache_init(&ctx);

    // Create Box<T>
    TypeParam params[1];
    params[0].name = "T";
    params[0].name_length = 1;
    params[0].constraint = nullptr;
    params[0].default_type = nullptr;

    Type* t_var = type_var_new(&ctx, "T");
    TypeField fields[1];
    fields[0].name = "value";
    fields[0].name_length = 5;
    fields[0].type = t_var;
    fields[0].is_optional = false;
    fields[0].is_readonly = false;

    Type* box_generic = type_struct_generic(&ctx, "Box", 3, fields, 1, params, 1);

    // Instantiate Box<int> twice
    Type* type_args[1] = {type_int(&ctx)};
    Type const* box_int1 = type_instantiate(&ctx, box_generic, type_args, 1);
    Type const* box_int2 = type_instantiate(&ctx, box_generic, type_args, 1);

    // Should return the same cached instance
    EXPECT(box_int1 == box_int2);

    // Different type args should give different result
    Type* type_args2[1] = {type_string(&ctx)};
    Type const* box_string = type_instantiate(&ctx, box_generic, type_args2, 1);
    EXPECT(box_string != box_int1);

    // Verify cache stats
    size_t entry_count = 0;
    type_instantiation_cache_stats(&ctx, nullptr, &entry_count);
    EXPECT(entry_count == 2);  // Box<int> and Box<string>
}

// Test: Default type parameters
static Type* create_optional_with_default(TypeContext* ctx) {
    TypeParam params[1];
    params[0].name = "T";
    params[0].name_length = 1;
    params[0].constraint = nullptr;
    params[0].default_type = type_null(ctx);

    Type* t_var = type_var_new(ctx, "T");
    TypeField fields[1];
    fields[0].name = "value";
    fields[0].name_length = 5;
    fields[0].type = t_var;
    fields[0].is_optional = false;
    fields[0].is_readonly = false;
    return type_struct_generic(ctx, "Optional", 8, fields, 1, params, 1);
}

TEST(test_default_type_params) {
    vj::test::FixtureRunner<GenericsFixture> fx;
    TypeContext& ctx = fx->context();

    // Initialize cache
    type_instantiation_cache_init(&ctx);

    Type* optional_generic = create_optional_with_default(&ctx);

    // Instantiate with no args - should use default
    Type const* optional_null = type_instantiate(&ctx, optional_generic, nullptr, 0);

    EXPECT(optional_null != nullptr);
    EXPECT(optional_null != type_error(&ctx));
    EXPECT(optional_null->kind == TYPE_STRUCT);

    // Check field type is null (the default)
    const TypeField* field = type_struct_field(optional_null, 0);
    EXPECT(field != nullptr);
    EXPECT(field->type == type_null(&ctx));

    // Instantiate with explicit int arg - should override default
    Type* type_args[1] = {type_int(&ctx)};
    Type const* optional_int = type_instantiate(&ctx, optional_generic, type_args, 1);

    EXPECT(optional_int != nullptr);
    EXPECT(optional_int != type_error(&ctx));

    const TypeField* field2 = type_struct_field(optional_int, 0);
    EXPECT(field2 != nullptr);
    EXPECT(field2->type == type_int(&ctx));
}

// Test: Partial default type parameters
static Type* create_map_with_default_value(TypeContext* ctx) {
    TypeParam params[2];
    params[0].name = "K";
    params[0].name_length = 1;
    params[0].constraint = nullptr;
    params[0].default_type = nullptr;
    params[1].name = "V";
    params[1].name_length = 1;
    params[1].constraint = nullptr;
    params[1].default_type = type_any(ctx);

    Type* k_var = type_var_new(ctx, "K");
    Type* v_var = type_var_new(ctx, "V");
    TypeField fields[2];
    fields[0] = {"key", 3, k_var, false, false};
    fields[1] = {"value", 5, v_var, false, false};
    return type_struct_generic(ctx, "Map", 3, fields, 2, params, 2);
}

TEST(test_partial_default_params) {
    vj::test::FixtureRunner<GenericsFixture> fx;
    TypeContext& ctx = fx->context();

    Type* map_generic = create_map_with_default_value(&ctx);

    // Instantiate with only K=string (V uses default any)
    Type* type_args[1] = {type_string(&ctx)};
    Type const* map_string = type_instantiate(&ctx, map_generic, type_args, 1);

    EXPECT(map_string != nullptr);
    EXPECT(map_string != type_error(&ctx));
    EXPECT(map_string->kind == TYPE_STRUCT);

    // Check field types
    const TypeField* key_field = type_struct_field(map_string, 0);
    const TypeField* val_field = type_struct_field(map_string, 1);
    EXPECT(key_field->type == type_string(&ctx));
    EXPECT(val_field->type == type_any(&ctx));  // Default

    // Instantiate with both K=int, V=bool
    Type* type_args2[2] = {type_int(&ctx), type_bool(&ctx)};
    Type const* map_int_bool = type_instantiate(&ctx, map_generic, type_args2, 2);

    EXPECT(map_int_bool != nullptr);
    const TypeField* key_field2 = type_struct_field(map_int_bool, 0);
    const TypeField* val_field2 = type_struct_field(map_int_bool, 1);
    EXPECT(key_field2->type == type_int(&ctx));
    EXPECT(val_field2->type == type_bool(&ctx));
}
static void run_generic_core_tests();
static void run_generic_alias_tests();

static void run_generic_type_tests() {
    run_generic_core_tests();
    run_generic_alias_tests();
}

static void run_generic_core_tests() {
    RUN_TEST(test_generic_struct_creation);
    RUN_TEST(test_generic_struct_instantiation);
    RUN_TEST(test_type_substitution);
    RUN_TEST(test_substitute_array);
    RUN_TEST(test_substitute_function);
    RUN_TEST(test_substitute_outer_type_preserves_generic_function);
}

static void run_generic_alias_tests() {
    RUN_TEST(test_substitute_alias_parameter_metadata);
    RUN_TEST(test_instantiate_generic_alias);
    RUN_TEST(test_instantiate_wrong_arg_count);
    RUN_TEST(test_instantiation_cache);
    RUN_TEST(test_default_type_params);
    RUN_TEST(test_partial_default_params);
}

int main() {
    TEST_SUITE_BEGIN("Generic Type System");
    run_generic_type_tests();
    TEST_SUITE_END();
}
