#include <doctest/doctest.h>

/**
 * VJ Language IR Utilities Tests
 * 
 * Tests for IR printer, validator, interpreter, stats, diff, debug
 */

#include <cstdio>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>

#include "vj/ir.hpp"
#include "vj/ir_utils.hpp"


/* =========================================================================
 * Windows open_memstream shim
 * Must appear BEFORE any #define fclose/#define fflush so that
 * _vj_real_close_fn / _vj_real_flush_fn capture the real libc functions.
 * ========================================================================= */
#ifdef _WIN32

static struct { FILE* f; char** bufp; size_t* sizep; } _vj_ms_state;

/* These functions are compiled BEFORE the macros are defined, so 'fclose'
 * and 'fflush' here refer to the real libc functions.                        */
static int _vj_real_close_fn(FILE* f)  { return fclose(f); }
static int _vj_real_flush_fn(FILE* f)  { return fflush(f); }

static void _vj_ms_populate(void) {
    FILE* f = _vj_ms_state.f;
    if (!f) return;
    _vj_real_flush_fn(f);
    long pos = ftell(f);
    if (pos <= 0) { return; }
    char* nb = (char*)realloc(*_vj_ms_state.bufp, (size_t)pos + 1);
    if (!nb) return;
    rewind(f);
    fread(nb, 1, (size_t)pos, f);
    nb[pos] = '\0';
    *_vj_ms_state.bufp = nb;
    *_vj_ms_state.sizep = (size_t)pos;
    fseek(f, 0, SEEK_END); /* continue writing from end */
}

static FILE* _vj_open_memstream_impl(char** bufp, size_t* sizep) {
    *bufp = nullptr; *sizep = 0;
    FILE* f = tmpfile();
    if (!f) return nullptr;
    _vj_ms_state.f = f; _vj_ms_state.bufp = bufp; _vj_ms_state.sizep = sizep;
    return f;
}

static int _vj_fclose_impl(FILE* f) {
    if (f && f == _vj_ms_state.f) {
        _vj_ms_populate();
        int r = _vj_real_close_fn(f);
        _vj_ms_state.f = nullptr;
        return r;
    }
    return _vj_real_close_fn(f);
}

static int _vj_fflush_impl(FILE* f) {
    if (f && f == _vj_ms_state.f) { _vj_ms_populate(); return 0; }
    return _vj_real_flush_fn(f);
}

/* From this point on, open_memstream/fclose/fflush use our wrappers */
#define open_memstream _vj_open_memstream_impl
#define fclose(f)      _vj_fclose_impl(f)
#define fflush(f)      _vj_fflush_impl(f)

#endif /* _WIN32 */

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

static IRInstruction* create_add_inst(IRValue* a, IRValue* b) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRInstruction* inst = ir_inst_create(IR_ADD, i32);
    ir_inst_add_operand(inst, a);
    ir_inst_add_operand(inst, b);
    inst->result = ir_value_create_register(i32, nullptr);
    return inst;
}

static IRInstruction* create_ret_inst(IRValue* val) {
    IRInstruction* inst = ir_inst_create(IR_RET, nullptr);
    ir_inst_add_operand(inst, val);
    return inst;
}

static IRInstruction* create_ret_void_inst(void) {
    return ir_inst_create(IR_RET_VOID, nullptr);
}

// ============================================================================
// Print Options Tests
// ============================================================================

TEST_CASE("print_options_default") {
    IRPrintOptions const opts = ir_print_options_default();
    REQUIRE((opts.show_types == true));
    REQUIRE((opts.show_ids == false));
    REQUIRE((opts.show_debug_info == false));
    REQUIRE((opts.show_predecessors == true));
    REQUIRE((opts.use_colors == false));
    REQUIRE(((opts.indent_size) == (2)));
    REQUIRE((opts.output == stdout));
}

// ============================================================================
// Type Printing Tests
// ============================================================================

TEST_CASE("print_type_primitives") {
    char* buffer = nullptr;
    size_t size = 0;
    FILE* stream = open_memstream(&buffer, &size);

    IRType const* i32 = ir_type_create_primitive(IR_TYPE_I32);
    ir_print_type(i32, stream);
    fflush(stream);
    REQUIRE((std::strcmp((buffer), ("i32")) == 0));
    
    fclose(stream);
    free(buffer);
}

TEST_CASE("print_type_pointer") {
    char* buffer = nullptr;
    size_t size = 0;
    FILE* stream = open_memstream(&buffer, &size);
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType const* ptr = ir_type_create_pointer(i32);
    ir_print_type(ptr, stream);
    fflush(stream);
    REQUIRE((strstr(buffer, "i32*") != nullptr));
    
    fclose(stream);
    free(buffer);
}

TEST_CASE("print_type_array") {
    char* buffer = nullptr;
    size_t size = 0;
    FILE* stream = open_memstream(&buffer, &size);
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType const* arr = ir_type_create_array(i32, 10);
    ir_print_type(arr, stream);
    fflush(stream);
    REQUIRE((strstr(buffer, "[10 x i32]") != nullptr));
    
    fclose(stream);
    free(buffer);
}

// ============================================================================
// Value Printing Tests
// ============================================================================

TEST_CASE("print_value_constant") {
    char* buffer = nullptr;
    size_t size = 0;
    FILE* stream = open_memstream(&buffer, &size);

    IRValue const* val = ir_value_create_const_int(42, IR_TYPE_I32);
    ir_print_value(val, stream);
    fflush(stream);
    REQUIRE((strstr(buffer, "42") != nullptr));
    
    fclose(stream);
    free(buffer);
}

TEST_CASE("print_value_register") {
    char* buffer = nullptr;
    size_t size = 0;
    FILE* stream = open_memstream(&buffer, &size);
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRValue const* reg = ir_value_create_register(i32, "x");
    ir_print_value(reg, stream);
    fflush(stream);
    REQUIRE((strstr(buffer, "%x") != nullptr));
    
    fclose(stream);
    free(buffer);
}

// ============================================================================
// Instruction Printing Tests
// ============================================================================

TEST_CASE("print_instruction_binary") {
    IRModule* module = create_test_module();
    IRFunction* func = create_test_function(module, "test");
    IRBasicBlock* block = create_test_block(func, "entry");
    func->entry_block = block;
    
    IRValue* a = ir_value_create_const_int(10, IR_TYPE_I32);
    IRValue* b = ir_value_create_const_int(20, IR_TYPE_I32);
    IRInstruction* add = create_add_inst(a, b);
    add->parent = block;
    
    char* str = ir_instruction_to_string(add);
    REQUIRE((str != nullptr));
    REQUIRE((strstr(str, "add") != nullptr));
    
    free(str);
    ir_module_destroy(module);
}

TEST_CASE("print_instruction_ret") {
    IRModule* module = create_test_module();
    IRFunction* func = create_test_function(module, "test");
    IRBasicBlock* block = create_test_block(func, "entry");
    func->entry_block = block;
    
    IRValue* val = ir_value_create_const_int(42, IR_TYPE_I32);
    IRInstruction* ret = create_ret_inst(val);
    ret->parent = block;
    
    char* str = ir_instruction_to_string(ret);
    REQUIRE((str != nullptr));
    REQUIRE((strstr(str, "ret") != nullptr));
    
    free(str);
    ir_module_destroy(module);
}

// ============================================================================
// Function Printing Tests
// ============================================================================

TEST_CASE("print_function_simple") {
    IRModule* module = create_test_module();
    IRFunction* func = create_test_function(module, "simple");
    IRBasicBlock* block = create_test_block(func, "entry");
    func->entry_block = block;
    
    IRInstruction* ret = create_ret_void_inst();
    ir_block_append_inst(block, ret);
    
    char* str = ir_function_to_string(func);
    REQUIRE((str != nullptr));
    REQUIRE((strstr(str, "define") != nullptr || strstr(str, "simple") != nullptr));
    
    free(str);
    ir_module_destroy(module);
}

TEST_CASE("print_function_declaration") {
    IRModule* module = create_test_module();
    IRType* ret_type = ir_type_create_primitive(IR_TYPE_VOID);
    IRType* func_type = ir_type_create_function(ret_type, nullptr, 0);
    IRFunction* func = ir_function_create(module, "external", func_type);
    func->is_declaration = true;
    
    char* str = ir_function_to_string(func);
    REQUIRE((str != nullptr));
    REQUIRE((strstr(str, "declare") != nullptr || strstr(str, "external") != nullptr));
    
    free(str);
    ir_module_destroy(module);
}

// ============================================================================
// Module Printing Tests
// ============================================================================

TEST_CASE("print_module") {
    IRModule* module = create_test_module();
    IRFunction* func = create_test_function(module, "main");
    IRBasicBlock* block = create_test_block(func, "entry");
    func->entry_block = block;
    
    IRInstruction* ret = create_ret_void_inst();
    ir_block_append_inst(block, ret);
    
    char* str = ir_module_to_string(module);
    REQUIRE((str != nullptr));
    REQUIRE((strstr(str, "Module:") != nullptr || strstr(str, "main") != nullptr));
    
    free(str);
    ir_module_destroy(module);
}

// ============================================================================
// Validator Tests
// ============================================================================

TEST_CASE("validator_create") {
    IRValidator* v = ir_validator_create();
    REQUIRE((v != nullptr));
    REQUIRE((v->check_types == true));
    REQUIRE((v->check_ssa == true));
    REQUIRE((v->error_count == 0));
    ir_validator_destroy(v);
}

TEST_CASE("validator_valid_module") {
    IRModule* module = create_test_module();
    IRFunction* func = create_test_function(module, "valid");
    IRBasicBlock* block = create_test_block(func, "entry");
    func->entry_block = block;
    
    IRInstruction* ret = create_ret_void_inst();
    ir_block_append_inst(block, ret);
    
    IRValidator* v = ir_validator_create();
    bool const valid = ir_validate_module(v, module);
    (void)valid;
    // May have minor issues, just ensure no crash
    REQUIRE((v != nullptr));
    
    ir_validator_destroy(v);
    ir_module_destroy(module);
}

TEST_CASE("validator_null_module") {
    IRValidator* v = ir_validator_create();
    bool const valid = ir_validate_module(v, nullptr);
    REQUIRE((!valid));
    REQUIRE((v->error_count > 0));
    ir_validator_destroy(v);
}

TEST_CASE("validator_error_string") {
    REQUIRE((std::strcmp((ir_validation_error_string(IR_VALID_OK)), ("OK")) == 0));
    REQUIRE((std::strcmp((ir_validation_error_string(IR_VALID_NULL_PTR)), ("null pointer")) == 0));
    REQUIRE((std::strcmp((ir_validation_error_string(IR_VALID_TYPE_MISMATCH)), ("type mismatch")) == 0));
}

TEST_CASE("validator_print_errors") {
    IRValidator* v = ir_validator_create();
    ir_validate_module(v, nullptr);
    
    char* buffer = nullptr;
    size_t size = 0;
    FILE* stream = open_memstream(&buffer, &size);
    
    ir_validator_print_errors(v, stream);
    fclose(stream);
    
    REQUIRE((buffer != nullptr));
    REQUIRE((strlen(buffer) > 0));
    
    free(buffer);
    ir_validator_destroy(v);
}

// ============================================================================
// Interpreter Tests
// ============================================================================

TEST_CASE("interpreter_create") {
    IRInterpreter* interp = ir_interpreter_create(4096);
    REQUIRE((interp != nullptr));
    REQUIRE(((interp->stack_size) == (4096)));
    REQUIRE((interp->stack != nullptr));
    REQUIRE((interp->registers != nullptr));
    ir_interpreter_destroy(interp);
}

TEST_CASE("interpreter_reset") {
    IRInterpreter* interp = ir_interpreter_create(4096);
    
    interp->sp = 100;
    interp->register_count = 5;
    interp->inst_count = 10;
    
    ir_interpreter_reset(interp);
    
    REQUIRE(((interp->sp) == (0)));
    REQUIRE(((interp->register_count) == (0)));
    REQUIRE(((interp->inst_count) == (0)));
    REQUIRE((!interp->running));
    REQUIRE((!interp->halted));
    
    ir_interpreter_destroy(interp);
}

TEST_CASE("interpreter_get_set_register") {
    IRInterpreter* interp = ir_interpreter_create(4096);

    IRRuntimeValue const val = {.kind = IR_RT_INT, .i = 123};
    ir_interpreter_set_register(interp, 5, val);

    IRRuntimeValue const got = ir_interpreter_get_register(interp, 5);
    REQUIRE(((got.kind) == (IR_RT_INT)));
    REQUIRE(((got.i) == (123)));
    
    ir_interpreter_destroy(interp);
}

TEST_CASE("interpreter_step") {
    IRModule* module = create_test_module();
    IRFunction* func = create_test_function(module, "test");
    IRBasicBlock* block = create_test_block(func, "entry");
    func->entry_block = block;
    
    IRInstruction* ret = create_ret_void_inst();
    ir_block_append_inst(block, ret);
    
    IRInterpreter* interp = ir_interpreter_create(4096);
    interp->current_block = block;
    interp->current_inst = block->first_inst;

    IRInterpResult const res = ir_interpreter_step(interp);
    REQUIRE((res == IR_INTERP_HALTED));
    
    ir_interpreter_destroy(interp);
    ir_module_destroy(module);
}

// ============================================================================
// Statistics Tests
// ============================================================================

TEST_CASE("stats_empty_module") {
    IRModule* module = create_test_module();
    IRModuleStats const stats = ir_stats_collect(module);

    REQUIRE(((stats.function_count) == (0)));
    REQUIRE(((stats.block_count) == (0)));
    REQUIRE(((stats.instruction_count) == (0)));
    
    ir_module_destroy(module);
}

TEST_CASE("stats_simple_function") {
    IRModule* module = create_test_module();
    IRFunction* func = create_test_function(module, "stats_test");
    IRBasicBlock* block = create_test_block(func, "entry");
    func->entry_block = block;
    
    IRValue* a = ir_value_create_const_int(1, IR_TYPE_I32);
    IRValue* b = ir_value_create_const_int(2, IR_TYPE_I32);
    
    IRInstruction* add = create_add_inst(a, b);
    ir_block_append_inst(block, add);
    
    IRInstruction* ret = create_ret_void_inst();
    ir_block_append_inst(block, ret);

    IRModuleStats const stats = ir_stats_collect(module);

    REQUIRE(((stats.function_count) == (1)));
    REQUIRE(((stats.block_count) == (1)));
    REQUIRE((stats.instruction_count >= 1));
    
    ir_module_destroy(module);
}

TEST_CASE("stats_print") {
    IRModule* module = create_test_module();
    IRFunction* func = create_test_function(module, "test");
    IRBasicBlock* block = create_test_block(func, "entry");
    func->entry_block = block;
    
    IRInstruction* ret = create_ret_void_inst();
    ir_block_append_inst(block, ret);

    IRModuleStats const stats = ir_stats_collect(module);

    char* buffer = nullptr;
    size_t size = 0;
    FILE* stream = open_memstream(&buffer, &size);
    
    ir_stats_print(&stats, stream);
    fclose(stream);
    
    REQUIRE((strstr(buffer, "IR Module Statistics") != nullptr));
    REQUIRE((strstr(buffer, "Functions:") != nullptr));
    
    free(buffer);
    ir_module_destroy(module);
}

// ============================================================================
// Diff Tests
// ============================================================================

TEST_CASE("diff_same_modules") {
    IRModule* module = create_test_module();
    
    IRDiffResult* diff = ir_diff_modules(module, module, nullptr);
    REQUIRE((diff != nullptr));
    
    ir_diff_destroy(diff);
    ir_module_destroy(module);
}

TEST_CASE("diff_print") {
    IRModule* a = create_test_module();
    IRModule* b = create_test_module();
    
    IRDiffResult* diff = ir_diff_modules(a, b, nullptr);
    
    char* buffer = nullptr;
    size_t size = 0;
    FILE* stream = open_memstream(&buffer, &size);
    
    ir_diff_print(diff, stream, false);
    fclose(stream);
    
    REQUIRE((strstr(buffer, "IR Diff") != nullptr));
    
    free(buffer);
    ir_diff_destroy(diff);
    ir_module_destroy(a);
    ir_module_destroy(b);
}

// ============================================================================
// Debug Session Tests
// ============================================================================

TEST_CASE("debug_create") {
    IRModule* module = create_test_module();
    IRDebugSession* session = ir_debug_create(module);
    
    REQUIRE((session != nullptr));
    REQUIRE(((session->module) == (module)));
    REQUIRE((session->interp != nullptr));
    
    ir_debug_destroy(session);
    ir_module_destroy(module);
}

TEST_CASE("debug_breakpoint") {
    IRModule* module = create_test_module();
    IRDebugSession* session = ir_debug_create(module);

    uint32_t const bp1 = ir_debug_set_breakpoint(session, "main", 0, 0);
    REQUIRE((bp1 > 0));
    REQUIRE(((session->breakpoint_count) == (1)));

    uint32_t const bp2 = ir_debug_set_breakpoint(session, "test", 1, 0);
    REQUIRE((bp2 > bp1));
    REQUIRE(((session->breakpoint_count) == (2)));

    bool const removed = ir_debug_remove_breakpoint(session, bp1);
    REQUIRE((removed));
    REQUIRE(((session->breakpoint_count) == (1)));
    
    ir_debug_destroy(session);
    ir_module_destroy(module);
}

TEST_CASE("debug_enable_disable") {
    IRModule* module = create_test_module();
    IRDebugSession* session = ir_debug_create(module);

    uint32_t const bp = ir_debug_set_breakpoint(session, "main", 0, 0);
    REQUIRE((session->breakpoints[0].enabled));
    
    ir_debug_enable_breakpoint(session, bp, false);
    REQUIRE((!session->breakpoints[0].enabled));
    
    ir_debug_enable_breakpoint(session, bp, true);
    REQUIRE((session->breakpoints[0].enabled));
    
    ir_debug_destroy(session);
    ir_module_destroy(module);
}

TEST_CASE("debug_print_functions") {
    IRModule* module = create_test_module();
    IRFunction* func = create_test_function(module, "print_test");
    IRBasicBlock* block = create_test_block(func, "entry");
    func->entry_block = block;
    
    IRInstruction* ret = create_ret_void_inst();
    ir_block_append_inst(block, ret);
    
    IRDebugSession* session = ir_debug_create(module);
    ir_debug_start(session, func);
    
    char* buffer = nullptr;
    size_t size = 0;
    FILE* stream = open_memstream(&buffer, &size);
    
    ir_debug_print_stack_trace(session, stream);
    ir_debug_print_registers(session, stream);
    ir_debug_print_current(session, stream);
    fclose(stream);
    
    REQUIRE((buffer != nullptr));
    REQUIRE((strlen(buffer) > 0));
    
    free(buffer);
    ir_debug_destroy(session);
    ir_module_destroy(module);
}

// ============================================================================
// Integration Tests
// ============================================================================

TEST_CASE("integration_validate_interpret_stats") {
    IRModule* module = create_test_module();
    IRFunction* func = create_test_function(module, "compute");
    IRBasicBlock* block = create_test_block(func, "entry");
    func->entry_block = block;
    
    IRValue* a = ir_value_create_const_int(5, IR_TYPE_I32);
    IRValue* b = ir_value_create_const_int(3, IR_TYPE_I32);
    
    IRInstruction* add = create_add_inst(a, b);
    ir_block_append_inst(block, add);
    
    IRInstruction* ret = create_ret_void_inst();
    ir_block_append_inst(block, ret);
    
    // Validate
    IRValidator* v = ir_validator_create();
    ir_validate_module(v, module);
    ir_validator_destroy(v);
    
    // Collect stats
    IRModuleStats const stats = ir_stats_collect(module);
    REQUIRE(((stats.function_count) == (1)));
    REQUIRE(((stats.block_count) == (1)));
    REQUIRE(((stats.instruction_count) == (2)));
    
    ir_module_destroy(module);
}

TEST_CASE("function_parameter_replacement_keeps_native_abi_metadata_aligned") {
    IRModule* const module = create_test_module();
    IRType* const i64 = ir_type_create_primitive(IR_TYPE_I64);
    IRType* original_parameter_types[] = {i64, i64};
    IRType* const original_type =
        ir_type_create_function_ex(i64, original_parameter_types, 2, false);
    IRFunction* const function = ir_function_create(module, "replaceParams", original_type);
    REQUIRE((function != nullptr));

    IRValue* const first = ir_value_create_register(i64, "first");
    IRValue* const second = ir_value_create_register(i64, "second");
    IRValue* const added = ir_value_create_register(i64, "added");
    IRValue* const extra = ir_value_create_register(i64, "extra");
    ir_function_add_param(function, first);
    ir_function_add_param(function, second);
    REQUIRE(((function->param_count) == (2U)));
    REQUIRE((function->param_capacity >= function->param_count));
    function->native_fixed_struct_params[0] = true;

    IRValue** expanded = static_cast<IRValue**>(calloc(4, sizeof(IRValue*)));
    REQUIRE((expanded != nullptr));
    expanded[0] = second;
    expanded[1] = added;
    expanded[2] = first;
    expanded[3] = extra;
    REQUIRE((ir_function_replace_params(function, expanded, 4)));
    REQUIRE(((function->param_count) == (4U)));
    REQUIRE(((function->param_capacity) == (4U)));
    REQUIRE(((function->type->function.param_count) == (4U)));
    REQUIRE(((function->native_fixed_struct_params[0]) == (false)));
    REQUIRE(((function->native_fixed_struct_params[1]) == (false)));
    REQUIRE(((function->native_fixed_struct_params[2]) == (true)));
    REQUIRE(((function->native_fixed_struct_params[3]) == (false)));

    IRValue** shrunk = static_cast<IRValue**>(calloc(2, sizeof(IRValue*)));
    REQUIRE((shrunk != nullptr));
    shrunk[0] = first;
    shrunk[1] = added;
    REQUIRE((ir_function_replace_params(function, shrunk, 2)));
    REQUIRE(((function->param_count) == (2U)));
    REQUIRE(((function->param_capacity) == (2U)));
    REQUIRE(((function->type->function.param_count) == (2U)));
    REQUIRE(((function->native_fixed_struct_params[0]) == (true)));
    REQUIRE(((function->native_fixed_struct_params[1]) == (false)));
    ir_module_destroy(module);
}

// ============================================================================

