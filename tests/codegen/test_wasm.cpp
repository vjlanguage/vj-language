/**
 * VJ Language WASM Backend Tests
 */

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "vj/ir.hpp"
#include "vj/wasm.hpp"
#include "vj/wasm_view.hpp"

// ============================================================================
// Test Framework
// ============================================================================

static struct {
    int passed;
    int failed;
    int total;
} test_stats = {0, 0, 0};

#define COLOR_RED "\033[31m"
#define COLOR_GREEN "\033[32m"
#define COLOR_RESET "\033[0m"

#define TEST(name) \
    static void name(void); \
    static void run_##name(void) { \
        printf("  " #name "... "); \
        fflush(stdout); \
        test_stats.total++; \
        name(); \
        test_stats.passed++; \
        printf(COLOR_GREEN "PASS" COLOR_RESET "\n"); \
    } \
    static void name(void)

#define RUN_TEST(name) run_##name()

#define ASSERT(condition) do { \
    if (!(condition)) { \
        printf(COLOR_RED "FAIL" COLOR_RESET "\n"); \
        printf("    Assertion failed: %s\n", #condition); \
        printf("    at %s:%d\n", __FILE__, __LINE__); \
        test_stats.failed++; \
        test_stats.passed--; \
        return; \
    } \
} while(0)

#define ASSERT_EQ(actual, expected) ASSERT((actual) == (expected))

#define ASSERT_STR_EQ(actual, expected) ASSERT(strcmp(actual, expected) == 0)

#define TEST_REPORT() (test_stats.failed ? 1 : 0)

// ============================================================================
// Code Buffer Tests
// ============================================================================

TEST(test_code_buffer_create) {
    WasmCodeBuffer* buf = wasm_code_buffer_create(64);
    ASSERT(buf != nullptr);
    ASSERT(buf->data != nullptr);
    ASSERT(buf->size == 0);
    ASSERT(buf->capacity >= 64);
    wasm_code_buffer_destroy(buf);
}

TEST(test_code_buffer_emit_byte) {
    WasmCodeBuffer* buf = wasm_code_buffer_create(8);
    ASSERT(buf != nullptr);
    
    ASSERT(wasm_code_buffer_emit_byte(buf, 0x41));
    ASSERT(wasm_code_buffer_emit_byte(buf, 0x42));
    ASSERT(wasm_code_buffer_emit_byte(buf, 0x43));
    
    ASSERT(buf->size == 3);
    ASSERT(buf->data[0] == 0x41);
    ASSERT(buf->data[1] == 0x42);
    ASSERT(buf->data[2] == 0x43);
    
    wasm_code_buffer_destroy(buf);
}

TEST(test_code_buffer_emit_bytes) {
    WasmCodeBuffer* buf = wasm_code_buffer_create(8);
    ASSERT(buf != nullptr);
    
    uint8_t data[] = { 0x00, 0x61, 0x73, 0x6D };  // \0asm
    ASSERT(wasm_code_buffer_emit_bytes(buf, data, 4));
    
    ASSERT(buf->size == 4);
    ASSERT(memcmp(buf->data, data, 4) == 0);
    
    wasm_code_buffer_destroy(buf);
}

static void assert_leb128_u_small(WasmCodeBuffer* buf) {
    // Single byte: 0-127
    ASSERT(wasm_code_buffer_emit_leb128_u(buf, 0));
    ASSERT(buf->size == 1);
    ASSERT(buf->data[0] == 0x00);
    
    wasm_code_buffer_clear(buf);
    ASSERT(wasm_code_buffer_emit_leb128_u(buf, 127));
    ASSERT(buf->size == 1);
    ASSERT(buf->data[0] == 0x7F);
}

static void assert_leb128_u_large(WasmCodeBuffer* buf) {
    // Two bytes: 128-16383
    wasm_code_buffer_clear(buf);
    ASSERT(wasm_code_buffer_emit_leb128_u(buf, 128));
    ASSERT(buf->size == 2);
    ASSERT(buf->data[0] == 0x80);
    ASSERT(buf->data[1] == 0x01);
    
    wasm_code_buffer_clear(buf);
    ASSERT(wasm_code_buffer_emit_leb128_u(buf, 624485));  // Example from WASM spec
    ASSERT(buf->size == 3);
    ASSERT(buf->data[0] == 0xE5);
    ASSERT(buf->data[1] == 0x8E);
    ASSERT(buf->data[2] == 0x26);
}

TEST(test_code_buffer_emit_leb128_u) {
    WasmCodeBuffer* buf = wasm_code_buffer_create(16);
    ASSERT(buf != nullptr);
    assert_leb128_u_small(buf);
    assert_leb128_u_large(buf);
    wasm_code_buffer_destroy(buf);
}

static void assert_leb128_s_small(WasmCodeBuffer* buf) {
    // Positive: 0
    ASSERT(wasm_code_buffer_emit_leb128_s(buf, 0));
    ASSERT(buf->size == 1);
    ASSERT(buf->data[0] == 0x00);
    
    // Positive: 63 (max single byte positive)
    wasm_code_buffer_clear(buf);
    ASSERT(wasm_code_buffer_emit_leb128_s(buf, 63));
    ASSERT(buf->size == 1);
    ASSERT(buf->data[0] == 0x3F);
}

static void assert_leb128_s_negative_single(WasmCodeBuffer* buf) {
    // Negative: -1
    wasm_code_buffer_clear(buf);
    ASSERT(wasm_code_buffer_emit_leb128_s(buf, -1));
    ASSERT(buf->size == 1);
    ASSERT(buf->data[0] == 0x7F);
    
    // Negative: -64 (min single byte negative)
    wasm_code_buffer_clear(buf);
    ASSERT(wasm_code_buffer_emit_leb128_s(buf, -64));
    ASSERT(buf->size == 1);
    ASSERT(buf->data[0] == 0x40);
}

static void assert_leb128_s_large(WasmCodeBuffer* buf) {
    // Negative: -123456 (example from spec)
    wasm_code_buffer_clear(buf);
    ASSERT(wasm_code_buffer_emit_leb128_s(buf, -123456));
    ASSERT(buf->size == 3);
    ASSERT(buf->data[0] == 0xC0);
    ASSERT(buf->data[1] == 0xBB);
    ASSERT(buf->data[2] == 0x78);
}

TEST(test_code_buffer_emit_leb128_s) {
    WasmCodeBuffer* buf = wasm_code_buffer_create(16);
    ASSERT(buf != nullptr);
    assert_leb128_s_small(buf);
    assert_leb128_s_negative_single(buf);
    assert_leb128_s_large(buf);
    wasm_code_buffer_destroy(buf);
}

TEST(test_code_buffer_emit_string) {
    WasmCodeBuffer* buf = wasm_code_buffer_create(32);
    ASSERT(buf != nullptr);
    
    ASSERT(wasm_code_buffer_emit_string(buf, "hello"));
    ASSERT(buf->size == 6);  // 1 byte length + 5 bytes "hello"
    ASSERT(buf->data[0] == 5);  // length
    ASSERT(memcmp(buf->data + 1, "hello", 5) == 0);
    
    wasm_code_buffer_destroy(buf);
}

TEST(test_code_buffer_grow) {
    WasmCodeBuffer* buf = wasm_code_buffer_create(4);
    ASSERT(buf != nullptr);
    ASSERT(buf->capacity >= 4);
    
    // Fill beyond initial capacity
    for (int i = 0; i < 100; i++) {
        ASSERT(wasm_code_buffer_emit_byte(buf, (uint8_t)i));
    }
    
    ASSERT(buf->size == 100);
    ASSERT(buf->capacity >= 100);
    
    // Verify data integrity
    for (int i = 0; i < 100; i++) {
        ASSERT(buf->data[i] == (uint8_t)i);
    }
    
    wasm_code_buffer_destroy(buf);
}

// ============================================================================
// Utility Function Tests
// ============================================================================

TEST(test_leb128_size) {
    // Unsigned
    ASSERT(wasm_leb128_size_u(0) == 1);
    ASSERT(wasm_leb128_size_u(127) == 1);
    ASSERT(wasm_leb128_size_u(128) == 2);
    ASSERT(wasm_leb128_size_u(16383) == 2);
    ASSERT(wasm_leb128_size_u(16384) == 3);
    
    // Signed
    ASSERT(wasm_leb128_size_s(0) == 1);
    ASSERT(wasm_leb128_size_s(63) == 1);
    ASSERT(wasm_leb128_size_s(-64) == 1);
    ASSERT(wasm_leb128_size_s(64) == 2);
    ASSERT(wasm_leb128_size_s(-65) == 2);
}

TEST(test_type_names) {
    ASSERT_STR_EQ("i32", wasm_type_name(WASM_TYPE_I32));
    ASSERT_STR_EQ("i64", wasm_type_name(WASM_TYPE_I64));
    ASSERT_STR_EQ("f32", wasm_type_name(WASM_TYPE_F32));
    ASSERT_STR_EQ("f64", wasm_type_name(WASM_TYPE_F64));
    ASSERT_STR_EQ("funcref", wasm_type_name(WASM_TYPE_FUNCREF));
}

TEST(test_opcode_names) {
    ASSERT_STR_EQ("unreachable", wasm_opcode_name(WASM_OP_UNREACHABLE));
    ASSERT_STR_EQ("nop", wasm_opcode_name(WASM_OP_NOP));
    ASSERT_STR_EQ("block", wasm_opcode_name(WASM_OP_BLOCK));
    ASSERT_STR_EQ("call", wasm_opcode_name(WASM_OP_CALL));
    ASSERT_STR_EQ("i32.add", wasm_opcode_name(WASM_OP_I32_ADD));
}

// ============================================================================
// Module Creation Tests
// ============================================================================

TEST(test_module_create) {
    WasmModule* module = wasm_module_create();
    ASSERT(module != nullptr);
    ASSERT(module->type_count == 0);
    ASSERT(module->func_count == 0);
    ASSERT(module->import_func_count == 0);
    wasm_module_destroy(module);
}

TEST(test_module_add_type) {
    WasmModule* module = wasm_module_create();
    ASSERT(module != nullptr);
    
    // Add void -> void type
    uint32_t const type0 = wasm_module_add_type(module, nullptr, 0, nullptr, 0);
    ASSERT(type0 == 0);
    ASSERT(module->type_count == 1);
    
    // Add (i32, i32) -> i32 type
    WasmValueType params[] = { WASM_TYPE_I32, WASM_TYPE_I32 };
    WasmValueType const result = WASM_TYPE_I32;
    uint32_t const type1 = wasm_module_add_type(module, params, 2, &result, 1);
    ASSERT(type1 == 1);
    ASSERT(module->type_count == 2);
    
    // Adding same type should return existing index
    uint32_t const type2 = wasm_module_add_type(module, params, 2, &result, 1);
    ASSERT(type2 == 1);
    ASSERT(module->type_count == 2);  // No new type added
    
    wasm_module_destroy(module);
}

TEST(test_module_add_function) {
    WasmModule* module = wasm_module_create();
    ASSERT(module != nullptr);
    
    // Add type first
    WasmValueType params[] = { WASM_TYPE_I32 };
    WasmValueType const result = WASM_TYPE_I32;
    uint32_t const type_idx = wasm_module_add_type(module, params, 1, &result, 1);

    // Add function
    WasmFunction const* func = wasm_module_add_function(module, "square", type_idx);
    ASSERT(func != nullptr);
    ASSERT_STR_EQ("square", func->name);
    ASSERT(func->type_index == type_idx);
    ASSERT(module->func_count == 1);
    
    wasm_module_destroy(module);
}

TEST(test_module_add_import) {
    WasmModule* module = wasm_module_create();
    ASSERT(module != nullptr);
    
    // Add type for import
    WasmValueType params[] = { WASM_TYPE_I32 };
    uint32_t const type_idx = wasm_module_add_type(module, params, 1, nullptr, 0);

    // Add import
    uint32_t const import_idx = wasm_module_add_import_func(module, "env", "print", type_idx);
    ASSERT(import_idx == 0);
    ASSERT(module->import_func_count == 1);
    
    wasm_module_destroy(module);
}

TEST(test_module_add_export) {
    WasmModule* module = wasm_module_create();
    ASSERT(module != nullptr);
    
    // Add a function to export
    uint32_t const type_idx = wasm_module_add_type(module, nullptr, 0, nullptr, 0);
    WasmFunction const* func = wasm_module_add_function(module, "main", type_idx);

    // Export it
    ASSERT(wasm_module_add_export(module, "main", WASM_EXTERNAL_FUNC, func->func_index));
    ASSERT(module->export_count == 1);
    
    wasm_module_destroy(module);
}

TEST(test_module_add_memory) {
    WasmModule* module = wasm_module_create();
    ASSERT(module != nullptr);
    
    ASSERT(wasm_module_add_memory(module, 1, 10, true));
    ASSERT(module->memory_count == 1);
    ASSERT(module->memories[0].initial_pages == 1);
    ASSERT(module->memories[0].max_pages == 10);
    ASSERT(module->memories[0].has_max == true);
    
    wasm_module_destroy(module);
}

TEST(test_module_add_global) {
    WasmModule* module = wasm_module_create();
    ASSERT(module != nullptr);
    
    uint32_t idx = wasm_module_add_global(module, WASM_TYPE_I32, true, 42);
    ASSERT(idx == 0);
    ASSERT(module->global_count == 1);
    
    idx = wasm_module_add_global(module, WASM_TYPE_I64, false, 100);
    ASSERT(idx == 1);
    ASSERT(module->global_count == 2);
    
    wasm_module_destroy(module);
}

TEST(test_module_add_data) {
    vj::WasmModuleGuard module(wasm_module_create());
    ASSERT(module.get() != nullptr);
    
    const char* str = "Hello, WASM!";
    uint32_t const offset = wasm_module_add_data(module.get(), (const uint8_t*)str, strlen(str) + 1);
    ASSERT(offset == 0);
    ASSERT(module.get()->data_count == 1);
    ASSERT(module.get()->data_offset == strlen(str) + 1);
}

// ============================================================================
// Backend Tests
// ============================================================================

TEST(test_backend_create) {
    vj::WasmBackendGuard backend(wasm_backend_create(nullptr));
    ASSERT(backend.get() != nullptr);
    ASSERT(backend.get()->module != nullptr);
    ASSERT(!backend.get()->has_error);
}

TEST(test_backend_create_with_config) {
    WasmConfig config = wasm_config_default();
    config.initial_memory_pages = 512;
    config.enable_wasi = false;
    
    vj::WasmBackendGuard backend(wasm_backend_create(&config));
    ASSERT(backend.get() != nullptr);
    ASSERT(backend.get()->config.initial_memory_pages == 512);
    ASSERT(backend.get()->config.enable_wasi == false);
}

TEST(test_default_config) {
    WasmConfig const config = wasm_config_default();
    ASSERT(config.initial_memory_pages == 256);
    ASSERT(config.enable_wasi == true);
    ASSERT(config.emit_binary == true);
    ASSERT(config.emit_names == true);
}

// ============================================================================
// WASI Tests
// ============================================================================

TEST(test_wasi_imports) {
    WasmModule* module = wasm_module_create();
    ASSERT(module != nullptr);

    WasmConfig const config = wasm_config_default();
    ASSERT(wasm_add_wasi_imports(module, &config));
    
    // Should have added multiple imports
    ASSERT(module->import_func_count > 0);
    
    // Check that proc_exit is imported
    WasmImport const* imp = module->imports;
    bool found_proc_exit = false;
    while (imp) {
        if (strcmp(imp->field_name, WASI_PROC_EXIT) == 0) {
            found_proc_exit = true;
            ASSERT_STR_EQ(WASI_MODULE_NAME, imp->module_name);
        }
        imp = imp->next;
    }
    ASSERT(found_proc_exit);
    
    wasm_module_destroy(module);
}

// ============================================================================
// Binary Emission Tests
// ============================================================================

static void assert_wasm_binary_header(const WasmCodeBuffer* output) {
    ASSERT(output->size >= 8);
    ASSERT(output->data[0] == 0x00);
    ASSERT(output->data[1] == 0x61);
    ASSERT(output->data[2] == 0x73);
    ASSERT(output->data[3] == 0x6D);
    ASSERT(output->data[4] == 0x01);
    ASSERT(output->data[5] == 0x00);
    ASSERT(output->data[6] == 0x00);
    ASSERT(output->data[7] == 0x00);
}

TEST(test_emit_binary_header) {
    WasmModule* module = wasm_module_create();
    ASSERT(module != nullptr);
    
    WasmCodeBuffer* output = wasm_code_buffer_create(256);
    ASSERT(output != nullptr);
    
    ASSERT(wasm_emit_binary(module, output));
    
    assert_wasm_binary_header(output);
    
    wasm_code_buffer_destroy(output);
    wasm_module_destroy(module);
}

TEST(test_emit_binary_with_type) {
    WasmModule* module = wasm_module_create();
    ASSERT(module != nullptr);
    
    // Add a type
    WasmValueType params[] = { WASM_TYPE_I32, WASM_TYPE_I32 };
    WasmValueType const result = WASM_TYPE_I32;
    wasm_module_add_type(module, params, 2, &result, 1);
    
    WasmCodeBuffer* output = wasm_code_buffer_create(256);
    ASSERT(output != nullptr);
    
    ASSERT(wasm_emit_binary(module, output));
    
    // Should have type section (section id 1)
    ASSERT(output->size > 8);
    ASSERT(output->data[8] == 0x01);  // Type section id
    
    wasm_code_buffer_destroy(output);
    wasm_module_destroy(module);
}

TEST(test_emit_binary_with_function) {
    WasmModule* module = wasm_module_create();
    ASSERT(module != nullptr);
    
    // Add type and function
    uint32_t const type_idx = wasm_module_add_type(module, nullptr, 0, nullptr, 0);
    WasmFunction* func = wasm_module_add_function(module, "test", type_idx);
    
    // Add simple code
    func->code = static_cast<decltype(func->code)>(malloc(1));
    func->code[0] = WASM_OP_END;
    func->code_size = 1;
    
    WasmCodeBuffer* output = wasm_code_buffer_create(256);
    ASSERT(output != nullptr);
    
    ASSERT(wasm_emit_binary(module, output));
    ASSERT(output->size > 8);
    
    wasm_code_buffer_destroy(output);
    wasm_module_destroy(module);
}

TEST(test_emit_binary_with_memory) {
    WasmModule* module = wasm_module_create();
    ASSERT(module != nullptr);
    
    wasm_module_add_memory(module, 1, 0, false);
    
    WasmCodeBuffer* output = wasm_code_buffer_create(256);
    ASSERT(output != nullptr);
    
    ASSERT(wasm_emit_binary(module, output));
    
    // Find memory section (section id 5)
    bool found = false;
    for (size_t i = 8; i < output->size && !found; i++) {
        if (output->data[i] == 0x05) {
            found = true;
        }
    }
    ASSERT(found);
    
    wasm_code_buffer_destroy(output);
    wasm_module_destroy(module);
}

// ============================================================================
// Text Emission Tests
// ============================================================================

TEST(test_emit_text_empty_module) {
    WasmModule* module = wasm_module_create();
    ASSERT(module != nullptr);
    
    char* text = nullptr;
    size_t text_size = 0;
    
    ASSERT(wasm_emit_text(module, &text, &text_size));
    ASSERT(text != nullptr);
    ASSERT(text_size > 0);
    
    // Should contain (module ...)
    ASSERT(strstr(text, "(module") != nullptr);
    ASSERT(text[text_size - 2] == ')');  // Ends with )
    
    free(text);
    wasm_module_destroy(module);
}

TEST(test_emit_text_with_type) {
    WasmModule* module = wasm_module_create();
    ASSERT(module != nullptr);
    
    WasmValueType params[] = { WASM_TYPE_I32 };
    WasmValueType const result = WASM_TYPE_I32;
    wasm_module_add_type(module, params, 1, &result, 1);
    
    char* text = nullptr;
    size_t text_size = 0;
    
    ASSERT(wasm_emit_text(module, &text, &text_size));
    ASSERT(text != nullptr);
    
    // Should contain type definition
    ASSERT(strstr(text, "(type") != nullptr);
    ASSERT(strstr(text, "param") != nullptr);
    ASSERT(strstr(text, "i32") != nullptr);
    ASSERT(strstr(text, "result") != nullptr);
    
    free(text);
    wasm_module_destroy(module);
}

TEST(test_emit_text_with_memory) {
    WasmModule* module = wasm_module_create();
    ASSERT(module != nullptr);
    
    wasm_module_add_memory(module, 16, 256, true);
    
    char* text = nullptr;
    size_t text_size = 0;
    
    ASSERT(wasm_emit_text(module, &text, &text_size));
    ASSERT(text != nullptr);
    
    // Should contain memory
    ASSERT(strstr(text, "(memory") != nullptr);
    ASSERT(strstr(text, "16") != nullptr);
    ASSERT(strstr(text, "256") != nullptr);
    
    free(text);
    wasm_module_destroy(module);
}

TEST(test_emit_text_with_export) {
    WasmModule* module = wasm_module_create();
    ASSERT(module != nullptr);

    uint32_t const type_idx = wasm_module_add_type(module, nullptr, 0, nullptr, 0);
    WasmFunction const* func = wasm_module_add_function(module, "main", type_idx);
    wasm_module_add_export(module, "main", WASM_EXTERNAL_FUNC, func->func_index);
    
    char* text = nullptr;
    size_t text_size = 0;
    
    ASSERT(wasm_emit_text(module, &text, &text_size));
    ASSERT(text != nullptr);
    
    // Should contain export
    ASSERT(strstr(text, "(export") != nullptr);
    ASSERT(strstr(text, "\"main\"") != nullptr);
    ASSERT(strstr(text, "func") != nullptr);
    
    free(text);
    wasm_module_destroy(module);
}

// ============================================================================
// Integration Tests
// ============================================================================

TEST(test_complete_wasm_module) {
    // Build a complete simple WASM module
    WasmModule* module = wasm_module_create();
    ASSERT(module != nullptr);
    
    // Add memory
    wasm_module_add_memory(module, 1, 0, false);
    
    // Add global (stack pointer)
    wasm_module_add_global(module, WASM_TYPE_I32, true, 65536);
    
    // Add type for main: () -> i32
    WasmValueType const result = WASM_TYPE_I32;
    uint32_t const type_idx = wasm_module_add_type(module, nullptr, 0, &result, 1);

    // Add main function
    WasmFunction* main = wasm_module_add_function(module, "main", type_idx);
    ASSERT(main != nullptr);
    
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
    ASSERT(wasm_emit_binary(module, output));
    ASSERT(output->size > 0);
    
    // Emit text
    char* text = nullptr;
    size_t text_size = 0;
    ASSERT(wasm_emit_text(module, &text, &text_size));
    ASSERT(text != nullptr);
    ASSERT(strstr(text, "_start") != nullptr);
    
    printf("Generated WASM binary: %zu bytes\n", output->size);
    printf("Generated WAT:\n%s\n", text);
    
    free(text);
    wasm_code_buffer_destroy(output);
    wasm_module_destroy(module);
}

TEST(test_wasm_add_function) {
    WasmModule* module = wasm_module_create();
    ASSERT(module != nullptr);
    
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
    ASSERT(wasm_emit_text(module, &text, &text_size));
    ASSERT(strstr(text, "add") != nullptr);
    ASSERT(strstr(text, "param") != nullptr);
    ASSERT(strstr(text, "result") != nullptr);
    
    free(text);
    wasm_module_destroy(module);
}

// ============================================================================
// Type Translation Tests
// ============================================================================

TEST(test_type_from_ir) {
    // Test with nullptr type
    ASSERT(wasm_type_from_ir(nullptr) == WASM_TYPE_I32);
    
    // Create some IR types and test translation
    IRType const void_type = {.kind = IR_TYPE_VOID, .name = nullptr, .name_length = 0, .array = {}};
    ASSERT(wasm_type_from_ir(&void_type) == WASM_TYPE_VOID);

    IRType const i32_type = {.kind = IR_TYPE_I32, .name = nullptr, .name_length = 0, .array = {}};
    ASSERT(wasm_type_from_ir(&i32_type) == WASM_TYPE_I32);

    IRType const i64_type = {.kind = IR_TYPE_I64, .name = nullptr, .name_length = 0, .array = {}};
    ASSERT(wasm_type_from_ir(&i64_type) == WASM_TYPE_I64);

    IRType const f32_type = {.kind = IR_TYPE_F32, .name = nullptr, .name_length = 0, .array = {}};
    ASSERT(wasm_type_from_ir(&f32_type) == WASM_TYPE_F32);

    IRType const f64_type = {.kind = IR_TYPE_F64, .name = nullptr, .name_length = 0, .array = {}};
    ASSERT(wasm_type_from_ir(&f64_type) == WASM_TYPE_F64);

    IRType const ptr_type = {.kind = IR_TYPE_PTR, .name = nullptr, .name_length = 0, .array = {}};
    ASSERT(wasm_type_from_ir(&ptr_type) == WASM_TYPE_I32);  // Pointers are i32
}

// ============================================================================
// Main
// ============================================================================

static void run_wasm_code_buffer_tests(void) {
    // Code buffer tests
    RUN_TEST(test_code_buffer_create);
    RUN_TEST(test_code_buffer_emit_byte);
    RUN_TEST(test_code_buffer_emit_bytes);
    RUN_TEST(test_code_buffer_emit_leb128_u);
    RUN_TEST(test_code_buffer_emit_leb128_s);
    RUN_TEST(test_code_buffer_emit_string);
    RUN_TEST(test_code_buffer_grow);
}

static void run_wasm_module_tests(void) {
    // Utility tests
    RUN_TEST(test_leb128_size);
    RUN_TEST(test_type_names);
    RUN_TEST(test_opcode_names);
    
    // Module creation tests
    RUN_TEST(test_module_create);
    RUN_TEST(test_module_add_type);
    RUN_TEST(test_module_add_function);
    RUN_TEST(test_module_add_import);
    RUN_TEST(test_module_add_export);
    RUN_TEST(test_module_add_memory);
    RUN_TEST(test_module_add_global);
    RUN_TEST(test_module_add_data);
}

static void run_wasm_backend_tests(void) {
    // Backend tests
    RUN_TEST(test_backend_create);
    RUN_TEST(test_backend_create_with_config);
    RUN_TEST(test_default_config);
    
    // WASI tests
    RUN_TEST(test_wasi_imports);
}

static void run_wasm_emission_tests(void) {
    // Binary emission tests
    RUN_TEST(test_emit_binary_header);
    RUN_TEST(test_emit_binary_with_type);
    RUN_TEST(test_emit_binary_with_function);
    RUN_TEST(test_emit_binary_with_memory);
}

static void run_wasm_text_and_integration_tests(void) {
    // Text emission tests
    RUN_TEST(test_emit_text_empty_module);
    RUN_TEST(test_emit_text_with_type);
    RUN_TEST(test_emit_text_with_memory);
    RUN_TEST(test_emit_text_with_export);
    
    // Integration tests
    RUN_TEST(test_complete_wasm_module);
    RUN_TEST(test_wasm_add_function);
    
    // Type translation tests
    RUN_TEST(test_type_from_ir);
}

int main(void) {
    printf("WASM Backend Tests\n");
    printf("==================\n\n");
    run_wasm_code_buffer_tests();
    run_wasm_module_tests();
    run_wasm_backend_tests();
    run_wasm_emission_tests();
    run_wasm_text_and_integration_tests();
    
    printf("\n==================\n");
    printf("Tests: %d passed, %d failed, %d total\n", 
           test_stats.passed, test_stats.failed, test_stats.total);
    
    return TEST_REPORT();
}
