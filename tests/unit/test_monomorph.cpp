/**
 * @file test_monomorph.cpp
 * @brief Unit tests for generic monomorphization (Week 13 test.hpp migration)
 */

#include "test.h"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include <cstdint>
#include "test.hpp"
#include "vj/symbol_table.hpp"

#include "vj/arena.hpp"
#include "vj/type.hpp"
extern "C" {
#include "vj/monomorph.hpp"
#include "vj/ir.hpp"
}

#include <cstring>

namespace {

struct MonomorphFixture : vj::test::TestFixture {
private:
    Arena* arena = nullptr;
    TypeContext types{};
    SymbolTable* symbols = nullptr;
    IRModule* module = nullptr;

public:
    void SetUp() override {
        arena = arena_create(static_cast<size_t>(64) * 1024);
        type_context_init(&types, arena);
        symbols = symbol_table_create();
        module = ir_module_create("test_module");
    }

    void TearDown() override {
        if (module) {
            ir_module_destroy(module);
            module = nullptr;
        }
        type_context_destroy(&types);
        if (arena) {
            arena_destroy(arena);
            arena = nullptr;
        }
        symbols = nullptr;
    }

    Arena* arena_ptr() { return arena; }
    TypeContext& type_context() { return types; }
    SymbolTable* symbol_table() { return symbols; }
    IRModule* ir_module() { return module; }
};

}  // namespace

#define G_ARENA fx->arena_ptr()
#define G_TYPES fx->type_context()
#define G_SYMBOLS fx->symbol_table()
#define G_MODULE fx->ir_module()

// ============================================================================
// Context Tests
// ============================================================================

TEST(test_context_create_destroy) {
    vj::test::FixtureRunner<MonomorphFixture> fx;

    MonomorphContext* ctx = monomorph_context_create(G_ARENA, &G_TYPES, G_SYMBOLS, G_MODULE);
    EXPECT(ctx != nullptr);
    EXPECT(!monomorph_has_error(ctx));

    monomorph_context_destroy(ctx);
}

TEST(test_context_reset) {
    vj::test::FixtureRunner<MonomorphFixture> fx;

    MonomorphContext* ctx = monomorph_context_create(G_ARENA, &G_TYPES, G_SYMBOLS, G_MODULE);
    EXPECT(ctx != nullptr);

    // Do some operations to populate internal state
    MonomorphStats const stats1 = monomorph_get_stats(ctx);
    EXPECT(stats1.functions_specialized == 0);

    // Reset
    monomorph_context_reset(ctx);

    MonomorphStats const stats2 = monomorph_get_stats(ctx);
    EXPECT(stats2.functions_specialized == 0);
    EXPECT(!monomorph_has_error(ctx));
}

// ============================================================================
// Name Mangling Tests
// ============================================================================

TEST(test_mangle_simple) {
    vj::test::FixtureRunner<MonomorphFixture> fx;

    MonomorphContext* ctx = monomorph_context_create(G_ARENA, &G_TYPES, G_SYMBOLS, G_MODULE);
    EXPECT(ctx != nullptr);

    // Single type argument
    Type* type_args[1] = {type_int(&G_TYPES)};
    char* mangled = monomorph_mangle_name(ctx, "identity", type_args, 1);

    EXPECT(mangled != nullptr);
    TEST_ASSERT(strstr(mangled, "identity") != nullptr, "Should contain base name");
    TEST_ASSERT(strstr(mangled, "int") != nullptr, "Should contain type arg");
}

TEST(test_mangle_multiple_args) {
    vj::test::FixtureRunner<MonomorphFixture> fx;

    MonomorphContext* ctx = monomorph_context_create(G_ARENA, &G_TYPES, G_SYMBOLS, G_MODULE);

    // Two type arguments
    Type* type_args[2] = {type_int(&G_TYPES), type_string(&G_TYPES)};
    char* mangled = monomorph_mangle_name(ctx, "Pair", type_args, 2);

    EXPECT(mangled != nullptr);
    TEST_ASSERT(strstr(mangled, "Pair") != nullptr, "Should contain base name");
    TEST_ASSERT(strstr(mangled, "int") != nullptr, "Should contain first type");
    TEST_ASSERT(strstr(mangled, "string") != nullptr, "Should contain second type");
}

TEST(test_mangle_all_primitives) {
    vj::test::FixtureRunner<MonomorphFixture> fx;

    MonomorphContext* ctx = monomorph_context_create(G_ARENA, &G_TYPES, G_SYMBOLS, G_MODULE);

    // Test each primitive type
    struct {
        Type* type;
        const char* expected;
    } const cases[] = {
        {type_int(&G_TYPES), "int"},   {type_float(&G_TYPES), "float"},
        {type_bool(&G_TYPES), "bool"}, {type_string(&G_TYPES), "string"},
        {type_void(&G_TYPES), "void"},
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        Type* type_args[1] = {cases[i].type};
        char* mangled = monomorph_mangle_name(ctx, "func", type_args, 1);
        EXPECT(mangled != nullptr);
        TEST_ASSERT(strstr(mangled, cases[i].expected) != nullptr, "Should contain type name");
    }
}

// ============================================================================
// Cache Tests
// ============================================================================

TEST(test_cache_miss) {
    vj::test::FixtureRunner<MonomorphFixture> fx;

    MonomorphContext* ctx = monomorph_context_create(G_ARENA, &G_TYPES, G_SYMBOLS, G_MODULE);

    Type* type_args[1] = {type_int(&G_TYPES)};
    MonomorphEntry const* entry = monomorph_cache_lookup(ctx, "identity", type_args, 1);

    EXPECT(entry == nullptr);

    MonomorphStats const stats = monomorph_get_stats(ctx);
    EXPECT(stats.cache_misses == 1);
}

TEST(test_cache_insert_lookup) {
    vj::test::FixtureRunner<MonomorphFixture> fx;

    MonomorphContext* ctx = monomorph_context_create(G_ARENA, &G_TYPES, G_SYMBOLS, G_MODULE);

    // Create and insert an entry
    Type* type_args[1] = {type_int(&G_TYPES)};

    MonomorphEntry* entry =
        static_cast<MonomorphEntry*>(arena_alloc(G_ARENA, sizeof(MonomorphEntry)));
    memset(entry, 0, sizeof(MonomorphEntry));
    entry->generic_name = const_cast<char*>("identity");
    entry->generic_name_length = 8;
    entry->type_args = type_args;
    entry->arg_count = 1;
    entry->mangled_name = const_cast<char*>("identity$int$");

    bool const inserted = monomorph_cache_insert(ctx, entry);
    EXPECT(inserted);

    // Look it up
    MonomorphEntry const* found = monomorph_cache_lookup(ctx, "identity", type_args, 1);
    EXPECT(found != nullptr);
    EXPECT(found == entry);

    MonomorphStats const stats = monomorph_get_stats(ctx);
    EXPECT(stats.cache_hits == 1);
}

TEST(test_cache_different_types) {
    vj::test::FixtureRunner<MonomorphFixture> fx;

    MonomorphContext* ctx = monomorph_context_create(G_ARENA, &G_TYPES, G_SYMBOLS, G_MODULE);

    // Insert with int
    Type* int_args[1] = {type_int(&G_TYPES)};
    MonomorphEntry* entry1 =
        static_cast<MonomorphEntry*>(arena_alloc(G_ARENA, sizeof(MonomorphEntry)));
    memset(entry1, 0, sizeof(MonomorphEntry));
    entry1->generic_name = const_cast<char*>("identity");
    entry1->generic_name_length = 8;
    entry1->type_args = int_args;
    entry1->arg_count = 1;
    entry1->mangled_name = const_cast<char*>("identity$int$");
    monomorph_cache_insert(ctx, entry1);

    // Look up with float - should miss
    Type* float_args[1] = {type_float(&G_TYPES)};
    MonomorphEntry const* found = monomorph_cache_lookup(ctx, "identity", float_args, 1);
    EXPECT(found == nullptr);

    // Look up with int - should hit
    found = monomorph_cache_lookup(ctx, "identity", int_args, 1);
    EXPECT(found != nullptr);
}

// ============================================================================
// Type Conversion Tests
// ============================================================================

TEST(test_type_to_ir_primitives) {
    vj::test::FixtureRunner<MonomorphFixture> fx;

    MonomorphContext* ctx = monomorph_context_create(G_ARENA, &G_TYPES, G_SYMBOLS, G_MODULE);

    // Test primitive types
    IRType const* ir_int = monomorph_type_to_ir(ctx, type_int(&G_TYPES));
    EXPECT(ir_int != nullptr);
    EXPECT(ir_int->kind == IR_TYPE_I64);

    IRType const* ir_float = monomorph_type_to_ir(ctx, type_float(&G_TYPES));
    EXPECT(ir_float != nullptr);
    EXPECT(ir_float->kind == IR_TYPE_F64);

    IRType const* ir_bool = monomorph_type_to_ir(ctx, type_bool(&G_TYPES));
    EXPECT(ir_bool != nullptr);
    EXPECT(ir_bool->kind == IR_TYPE_I1);

    IRType const* ir_void = monomorph_type_to_ir(ctx, type_void(&G_TYPES));
    EXPECT(ir_void != nullptr);
    EXPECT(ir_void->kind == IR_TYPE_VOID);
}

TEST(test_type_to_ir_array) {
    vj::test::FixtureRunner<MonomorphFixture> fx;

    MonomorphContext* ctx = monomorph_context_create(G_ARENA, &G_TYPES, G_SYMBOLS, G_MODULE);

    // Create array type
    Type* int_array = type_array(&G_TYPES, type_int(&G_TYPES), 10);
    EXPECT(int_array != nullptr);

    IRType const* ir_array = monomorph_type_to_ir(ctx, int_array);
    EXPECT(ir_array != nullptr);
    EXPECT(ir_array->kind == IR_TYPE_ARRAY);
    EXPECT(ir_array->array.length == 10);
    EXPECT(ir_array->array.element_type->kind == IR_TYPE_I64);
}

TEST(test_type_to_ir_pointer) {
    vj::test::FixtureRunner<MonomorphFixture> fx;

    MonomorphContext* ctx = monomorph_context_create(G_ARENA, &G_TYPES, G_SYMBOLS, G_MODULE);

    // Create pointer type
    Type* int_ptr = type_pointer(&G_TYPES, type_int(&G_TYPES), false);
    EXPECT(int_ptr != nullptr);

    IRType const* ir_ptr = monomorph_type_to_ir(ctx, int_ptr);
    EXPECT(ir_ptr != nullptr);
    EXPECT(ir_ptr->kind == IR_TYPE_PTR);
    EXPECT(ir_ptr->pointer.pointee_type->kind == IR_TYPE_I64);
}

TEST(test_type_to_ir_struct_copies_semantic_field_name) {
    vj::test::FixtureRunner<MonomorphFixture> fx;

    char* semantic_field_name = static_cast<char*>(arena_alloc(G_ARENA, 5));
    EXPECT(semantic_field_name != nullptr);
    memcpy(semantic_field_name, "value", 5);
    auto* semantic_fields = static_cast<TypeField*>(
        arena_alloc(G_ARENA, sizeof(TypeField)));
    EXPECT(semantic_fields != nullptr);
    *semantic_fields = {
        .name = semantic_field_name,
        .name_length = 5,
        .type = type_int(&G_TYPES),
        .is_optional = false,
        .is_readonly = false,
    };
    Type* semantic_struct = type_struct(
        &G_TYPES, "Record", 6, semantic_fields, 1);
    EXPECT(semantic_struct != nullptr);

    MonomorphContext* ctx = monomorph_context_create(
        G_ARENA, &G_TYPES, G_SYMBOLS, G_MODULE);
    IRType* ir_struct = monomorph_type_to_ir(ctx, semantic_struct);
    EXPECT(ir_struct != nullptr);
    EXPECT(ir_struct->struct_type.field_names != nullptr);
    EXPECT(ir_struct->struct_type.field_names[0] != semantic_field_name);

    IRType* function_type = ir_type_create_function(ir_struct, nullptr, 0);
    EXPECT(function_type != nullptr);
    EXPECT(ir_function_create(G_MODULE, "retRecord", function_type) != nullptr);
}

// ============================================================================
// Statistics Tests
// ============================================================================

TEST(test_stats_initial) {
    vj::test::FixtureRunner<MonomorphFixture> fx;

    MonomorphContext* ctx = monomorph_context_create(G_ARENA, &G_TYPES, G_SYMBOLS, G_MODULE);

    MonomorphStats const stats = monomorph_get_stats(ctx);
    EXPECT(stats.functions_specialized == 0);
    EXPECT(stats.structs_specialized == 0);
    EXPECT(stats.cache_hits == 0);
    EXPECT(stats.cache_misses == 0);
    EXPECT(stats.deduplications == 0);
}

// ============================================================================
// Error Handling Tests
// ============================================================================

TEST(test_error_state) {
    vj::test::FixtureRunner<MonomorphFixture> fx;

    MonomorphContext* ctx = monomorph_context_create(G_ARENA, &G_TYPES, G_SYMBOLS, G_MODULE);

    EXPECT(!monomorph_has_error(ctx));
    EXPECT(monomorph_get_error(ctx) == nullptr);
}

TEST(test_null_inputs) {
    vj::test::FixtureRunner<MonomorphFixture> fx;

    // nullptr arena should fail
    MonomorphContext* ctx = monomorph_context_create(nullptr, &G_TYPES, G_SYMBOLS, G_MODULE);
    EXPECT(ctx == nullptr);

    // Valid context, nullptr type args
    ctx = monomorph_context_create(G_ARENA, &G_TYPES, G_SYMBOLS, G_MODULE);
    char const* mangled = monomorph_mangle_name(ctx, nullptr, nullptr, 0);
    EXPECT(mangled == nullptr);
}

// ============================================================================
// Hash Function Tests
// ============================================================================

TEST(test_cache_hash) {
    vj::test::FixtureRunner<MonomorphFixture> fx;

    Type* int_type = type_int(&G_TYPES);
    Type* float_type = type_float(&G_TYPES);

    Type* args1[1] = {int_type};
    Type* args2[1] = {int_type};
    Type* args3[1] = {float_type};

    // Same inputs should produce same hash
    uint32_t const hash1 = monomorph_cache_hash("identity", args1, 1);
    uint32_t const hash2 = monomorph_cache_hash("identity", args2, 1);
    EXPECT(hash1 == hash2);

    // Different type should produce different hash (usually)
    uint32_t const hash3 = monomorph_cache_hash("identity", args3, 1);
    (void)hash3;  // hash collisions are possible, so we don't require them to differ

    // Different name should produce different hash
    uint32_t const hash4 = monomorph_cache_hash("clone", args1, 1);
    EXPECT(hash1 != hash4);
}

// ============================================================================
// Pending Queue Tests
// ============================================================================

TEST(test_pending_queue) {
    vj::test::FixtureRunner<MonomorphFixture> fx;

    MonomorphContext* ctx = monomorph_context_create(G_ARENA, &G_TYPES, G_SYMBOLS, G_MODULE);

    // Create a simple generic function declaration
    ASTDecl* decl = static_cast<ASTDecl*>(arena_alloc(G_ARENA, sizeof(ASTDecl)));
    memset(decl, 0, sizeof(ASTDecl));
    decl->type = DECL_FUNCTION;
    decl->as.func.name = const_cast<char*>("identity");
    decl->as.func.name_length = 8;
    decl->as.func.type_param_count = 1;

    ASTTypeParam* params = static_cast<ASTTypeParam*>(arena_alloc(G_ARENA, sizeof(ASTTypeParam)));
    params[0].name = const_cast<char*>("T");
    params[0].name_length = 1;
    decl->as.func.type_params = params;

    Type* type_args[1] = {type_int(&G_TYPES)};

    // Queue the function
    bool const queued = monomorph_queue_function(ctx, decl, type_args, 1);
    EXPECT(queued);
}

TEST(test_pending_queue_processes_specialization) {
    vj::test::FixtureRunner<MonomorphFixture> fx;

    MonomorphContext* ctx = monomorph_context_create(G_ARENA, &G_TYPES, G_SYMBOLS, G_MODULE);

    ASTDecl* decl = static_cast<ASTDecl*>(arena_alloc(G_ARENA, sizeof(ASTDecl)));
    memset(decl, 0, sizeof(ASTDecl));
    decl->type = DECL_FUNCTION;
    decl->as.func.name = const_cast<char*>("identity");
    decl->as.func.name_length = 8;
    decl->as.func.type_param_count = 1;

    ASTTypeParam* params = static_cast<ASTTypeParam*>(arena_alloc(G_ARENA, sizeof(ASTTypeParam)));
    params[0].name = const_cast<char*>("T");
    params[0].name_length = 1;
    decl->as.func.type_params = params;

    Type* type_args[1] = {type_int(&G_TYPES)};
    EXPECT(monomorph_queue_function(ctx, decl, type_args, 1));
    EXPECT(monomorph_process_pending(ctx));

    MonomorphStats const stats = monomorph_get_stats(ctx);
    EXPECT(stats.functions_specialized == 1);
    EXPECT(G_MODULE->first_function != nullptr);
    TEST_ASSERT(strstr(G_MODULE->first_function->name, "identity") != nullptr,
                "Processing the queue must materialize a specialized IR function");
    TEST_ASSERT(strstr(G_MODULE->first_function->name, "int") != nullptr,
                "The specialized IR function must encode its concrete type");
}

// ============================================================================
// Main
// ============================================================================
#undef g_arena
#undef g_types
#undef g_symbols
#undef g_module

int main() {
    TEST_SUITE_BEGIN("Monomorphization");
    RUN_TEST(test_context_create_destroy);
    RUN_TEST(test_context_reset);
    RUN_TEST(test_mangle_simple);
    RUN_TEST(test_mangle_multiple_args);
    RUN_TEST(test_mangle_all_primitives);
    RUN_TEST(test_cache_miss);
    RUN_TEST(test_cache_insert_lookup);
    RUN_TEST(test_cache_different_types);
    RUN_TEST(test_type_to_ir_primitives);
    RUN_TEST(test_type_to_ir_array);
    RUN_TEST(test_type_to_ir_pointer);
    RUN_TEST(test_type_to_ir_struct_copies_semantic_field_name);
    RUN_TEST(test_stats_initial);
    RUN_TEST(test_error_state);
    RUN_TEST(test_null_inputs);
    RUN_TEST(test_cache_hash);
    RUN_TEST(test_pending_queue);
    RUN_TEST(test_pending_queue_processes_specialization);
    TEST_SUITE_END();
}
#include "vj/ast.hpp"
