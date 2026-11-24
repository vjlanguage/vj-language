#include <doctest/doctest.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <utility>
#include "vj/regalloc.hpp"
#include "vj/ir.hpp"
#include "vj/backend.hpp"
#include "vj/backend_view.hpp"

TEST_CASE("raii_backend_ownership") {
    vj::BackendGuard backend(backend_create(TARGET_ARCH_VJ_REG_VM));
    REQUIRE(static_cast<bool>(backend.raw() != nullptr));
    vj::BackendView view(backend.raw());
    REQUIRE(static_cast<bool>(view && view.name() == "bytecode"));
    REQUIRE(static_cast<bool>(view.compile_module(nullptr, nullptr) == BACKEND_ERR_INVALID_INPUT));
    REQUIRE(static_cast<bool>(view.compile_function(nullptr, nullptr) == BACKEND_ERR_INVALID_INPUT));

    vj::BackendGuard moved(std::move(backend));
    REQUIRE(static_cast<bool>(backend.raw() == nullptr && moved.raw() != nullptr));
}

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

TEST_CASE("code_buffer_create") {
    CodeBuffer* buf = code_buffer_create(64);
    REQUIRE((buf) != nullptr);
    REQUIRE((buf->data) != nullptr);
    REQUIRE((buf->size) == (0));
    REQUIRE(static_cast<bool>(buf->capacity >= 64));
    code_buffer_destroy(buf);
}

TEST_CASE("code_buffer_emit8") {
    CodeBuffer* buf = code_buffer_create(64);
    
    REQUIRE(static_cast<bool>(code_buffer_emit8(buf, 0x42)));
    REQUIRE((buf->size) == (1));
    REQUIRE((buf->data[0]) == (0x42));
    
    REQUIRE(static_cast<bool>(code_buffer_emit8(buf, 0xFF)));
    REQUIRE((buf->size) == (2));
    REQUIRE((buf->data[1]) == (0xFF));
    
    code_buffer_destroy(buf);
}

TEST_CASE("code_buffer_emit16") {
    CodeBuffer* buf = code_buffer_create(64);
    
    REQUIRE(static_cast<bool>(code_buffer_emit16(buf, 0x1234)));
    REQUIRE((buf->size) == (2));
    REQUIRE((buf->data[0]) == (0x34));  // Little-endian
    REQUIRE((buf->data[1]) == (0x12));
    
    code_buffer_destroy(buf);
}

TEST_CASE("code_buffer_emit32") {
    CodeBuffer* buf = code_buffer_create(64);
    
    REQUIRE(static_cast<bool>(code_buffer_emit32(buf, 0x12345678)));
    REQUIRE((buf->size) == (4));
    REQUIRE((buf->data[0]) == (0x78));  // Little-endian
    REQUIRE((buf->data[1]) == (0x56));
    REQUIRE((buf->data[2]) == (0x34));
    REQUIRE((buf->data[3]) == (0x12));
    
    code_buffer_destroy(buf);
}

TEST_CASE("code_buffer_emit64") {
    CodeBuffer* buf = code_buffer_create(64);
    
    REQUIRE(static_cast<bool>(code_buffer_emit64(buf, 0x123456789ABCDEF0ULL)));
    REQUIRE((buf->size) == (8));
    REQUIRE((buf->data[0]) == (0xF0));  // Little-endian
    REQUIRE((buf->data[7]) == (0x12));
    
    code_buffer_destroy(buf);
}

TEST_CASE("code_buffer_append") {
    CodeBuffer* buf = code_buffer_create(64);
    
    const char* data = "Hello";
    REQUIRE(static_cast<bool>(code_buffer_append(buf, data, 5)));
    REQUIRE((buf->size) == (5));
    REQUIRE(static_cast<bool>(memcmp(buf->data, "Hello", 5) == 0));
    
    code_buffer_destroy(buf);
}

TEST_CASE("code_buffer_position") {
    CodeBuffer* buf = code_buffer_create(64);
    
    REQUIRE((code_buffer_position(buf)) == (0));
    
    code_buffer_emit32(buf, 0);
    REQUIRE((code_buffer_position(buf)) == (4));
    
    code_buffer_emit64(buf, 0);
    REQUIRE((code_buffer_position(buf)) == (12));
    
    code_buffer_destroy(buf);
}

TEST_CASE("code_buffer_patch32") {
    CodeBuffer* buf = code_buffer_create(64);
    
    code_buffer_emit32(buf, 0x00000000);
    code_buffer_emit32(buf, 0xFFFFFFFF);
    
    REQUIRE(static_cast<bool>(code_buffer_patch32(buf, 0, 0x12345678)));
    REQUIRE((buf->data[0]) == (0x78));
    REQUIRE((buf->data[3]) == (0x12));
    
    // Second value unchanged
    REQUIRE((buf->data[4]) == (0xFF));
    
    code_buffer_destroy(buf);
}

TEST_CASE("code_buffer_align") {
    CodeBuffer* buf = code_buffer_create(64);
    
    code_buffer_emit8(buf, 0x42);  // 1 byte
    REQUIRE((buf->size) == (1));
    
    REQUIRE(static_cast<bool>(code_buffer_align(buf, 4)));  // Align to 4
    REQUIRE((buf->size) == (4));
    
    REQUIRE(static_cast<bool>(code_buffer_align(buf, 8)));  // Align to 8
    REQUIRE((buf->size) == (8));
    
    code_buffer_destroy(buf);
}

TEST_CASE("code_buffer_grow") {
    CodeBuffer* buf = code_buffer_create(16);
    
    // Fill with more than initial capacity
    for (int i = 0; i < 100; i++) {
        REQUIRE(static_cast<bool>(code_buffer_emit8(buf, (uint8_t)i)));
    }
    
    REQUIRE((buf->size) == (100));
    REQUIRE(static_cast<bool>(buf->capacity >= 100));
    
    // Verify data integrity
    for (int i = 0; i < 100; i++) {
        REQUIRE((buf->data[i]) == ((uint8_t)i));
    }
    
    code_buffer_destroy(buf);
}

// ============================================================================
// Backend Output Tests
// ============================================================================

TEST_CASE("backend_output_create") {
    BackendOutput* output = backend_output_create(BACKEND_OUTPUT_BYTECODE);
    REQUIRE((output) != nullptr);
    REQUIRE((output->format) == (BACKEND_OUTPUT_BYTECODE));
    REQUIRE((output->code) != nullptr);
    REQUIRE((output->symbol_count) == (0));
    REQUIRE((output->reloc_count) == (0));
    backend_output_destroy(output);
}

TEST_CASE("backend_output_add_symbol") {
    BackendOutput* output = backend_output_create(BACKEND_OUTPUT_BYTECODE);

    BackendSymbol const sym = {
        .name = "test_func", .offset = 100, .size = 50, .section = 0,
        .is_global = true, .is_function = true};

    REQUIRE(static_cast<bool>(backend_output_add_symbol(output, &sym)));
    REQUIRE((output->symbol_count) == (1));
    REQUIRE(std::strcmp((output->symbols[0].name), ("test_func")) == 0);
    REQUIRE((output->symbols[0].offset) == (100));
    
    backend_output_destroy(output);
}

TEST_CASE("backend_output_add_reloc") {
    BackendOutput* output = backend_output_create(BACKEND_OUTPUT_BYTECODE);

    BackendReloc const reloc = {.offset = 16, .symbol_index = 0, .type = 1, .addend = 0};

    REQUIRE(static_cast<bool>(backend_output_add_reloc(output, &reloc)));
    REQUIRE((output->reloc_count) == (1));
    REQUIRE((output->relocs[0].offset) == (16));
    
    backend_output_destroy(output);
}

// ============================================================================
// Backend Options Tests
// ============================================================================

TEST_CASE("backend_options_default") {
    BackendOptions const opts = backend_options_default();

    REQUIRE((opts.opt_level) == (BACKEND_OPT_STANDARD));
    REQUIRE(static_cast<bool>(opts.emit_debug_info == true));
    REQUIRE(static_cast<bool>(opts.emit_profiling == false));
    REQUIRE(static_cast<bool>(opts.position_independent == false));
    REQUIRE((opts.stack_alignment) == (16));
}

// ============================================================================
// Backend Context Tests
// ============================================================================

TEST_CASE("backend_context_create") {
    Backend* backend = backend_bytecode_create();
    TargetMachine* target = target_machine_create(TARGET_ARCH_VJ_REG_VM);
    
    BackendContext* ctx = backend_context_create(backend, target);
    REQUIRE((ctx) != nullptr);
    REQUIRE((ctx->backend) == (backend));
    REQUIRE((ctx->target) == (target));
    REQUIRE((ctx->last_error) == (BACKEND_OK));
    
    backend_context_destroy(ctx);
    target_machine_destroy(target);
    backend_destroy(backend);
}

TEST_CASE("backend_context_gen_label") {
    Backend* backend = backend_bytecode_create();
    TargetMachine* target = target_machine_create(TARGET_ARCH_VJ_REG_VM);
    BackendContext* ctx = backend_context_create(backend, target);

    uint32_t const label1 = backend_context_gen_label(ctx);
    uint32_t const label2 = backend_context_gen_label(ctx);
    uint32_t const label3 = backend_context_gen_label(ctx);

    REQUIRE((label1) == (1));
    REQUIRE((label2) == (2));
    REQUIRE((label3) == (3));
    
    backend_context_destroy(ctx);
    target_machine_destroy(target);
    backend_destroy(backend);
}

TEST_CASE("backend_context_error") {
    Backend* backend = backend_bytecode_create();
    TargetMachine* target = target_machine_create(TARGET_ARCH_VJ_REG_VM);
    BackendContext* ctx = backend_context_create(backend, target);
    
    backend_context_set_error(ctx, BACKEND_ERR_CODEGEN_FAILED, "test error %d", 42);
    REQUIRE((ctx->last_error) == (BACKEND_ERR_CODEGEN_FAILED));
    REQUIRE(static_cast<bool>(strstr(backend_context_error_message(ctx), "test error 42") != nullptr));
    
    backend_context_clear_error(ctx);
    REQUIRE((ctx->last_error) == (BACKEND_OK));
    
    backend_context_destroy(ctx);
    target_machine_destroy(target);
    backend_destroy(backend);
}

// ============================================================================
// Backend Creation Tests
// ============================================================================

TEST_CASE("backend_bytecode_create") {
    Backend* backend = backend_bytecode_create();
    REQUIRE((backend) != nullptr);
    REQUIRE(std::strcmp((backend->name), ("bytecode")) == 0);
    REQUIRE((backend->target_arch) == (TARGET_ARCH_VJ_REG_VM));
    REQUIRE(static_cast<bool>(backend->capabilities & BACKEND_CAP_AOT));
    REQUIRE(static_cast<bool>(backend->format_count >= 1));
    backend_destroy(backend);
}

TEST_CASE("backend_x86_64_create") {
    Backend* backend = backend_x86_64_create();
    REQUIRE((backend) != nullptr);
    REQUIRE(std::strcmp((backend->name), ("x86_64")) == 0);
    REQUIRE((backend->target_arch) == (TARGET_ARCH_X86_64));
    REQUIRE(static_cast<bool>(!(backend->capabilities & BACKEND_CAP_JIT)));
    REQUIRE(static_cast<bool>(backend->capabilities & BACKEND_CAP_SIMD));
    backend_destroy(backend);
}

TEST_CASE("backend_arm64_create") {
    Backend* backend = backend_arm64_create();
    REQUIRE((backend) != nullptr);
    REQUIRE(std::strcmp((backend->name), ("arm64")) == 0);
    REQUIRE((backend->target_arch) == (TARGET_ARCH_ARM64));
    REQUIRE(static_cast<bool>(backend->capabilities & BACKEND_CAP_SIMD));
    backend_destroy(backend);
}

TEST_CASE("backend_riscv64_create") {
    Backend* backend = backend_riscv64_create();
    REQUIRE((backend) != nullptr);
    REQUIRE(std::strcmp((backend->name), ("riscv64")) == 0);
    REQUIRE((backend->target_arch) == (TARGET_ARCH_RISCV64));
    backend_destroy(backend);
}

TEST_CASE("backend_c_create") {
    Backend* backend = backend_c_create();
    REQUIRE((backend) != nullptr);
    REQUIRE(std::strcmp((backend->name), ("c")) == 0);
    REQUIRE(static_cast<bool>(backend_supports_format(backend, BACKEND_OUTPUT_C)));
    backend_destroy(backend);
}

TEST_CASE("backend_create_by_arch") {
    Backend* b1 = backend_create(TARGET_ARCH_VJ_REG_VM);
    REQUIRE((b1) != nullptr);
    REQUIRE(std::strcmp((b1->name), ("bytecode")) == 0);
    backend_destroy(b1);
    
    Backend* b2 = backend_create(TARGET_ARCH_X86_64);
    REQUIRE((b2) != nullptr);
    REQUIRE(std::strcmp((b2->name), ("x86_64")) == 0);
    backend_destroy(b2);
}

// ============================================================================
// Backend Properties Tests
// ============================================================================

TEST_CASE("backend_name") {
    Backend* backend = backend_bytecode_create();
    REQUIRE(std::strcmp((backend_name(backend)), ("bytecode")) == 0);
    REQUIRE(std::strcmp((backend_name(nullptr)), ("unknown")) == 0);
    backend_destroy(backend);
}

TEST_CASE("backend_supports_format") {
    Backend* backend = backend_bytecode_create();
    REQUIRE(static_cast<bool>(backend_supports_format(backend, BACKEND_OUTPUT_BYTECODE)));
    REQUIRE(static_cast<bool>(!backend_supports_format(backend, BACKEND_OUTPUT_NATIVE_OBJ)));
    backend_destroy(backend);
    
    Backend* native = backend_x86_64_create();
    REQUIRE(static_cast<bool>(backend_supports_format(native, BACKEND_OUTPUT_NATIVE_OBJ)));
    REQUIRE(static_cast<bool>(backend_supports_format(native, BACKEND_OUTPUT_NATIVE_ASM)));
    backend_destroy(native);
}

TEST_CASE("backend_has_capability") {
    Backend* backend = backend_bytecode_create();
    REQUIRE(static_cast<bool>(backend_has_capability(backend, BACKEND_CAP_AOT)));
    REQUIRE(static_cast<bool>(backend_has_capability(backend, BACKEND_CAP_GC)));
    REQUIRE(static_cast<bool>(!backend_has_capability(backend, BACKEND_CAP_JIT)));
    backend_destroy(backend);
}

// ============================================================================
// Backend Registry Tests
// ============================================================================

TEST_CASE("backend_registry_init_shutdown") {
    backend_registry_init();
    
    // Should have built-in backends
    size_t const count = backend_registry_list(nullptr, 0);
    REQUIRE(static_cast<bool>(count >= 4));  // bytecode, x86_64, arm64, riscv64, c
    
    backend_registry_shutdown();
}

TEST_CASE("backend_registry_find") {
    backend_registry_init();
    
    Backend* bc = backend_registry_find("bytecode");
    REQUIRE((bc) != nullptr);
    REQUIRE(std::strcmp((bc->name), ("bytecode")) == 0);
    backend_destroy(bc);
    
    Backend* x86 = backend_registry_find("x86_64");
    REQUIRE((x86) != nullptr);
    REQUIRE(std::strcmp((x86->name), ("x86_64")) == 0);
    backend_destroy(x86);

    Backend const* unknown = backend_registry_find("nonexistent");
    REQUIRE((unknown) == nullptr);
    
    backend_registry_shutdown();
}

TEST_CASE("backend_registry_find_for_arch") {
    backend_registry_init();
    
    Backend* bc = backend_registry_find_for_arch(TARGET_ARCH_VJ_REG_VM);
    REQUIRE((bc) != nullptr);
    backend_destroy(bc);
    
    Backend* x86 = backend_registry_find_for_arch(TARGET_ARCH_X86_64);
    REQUIRE((x86) != nullptr);
    backend_destroy(x86);
    
    backend_registry_shutdown();
}

TEST_CASE("backend_registry_list") {
    backend_registry_init();
    
    BackendRegistryEntry entries[10];
    size_t const count = backend_registry_list(entries, 10);

    REQUIRE(static_cast<bool>(count >= 4));
    
    // Check that bytecode is in the list
    bool found_bytecode = false;
    for (size_t i = 0; i < count; i++) {
        if (strcmp(entries[i].name, "bytecode") == 0) {
            found_bytecode = true;
            break;
        }
    }
    REQUIRE(static_cast<bool>(found_bytecode));
    
    backend_registry_shutdown();
}

TEST_CASE("backend_registry_get_default") {
    backend_registry_init();
    
    Backend* def = backend_registry_get_default();
    REQUIRE((def) != nullptr);
    REQUIRE(std::strcmp((def->name), ("bytecode")) == 0);
    
    backend_destroy(def);
    backend_registry_shutdown();
}

TEST_CASE("backend_registry_register_unregister") {
    backend_registry_init();
    
    // Register custom backend
    bool const registered = backend_registry_register("custom_test", TARGET_ARCH_GENERIC,
                                                      backend_c_create,  // Use c backend as factory
                                                      "Custom test backend");
    REQUIRE(static_cast<bool>(registered));
    
    // Find it
    Backend* custom = backend_registry_find("custom_test");
    REQUIRE((custom) != nullptr);
    backend_destroy(custom);
    
    // Unregister
    bool const unregistered = backend_registry_unregister("custom_test");
    REQUIRE(static_cast<bool>(unregistered));
    
    // Should not find anymore
    custom = backend_registry_find("custom_test");
    REQUIRE((custom) == nullptr);
    
    backend_registry_shutdown();
}

// ============================================================================
// Backend Compilation Tests
// ============================================================================

TEST_CASE("backend_compile_empty_module") {
    Backend* backend = backend_bytecode_create();
    TargetMachine* target = target_machine_create(TARGET_ARCH_VJ_REG_VM);
    IRModule* module = create_test_module();
    
    BackendOutput* output = nullptr;
    BackendError const err = backend_compile(backend, module, target, nullptr, &output);

    REQUIRE((err) == (BACKEND_OK));
    REQUIRE((output) != nullptr);
    REQUIRE((output->format) == (BACKEND_OUTPUT_BYTECODE));
    
    backend_output_destroy(output);
    ir_module_destroy(module);
    target_machine_destroy(target);
    backend_destroy(backend);
}

TEST_CASE("backend_compile_with_function") {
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

    REQUIRE((err) == (BACKEND_OK));
    REQUIRE((output) != nullptr);
    REQUIRE((output->function_count) == (1));
    
    backend_output_destroy(output);
    ir_module_destroy(module);
    target_machine_destroy(target);
    backend_destroy(backend);
}

TEST_CASE("backend_rejects_c_placeholder_paths") {
    Backend* backend = backend_c_create();
    TargetMachine* target = target_machine_create(TARGET_ARCH_GENERIC);
    IRModule* module = create_test_module();
    IRFunction const* func = create_test_function(module, "missing_blocks");
    REQUIRE((func) != nullptr);

    BackendOutput* output = nullptr;
    BackendError const err = backend_compile(backend, module, target, nullptr, &output);

    REQUIRE((err) == (BACKEND_ERR_NOT_IMPLEMENTED));
    REQUIRE((output) == nullptr);

    ir_module_destroy(module);
    target_machine_destroy(target);
    backend_destroy(backend);
}

TEST_CASE("backend_compile_with_options") {
    Backend* backend = backend_bytecode_create();
    TargetMachine* target = target_machine_create(TARGET_ARCH_VJ_REG_VM);
    IRModule* module = create_test_module();
    
    BackendOptions opts = backend_options_default();
    opts.opt_level = BACKEND_OPT_AGGRESSIVE;
    opts.emit_debug_info = false;
    
    BackendOutput* output = nullptr;
    BackendError const err = backend_compile(backend, module, target, &opts, &output);

    REQUIRE((err) == (BACKEND_OK));
    REQUIRE((output) != nullptr);
    
    backend_output_destroy(output);
    ir_module_destroy(module);
    target_machine_destroy(target);
    backend_destroy(backend);
}

// ============================================================================
// Utility Function Tests
// ============================================================================

TEST_CASE("backend_format_name") {
    REQUIRE(std::strcmp((backend_format_name(BACKEND_OUTPUT_BYTECODE)), ("bytecode")) == 0);
    REQUIRE(std::strcmp((backend_format_name(BACKEND_OUTPUT_NATIVE_OBJ)), ("object")) == 0);
    REQUIRE(std::strcmp((backend_format_name(BACKEND_OUTPUT_NATIVE_ASM)), ("assembly")) == 0);
    REQUIRE(std::strcmp((backend_format_name(BACKEND_OUTPUT_C)), ("c-source")) == 0);
}

TEST_CASE("backend_error_name") {
    REQUIRE(std::strcmp((backend_error_name(BACKEND_OK)), ("OK")) == 0);
    REQUIRE(std::strcmp((backend_error_name(BACKEND_ERR_INVALID_INPUT)), ("invalid input")) == 0);
    REQUIRE(std::strcmp((backend_error_name(BACKEND_ERR_OUT_OF_MEMORY)), ("out of memory")) == 0);
}

TEST_CASE("backend_opt_level_name") {
    REQUIRE(static_cast<bool>(strstr(backend_opt_level_name(BACKEND_OPT_NONE), "O0") != nullptr));
    REQUIRE(static_cast<bool>(strstr(backend_opt_level_name(BACKEND_OPT_AGGRESSIVE), "O3") != nullptr));
    REQUIRE(static_cast<bool>(strstr(backend_opt_level_name(BACKEND_OPT_SIZE), "Os") != nullptr));
}

TEST_CASE("backend_print_info") {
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

    REQUIRE((buffer) != nullptr);
    REQUIRE(static_cast<bool>(strlen(buffer) > 0));
    REQUIRE(static_cast<bool>(strstr(buffer, "bytecode") != nullptr));

    free(buffer);
    backend_destroy(backend);
}

TEST_CASE("backend_print_stats") {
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

    REQUIRE((buffer) != nullptr);
    REQUIRE(static_cast<bool>(strstr(buffer, "Functions:") != nullptr));
    REQUIRE(static_cast<bool>(strstr(buffer, "5") != nullptr));

    free(buffer);
    backend_output_destroy(output);
}

// ============================================================================
// Integration Tests
// ============================================================================

TEST_CASE("integration_bytecode_pipeline") {
    // Full pipeline test
    backend_registry_init();
    
    // 1. Get backend
    Backend* backend = backend_registry_get_default();
    REQUIRE((backend) != nullptr);
    
    // 2. Create target
    TargetMachine* target = target_machine_create(TARGET_ARCH_VJ_REG_VM);
    REQUIRE((target) != nullptr);
    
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
    REQUIRE((err) == (BACKEND_OK));
    REQUIRE((output) != nullptr);
    
    // 5. Verify output
    REQUIRE((output->format) == (BACKEND_OUTPUT_BYTECODE));
    REQUIRE((output->function_count) == (1));
    
    // Cleanup
    backend_output_destroy(output);
    ir_module_destroy(module);
    target_machine_destroy(target);
    backend_destroy(backend);
    backend_registry_shutdown();
}

TEST_CASE("integration_multiple_backends") {
    // Test creating and using multiple backends
    Backend* bc = backend_bytecode_create();
    Backend* x86 = backend_x86_64_create();
    Backend* arm = backend_arm64_create();
    
    REQUIRE((bc) != nullptr);
    REQUIRE((x86) != nullptr);
    REQUIRE((arm) != nullptr);
    
    // All have different names
    REQUIRE(static_cast<bool>(strcmp(bc->name, x86->name) != 0));
    REQUIRE(static_cast<bool>(strcmp(x86->name, arm->name) != 0));
    
    // All have different target architectures
    REQUIRE(static_cast<bool>(bc->target_arch != x86->target_arch));
    REQUIRE(static_cast<bool>(x86->target_arch != arm->target_arch));
    
    backend_destroy(bc);
    backend_destroy(x86);
    backend_destroy(arm);
}

