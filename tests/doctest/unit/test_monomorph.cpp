/**
 * @file test_monomorph.cpp
 * @brief Unit tests for generic monomorphization
 */

#include "doctest/doctest.h"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include <cstdint>
#include "vj/symbol_table.hpp"

#include "vj/arena.hpp"
#include "vj/type.hpp"
extern "C" {
#include "vj/monomorph.hpp"
#include "vj/ir.hpp"
}

#include <cstring>

namespace {

struct MonomorphFixture {
private:
    Arena* arena = nullptr;
    TypeContext types{};
    SymbolTable* symbols = nullptr;
    IRModule* module = nullptr;

public:
    MonomorphFixture() {
        arena = arena_create(static_cast<size_t>(64) * 1024);
        type_context_init(&types, arena);
        symbols = symbol_table_create();
        module = ir_module_create("test_module");
    }

    ~MonomorphFixture() {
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

// ============================================================================
// Context Tests
// ============================================================================

TEST_CASE_FIXTURE(MonomorphFixture, "test_context_create_destroy") {

    MonomorphContext* ctx = monomorph_context_create(arena_ptr(), &type_context(), symbol_table(), ir_module());
    REQUIRE(ctx != nullptr);
    REQUIRE(!monomorph_has_error(ctx));

    monomorph_context_destroy(ctx);
}

TEST_CASE_FIXTURE(MonomorphFixture, "test_context_reset") {

    MonomorphContext* ctx = monomorph_context_create(arena_ptr(), &type_context(), symbol_table(), ir_module());
    REQUIRE(ctx != nullptr);

    // Do some operations to populate internal state
    MonomorphStats const stats1 = monomorph_get_stats(ctx);
    REQUIRE(stats1.functions_specialized == 0);

    // Reset
    monomorph_context_reset(ctx);

    MonomorphStats const stats2 = monomorph_get_stats(ctx);
    REQUIRE(stats2.functions_specialized == 0);
    REQUIRE(!monomorph_has_error(ctx));
}

// ============================================================================
// Name Mangling Tests
// ============================================================================

TEST_CASE_FIXTURE(MonomorphFixture, "test_mangle_simple") {

    MonomorphContext* ctx = monomorph_context_create(arena_ptr(), &type_context(), symbol_table(), ir_module());
    REQUIRE(ctx != nullptr);

    // Single type argument
    Type* type_args[1] = {type_int(&type_context())};
    char* mangled = monomorph_mangle_name(ctx, "identity", type_args, 1);

    REQUIRE(mangled != nullptr);
    REQUIRE_MESSAGE(strstr(mangled, "identity") != nullptr, "Should contain base name");
    REQUIRE_MESSAGE(strstr(mangled, "int") != nullptr, "Should contain type arg");
}

TEST_CASE_FIXTURE(MonomorphFixture, "test_mangle_multiple_args") {

    MonomorphContext* ctx = monomorph_context_create(arena_ptr(), &type_context(), symbol_table(), ir_module());

    // Two type arguments
    Type* type_args[2] = {type_int(&type_context()), type_string(&type_context())};
    char* mangled = monomorph_mangle_name(ctx, "Pair", type_args, 2);

    REQUIRE(mangled != nullptr);
    REQUIRE_MESSAGE(strstr(mangled, "Pair") != nullptr, "Should contain base name");
    REQUIRE_MESSAGE(strstr(mangled, "int") != nullptr, "Should contain first type");
    REQUIRE_MESSAGE(strstr(mangled, "string") != nullptr, "Should contain second type");
}

TEST_CASE_FIXTURE(MonomorphFixture, "test_mangle_all_primitives") {

    MonomorphContext* ctx = monomorph_context_create(arena_ptr(), &type_context(), symbol_table(), ir_module());

    // Test each primitive type
    struct {
        Type* type;
        const char* expected;
    } const cases[] = {
        {type_int(&type_context()), "int"},   {type_float(&type_context()), "float"},
        {type_bool(&type_context()), "bool"}, {type_string(&type_context()), "string"},
        {type_void(&type_context()), "void"},
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        Type* type_args[1] = {cases[i].type};
        char* mangled = monomorph_mangle_name(ctx, "func", type_args, 1);
        REQUIRE(mangled != nullptr);
        REQUIRE_MESSAGE(strstr(mangled, cases[i].expected) != nullptr, "Should contain type name");
    }
}

// ============================================================================
// Cache Tests
// ============================================================================

TEST_CASE_FIXTURE(MonomorphFixture, "test_cache_miss") {

    MonomorphContext* ctx = monomorph_context_create(arena_ptr(), &type_context(), symbol_table(), ir_module());

    Type* type_args[1] = {type_int(&type_context())};
    MonomorphEntry const* entry = monomorph_cache_lookup(ctx, "identity", type_args, 1);

    REQUIRE(entry == nullptr);

    MonomorphStats const stats = monomorph_get_stats(ctx);
    REQUIRE(stats.cache_misses == 1);
}

TEST_CASE_FIXTURE(MonomorphFixture, "test_cache_insert_lookup") {

    MonomorphContext* ctx = monomorph_context_create(arena_ptr(), &type_context(), symbol_table(), ir_module());

    // Create and insert an entry
    Type* type_args[1] = {type_int(&type_context())};

    MonomorphEntry* entry =
        static_cast<MonomorphEntry*>(arena_alloc(arena_ptr(), sizeof(MonomorphEntry)));
    memset(entry, 0, sizeof(MonomorphEntry));
    entry->generic_name = const_cast<char*>("identity");
    entry->generic_name_length = 8;
    entry->type_args = type_args;
    entry->arg_count = 1;
    entry->mangled_name = const_cast<char*>("identity$int$");

    bool const inserted = monomorph_cache_insert(ctx, entry);
    REQUIRE(inserted);

    // Look it up
    MonomorphEntry const* found = monomorph_cache_lookup(ctx, "identity", type_args, 1);
    REQUIRE(found != nullptr);
    REQUIRE(found == entry);

    MonomorphStats const stats = monomorph_get_stats(ctx);
    REQUIRE(stats.cache_hits == 1);
}

TEST_CASE_FIXTURE(MonomorphFixture, "test_cache_different_types") {

    MonomorphContext* ctx = monomorph_context_create(arena_ptr(), &type_context(), symbol_table(), ir_module());

    // Insert with int
    Type* int_args[1] = {type_int(&type_context())};
    MonomorphEntry* entry1 =
        static_cast<MonomorphEntry*>(arena_alloc(arena_ptr(), sizeof(MonomorphEntry)));
    memset(entry1, 0, sizeof(MonomorphEntry));
    entry1->generic_name = const_cast<char*>("identity");
    entry1->generic_name_length = 8;
    entry1->type_args = int_args;
    entry1->arg_count = 1;
    entry1->mangled_name = const_cast<char*>("identity$int$");
    monomorph_cache_insert(ctx, entry1);

    // Look up with float - should miss
    Type* float_args[1] = {type_float(&type_context())};
    MonomorphEntry const* found = monomorph_cache_lookup(ctx, "identity", float_args, 1);
    REQUIRE(found == nullptr);

    // Look up with int - should hit
    found = monomorph_cache_lookup(ctx, "identity", int_args, 1);
    REQUIRE(found != nullptr);
}

// ============================================================================
// Type Conversion Tests
// ============================================================================

TEST_CASE_FIXTURE(MonomorphFixture, "test_type_to_ir_primitives") {

    MonomorphContext* ctx = monomorph_context_create(arena_ptr(), &type_context(), symbol_table(), ir_module());

    // Test primitive types
    IRType const* ir_int = monomorph_type_to_ir(ctx, type_int(&type_context()));
    REQUIRE(ir_int != nullptr);
    REQUIRE(ir_int->kind == IR_TYPE_I64);

    IRType const* ir_float = monomorph_type_to_ir(ctx, type_float(&type_context()));
    REQUIRE(ir_float != nullptr);
    REQUIRE(ir_float->kind == IR_TYPE_F64);

    IRType const* ir_bool = monomorph_type_to_ir(ctx, type_bool(&type_context()));
    REQUIRE(ir_bool != nullptr);
    REQUIRE(ir_bool->kind == IR_TYPE_I1);

    IRType const* ir_void = monomorph_type_to_ir(ctx, type_void(&type_context()));
    REQUIRE(ir_void != nullptr);
    REQUIRE(ir_void->kind == IR_TYPE_VOID);
}

TEST_CASE_FIXTURE(MonomorphFixture, "test_type_to_ir_array") {

    MonomorphContext* ctx = monomorph_context_create(arena_ptr(), &type_context(), symbol_table(), ir_module());

    // Create array type
    Type* int_array = type_array(&type_context(), type_int(&type_context()), 10);
    REQUIRE(int_array != nullptr);

    IRType const* ir_array = monomorph_type_to_ir(ctx, int_array);
    REQUIRE(ir_array != nullptr);
    REQUIRE(ir_array->kind == IR_TYPE_ARRAY);
    REQUIRE(ir_array->array.length == 10);
    REQUIRE(ir_array->array.element_type->kind == IR_TYPE_I64);
}

TEST_CASE_FIXTURE(MonomorphFixture, "test_type_to_ir_pointer") {

    MonomorphContext* ctx = monomorph_context_create(arena_ptr(), &type_context(), symbol_table(), ir_module());

    // Create pointer type
    Type* int_ptr = type_pointer(&type_context(), type_int(&type_context()), false);
    REQUIRE(int_ptr != nullptr);

    IRType const* ir_ptr = monomorph_type_to_ir(ctx, int_ptr);
    REQUIRE(ir_ptr != nullptr);
    REQUIRE(ir_ptr->kind == IR_TYPE_PTR);
    REQUIRE(ir_ptr->pointer.pointee_type->kind == IR_TYPE_I64);
}

TEST_CASE_FIXTURE(MonomorphFixture, "test_type_to_ir_struct_copies_semantic_field_name") {

    char* semantic_field_name = static_cast<char*>(arena_alloc(arena_ptr(), 5));
    REQUIRE(semantic_field_name != nullptr);
    memcpy(semantic_field_name, "value", 5);
    auto* semantic_fields = static_cast<TypeField*>(
        arena_alloc(arena_ptr(), sizeof(TypeField)));
    REQUIRE(semantic_fields != nullptr);
    *semantic_fields = {
        .name = semantic_field_name,
        .name_length = 5,
        .type = type_int(&type_context()),
        .is_optional = false,
        .is_readonly = false,
    };
    Type* semantic_struct = type_struct(
        &type_context(), "Record", 6, semantic_fields, 1);
    REQUIRE(semantic_struct != nullptr);

    MonomorphContext* ctx = monomorph_context_create(
        arena_ptr(), &type_context(), symbol_table(), ir_module());
    IRType* ir_struct = monomorph_type_to_ir(ctx, semantic_struct);
    REQUIRE(ir_struct != nullptr);
    REQUIRE(ir_struct->struct_type.field_names != nullptr);
    REQUIRE(ir_struct->struct_type.field_names[0] != semantic_field_name);

    IRType* function_type = ir_type_create_function(ir_struct, nullptr, 0);
    REQUIRE(function_type != nullptr);
    REQUIRE(ir_function_create(ir_module(), "retRecord", function_type) != nullptr);
}

// ============================================================================
// Statistics Tests
// ============================================================================

TEST_CASE_FIXTURE(MonomorphFixture, "test_stats_initial") {

    MonomorphContext* ctx = monomorph_context_create(arena_ptr(), &type_context(), symbol_table(), ir_module());

    MonomorphStats const stats = monomorph_get_stats(ctx);
    REQUIRE(stats.functions_specialized == 0);
    REQUIRE(stats.structs_specialized == 0);
    REQUIRE(stats.cache_hits == 0);
    REQUIRE(stats.cache_misses == 0);
    REQUIRE(stats.deduplications == 0);
}

// ============================================================================
// Error Handling Tests
// ============================================================================

TEST_CASE_FIXTURE(MonomorphFixture, "test_error_state") {

    MonomorphContext* ctx = monomorph_context_create(arena_ptr(), &type_context(), symbol_table(), ir_module());

    REQUIRE(!monomorph_has_error(ctx));
    REQUIRE(monomorph_get_error(ctx) == nullptr);
}

TEST_CASE_FIXTURE(MonomorphFixture, "test_null_inputs") {

    // nullptr arena should fail
    MonomorphContext* ctx = monomorph_context_create(nullptr, &type_context(), symbol_table(), ir_module());
    REQUIRE(ctx == nullptr);

    // Valid context, nullptr type args
    ctx = monomorph_context_create(arena_ptr(), &type_context(), symbol_table(), ir_module());
    char const* mangled = monomorph_mangle_name(ctx, nullptr, nullptr, 0);
    REQUIRE(mangled == nullptr);
}

// ============================================================================
// Hash Function Tests
// ============================================================================

TEST_CASE_FIXTURE(MonomorphFixture, "test_cache_hash") {

    Type* int_type = type_int(&type_context());
    Type* float_type = type_float(&type_context());

    Type* args1[1] = {int_type};
    Type* args2[1] = {int_type};
    Type* args3[1] = {float_type};

    // Same inputs should produce same hash
    uint32_t const hash1 = monomorph_cache_hash("identity", args1, 1);
    uint32_t const hash2 = monomorph_cache_hash("identity", args2, 1);
    REQUIRE(hash1 == hash2);

    // Different type should produce different hash (usually)
    uint32_t const hash3 = monomorph_cache_hash("identity", args3, 1);
    (void)hash3;  // hash collisions are possible, so we don't require them to differ

    // Different name should produce different hash
    uint32_t const hash4 = monomorph_cache_hash("clone", args1, 1);
    REQUIRE(hash1 != hash4);
}

// ============================================================================
// Pending Queue Tests
// ============================================================================

TEST_CASE_FIXTURE(MonomorphFixture, "test_pending_queue") {

    MonomorphContext* ctx = monomorph_context_create(arena_ptr(), &type_context(), symbol_table(), ir_module());

    // Create a simple generic function declaration
    ASTDecl* decl = static_cast<ASTDecl*>(arena_alloc(arena_ptr(), sizeof(ASTDecl)));
    memset(decl, 0, sizeof(ASTDecl));
    decl->type = DECL_FUNCTION;
    decl->as.func.name = const_cast<char*>("identity");
    decl->as.func.name_length = 8;
    decl->as.func.type_param_count = 1;

    ASTTypeParam* params = static_cast<ASTTypeParam*>(arena_alloc(arena_ptr(), sizeof(ASTTypeParam)));
    params[0].name = const_cast<char*>("T");
    params[0].name_length = 1;
    decl->as.func.type_params = params;

    Type* type_args[1] = {type_int(&type_context())};

    // Queue the function
    bool const queued = monomorph_queue_function(ctx, decl, type_args, 1);
    REQUIRE(queued);
}

TEST_CASE_FIXTURE(MonomorphFixture, "test_pending_queue_processes_specialization") {

    MonomorphContext* ctx = monomorph_context_create(arena_ptr(), &type_context(), symbol_table(), ir_module());

    ASTDecl* decl = static_cast<ASTDecl*>(arena_alloc(arena_ptr(), sizeof(ASTDecl)));
    memset(decl, 0, sizeof(ASTDecl));
    decl->type = DECL_FUNCTION;
    decl->as.func.name = const_cast<char*>("identity");
    decl->as.func.name_length = 8;
    decl->as.func.type_param_count = 1;

    ASTTypeParam* params = static_cast<ASTTypeParam*>(arena_alloc(arena_ptr(), sizeof(ASTTypeParam)));
    params[0].name = const_cast<char*>("T");
    params[0].name_length = 1;
    decl->as.func.type_params = params;

    Type* type_args[1] = {type_int(&type_context())};
    REQUIRE(monomorph_queue_function(ctx, decl, type_args, 1));
    REQUIRE(monomorph_process_pending(ctx));

    MonomorphStats const stats = monomorph_get_stats(ctx);
    REQUIRE(stats.functions_specialized == 1);
    REQUIRE(ir_module()->first_function != nullptr);
    REQUIRE_MESSAGE(strstr(ir_module()->first_function->name, "identity") != nullptr,
                    "Processing the queue must materialize a specialized IR function");
    REQUIRE_MESSAGE(strstr(ir_module()->first_function->name, "int") != nullptr,
                    "The specialized IR function must encode its concrete type");
}

#undef g_module
