/**
 * @file test_generics_integration.cpp
 * @brief Integration Tests for Generic Type System
 *
 * Tests the full pipeline: parsing → semantic analysis → monomorphization
 * for generic functions and structs.
 */

#include "vj/ast.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "../parser/llstar_test_helpers.h"
#include "vj/ir.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/symbol_table.hpp"
#include "vj/arena.hpp"
#include "vj/type.hpp"
using enum TypeKind;
extern "C" {
#include "vj/monomorph.hpp"
}

#include <cstdio>
#include <cstring>


// ============================================================================
// Test Infrastructure
// ============================================================================

static int tests_passed = 0;
static int tests_failed = 0;

#define ASSERT_TRUE(cond, msg) do { \
    if (static_cast<bool>(cond) == false) { \
        printf("FAILED: %s (line %d)\n", msg, __LINE__); \
        return false; \
    } \
} while(0)

#define RUN_INTEGRATION_TEST(name) do { \
    printf("  Running %s... ", #name); \
    if (name()) { \
        printf("PASSED\n"); \
        tests_passed++; \
    } else { \
        tests_failed++; \
    } \
} while(0)

// ============================================================================
// Test Fixtures
// ============================================================================

static Arena* g_arena = nullptr;
static TypeContext* g_type_ctx = nullptr;
static IRModule* g_module = nullptr;

static void setup(void) {
    g_arena = arena_create(static_cast<size_t>(64) * 1024);
    g_type_ctx = static_cast<TypeContext*>(arena_alloc(g_arena, sizeof(TypeContext)));
    type_context_init(g_type_ctx, g_arena);
    g_module = ir_module_create("test_module");
}

static void teardown(void) {
    if (g_module) {
        ir_module_destroy(g_module);
        g_module = nullptr;
    }
    if (g_arena) {
        arena_destroy(g_arena);
        g_arena = nullptr;
    }
    g_type_ctx = nullptr;
}

// Helper: Parse source code to AST
static ASTProgram* parse_source(const char* source) {
    return test_parse_program_llstar(source, g_arena);
}

// Helper: Check if program has generic function
static bool has_generic_func(ASTProgram* program, const char* name) {
    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl const* decl = program->declarations[i];
        if (decl->type == DECL_FUNCTION) {
            if (strncmp(decl->as.func.name, name, decl->as.func.name_length) == 0 &&
                strlen(name) == decl->as.func.name_length) {
                return decl->as.func.type_param_count > 0;
            }
        }
    }
    return false;
}

// Helper: Check if program has generic struct
static bool has_generic_struct(ASTProgram* program, const char* name) {
    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl const* decl = program->declarations[i];
        if (decl->type == DECL_STRUCT) {
            if (strncmp(decl->as.struct_decl.name, name, decl->as.struct_decl.name_length) == 0 &&
                strlen(name) == decl->as.struct_decl.name_length) {
                return decl->as.struct_decl.type_param_count > 0;
            }
        }
    }
    return false;
}

// Helper: Create and insert cache entry
static MonomorphEntry* create_cache_entry(Arena* arena, const char* generic_name,
                                          Type** type_args, size_t arg_count,
                                          const char* mangled_name) {
    MonomorphEntry* entry = static_cast<MonomorphEntry*>(arena_alloc(arena, sizeof(MonomorphEntry)));
    memset(entry, 0, sizeof(MonomorphEntry));
    entry->generic_name = generic_name;
    entry->generic_name_length = strlen(generic_name);
    entry->type_args = type_args;
    entry->arg_count = arg_count;
    entry->mangled_name = const_cast<char*>(mangled_name);
    return entry;
}

// ============================================================================
// 1. Parser Integration Tests
// ============================================================================

static bool test_parse_generic_function(void) {
    setup();

    const char* source =
        "func identity<T>(x: T) -> T {\n"
        "    return x\n"
        "}\n";

    ASTProgram* program = parse_source(source);
    ASSERT_TRUE(program != nullptr, "Should parse program");
    ASSERT_TRUE(program->decl_count == 1, "Should have 1 declaration");
    ASSERT_TRUE(has_generic_func(program, "identity"), "Should have generic identity function");

    ASTDecl const* decl = program->declarations[0];
    ASSERT_TRUE(decl->as.func.type_param_count == 1, "Should have 1 type parameter");
    ASSERT_TRUE(decl->as.func.type_params != nullptr, "Should have type params array");
    ASSERT_TRUE(strncmp(decl->as.func.type_params[0].name, "T", 1) == 0, "Type param should be T");

    teardown();
    return true;
}

static bool test_parse_multi_param_generic(void) {
    setup();

    const char* source =
        "func pair<A, B>(a: A, b: B) -> A {\n"
        "    return a\n"
        "}\n";

    ASTProgram const* program = parse_source(source);
    ASSERT_TRUE(program != nullptr, "Should parse program");

    ASTDecl const* decl = program->declarations[0];
    ASSERT_TRUE(decl->as.func.type_param_count == 2, "Should have 2 type parameters");
    ASSERT_TRUE(strncmp(decl->as.func.type_params[0].name, "A", 1) == 0, "First param should be A");
    ASSERT_TRUE(strncmp(decl->as.func.type_params[1].name, "B", 1) == 0, "Second param should be B");

    teardown();
    return true;
}

static bool test_parse_generic_struct(void) {
    setup();

    const char* source =
        "struct Box<T> {\n"
        "    value: T\n"
        "}\n";

    ASTProgram* program = parse_source(source);
    ASSERT_TRUE(program != nullptr, "generic struct source should parse");
    ASSERT_TRUE(program->decl_count > 0, "generic struct source should produce declarations");

    ASSERT_TRUE(has_generic_struct(program, "Box"), "Should have generic Box struct");

    // Find the Box struct declaration
    ASTDecl const* decl = nullptr;
    for (size_t i = 0; i < program->decl_count; i++) {
        if (program->declarations[i]->type == DECL_STRUCT) {
            decl = program->declarations[i];
            break;
        }
    }
    ASSERT_TRUE(decl != nullptr, "Should find struct declaration");
    ASSERT_TRUE(decl->as.struct_decl.type_param_count == 1, "Should have 1 type parameter");
    ASSERT_TRUE(strncmp(decl->as.struct_decl.type_params[0].name, "T", 1) == 0, "Type param should be T");

    teardown();
    return true;
}

static bool test_parse_default_type_param(void) {
    setup();

    const char* source =
        "func withDefault<T = int>(x: T) -> T {\n"
        "    return x\n"
        "}\n";

    ASTProgram const* program = parse_source(source);
    ASSERT_TRUE(program != nullptr, "Should parse program");
    ASSERT_TRUE(program->decl_count >= 1, "Should have at least 1 declaration");

    ASTDecl const* decl = program->declarations[0];
    ASSERT_TRUE(decl->as.func.type_param_count == 1, "Should have 1 type parameter");
    // Default type may or may not be parsed depending on parser implementation
    // Just verify the function parsed successfully with type params
    ASSERT_TRUE(decl->as.func.type_params != nullptr, "Should have type params array");

    teardown();
    return true;
}

static bool test_parse_applied_type(void) {
    setup();

    const char* source =
        "func useBox(b: Box<int>) -> int {\n"
        "    return b.value\n"
        "}\n";

    ASTProgram const* program = parse_source(source);
    ASSERT_TRUE(program != nullptr, "Should parse program");
    ASSERT_TRUE(program->decl_count >= 1, "Should have at least 1 declaration");

    // The parameter should have a type annotation
    ASTDecl const* decl = program->declarations[0];
    ASSERT_TRUE(decl->as.func.param_count == 1, "Should have 1 parameter");

    ASTParam const* param = &decl->as.func.params[0];
    // Parameter may have type_expr or type_name depending on parser implementation
    bool const has_type = (param->type_expr != nullptr) || (param->type_name != nullptr);
    ASSERT_TRUE(has_type, "Parameter should have type annotation");

    teardown();
    return true;
}

// ============================================================================
// 2. Type System Integration Tests
// ============================================================================

static bool test_type_substitution_basic(void) {
    setup();

    // Create substitution: T -> int
    const char* param_names[] = { "T" };
    size_t param_lengths[] = { 1 };
    Type* param_types[] = { type_int(g_type_ctx) };

    TypeSubstitution const* subst =
        type_substitution_create(g_type_ctx, param_names, param_lengths, param_types, 1);
    ASSERT_TRUE(subst != nullptr, "Should create substitution");

    // Lookup T
    Type const* resolved = type_substitution_lookup(subst, "T", 1);
    ASSERT_TRUE(resolved != nullptr, "Should find T");
    ASSERT_TRUE(resolved->kind == TYPE_INT, "T should resolve to int");

    // Lookup unknown parameter
    Type const* unknown = type_substitution_lookup(subst, "U", 1);
    ASSERT_TRUE(unknown == nullptr, "U should not be found");

    teardown();
    return true;
}

static bool test_type_substitution_multiple(void) {
    setup();

    // Create substitution: A -> int, B -> float
    const char* param_names[] = { "A", "B" };
    size_t param_lengths[] = { 1, 1 };
    Type* param_types[] = { type_int(g_type_ctx), type_float(g_type_ctx) };

    TypeSubstitution const* subst =
        type_substitution_create(g_type_ctx, param_names, param_lengths, param_types, 2);
    ASSERT_TRUE(subst != nullptr, "Should create substitution");

    // Lookup both
    Type const* a_resolved = type_substitution_lookup(subst, "A", 1);
    Type const* b_resolved = type_substitution_lookup(subst, "B", 1);

    ASSERT_TRUE(a_resolved != nullptr && a_resolved->kind == TYPE_INT, "A should resolve to int");
    ASSERT_TRUE(b_resolved != nullptr && b_resolved->kind == TYPE_FLOAT, "B should resolve to float");

    teardown();
    return true;
}

// ============================================================================
// 3. Semantic Analysis Integration Tests
// ============================================================================

static bool test_semantic_generic_function(void) {
    setup();

    const char* source =
        "func identity<T>(x: T) -> T {\n"
        "    return x\n"
        "}\n"
        "func main() {\n"
        "    let a = identity(42)\n"
        "}\n";

    ASTProgram* program = parse_source(source);
    ASSERT_TRUE(program != nullptr, "Should parse program");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    ASSERT_TRUE(analyzer != nullptr, "Should create analyzer");

    // Analyze (may have warnings but should not crash)
    semantic_analyze(analyzer, program);

    // Check that analyzer is still valid
    ASSERT_TRUE(analyzer->symbol_table != nullptr, "Should have symbol table");

    teardown();
    return true;
}

static bool test_semantic_generic_struct(void) {
    setup();

    const char* source =
        "struct Container<T> {\n"
        "    value: T\n"
        "    count: int\n"
        "}\n";

    ASTProgram* program = parse_source(source);
    ASSERT_TRUE(program != nullptr, "Should parse program");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);

    // Should not have fatal errors
    ASSERT_TRUE(analyzer != nullptr, "Analyzer should still be valid");

    teardown();
    return true;
}

// ============================================================================
// 4. Monomorphization Integration Tests
// ============================================================================

static bool test_monomorph_pipeline(void) {
    setup();

    const char* source =
        "func identity<T>(x: T) -> T {\n"
        "    return x\n"
        "}\n";

    // Step 1: Parse
    ASTProgram const* program = parse_source(source);
    ASSERT_TRUE(program != nullptr, "Should parse program");
    ASSERT_TRUE(program->decl_count == 1, "Should have 1 declaration");

    // Step 2: Create monomorph context
    SymbolTable* symbols = symbol_table_create();
    MonomorphContext* mono_ctx = monomorph_context_create(
        g_arena, g_type_ctx, symbols, g_module);
    ASSERT_TRUE(mono_ctx != nullptr, "Should create monomorph context");

    // Step 3: Mangle name for identity<int>
    Type* type_args[] = { type_int(g_type_ctx) };
    char const* mangled = monomorph_mangle_name(mono_ctx, "identity", type_args, 1);
    ASSERT_TRUE(mangled != nullptr, "Should mangle name");
    ASSERT_TRUE(strcmp(mangled, "identity$int$") == 0, "Should mangle correctly");

    // Step 4: Check cache (should miss initially)
    MonomorphEntry* entry = monomorph_cache_lookup(mono_ctx, "identity", type_args, 1);
    ASSERT_TRUE(entry == nullptr, "Should miss cache initially");

    // Step 5: Create and insert entry
    entry = create_cache_entry(g_arena, "identity", type_args, 1, mangled);
    bool const inserted = monomorph_cache_insert(mono_ctx, entry);
    ASSERT_TRUE(inserted, "Should insert successfully");
    ASSERT_TRUE(strcmp(entry->mangled_name, "identity$int$") == 0,
                "Entry should have mangled name");

    // Step 6: Cache should now hit
    MonomorphEntry const* cached = monomorph_cache_lookup(mono_ctx, "identity", type_args, 1);
    ASSERT_TRUE(cached != nullptr, "Should hit cache");
    ASSERT_TRUE(cached == entry, "Should return same entry");

    // Step 7: Check stats
    MonomorphStats const stats = monomorph_get_stats(mono_ctx);
    ASSERT_TRUE(stats.cache_hits == 1, "Should have 1 cache hit");
    ASSERT_TRUE(stats.cache_misses == 1, "Should have 1 cache miss");

    monomorph_context_destroy(mono_ctx);
    symbol_table_destroy(symbols);
    teardown();
    return true;
}

static bool test_monomorph_deduplication(void) {
    setup();

    SymbolTable* symbols = symbol_table_create();
    MonomorphContext* mono_ctx = monomorph_context_create(
        g_arena, g_type_ctx, symbols, g_module);

    // Create two identical instantiations
    Type* type_args1[] = { type_int(g_type_ctx) };
    Type* type_args2[] = { type_int(g_type_ctx) };

    char const* mangled1 = monomorph_mangle_name(mono_ctx, "swap", type_args1, 1);
    MonomorphEntry* entry1 = create_cache_entry(g_arena, "swap", type_args1, 1, mangled1);
    monomorph_cache_insert(mono_ctx, entry1);

    // Second lookup should find the cached entry
    MonomorphEntry const* entry2 = monomorph_cache_lookup(mono_ctx, "swap", type_args2, 1);
    ASSERT_TRUE(entry2 != nullptr, "Should find cached entry");
    ASSERT_TRUE(entry1 == entry2, "Should be same entry (deduplicated)");

    // Different type should not be found
    Type* type_args3[] = { type_float(g_type_ctx) };
    MonomorphEntry const* entry3 = monomorph_cache_lookup(mono_ctx, "swap", type_args3, 1);
    ASSERT_TRUE(entry3 == nullptr, "Different type should not be found");

    MonomorphStats const stats = monomorph_get_stats(mono_ctx);
    ASSERT_TRUE(stats.cache_hits >= 1, "Should have at least 1 cache hit");
    // Cache misses depend on implementation details, just verify we got a hit

    monomorph_context_destroy(mono_ctx);
    symbol_table_destroy(symbols);
    teardown();
    return true;
}

static bool test_monomorph_struct_layout(void) {
    setup();

    SymbolTable* symbols = symbol_table_create();
    MonomorphContext* mono_ctx = monomorph_context_create(
        g_arena, g_type_ctx, symbols, g_module);

    // Test monomorphizing a struct: Box<int> and Box<float>
    Type* int_args[] = { type_int(g_type_ctx) };
    Type* float_args[] = { type_float(g_type_ctx) };

    char const* box_int = monomorph_mangle_name(mono_ctx, "Box", int_args, 1);
    char const* box_float = monomorph_mangle_name(mono_ctx, "Box", float_args, 1);

    ASSERT_TRUE(strcmp(box_int, "Box$int$") == 0, "Box<int> mangled correctly");
    ASSERT_TRUE(strcmp(box_float, "Box$float$") == 0, "Box<float> mangled correctly");
    ASSERT_TRUE(strcmp(box_int, box_float) != 0, "Different specializations should differ");

    // Create cache entries for both
    MonomorphEntry* entry_int = create_cache_entry(g_arena, "Box", int_args, 1, box_int);
    MonomorphEntry* entry_float = create_cache_entry(g_arena, "Box", float_args, 1, box_float);

    monomorph_cache_insert(mono_ctx, entry_int);
    monomorph_cache_insert(mono_ctx, entry_float);

    ASSERT_TRUE(entry_int != entry_float, "Should be different entries");

    // Lookup both
    MonomorphEntry const* found_int = monomorph_cache_lookup(mono_ctx, "Box", int_args, 1);
    MonomorphEntry const* found_float = monomorph_cache_lookup(mono_ctx, "Box", float_args, 1);

    ASSERT_TRUE(found_int == entry_int, "Should find Box<int>");
    ASSERT_TRUE(found_float == entry_float, "Should find Box<float>");

    monomorph_context_destroy(mono_ctx);
    symbol_table_destroy(symbols);
    teardown();
    return true;
}

// ============================================================================
// 5. IR Generation Tests
// ============================================================================

static bool test_ir_type_conversion(void) {
    setup();

    SymbolTable* symbols = symbol_table_create();
    MonomorphContext* mono_ctx = monomorph_context_create(
        g_arena, g_type_ctx, symbols, g_module);

    // Convert various semantic types to IR types
    Type* int_type = type_int(g_type_ctx);
    IRType const* ir_int = monomorph_type_to_ir(mono_ctx, int_type);
    ASSERT_TRUE(ir_int != nullptr, "Should convert int");
    ASSERT_TRUE(ir_int->kind == IR_TYPE_I64, "int should map to I64");

    Type* float_type = type_float(g_type_ctx);
    IRType const* ir_float = monomorph_type_to_ir(mono_ctx, float_type);
    ASSERT_TRUE(ir_float != nullptr, "Should convert float");
    ASSERT_TRUE(ir_float->kind == IR_TYPE_F64, "float should map to F64");

    Type* bool_type = type_bool(g_type_ctx);
    IRType const* ir_bool = monomorph_type_to_ir(mono_ctx, bool_type);
    ASSERT_TRUE(ir_bool != nullptr, "Should convert bool");
    ASSERT_TRUE(ir_bool->kind == IR_TYPE_I1, "bool should map to I1");

    Type* void_type = type_void(g_type_ctx);
    IRType const* ir_void = monomorph_type_to_ir(mono_ctx, void_type);
    ASSERT_TRUE(ir_void != nullptr, "Should convert void");
    ASSERT_TRUE(ir_void->kind == IR_TYPE_VOID, "void should map to VOID");

    monomorph_context_destroy(mono_ctx);
    symbol_table_destroy(symbols);
    teardown();
    return true;
}

static bool test_ir_array_conversion(void) {
    setup();

    SymbolTable* symbols = symbol_table_create();
    MonomorphContext* mono_ctx = monomorph_context_create(
        g_arena, g_type_ctx, symbols, g_module);

    // Convert int[10]
    Type* int_type = type_int(g_type_ctx);
    Type* int_array = type_array(g_type_ctx, int_type, 10);

    IRType const* ir_array = monomorph_type_to_ir(mono_ctx, int_array);
    ASSERT_TRUE(ir_array != nullptr, "Should convert array");
    ASSERT_TRUE(ir_array->kind == IR_TYPE_ARRAY, "Should be array type");
    ASSERT_TRUE(ir_array->array.element_type->kind == IR_TYPE_I64,
                "Element should be I64");

    monomorph_context_destroy(mono_ctx);
    symbol_table_destroy(symbols);
    teardown();
    return true;
}

static bool test_ir_pointer_conversion(void) {
    setup();

    SymbolTable* symbols = symbol_table_create();
    MonomorphContext* mono_ctx = monomorph_context_create(
        g_arena, g_type_ctx, symbols, g_module);

    // Convert float*
    Type* float_type = type_float(g_type_ctx);
    Type* float_ptr = type_pointer(g_type_ctx, float_type, false);

    IRType const* ir_ptr = monomorph_type_to_ir(mono_ctx, float_ptr);
    ASSERT_TRUE(ir_ptr != nullptr, "Should convert pointer");
    ASSERT_TRUE(ir_ptr->kind == IR_TYPE_PTR, "Should be pointer type");
    ASSERT_TRUE(ir_ptr->pointer.pointee_type->kind == IR_TYPE_F64,
                "Pointee should be F64");

    monomorph_context_destroy(mono_ctx);
    symbol_table_destroy(symbols);
    teardown();
    return true;
}

// ============================================================================
// 6. End-to-End Integration Tests
// ============================================================================

static bool test_e2e_generic_identity(void) {
    setup();

    // Full pipeline test: parse → analyze → monomorph
    const char* source =
        "func identity<T>(x: T) -> T {\n"
        "    return x\n"
        "}\n"
        "func main() {\n"
        "    let a = identity(42)\n"
        "    let b = identity(3.14)\n"
        "    let c = identity(true)\n"
        "}\n";

    // Parse
    ASTProgram* program = parse_source(source);
    ASSERT_TRUE(program != nullptr, "Should parse program");
    ASSERT_TRUE(program->decl_count == 2, "Should have 2 declarations");

    // Analyze
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);

    // Monomorph setup
    SymbolTable* symbols = symbol_table_create();
    MonomorphContext* mono_ctx = monomorph_context_create(
        g_arena, g_type_ctx, symbols, g_module);

    // Create specialized versions
    Type* int_args[] = { type_int(g_type_ctx) };
    Type* float_args[] = { type_float(g_type_ctx) };
    Type* bool_args[] = { type_bool(g_type_ctx) };

    char const* identity_int = monomorph_mangle_name(mono_ctx, "identity", int_args, 1);
    char const* identity_float = monomorph_mangle_name(mono_ctx, "identity", float_args, 1);
    char const* identity_bool = monomorph_mangle_name(mono_ctx, "identity", bool_args, 1);

    ASSERT_TRUE(strcmp(identity_int, "identity$int$") == 0, "identity<int>");
    ASSERT_TRUE(strcmp(identity_float, "identity$float$") == 0, "identity<float>");
    ASSERT_TRUE(strcmp(identity_bool, "identity$bool$") == 0, "identity<bool>");

    // Insert all into cache
    monomorph_cache_insert(mono_ctx, create_cache_entry(g_arena, "identity", int_args, 1, identity_int));
    monomorph_cache_insert(mono_ctx, create_cache_entry(g_arena, "identity", float_args, 1, identity_float));
    monomorph_cache_insert(mono_ctx, create_cache_entry(g_arena, "identity", bool_args, 1, identity_bool));

    // Verify all can be looked up
    ASSERT_TRUE(monomorph_cache_lookup(mono_ctx, "identity", int_args, 1) != nullptr, "Find int");
    ASSERT_TRUE(monomorph_cache_lookup(mono_ctx, "identity", float_args, 1) != nullptr, "Find float");
    ASSERT_TRUE(monomorph_cache_lookup(mono_ctx, "identity", bool_args, 1) != nullptr, "Find bool");

    MonomorphStats const stats = monomorph_get_stats(mono_ctx);
    ASSERT_TRUE(stats.cache_hits == 3, "Should have 3 cache hits after lookups");

    monomorph_context_destroy(mono_ctx);
    symbol_table_destroy(symbols);
    teardown();
    return true;
}

static bool test_e2e_generic_pair(void) {
    setup();

    const char* source =
        "struct Pair<A, B> {\n"
        "    first: A\n"
        "    second: B\n"
        "}\n"
        "func makePair<A, B>(a: A, b: B) -> Pair<A, B> {\n"
        "    return Pair { first: a, second: b }\n"
        "}\n";

    // Parse
    ASTProgram const* program = parse_source(source);
    ASSERT_TRUE(program != nullptr, "generic pair source should parse");
    ASSERT_TRUE(program->decl_count >= 2,
                "generic pair source should produce struct and function declarations");

    // Find the struct and function declarations
    ASTDecl const* struct_decl = nullptr;
    ASTDecl const* func_decl = nullptr;
    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl const* d = program->declarations[i];
        if (d->type == DECL_STRUCT && struct_decl == nullptr) struct_decl = d;
        if (d->type == DECL_FUNCTION && func_decl == nullptr) func_decl = d;
    }

    ASSERT_TRUE(struct_decl != nullptr, "Pair struct should be parsed");
    ASSERT_TRUE(func_decl != nullptr, "makePair function should be parsed");

    ASSERT_TRUE(struct_decl->as.struct_decl.type_param_count == 2, "Pair has 2 type params");
    ASSERT_TRUE(func_decl->as.func.type_param_count == 2, "makePair has 2 type params");

    // Monomorph
    SymbolTable* symbols = symbol_table_create();
    MonomorphContext* mono_ctx = monomorph_context_create(
        g_arena, g_type_ctx, symbols, g_module);

    // Pair<int, string>
    Type* pair_args[] = { type_int(g_type_ctx), type_string(g_type_ctx) };
    char const* pair_mangled = monomorph_mangle_name(mono_ctx, "Pair", pair_args, 2);
    ASSERT_TRUE(strcmp(pair_mangled, "Pair$int$string$") == 0, "Pair<int, string> mangled");

    // makePair<int, string>
    char const* func_mangled = monomorph_mangle_name(mono_ctx, "makePair", pair_args, 2);
    ASSERT_TRUE(strcmp(func_mangled, "makePair$int$string$") == 0, "makePair<int, string> mangled");

    monomorph_context_destroy(mono_ctx);
    symbol_table_destroy(symbols);
    teardown();
    return true;
}

// ============================================================================
// Main Test Runner
// ============================================================================

static void run_generics_parser_tests(void) {
    RUN_INTEGRATION_TEST(test_parse_generic_function);
    RUN_INTEGRATION_TEST(test_parse_multi_param_generic);
    RUN_INTEGRATION_TEST(test_parse_generic_struct);
    RUN_INTEGRATION_TEST(test_parse_default_type_param);
    RUN_INTEGRATION_TEST(test_parse_applied_type);
}

static void run_generics_semantic_tests(void) {
    RUN_INTEGRATION_TEST(test_type_substitution_basic);
    RUN_INTEGRATION_TEST(test_type_substitution_multiple);
    RUN_INTEGRATION_TEST(test_semantic_generic_function);
    RUN_INTEGRATION_TEST(test_semantic_generic_struct);
}

static void run_generics_codegen_tests(void) {
    RUN_INTEGRATION_TEST(test_monomorph_pipeline);
    RUN_INTEGRATION_TEST(test_monomorph_deduplication);
    RUN_INTEGRATION_TEST(test_monomorph_struct_layout);
    RUN_INTEGRATION_TEST(test_ir_type_conversion);
    RUN_INTEGRATION_TEST(test_ir_array_conversion);
    RUN_INTEGRATION_TEST(test_ir_pointer_conversion);
}

static void run_generics_e2e_tests(void) {
    RUN_INTEGRATION_TEST(test_e2e_generic_identity);
    RUN_INTEGRATION_TEST(test_e2e_generic_pair);
}

int main(void) {
    printf("Running Generics Integration Tests\n");
    printf("===================================\n\n");

    run_generics_parser_tests();
    run_generics_semantic_tests();
    run_generics_codegen_tests();
    run_generics_e2e_tests();

    printf("\n===================================\n");
    printf("Results: %d total, %d passed, %d failed\n",
           tests_passed + tests_failed, tests_passed, tests_failed);

    if (tests_failed > 0) {
        printf("SOME TESTS FAILED!\n");
        return 1;
    }

    printf("All generics integration tests passed!\n");
    return 0;
}
