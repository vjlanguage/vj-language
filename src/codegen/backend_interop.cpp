#include "vj/backend.hpp"
#include "vj/backend_impl.hpp"

#include <cstdarg>
#include <cstdio>

CodeBuffer* code_buffer_create(size_t initial_capacity) {
    return vj::codegen::code_buffer_create_impl(initial_capacity);
}
void code_buffer_destroy(CodeBuffer* buf) { vj::codegen::code_buffer_destroy_impl(buf); }
bool code_buffer_append(CodeBuffer* buf, const void* data, size_t size) {
    return vj::codegen::code_buffer_append_impl(buf, data, size);
}
bool code_buffer_emit8(CodeBuffer* buf, uint8_t value) {
    return vj::codegen::code_buffer_emit8_impl(buf, value);
}
bool code_buffer_emit16(CodeBuffer* buf, uint16_t value) {
    return vj::codegen::code_buffer_emit16_impl(buf, value);
}
bool code_buffer_emit32(CodeBuffer* buf, uint32_t value) {
    return vj::codegen::code_buffer_emit32_impl(buf, value);
}
bool code_buffer_emit64(CodeBuffer* buf, uint64_t value) {
    return vj::codegen::code_buffer_emit64_impl(buf, value);
}
size_t code_buffer_position(const CodeBuffer* buf) {
    return vj::codegen::code_buffer_position_impl(buf);
}
bool code_buffer_patch32(CodeBuffer* buf, size_t position, uint32_t value) {
    return vj::codegen::code_buffer_patch32_impl(buf, position, value);
}
size_t code_buffer_reserve(CodeBuffer* buf, size_t size) {
    return vj::codegen::code_buffer_reserve_impl(buf, size);
}
bool code_buffer_align(CodeBuffer* buf, size_t alignment) {
    return vj::codegen::code_buffer_align_impl(buf, alignment);
}
BackendOutput* backend_output_create(BackendOutputFormat format) {
    return vj::codegen::backend_output_create_impl(format);
}
void backend_output_destroy(BackendOutput* output) {
    vj::codegen::backend_output_destroy_impl(output);
}
bool backend_output_add_symbol(BackendOutput* output, const BackendSymbol* sym) {
    return vj::codegen::backend_output_add_symbol_impl(output, sym);
}
bool backend_output_add_reloc(BackendOutput* output, const BackendReloc* reloc) {
    return vj::codegen::backend_output_add_reloc_impl(output, reloc);
}
bool backend_output_write_file(const BackendOutput* output, const char* path) {
    return vj::codegen::backend_output_write_file_impl(output, path);
}
bool backend_output_write(const BackendOutput* output, FILE* stream) {
    return vj::codegen::backend_output_write_impl(output, stream);
}
BackendOptions backend_options_default(void) {
    return vj::codegen::backend_options_default_impl();
}
BackendContext* backend_context_create(Backend* backend, TargetMachine* target) {
    return vj::codegen::backend_context_create_impl(backend, target);
}
void backend_context_destroy(BackendContext* ctx) {
    vj::codegen::backend_context_destroy_impl(ctx);
}
void backend_context_configure(BackendContext* ctx, const BackendOptions* opts) {
    vj::codegen::backend_context_configure_impl(ctx, opts);
}
void backend_context_set_error(BackendContext* ctx, BackendError err, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    // The implementation owns formatting; this call keeps the public C varargs
    // boundary explicit while preserving the existing API contract.
    if (fmt) {
        char buffer[1024];
        vsnprintf(buffer, sizeof(buffer), fmt, args);
        vj::codegen::backend_context_set_error_impl(ctx, err, "%s", buffer);
    } else {
        vj::codegen::backend_context_set_error_impl(ctx, err, nullptr);
    }
    va_end(args);
}
void backend_context_clear_error(BackendContext* ctx) {
    vj::codegen::backend_context_clear_error_impl(ctx);
}
const char* backend_context_error_message(const BackendContext* ctx) {
    return vj::codegen::backend_context_error_message_impl(ctx);
}
uint32_t backend_context_gen_label(BackendContext* ctx) {
    return vj::codegen::backend_context_gen_label_impl(ctx);
}
const char* backend_name(const Backend* backend) {
    return vj::codegen::backend_name_impl(backend);
}
const char* backend_description(const Backend* backend) {
    return vj::codegen::backend_description_impl(backend);
}
bool backend_supports_format(const Backend* backend, BackendOutputFormat format) {
    return vj::codegen::backend_supports_format_impl(backend, format);
}
bool backend_has_capability(const Backend* backend, BackendCapability cap) {
    return vj::codegen::backend_has_capability_impl(backend, cap);
}
void backend_destroy(Backend* backend) { vj::codegen::backend_destroy_impl(backend); }
BackendError backend_compile(Backend* backend, const IRModule* module, TargetMachine* target,
                             const BackendOptions* options, BackendOutput** output) {
    return vj::codegen::backend_compile_impl(backend, module, target, options, output);
}
BackendError backend_compile_function(BackendContext* ctx, const IRFunction* func) {
    return vj::codegen::backend_compile_function_impl(ctx, func);
}
BackendError backend_link(Backend* backend, BackendOutput** outputs, size_t count,
                          const char* output_path) {
    return vj::codegen::backend_link_impl(backend, outputs, count, output_path);
}
void backend_add_pass(Backend* backend, const BackendPass* pass) {
    vj::codegen::backend_add_pass_impl(backend, pass);
}
BackendError backend_run_passes(BackendContext* ctx, const IRFunction* func) {
    return vj::codegen::backend_run_passes_impl(ctx, func);
}
void backend_registry_init(void) { vj::codegen::backend_registry_init_impl(); }
void backend_registry_shutdown(void) { vj::codegen::backend_registry_shutdown_impl(); }
bool backend_registry_register(const char* name, TargetArch arch, BackendFactory* factory,
                               const char* description) {
    return vj::codegen::backend_registry_register_impl(name, arch, factory, description);
}
bool backend_registry_unregister(const char* name) {
    return vj::codegen::backend_registry_unregister_impl(name);
}
Backend* backend_registry_find(const char* name) {
    return vj::codegen::backend_registry_find_impl(name);
}
Backend* backend_registry_find_for_arch(TargetArch arch) {
    return vj::codegen::backend_registry_find_for_arch_impl(arch);
}
size_t backend_registry_list(BackendRegistryEntry* entries, size_t max_count) {
    return vj::codegen::backend_registry_list_impl(entries, max_count);
}
Backend* backend_registry_get_default(void) {
    return vj::codegen::backend_registry_get_default_impl();
}
const char* backend_format_name(BackendOutputFormat format) {
    return vj::codegen::backend_format_name_impl(format);
}
const char* backend_error_name(BackendError err) {
    return vj::codegen::backend_error_name_impl(err);
}
const char* backend_opt_level_name(BackendOptLevel level) {
    return vj::codegen::backend_opt_level_name_impl(level);
}
void backend_print_info(const Backend* backend, FILE* out) {
    vj::codegen::backend_print_info_impl(backend, out);
}
void backend_print_stats(const BackendOutput* output, FILE* out) {
    vj::codegen::backend_print_stats_impl(output, out);
}
