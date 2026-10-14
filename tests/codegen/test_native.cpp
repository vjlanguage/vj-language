/**
 * @file test_native.cpp
 * @brief Tests for Native Code Generation
 */

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include "vj/bytecode.hpp"
#include "vj/native.hpp"

// Test counters
static int tests_run = 0;
static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("  Running %s... ", #name); \
    fflush(stdout); \
    tests_run++; \
    test_##name(); \
    tests_passed++; \
    printf("PASSED\n"); \
} while(0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("FAILED\n    Assertion failed: %s\n    at %s:%d\n", \
               #cond, __FILE__, __LINE__); \
        tests_failed++; \
        tests_passed--; \
        return; \
    } \
} while(0)

#define ASSERT_EQ(a, b) ASSERT((a) == (b))
#define ASSERT_NE(a, b) ASSERT((a) != (b))
#define ASSERT_TRUE(x) ASSERT((x))
#define ASSERT_FALSE(x) ASSERT(!(x))
#define ASSERT_NULL(x) ASSERT((x) == nullptr)
#define ASSERT_NOT_NULL(x) ASSERT((x) != nullptr)
#define ASSERT_STR_EQ(a, b) ASSERT(strcmp((a), (b)) == 0)

// ============================================================================
// Target Detection Tests
// ============================================================================

TEST(host_target) {
    VjTargetTriple const triple = vj_native_host_target();

    // Should detect some architecture
    ASSERT_NE(triple.arch, VJ_TARGET_UNKNOWN);
    
    // Should detect some OS
    ASSERT_NE(triple.os, VJ_NATIVE_OS_UNKNOWN);
    
    // Should have an ABI
    ASSERT_NOT_NULL(triple.abi);
}

TEST(target_names) {
    ASSERT_STR_EQ(vj_native_target_name(VJ_TARGET_X86_64), "x86_64");
    ASSERT_STR_EQ(vj_native_target_name(VJ_TARGET_ARM64), "arm64");
    ASSERT_STR_EQ(vj_native_target_name(VJ_TARGET_X86), "x86");
    ASSERT_STR_EQ(vj_native_target_name(VJ_TARGET_ARM), "arm");
    ASSERT_STR_EQ(vj_native_target_name(VJ_TARGET_WASM), "wasm");
    ASSERT_STR_EQ(vj_native_target_name(VJ_TARGET_UNKNOWN), "unknown");
}

TEST(os_names) {
    ASSERT_STR_EQ(vj_native_os_name(VJ_NATIVE_OS_LINUX), "linux");
    ASSERT_STR_EQ(vj_native_os_name(VJ_NATIVE_OS_MACOS), "macos");
    ASSERT_STR_EQ(vj_native_os_name(VJ_NATIVE_OS_WINDOWS), "windows");
    ASSERT_STR_EQ(vj_native_os_name(VJ_NATIVE_OS_FREEBSD), "freebsd");
    ASSERT_STR_EQ(vj_native_os_name(VJ_NATIVE_OS_WASM), "wasm");
    ASSERT_STR_EQ(vj_native_os_name(VJ_NATIVE_OS_UNKNOWN), "unknown");
}

// ============================================================================
// Configuration Tests
// ============================================================================

TEST(default_config) {
    VjNativeConfig const config = vj_native_default_config();

    ASSERT_EQ(config.opt_level, VJ_OPT_DEFAULT);
    ASSERT_EQ(config.debug_level, VJ_DEBUG_NONE);
    ASSERT_FALSE(config.pic);
    ASSERT_FALSE(config.pie);
    ASSERT_TRUE(config.stack_protector);
    ASSERT_TRUE(config.frame_pointer);
    ASSERT_FALSE(config.emit_assembly);
    ASSERT_TRUE(config.emit_object);
    ASSERT_FALSE(config.emit_executable);
    ASSERT_EQ(config.stack_alignment, 16);
}

TEST(config_target) {
    VjNativeConfig const config = vj_native_default_config();

    // Target should be host by default
    VjTargetTriple const host = vj_native_host_target();
    ASSERT_EQ(config.target.arch, host.arch);
    ASSERT_EQ(config.target.os, host.os);
}

// ============================================================================
// Code Generator Lifecycle Tests
// ============================================================================

TEST(create_destroy) {
    VjNativeCodeGen* gen = vj_native_create(nullptr);
    ASSERT_NOT_NULL(gen);
    
    vj_native_destroy(gen);
}

TEST(create_with_config) {
    VjNativeConfig config = vj_native_default_config();
    config.opt_level = VJ_OPT_AGGRESSIVE;
    config.pic = true;
    
    VjNativeCodeGen* gen = vj_native_create(&config);
    ASSERT_NOT_NULL(gen);
    ASSERT_EQ(gen->config.opt_level, VJ_OPT_AGGRESSIVE);
    ASSERT_TRUE(gen->config.pic);
    
    vj_native_destroy(gen);
}

TEST(reset) {
    VjNativeCodeGen* gen = vj_native_create(nullptr);
    ASSERT_NOT_NULL(gen);
    
    // Add a symbol
    VjNativeSymbol const sym = {
        .name = "test_func",
        .binding = VJ_BIND_GLOBAL,
        .type = VJ_SYM_FUNC,
        .section = VJ_SECTION_TEXT,
        .offset = 0,
        .size = 100,
    };
    vj_native_add_symbol(gen, &sym);
    ASSERT_EQ(gen->symbol_count, 1);
    
    // Reset should clear everything
    vj_native_reset(gen);
    ASSERT_EQ(gen->symbol_count, 0);
    
    vj_native_destroy(gen);
}

// ============================================================================
// Symbol Management Tests
// ============================================================================

TEST(add_symbol) {
    VjNativeCodeGen* gen = vj_native_create(nullptr);
    ASSERT_NOT_NULL(gen);

    VjNativeSymbol const sym = {
        .name = "main",
        .binding = VJ_BIND_GLOBAL,
        .type = VJ_SYM_FUNC,
        .section = VJ_SECTION_TEXT,
        .offset = 0,
        .size = 256,
    };

    uint32_t const idx = vj_native_add_symbol(gen, &sym);
    ASSERT_NE(idx, UINT32_MAX);
    ASSERT_EQ(gen->symbol_count, 1);
    
    vj_native_destroy(gen);
}

TEST(find_symbol) {
    VjNativeCodeGen* gen = vj_native_create(nullptr);
    ASSERT_NOT_NULL(gen);

    VjNativeSymbol const sym1 = {
        .name = "func_a",
        .binding = VJ_BIND_LOCAL,
        .type = VJ_SYM_FUNC,
        .section = VJ_SECTION_TEXT,
        .offset = 0,
        .size = 100,
    };

    VjNativeSymbol const sym2 = {
        .name = "func_b",
        .binding = VJ_BIND_GLOBAL,
        .type = VJ_SYM_FUNC,
        .section = VJ_SECTION_TEXT,
        .offset = 100,
        .size = 200,
    };

    vj_native_add_symbol(gen, &sym1);
    vj_native_add_symbol(gen, &sym2);

    VjNativeSymbol const* found = vj_native_find_symbol(gen, "func_b");
    ASSERT_NOT_NULL(found);
    ASSERT_STR_EQ(found->name, "func_b");
    ASSERT_EQ(found->binding, VJ_BIND_GLOBAL);
    ASSERT_EQ(found->offset, 100);
    
    // Not found
    found = vj_native_find_symbol(gen, "nonexistent");
    ASSERT_NULL(found);
    
    vj_native_destroy(gen);
}

TEST(export_symbol) {
    VjNativeCodeGen* gen = vj_native_create(nullptr);
    ASSERT_NOT_NULL(gen);

    VjNativeSymbol const sym = {
        .name = "helper",
        .binding = VJ_BIND_LOCAL,
        .type = VJ_SYM_FUNC,
        .section = VJ_SECTION_TEXT,
        .offset = 0,
        .size = 50,
    };

    vj_native_add_symbol(gen, &sym);

    VjNativeSymbol const* found = vj_native_find_symbol(gen, "helper");
    ASSERT_EQ(found->binding, VJ_BIND_LOCAL);
    
    ASSERT_TRUE(vj_native_export_symbol(gen, "helper"));
    ASSERT_EQ(found->binding, VJ_BIND_GLOBAL);
    
    // Export nonexistent should fail
    ASSERT_FALSE(vj_native_export_symbol(gen, "nonexistent"));
    
    vj_native_destroy(gen);
}

// ============================================================================
// Relocation Tests
// ============================================================================

TEST(add_relocation) {
    VjNativeCodeGen* gen = vj_native_create(nullptr);
    ASSERT_NOT_NULL(gen);

    VjRelocation const reloc = {
        .type = VJ_RELOC_REL32,
        .section = VJ_SECTION_TEXT,
        .offset = 10,
        .addend = -4,
        .symbol_index = 0,
    };

    ASSERT_TRUE(vj_native_add_relocation(gen, &reloc));
    ASSERT_EQ(gen->reloc_count, 1);
    
    vj_native_destroy(gen);
}

// ============================================================================
// Section Tests
// ============================================================================

TEST(get_section) {
    VjNativeCodeGen* gen = vj_native_create(nullptr);
    ASSERT_NOT_NULL(gen);

    VjNativeSection const* text = vj_native_get_section(gen, VJ_SECTION_TEXT);
    ASSERT_NOT_NULL(text);
    ASSERT_EQ(text->type, VJ_SECTION_TEXT);
    ASSERT_STR_EQ(text->name, ".text");

    VjNativeSection const* data = vj_native_get_section(gen, VJ_SECTION_DATA);
    ASSERT_NOT_NULL(data);
    ASSERT_EQ(data->type, VJ_SECTION_DATA);
    ASSERT_STR_EQ(data->name, ".data");

    VjNativeSection const* rodata = vj_native_get_section(gen, VJ_SECTION_RODATA);
    ASSERT_NOT_NULL(rodata);
    ASSERT_STR_EQ(rodata->name, ".rodata");
    
    // Invalid section
    VjNativeSection const* invalid = vj_native_get_section(gen, VJ_SECTION_COUNT);
    ASSERT_NULL(invalid);
    
    vj_native_destroy(gen);
}

TEST(section_size) {
    VjNativeCodeGen* gen = vj_native_create(nullptr);
    ASSERT_NOT_NULL(gen);
    
    ASSERT_EQ(vj_native_section_size(gen, VJ_SECTION_TEXT), 0);
    ASSERT_EQ(vj_native_section_size(gen, VJ_SECTION_DATA), 0);
    
    vj_native_destroy(gen);
}

// ============================================================================
// Error Handling Tests
// ============================================================================

TEST(error_handling) {
    VjNativeCodeGen* gen = vj_native_create(nullptr);
    ASSERT_NOT_NULL(gen);
    
    ASSERT_FALSE(vj_native_has_error(gen));
    
    // Compile bytecode should set error (not implemented)
    ASSERT_FALSE(vj_native_compile_bytecode(gen, nullptr));
    // Note: compile with nullptr doesn't set error, it just returns false
    
    // Simulate an error
    gen->has_error = true;
    snprintf(gen->error_message, sizeof(gen->error_message), "Test error");
    
    ASSERT_TRUE(vj_native_has_error(gen));
    
    const char* err = vj_native_get_error(gen);
    ASSERT_NOT_NULL(err);
    
    vj_native_clear_error(gen);
    ASSERT_FALSE(vj_native_has_error(gen));
    
    vj_native_destroy(gen);
}

TEST(unsupported_target_fails_without_placeholder_output) {
    VjNativeConfig config = vj_native_default_config();
    config.target.arch = VJ_TARGET_WASM;
    VjNativeCodeGen* gen = vj_native_create(&config);
    ASSERT_NOT_NULL(gen);

    uint8_t code[] = {BC_NOP};
    BCFuncDef function = {
        .name_idx = UINT32_MAX,
        .code_offset = 0,
        .code_size = sizeof(code),
        .max_stack = 0,
        .max_locals = 0,
        .param_count = 0,
        .return_type = BC_TYPE_NULL,
        .flags = BC_FUNC_FLAG_NONE,
        .reserved = 0,
    };
    BCModule module = {};
    module.code = code;
    module.code_size = sizeof(code);
    module.func_table.functions = &function;
    module.func_table.count = 1;

    ASSERT_FALSE(vj_native_compile_bytecode(gen, &module));
    ASSERT_TRUE(vj_native_has_error(gen));
    ASSERT(strstr(vj_native_get_error(gen), "does not support target architecture") != nullptr);
    ASSERT_EQ(vj_native_section_size(gen, VJ_SECTION_TEXT), 0);

    vj_native_destroy(gen);
}

// ============================================================================
// Statistics Tests
// ============================================================================

TEST(stats_initial) {
    VjNativeCodeGen* gen = vj_native_create(nullptr);
    ASSERT_NOT_NULL(gen);
    
    ASSERT_EQ(gen->stats.functions_compiled, 0);
    ASSERT_EQ(gen->stats.bytes_generated, 0);
    ASSERT_EQ(gen->stats.relocations_applied, 0);
    
    vj_native_destroy(gen);
}

// ============================================================================
// Enum Value Tests
// ============================================================================

TEST(target_enum_values) {
    ASSERT_EQ(VJ_TARGET_UNKNOWN, 0);
    ASSERT_EQ(VJ_TARGET_X86_64, 1);
    ASSERT_EQ(VJ_TARGET_ARM64, 2);
    ASSERT_EQ(VJ_TARGET_X86, 3);
    ASSERT_EQ(VJ_TARGET_ARM, 4);
    ASSERT_EQ(VJ_TARGET_WASM, 5);
}

TEST(os_enum_values) {
    ASSERT_EQ(VJ_NATIVE_OS_UNKNOWN, 0);
    ASSERT_EQ(VJ_NATIVE_OS_LINUX, 1);
    ASSERT_EQ(VJ_NATIVE_OS_MACOS, 2);
    ASSERT_EQ(VJ_NATIVE_OS_WINDOWS, 3);
    ASSERT_EQ(VJ_NATIVE_OS_FREEBSD, 4);
    ASSERT_EQ(VJ_NATIVE_OS_WASM, 5);
}

TEST(section_enum_values) {
    ASSERT_EQ(VJ_SECTION_TEXT, 0);
    ASSERT_EQ(VJ_SECTION_DATA, 1);
    ASSERT_EQ(VJ_SECTION_BSS, 2);
    ASSERT_EQ(VJ_SECTION_RODATA, 3);
    ASSERT_EQ(VJ_SECTION_SYMTAB, 4);
    ASSERT_EQ(VJ_SECTION_STRTAB, 5);
    ASSERT_EQ(VJ_SECTION_RELA, 6);
}

TEST(symbol_binding_values) {
    ASSERT_EQ(VJ_BIND_LOCAL, 0);
    ASSERT_EQ(VJ_BIND_GLOBAL, 1);
    ASSERT_EQ(VJ_BIND_WEAK, 2);
}

TEST(symbol_type_values) {
    ASSERT_EQ(VJ_SYM_NOTYPE, 0);
    ASSERT_EQ(VJ_SYM_FUNC, 1);
    ASSERT_EQ(VJ_SYM_DATA, 2);
    ASSERT_EQ(VJ_SYM_SECTION, 3);
    ASSERT_EQ(VJ_SYM_FILE, 4);
}

TEST(reloc_type_values) {
    ASSERT_EQ(VJ_RELOC_NONE, 0);
    ASSERT_EQ(VJ_RELOC_ABS64, 1);
    ASSERT_EQ(VJ_RELOC_ABS32, 2);
    ASSERT_EQ(VJ_RELOC_REL32, 3);
    ASSERT_EQ(VJ_RELOC_PLT32, 4);
    ASSERT_EQ(VJ_RELOC_GOT64, 5);
    ASSERT_EQ(VJ_RELOC_BRANCH, 6);
    ASSERT_EQ(VJ_RELOC_CALL, 7);
}

TEST(opt_level_values) {
    ASSERT_EQ(VJ_OPT_NONE, 0);
    ASSERT_EQ(VJ_OPT_BASIC, 1);
    ASSERT_EQ(VJ_OPT_DEFAULT, 2);
    ASSERT_EQ(VJ_OPT_AGGRESSIVE, 3);
    ASSERT_EQ(VJ_OPT_SIZE, 4);
}

TEST(debug_level_values) {
    ASSERT_EQ(VJ_DEBUG_NONE, 0);
    ASSERT_EQ(VJ_DEBUG_LINE, 1);
    ASSERT_EQ(VJ_DEBUG_FULL, 2);
}

// ============================================================================
// Test Main
// ============================================================================

static void run_native_target_tests(void) {
    // Target Detection
    printf("Target Detection Tests:\n");
    RUN_TEST(host_target);
    RUN_TEST(target_names);
    RUN_TEST(os_names);
}

static void run_native_configuration_tests(void) {
    // Configuration
    printf("Configuration Tests:\n");
    RUN_TEST(default_config);
    RUN_TEST(config_target);
}

static void run_native_lifecycle_tests(void) {
    // Lifecycle
    printf("Lifecycle Tests:\n");
    RUN_TEST(create_destroy);
    RUN_TEST(create_with_config);
    RUN_TEST(reset);
}

static void run_native_symbol_tests(void) {
    // Symbol Management
    printf("Symbol Management Tests:\n");
    RUN_TEST(add_symbol);
    RUN_TEST(find_symbol);
    RUN_TEST(export_symbol);
}

static void run_native_section_tests(void) {
    // Relocations
    printf("Relocation Tests:\n");
    RUN_TEST(add_relocation);
    printf("\n");
    
    // Sections
    printf("Section Tests:\n");
    RUN_TEST(get_section);
    RUN_TEST(section_size);
}

static void run_native_error_tests(void) {
    // Error Handling
    printf("Error Handling Tests:\n");
    RUN_TEST(error_handling);
    RUN_TEST(unsupported_target_fails_without_placeholder_output);
}

static void run_native_enum_tests(void) {
    // Statistics
    printf("Statistics Tests:\n");
    RUN_TEST(stats_initial);
    printf("\n");
    
    // Enum Values
    printf("Enum Value Tests:\n");
    RUN_TEST(target_enum_values);
    RUN_TEST(os_enum_values);
    RUN_TEST(section_enum_values);
    RUN_TEST(symbol_binding_values);
    RUN_TEST(symbol_type_values);
    RUN_TEST(reloc_type_values);
    RUN_TEST(opt_level_values);
    RUN_TEST(debug_level_values);
}

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;
    printf("\n================================================\n");
    printf("     VJ Language Native Code Generation Tests\n");
    printf("================================================\n\n");
    run_native_target_tests();
    run_native_configuration_tests();
    run_native_lifecycle_tests();
    run_native_symbol_tests();
    run_native_section_tests();
    run_native_error_tests();
    run_native_enum_tests();
    // Summary
    printf("================================================\n");
    printf("                  Summary\n");
    printf("================================================\n");
    printf("  Tests run:    %d\n", tests_run);
    printf("  Tests passed: %d\n", tests_passed);
    printf("  Tests failed: %d\n", tests_failed);
    printf("================================================\n\n");
    
    return tests_failed > 0 ? 1 : 0;
}
