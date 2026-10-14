/**
 * @file test_vm_debug.cpp
 * @brief Unit tests for VM debugger functionality
 * 
 * Tests:
 * - Debugger lifecycle
 * - Breakpoint management
 * - Stack trace generation
 * - Variable inspection
 * - Execution profiling
 * - Memory profiling
 * - Performance counters
 */

// The standalone debugger runner uses a process-exit assertion boundary and
// keeps each debugger scenario as one cohesive fixture.
// NOLINTBEGIN(concurrency-mt-unsafe)
// NOLINTBEGIN(readability-function-size)

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>

#include "vj/vm_debug.hpp"
#include "vj/value.hpp"
#include "vj/vm.hpp"
extern "C" {
#include "vj/bytecode.hpp"
}


// ============================================================================
// Test Macros
// ============================================================================

#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("  Running %s... ", #name); \
    test_##name(); \
    printf("PASSED\n"); \
} while(0)

#define ASSERT_TRUE(expr) \
    do { if (static_cast<bool>(expr) == false) { printf("FAILED at line %d: %s\n", __LINE__, #expr); std::abort(); } } while(0)
#define ASSERT_FALSE(expr) ASSERT_TRUE(!(expr))
#define ASSERT_NULL(expr) ASSERT_TRUE((expr) == nullptr)
#define ASSERT_NOT_NULL(expr) ASSERT_TRUE((expr) != nullptr)
#define ASSERT_EQ(a, b) ASSERT_TRUE((a) == (b))
#define ASSERT_NE(a, b) ASSERT_TRUE((a) != (b))
#define ASSERT_STR_EQ(a, b) ASSERT_TRUE(strcmp((a), (b)) == 0)

namespace {

typedef struct {
    VjVM* vm;
    VjDebugger* dbg;
    BCModule* module;
    BCModule* current_module_override;
    VjFunction function;
    VjClosure closure;
} DebugLocalFixture;

DebugLocalFixture make_debug_local_fixture_with_offset(uint16_t debug_slot, uint32_t code_offset) {
    DebugLocalFixture fixture = {};
    fixture.vm = vj_vm_create();
    fixture.dbg = vj_debugger_create(fixture.vm);
    fixture.module = bc_module_create("debug-local-fixture");

    uint32_t const name_idx = bc_const_add_string(fixture.module, "fixture", 7);
    BCFuncDef const func = {.name_idx = name_idx, .code_offset = code_offset, .code_size = 0,
                            .max_stack = 0, .max_locals = 0, .param_count = 0,
                            .return_type = BC_TYPE_NULL, .flags = 0, .reserved = 0};
    uint32_t const func_idx = bc_func_add(fixture.module, &func);

    for (uint32_t i = 0; i < code_offset; i++) {
        bc_emit_op(fixture.module, BC_NOP);
    }
    bc_emit_op(fixture.module, BC_NOP);
    bc_emit_op(fixture.module, BC_RETURN_VOID);
    bc_debug_add_local(fixture.module, func_idx, "hidden", debug_slot, 0, 2);

    fixture.function = {};
    fixture.function.func_idx = func_idx;
    fixture.function.module = fixture.module;

    fixture.closure = {};
    fixture.closure.function = &fixture.function;

    fixture.vm->current_module = fixture.module;
    fixture.vm->stack.call_stack.frame_count = 1;
    fixture.vm->stack.call_stack.frames[0].closure = &fixture.closure;
    fixture.vm->stack.call_stack.frames[0].slots = fixture.vm->stack.value_stack.values;
    fixture.vm->stack.call_stack.frames[0].ip = fixture.module->code + code_offset + 1;

    fixture.vm->stack.value_stack.values[0] = vj_value_int(7);
    fixture.vm->stack.value_stack.values[1] = vj_value_int(8);
    fixture.vm->stack.value_stack.values[5] = vj_value_int(99);
    fixture.vm->stack.value_stack.top = fixture.vm->stack.value_stack.values + 2;

    return fixture;
}

DebugLocalFixture make_debug_local_fixture(uint16_t debug_slot) {
    return make_debug_local_fixture_with_offset(debug_slot, 0);
}

void destroy_debug_local_fixture(DebugLocalFixture* fixture) {
    if (!fixture) {
        return;
    }

    if (fixture->dbg) {
        vj_debugger_destroy(fixture->dbg);
    }
    if (fixture->module) {
        bc_module_destroy(fixture->module);
    }
    if (fixture->current_module_override) {
        bc_module_destroy(fixture->current_module_override);
    }
    if (fixture->vm) {
        vj_vm_destroy(fixture->vm);
    }
}

DebugLocalFixture make_cross_module_debug_local_fixture(uint16_t actual_slot, uint16_t decoy_slot) {
    DebugLocalFixture fixture = make_debug_local_fixture(actual_slot);
    fixture.current_module_override = bc_module_create("debug-local-decoy");

    uint32_t const name_idx = bc_const_add_string(fixture.current_module_override, "decoy", 5);
    BCFuncDef const func = {.name_idx = name_idx, .code_offset = 0, .code_size = 0,
                            .max_stack = 0, .max_locals = 0, .param_count = 0,
                            .return_type = BC_TYPE_NULL, .flags = 0, .reserved = 0};
    uint32_t const func_idx = bc_func_add(fixture.current_module_override, &func);

    bc_emit_op(fixture.current_module_override, BC_NOP);
    bc_emit_op(fixture.current_module_override, BC_RETURN_VOID);
    bc_debug_add_local(fixture.current_module_override, func_idx, "hidden", decoy_slot, 0, 2);

    fixture.vm->current_module = fixture.current_module_override;
    return fixture;
}

DebugLocalFixture make_zero_name_idx_debug_local_fixture(uint16_t debug_slot) {
    DebugLocalFixture fixture = {};
    fixture.vm = vj_vm_create();
    fixture.dbg = vj_debugger_create(fixture.vm);
    fixture.module = bc_module_create("debug-local-zero-name-idx");

    uint32_t const hidden_idx = bc_const_add_string(fixture.module, "hidden", 6);
    BCFuncDef const func = {.name_idx = hidden_idx, .code_offset = 0, .code_size = 0,
                            .max_stack = 0, .max_locals = 0, .param_count = 0,
                            .return_type = BC_TYPE_NULL, .flags = 0, .reserved = 0};
    uint32_t const func_idx = bc_func_add(fixture.module, &func);

    bc_emit_op(fixture.module, BC_NOP);
    bc_emit_op(fixture.module, BC_RETURN_VOID);
    bc_debug_add_local(fixture.module, func_idx, "hidden", debug_slot, 0, 2);

    fixture.function = {};
    fixture.function.func_idx = func_idx;
    fixture.function.module = fixture.module;

    fixture.closure = {};
    fixture.closure.function = &fixture.function;

    fixture.vm->current_module = fixture.module;
    fixture.vm->stack.call_stack.frame_count = 1;
    fixture.vm->stack.call_stack.frames[0].closure = &fixture.closure;
    fixture.vm->stack.call_stack.frames[0].slots = fixture.vm->stack.value_stack.values;
    fixture.vm->stack.call_stack.frames[0].ip = fixture.module->code + 1;

    fixture.vm->stack.value_stack.values[debug_slot] = vj_value_int(7);
    fixture.vm->stack.value_stack.top = fixture.vm->stack.value_stack.values + debug_slot + 1;

    return fixture;
}

// ============================================================================
// Debugger Lifecycle Tests
// ============================================================================

TEST(debugger_create) {
    VjVM* vm = vj_vm_create();
    ASSERT_NOT_NULL(vm);
    
    VjDebugger* dbg = vj_debugger_create(vm);
    ASSERT_NOT_NULL(dbg);
    ASSERT_EQ(dbg->vm, vm);
    ASSERT_FALSE(dbg->attached);
    ASSERT_FALSE(dbg->paused);
    
    vj_debugger_destroy(dbg);
    vj_vm_destroy(vm);
}

TEST(debugger_create_with_config) {
    VjVM* vm = vj_vm_create();
    ASSERT_NOT_NULL(vm);
    
    VjDebugConfig config = vj_debugger_default_config();
    config.break_on_exception = false;
    config.break_on_uncaught = false;
    config.enable_profiling = true;
    config.enable_mem_profiling = true;
    config.enable_counters = true;
    config.max_stack_frames = 32;
    
    VjDebugger* dbg = vj_debugger_create_with_config(vm, &config);
    ASSERT_NOT_NULL(dbg);
    ASSERT_FALSE(dbg->config.break_on_exception);
    ASSERT_TRUE(dbg->config.enable_profiling);
    ASSERT_EQ(dbg->config.max_stack_frames, (size_t)32);
    ASSERT_NOT_NULL(dbg->exec_profile);
    ASSERT_NOT_NULL(dbg->mem_profile);
    ASSERT_NOT_NULL(dbg->perf_counters);
    
    vj_debugger_destroy(dbg);
    vj_vm_destroy(vm);
}

TEST(debugger_attach_detach) {
    VjVM* vm = vj_vm_create();
    VjDebugger* dbg = vj_debugger_create(vm);
    
    ASSERT_FALSE(dbg->attached);
    ASSERT_FALSE(vm->debug_mode);
    
    // Attach
    bool const attached = vj_debugger_attach(dbg);
    ASSERT_TRUE(attached);
    ASSERT_TRUE(dbg->attached);
    ASSERT_TRUE(vm->debug_mode);
    
    // Detach
    vj_debugger_detach(dbg);
    ASSERT_FALSE(dbg->attached);
    ASSERT_FALSE(vm->debug_mode);
    
    vj_debugger_destroy(dbg);
    vj_vm_destroy(vm);
}

TEST(debugger_default_config) {
    VjDebugConfig const config = vj_debugger_default_config();

    ASSERT_TRUE(config.break_on_exception);
    ASSERT_FALSE(config.break_on_entry);
    ASSERT_TRUE(config.capture_locals);
    ASSERT_FALSE(config.enable_profiling);
    ASSERT_FALSE(config.enable_mem_profiling);
    ASSERT_FALSE(config.enable_counters);
    ASSERT_EQ(config.max_stack_frames, (size_t)64);
}

// ============================================================================
// Breakpoint Management Tests
// ============================================================================

TEST(breakpoint_add_instruction) {
    VjVM* vm = vj_vm_create();
    VjDebugger* dbg = vj_debugger_create(vm);
    
    BCModule module = {};
    VjBreakpoint const* bp = vj_debugger_add_breakpoint_inst(dbg, &module, 42);

    ASSERT_NOT_NULL(bp);
    ASSERT_EQ(bp->type, VJ_BP_INSTRUCTION);
    ASSERT_EQ(bp->state, VJ_BP_ENABLED);
    ASSERT_EQ(bp->location.instruction.module, &module);
    ASSERT_EQ(bp->location.instruction.offset, (size_t)42);
    ASSERT_EQ(bp->hit_count, (uint32_t)0);
    
    vj_debugger_destroy(dbg);
    vj_vm_destroy(vm);
}

TEST(breakpoint_add_line) {
    VjVM* vm = vj_vm_create();
    VjDebugger* dbg = vj_debugger_create(vm);

    VjBreakpoint const* bp = vj_debugger_add_breakpoint_line(dbg, "test.vj", 10);

    ASSERT_NOT_NULL(bp);
    ASSERT_EQ(bp->type, VJ_BP_LINE);
    ASSERT_STR_EQ(bp->location.line.file, "test.vj");
    ASSERT_EQ(bp->location.line.line, (uint32_t)10);
    
    vj_debugger_destroy(dbg);
    vj_vm_destroy(vm);
}

TEST(breakpoint_add_function) {
    VjVM* vm = vj_vm_create();
    VjDebugger* dbg = vj_debugger_create(vm);

    VjBreakpoint const* bp = vj_debugger_add_breakpoint_func(dbg, "my_function");

    ASSERT_NOT_NULL(bp);
    ASSERT_EQ(bp->type, VJ_BP_FUNCTION);
    ASSERT_STR_EQ(bp->location.function.name, "my_function");
    
    vj_debugger_destroy(dbg);
    vj_vm_destroy(vm);
}

TEST(breakpoint_add_conditional) {
    VjVM* vm = vj_vm_create();
    VjDebugger* dbg = vj_debugger_create(vm);
    
    BCModule module = {};
    VjBreakpoint const* bp = vj_debugger_add_breakpoint_cond(dbg, &module, 100, "x > 5");

    ASSERT_NOT_NULL(bp);
    ASSERT_EQ(bp->type, VJ_BP_CONDITIONAL);
    ASSERT_STR_EQ(bp->location.conditional.expression, "x > 5");
    ASSERT_EQ(bp->location.conditional.offset, (size_t)100);
    
    vj_debugger_destroy(dbg);
    vj_vm_destroy(vm);
}

TEST(breakpoint_set_condition_and_eval) {
    VjVM* vm = vj_vm_create();
    VjDebugger* dbg = vj_debugger_create(vm);
    ASSERT_TRUE(vj_debugger_attach(dbg));

    VjBreakpoint const* bp = vj_debugger_add_breakpoint_line(dbg, "fixture.vj", 8);
    ASSERT_NOT_NULL(bp);
    ASSERT_TRUE(vj_debugger_set_breakpoint_condition(dbg, bp->id, "counter == 2"));
    ASSERT_STR_EQ(bp->condition, "counter == 2");

    ASSERT_TRUE(vj_vm_set_global(vm, "counter", vj_value_int(2)));
    VjValue result = vj_value_null();
    ASSERT_TRUE(vj_debugger_eval(dbg, "counter == 2", &result));
    ASSERT_TRUE(vj_is_bool(result));
    ASSERT_TRUE(vj_as_bool(result));

    ASSERT_TRUE(vj_debugger_eval(dbg, "counter > 5", &result));
    ASSERT_TRUE(vj_is_bool(result));
    ASSERT_FALSE(vj_as_bool(result));

    vj_debugger_destroy(dbg);
    vj_vm_destroy(vm);
}

TEST(breakpoint_add_watchpoint) {
    VjVM* vm = vj_vm_create();
    VjDebugger* dbg = vj_debugger_create(vm);

    VjBreakpoint const* bp = vj_debugger_add_watchpoint(dbg, "counter");

    ASSERT_NOT_NULL(bp);
    ASSERT_EQ(bp->type, VJ_BP_WATCHPOINT);
    ASSERT_STR_EQ(bp->location.watchpoint.var_name, "counter");
    
    vj_debugger_destroy(dbg);
    vj_vm_destroy(vm);
}

TEST(breakpoint_remove) {
    VjVM* vm = vj_vm_create();
    VjDebugger* dbg = vj_debugger_create(vm);

    VjBreakpoint const* bp1 = vj_debugger_add_breakpoint_line(dbg, "a.vj", 1);
    VjBreakpoint const* bp2 = vj_debugger_add_breakpoint_line(dbg, "b.vj", 2);
    VjBreakpoint const* bp3 = vj_debugger_add_breakpoint_line(dbg, "c.vj", 3);

    uint32_t const id1 = bp1->id;
    uint32_t const id2 = bp2->id;
    uint32_t const id3 = bp3->id;

    // Remove middle breakpoint
    ASSERT_TRUE(vj_debugger_remove_breakpoint(dbg, id2));
    ASSERT_NULL(vj_debugger_get_breakpoint(dbg, id2));
    ASSERT_NOT_NULL(vj_debugger_get_breakpoint(dbg, id1));
    ASSERT_NOT_NULL(vj_debugger_get_breakpoint(dbg, id3));
    
    // Remove non-existent
    ASSERT_FALSE(vj_debugger_remove_breakpoint(dbg, 9999));
    
    vj_debugger_destroy(dbg);
    vj_vm_destroy(vm);
}

TEST(breakpoint_enable_disable) {
    VjVM* vm = vj_vm_create();
    VjDebugger* dbg = vj_debugger_create(vm);

    VjBreakpoint const* bp = vj_debugger_add_breakpoint_line(dbg, "test.vj", 5);
    ASSERT_EQ(bp->state, VJ_BP_ENABLED);
    
    // Disable
    ASSERT_TRUE(vj_debugger_set_breakpoint_enabled(dbg, bp->id, false));
    ASSERT_EQ(bp->state, VJ_BP_DISABLED);
    
    // Re-enable
    ASSERT_TRUE(vj_debugger_set_breakpoint_enabled(dbg, bp->id, true));
    ASSERT_EQ(bp->state, VJ_BP_ENABLED);
    
    // Invalid ID
    ASSERT_FALSE(vj_debugger_set_breakpoint_enabled(dbg, 9999, false));
    
    vj_debugger_destroy(dbg);
    vj_vm_destroy(vm);
}

TEST(breakpoint_clear_all) {
    VjVM* vm = vj_vm_create();
    VjDebugger* dbg = vj_debugger_create(vm);
    
    vj_debugger_add_breakpoint_line(dbg, "a.vj", 1);
    vj_debugger_add_breakpoint_line(dbg, "b.vj", 2);
    vj_debugger_add_breakpoint_line(dbg, "c.vj", 3);
    
    ASSERT_NOT_NULL(dbg->breakpoints);
    
    vj_debugger_clear_breakpoints(dbg);
    ASSERT_NULL(dbg->breakpoints);
    
    vj_debugger_destroy(dbg);
    vj_vm_destroy(vm);
}

TEST(breakpoint_unique_ids) {
    VjVM* vm = vj_vm_create();
    VjDebugger* dbg = vj_debugger_create(vm);

    VjBreakpoint const* bp1 = vj_debugger_add_breakpoint_line(dbg, "a.vj", 1);
    VjBreakpoint const* bp2 = vj_debugger_add_breakpoint_line(dbg, "b.vj", 2);
    VjBreakpoint const* bp3 = vj_debugger_add_breakpoint_line(dbg, "c.vj", 3);

    // IDs should be unique
    ASSERT_NE(bp1->id, bp2->id);
    ASSERT_NE(bp2->id, bp3->id);
    ASSERT_NE(bp1->id, bp3->id);
    
    // IDs should be sequential
    ASSERT_EQ(bp2->id, bp1->id + 1);
    ASSERT_EQ(bp3->id, bp2->id + 1);
    
    vj_debugger_destroy(dbg);
    vj_vm_destroy(vm);
}

TEST(instruction_breakpoint_uses_frame_module) {
    DebugLocalFixture fixture = make_cross_module_debug_local_fixture(0, 5);

    fixture.vm->ip = fixture.module->code + 1;
    fixture.vm->stack.call_stack.frames[0].ip = fixture.vm->ip;

    VjBreakpoint const* bp = vj_debugger_add_breakpoint_inst(fixture.dbg, fixture.module, 1);
    ASSERT_NOT_NULL(bp);

    ASSERT_TRUE(vj_debugger_attach(fixture.dbg));
    ASSERT_FALSE(fixture.dbg->paused);

    VjDebugAction const action = vj_debugger_notify(
        fixture.dbg, VjDebugEvent::VJ_DEBUG_EVENT_STEP);

    ASSERT_EQ(action, VjDebugAction::VJ_DEBUG_ACTION_CONTINUE);
    ASSERT_TRUE(fixture.dbg->paused);
    ASSERT_EQ(bp->hit_count, (uint32_t)1);

    destroy_debug_local_fixture(&fixture);
}

TEST(instruction_breakpoint_uses_frame_ip) {
    DebugLocalFixture fixture = make_debug_local_fixture(0);

    fixture.vm->ip = fixture.module->code;
    fixture.vm->stack.call_stack.frames[0].ip = fixture.module->code + 1;

    VjBreakpoint const* bp = vj_debugger_add_breakpoint_inst(fixture.dbg, fixture.module, 1);
    ASSERT_NOT_NULL(bp);

    ASSERT_TRUE(vj_debugger_attach(fixture.dbg));
    ASSERT_FALSE(fixture.dbg->paused);

    VjDebugAction const action = vj_debugger_notify(
        fixture.dbg, VjDebugEvent::VJ_DEBUG_EVENT_STEP);

    ASSERT_EQ(action, VjDebugAction::VJ_DEBUG_ACTION_CONTINUE);
    ASSERT_TRUE(fixture.dbg->paused);
    ASSERT_EQ(bp->hit_count, (uint32_t)1);

    destroy_debug_local_fixture(&fixture);
}

// ============================================================================
// Stack Trace Tests
// ============================================================================

TEST(stack_trace_free_null) {
    // Should not crash
    vj_stack_trace_free(nullptr);
}

TEST(stack_trace_print_null) {
    // Should not crash
    vj_stack_trace_print(nullptr, stdout);
}

TEST(stack_trace_to_string_null) {
    char const* s = vj_debug_trace_format(nullptr);
    ASSERT_NULL(s);
}

TEST(stack_trace_get_frame_bounds) {
    VjStackTrace trace = {};
    VjDebugStackFrame frames[3] = {};
    trace.frames = frames;
    trace.frame_count = 3;
    
    ASSERT_NULL(vj_stack_trace_get_frame(&trace, 3));
    ASSERT_NULL(vj_stack_trace_get_frame(&trace, 10));
    ASSERT_NOT_NULL(vj_stack_trace_get_frame(&trace, 0));
    ASSERT_NOT_NULL(vj_stack_trace_get_frame(&trace, 2));
}

// ============================================================================
// Variable Inspection Tests
// ============================================================================

TEST(var_info_free_null) {
    // Should not crash
    vj_var_info_free(nullptr, 0);
}

TEST(value_type_name) {
    ASSERT_STR_EQ(vj_value_type_name(vj_value_null()), "null");
    ASSERT_STR_EQ(vj_value_type_name(vj_value_bool(true)), "bool");
    ASSERT_STR_EQ(vj_value_type_name(vj_value_int(42)), "int");
    ASSERT_STR_EQ(vj_value_type_name(vj_value_double(3.14)), "float");  // Uses "float" for doubles
}

TEST(value_runtime_type_id) {
    ASSERT_EQ(vj_value_runtime_type_id(vj_value_string(vj_string_new("x", 1))), 1U);
    ASSERT_EQ(vj_value_runtime_type_id(vj_value_int(42)), 0x1001U);
    ASSERT_EQ(vj_value_runtime_type_id(vj_value_double(3.14)), 0x1002U);
    ASSERT_EQ(vj_value_runtime_type_id(vj_value_bool(true)), 0x1003U);
    ASSERT_EQ(vj_value_runtime_type_id(vj_value_null()), 0x1005U);
}

TEST(value_format) {
    char* s;
    
    s = vj_value_format(vj_value_null());
    ASSERT_NOT_NULL(s);
    ASSERT_STR_EQ(s, "null");
    free(s);
    
    s = vj_value_format(vj_value_bool(true));
    ASSERT_NOT_NULL(s);
    ASSERT_STR_EQ(s, "true");
    free(s);
    
    s = vj_value_format(vj_value_bool(false));
    ASSERT_NOT_NULL(s);
    ASSERT_STR_EQ(s, "false");
    free(s);
    
    s = vj_value_format(vj_value_int(42));
    ASSERT_NOT_NULL(s);
    ASSERT_STR_EQ(s, "42");
    free(s);
    
    s = vj_value_format(vj_value_int(-100));
    ASSERT_NOT_NULL(s);
    ASSERT_STR_EQ(s, "-100");
    free(s);
}

TEST(debugger_get_var_ignores_out_of_frame_debug_slot) {
    DebugLocalFixture fixture = make_debug_local_fixture(5);

    VjVarInfo info = {};
    ASSERT_TRUE(vj_debugger_get_var(fixture.dbg, "hidden", &info));
    ASSERT_TRUE(vj_is_null(info.value));

    destroy_debug_local_fixture(&fixture);
}

TEST(stack_trace_ignores_out_of_frame_debug_slot) {
    DebugLocalFixture fixture = make_debug_local_fixture(5);

    VjStackTrace* trace = vj_debugger_capture_stack_trace(fixture.dbg);
    ASSERT_NOT_NULL(trace);
    ASSERT_EQ(trace->frame_count, (size_t)1);
    ASSERT_EQ(trace->frames[0].local_count, (size_t)1);
    ASSERT_TRUE(vj_is_null(trace->frames[0].locals[0].value));

    vj_stack_trace_free(trace);
    destroy_debug_local_fixture(&fixture);
}

TEST(debugger_get_var_uses_frame_module_debug_info) {
    DebugLocalFixture fixture = make_cross_module_debug_local_fixture(0, 5);

    VjVarInfo info = {};
    ASSERT_TRUE(vj_debugger_get_var(fixture.dbg, "hidden", &info));
    ASSERT_TRUE(vj_is_int(info.value));
    ASSERT_EQ(vj_as_int(info.value), 7);

    destroy_debug_local_fixture(&fixture);
}

TEST(debugger_get_var_prefers_local_over_global) {
    DebugLocalFixture fixture = make_debug_local_fixture(0);

    ASSERT_TRUE(vj_vm_define_global(fixture.vm, "hidden", vj_value_int(42)));

    VjVarInfo info = {};
    ASSERT_TRUE(vj_debugger_get_var(fixture.dbg, "hidden", &info));
    ASSERT_EQ(info.scope, VJ_VAR_LOCAL);
    ASSERT_TRUE(vj_is_int(info.value));
    ASSERT_EQ(vj_as_int(info.value), 7);

    destroy_debug_local_fixture(&fixture);
}

TEST(stack_trace_uses_frame_module_debug_info) {
    DebugLocalFixture fixture = make_cross_module_debug_local_fixture(0, 5);

    VjStackTrace* trace = vj_debugger_capture_stack_trace(fixture.dbg);
    ASSERT_NOT_NULL(trace);
    ASSERT_EQ(trace->frame_count, (size_t)1);
    ASSERT_EQ(trace->frames[0].module, fixture.module);
    ASSERT_EQ(trace->frames[0].local_count, (size_t)1);
    ASSERT_TRUE(vj_is_int(trace->frames[0].locals[0].value));
    ASSERT_EQ(vj_as_int(trace->frames[0].locals[0].value), 7);

    vj_stack_trace_free(trace);
    destroy_debug_local_fixture(&fixture);
}

TEST(debugger_get_var_uses_function_relative_pc) {
    DebugLocalFixture fixture = make_debug_local_fixture_with_offset(0, 3);

    VjVarInfo info = {};
    ASSERT_TRUE(vj_debugger_get_var(fixture.dbg, "hidden", &info));
    ASSERT_TRUE(vj_is_int(info.value));
    ASSERT_EQ(vj_as_int(info.value), 7);

    destroy_debug_local_fixture(&fixture);
}

TEST(stack_trace_uses_function_relative_pc) {
    DebugLocalFixture fixture = make_debug_local_fixture_with_offset(0, 3);

    VjStackTrace* trace = vj_debugger_capture_stack_trace(fixture.dbg);
    ASSERT_NOT_NULL(trace);
    ASSERT_EQ(trace->frame_count, (size_t)1);
    ASSERT_EQ(trace->frames[0].local_count, (size_t)1);
    ASSERT_TRUE(vj_is_int(trace->frames[0].locals[0].value));
    ASSERT_EQ(vj_as_int(trace->frames[0].locals[0].value), 7);

    vj_stack_trace_free(trace);
    destroy_debug_local_fixture(&fixture);
}

TEST(stack_trace_keeps_local_name_at_constant_zero) {
    DebugLocalFixture fixture = make_zero_name_idx_debug_local_fixture(0);

    VjStackTrace* trace = vj_debugger_capture_stack_trace(fixture.dbg);
    ASSERT_NOT_NULL(trace);
    ASSERT_EQ(trace->frame_count, (size_t)1);
    ASSERT_EQ(trace->frames[0].local_count, (size_t)1);
    ASSERT_NOT_NULL(trace->frames[0].locals[0].name);
    ASSERT_STR_EQ(trace->frames[0].locals[0].name, "hidden");
    ASSERT_TRUE(vj_is_int(trace->frames[0].locals[0].value));
    ASSERT_EQ(vj_as_int(trace->frames[0].locals[0].value), 7);

    vj_stack_trace_free(trace);
    destroy_debug_local_fixture(&fixture);
}

// Historical bug class: local-debug suppression once dropped the active-frame
// local when the debug-local name lived at constant-pool index 0.
TEST(debugger_get_var_keeps_local_name_at_constant_zero) {
    DebugLocalFixture fixture = make_zero_name_idx_debug_local_fixture(0);

    VjVarInfo info = {};
    ASSERT_TRUE(vj_debugger_get_var(fixture.dbg, "hidden", &info));
    ASSERT_NOT_NULL(info.name);
    ASSERT_STR_EQ(info.name, "hidden");
    ASSERT_EQ(info.scope, VJ_VAR_LOCAL);
    ASSERT_TRUE(vj_is_int(info.value));
    ASSERT_EQ(vj_as_int(info.value), 7);

    destroy_debug_local_fixture(&fixture);
}

TEST(debugger_get_locals_at_keeps_local_name_at_constant_zero) {
    DebugLocalFixture fixture = make_zero_name_idx_debug_local_fixture(0);

    size_t count = 0;
    VjVarInfo* locals = vj_debugger_get_locals_at(fixture.dbg, 0, &count);
    ASSERT_NOT_NULL(locals);
    ASSERT_EQ(count, (size_t)1);
    ASSERT_NOT_NULL(locals[0].name);
    ASSERT_STR_EQ(locals[0].name, "hidden");
    ASSERT_EQ(locals[0].scope, VJ_VAR_LOCAL);
    ASSERT_TRUE(vj_is_int(locals[0].value));
    ASSERT_EQ(vj_as_int(locals[0].value), 7);

    vj_var_info_free(locals, count);
    destroy_debug_local_fixture(&fixture);
}

// ============================================================================
// Execution Profile Tests
// ============================================================================

TEST(exec_profile_create_destroy) {
    VjExecProfile* profile = vj_exec_profile_create();
    ASSERT_NOT_NULL(profile);
    ASSERT_NOT_NULL(profile->functions);
    ASSERT_EQ(profile->function_count, (size_t)0);
    
    vj_exec_profile_destroy(profile);
}

TEST(exec_profile_reset) {
    VjExecProfile* profile = vj_exec_profile_create();
    
    // Record some data
    vj_exec_profile_record_instruction(profile, 10, 1000);
    profile->enabled = true;
    vj_exec_profile_record_call(profile, "test_func", 5000);
    
    // Reset
    vj_exec_profile_reset(profile);
    ASSERT_EQ(profile->function_count, (size_t)0);
    ASSERT_EQ(profile->opcode_stats[10].execution_count, (uint64_t)0);
    
    vj_exec_profile_destroy(profile);
}

TEST(exec_profile_record_instruction) {
    VjExecProfile* profile = vj_exec_profile_create();
    profile->enabled = true;
    
    vj_exec_profile_record_instruction(profile, 42, 100);
    vj_exec_profile_record_instruction(profile, 42, 200);
    vj_exec_profile_record_instruction(profile, 42, 150);

    VjInstructionProfile const* ip = &profile->opcode_stats[42];
    ASSERT_EQ(ip->execution_count, (uint64_t)3);
    ASSERT_EQ(ip->total_time_ns, (uint64_t)450);
    ASSERT_EQ(ip->min_time_ns, (uint64_t)100);
    ASSERT_EQ(ip->max_time_ns, (uint64_t)200);
    
    vj_exec_profile_destroy(profile);
}

TEST(exec_profile_record_call) {
    VjExecProfile* profile = vj_exec_profile_create();
    profile->enabled = true;
    
    vj_exec_profile_record_call(profile, "func1", 1000);
    vj_exec_profile_record_call(profile, "func2", 2000);
    vj_exec_profile_record_call(profile, "func1", 1500);
    
    ASSERT_EQ(profile->function_count, (size_t)2);
    
    // Find func1
    VjFunctionProfile const* fp = nullptr;
    for (size_t i = 0; i < profile->function_count; i++) {
        if (strcmp(profile->functions[i].name, "func1") == 0) {
            fp = &profile->functions[i];
            break;
        }
    }
    ASSERT_NOT_NULL(fp);
    ASSERT_EQ(fp->call_count, (uint64_t)2);
    ASSERT_EQ(fp->total_time_ns, (uint64_t)2500);
    
    vj_exec_profile_destroy(profile);
}

TEST(exec_profile_disabled) {
    VjExecProfile* profile = vj_exec_profile_create();
    profile->enabled = false;
    
    vj_exec_profile_record_instruction(profile, 10, 100);
    vj_exec_profile_record_call(profile, "test", 1000);
    
    // Nothing should be recorded
    ASSERT_EQ(profile->opcode_stats[10].execution_count, (uint64_t)0);
    ASSERT_EQ(profile->function_count, (size_t)0);
    
    vj_exec_profile_destroy(profile);
}

// ============================================================================
// Memory Profile Tests
// ============================================================================

TEST(mem_profile_create_destroy) {
    VjMemProfile* profile = vj_mem_profile_create();
    ASSERT_NOT_NULL(profile);
    ASSERT_EQ(profile->current_bytes, (size_t)0);
    ASSERT_EQ(profile->peak_bytes, (size_t)0);
    
    vj_mem_profile_destroy(profile);
}

TEST(mem_profile_record_alloc_free) {
    VjMemProfile* profile = vj_mem_profile_create();
    profile->enabled = true;

    int dummy1;
    int dummy2;

    vj_mem_profile_record_alloc(profile, &dummy1, 100, VJ_ALLOC_STRING);
    ASSERT_EQ(profile->current_bytes, (size_t)100);
    ASSERT_EQ(profile->total_allocated, (size_t)100);
    
    vj_mem_profile_record_alloc(profile, &dummy2, 200, VJ_ALLOC_ARRAY);
    ASSERT_EQ(profile->current_bytes, (size_t)300);
    ASSERT_EQ(profile->peak_bytes, (size_t)300);
    
    vj_mem_profile_record_free(profile, &dummy1, 100);
    ASSERT_EQ(profile->current_bytes, (size_t)200);
    ASSERT_EQ(profile->peak_bytes, (size_t)300); // Peak unchanged
    ASSERT_EQ(profile->total_freed, (size_t)100);
    
    vj_mem_profile_destroy(profile);
}

TEST(mem_profile_by_type) {
    VjMemProfile* profile = vj_mem_profile_create();
    profile->enabled = true;

    int dummy1;
    int dummy2;
    int dummy3;

    vj_mem_profile_record_alloc(profile, &dummy1, 50, VJ_ALLOC_STRING);
    vj_mem_profile_record_alloc(profile, &dummy2, 100, VJ_ALLOC_STRING);
    vj_mem_profile_record_alloc(profile, &dummy3, 200, VJ_ALLOC_ARRAY);
    
    ASSERT_EQ(profile->by_type[VJ_ALLOC_STRING].count, (size_t)2);
    ASSERT_EQ(profile->by_type[VJ_ALLOC_STRING].bytes, (size_t)150);
    ASSERT_EQ(profile->by_type[VJ_ALLOC_ARRAY].count, (size_t)1);
    ASSERT_EQ(profile->by_type[VJ_ALLOC_ARRAY].bytes, (size_t)200);
    
    vj_mem_profile_destroy(profile);
}

TEST(mem_profile_gc_stats) {
    VjMemProfile* profile = vj_mem_profile_create();
    profile->enabled = true;
    
    vj_mem_profile_record_gc(profile, 1000000, 500);
    vj_mem_profile_record_gc(profile, 2000000, 800);
    
    ASSERT_EQ(profile->gc_count, (uint64_t)2);
    ASSERT_EQ(profile->gc_total_time_ns, (uint64_t)3000000);
    ASSERT_EQ(profile->gc_max_time_ns, (uint64_t)2000000);
    ASSERT_EQ(profile->gc_total_freed, (size_t)1300);
    
    vj_mem_profile_destroy(profile);
}

TEST(mem_profile_reset) {
    VjMemProfile* profile = vj_mem_profile_create();
    profile->enabled = true;
    
    int dummy;
    vj_mem_profile_record_alloc(profile, &dummy, 100, VJ_ALLOC_OBJECT);
    vj_mem_profile_record_gc(profile, 1000, 50);
    
    vj_mem_profile_reset(profile);
    
    ASSERT_EQ(profile->current_bytes, (size_t)0);
    ASSERT_EQ(profile->gc_count, (uint64_t)0);
    
    vj_mem_profile_destroy(profile);
}

// ============================================================================
// Performance Counters Tests
// ============================================================================

TEST(perf_counters_create_destroy) {
    VjPerfCounters* counters = vj_perf_counters_create();
    ASSERT_NOT_NULL(counters);
    ASSERT_EQ(counters->instructions_total, (uint64_t)0);
    
    vj_perf_counters_destroy(counters);
}

TEST(perf_counters_reset) {
    VjPerfCounters* counters = vj_perf_counters_create();
    counters->instructions_total = 1000;
    counters->branches_taken = 100;
    
    vj_perf_counters_reset(counters);
    
    ASSERT_EQ(counters->instructions_total, (uint64_t)0);
    ASSERT_EQ(counters->branches_taken, (uint64_t)0);
    
    vj_perf_counters_destroy(counters);
}

TEST(perf_counters_ips) {
    VjPerfCounters counters = {};
    
    counters.instructions_total = 1000000;
    counters.elapsed_time_ns = 1000000000; // 1 second
    
    double ips = vj_perf_counters_get_ips(&counters);
    ASSERT_TRUE(ips > 999000 && ips < 1001000); // ~1M IPS
    
    // Zero time
    counters.elapsed_time_ns = 0;
    ips = vj_perf_counters_get_ips(&counters);
    ASSERT_EQ(ips, 0.0);
}

// ============================================================================
// Utility Function Tests
// ============================================================================

TEST(debug_event_name) {
    ASSERT_STR_EQ(vj_debug_event_name(VjDebugEvent::VJ_DEBUG_EVENT_BREAKPOINT), "breakpoint");
    ASSERT_STR_EQ(vj_debug_event_name(VjDebugEvent::VJ_DEBUG_EVENT_STEP), "step");
    ASSERT_STR_EQ(vj_debug_event_name(VjDebugEvent::VJ_DEBUG_EVENT_EXCEPTION), "exception");
    ASSERT_STR_EQ(vj_debug_event_name(VjDebugEvent::VJ_DEBUG_EVENT_CALL), "call");
    ASSERT_STR_EQ(vj_debug_event_name(VjDebugEvent::VJ_DEBUG_EVENT_RETURN), "return");
}

TEST(debug_action_name) {
    ASSERT_STR_EQ(vj_debug_action_name(VjDebugAction::VJ_DEBUG_ACTION_CONTINUE), "continue");
    ASSERT_STR_EQ(vj_debug_action_name(VjDebugAction::VJ_DEBUG_ACTION_STEP_INTO), "step_into");
    ASSERT_STR_EQ(vj_debug_action_name(VjDebugAction::VJ_DEBUG_ACTION_STEP_OVER), "step_over");
    ASSERT_STR_EQ(vj_debug_action_name(VjDebugAction::VJ_DEBUG_ACTION_STEP_OUT), "step_out");
    ASSERT_STR_EQ(vj_debug_action_name(VjDebugAction::VJ_DEBUG_ACTION_STOP), "stop");
}

TEST(breakpoint_type_name) {
    ASSERT_STR_EQ(vj_breakpoint_type_name(VJ_BP_INSTRUCTION), "instruction");
    ASSERT_STR_EQ(vj_breakpoint_type_name(VJ_BP_LINE), "line");
    ASSERT_STR_EQ(vj_breakpoint_type_name(VJ_BP_FUNCTION), "function");
    ASSERT_STR_EQ(vj_breakpoint_type_name(VJ_BP_CONDITIONAL), "conditional");
    ASSERT_STR_EQ(vj_breakpoint_type_name(VJ_BP_WATCHPOINT), "watchpoint");
}

TEST(alloc_type_name) {
    ASSERT_STR_EQ(vj_alloc_type_name(VJ_ALLOC_STRING), "string");
    ASSERT_STR_EQ(vj_alloc_type_name(VJ_ALLOC_ARRAY), "array");
    ASSERT_STR_EQ(vj_alloc_type_name(VJ_ALLOC_OBJECT), "object");
    ASSERT_STR_EQ(vj_alloc_type_name(VJ_ALLOC_FUNCTION), "function");
    ASSERT_STR_EQ(vj_alloc_type_name(VJ_ALLOC_CLOSURE), "closure");
    ASSERT_STR_EQ(vj_alloc_type_name(VJ_ALLOC_UPVALUE), "upvalue");
    ASSERT_STR_EQ(vj_alloc_type_name(VJ_ALLOC_OTHER), "other");
}

// ============================================================================
// Event Callback Tests
// ============================================================================

int callback_count = 0;
VjDebugEvent last_event = VjDebugEvent::VJ_DEBUG_EVENT_STEP;

VjDebugAction test_callback(VjDebugger* dbg, VjDebugEvent event, void* user_data) {
    (void)dbg;
    callback_count++;
    last_event = event;
    int const* expected = (int*)user_data;
    if (expected && *expected == 42) {
        return VjDebugAction::VJ_DEBUG_ACTION_STOP;
    }
    return VjDebugAction::VJ_DEBUG_ACTION_CONTINUE;
}

TEST(debugger_callback) {
    VjVM* vm = vj_vm_create();
    VjDebugger* dbg = vj_debugger_create(vm);
    
    int user_data = 42;
    vj_debugger_set_callback(dbg, test_callback, &user_data);
    
    ASSERT_EQ(dbg->callback, test_callback);
    ASSERT_EQ(dbg->callback_data, &user_data);
    
    callback_count = 0;
    vj_debugger_attach(dbg);

    VjDebugAction const action = vj_debugger_notify(
        dbg, VjDebugEvent::VJ_DEBUG_EVENT_MODULE_LOAD);
    ASSERT_EQ(callback_count, 1);
    ASSERT_EQ(last_event, VjDebugEvent::VJ_DEBUG_EVENT_MODULE_LOAD);
    ASSERT_EQ(action, VjDebugAction::VJ_DEBUG_ACTION_STOP);
    
    vj_debugger_destroy(dbg);
    vj_vm_destroy(vm);
}

TEST(debugger_notify_not_attached) {
    VjVM* vm = vj_vm_create();
    VjDebugger* dbg = vj_debugger_create(vm);
    
    // Not attached - should return CONTINUE
    VjDebugAction const action = vj_debugger_notify(
        dbg, VjDebugEvent::VJ_DEBUG_EVENT_STEP);
    ASSERT_EQ(action, VjDebugAction::VJ_DEBUG_ACTION_CONTINUE);
    
    vj_debugger_destroy(dbg);
    vj_vm_destroy(vm);
}

// ============================================================================
// Debugger Control Tests
// ============================================================================

TEST(debugger_pause) {
    VjVM* vm = vj_vm_create();
    VjDebugger* dbg = vj_debugger_create(vm);
    
    ASSERT_FALSE(vj_debugger_is_paused(dbg));
    
    vj_debugger_pause(dbg);
    ASSERT_TRUE(dbg->pause_requested);
    
    vj_debugger_destroy(dbg);
    vj_vm_destroy(vm);
}

TEST(debugger_stop) {
    VjVM* vm = vj_vm_create();
    VjDebugger* dbg = vj_debugger_create(vm);
    
    vj_debugger_attach(dbg);
    ASSERT_FALSE(dbg->paused);
    
    vj_debugger_stop(dbg);
    ASSERT_TRUE(dbg->cancel_requested);
    
    vj_debugger_destroy(dbg);
    vj_vm_destroy(vm);
}

// ============================================================================
// Profiling Control Tests
// ============================================================================

TEST(debugger_set_exec_profiling) {
    VjVM* vm = vj_vm_create();
    VjDebugger* dbg = vj_debugger_create(vm);
    
    ASSERT_NULL(dbg->exec_profile);
    
    vj_debugger_set_exec_profiling(dbg, true);
    ASSERT_NOT_NULL(dbg->exec_profile);
    ASSERT_TRUE(dbg->exec_profile->enabled);
    
    vj_debugger_set_exec_profiling(dbg, false);
    ASSERT_FALSE(dbg->exec_profile->enabled);
    
    vj_debugger_destroy(dbg);
    vj_vm_destroy(vm);
}

TEST(debugger_set_mem_profiling) {
    VjVM* vm = vj_vm_create();
    VjDebugger* dbg = vj_debugger_create(vm);
    
    ASSERT_NULL(dbg->mem_profile);
    
    vj_debugger_set_mem_profiling(dbg, true);
    ASSERT_NOT_NULL(dbg->mem_profile);
    ASSERT_TRUE(dbg->mem_profile->enabled);
    
    vj_debugger_set_mem_profiling(dbg, false);
    ASSERT_FALSE(dbg->mem_profile->enabled);
    
    vj_debugger_destroy(dbg);
    vj_vm_destroy(vm);
}

TEST(debugger_set_perf_counters) {
    VjVM* vm = vj_vm_create();
    VjDebugger* dbg = vj_debugger_create(vm);
    
    ASSERT_NULL(dbg->perf_counters);
    
    vj_debugger_set_perf_counters(dbg, true);
    ASSERT_NOT_NULL(dbg->perf_counters);
    ASSERT_TRUE(dbg->perf_counters->enabled);
    
    vj_debugger_set_perf_counters(dbg, false);
    ASSERT_FALSE(dbg->perf_counters->enabled);
    
    vj_debugger_destroy(dbg);
    vj_vm_destroy(vm);
}

// ============================================================================
// Main Test Runner
// ============================================================================

} // namespace

int main(void) {
    printf("\n=== VM Debugger Tests ===\n\n");
    
    printf("Debugger Lifecycle:\n");
    RUN_TEST(debugger_create);
    RUN_TEST(debugger_create_with_config);
    RUN_TEST(debugger_attach_detach);
    RUN_TEST(debugger_default_config);
    
    printf("\nBreakpoint Management:\n");
    RUN_TEST(breakpoint_add_instruction);
    RUN_TEST(breakpoint_add_line);
    RUN_TEST(breakpoint_add_function);
    RUN_TEST(breakpoint_add_conditional);
    RUN_TEST(breakpoint_set_condition_and_eval);
    RUN_TEST(breakpoint_add_watchpoint);
    RUN_TEST(breakpoint_remove);
    RUN_TEST(breakpoint_enable_disable);
    RUN_TEST(breakpoint_clear_all);
    RUN_TEST(breakpoint_unique_ids);
    RUN_TEST(instruction_breakpoint_uses_frame_module);
    RUN_TEST(instruction_breakpoint_uses_frame_ip);
    
    printf("\nStack Trace:\n");
    RUN_TEST(stack_trace_free_null);
    RUN_TEST(stack_trace_print_null);
    RUN_TEST(stack_trace_to_string_null);
    RUN_TEST(stack_trace_get_frame_bounds);
    
    printf("\nVariable Inspection:\n");
    RUN_TEST(var_info_free_null);
    RUN_TEST(value_type_name);
    RUN_TEST(value_runtime_type_id);
    RUN_TEST(value_format);
    RUN_TEST(debugger_get_var_ignores_out_of_frame_debug_slot);
    RUN_TEST(stack_trace_ignores_out_of_frame_debug_slot);
    RUN_TEST(debugger_get_var_uses_frame_module_debug_info);
    RUN_TEST(debugger_get_var_prefers_local_over_global);
    RUN_TEST(stack_trace_uses_frame_module_debug_info);
    RUN_TEST(debugger_get_var_uses_function_relative_pc);
    RUN_TEST(stack_trace_uses_function_relative_pc);
    RUN_TEST(stack_trace_keeps_local_name_at_constant_zero);
    RUN_TEST(debugger_get_var_keeps_local_name_at_constant_zero);
    RUN_TEST(debugger_get_locals_at_keeps_local_name_at_constant_zero);

    printf("\nExecution Profiling:\n");
    RUN_TEST(exec_profile_create_destroy);
    RUN_TEST(exec_profile_reset);
    RUN_TEST(exec_profile_record_instruction);
    RUN_TEST(exec_profile_record_call);
    RUN_TEST(exec_profile_disabled);
    
    printf("\nMemory Profiling:\n");
    RUN_TEST(mem_profile_create_destroy);
    RUN_TEST(mem_profile_record_alloc_free);
    RUN_TEST(mem_profile_by_type);
    RUN_TEST(mem_profile_gc_stats);
    RUN_TEST(mem_profile_reset);
    
    printf("\nPerformance Counters:\n");
    RUN_TEST(perf_counters_create_destroy);
    RUN_TEST(perf_counters_reset);
    RUN_TEST(perf_counters_ips);
    
    printf("\nUtility Functions:\n");
    RUN_TEST(debug_event_name);
    RUN_TEST(debug_action_name);
    RUN_TEST(breakpoint_type_name);
    RUN_TEST(alloc_type_name);
    
    printf("\nEvent Callbacks:\n");
    RUN_TEST(debugger_callback);
    RUN_TEST(debugger_notify_not_attached);
    
    printf("\nDebugger Control:\n");
    RUN_TEST(debugger_pause);
    RUN_TEST(debugger_stop);
    
    printf("\nProfiling Control:\n");
    RUN_TEST(debugger_set_exec_profiling);
    RUN_TEST(debugger_set_mem_profiling);
    RUN_TEST(debugger_set_perf_counters);
    
    printf("\n=== All tests passed! ===\n\n");
    
    return 0;
}

// NOLINTEND(readability-function-size)
// NOLINTEND(concurrency-mt-unsafe)
