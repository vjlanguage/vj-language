#include <doctest/doctest.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include "vj/bytecode.hpp"
#include "vj/native.hpp"

// ============================================================================
// Target Detection Tests
// ============================================================================

TEST_CASE("host_target") {
    VjTargetTriple const triple = vj_native_host_target();

    // Should detect some architecture
    REQUIRE((triple.arch) != (VJ_TARGET_UNKNOWN));
    
    // Should detect some OS
    REQUIRE((triple.os) != (VJ_NATIVE_OS_UNKNOWN));
    
    // Should have an ABI
    REQUIRE((triple.abi) != nullptr);
}

TEST_CASE("target_names") {
    REQUIRE(std::strcmp((vj_native_target_name(VJ_TARGET_X86_64)), ("x86_64")) == 0);
    REQUIRE(std::strcmp((vj_native_target_name(VJ_TARGET_ARM64)), ("arm64")) == 0);
    REQUIRE(std::strcmp((vj_native_target_name(VJ_TARGET_X86)), ("x86")) == 0);
    REQUIRE(std::strcmp((vj_native_target_name(VJ_TARGET_ARM)), ("arm")) == 0);
    REQUIRE(std::strcmp((vj_native_target_name(VJ_TARGET_WASM)), ("wasm")) == 0);
    REQUIRE(std::strcmp((vj_native_target_name(VJ_TARGET_UNKNOWN)), ("unknown")) == 0);
}

TEST_CASE("os_names") {
    REQUIRE(std::strcmp((vj_native_os_name(VJ_NATIVE_OS_LINUX)), ("linux")) == 0);
    REQUIRE(std::strcmp((vj_native_os_name(VJ_NATIVE_OS_MACOS)), ("macos")) == 0);
    REQUIRE(std::strcmp((vj_native_os_name(VJ_NATIVE_OS_WINDOWS)), ("windows")) == 0);
    REQUIRE(std::strcmp((vj_native_os_name(VJ_NATIVE_OS_FREEBSD)), ("freebsd")) == 0);
    REQUIRE(std::strcmp((vj_native_os_name(VJ_NATIVE_OS_WASM)), ("wasm")) == 0);
    REQUIRE(std::strcmp((vj_native_os_name(VJ_NATIVE_OS_UNKNOWN)), ("unknown")) == 0);
}

// ============================================================================
// Configuration Tests
// ============================================================================

TEST_CASE("default_config") {
    VjNativeConfig const config = vj_native_default_config();

    REQUIRE((config.opt_level) == (VJ_OPT_DEFAULT));
    REQUIRE((config.debug_level) == (VJ_DEBUG_NONE));
    REQUIRE_FALSE(config.pic);
    REQUIRE_FALSE(config.pie);
    REQUIRE(config.stack_protector);
    REQUIRE(config.frame_pointer);
    REQUIRE_FALSE(config.emit_assembly);
    REQUIRE(config.emit_object);
    REQUIRE_FALSE(config.emit_executable);
    REQUIRE((config.stack_alignment) == (16));
}

TEST_CASE("config_target") {
    VjNativeConfig const config = vj_native_default_config();

    // Target should be host by default
    VjTargetTriple const host = vj_native_host_target();
    REQUIRE((config.target.arch) == (host.arch));
    REQUIRE((config.target.os) == (host.os));
}

// ============================================================================
// Code Generator Lifecycle Tests
// ============================================================================

TEST_CASE("create_destroy") {
    VjNativeCodeGen* gen = vj_native_create(nullptr);
    REQUIRE((gen) != nullptr);
    
    vj_native_destroy(gen);
}

TEST_CASE("create_with_config") {
    VjNativeConfig config = vj_native_default_config();
    config.opt_level = VJ_OPT_AGGRESSIVE;
    config.pic = true;
    
    VjNativeCodeGen* gen = vj_native_create(&config);
    REQUIRE((gen) != nullptr);
    REQUIRE((gen->config.opt_level) == (VJ_OPT_AGGRESSIVE));
    REQUIRE(gen->config.pic);
    
    vj_native_destroy(gen);
}

TEST_CASE("reset") {
    VjNativeCodeGen* gen = vj_native_create(nullptr);
    REQUIRE((gen) != nullptr);
    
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
    REQUIRE((gen->symbol_count) == (1));
    
    // Reset should clear everything
    vj_native_reset(gen);
    REQUIRE((gen->symbol_count) == (0));
    
    vj_native_destroy(gen);
}

// ============================================================================
// Symbol Management Tests
// ============================================================================

TEST_CASE("add_symbol") {
    VjNativeCodeGen* gen = vj_native_create(nullptr);
    REQUIRE((gen) != nullptr);

    VjNativeSymbol const sym = {
        .name = "main",
        .binding = VJ_BIND_GLOBAL,
        .type = VJ_SYM_FUNC,
        .section = VJ_SECTION_TEXT,
        .offset = 0,
        .size = 256,
    };

    uint32_t const idx = vj_native_add_symbol(gen, &sym);
    REQUIRE((idx) != (UINT32_MAX));
    REQUIRE((gen->symbol_count) == (1));
    
    vj_native_destroy(gen);
}

TEST_CASE("find_symbol") {
    VjNativeCodeGen* gen = vj_native_create(nullptr);
    REQUIRE((gen) != nullptr);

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
    REQUIRE((found) != nullptr);
    REQUIRE(std::strcmp((found->name), ("func_b")) == 0);
    REQUIRE((found->binding) == (VJ_BIND_GLOBAL));
    REQUIRE((found->offset) == (100));
    
    // Not found
    found = vj_native_find_symbol(gen, "nonexistent");
    REQUIRE((found) == nullptr);
    
    vj_native_destroy(gen);
}

TEST_CASE("export_symbol") {
    VjNativeCodeGen* gen = vj_native_create(nullptr);
    REQUIRE((gen) != nullptr);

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
    REQUIRE((found->binding) == (VJ_BIND_LOCAL));
    
    REQUIRE(vj_native_export_symbol(gen, "helper"));
    REQUIRE((found->binding) == (VJ_BIND_GLOBAL));
    
    // Export nonexistent should fail
    REQUIRE_FALSE(vj_native_export_symbol(gen, "nonexistent"));
    
    vj_native_destroy(gen);
}

// ============================================================================
// Relocation Tests
// ============================================================================

TEST_CASE("add_relocation") {
    VjNativeCodeGen* gen = vj_native_create(nullptr);
    REQUIRE((gen) != nullptr);

    VjRelocation const reloc = {
        .type = VJ_RELOC_REL32,
        .section = VJ_SECTION_TEXT,
        .offset = 10,
        .addend = -4,
        .symbol_index = 0,
    };

    REQUIRE(vj_native_add_relocation(gen, &reloc));
    REQUIRE((gen->reloc_count) == (1));
    
    vj_native_destroy(gen);
}

// ============================================================================
// Section Tests
// ============================================================================

TEST_CASE("get_section") {
    VjNativeCodeGen* gen = vj_native_create(nullptr);
    REQUIRE((gen) != nullptr);

    VjNativeSection const* text = vj_native_get_section(gen, VJ_SECTION_TEXT);
    REQUIRE((text) != nullptr);
    REQUIRE((text->type) == (VJ_SECTION_TEXT));
    REQUIRE(std::strcmp((text->name), (".text")) == 0);

    VjNativeSection const* data = vj_native_get_section(gen, VJ_SECTION_DATA);
    REQUIRE((data) != nullptr);
    REQUIRE((data->type) == (VJ_SECTION_DATA));
    REQUIRE(std::strcmp((data->name), (".data")) == 0);

    VjNativeSection const* rodata = vj_native_get_section(gen, VJ_SECTION_RODATA);
    REQUIRE((rodata) != nullptr);
    REQUIRE(std::strcmp((rodata->name), (".rodata")) == 0);
    
    // Invalid section
    VjNativeSection const* invalid = vj_native_get_section(gen, VJ_SECTION_COUNT);
    REQUIRE((invalid) == nullptr);
    
    vj_native_destroy(gen);
}

TEST_CASE("section_size") {
    VjNativeCodeGen* gen = vj_native_create(nullptr);
    REQUIRE((gen) != nullptr);
    
    REQUIRE(vj_native_section_size(gen, VJ_SECTION_TEXT) == 0);
    REQUIRE(vj_native_section_size(gen, VJ_SECTION_DATA) == 0);
    
    vj_native_destroy(gen);
}

// ============================================================================
// Error Handling Tests
// ============================================================================

TEST_CASE("error_handling") {
    VjNativeCodeGen* gen = vj_native_create(nullptr);
    REQUIRE((gen) != nullptr);
    
    REQUIRE_FALSE(vj_native_has_error(gen));
    
    // Compile bytecode should set error (not implemented)
    REQUIRE_FALSE(vj_native_compile_bytecode(gen, nullptr));
    // Note: compile with nullptr doesn't set error, it just returns false
    
    // Simulate an error
    gen->has_error = true;
    snprintf(gen->error_message, sizeof(gen->error_message), "Test error");
    
    REQUIRE(vj_native_has_error(gen));
    
    const char* err = vj_native_get_error(gen);
    REQUIRE((err) != nullptr);
    
    vj_native_clear_error(gen);
    REQUIRE_FALSE(vj_native_has_error(gen));
    
    vj_native_destroy(gen);
}

TEST_CASE("unsupported_target_fails_without_placeholder_output") {
    VjNativeConfig config = vj_native_default_config();
    config.target.arch = VJ_TARGET_WASM;
    VjNativeCodeGen* gen = vj_native_create(&config);
    REQUIRE((gen) != nullptr);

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

    REQUIRE_FALSE(vj_native_compile_bytecode(gen, &module));
    REQUIRE(vj_native_has_error(gen));
    REQUIRE(strstr(vj_native_get_error(gen), "does not support target architecture") != nullptr);
    REQUIRE(vj_native_section_size(gen, VJ_SECTION_TEXT) == 0);

    vj_native_destroy(gen);
}

// ============================================================================
// Statistics Tests
// ============================================================================

TEST_CASE("stats_initial") {
    VjNativeCodeGen* gen = vj_native_create(nullptr);
    REQUIRE((gen) != nullptr);
    
    REQUIRE((gen->stats.functions_compiled) == (0));
    REQUIRE((gen->stats.bytes_generated) == (0));
    REQUIRE((gen->stats.relocations_applied) == (0));
    
    vj_native_destroy(gen);
}

// ============================================================================
// Enum Value Tests
// ============================================================================

TEST_CASE("target_enum_values") {
    REQUIRE((VJ_TARGET_UNKNOWN) == (0));
    REQUIRE((VJ_TARGET_X86_64) == (1));
    REQUIRE((VJ_TARGET_ARM64) == (2));
    REQUIRE((VJ_TARGET_X86) == (3));
    REQUIRE((VJ_TARGET_ARM) == (4));
    REQUIRE((VJ_TARGET_WASM) == (5));
}

TEST_CASE("os_enum_values") {
    REQUIRE((VJ_NATIVE_OS_UNKNOWN) == (0));
    REQUIRE((VJ_NATIVE_OS_LINUX) == (1));
    REQUIRE((VJ_NATIVE_OS_MACOS) == (2));
    REQUIRE((VJ_NATIVE_OS_WINDOWS) == (3));
    REQUIRE((VJ_NATIVE_OS_FREEBSD) == (4));
    REQUIRE((VJ_NATIVE_OS_WASM) == (5));
}

TEST_CASE("section_enum_values") {
    REQUIRE((VJ_SECTION_TEXT) == (0));
    REQUIRE((VJ_SECTION_DATA) == (1));
    REQUIRE((VJ_SECTION_BSS) == (2));
    REQUIRE((VJ_SECTION_RODATA) == (3));
    REQUIRE((VJ_SECTION_SYMTAB) == (4));
    REQUIRE((VJ_SECTION_STRTAB) == (5));
    REQUIRE((VJ_SECTION_RELA) == (6));
}

TEST_CASE("symbol_binding_values") {
    REQUIRE((VJ_BIND_LOCAL) == (0));
    REQUIRE((VJ_BIND_GLOBAL) == (1));
    REQUIRE((VJ_BIND_WEAK) == (2));
}

TEST_CASE("symbol_type_values") {
    REQUIRE((VJ_SYM_NOTYPE) == (0));
    REQUIRE((VJ_SYM_FUNC) == (1));
    REQUIRE((VJ_SYM_DATA) == (2));
    REQUIRE((VJ_SYM_SECTION) == (3));
    REQUIRE((VJ_SYM_FILE) == (4));
}

TEST_CASE("reloc_type_values") {
    REQUIRE((VJ_RELOC_NONE) == (0));
    REQUIRE((VJ_RELOC_ABS64) == (1));
    REQUIRE((VJ_RELOC_ABS32) == (2));
    REQUIRE((VJ_RELOC_REL32) == (3));
    REQUIRE((VJ_RELOC_PLT32) == (4));
    REQUIRE((VJ_RELOC_GOT64) == (5));
    REQUIRE((VJ_RELOC_BRANCH) == (6));
    REQUIRE((VJ_RELOC_CALL) == (7));
}

TEST_CASE("opt_level_values") {
    REQUIRE((VJ_OPT_NONE) == (0));
    REQUIRE((VJ_OPT_BASIC) == (1));
    REQUIRE((VJ_OPT_DEFAULT) == (2));
    REQUIRE((VJ_OPT_AGGRESSIVE) == (3));
    REQUIRE((VJ_OPT_SIZE) == (4));
}

TEST_CASE("debug_level_values") {
    REQUIRE((VJ_DEBUG_NONE) == (0));
    REQUIRE((VJ_DEBUG_LINE) == (1));
    REQUIRE((VJ_DEBUG_FULL) == (2));
}

