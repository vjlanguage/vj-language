#pragma once

#include "vj/backend.hpp"

namespace vj::codegen {

class BackendPassObject final {
   public:
    explicit BackendPassObject(const BackendPass& pass) : pass_(pass) {}

    void before_function(BackendContext* context, const IRFunction* function) const;
    BackendError run(BackendContext* context, const IRFunction* function) const;
    void after_function(BackendContext* context, const IRFunction* function) const;
    bool required() const noexcept { return pass_.required; }

   private:
    const BackendPass& pass_;
};

class BackendObject final {
   public:
    explicit BackendObject(const Backend& backend) : backend_(backend) {}

    bool initialize() const;
    void cleanup() const;
    BackendError compile_module(BackendContext* context, const IRModule* module) const;
    BackendError compile_function(BackendContext* context, const IRFunction* function) const;
    BackendError emit_instruction(BackendContext* context, const IRInstruction* instruction) const;
    BackendError lower_to_machine(BackendContext* context, const IRFunction* function) const;
    BackendError register_allocate(BackendContext* context, const IRFunction* function) const;
    BackendError finalize_code(BackendContext* context) const;
    BackendError emit_prologue(BackendContext* context, const IRFunction* function) const;
    BackendError emit_epilogue(BackendContext* context, const IRFunction* function) const;
    BackendError emit_call(BackendContext* context, const IRInstruction* call) const;
    BackendError emit_return(BackendContext* context, const IRInstruction* ret) const;
    void print_instruction(const IRInstruction* instruction, FILE* out) const;
    void print_function(const IRFunction* function, FILE* out) const;

   private:
    const Backend& backend_;
};

/**
 * C++ construction boundary for backend hooks.
 *
 * Backend factories use this typed builder instead of reaching into the
 * public function-table projection. The table remains an ABI representation;
 * its mutation is isolated here until the breaking ABI removal.
 */
class BackendTableBuilder final {
   public:
    explicit BackendTableBuilder(Backend& backend) : backend_(backend) {}

    void set_init(bool (*function)(Backend*)) noexcept { backend_.vtable.init = function; }
    void set_cleanup(void (*function)(Backend*)) noexcept { backend_.vtable.cleanup = function; }
    void set_compile_module(BackendError (*function)(BackendContext*, const IRModule*)) noexcept {
        backend_.vtable.compile_module = function;
    }
    void set_compile_function(BackendError (*function)(BackendContext*, const IRFunction*)) noexcept {
        backend_.vtable.compile_function = function;
    }
    void set_emit_instruction(BackendError (*function)(BackendContext*, const IRInstruction*)) noexcept {
        backend_.vtable.emit_instruction = function;
    }
    void set_lower_to_machine(BackendError (*function)(BackendContext*, const IRFunction*)) noexcept {
        backend_.vtable.lower_to_machine = function;
    }
    void set_register_allocate(BackendError (*function)(BackendContext*, const IRFunction*)) noexcept {
        backend_.vtable.register_allocate = function;
    }
    void set_finalize_code(BackendError (*function)(BackendContext*)) noexcept {
        backend_.vtable.finalize_code = function;
    }
    void set_emit_prologue(BackendError (*function)(BackendContext*, const IRFunction*)) noexcept {
        backend_.vtable.emit_prologue = function;
    }
    void set_emit_epilogue(BackendError (*function)(BackendContext*, const IRFunction*)) noexcept {
        backend_.vtable.emit_epilogue = function;
    }
    void set_emit_call(BackendError (*function)(BackendContext*, const IRInstruction*)) noexcept {
        backend_.vtable.emit_call = function;
    }
    void set_emit_return(BackendError (*function)(BackendContext*, const IRInstruction*)) noexcept {
        backend_.vtable.emit_return = function;
    }
    void set_print_instruction(void (*function)(const IRInstruction*, FILE*)) noexcept {
        backend_.vtable.print_instruction = function;
    }
    void set_print_function(void (*function)(const IRFunction*, FILE*)) noexcept {
        backend_.vtable.print_function = function;
    }

   private:
    Backend& backend_;
};

CodeBuffer* code_buffer_create_impl(size_t initial_capacity);
void code_buffer_destroy_impl(CodeBuffer* buf);
bool code_buffer_append_impl(CodeBuffer* buf, const void* data, size_t size);
bool code_buffer_emit8_impl(CodeBuffer* buf, uint8_t value);
bool code_buffer_emit16_impl(CodeBuffer* buf, uint16_t value);
bool code_buffer_emit32_impl(CodeBuffer* buf, uint32_t value);
bool code_buffer_emit64_impl(CodeBuffer* buf, uint64_t value);
size_t code_buffer_position_impl(const CodeBuffer* buf);
bool code_buffer_patch32_impl(CodeBuffer* buf, size_t position, uint32_t value);
size_t code_buffer_reserve_impl(CodeBuffer* buf, size_t size);
bool code_buffer_align_impl(CodeBuffer* buf, size_t alignment);
BackendOutput* backend_output_create_impl(BackendOutputFormat format);
void backend_output_destroy_impl(BackendOutput* output);
bool backend_output_add_symbol_impl(BackendOutput* output, const BackendSymbol* sym);
bool backend_output_add_reloc_impl(BackendOutput* output, const BackendReloc* reloc);
bool backend_output_write_file_impl(const BackendOutput* output, const char* path);
bool backend_output_write_impl(const BackendOutput* output, FILE* stream);
BackendOptions backend_options_default_impl(void);
BackendContext* backend_context_create_impl(Backend* backend, TargetMachine* target);
void backend_context_destroy_impl(BackendContext* ctx);
void backend_context_configure_impl(BackendContext* ctx, const BackendOptions* opts);
void backend_context_set_error_impl(BackendContext* ctx, BackendError err, const char* fmt, ...);
void backend_context_clear_error_impl(BackendContext* ctx);
const char* backend_context_error_message_impl(const BackendContext* ctx);
uint32_t backend_context_gen_label_impl(BackendContext* ctx);
const char* backend_name_impl(const Backend* backend);
const char* backend_description_impl(const Backend* backend);
bool backend_supports_format_impl(const Backend* backend, BackendOutputFormat format);
bool backend_has_capability_impl(const Backend* backend, BackendCapability cap);
void backend_destroy_impl(Backend* backend);
BackendError backend_compile_impl(Backend* backend, const IRModule* module, TargetMachine* target,
                                  const BackendOptions* options, BackendOutput** output);
BackendError backend_compile_function_impl(BackendContext* ctx, const IRFunction* func);
BackendError backend_link_impl(Backend* backend, BackendOutput** outputs, size_t count,
                               const char* output_path);
void backend_add_pass_impl(Backend* backend, const BackendPass* pass);
BackendError backend_run_passes_impl(BackendContext* ctx, const IRFunction* func);
void backend_registry_init_impl(void);
void backend_registry_shutdown_impl(void);
bool backend_registry_register_impl(const char* name, TargetArch arch, BackendFactory factory,
                                    const char* description);
bool backend_registry_unregister_impl(const char* name);
Backend* backend_registry_find_impl(const char* name);
Backend* backend_registry_find_for_arch_impl(TargetArch arch);
size_t backend_registry_list_impl(BackendRegistryEntry* entries, size_t max_count);
Backend* backend_registry_get_default_impl(void);
const char* backend_format_name_impl(BackendOutputFormat format);
const char* backend_error_name_impl(BackendError err);
const char* backend_opt_level_name_impl(BackendOptLevel level);
void backend_print_info_impl(const Backend* backend, FILE* out);
void backend_print_stats_impl(const BackendOutput* output, FILE* out);

}  // namespace vj::codegen
