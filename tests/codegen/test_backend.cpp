/**
 * VJ Language Backend Tests
 * 
 * Tests for backend interface, registry, and compilation
 */

#include <cstdint>
#include <cstdio>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <utility>
#include "vj/regalloc.hpp"

/* open_memstream is POSIX-only; Windows test bodies use tmpfile() directly. */

#include "vj/ir.hpp"
#include "vj/backend.hpp"
#include "vj/backend_view.hpp"


// ============================================================================
// Test Counters
// ============================================================================

static int tests_run = 0;
static int tests_passed = 0;

#define TEST(name) \
    static void test_##name(void); \
    static void run_test_##name(void) { \
        printf("  Testing %s... ", #name); \
        test_##name(); \
        tests_passed++; \
        printf("PASSED\n"); \
    } \
    static void test_##name(void)

#define RUN_TEST(name) do { tests_run++; run_test_##name(); } while(0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("FAILED\n    Assertion failed: %s\n    at %s:%d\n", \
               #cond, __FILE__, __LINE__); \
        std::abort(); \
    } \
} while(0)

TEST(raii_backend_ownership) {
    vj::BackendGuard backend(backend_create(TARGET_ARCH_VJ_REG_VM));
    ASSERT(backend.raw() != nullptr);
    vj::BackendView view(backend.raw());
    ASSERT(view && view.name() == "bytecode");
    ASSERT(view.compile_module(nullptr, nullptr) == BACKEND_ERR_INVALID_INPUT);
    ASSERT(view.compile_function(nullptr, nullptr) == BACKEND_ERR_INVALID_INPUT);

    vj::BackendGuard moved(std::move(backend));
    ASSERT(backend.raw() == nullptr && moved.raw() != nullptr);
}

#define ASSERT_EQ(a, b) ASSERT((a) == (b))
#define ASSERT_NE(a, b) ASSERT((a) != (b))
#define ASSERT_STR_EQ(a, b) ASSERT(strcmp((a), (b)) == 0)
#define ASSERT_NULL(a) ASSERT((a) == nullptr)
#define ASSERT_NOT_NULL(a) ASSERT((a) != nullptr)

// ============================================================================
// Test Helpers
// ============================================================================

static IRModule* create_test_module(void) {
    return ir_module_create("test_module");
}

static IRFunction* create_test_function(IRModule* module, const char* name) {
    IRType* ret_type = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(ret_type, nullptr, 0);
    IRFunction* func = ir_function_create(module, name, func_type);
    func->is_declaration = false;
    return func;
}

static IRBasicBlock* create_test_block(IRFunction* func, const char* name) {
    return ir_block_create(func, name);
}

// ============================================================================
// Code Buffer Tests
// ============================================================================

TEST(code_buffer_create) {
    CodeBuffer* buf = code_buffer_create(64);
    ASSERT_NOT_NULL(buf);
    ASSERT_NOT_NULL(buf->data);
    ASSERT_EQ(buf->size, 0);
    ASSERT(buf->capacity >= 64);
    code_buffer_destroy(buf);
}

TEST(code_buffer_emit8) {
    CodeBuffer* buf = code_buffer_create(64);
    
    ASSERT(code_buffer_emit8(buf, 0x42));
    ASSERT_EQ(buf->size, 1);
    ASSERT_EQ(buf->data[0], 0x42);
    
    ASSERT(code_buffer_emit8(buf, 0xFF));
    ASSERT_EQ(buf->size, 2);
    ASSERT_EQ(buf->data[1], 0xFF);
    
    code_buffer_destroy(buf);
}

TEST(code_buffer_emit16) {
    CodeBuffer* buf = code_buffer_create(64);
    
    ASSERT(code_buffer_emit16(buf, 0x1234));
    ASSERT_EQ(buf->size, 2);
    ASSERT_EQ(buf->data[0], 0x34);  // Little-endian
    ASSERT_EQ(buf->data[1], 0x12);
    
    code_buffer_destroy(buf);
}

TEST(code_buffer_emit32) {
    CodeBuffer* buf = code_buffer_create(64);
    
    ASSERT(code_buffer_emit32(buf, 0x12345678));
    ASSERT_EQ(buf->size, 4);
    ASSERT_EQ(buf->data[0], 0x78);  // Little-endian
    ASSERT_EQ(buf->data[1], 0x56);
    ASSERT_EQ(buf->data[2], 0x34);
    ASSERT_EQ(buf->data[3], 0x12);
    
    code_buffer_destroy(buf);
}

TEST(code_buffer_emit64) {
    CodeBuffer* buf = code_buffer_create(64);
    
    ASSERT(code_buffer_emit64(buf, 0x123456789ABCDEF0ULL));
    ASSERT_EQ(buf->size, 8);
    ASSERT_EQ(buf->data[0], 0xF0);  // Little-endian
    ASSERT_EQ(buf->data[7], 0x12);
    
    code_buffer_destroy(buf);
}

TEST(code_buffer_append) {
    CodeBuffer* buf = code_buffer_create(64);
    
    const char* data = "Hello";
    ASSERT(code_buffer_append(buf, data, 5));
    ASSERT_EQ(buf->size, 5);
    ASSERT(memcmp(buf->data, "Hello", 5) == 0);
    
    code_buffer_destroy(buf);
}

TEST(code_buffer_position) {
    CodeBuffer* buf = code_buffer_create(64);
    
    ASSERT_EQ(code_buffer_position(buf), 0);
    
    code_buffer_emit32(buf, 0);
    ASSERT_EQ(code_buffer_position(buf), 4);
    
    code_buffer_emit64(buf, 0);
    ASSERT_EQ(code_buffer_position(buf), 12);
    
    code_buffer_destroy(buf);
}

TEST(code_buffer_patch32) {
    CodeBuffer* buf = code_buffer_create(64);
    
    code_buffer_emit32(buf, 0x00000000);
    code_buffer_emit32(buf, 0xFFFFFFFF);
    
    ASSERT(code_buffer_patch32(buf, 0, 0x12345678));
    ASSERT_EQ(buf->data[0], 0x78);
    ASSERT_EQ(buf->data[3], 0x12);
    
    // Second value unchanged
    ASSERT_EQ(buf->data[4], 0xFF);
    
    code_buffer_destroy(buf);
}

TEST(code_buffer_align) {
    CodeBuffer* buf = code_buffer_create(64);
    
    code_buffer_emit8(buf, 0x42);  // 1 byte
    ASSERT_EQ(buf->size, 1);
    
    ASSERT(code_buffer_align(buf, 4));  // Align to 4
    ASSERT_EQ(buf->size, 4);
    
    ASSERT(code_buffer_align(buf, 8));  // Align to 8
    ASSERT_EQ(buf->size, 8);
    
    code_buffer_destroy(buf);
}

TEST(code_buffer_grow) {
    CodeBuffer* buf = code_buffer_create(16);
    
    // Fill with more than initial capacity
    for (int i = 0; i < 100; i++) {
        ASSERT(code_buffer_emit8(buf, (uint8_t)i));
    }
    
    ASSERT_EQ(buf->size, 100);
    ASSERT(buf->capacity >= 100);
    
    // Verify data integrity
    for (int i = 0; i < 100; i++) {
        ASSERT_EQ(buf->data[i], (uint8_t)i);
    }
    
    code_buffer_destroy(buf);
}

// ============================================================================
// Backend Output Tests
// ============================================================================

TEST(backend_output_create) {
    BackendOutput* output = backend_output_create(BACKEND_OUTPUT_BYTECODE);
    ASSERT_NOT_NULL(output);
    ASSERT_EQ(output->format, BACKEND_OUTPUT_BYTECODE);
    ASSERT_NOT_NULL(output->code);
    ASSERT_EQ(output->symbol_count, 0);
    ASSERT_EQ(output->reloc_count, 0);
    backend_output_destroy(output);
}

TEST(backend_output_add_symbol) {
    BackendOutput* output = backend_output_create(BACKEND_OUTPUT_BYTECODE);

    BackendSymbol const sym = {
        .name = "test_func", .offset = 100, .size = 50, .section = 0,
        .is_global = true, .is_function = true};

    ASSERT(backend_output_add_symbol(output, &sym));
    ASSERT_EQ(output->symbol_count, 1);
    ASSERT_STR_EQ(output->symbols[0].name, "test_func");
    ASSERT_EQ(output->symbols[0].offset, 100);
    
    backend_output_destroy(output);
}

TEST(backend_output_add_reloc) {
    BackendOutput* output = backend_output_create(BACKEND_OUTPUT_BYTECODE);

    BackendReloc const reloc = {.offset = 16, .symbol_index = 0, .type = 1, .addend = 0};

    ASSERT(backend_output_add_reloc(output, &reloc));
    ASSERT_EQ(output->reloc_count, 1);
    ASSERT_EQ(output->relocs[0].offset, 16);
    
    backend_output_destroy(output);
}

// ============================================================================
// Backend Options Tests
// ============================================================================

TEST(backend_options_default) {
    BackendOptions const opts = backend_options_default();

    ASSERT_EQ(opts.opt_level, BACKEND_OPT_STANDARD);
    ASSERT(opts.emit_debug_info == true);
    ASSERT(opts.emit_profiling == false);
    ASSERT(opts.position_independent == false);
    ASSERT_EQ(opts.stack_alignment, 16);
}

// ============================================================================
// Backend Context Tests
// ============================================================================

TEST(backend_context_create) {
    Backend* backend = backend_bytecode_create();
    TargetMachine* target = target_machine_create(TARGET_ARCH_VJ_REG_VM);
    
    BackendContext* ctx = backend_context_create(backend, target);
    ASSERT_NOT_NULL(ctx);
    ASSERT_EQ(ctx->backend, backend);
    ASSERT_EQ(ctx->target, target);
    ASSERT_EQ(ctx->last_error, BACKEND_OK);
    
    backend_context_destroy(ctx);
    target_machine_destroy(target);
    backend_destroy(backend);
}

TEST(backend_context_gen_label) {
    Backend* backend = backend_bytecode_create();
    TargetMachine* target = target_machine_create(TARGET_ARCH_VJ_REG_VM);
    BackendContext* ctx = backend_context_create(backend, target);

    uint32_t const label1 = backend_context_gen_label(ctx);
    uint32_t const label2 = backend_context_gen_label(ctx);
    uint32_t const label3 = backend_context_gen_label(ctx);

    ASSERT_EQ(label1, 1);
    ASSERT_EQ(label2, 2);
    ASSERT_EQ(label3, 3);
    
    backend_context_destroy(ctx);
    target_machine_destroy(target);
    backend_destroy(backend);
}

TEST(backend_context_error) {
    Backend* backend = backend_bytecode_create();
    TargetMachine* target = target_machine_create(TARGET_ARCH_VJ_REG_VM);
    BackendContext* ctx = backend_context_create(backend, target);
    
    backend_context_set_error(ctx, BACKEND_ERR_CODEGEN_FAILED, "test error %d", 42);
    ASSERT_EQ(ctx->last_error, BACKEND_ERR_CODEGEN_FAILED);
    ASSERT(strstr(backend_context_error_message(ctx), "test error 42") != nullptr);
    
    backend_context_clear_error(ctx);
    ASSERT_EQ(ctx->last_error, BACKEND_OK);
    
    backend_context_destroy(ctx);
    target_machine_destroy(target);
    backend_destroy(backend);
}

// ============================================================================
// Backend Creation Tests
// ============================================================================

TEST(backend_bytecode_create) {
    Backend* backend = backend_bytecode_create();
    ASSERT_NOT_NULL(backend);
    ASSERT_STR_EQ(backend->name, "bytecode");
    ASSERT_EQ(backend->target_arch, TARGET_ARCH_VJ_REG_VM);
    ASSERT(backend->capabilities & BACKEND_CAP_AOT);
    ASSERT(backend->format_count >= 1);
    backend_destroy(backend);
}

TEST(backend_x86_64_create) {
    Backend* backend = backend_x86_64_create();
    ASSERT_NOT_NULL(backend);
    ASSERT_STR_EQ(backend->name, "x86_64");
    ASSERT_EQ(backend->target_arch, TARGET_ARCH_X86_64);
    ASSERT(!(backend->capabilities & BACKEND_CAP_JIT));
    ASSERT(backend->capabilities & BACKEND_CAP_SIMD);
    backend_destroy(backend);
}

TEST(backend_arm64_create) {
    Backend* backend = backend_arm64_create();
    ASSERT_NOT_NULL(backend);
    ASSERT_STR_EQ(backend->name, "arm64");
    ASSERT_EQ(backend->target_arch, TARGET_ARCH_ARM64);
    ASSERT(backend->capabilities & BACKEND_CAP_SIMD);
    backend_destroy(backend);
}

TEST(backend_riscv64_create) {
    Backend* backend = backend_riscv64_create();
    ASSERT_NOT_NULL(backend);
    ASSERT_STR_EQ(backend->name, "riscv64");
    ASSERT_EQ(backend->target_arch, TARGET_ARCH_RISCV64);
    backend_destroy(backend);
}

TEST(backend_c_create) {
    Backend* backend = backend_c_create();
    ASSERT_NOT_NULL(backend);
    ASSERT_STR_EQ(backend->name, "c");
    ASSERT(backend_supports_format(backend, BACKEND_OUTPUT_C));
    backend_destroy(backend);
}

TEST(backend_create_by_arch) {
    Backend* b1 = backend_create(TARGET_ARCH_VJ_REG_VM);
    ASSERT_NOT_NULL(b1);
    ASSERT_STR_EQ(b1->name, "bytecode");
    backend_destroy(b1);
    
    Backend* b2 = backend_create(TARGET_ARCH_X86_64);
    ASSERT_NOT_NULL(b2);
    ASSERT_STR_EQ(b2->name, "x86_64");
    backend_destroy(b2);
}

// ============================================================================
// Backend Properties Tests
// ============================================================================

TEST(backend_name) {
    Backend* backend = backend_bytecode_create();
    ASSERT_STR_EQ(backend_name(backend), "bytecode");
    ASSERT_STR_EQ(backend_name(nullptr), "unknown");
    backend_destroy(backend);
}

TEST(backend_supports_format) {
    Backend* backend = backend_bytecode_create();
    ASSERT(backend_supports_format(backend, BACKEND_OUTPUT_BYTECODE));
    ASSERT(!backend_supports_format(backend, BACKEND_OUTPUT_NATIVE_OBJ));
    backend_destroy(backend);
    
    Backend* native = backend_x86_64_create();
    ASSERT(backend_supports_format(native, BACKEND_OUTPUT_NATIVE_OBJ));
    ASSERT(backend_supports_format(native, BACKEND_OUTPUT_NATIVE_ASM));
    backend_destroy(native);
}

TEST(backend_has_capability) {
    Backend* backend = backend_bytecode_create();
    ASSERT(backend_has_capability(backend, BACKEND_CAP_AOT));
    ASSERT(backend_has_capability(backend, BACKEND_CAP_GC));
    ASSERT(!backend_has_capability(backend, BACKEND_CAP_JIT));
    backend_destroy(backend);
}

// ============================================================================
// Backend Registry Tests
// ============================================================================

TEST(backend_registry_init_shutdown) {
    backend_registry_init();
    
    // Should have built-in backends
    size_t const count = backend_registry_list(nullptr, 0);
    ASSERT(count >= 4);  // bytecode, x86_64, arm64, riscv64, c
    
    backend_registry_shutdown();
}

TEST(backend_registry_find) {
    backend_registry_init();
    
    Backend* bc = backend_registry_find("bytecode");
    ASSERT_NOT_NULL(bc);
    ASSERT_STR_EQ(bc->name, "bytecode");
    backend_destroy(bc);
    
    Backend* x86 = backend_registry_find("x86_64");
    ASSERT_NOT_NULL(x86);
    ASSERT_STR_EQ(x86->name, "x86_64");
    backend_destroy(x86);

    Backend const* unknown = backend_registry_find("nonexistent");
    ASSERT_NULL(unknown);
    
    backend_registry_shutdown();
}

TEST(backend_registry_find_for_arch) {
    backend_registry_init();
    
    Backend* bc = backend_registry_find_for_arch(TARGET_ARCH_VJ_REG_VM);
    ASSERT_NOT_NULL(bc);
    backend_destroy(bc);
    
    Backend* x86 = backend_registry_find_for_arch(TARGET_ARCH_X86_64);
    ASSERT_NOT_NULL(x86);
    backend_destroy(x86);
    
    backend_registry_shutdown();
}

TEST(backend_registry_list) {
    backend_registry_init();
    
    BackendRegistryEntry entries[10];
    size_t const count = backend_registry_list(entries, 10);

    ASSERT(count >= 4);
    
    // Check that bytecode is in the list
    bool found_bytecode = false;
    for (size_t i = 0; i < count; i++) {
        if (strcmp(entries[i].name, "bytecode") == 0) {
            found_bytecode = true;
            break;
        }
    }
    ASSERT(found_bytecode);
    
    backend_registry_shutdown();
}

TEST(backend_registry_get_default) {
    backend_registry_init();
    
    Backend* def = backend_registry_get_default();
    ASSERT_NOT_NULL(def);
    ASSERT_STR_EQ(def->name, "bytecode");
    
    backend_destroy(def);
    backend_registry_shutdown();
}

TEST(backend_registry_register_unregister) {
    backend_registry_init();
    
    // Register custom backend
    bool const registered = backend_registry_register("custom_test", TARGET_ARCH_GENERIC,
                                                      backend_c_create,  // Use c backend as factory
                                                      "Custom test backend");
    ASSERT(registered);
    
    // Find it
    Backend* custom = backend_registry_find("custom_test");
    ASSERT_NOT_NULL(custom);
    backend_destroy(custom);
    
    // Unregister
    bool const unregistered = backend_registry_unregister("custom_test");
    ASSERT(unregistered);
    
    // Should not find anymore
    custom = backend_registry_find("custom_test");
    ASSERT_NULL(custom);
    
    backend_registry_shutdown();
}

// ============================================================================
// Backend Compilation Tests
// ============================================================================

TEST(backend_compile_empty_module) {
    Backend* backend = backend_bytecode_create();
    TargetMachine* target = target_machine_create(TARGET_ARCH_VJ_REG_VM);
    IRModule* module = create_test_module();
    
    BackendOutput* output = nullptr;
    BackendError const err = backend_compile(backend, module, target, nullptr, &output);

    ASSERT_EQ(err, BACKEND_OK);
    ASSERT_NOT_NULL(output);
    ASSERT_EQ(output->format, BACKEND_OUTPUT_BYTECODE);
    
    backend_output_destroy(output);
    ir_module_destroy(module);
    target_machine_destroy(target);
    backend_destroy(backend);
}

TEST(backend_compile_with_function) {
    Backend* backend = backend_bytecode_create();
    TargetMachine* target = target_machine_create(TARGET_ARCH_VJ_REG_VM);
    IRModule* module = create_test_module();
    
    IRFunction* func = create_test_function(module, "test_func");
    IRBasicBlock* block = create_test_block(func, "entry");
    func->entry_block = block;
    
    // Add return instruction
    IRInstruction* ret = ir_inst_create(IR_RET_VOID, nullptr);
    ir_block_append_inst(block, ret);
    
    BackendOutput* output = nullptr;
    BackendError const err = backend_compile(backend, module, target, nullptr, &output);

    ASSERT_EQ(err, BACKEND_OK);
    ASSERT_NOT_NULL(output);
    ASSERT_EQ(output->function_count, 1);
    
    backend_output_destroy(output);
    ir_module_destroy(module);
    target_machine_destroy(target);
    backend_destroy(backend);
}

TEST(backend_rejects_c_placeholder_paths) {
    Backend* backend = backend_c_create();
    TargetMachine* target = target_machine_create(TARGET_ARCH_GENERIC);
    IRModule* module = create_test_module();
    IRFunction const* func = create_test_function(module, "missing_blocks");
    ASSERT_NOT_NULL(func);

    BackendOutput* output = nullptr;
    BackendError const err = backend_compile(backend, module, target, nullptr, &output);

    ASSERT_EQ(err, BACKEND_ERR_NOT_IMPLEMENTED);
    ASSERT_NULL(output);

    ir_module_destroy(module);
    target_machine_destroy(target);
    backend_destroy(backend);
}

TEST(backend_compile_with_options) {
    Backend* backend = backend_bytecode_create();
    TargetMachine* target = target_machine_create(TARGET_ARCH_VJ_REG_VM);
    IRModule* module = create_test_module();
    
    BackendOptions opts = backend_options_default();
    opts.opt_level = BACKEND_OPT_AGGRESSIVE;
    opts.emit_debug_info = false;
    
    BackendOutput* output = nullptr;
    BackendError const err = backend_compile(backend, module, target, &opts, &output);

    ASSERT_EQ(err, BACKEND_OK);
    ASSERT_NOT_NULL(output);
    
    backend_output_destroy(output);
    ir_module_destroy(module);
    target_machine_destroy(target);
    backend_destroy(backend);
}

// ============================================================================
// Utility Function Tests
// ============================================================================

TEST(backend_format_name) {
    ASSERT_STR_EQ(backend_format_name(BACKEND_OUTPUT_BYTECODE), "bytecode");
    ASSERT_STR_EQ(backend_format_name(BACKEND_OUTPUT_NATIVE_OBJ), "object");
    ASSERT_STR_EQ(backend_format_name(BACKEND_OUTPUT_NATIVE_ASM), "assembly");
    ASSERT_STR_EQ(backend_format_name(BACKEND_OUTPUT_C), "c-source");
}

TEST(backend_error_name) {
    ASSERT_STR_EQ(backend_error_name(BACKEND_OK), "OK");
    ASSERT_STR_EQ(backend_error_name(BACKEND_ERR_INVALID_INPUT), "invalid input");
    ASSERT_STR_EQ(backend_error_name(BACKEND_ERR_OUT_OF_MEMORY), "out of memory");
}

TEST(backend_opt_level_name) {
    ASSERT(strstr(backend_opt_level_name(BACKEND_OPT_NONE), "O0") != nullptr);
    ASSERT(strstr(backend_opt_level_name(BACKEND_OPT_AGGRESSIVE), "O3") != nullptr);
    ASSERT(strstr(backend_opt_level_name(BACKEND_OPT_SIZE), "Os") != nullptr);
}

TEST(backend_print_info) {
    Backend* backend = backend_bytecode_create();

    // Just ensure it doesn't crash
    char* buffer = nullptr;
    size_t size = 0;
#ifdef _WIN32
    FILE* stream = tmpfile();
    backend_print_info(backend, stream);
    long flen = ftell(stream);
    if (flen < 0) flen = 0;
    rewind(stream);
    buffer = (char*)malloc((size_t)flen + 1);
    size = (size_t)fread(buffer, 1, (size_t)flen, stream);
    buffer[size] = '\0';
    fclose(stream);
#else
    FILE* stream = open_memstream(&buffer, &size);
    backend_print_info(backend, stream);
    fclose(stream);
#endif

    ASSERT_NOT_NULL(buffer);
    ASSERT(strlen(buffer) > 0);
    ASSERT(strstr(buffer, "bytecode") != nullptr);

    free(buffer);
    backend_destroy(backend);
}

TEST(backend_print_stats) {
    BackendOutput* output = backend_output_create(BACKEND_OUTPUT_BYTECODE);
    output->function_count = 5;
    output->instruction_count = 100;
    output->compile_time_ms = 10.5;

    char* buffer = nullptr;
    size_t size = 0;
#ifdef _WIN32
    FILE* stream = tmpfile();
    backend_print_stats(output, stream);
    long flen = ftell(stream);
    if (flen < 0) flen = 0;
    rewind(stream);
    buffer = (char*)malloc((size_t)flen + 1);
    size = (size_t)fread(buffer, 1, (size_t)flen, stream);
    buffer[size] = '\0';
    fclose(stream);
#else
    FILE* stream = open_memstream(&buffer, &size);
    backend_print_stats(output, stream);
    fclose(stream);
#endif

    ASSERT_NOT_NULL(buffer);
    ASSERT(strstr(buffer, "Functions:") != nullptr);
    ASSERT(strstr(buffer, "5") != nullptr);

    free(buffer);
    backend_output_destroy(output);
}

// ============================================================================
// Integration Tests
// ============================================================================

TEST(integration_bytecode_pipeline) {
    // Full pipeline test
    backend_registry_init();
    
    // 1. Get backend
    Backend* backend = backend_registry_get_default();
    ASSERT_NOT_NULL(backend);
    
    // 2. Create target
    TargetMachine* target = target_machine_create(TARGET_ARCH_VJ_REG_VM);
    ASSERT_NOT_NULL(target);
    
    // 3. Create IR
    IRModule* module = create_test_module();
    IRFunction* func = create_test_function(module, "main");
    IRBasicBlock* block = create_test_block(func, "entry");
    func->entry_block = block;
    
    IRInstruction* ret = ir_inst_create(IR_RET_VOID, nullptr);
    ir_block_append_inst(block, ret);
    
    // 4. Compile
    BackendOutput* output = nullptr;
    BackendError const err = backend_compile(backend, module, target, nullptr, &output);
    ASSERT_EQ(err, BACKEND_OK);
    ASSERT_NOT_NULL(output);
    
    // 5. Verify output
    ASSERT_EQ(output->format, BACKEND_OUTPUT_BYTECODE);
    ASSERT_EQ(output->function_count, 1);
    
    // Cleanup
    backend_output_destroy(output);
    ir_module_destroy(module);
    target_machine_destroy(target);
    backend_destroy(backend);
    backend_registry_shutdown();
}

TEST(integration_multiple_backends) {
    // Test creating and using multiple backends
    Backend* bc = backend_bytecode_create();
    Backend* x86 = backend_x86_64_create();
    Backend* arm = backend_arm64_create();
    
    ASSERT_NOT_NULL(bc);
    ASSERT_NOT_NULL(x86);
    ASSERT_NOT_NULL(arm);
    
    // All have different names
    ASSERT(strcmp(bc->name, x86->name) != 0);
    ASSERT(strcmp(x86->name, arm->name) != 0);
    
    // All have different target architectures
    ASSERT(bc->target_arch != x86->target_arch);
    ASSERT(x86->target_arch != arm->target_arch);
    
    backend_destroy(bc);
    backend_destroy(x86);
    backend_destroy(arm);
}

// ============================================================================
// Main Test Runner
// ============================================================================

static void run_backend_code_buffer_tests(void) {
    printf("Code Buffer Tests:\n");
    RUN_TEST(code_buffer_create);
    RUN_TEST(code_buffer_emit8);
    RUN_TEST(code_buffer_emit16);
    RUN_TEST(code_buffer_emit32);
    RUN_TEST(code_buffer_emit64);
    RUN_TEST(code_buffer_append);
    RUN_TEST(code_buffer_position);
    RUN_TEST(code_buffer_patch32);
    RUN_TEST(code_buffer_align);
    RUN_TEST(code_buffer_grow);
    printf("\n");
}

static void run_backend_output_tests(void) {
    printf("Backend Output Tests:\n");
    RUN_TEST(backend_output_create);
    RUN_TEST(backend_output_add_symbol);
    RUN_TEST(backend_output_add_reloc);
    printf("\n");
}

static void run_backend_options_tests(void) {
    printf("Backend Options Tests:\n");
    RUN_TEST(backend_options_default);
    printf("\n");
}

static void run_backend_context_tests(void) {
    printf("Backend Context Tests:\n");
    RUN_TEST(backend_context_create);
    RUN_TEST(backend_context_gen_label);
    RUN_TEST(backend_context_error);
    printf("\n");
}

static void run_backend_creation_tests(void) {
    printf("Backend Creation Tests:\n");
    RUN_TEST(backend_bytecode_create);
    RUN_TEST(backend_x86_64_create);
    RUN_TEST(backend_arm64_create);
    RUN_TEST(backend_riscv64_create);
    RUN_TEST(backend_c_create);
    RUN_TEST(backend_create_by_arch);
    RUN_TEST(raii_backend_ownership);
    printf("\n");
}

static void run_backend_properties_tests(void) {
    printf("Backend Properties Tests:\n");
    RUN_TEST(backend_name);
    RUN_TEST(backend_supports_format);
    RUN_TEST(backend_has_capability);
    printf("\n");
}

static void run_backend_registry_tests(void) {
    printf("Backend Registry Tests:\n");
    RUN_TEST(backend_registry_init_shutdown);
    RUN_TEST(backend_registry_find);
    RUN_TEST(backend_registry_find_for_arch);
    RUN_TEST(backend_registry_list);
    RUN_TEST(backend_registry_get_default);
    RUN_TEST(backend_registry_register_unregister);
    printf("\n");
}

static void run_backend_compilation_tests(void) {
    printf("Backend Compilation Tests:\n");
    RUN_TEST(backend_compile_empty_module);
    RUN_TEST(backend_compile_with_function);
    RUN_TEST(backend_rejects_c_placeholder_paths);
    RUN_TEST(backend_compile_with_options);
    printf("\n");
}

static void run_backend_utility_tests(void) {
    printf("Utility Function Tests:\n");
    RUN_TEST(backend_format_name);
    RUN_TEST(backend_error_name);
    RUN_TEST(backend_opt_level_name);
    RUN_TEST(backend_print_info);
    RUN_TEST(backend_print_stats);
    printf("\n");
}

static void run_backend_integration_tests(void) {
    printf("Integration Tests:\n");
    RUN_TEST(integration_bytecode_pipeline);
    RUN_TEST(integration_multiple_backends);
    printf("\n");
}

int main(void) {
    printf("VJ Language Backend Tests\n");
    printf("==========================\n\n");
    run_backend_code_buffer_tests();
    run_backend_output_tests();
    run_backend_options_tests();
    run_backend_context_tests();
    run_backend_creation_tests();
    run_backend_properties_tests();
    run_backend_registry_tests();
    run_backend_compilation_tests();
    run_backend_utility_tests();
    run_backend_integration_tests();
    
    printf("==========================\n");
    printf("Tests passed: %d/%d\n", tests_passed, tests_run);
    
    return tests_passed == tests_run ? 0 : 1;
}
