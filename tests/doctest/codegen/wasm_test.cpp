#include <doctest/doctest.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "vj/ir.hpp"
#include "vj/wasm.hpp"
#include "vj/wasm_view.hpp"

// ============================================================================
// Code Buffer Tests
// ============================================================================

TEST_CASE("test_code_buffer_create") {
    WasmCodeBuffer* buf = wasm_code_buffer_create(64);
    REQUIRE(static_cast<bool>(buf != nullptr));
    REQUIRE(static_cast<bool>(buf->data != nullptr));
    REQUIRE(static_cast<bool>(buf->size == 0));
    REQUIRE(static_cast<bool>(buf->capacity >= 64));
    wasm_code_buffer_destroy(buf);
}

TEST_CASE("test_code_buffer_emit_byte") {
    WasmCodeBuffer* buf = wasm_code_buffer_create(8);
    REQUIRE(static_cast<bool>(buf != nullptr));
    
    REQUIRE(static_cast<bool>(wasm_code_buffer_emit_byte(buf, 0x41)));
    REQUIRE(static_cast<bool>(wasm_code_buffer_emit_byte(buf, 0x42)));
    REQUIRE(static_cast<bool>(wasm_code_buffer_emit_byte(buf, 0x43)));
    
    REQUIRE(static_cast<bool>(buf->size == 3));
    REQUIRE(static_cast<bool>(buf->data[0] == 0x41));
    REQUIRE(static_cast<bool>(buf->data[1] == 0x42));
    REQUIRE(static_cast<bool>(buf->data[2] == 0x43));
    
    wasm_code_buffer_destroy(buf);
}

TEST_CASE("test_code_buffer_emit_bytes") {
    WasmCodeBuffer* buf = wasm_code_buffer_create(8);
    REQUIRE(static_cast<bool>(buf != nullptr));
    
    uint8_t data[] = { 0x00, 0x61, 0x73, 0x6D };  // \0asm
    REQUIRE(static_cast<bool>(wasm_code_buffer_emit_bytes(buf, data, 4)));
    
    REQUIRE(static_cast<bool>(buf->size == 4));
    REQUIRE(static_cast<bool>(memcmp(buf->data, data, 4) == 0));
    
    wasm_code_buffer_destroy(buf);
}

static void assert_leb128_u_small(WasmCodeBuffer* buf) {
    // Single byte: 0-127
    REQUIRE(static_cast<bool>(wasm_code_buffer_emit_leb128_u(buf, 0)));
    REQUIRE(static_cast<bool>(buf->size == 1));
    REQUIRE(static_cast<bool>(buf->data[0] == 0x00));
    
    wasm_code_buffer_clear(buf);
    REQUIRE(static_cast<bool>(wasm_code_buffer_emit_leb128_u(buf, 127)));
    REQUIRE(static_cast<bool>(buf->size == 1));
    REQUIRE(static_cast<bool>(buf->data[0] == 0x7F));
}

static void assert_leb128_u_large(WasmCodeBuffer* buf) {
    // Two bytes: 128-16383
    wasm_code_buffer_clear(buf);
    REQUIRE(static_cast<bool>(wasm_code_buffer_emit_leb128_u(buf, 128)));
    REQUIRE(static_cast<bool>(buf->size == 2));
    REQUIRE(static_cast<bool>(buf->data[0] == 0x80));
    REQUIRE(static_cast<bool>(buf->data[1] == 0x01));
    
    wasm_code_buffer_clear(buf);
    REQUIRE(static_cast<bool>(wasm_code_buffer_emit_leb128_u(buf, 624485)));  // Example from WASM spec
    REQUIRE(static_cast<bool>(buf->size == 3));
    REQUIRE(static_cast<bool>(buf->data[0] == 0xE5));
    REQUIRE(static_cast<bool>(buf->data[1] == 0x8E));
    REQUIRE(static_cast<bool>(buf->data[2] == 0x26));
}

TEST_CASE("test_code_buffer_emit_leb128_u") {
    WasmCodeBuffer* buf = wasm_code_buffer_create(16);
    REQUIRE(static_cast<bool>(buf != nullptr));
    assert_leb128_u_small(buf);
    assert_leb128_u_large(buf);
    wasm_code_buffer_destroy(buf);
}

static void assert_leb128_s_small(WasmCodeBuffer* buf) {
    // Positive: 0
    REQUIRE(static_cast<bool>(wasm_code_buffer_emit_leb128_s(buf, 0)));
    REQUIRE(static_cast<bool>(buf->size == 1));
    REQUIRE(static_cast<bool>(buf->data[0] == 0x00));
    
    // Positive: 63 (max single byte positive)
    wasm_code_buffer_clear(buf);
    REQUIRE(static_cast<bool>(wasm_code_buffer_emit_leb128_s(buf, 63)));
    REQUIRE(static_cast<bool>(buf->size == 1));
    REQUIRE(static_cast<bool>(buf->data[0] == 0x3F));
}

static void assert_leb128_s_negative_single(WasmCodeBuffer* buf) {
    // Negative: -1
    wasm_code_buffer_clear(buf);
    REQUIRE(static_cast<bool>(wasm_code_buffer_emit_leb128_s(buf, -1)));
    REQUIRE(static_cast<bool>(buf->size == 1));
    REQUIRE(static_cast<bool>(buf->data[0] == 0x7F));
    
    // Negative: -64 (min single byte negative)
    wasm_code_buffer_clear(buf);
    REQUIRE(static_cast<bool>(wasm_code_buffer_emit_leb128_s(buf, -64)));
    REQUIRE(static_cast<bool>(buf->size == 1));
    REQUIRE(static_cast<bool>(buf->data[0] == 0x40));
}

static void assert_leb128_s_large(WasmCodeBuffer* buf) {
    // Negative: -123456 (example from spec)
    wasm_code_buffer_clear(buf);
    REQUIRE(static_cast<bool>(wasm_code_buffer_emit_leb128_s(buf, -123456)));
    REQUIRE(static_cast<bool>(buf->size == 3));
    REQUIRE(static_cast<bool>(buf->data[0] == 0xC0));
    REQUIRE(static_cast<bool>(buf->data[1] == 0xBB));
    REQUIRE(static_cast<bool>(buf->data[2] == 0x78));
}

TEST_CASE("test_code_buffer_emit_leb128_s") {
    WasmCodeBuffer* buf = wasm_code_buffer_create(16);
    REQUIRE(static_cast<bool>(buf != nullptr));
    assert_leb128_s_small(buf);
    assert_leb128_s_negative_single(buf);
    assert_leb128_s_large(buf);
    wasm_code_buffer_destroy(buf);
}

TEST_CASE("test_code_buffer_emit_string") {
    WasmCodeBuffer* buf = wasm_code_buffer_create(32);
    REQUIRE(static_cast<bool>(buf != nullptr));
    
    REQUIRE(static_cast<bool>(wasm_code_buffer_emit_string(buf, "hello")));
    REQUIRE(static_cast<bool>(buf->size == 6));  // 1 byte length + 5 bytes "hello"
    REQUIRE(static_cast<bool>(buf->data[0] == 5));  // length
    REQUIRE(static_cast<bool>(memcmp(buf->data + 1, "hello", 5) == 0));
    
    wasm_code_buffer_destroy(buf);
}

TEST_CASE("test_code_buffer_grow") {
    WasmCodeBuffer* buf = wasm_code_buffer_create(4);
    REQUIRE(static_cast<bool>(buf != nullptr));
    REQUIRE(static_cast<bool>(buf->capacity >= 4));
    
    // Fill beyond initial capacity
    for (int i = 0; i < 100; i++) {
        REQUIRE(static_cast<bool>(wasm_code_buffer_emit_byte(buf, (uint8_t)i)));
    }
    
    REQUIRE(static_cast<bool>(buf->size == 100));
    REQUIRE(static_cast<bool>(buf->capacity >= 100));
    
    // Verify data integrity
    for (int i = 0; i < 100; i++) {
        REQUIRE(static_cast<bool>(buf->data[i] == (uint8_t)i));
    }
    
    wasm_code_buffer_destroy(buf);
}

// ============================================================================
// Utility Function Tests
// ============================================================================

TEST_CASE("test_leb128_size") {
    // Unsigned
    REQUIRE(static_cast<bool>(wasm_leb128_size_u(0) == 1));
    REQUIRE(static_cast<bool>(wasm_leb128_size_u(127) == 1));
    REQUIRE(static_cast<bool>(wasm_leb128_size_u(128) == 2));
    REQUIRE(static_cast<bool>(wasm_leb128_size_u(16383) == 2));
    REQUIRE(static_cast<bool>(wasm_leb128_size_u(16384) == 3));
    
    // Signed
    REQUIRE(static_cast<bool>(wasm_leb128_size_s(0) == 1));
    REQUIRE(static_cast<bool>(wasm_leb128_size_s(63) == 1));
    REQUIRE(static_cast<bool>(wasm_leb128_size_s(-64) == 1));
    REQUIRE(static_cast<bool>(wasm_leb128_size_s(64) == 2));
    REQUIRE(static_cast<bool>(wasm_leb128_size_s(-65) == 2));
}

TEST_CASE("test_type_names") {
    REQUIRE(std::strcmp(("i32"), (wasm_type_name(WASM_TYPE_I32))) == 0);
    REQUIRE(std::strcmp(("i64"), (wasm_type_name(WASM_TYPE_I64))) == 0);
    REQUIRE(std::strcmp(("f32"), (wasm_type_name(WASM_TYPE_F32))) == 0);
    REQUIRE(std::strcmp(("f64"), (wasm_type_name(WASM_TYPE_F64))) == 0);
    REQUIRE(std::strcmp(("funcref"), (wasm_type_name(WASM_TYPE_FUNCREF))) == 0);
}

TEST_CASE("test_opcode_names") {
    REQUIRE(std::strcmp(("unreachable"), (wasm_opcode_name(WASM_OP_UNREACHABLE))) == 0);
    REQUIRE(std::strcmp(("nop"), (wasm_opcode_name(WASM_OP_NOP))) == 0);
    REQUIRE(std::strcmp(("block"), (wasm_opcode_name(WASM_OP_BLOCK))) == 0);
    REQUIRE(std::strcmp(("call"), (wasm_opcode_name(WASM_OP_CALL))) == 0);
    REQUIRE(std::strcmp(("i32.add"), (wasm_opcode_name(WASM_OP_I32_ADD))) == 0);
}

// ============================================================================
// Module Creation Tests
// ============================================================================

TEST_CASE("test_module_create") {
    WasmModule* module = wasm_module_create();
    REQUIRE(static_cast<bool>(module != nullptr));
    REQUIRE(static_cast<bool>(module->type_count == 0));
    REQUIRE(static_cast<bool>(module->func_count == 0));
    REQUIRE(static_cast<bool>(module->import_func_count == 0));
    wasm_module_destroy(module);
}

TEST_CASE("test_module_add_type") {
    WasmModule* module = wasm_module_create();
    REQUIRE(static_cast<bool>(module != nullptr));
    
    // Add void -> void type
    uint32_t const type0 = wasm_module_add_type(module, nullptr, 0, nullptr, 0);
    REQUIRE(static_cast<bool>(type0 == 0));
    REQUIRE(static_cast<bool>(module->type_count == 1));
    
    // Add (i32, i32) -> i32 type
    WasmValueType params[] = { WASM_TYPE_I32, WASM_TYPE_I32 };
    WasmValueType const result = WASM_TYPE_I32;
    uint32_t const type1 = wasm_module_add_type(module, params, 2, &result, 1);
    REQUIRE(static_cast<bool>(type1 == 1));
    REQUIRE(static_cast<bool>(module->type_count == 2));
    
    // Adding same type should return existing index
    uint32_t const type2 = wasm_module_add_type(module, params, 2, &result, 1);
    REQUIRE(static_cast<bool>(type2 == 1));
    REQUIRE(static_cast<bool>(module->type_count == 2));  // No new type added
    
    wasm_module_destroy(module);
}

TEST_CASE("test_module_add_function") {
    WasmModule* module = wasm_module_create();
    REQUIRE(static_cast<bool>(module != nullptr));
    
    // Add type first
    WasmValueType params[] = { WASM_TYPE_I32 };
    WasmValueType const result = WASM_TYPE_I32;
    uint32_t const type_idx = wasm_module_add_type(module, params, 1, &result, 1);

    // Add function
    WasmFunction const* func = wasm_module_add_function(module, "square", type_idx);
    REQUIRE(static_cast<bool>(func != nullptr));
    REQUIRE(std::strcmp(("square"), (func->name)) == 0);
    REQUIRE(static_cast<bool>(func->type_index == type_idx));
    REQUIRE(static_cast<bool>(module->func_count == 1));
    
    wasm_module_destroy(module);
}

TEST_CASE("test_module_add_import") {
    WasmModule* module = wasm_module_create();
    REQUIRE(static_cast<bool>(module != nullptr));
    
    // Add type for import
    WasmValueType params[] = { WASM_TYPE_I32 };
    uint32_t const type_idx = wasm_module_add_type(module, params, 1, nullptr, 0);

    // Add import
    uint32_t const import_idx = wasm_module_add_import_func(module, "env", "print", type_idx);
    REQUIRE(static_cast<bool>(import_idx == 0));
    REQUIRE(static_cast<bool>(module->import_func_count == 1));
    
    wasm_module_destroy(module);
}

TEST_CASE("test_module_add_export") {
    WasmModule* module = wasm_module_create();
    REQUIRE(static_cast<bool>(module != nullptr));
    
    // Add a function to export
    uint32_t const type_idx = wasm_module_add_type(module, nullptr, 0, nullptr, 0);
    WasmFunction const* func = wasm_module_add_function(module, "main", type_idx);

    // Export it
    REQUIRE(static_cast<bool>(wasm_module_add_export(module, "main", WASM_EXTERNAL_FUNC, func->func_index)));
    REQUIRE(static_cast<bool>(module->export_count == 1));
    
    wasm_module_destroy(module);
}

TEST_CASE("test_module_add_memory") {
    WasmModule* module = wasm_module_create();
    REQUIRE(static_cast<bool>(module != nullptr));
    
    REQUIRE(static_cast<bool>(wasm_module_add_memory(module, 1, 10, true)));
    REQUIRE(static_cast<bool>(module->memory_count == 1));
    REQUIRE(static_cast<bool>(module->memories[0].initial_pages == 1));
    REQUIRE(static_cast<bool>(module->memories[0].max_pages == 10));
    REQUIRE(static_cast<bool>(module->memories[0].has_max == true));
    
    wasm_module_destroy(module);
}

TEST_CASE("test_module_add_global") {
    WasmModule* module = wasm_module_create();
    REQUIRE(static_cast<bool>(module != nullptr));
    
    uint32_t idx = wasm_module_add_global(module, WASM_TYPE_I32, true, 42);
    REQUIRE(static_cast<bool>(idx == 0));
    REQUIRE(static_cast<bool>(module->global_count == 1));
    
    idx = wasm_module_add_global(module, WASM_TYPE_I64, false, 100);
    REQUIRE(static_cast<bool>(idx == 1));
    REQUIRE(static_cast<bool>(module->global_count == 2));
    
    wasm_module_destroy(module);
}

TEST_CASE("test_module_add_data") {
    vj::WasmModuleGuard module(wasm_module_create());
    REQUIRE(static_cast<bool>(module.get() != nullptr));
    
    const char* str = "Hello, WASM!";
    uint32_t const offset = wasm_module_add_data(module.get(), (const uint8_t*)str, strlen(str) + 1);
    REQUIRE(static_cast<bool>(offset == 0));
    REQUIRE(static_cast<bool>(module.get()->data_count == 1));
    REQUIRE(static_cast<bool>(module.get()->data_offset == strlen(str) + 1));
}

// ============================================================================
// Backend Tests
// ============================================================================

TEST_CASE("test_backend_create") {
    vj::WasmBackendGuard backend(wasm_backend_create(nullptr));
    REQUIRE(static_cast<bool>(backend.get() != nullptr));
    REQUIRE(static_cast<bool>(backend.get()->module != nullptr));
    REQUIRE(static_cast<bool>(!backend.get()->has_error));
}

TEST_CASE("test_backend_create_with_config") {
    WasmConfig config = wasm_config_default();
    config.initial_memory_pages = 512;
    config.enable_wasi = false;
    
    vj::WasmBackendGuard backend(wasm_backend_create(&config));
    REQUIRE(static_cast<bool>(backend.get() != nullptr));
    REQUIRE(static_cast<bool>(backend.get()->config.initial_memory_pages == 512));
    REQUIRE(static_cast<bool>(backend.get()->config.enable_wasi == false));
}

TEST_CASE("test_default_config") {
    WasmConfig const config = wasm_config_default();
    REQUIRE(static_cast<bool>(config.initial_memory_pages == 256));
    REQUIRE(static_cast<bool>(config.enable_wasi == true));
    REQUIRE(static_cast<bool>(config.emit_binary == true));
    REQUIRE(static_cast<bool>(config.emit_names == true));
}

// ============================================================================
// WASI Tests
// ============================================================================

TEST_CASE("test_wasi_imports") {
    WasmModule* module = wasm_module_create();
    REQUIRE(static_cast<bool>(module != nullptr));

    WasmConfig const config = wasm_config_default();
    REQUIRE(static_cast<bool>(wasm_add_wasi_imports(module, &config)));
    
    // Should have added multiple imports
    REQUIRE(static_cast<bool>(module->import_func_count > 0));
    
    // Check that proc_exit is imported
    WasmImport const* imp = module->imports;
    bool found_proc_exit = false;
    while (imp) {
        if (strcmp(imp->field_name, WASI_PROC_EXIT) == 0) {
            found_proc_exit = true;
            REQUIRE(std::strcmp((WASI_MODULE_NAME), (imp->module_name)) == 0);
        }
        imp = imp->next;
    }
    REQUIRE(static_cast<bool>(found_proc_exit));
    
    wasm_module_destroy(module);
}

// ============================================================================
// Binary Emission Tests
// ============================================================================

static void assert_wasm_binary_header(const WasmCodeBuffer* output) {
    REQUIRE(static_cast<bool>(output->size >= 8));
    REQUIRE(static_cast<bool>(output->data[0] == 0x00));
    REQUIRE(static_cast<bool>(output->data[1] == 0x61));
    REQUIRE(static_cast<bool>(output->data[2] == 0x73));
    REQUIRE(static_cast<bool>(output->data[3] == 0x6D));
    REQUIRE(static_cast<bool>(output->data[4] == 0x01));
    REQUIRE(static_cast<bool>(output->data[5] == 0x00));
    REQUIRE(static_cast<bool>(output->data[6] == 0x00));
    REQUIRE(static_cast<bool>(output->data[7] == 0x00));
}

TEST_CASE("test_emit_binary_header") {
    WasmModule* module = wasm_module_create();
    REQUIRE(static_cast<bool>(module != nullptr));
    
    WasmCodeBuffer* output = wasm_code_buffer_create(256);
    REQUIRE(static_cast<bool>(output != nullptr));
    
    REQUIRE(static_cast<bool>(wasm_emit_binary(module, output)));
    
    assert_wasm_binary_header(output);
    
    wasm_code_buffer_destroy(output);
    wasm_module_destroy(module);
}

TEST_CASE("test_emit_binary_with_type") {
    WasmModule* module = wasm_module_create();
    REQUIRE(static_cast<bool>(module != nullptr));
    
    // Add a type
    WasmValueType params[] = { WASM_TYPE_I32, WASM_TYPE_I32 };
    WasmValueType const result = WASM_TYPE_I32;
    wasm_module_add_type(module, params, 2, &result, 1);
    
    WasmCodeBuffer* output = wasm_code_buffer_create(256);
    REQUIRE(static_cast<bool>(output != nullptr));
    
    REQUIRE(static_cast<bool>(wasm_emit_binary(module, output)));
    
    // Should have type section (section id 1)
    REQUIRE(static_cast<bool>(output->size > 8));
    REQUIRE(static_cast<bool>(output->data[8] == 0x01));  // Type section id
    
    wasm_code_buffer_destroy(output);
    wasm_module_destroy(module);
}

TEST_CASE("test_emit_binary_with_function") {
    WasmModule* module = wasm_module_create();
    REQUIRE(static_cast<bool>(module != nullptr));
    
    // Add type and function
    uint32_t const type_idx = wasm_module_add_type(module, nullptr, 0, nullptr, 0);
    WasmFunction* func = wasm_module_add_function(module, "test", type_idx);
    
    // Add simple code
    func->code = static_cast<decltype(func->code)>(malloc(1));
    func->code[0] = WASM_OP_END;
    func->code_size = 1;
    
    WasmCodeBuffer* output = wasm_code_buffer_create(256);
    REQUIRE(static_cast<bool>(output != nullptr));
    
    REQUIRE(static_cast<bool>(wasm_emit_binary(module, output)));
    REQUIRE(static_cast<bool>(output->size > 8));
    
    wasm_code_buffer_destroy(output);
    wasm_module_destroy(module);
}

TEST_CASE("test_emit_binary_with_memory") {
    WasmModule* module = wasm_module_create();
    REQUIRE(static_cast<bool>(module != nullptr));
    
    wasm_module_add_memory(module, 1, 0, false);
    
    WasmCodeBuffer* output = wasm_code_buffer_create(256);
    REQUIRE(static_cast<bool>(output != nullptr));
    
    REQUIRE(static_cast<bool>(wasm_emit_binary(module, output)));
    
    // Find memory section (section id 5)
    bool found = false;
    for (size_t i = 8; i < output->size && !found; i++) {
        if (output->data[i] == 0x05) {
            found = true;
        }
    }
    REQUIRE(static_cast<bool>(found));
    
    wasm_code_buffer_destroy(output);
    wasm_module_destroy(module);
}

// ============================================================================
// Text Emission Tests
// ============================================================================

TEST_CASE("test_emit_text_empty_module") {
    WasmModule* module = wasm_module_create();
    REQUIRE(static_cast<bool>(module != nullptr));
    
    char* text = nullptr;
    size_t text_size = 0;
    
    REQUIRE(static_cast<bool>(wasm_emit_text(module, &text, &text_size)));
    REQUIRE(static_cast<bool>(text != nullptr));
    REQUIRE(static_cast<bool>(text_size > 0));
    
    // Should contain (module ...)
    REQUIRE(static_cast<bool>(strstr(text, "(module") != nullptr));
    REQUIRE(static_cast<bool>(text[text_size - 2] == ')'));  // Ends with )
    
    free(text);
    wasm_module_destroy(module);
}

TEST_CASE("test_emit_text_with_type") {
    WasmModule* module = wasm_module_create();
    REQUIRE(static_cast<bool>(module != nullptr));
    
    WasmValueType params[] = { WASM_TYPE_I32 };
    WasmValueType const result = WASM_TYPE_I32;
    wasm_module_add_type(module, params, 1, &result, 1);
    
    char* text = nullptr;
    size_t text_size = 0;
    
    REQUIRE(static_cast<bool>(wasm_emit_text(module, &text, &text_size)));
    REQUIRE(static_cast<bool>(text != nullptr));
    
    // Should contain type definition
    REQUIRE(static_cast<bool>(strstr(text, "(type") != nullptr));
    REQUIRE(static_cast<bool>(strstr(text, "param") != nullptr));
    REQUIRE(static_cast<bool>(strstr(text, "i32") != nullptr));
    REQUIRE(static_cast<bool>(strstr(text, "result") != nullptr));
    
    free(text);
    wasm_module_destroy(module);
}

TEST_CASE("test_emit_text_with_memory") {
    WasmModule* module = wasm_module_create();
    REQUIRE(static_cast<bool>(module != nullptr));
    
    wasm_module_add_memory(module, 16, 256, true);
    
    char* text = nullptr;
    size_t text_size = 0;
    
    REQUIRE(static_cast<bool>(wasm_emit_text(module, &text, &text_size)));
    REQUIRE(static_cast<bool>(text != nullptr));
    
    // Should contain memory
    REQUIRE(static_cast<bool>(strstr(text, "(memory") != nullptr));
    REQUIRE(static_cast<bool>(strstr(text, "16") != nullptr));
    REQUIRE(static_cast<bool>(strstr(text, "256") != nullptr));
    
    free(text);
    wasm_module_destroy(module);
}

TEST_CASE("test_emit_text_with_export") {
    WasmModule* module = wasm_module_create();
    REQUIRE(static_cast<bool>(module != nullptr));

    uint32_t const type_idx = wasm_module_add_type(module, nullptr, 0, nullptr, 0);
    WasmFunction const* func = wasm_module_add_function(module, "main", type_idx);
    wasm_module_add_export(module, "main", WASM_EXTERNAL_FUNC, func->func_index);
    
    char* text = nullptr;
    size_t text_size = 0;
    
    REQUIRE(static_cast<bool>(wasm_emit_text(module, &text, &text_size)));
    REQUIRE(static_cast<bool>(text != nullptr));
    
    // Should contain export
    REQUIRE(static_cast<bool>(strstr(text, "(export") != nullptr));
    REQUIRE(static_cast<bool>(strstr(text, "\"main\"") != nullptr));
    REQUIRE(static_cast<bool>(strstr(text, "func") != nullptr));
    
    free(text);
    wasm_module_destroy(module);
}

// ============================================================================
// Integration Tests
// ============================================================================

TEST_CASE("test_complete_wasm_module") {
    // Build a complete simple WASM module
    WasmModule* module = wasm_module_create();
    REQUIRE(static_cast<bool>(module != nullptr));
    
    // Add memory
    wasm_module_add_memory(module, 1, 0, false);
    
    // Add global (stack pointer)
    wasm_module_add_global(module, WASM_TYPE_I32, true, 65536);
    
    // Add type for main: () -> i32
    WasmValueType const result = WASM_TYPE_I32;
    uint32_t const type_idx = wasm_module_add_type(module, nullptr, 0, &result, 1);

    // Add main function
    WasmFunction* main = wasm_module_add_function(module, "main", type_idx);
    REQUIRE(static_cast<bool>(main != nullptr));
    
    // Simple code: return 42
    WasmCodeBuffer* code = wasm_code_buffer_create(16);
    wasm_code_buffer_emit_byte(code, WASM_OP_I32_CONST);
    wasm_code_buffer_emit_leb128_s(code, 42);
    wasm_code_buffer_emit_byte(code, WASM_OP_END);
    
    main->code = code->data;
    main->code_size = code->size;
    code->data = nullptr;
    wasm_code_buffer_destroy(code);
    
    // Export main and memory
    wasm_module_add_export(module, "_start", WASM_EXTERNAL_FUNC, main->func_index);
    wasm_module_add_export(module, "memory", WASM_EXTERNAL_MEMORY, 0);
    
    // Emit binary
    WasmCodeBuffer* output = wasm_code_buffer_create(256);
    REQUIRE(static_cast<bool>(wasm_emit_binary(module, output)));
    REQUIRE(static_cast<bool>(output->size > 0));
    
    // Emit text
    char* text = nullptr;
    size_t text_size = 0;
    REQUIRE(static_cast<bool>(wasm_emit_text(module, &text, &text_size)));
    REQUIRE(static_cast<bool>(text != nullptr));
    REQUIRE(static_cast<bool>(strstr(text, "_start") != nullptr));
    
    printf("Generated WASM binary: %zu bytes\n", output->size);
    printf("Generated WAT:\n%s\n", text);
    
    free(text);
    wasm_code_buffer_destroy(output);
    wasm_module_destroy(module);
}

TEST_CASE("test_wasm_add_function") {
    WasmModule* module = wasm_module_create();
    REQUIRE(static_cast<bool>(module != nullptr));
    
    // Add type for add: (i32, i32) -> i32
    WasmValueType params[] = { WASM_TYPE_I32, WASM_TYPE_I32 };
    WasmValueType const result = WASM_TYPE_I32;
    uint32_t const type_idx = wasm_module_add_type(module, params, 2, &result, 1);

    // Add function
    WasmFunction* add = wasm_module_add_function(module, "add", type_idx);
    add->local_count = 0;
    
    // Code: local.get 0, local.get 1, i32.add, end
    WasmCodeBuffer* code = wasm_code_buffer_create(16);
    wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
    wasm_code_buffer_emit_leb128_u(code, 0);
    wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
    wasm_code_buffer_emit_leb128_u(code, 1);
    wasm_code_buffer_emit_byte(code, WASM_OP_I32_ADD);
    wasm_code_buffer_emit_byte(code, WASM_OP_END);
    
    add->code = code->data;
    add->code_size = code->size;
    code->data = nullptr;
    wasm_code_buffer_destroy(code);
    
    // Export
    wasm_module_add_export(module, "add", WASM_EXTERNAL_FUNC, add->func_index);
    
    // Generate WAT
    char* text = nullptr;
    size_t text_size = 0;
    REQUIRE(static_cast<bool>(wasm_emit_text(module, &text, &text_size)));
    REQUIRE(static_cast<bool>(strstr(text, "add") != nullptr));
    REQUIRE(static_cast<bool>(strstr(text, "param") != nullptr));
    REQUIRE(static_cast<bool>(strstr(text, "result") != nullptr));
    
    free(text);
    wasm_module_destroy(module);
}

// ============================================================================
// Type Translation Tests
// ============================================================================

TEST_CASE("test_type_from_ir") {
    // Test with nullptr type
    REQUIRE(static_cast<bool>(wasm_type_from_ir(nullptr) == WASM_TYPE_I32));
    
    // Create some IR types and test translation
    IRType const void_type = {.kind = IR_TYPE_VOID, .name = nullptr, .name_length = 0, .array = {}};
    REQUIRE(static_cast<bool>(wasm_type_from_ir(&void_type) == WASM_TYPE_VOID));

    IRType const i32_type = {.kind = IR_TYPE_I32, .name = nullptr, .name_length = 0, .array = {}};
    REQUIRE(static_cast<bool>(wasm_type_from_ir(&i32_type) == WASM_TYPE_I32));

    IRType const i64_type = {.kind = IR_TYPE_I64, .name = nullptr, .name_length = 0, .array = {}};
    REQUIRE(static_cast<bool>(wasm_type_from_ir(&i64_type) == WASM_TYPE_I64));

    IRType const f32_type = {.kind = IR_TYPE_F32, .name = nullptr, .name_length = 0, .array = {}};
    REQUIRE(static_cast<bool>(wasm_type_from_ir(&f32_type) == WASM_TYPE_F32));

    IRType const f64_type = {.kind = IR_TYPE_F64, .name = nullptr, .name_length = 0, .array = {}};
    REQUIRE(static_cast<bool>(wasm_type_from_ir(&f64_type) == WASM_TYPE_F64));

    IRType const ptr_type = {.kind = IR_TYPE_PTR, .name = nullptr, .name_length = 0, .array = {}};
    REQUIRE(static_cast<bool>(wasm_type_from_ir(&ptr_type) == WASM_TYPE_I32));  // Pointers are i32
}

