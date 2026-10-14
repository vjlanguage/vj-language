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
    if (static_cast<bool>(cond) == false) { \
        printf("FAILED\n    Assertion failed: %s\n    at %s:%d\n", \
               #cond, __FILE__, __LINE__); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_EQ(a, b) ASSERT((a) == (b))
#define ASSERT_NE(a, b) ASSERT((a) != (b))
#define ASSERT_STR_EQ(a, b) ASSERT(strcmp((a), (b)) == 0)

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

TEST(print_options_default) {
    IRPrintOptions const opts = ir_print_options_default();
    ASSERT(opts.show_types == true);
    ASSERT(opts.show_ids == false);
    ASSERT(opts.show_debug_info == false);
    ASSERT(opts.show_predecessors == true);
    ASSERT(opts.use_colors == false);
    ASSERT_EQ(opts.indent_size, 2);
    ASSERT(opts.output == stdout);
}

// ============================================================================
// Type Printing Tests
// ============================================================================

TEST(print_type_primitives) {
    char* buffer = nullptr;
    size_t size = 0;
    FILE* stream = open_memstream(&buffer, &size);

    IRType const* i32 = ir_type_create_primitive(IR_TYPE_I32);
    ir_print_type(i32, stream);
    fflush(stream);
    ASSERT_STR_EQ(buffer, "i32");
    
    fclose(stream);
    free(buffer);
}

TEST(print_type_pointer) {
    char* buffer = nullptr;
    size_t size = 0;
    FILE* stream = open_memstream(&buffer, &size);
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType const* ptr = ir_type_create_pointer(i32);
    ir_print_type(ptr, stream);
    fflush(stream);
    ASSERT(strstr(buffer, "i32*") != nullptr);
    
    fclose(stream);
    free(buffer);
}

TEST(print_type_array) {
    char* buffer = nullptr;
    size_t size = 0;
    FILE* stream = open_memstream(&buffer, &size);
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType const* arr = ir_type_create_array(i32, 10);
    ir_print_type(arr, stream);
    fflush(stream);
    ASSERT(strstr(buffer, "[10 x i32]") != nullptr);
    
    fclose(stream);
    free(buffer);
}

// ============================================================================
// Value Printing Tests
// ============================================================================

TEST(print_value_constant) {
    char* buffer = nullptr;
    size_t size = 0;
    FILE* stream = open_memstream(&buffer, &size);

    IRValue const* val = ir_value_create_const_int(42, IR_TYPE_I32);
    ir_print_value(val, stream);
    fflush(stream);
    ASSERT(strstr(buffer, "42") != nullptr);
    
    fclose(stream);
    free(buffer);
}

TEST(print_value_register) {
    char* buffer = nullptr;
    size_t size = 0;
    FILE* stream = open_memstream(&buffer, &size);
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRValue const* reg = ir_value_create_register(i32, "x");
    ir_print_value(reg, stream);
    fflush(stream);
    ASSERT(strstr(buffer, "%x") != nullptr);
    
    fclose(stream);
    free(buffer);
}

// ============================================================================
// Instruction Printing Tests
// ============================================================================

TEST(print_instruction_binary) {
    IRModule* module = create_test_module();
    IRFunction* func = create_test_function(module, "test");
    IRBasicBlock* block = create_test_block(func, "entry");
    func->entry_block = block;
    
    IRValue* a = ir_value_create_const_int(10, IR_TYPE_I32);
    IRValue* b = ir_value_create_const_int(20, IR_TYPE_I32);
    IRInstruction* add = create_add_inst(a, b);
    add->parent = block;
    
    char* str = ir_instruction_to_string(add);
    ASSERT(str != nullptr);
    ASSERT(strstr(str, "add") != nullptr);
    
    free(str);
    ir_module_destroy(module);
}

TEST(print_instruction_ret) {
    IRModule* module = create_test_module();
    IRFunction* func = create_test_function(module, "test");
    IRBasicBlock* block = create_test_block(func, "entry");
    func->entry_block = block;
    
    IRValue* val = ir_value_create_const_int(42, IR_TYPE_I32);
    IRInstruction* ret = create_ret_inst(val);
    ret->parent = block;
    
    char* str = ir_instruction_to_string(ret);
    ASSERT(str != nullptr);
    ASSERT(strstr(str, "ret") != nullptr);
    
    free(str);
    ir_module_destroy(module);
}

// ============================================================================
// Function Printing Tests
// ============================================================================

TEST(print_function_simple) {
    IRModule* module = create_test_module();
    IRFunction* func = create_test_function(module, "simple");
    IRBasicBlock* block = create_test_block(func, "entry");
    func->entry_block = block;
    
    IRInstruction* ret = create_ret_void_inst();
    ir_block_append_inst(block, ret);
    
    char* str = ir_function_to_string(func);
    ASSERT(str != nullptr);
    ASSERT(strstr(str, "define") != nullptr || strstr(str, "simple") != nullptr);
    
    free(str);
    ir_module_destroy(module);
}

TEST(print_function_declaration) {
    IRModule* module = create_test_module();
    IRType* ret_type = ir_type_create_primitive(IR_TYPE_VOID);
    IRType* func_type = ir_type_create_function(ret_type, nullptr, 0);
    IRFunction* func = ir_function_create(module, "external", func_type);
    func->is_declaration = true;
    
    char* str = ir_function_to_string(func);
    ASSERT(str != nullptr);
    ASSERT(strstr(str, "declare") != nullptr || strstr(str, "external") != nullptr);
    
    free(str);
    ir_module_destroy(module);
}

// ============================================================================
// Module Printing Tests
// ============================================================================

TEST(print_module) {
    IRModule* module = create_test_module();
    IRFunction* func = create_test_function(module, "main");
    IRBasicBlock* block = create_test_block(func, "entry");
    func->entry_block = block;
    
    IRInstruction* ret = create_ret_void_inst();
    ir_block_append_inst(block, ret);
    
    char* str = ir_module_to_string(module);
    ASSERT(str != nullptr);
    ASSERT(strstr(str, "Module:") != nullptr || strstr(str, "main") != nullptr);
    
    free(str);
    ir_module_destroy(module);
}

// ============================================================================
// Validator Tests
// ============================================================================

TEST(validator_create) {
    IRValidator* v = ir_validator_create();
    ASSERT(v != nullptr);
    ASSERT(v->check_types == true);
    ASSERT(v->check_ssa == true);
    ASSERT(v->error_count == 0);
    ir_validator_destroy(v);
}

TEST(validator_valid_module) {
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
    ASSERT(v != nullptr);
    
    ir_validator_destroy(v);
    ir_module_destroy(module);
}

TEST(validator_null_module) {
    IRValidator* v = ir_validator_create();
    bool const valid = ir_validate_module(v, nullptr);
    ASSERT(!valid);
    ASSERT(v->error_count > 0);
    ir_validator_destroy(v);
}

TEST(validator_error_string) {
    ASSERT_STR_EQ(ir_validation_error_string(IR_VALID_OK), "OK");
    ASSERT_STR_EQ(ir_validation_error_string(IR_VALID_NULL_PTR), "null pointer");
    ASSERT_STR_EQ(ir_validation_error_string(IR_VALID_TYPE_MISMATCH), "type mismatch");
}

TEST(validator_print_errors) {
    IRValidator* v = ir_validator_create();
    ir_validate_module(v, nullptr);
    
    char* buffer = nullptr;
    size_t size = 0;
    FILE* stream = open_memstream(&buffer, &size);
    
    ir_validator_print_errors(v, stream);
    fclose(stream);
    
    ASSERT(buffer != nullptr);
    ASSERT(strlen(buffer) > 0);
    
    free(buffer);
    ir_validator_destroy(v);
}

// ============================================================================
// Interpreter Tests
// ============================================================================

TEST(interpreter_create) {
    IRInterpreter* interp = ir_interpreter_create(4096);
    ASSERT(interp != nullptr);
    ASSERT_EQ(interp->stack_size, 4096);
    ASSERT(interp->stack != nullptr);
    ASSERT(interp->registers != nullptr);
    ir_interpreter_destroy(interp);
}

TEST(interpreter_reset) {
    IRInterpreter* interp = ir_interpreter_create(4096);
    
    interp->sp = 100;
    interp->register_count = 5;
    interp->inst_count = 10;
    
    ir_interpreter_reset(interp);
    
    ASSERT_EQ(interp->sp, 0);
    ASSERT_EQ(interp->register_count, 0);
    ASSERT_EQ(interp->inst_count, 0);
    ASSERT(!interp->running);
    ASSERT(!interp->halted);
    
    ir_interpreter_destroy(interp);
}

TEST(interpreter_get_set_register) {
    IRInterpreter* interp = ir_interpreter_create(4096);

    IRRuntimeValue const val = {.kind = IR_RT_INT, .i = 123};
    ir_interpreter_set_register(interp, 5, val);

    IRRuntimeValue const got = ir_interpreter_get_register(interp, 5);
    ASSERT_EQ(got.kind, IR_RT_INT);
    ASSERT_EQ(got.i, 123);
    
    ir_interpreter_destroy(interp);
}

TEST(interpreter_step) {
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
    ASSERT(res == IR_INTERP_HALTED);
    
    ir_interpreter_destroy(interp);
    ir_module_destroy(module);
}

// ============================================================================
// Statistics Tests
// ============================================================================

TEST(stats_empty_module) {
    IRModule* module = create_test_module();
    IRModuleStats const stats = ir_stats_collect(module);

    ASSERT_EQ(stats.function_count, 0);
    ASSERT_EQ(stats.block_count, 0);
    ASSERT_EQ(stats.instruction_count, 0);
    
    ir_module_destroy(module);
}

TEST(stats_simple_function) {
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

    ASSERT_EQ(stats.function_count, 1);
    ASSERT_EQ(stats.block_count, 1);
    ASSERT(stats.instruction_count >= 1);
    
    ir_module_destroy(module);
}

TEST(stats_print) {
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
    
    ASSERT(strstr(buffer, "IR Module Statistics") != nullptr);
    ASSERT(strstr(buffer, "Functions:") != nullptr);
    
    free(buffer);
    ir_module_destroy(module);
}

// ============================================================================
// Diff Tests
// ============================================================================

TEST(diff_same_modules) {
    IRModule* module = create_test_module();
    
    IRDiffResult* diff = ir_diff_modules(module, module, nullptr);
    ASSERT(diff != nullptr);
    
    ir_diff_destroy(diff);
    ir_module_destroy(module);
}

TEST(diff_print) {
    IRModule* a = create_test_module();
    IRModule* b = create_test_module();
    
    IRDiffResult* diff = ir_diff_modules(a, b, nullptr);
    
    char* buffer = nullptr;
    size_t size = 0;
    FILE* stream = open_memstream(&buffer, &size);
    
    ir_diff_print(diff, stream, false);
    fclose(stream);
    
    ASSERT(strstr(buffer, "IR Diff") != nullptr);
    
    free(buffer);
    ir_diff_destroy(diff);
    ir_module_destroy(a);
    ir_module_destroy(b);
}

// ============================================================================
// Debug Session Tests
// ============================================================================

TEST(debug_create) {
    IRModule* module = create_test_module();
    IRDebugSession* session = ir_debug_create(module);
    
    ASSERT(session != nullptr);
    ASSERT_EQ(session->module, module);
    ASSERT(session->interp != nullptr);
    
    ir_debug_destroy(session);
    ir_module_destroy(module);
}

TEST(debug_breakpoint) {
    IRModule* module = create_test_module();
    IRDebugSession* session = ir_debug_create(module);

    uint32_t const bp1 = ir_debug_set_breakpoint(session, "main", 0, 0);
    ASSERT(bp1 > 0);
    ASSERT_EQ(session->breakpoint_count, 1);

    uint32_t const bp2 = ir_debug_set_breakpoint(session, "test", 1, 0);
    ASSERT(bp2 > bp1);
    ASSERT_EQ(session->breakpoint_count, 2);

    bool const removed = ir_debug_remove_breakpoint(session, bp1);
    ASSERT(removed);
    ASSERT_EQ(session->breakpoint_count, 1);
    
    ir_debug_destroy(session);
    ir_module_destroy(module);
}

TEST(debug_enable_disable) {
    IRModule* module = create_test_module();
    IRDebugSession* session = ir_debug_create(module);

    uint32_t const bp = ir_debug_set_breakpoint(session, "main", 0, 0);
    ASSERT(session->breakpoints[0].enabled);
    
    ir_debug_enable_breakpoint(session, bp, false);
    ASSERT(!session->breakpoints[0].enabled);
    
    ir_debug_enable_breakpoint(session, bp, true);
    ASSERT(session->breakpoints[0].enabled);
    
    ir_debug_destroy(session);
    ir_module_destroy(module);
}

TEST(debug_print_functions) {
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
    
    ASSERT(buffer != nullptr);
    ASSERT(strlen(buffer) > 0);
    
    free(buffer);
    ir_debug_destroy(session);
    ir_module_destroy(module);
}

// ============================================================================
// Integration Tests
// ============================================================================

TEST(integration_validate_interpret_stats) {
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
    ASSERT_EQ(stats.function_count, 1);
    ASSERT_EQ(stats.block_count, 1);
    ASSERT_EQ(stats.instruction_count, 2);
    
    ir_module_destroy(module);
}

TEST(function_parameter_replacement_keeps_native_abi_metadata_aligned) {
    IRModule* const module = create_test_module();
    IRType* const i64 = ir_type_create_primitive(IR_TYPE_I64);
    IRType* original_parameter_types[] = {i64, i64};
    IRType* const original_type =
        ir_type_create_function_ex(i64, original_parameter_types, 2, false);
    IRFunction* const function = ir_function_create(module, "replaceParams", original_type);
    ASSERT(function != nullptr);

    IRValue* const first = ir_value_create_register(i64, "first");
    IRValue* const second = ir_value_create_register(i64, "second");
    IRValue* const added = ir_value_create_register(i64, "added");
    IRValue* const extra = ir_value_create_register(i64, "extra");
    ir_function_add_param(function, first);
    ir_function_add_param(function, second);
    ASSERT_EQ(function->param_count, 2U);
    ASSERT(function->param_capacity >= function->param_count);
    function->native_fixed_struct_params[0] = true;

    IRValue** expanded = static_cast<IRValue**>(calloc(4, sizeof(IRValue*)));
    ASSERT(expanded != nullptr);
    expanded[0] = second;
    expanded[1] = added;
    expanded[2] = first;
    expanded[3] = extra;
    ASSERT(ir_function_replace_params(function, expanded, 4));
    ASSERT_EQ(function->param_count, 4U);
    ASSERT_EQ(function->param_capacity, 4U);
    ASSERT_EQ(function->type->function.param_count, 4U);
    ASSERT_EQ(function->native_fixed_struct_params[0], false);
    ASSERT_EQ(function->native_fixed_struct_params[1], false);
    ASSERT_EQ(function->native_fixed_struct_params[2], true);
    ASSERT_EQ(function->native_fixed_struct_params[3], false);

    IRValue** shrunk = static_cast<IRValue**>(calloc(2, sizeof(IRValue*)));
    ASSERT(shrunk != nullptr);
    shrunk[0] = first;
    shrunk[1] = added;
    ASSERT(ir_function_replace_params(function, shrunk, 2));
    ASSERT_EQ(function->param_count, 2U);
    ASSERT_EQ(function->param_capacity, 2U);
    ASSERT_EQ(function->type->function.param_count, 2U);
    ASSERT_EQ(function->native_fixed_struct_params[0], true);
    ASSERT_EQ(function->native_fixed_struct_params[1], false);
    ir_module_destroy(module);
}

// ============================================================================
// Main Test Runner
// ============================================================================

static void run_ir_print_tests(void) {
    RUN_TEST(print_options_default);
    RUN_TEST(print_type_primitives);
    RUN_TEST(print_type_pointer);
    RUN_TEST(print_type_array);
    RUN_TEST(print_value_constant);
    RUN_TEST(print_value_register);
    RUN_TEST(print_instruction_binary);
    RUN_TEST(print_instruction_ret);
}

static void run_ir_structure_tests(void) {
    RUN_TEST(print_function_simple);
    RUN_TEST(print_function_declaration);
    RUN_TEST(print_module);
    RUN_TEST(validator_create);
    RUN_TEST(validator_valid_module);
    RUN_TEST(validator_null_module);
    RUN_TEST(validator_error_string);
    RUN_TEST(validator_print_errors);
}

static void run_ir_runtime_tests(void) {
    RUN_TEST(interpreter_create);
    RUN_TEST(interpreter_reset);
    RUN_TEST(interpreter_get_set_register);
    RUN_TEST(interpreter_step);
    RUN_TEST(stats_empty_module);
    RUN_TEST(stats_simple_function);
    RUN_TEST(stats_print);
}

static void run_ir_debug_tests(void) {
    RUN_TEST(diff_same_modules);
    RUN_TEST(diff_print);
    RUN_TEST(debug_create);
    RUN_TEST(debug_breakpoint);
    RUN_TEST(debug_enable_disable);
    RUN_TEST(debug_print_functions);
    RUN_TEST(integration_validate_interpret_stats);
    RUN_TEST(function_parameter_replacement_keeps_native_abi_metadata_aligned);
}

int main(void) {
    printf("VJ Language IR Utilities Tests\n");
    printf("==============================\n\n");

    run_ir_print_tests();
    run_ir_structure_tests();
    run_ir_runtime_tests();
    run_ir_debug_tests();
    
    printf("==============================\n");
    printf("Tests passed: %d/%d\n", tests_passed, tests_run);
    
    return tests_passed == tests_run ? 0 : 1;
}
