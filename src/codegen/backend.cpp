/**
 * VJ Language Backend Implementation
 * 
 * This file implements:
 * - Code buffer management
 * - Backend output handling
 * - Backend context and compilation
 * - Backend registry
 */

#include <algorithm>
#include <cstdint>
#include "../utils/vj_alloc.hpp"
#include "vj/regalloc.hpp"
#include "vj/ir.hpp"
#include "vj/backend.hpp"

#include "vj/backend_impl.hpp"

#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <cstdarg>
#include <ctime>
#include <new>
#include <vector>
#define code_buffer_create code_buffer_create_impl
#define code_buffer_destroy code_buffer_destroy_impl
#define code_buffer_append code_buffer_append_impl
#define code_buffer_emit8 code_buffer_emit8_impl
#define code_buffer_emit16 code_buffer_emit16_impl
#define code_buffer_emit32 code_buffer_emit32_impl
#define code_buffer_emit64 code_buffer_emit64_impl
#define code_buffer_position code_buffer_position_impl
#define code_buffer_patch32 code_buffer_patch32_impl
#define code_buffer_reserve code_buffer_reserve_impl
#define code_buffer_align code_buffer_align_impl
#define backend_output_create backend_output_create_impl
#define backend_output_destroy backend_output_destroy_impl
#define backend_output_add_symbol backend_output_add_symbol_impl
#define backend_output_add_reloc backend_output_add_reloc_impl
#define backend_output_write_file backend_output_write_file_impl
#define backend_output_write backend_output_write_impl
#define backend_options_default backend_options_default_impl
#define backend_context_create backend_context_create_impl
#define backend_context_destroy backend_context_destroy_impl
#define backend_context_configure backend_context_configure_impl
#define backend_context_set_error backend_context_set_error_impl
#define backend_context_clear_error backend_context_clear_error_impl
#define backend_context_error_message backend_context_error_message_impl
#define backend_context_gen_label backend_context_gen_label_impl
#define backend_name backend_name_impl
#define backend_description backend_description_impl
#define backend_supports_format backend_supports_format_impl
#define backend_has_capability backend_has_capability_impl
#define backend_destroy backend_destroy_impl
#define backend_compile backend_compile_impl
#define backend_compile_function backend_compile_function_impl
#define backend_link backend_link_impl
#define backend_add_pass backend_add_pass_impl
#define backend_run_passes backend_run_passes_impl
#define backend_registry_init backend_registry_init_impl
#define backend_registry_shutdown backend_registry_shutdown_impl
#define backend_registry_register backend_registry_register_impl
#define backend_registry_unregister backend_registry_unregister_impl
#define backend_registry_find backend_registry_find_impl
#define backend_registry_find_for_arch backend_registry_find_for_arch_impl
#define backend_registry_list backend_registry_list_impl
#define backend_registry_get_default backend_registry_get_default_impl
#define backend_format_name backend_format_name_impl
#define backend_error_name backend_error_name_impl
#define backend_opt_level_name backend_opt_level_name_impl
#define backend_print_info backend_print_info_impl
#define backend_print_stats backend_print_stats_impl

namespace vj::codegen {

void BackendPassObject::before_function(BackendContext* context,
                                        const IRFunction* function) const {
    if (pass_.before_function) {
        pass_.before_function(context, function);
    }
}

BackendError BackendPassObject::run(BackendContext* context,
                                    const IRFunction* function) const {
    return pass_.run ? pass_.run(context, function) : BACKEND_OK;
}

void BackendPassObject::after_function(BackendContext* context,
                                       const IRFunction* function) const {
    if (pass_.after_function) {
        pass_.after_function(context, function);
    }
}

bool BackendObject::initialize() const {
    return !backend_.vtable.init ||
           backend_.vtable.init(const_cast<Backend*>(&backend_));
}

void BackendObject::cleanup() const {
    if (backend_.vtable.cleanup) {
        backend_.vtable.cleanup(const_cast<Backend*>(&backend_));
    }
}

BackendError BackendObject::compile_module(BackendContext* context,
                                           const IRModule* module) const {
    return backend_.vtable.compile_module
               ? backend_.vtable.compile_module(context, module)
               : BACKEND_ERR_NOT_IMPLEMENTED;
}

BackendError BackendObject::compile_function(BackendContext* context,
                                             const IRFunction* function) const {
    return backend_.vtable.compile_function
               ? backend_.vtable.compile_function(context, function)
               : BACKEND_ERR_NOT_IMPLEMENTED;
}

BackendError BackendObject::emit_instruction(BackendContext* context,
                                             const IRInstruction* instruction) const {
    return backend_.vtable.emit_instruction
               ? backend_.vtable.emit_instruction(context, instruction)
               : BACKEND_ERR_NOT_IMPLEMENTED;
}

BackendError BackendObject::lower_to_machine(BackendContext* context,
                                             const IRFunction* function) const {
    return backend_.vtable.lower_to_machine
               ? backend_.vtable.lower_to_machine(context, function)
               : BACKEND_ERR_NOT_IMPLEMENTED;
}

BackendError BackendObject::register_allocate(BackendContext* context,
                                              const IRFunction* function) const {
    return backend_.vtable.register_allocate
               ? backend_.vtable.register_allocate(context, function)
               : BACKEND_ERR_NOT_IMPLEMENTED;
}

BackendError BackendObject::finalize_code(BackendContext* context) const {
    return backend_.vtable.finalize_code ? backend_.vtable.finalize_code(context)
                                         : BACKEND_ERR_NOT_IMPLEMENTED;
}

BackendError BackendObject::emit_prologue(BackendContext* context,
                                          const IRFunction* function) const {
    return backend_.vtable.emit_prologue
               ? backend_.vtable.emit_prologue(context, function)
               : BACKEND_ERR_NOT_IMPLEMENTED;
}

BackendError BackendObject::emit_epilogue(BackendContext* context,
                                          const IRFunction* function) const {
    return backend_.vtable.emit_epilogue
               ? backend_.vtable.emit_epilogue(context, function)
               : BACKEND_ERR_NOT_IMPLEMENTED;
}

BackendError BackendObject::emit_call(BackendContext* context,
                                      const IRInstruction* call) const {
    return backend_.vtable.emit_call ? backend_.vtable.emit_call(context, call)
                                     : BACKEND_ERR_NOT_IMPLEMENTED;
}

BackendError BackendObject::emit_return(BackendContext* context,
                                        const IRInstruction* ret) const {
    return backend_.vtable.emit_return ? backend_.vtable.emit_return(context, ret)
                                       : BACKEND_ERR_NOT_IMPLEMENTED;
}

void BackendObject::print_instruction(const IRInstruction* instruction, FILE* out) const {
    if (backend_.vtable.print_instruction) {
        backend_.vtable.print_instruction(instruction, out);
    }
}

void BackendObject::print_function(const IRFunction* function, FILE* out) const {
    if (backend_.vtable.print_function) {
        backend_.vtable.print_function(function, out);
    }
}


// ============================================================================
// Code Buffer Implementation
// ============================================================================

struct CodeBufferStorage {
    std::vector<uint8_t> data;
};

namespace {

CodeBufferStorage* code_buffer_storage(CodeBuffer* buf) {
    return reinterpret_cast<CodeBufferStorage*>(buf + 1);
}

void sync_code_buffer_legacy_view(CodeBuffer* buf) {
    CodeBufferStorage* storage = code_buffer_storage(buf);
    buf->data = storage->data.empty() ? nullptr : storage->data.data();
    buf->capacity = storage->data.capacity();
}

}  // namespace

CodeBuffer* code_buffer_create(size_t initial_capacity) {
    void* raw = vj_heap_calloc(1, sizeof(CodeBuffer) + sizeof(CodeBufferStorage));
    CodeBuffer* buf = static_cast<CodeBuffer*>(raw);
    if (!buf) return nullptr;

    new (code_buffer_storage(buf)) CodeBufferStorage{};

    initial_capacity = std::max<size_t>(initial_capacity, 64);
    code_buffer_storage(buf)->data.resize(initial_capacity);
    buf->size = 0;
    sync_code_buffer_legacy_view(buf);
    return buf;
}

void code_buffer_destroy(CodeBuffer* buf) {
    if (!buf) return;
    code_buffer_storage(buf)->~CodeBufferStorage();
    vj_heap_free(buf);
}

static bool code_buffer_grow(CodeBuffer* buf, size_t needed) {
    if (buf->size + needed <= buf->capacity) return true;
    
    size_t new_capacity = buf->capacity * 2;
    while (new_capacity < buf->size + needed) {
        new_capacity *= 2;
    }
    
    code_buffer_storage(buf)->data.resize(new_capacity);
    sync_code_buffer_legacy_view(buf);
    return true;
}

bool code_buffer_append(CodeBuffer* buf, const void* data, size_t size) {
    if (!buf || !data || size == 0) return false;
    
    if (!code_buffer_grow(buf, size)) return false;
    
    memcpy(buf->data + buf->size, data, size);
    buf->size += size;
    return true;
}

bool code_buffer_emit8(CodeBuffer* buf, uint8_t value) {
    return code_buffer_append(buf, &value, 1);
}

bool code_buffer_emit16(CodeBuffer* buf, uint16_t value) {
    uint8_t bytes[2] = {
        (uint8_t)(value & 0xFF),
        (uint8_t)((value >> 8) & 0xFF)
    };
    return code_buffer_append(buf, bytes, 2);
}

bool code_buffer_emit32(CodeBuffer* buf, uint32_t value) {
    uint8_t bytes[4] = {
        (uint8_t)(value & 0xFF),
        (uint8_t)((value >> 8) & 0xFF),
        (uint8_t)((value >> 16) & 0xFF),
        (uint8_t)((value >> 24) & 0xFF)
    };
    return code_buffer_append(buf, bytes, 4);
}

bool code_buffer_emit64(CodeBuffer* buf, uint64_t value) {
    uint8_t bytes[8];
    for (int i = 0; i < 8; i++) {
        bytes[i] = (uint8_t)((value >> (i * 8)) & 0xFF);
    }
    return code_buffer_append(buf, bytes, 8);
}

size_t code_buffer_position(const CodeBuffer* buf) {
    return buf ? buf->size : 0;
}

bool code_buffer_patch32(CodeBuffer* buf, size_t position, uint32_t value) {
    if (!buf || position + 4 > buf->size) return false;
    
    buf->data[position] = (uint8_t)(value & 0xFF);
    buf->data[position + 1] = (uint8_t)((value >> 8) & 0xFF);
    buf->data[position + 2] = (uint8_t)((value >> 16) & 0xFF);
    buf->data[position + 3] = (uint8_t)((value >> 24) & 0xFF);
    return true;
}

size_t code_buffer_reserve(CodeBuffer* buf, size_t size) {
    if (!buf || !code_buffer_grow(buf, size)) return 0;

    size_t const pos = buf->size;
    memset(buf->data + buf->size, 0, size);
    buf->size += size;
    return pos;
}

bool code_buffer_align(CodeBuffer* buf, size_t alignment) {
    if (!buf || alignment == 0) return false;

    size_t const remainder = buf->size % alignment;
    if (remainder == 0) return true;

    size_t const padding = alignment - remainder;
    return code_buffer_reserve(buf, padding) > 0 || padding == 0;
}

// ============================================================================
// Backend Output Implementation
// ============================================================================

struct BackendOutputStorage {
    std::vector<BackendSymbol> symbols;
    std::vector<BackendReloc> relocs;
};

namespace {

constexpr size_t kInitialBackendOutputEntries = 64;

BackendOutputStorage* output_storage(BackendOutput* output) {
    return reinterpret_cast<BackendOutputStorage*>(output + 1);
}

const BackendOutputStorage* output_storage(const BackendOutput* output) {
    return reinterpret_cast<const BackendOutputStorage*>(output + 1);
}

void sync_output_legacy_views(BackendOutput* output) {
    BackendOutputStorage* storage = output_storage(output);
    output->symbols = storage->symbols.empty() ? nullptr : storage->symbols.data();
    output->symbol_count = storage->symbols.size();
    output->symbol_capacity = storage->symbols.capacity();
    output->relocs = storage->relocs.empty() ? nullptr : storage->relocs.data();
    output->reloc_count = storage->relocs.size();
    output->reloc_capacity = storage->relocs.capacity();
}

void release_symbol_names(BackendOutputStorage* storage) {
    for (BackendSymbol& symbol : storage->symbols) {
        vj_heap_free(const_cast<char*>(symbol.name));
        symbol.name = nullptr;
    }
}

}  // namespace

BackendOutput* backend_output_create(BackendOutputFormat format) {
    void* raw = vj_heap_calloc(1, sizeof(BackendOutput) + sizeof(BackendOutputStorage));
    BackendOutput* output = static_cast<BackendOutput*>(raw);
    if (!output) return nullptr;

    new (output_storage(output)) BackendOutputStorage{};
    output_storage(output)->symbols.reserve(kInitialBackendOutputEntries);
    output_storage(output)->relocs.reserve(kInitialBackendOutputEntries);
    
    output->format = format;
    output->code = code_buffer_create(4096);
    if (!output->code) {
        output_storage(output)->~BackendOutputStorage();
        vj_heap_free(output);
        return nullptr;
    }

    sync_output_legacy_views(output);
    
    return output;
}

void backend_output_destroy(BackendOutput* output) {
    if (!output) return;
    
    BackendOutputStorage* storage = output_storage(output);
    release_symbol_names(storage);
    code_buffer_destroy(output->code);
    vj_heap_free(output->debug_info);
    storage->~BackendOutputStorage();
    vj_heap_free(output);
}

bool backend_output_add_symbol(BackendOutput* output, const BackendSymbol* sym) {
    if (!output || !sym) return false;

    BackendSymbol copy = *sym;
    if (sym->name) {
        copy.name = vj_heap_strdup(sym->name);
        if (!copy.name) return false;
    }

    output_storage(output)->symbols.push_back(copy);
    sync_output_legacy_views(output);
    return true;
}

bool backend_output_add_reloc(BackendOutput* output, const BackendReloc* reloc) {
    if (!output || !reloc) return false;

    output_storage(output)->relocs.push_back(*reloc);
    sync_output_legacy_views(output);
    return true;
}

bool backend_output_write_file(const BackendOutput* output, const char* path) {
    if (!output || !path) return false;
    
    FILE* f = fopen(path, "wb");
    if (!f) return false;

    bool const success = backend_output_write(output, f);
    fclose(f);
    return success;
}

bool backend_output_write(const BackendOutput* output, FILE* stream) {
    if (!output || !stream || !output->code) return false;

    size_t const written = fwrite(output->code->data, 1, output->code->size, stream);
    return written == output->code->size;
}

// ============================================================================
// Backend Options
// ============================================================================

BackendOptions backend_options_default(void) {
    return BackendOptions{
        .opt_level = BACKEND_OPT_STANDARD,
        .emit_debug_info = true,
        .emit_profiling = false,
        .position_independent = false,
        .stack_protector = false,
        .inline_threshold = 50,
        .stack_alignment = 16,
        .cpu_features = nullptr
    };
}

// ============================================================================
// Backend Context Implementation
// ============================================================================

BackendContext* backend_context_create(Backend* backend, TargetMachine* target) {
    if (!backend || !target) return nullptr;
    
    BackendContext* ctx = static_cast<BackendContext*>(vj_heap_calloc(1, sizeof(BackendContext)));
    if (!ctx) return nullptr;
    
    ctx->backend = backend;
    ctx->target = target;
    ctx->options = backend_options_default();
    ctx->next_label_id = 1;
    
    // Register allocator will be created per-function during compilation
    ctx->regalloc = nullptr;
    
    return ctx;
}

void backend_context_destroy(BackendContext* ctx) {
    if (!ctx) return;
    
    if (ctx->regalloc) {
        regalloc_destroy(ctx->regalloc);
    }
    
    backend_output_destroy(ctx->output);
    vj_heap_free(ctx);
}

void backend_context_configure(BackendContext* ctx, const BackendOptions* opts) {
    if (!ctx || !opts) return;
    ctx->options = *opts;
}

void backend_context_set_error(BackendContext* ctx, BackendError err, const char* fmt, ...) {
    if (!ctx) return;
    
    ctx->last_error = err;
    
    if (fmt) {
        va_list args;
        va_start(args, fmt);
        vsnprintf(ctx->error_message, sizeof(ctx->error_message), fmt, args);
        va_end(args);
    } else {
        ctx->error_message[0] = '\0';
    }
}

void backend_context_clear_error(BackendContext* ctx) {
    if (!ctx) return;
    ctx->last_error = BACKEND_OK;
    ctx->error_message[0] = '\0';
}

const char* backend_context_error_message(const BackendContext* ctx) {
    if (!ctx) return "null context";
    if (ctx->error_message[0] != '\0') return ctx->error_message;
    return backend_error_name(ctx->last_error);
}

uint32_t backend_context_gen_label(BackendContext* ctx) {
    if (!ctx) return 0;
    return ctx->next_label_id++;
}

// ============================================================================
// Backend Base Implementation
// ============================================================================

const char* backend_name(const Backend* backend) {
    return backend ? backend->name : "unknown";
}

const char* backend_description(const Backend* backend) {
    return backend ? backend->description : "";
}

bool backend_supports_format(const Backend* backend, BackendOutputFormat format) {
    if (!backend || !backend->formats) return false;
    
    for (size_t i = 0; i < backend->format_count; i++) {
        if (backend->formats[i] == format) return true;
    }
    return false;
}

bool backend_has_capability(const Backend* backend, BackendCapability cap) {
    return (backend != nullptr) && (backend->capabilities & cap) == cap;
}

#define MAX_BACKEND_PASSES 32

struct BackendPassList {
    std::vector<BackendPass> passes;
};

struct BackendFormatList {
    std::vector<BackendOutputFormat> formats;
};

void backend_set_formats_impl(Backend* backend, const BackendOutputFormat* formats, size_t count) {
    if (!backend || (!formats && count != 0)) return;
    delete static_cast<BackendFormatList*>(backend->format_data);
    auto* list = new (std::nothrow) BackendFormatList();
    if (!list) {
        backend->format_data = nullptr;
        backend->formats = nullptr;
        backend->format_count = 0;
        return;
    }
    list->formats.assign(formats, formats + count);
    backend->format_data = list;
    backend->formats = list->formats.data();
    backend->format_count = list->formats.size();
}

void backend_clear_formats_impl(Backend* backend) {
    if (!backend) return;
    delete static_cast<BackendFormatList*>(backend->format_data);
    backend->format_data = nullptr;
    backend->formats = nullptr;
    backend->format_count = 0;
}

void backend_destroy(Backend* backend) {
    if (!backend) return;

    BackendObject object(*backend);
    object.cleanup();

    delete static_cast<BackendPassList*>(backend->pass_data);
    backend->pass_data = nullptr;
    backend_clear_formats_impl(backend);
    
    vj_heap_free(backend->private_data);
    delete backend;
}

// ============================================================================
// Backend Compilation API
// ============================================================================

BackendError backend_compile(Backend* backend,
                            const IRModule* module,
                            TargetMachine* target,
                            const BackendOptions* options,
                            BackendOutput** output) {
    if (!backend || !module || !target || !output) {
        return BACKEND_ERR_INVALID_INPUT;
    }
    
    // Create context
    BackendContext* ctx = backend_context_create(backend, target);
    if (!ctx) {
        return BACKEND_ERR_OUT_OF_MEMORY;
    }
    
    if (options) {
        backend_context_configure(ctx, options);
    }
    
    // Create output
    ctx->output = backend_output_create(BACKEND_OUTPUT_BYTECODE);
    if (!ctx->output) {
        backend_context_destroy(ctx);
        return BACKEND_ERR_OUT_OF_MEMORY;
    }
    
    ctx->module = module;
    
    // Record start time
    clock_t const start = clock();

    // Compile module
    BackendError err = BACKEND_OK;
    BackendObject object(*backend);
    err = object.compile_module(ctx, module);
    
    // Record compilation time
    clock_t const end = clock();
    ctx->output->compile_time_ms = ((double)(end - start) / CLOCKS_PER_SEC) * 1000.0;
    
    if (err == BACKEND_OK) {
        *output = ctx->output;
        ctx->output = nullptr;  // Transfer ownership
    }
    
    backend_context_destroy(ctx);
    return err;
}

BackendError backend_compile_function(BackendContext* ctx,
                                     const IRFunction* func) {
    if (!ctx || !func) return BACKEND_ERR_INVALID_INPUT;

    Backend const* backend = ctx->backend;
    if (!backend) return BACKEND_ERR_INVALID_INPUT;
    
    ctx->current_func = func;
    ctx->output->function_count++;
    
    BackendObject object(*backend);
    return object.compile_function(ctx, func);
}

BackendError backend_link(Backend* backend,
                         BackendOutput** outputs,
                         size_t count,
                         const char* output_path) {
    if (!backend || !outputs || count == 0 || !output_path) {
        return BACKEND_ERR_INVALID_INPUT;
    }
    
    // Basic linking: concatenate all outputs
    BackendOutput* linked = backend_output_create(outputs[0]->format);
    if (!linked) return BACKEND_ERR_OUT_OF_MEMORY;
    
    for (size_t i = 0; i < count; i++) {
        if (!outputs[i] || !outputs[i]->code) continue;
        
        if (!code_buffer_append(linked->code, 
                               outputs[i]->code->data,
                               outputs[i]->code->size)) {
            backend_output_destroy(linked);
            return BACKEND_ERR_LINK_FAILED;
        }
    }

    bool const success = backend_output_write_file(linked, output_path);
    backend_output_destroy(linked);
    
    return success ? BACKEND_OK : BACKEND_ERR_IO_FAILED;
}

// ============================================================================
// Backend Pass Infrastructure
// ============================================================================

void backend_add_pass(Backend* backend, const BackendPass* pass) {
    if (!backend || !pass) return;
    
    if (!backend->pass_data) {
        backend->pass_data = new (std::nothrow) BackendPassList();
    }

    BackendPassList* list = static_cast<BackendPassList*>(backend->pass_data);
    if (!list || list->passes.size() >= MAX_BACKEND_PASSES) return;
    list->passes.push_back(*pass);
}

BackendError backend_run_passes(BackendContext* ctx, const IRFunction* func) {
    if (!ctx || !func) return BACKEND_ERR_INVALID_INPUT;

    Backend const* backend = ctx->backend;
    if (!backend || !backend->pass_data) return BACKEND_OK;

    BackendPassList const* list = static_cast<BackendPassList*>(backend->pass_data);

    for (BackendPass const& pass : list->passes) {
        BackendPassObject object(pass);
        object.before_function(ctx, func);

        BackendError const err = object.run(ctx, func);
        if (err != BACKEND_OK && object.required()) {
            return err;
        }

        object.after_function(ctx, func);
    }
    
    return BACKEND_OK;
}

// ============================================================================
// Backend Registry
// ============================================================================

#define MAX_REGISTERED_BACKENDS 16

struct BackendRegistryState {
    std::vector<BackendRegistryEntry> entries;
    bool initialized = false;
};

static BackendRegistryState g_backend_registry;

void backend_registry_init(void) {
    if (g_backend_registry.initialized) return;
    
    g_backend_registry.entries.clear();
    g_backend_registry.entries.reserve(MAX_REGISTERED_BACKENDS);
    g_backend_registry.initialized = true;
    
    // Register built-in backends
    backend_registry_register("bytecode", TARGET_ARCH_VJ_REG_VM,
                             backend_bytecode_create,
                             "VJ bytecode backend for interpreter");
    
    backend_registry_register("x86_64", TARGET_ARCH_X86_64,
                             backend_x86_64_create,
                             "x86-64 native code backend");
    
    backend_registry_register("arm64", TARGET_ARCH_ARM64,
                             backend_arm64_create,
                             "ARM64/AArch64 native code backend");
    
    backend_registry_register("riscv64", TARGET_ARCH_RISCV64,
                             backend_riscv64_create,
                             "RISC-V 64-bit native code backend");
    
    backend_registry_register("c", TARGET_ARCH_GENERIC,
                             backend_c_create,
                             "C source code backend (transpiler)");
}

void backend_registry_shutdown(void) {
    g_backend_registry.entries.clear();
    g_backend_registry.initialized = false;
}

bool backend_registry_register(const char* name,
                              TargetArch arch,
                              BackendFactory* factory,
                              const char* description) {
    if (!g_backend_registry.initialized) {
        // Auto-initialize on first registration
        g_backend_registry.entries.clear();
        g_backend_registry.entries.reserve(MAX_REGISTERED_BACKENDS);
        g_backend_registry.initialized = true;
    }
    
    if (!name || !factory) return false;
    if (g_backend_registry.entries.size() >= MAX_REGISTERED_BACKENDS) return false;
    
    // Check for duplicate
    for (const BackendRegistryEntry& registered : g_backend_registry.entries) {
        if (strcmp(registered.name, name) == 0) {
            return false;  // Already registered
        }
    }
    
    g_backend_registry.entries.push_back({name, arch, factory, description});
    
    return true;
}

bool backend_registry_unregister(const char* name) {
    if (!name || !g_backend_registry.initialized) return false;
    
    for (auto it = g_backend_registry.entries.begin();
         it != g_backend_registry.entries.end(); ++it) {
        if (strcmp(it->name, name) == 0) {
            g_backend_registry.entries.erase(it);
            return true;
        }
    }
    
    return false;
}

Backend* backend_registry_find(const char* name) {
    if (!name || !g_backend_registry.initialized) return nullptr;
    
    for (const BackendRegistryEntry& registered : g_backend_registry.entries) {
        if (strcmp(registered.name, name) == 0) {
            return registered.factory();
        }
    }
    
    return nullptr;
}

Backend* backend_registry_find_for_arch(TargetArch arch) {
    if (!g_backend_registry.initialized) return nullptr;
    
    for (const BackendRegistryEntry& registered : g_backend_registry.entries) {
        if (registered.arch == arch) {
            return registered.factory();
        }
    }
    
    return nullptr;
}

size_t backend_registry_list(BackendRegistryEntry* entries, size_t max_count) {
    if (!g_backend_registry.initialized) return 0;
    
    size_t count = g_backend_registry.entries.size();
    count = std::min(count, max_count);

    if (entries) {
        memcpy(entries, g_backend_registry.entries.data(),
               count * sizeof(BackendRegistryEntry));
    }
    
    return g_backend_registry.entries.size();
}

Backend* backend_registry_get_default(void) {
    if (!g_backend_registry.initialized) {
        backend_registry_init();
    }
    
    // Return bytecode backend as default
    return backend_registry_find("bytecode");
}

// ============================================================================
// Utility Functions
// ============================================================================

const char* backend_format_name(BackendOutputFormat format) {
    switch (format) {
        case BACKEND_OUTPUT_BYTECODE:     return "bytecode";
        case BACKEND_OUTPUT_NATIVE_OBJ:   return "object";
        case BACKEND_OUTPUT_NATIVE_ASM:   return "assembly";
        case BACKEND_OUTPUT_NATIVE_EXE:   return "executable";
        case BACKEND_OUTPUT_REGISTER_VM:  return "register-vm";
        case BACKEND_OUTPUT_WASM:         return "wasm";
        case BACKEND_OUTPUT_LLVM_IR:      return "llvm-ir";
        case BACKEND_OUTPUT_C:            return "c-source";
        default:                          return "unknown";
    }
}

const char* backend_error_name(BackendError err) {
    switch (err) {
        case BACKEND_OK:                    return "OK";
        case BACKEND_ERR_UNKNOWN:           return "unknown error";
        case BACKEND_ERR_INVALID_INPUT:     return "invalid input";
        case BACKEND_ERR_UNSUPPORTED_TARGET: return "unsupported target";
        case BACKEND_ERR_UNSUPPORTED_FEATURE: return "unsupported feature";
        case BACKEND_ERR_OUT_OF_MEMORY:     return "out of memory";
        case BACKEND_ERR_CODEGEN_FAILED:    return "code generation failed";
        case BACKEND_ERR_EMIT_FAILED:       return "emit failed";
        case BACKEND_ERR_LINK_FAILED:       return "link failed";
        case BACKEND_ERR_IO_FAILED:         return "I/O failed";
        case BACKEND_ERR_NOT_IMPLEMENTED:   return "not implemented";
        default:                            return "unknown";
    }
}

const char* backend_opt_level_name(BackendOptLevel level) {
    switch (level) {
        case BACKEND_OPT_NONE:       return "O0 (none)";
        case BACKEND_OPT_BASIC:      return "O1 (basic)";
        case BACKEND_OPT_STANDARD:   return "O2 (standard)";
        case BACKEND_OPT_AGGRESSIVE: return "O3 (aggressive)";
        case BACKEND_OPT_SIZE:       return "Os (size)";
        case BACKEND_OPT_DEBUG:      return "Og (debug)";
        default:                     return "unknown";
    }
}

void backend_print_info(const Backend* backend, FILE* out) {
    if (!backend || !out) return;
    
    fprintf(out, "Backend: %s\n", backend->name);
    fprintf(out, "  Description: %s\n", backend->description);
    fprintf(out, "  Version: %s\n", backend->version);
    fprintf(out, "  Target: ");
    
    switch (backend->target_arch) {
        case TARGET_ARCH_GENERIC:  fprintf(out, "generic\n"); break;
        case TARGET_ARCH_X86_64:   fprintf(out, "x86-64\n"); break;
        case TARGET_ARCH_ARM64:    fprintf(out, "arm64\n"); break;
        case TARGET_ARCH_RISCV64:  fprintf(out, "riscv64\n"); break;
        case TARGET_ARCH_VJ_REG_VM: fprintf(out, "vj-vm\n"); break;
        default:                   fprintf(out, "unknown\n"); break;
    }
    
    fprintf(out, "  Capabilities:\n");
    if (backend->capabilities & BACKEND_CAP_JIT) fprintf(out, "    - JIT\n");
    if (backend->capabilities & BACKEND_CAP_AOT) fprintf(out, "    - AOT\n");
    if (backend->capabilities & BACKEND_CAP_DEBUG_INFO) fprintf(out, "    - Debug info\n");
    if (backend->capabilities & BACKEND_CAP_PROFILING) fprintf(out, "    - Profiling\n");
    if (backend->capabilities & BACKEND_CAP_EXCEPTION) fprintf(out, "    - Exceptions\n");
    if (backend->capabilities & BACKEND_CAP_GC) fprintf(out, "    - GC support\n");
    if (backend->capabilities & BACKEND_CAP_SIMD) fprintf(out, "    - SIMD\n");
    
    fprintf(out, "  Output formats:\n");
    for (size_t i = 0; i < backend->format_count; i++) {
        fprintf(out, "    - %s\n", backend_format_name(backend->formats[i]));
    }
}

void backend_print_stats(const BackendOutput* output, FILE* out) {
    if (!output || !out) return;
    
    fprintf(out, "Compilation Statistics:\n");
    fprintf(out, "  Format: %s\n", backend_format_name(output->format));
    fprintf(out, "  Functions: %u\n", output->function_count);
    fprintf(out, "  Instructions: %u\n", output->instruction_count);
    fprintf(out, "  Code size: %zu bytes\n", output->code ? output->code->size : 0);
    fprintf(out, "  Symbols: %zu\n", output->symbol_count);
    fprintf(out, "  Relocations: %zu\n", output->reloc_count);
    fprintf(out, "  Compile time: %.2f ms\n", output->compile_time_ms);
}

}  // namespace vj::codegen
