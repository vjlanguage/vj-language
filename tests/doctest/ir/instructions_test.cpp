#include "vj/ir.hpp"
#include "vj/cfg.hpp"
#include <doctest/doctest.h>

#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>

class IRCaseTimeout {
public:
    IRCaseTimeout() : watchdog_([this](std::stop_token stop) {
        std::unique_lock lock(mutex_);
        changed_.wait_for(lock, stop, std::chrono::seconds(5), [] { return false; });
        if (!stop.stop_requested()) std::_Exit(124);
    }) {}

    ~IRCaseTimeout() {
        watchdog_.request_stop();
        changed_.notify_all();
    }

private:
    std::mutex mutex_;
    std::condition_variable_any changed_;
    std::jthread watchdog_;
};

// ============================================================================
// Module and Function Tests
// ============================================================================

TEST_CASE_FIXTURE(IRCaseTimeout, "module_creation") {
    IRModule* module = ir_module_create("test_module");
    REQUIRE_MESSAGE(((module) != nullptr), "Module should be created");
    REQUIRE_MESSAGE(((strcmp(module->name, "test_module")) == (0)), "Module name should match");
    REQUIRE_MESSAGE(((module->function_count) == (0)), "New module should have no functions");
    ir_module_destroy(module);
}

TEST_CASE_FIXTURE(IRCaseTimeout, "function_creation") {
    IRModule* module = ir_module_create("test");
    
    IRType* return_type = ir_type_create_primitive(IR_TYPE_I32);
    IRType* param_types[] = {
        ir_type_create_primitive(IR_TYPE_I32),
        ir_type_create_primitive(IR_TYPE_I32)
    };
    IRType* func_type = ir_type_create_function(return_type, param_types, 2);

    IRFunction const* func = ir_function_create(module, "add", func_type);
    REQUIRE_MESSAGE(((func) != nullptr), "Function should be created");
    REQUIRE_MESSAGE(((strcmp(func->name, "add")) == (0)), "Function name should match");
    REQUIRE_MESSAGE(((module->function_count) == (1)), "Module should have one function");
    
    ir_module_destroy(module);
}

TEST_CASE_FIXTURE(IRCaseTimeout, "basic_block_creation") {
    IRModule* module = ir_module_create("test");
    IRType* func_type = ir_type_create_function(
        ir_type_create_primitive(IR_TYPE_VOID), nullptr, 0);
    IRFunction* func = ir_function_create(module, "test_func", func_type);

    IRBasicBlock const* bb1 = ir_block_create(func, "entry");
    REQUIRE_MESSAGE(((bb1) != nullptr), "Basic block should be created");
    REQUIRE_MESSAGE(((strcmp(bb1->name, "entry")) == (0)), "Block name should match");
    REQUIRE_MESSAGE(((func->block_count) == (1)), "Function should have one block");
    
    (void)ir_block_create(func, "exit");  // Unused but needed for count check
    REQUIRE_MESSAGE(((func->block_count) == (2)), "Function should have two blocks");
    
    ir_module_destroy(module);
}

// ============================================================================
// Type System Tests
// ============================================================================

TEST_CASE_FIXTURE(IRCaseTimeout, "primitive_types") {
    IRType* i32_type = ir_type_create_primitive(IR_TYPE_I32);
    REQUIRE_MESSAGE(((i32_type) != nullptr), "i32 type should be created");
    REQUIRE_MESSAGE(((i32_type->kind) == (IR_TYPE_I32)), "Type kind should be i32");
    
    IRType* f64_type = ir_type_create_primitive(IR_TYPE_F64);
    REQUIRE_MESSAGE(((f64_type->kind) == (IR_TYPE_F64)), "Type kind should be f64");
    
    free(i32_type);
    free(f64_type);
}

TEST_CASE_FIXTURE(IRCaseTimeout, "pointer_type") {
    IRType* i32_type = ir_type_create_primitive(IR_TYPE_I32);
    IRType* ptr_type = ir_type_create_pointer(i32_type);
    
    REQUIRE_MESSAGE(((ptr_type) != nullptr), "Pointer type should be created");
    REQUIRE_MESSAGE(((ptr_type->kind) == (IR_TYPE_PTR)), "Type kind should be pointer");
    REQUIRE_MESSAGE(((ptr_type->pointer.pointee_type) == (i32_type)), "Pointee type should match");
    
    free(ptr_type);
    free(i32_type);
}

TEST_CASE_FIXTURE(IRCaseTimeout, "array_type") {
    IRType* i32_type = ir_type_create_primitive(IR_TYPE_I32);
    IRType* arr_type = ir_type_create_array(i32_type, 10);
    
    REQUIRE_MESSAGE(((arr_type) != nullptr), "Array type should be created");
    REQUIRE_MESSAGE(((arr_type->kind) == (IR_TYPE_ARRAY)), "Type kind should be array");
    REQUIRE_MESSAGE(((arr_type->array.element_type) == (i32_type)), "Element type should match");
    REQUIRE_MESSAGE(((arr_type->array.length) == (10)), "Array length should be 10");
    
    free(arr_type);
    free(i32_type);
}

TEST_CASE_FIXTURE(IRCaseTimeout, "function_type") {
    IRType* return_type = ir_type_create_primitive(IR_TYPE_I32);
    IRType* params[] = {
        ir_type_create_primitive(IR_TYPE_I32),
        ir_type_create_primitive(IR_TYPE_F64)
    };
    
    IRType* func_type = ir_type_create_function(return_type, params, 2);
    
    REQUIRE_MESSAGE(((func_type) != nullptr), "Function type should be created");
    REQUIRE_MESSAGE(((func_type->kind) == (IR_TYPE_FUNCTION)), "Type kind should be function");
    REQUIRE_MESSAGE(((func_type->function.return_type) == (return_type)), "Return type should match");
    REQUIRE_MESSAGE(((func_type->function.param_count) == (2)), "Parameter count should be 2");
    
    free(reinterpret_cast<void*>(func_type->function.param_types));
    free(func_type);
    free(params[0]);
    free(params[1]);
    free(return_type);
}

// ============================================================================
// Value Tests
// ============================================================================

TEST_CASE_FIXTURE(IRCaseTimeout, "constant_values") {
    IRValue* int_const = ir_value_create_const_int(42, IR_TYPE_I32);
    REQUIRE_MESSAGE(((int_const) != nullptr), "Integer constant should be created");
    REQUIRE_MESSAGE(((int_const->kind) == (IR_VALUE_CONSTANT)), "Value kind should be constant");
    REQUIRE_MESSAGE(((int_const->constant.i) == (42)), "Constant value should be 42");
    
    IRValue* float_const = ir_value_create_const_float(3.14, IR_TYPE_F64);
    REQUIRE_MESSAGE(((float_const->kind) == (IR_VALUE_CONSTANT)), "Float constant should be constant");
    
    IRValue* str_const = ir_value_create_const_string("hello");
    REQUIRE_MESSAGE(((str_const->kind) == (IR_VALUE_CONSTANT)), "String constant should be constant");
    REQUIRE_MESSAGE(((strcmp(str_const->constant.str, "hello")) == (0)), "String value should match");
    REQUIRE_MESSAGE(((str_const->constant.str_len) == (5)), "String length should be tracked");

    const char binary_str[] = {'a', '\0', 'b'};
    IRValue* binary_const = ir_value_create_const_string_n(binary_str, 3);
    REQUIRE_MESSAGE(((binary_const->constant.str_len) == (3)), "Binary string length should be preserved");
    REQUIRE_MESSAGE(((memcmp(binary_const->constant.str, binary_str, 3)) == (0)), "Binary string bytes should be preserved");
    
    free(int_const->type);
    free(int_const);
    free(float_const->type);
    free(float_const);
    free(str_const->constant.str);
    free(str_const->type);
    free(str_const);
    free(binary_const->constant.str);
    free(binary_const->type);
    free(binary_const);
}

TEST_CASE_FIXTURE(IRCaseTimeout, "register_values") {
    IRType* i32_type = ir_type_create_primitive(IR_TYPE_I32);
    IRValue* reg = ir_value_create_register(i32_type, "temp");
    
    REQUIRE_MESSAGE(((reg) != nullptr), "Register should be created");
    REQUIRE_MESSAGE(((reg->kind) == (IR_VALUE_REGISTER)), "Value kind should be register");
    REQUIRE_MESSAGE(((strcmp(reg->name, "temp")) == (0)), "Register name should match");
    
    free(reg->name);
    free(reg);
    free(i32_type);
}

// ============================================================================
// Instruction Tests
// ============================================================================

TEST_CASE_FIXTURE(IRCaseTimeout, "arithmetic_instructions") {
    IRModule* module = ir_module_create("test");
    IRType* func_type = ir_type_create_function(
        ir_type_create_primitive(IR_TYPE_I32), nullptr, 0);
    IRFunction* func = ir_function_create(module, "test", func_type);
    IRBasicBlock* bb = ir_block_create(func, "entry");
    
    IRType* i32_type = ir_type_create_primitive(IR_TYPE_I32);
    
    // Create ADD instruction
    IRInstruction* add_inst = ir_inst_create(IR_ADD, i32_type);
    REQUIRE_MESSAGE(((add_inst) != nullptr), "ADD instruction should be created");
    REQUIRE_MESSAGE(((add_inst->opcode) == (IR_ADD)), "Opcode should be ADD");
    
    IRValue* op1 = ir_value_create_const_int(10, IR_TYPE_I32);
    IRValue* op2 = ir_value_create_const_int(20, IR_TYPE_I32);
    ir_inst_add_operand(add_inst, op1);
    ir_inst_add_operand(add_inst, op2);
    
    REQUIRE_MESSAGE(((add_inst->operand_count) == (2)), "Should have 2 operands");
    
    ir_block_append_inst(bb, add_inst);
    REQUIRE_MESSAGE(((bb->inst_count) == (1)), "Block should have 1 instruction");
    
    // Create SUB instruction
    IRInstruction* sub_inst = ir_inst_create(IR_SUB, i32_type);
    ir_inst_add_operand(sub_inst, op1);
    ir_inst_add_operand(sub_inst, op2);
    ir_block_append_inst(bb, sub_inst);
    
    REQUIRE_MESSAGE(((bb->inst_count) == (2)), "Block should have 2 instructions");
    
    ir_module_destroy(module);
}

TEST_CASE_FIXTURE(IRCaseTimeout, "comparison_instructions") {
    IRType* i32_type = ir_type_create_primitive(IR_TYPE_I32);
    
    IRInstruction* eq_inst = ir_inst_create(IR_CMP_EQ, i32_type);
    REQUIRE_MESSAGE(((eq_inst->opcode) == (IR_CMP_EQ)), "Opcode should be EQ");
    
    IRInstruction* lt_inst = ir_inst_create(IR_CMP_LT, i32_type);
    REQUIRE_MESSAGE(((lt_inst->opcode) == (IR_CMP_LT)), "Opcode should be LT");
    
    free(eq_inst);
    free(lt_inst);
    free(i32_type);
}

TEST_CASE_FIXTURE(IRCaseTimeout, "memory_instructions") {
    IRType* i32_type = ir_type_create_primitive(IR_TYPE_I32);
    IRType* ptr_type = ir_type_create_pointer(i32_type);
    
    IRInstruction* load_inst = ir_inst_create(IR_LOAD, i32_type);
    REQUIRE_MESSAGE(((load_inst->opcode) == (IR_LOAD)), "Opcode should be LOAD");
    
    IRInstruction* store_inst = ir_inst_create(IR_STORE, ptr_type);
    REQUIRE_MESSAGE(((store_inst->opcode) == (IR_STORE)), "Opcode should be STORE");
    
    IRInstruction* alloca_inst = ir_inst_create(IR_ALLOCA, ptr_type);
    REQUIRE_MESSAGE(((alloca_inst->opcode) == (IR_ALLOCA)), "Opcode should be ALLOCA");
    
    free(load_inst);
    free(store_inst);
    free(alloca_inst);
    free(ptr_type);
    free(i32_type);
}

TEST_CASE_FIXTURE(IRCaseTimeout, "control_flow_instructions") {
    IRInstruction* jump_inst = ir_inst_create(IR_JUMP, nullptr);
    REQUIRE_MESSAGE(((jump_inst->opcode) == (IR_JUMP)), "Opcode should be JUMP");
    REQUIRE_MESSAGE((ir_is_terminator(jump_inst)), "JUMP should be terminator");
    
    IRInstruction* branch_inst = ir_inst_create(IR_BRANCH, nullptr);
    REQUIRE_MESSAGE(((branch_inst->opcode) == (IR_BRANCH)), "Opcode should be BRANCH");
    REQUIRE_MESSAGE((ir_is_terminator(branch_inst)), "BRANCH should be terminator");
    
    IRType* i32_type = ir_type_create_primitive(IR_TYPE_I32);
    IRInstruction* ret_inst = ir_inst_create(IR_RET, i32_type);
    REQUIRE_MESSAGE(((ret_inst->opcode) == (IR_RET)), "Opcode should be RET");
    REQUIRE_MESSAGE((ir_is_terminator(ret_inst)), "RET should be terminator");
    
    free(jump_inst);
    free(branch_inst);
    free(ret_inst);
    free(i32_type);
}

TEST_CASE_FIXTURE(IRCaseTimeout, "type_conversion_instructions") {
    IRType* i32_type = ir_type_create_primitive(IR_TYPE_I32);
    IRType* i64_type = ir_type_create_primitive(IR_TYPE_I64);
    IRType* f64_type = ir_type_create_primitive(IR_TYPE_F64);
    
    IRInstruction* sext_inst = ir_inst_create(IR_SEXT, i64_type);
    REQUIRE_MESSAGE(((sext_inst->opcode) == (IR_SEXT)), "Opcode should be SEXT");
    
    IRInstruction* trunc_inst = ir_inst_create(IR_TRUNC, i32_type);
    REQUIRE_MESSAGE(((trunc_inst->opcode) == (IR_TRUNC)), "Opcode should be TRUNC");
    
    IRInstruction* itof_inst = ir_inst_create(IR_ITOF, f64_type);
    REQUIRE_MESSAGE(((itof_inst->opcode) == (IR_ITOF)), "Opcode should be ITOF");
    
    IRInstruction* ftoi_inst = ir_inst_create(IR_FTOI, i32_type);
    REQUIRE_MESSAGE(((ftoi_inst->opcode) == (IR_FTOI)), "Opcode should be FTOI");
    
    free(sext_inst);
    free(trunc_inst);
    free(itof_inst);
    free(ftoi_inst);
    free(i32_type);
    free(i64_type);
    free(f64_type);
}

// ============================================================================
// CFG Tests
// ============================================================================

TEST_CASE_FIXTURE(IRCaseTimeout, "cfg_construction") {
    IRModule* module = ir_module_create("test");
    IRType* func_type = ir_type_create_function(
        ir_type_create_primitive(IR_TYPE_I32), nullptr, 0);
    IRFunction* func = ir_function_create(module, "test", func_type);
    
    IRBasicBlock* entry = ir_block_create(func, "entry");
    IRBasicBlock* bb1 = ir_block_create(func, "bb1");
    IRBasicBlock* bb2 = ir_block_create(func, "bb2");
    
    // Add terminators to blocks
    IRInstruction* jump1 = ir_inst_create(IR_JUMP, nullptr);
    ir_block_append_inst(entry, jump1);
    
    IRInstruction* jump2 = ir_inst_create(IR_JUMP, nullptr);
    ir_block_append_inst(bb1, jump2);
    
    IRType* i32_type = ir_type_create_primitive(IR_TYPE_I32);
    IRValue* ret_val = ir_value_create_const_int(0, IR_TYPE_I32);
    IRInstruction* ret = ir_inst_create(IR_RET, i32_type);
    ir_inst_add_operand(ret, ret_val);
    ir_block_append_inst(bb2, ret);
    
    // Manually add edges
    ir_block_add_successor(entry, bb1);
    ir_block_add_successor(bb1, bb2);
    
    REQUIRE_MESSAGE(((entry->succ_count) == (1)), "Entry should have 1 successor");
    REQUIRE_MESSAGE(((bb1->pred_count) == (1)), "BB1 should have 1 predecessor");
    REQUIRE_MESSAGE(((bb1->succ_count) == (1)), "BB1 should have 1 successor");
    REQUIRE_MESSAGE(((bb2->pred_count) == (1)), "BB2 should have 1 predecessor");

    bool const valid = cfg_verify(func);
    REQUIRE_MESSAGE((valid), "CFG should be valid");
    
    ir_module_destroy(module);
}

TEST_CASE_FIXTURE(IRCaseTimeout, "cfg_dominance") {
    IRModule* module = ir_module_create("test");
    IRType* func_type = ir_type_create_function(
        ir_type_create_primitive(IR_TYPE_VOID), nullptr, 0);
    IRFunction* func = ir_function_create(module, "test", func_type);
    
    IRBasicBlock* entry = ir_block_create(func, "entry");
    IRBasicBlock* bb1 = ir_block_create(func, "bb1");
    IRBasicBlock* bb2 = ir_block_create(func, "bb2");
    IRBasicBlock* merge = ir_block_create(func, "merge");
    
    // Add terminators
    IRValue* cond = ir_value_create_const_int(1, IR_TYPE_I1);
    IRInstruction* branch = ir_inst_create(IR_BRANCH, nullptr);
    branch->branch.condition = cond;
    branch->branch.true_block = bb1;
    branch->branch.false_block = bb2;
    ir_block_append_inst(entry, branch);
    
    IRInstruction* jump1 = ir_inst_create(IR_JUMP, nullptr);
    ir_block_append_inst(bb1, jump1);
    
    IRInstruction* jump2 = ir_inst_create(IR_JUMP, nullptr);
    ir_block_append_inst(bb2, jump2);
    
    IRInstruction* ret = ir_inst_create(IR_RET_VOID, nullptr);
    ir_block_append_inst(merge, ret);
    
    // Manually set up CFG edges for dominance test
    ir_block_add_successor(entry, bb1);
    ir_block_add_successor(entry, bb2);
    ir_block_add_successor(bb1, merge);
    ir_block_add_successor(bb2, merge);
    
    // Compute dominators
    cfg_compute_dominators(func);
    
    REQUIRE_MESSAGE((entry->idom == entry), "Entry dominates itself");
    REQUIRE_MESSAGE((bb1->idom == entry), "Entry dominates BB1");
    REQUIRE_MESSAGE((bb2->idom == entry), "Entry dominates BB2");
    REQUIRE_MESSAGE((merge->idom == entry), "Entry dominates merge");
    
    REQUIRE_MESSAGE((cfg_dominates(entry, merge)), "Entry should dominate merge");
    REQUIRE_MESSAGE((!cfg_dominates(bb1, bb2)), "BB1 should not dominate BB2");
    
    ir_module_destroy(module);
}

// ============================================================================
// Utility Tests
// ============================================================================

TEST_CASE_FIXTURE(IRCaseTimeout, "opcode_to_string") {
    const char* add_str = ir_opcode_to_string(IR_ADD);
    REQUIRE_MESSAGE(((strcmp(add_str, "add")) == (0)), "ADD string should be 'add'");
    
    const char* mul_str = ir_opcode_to_string(IR_MUL);
    REQUIRE_MESSAGE(((strcmp(mul_str, "mul")) == (0)), "MUL string should be 'mul'");
    
    const char* br_str = ir_opcode_to_string(IR_BRANCH);
    REQUIRE_MESSAGE(((strcmp(br_str, "branch")) == (0)), "BRANCH string should be 'branch'");
}

TEST_CASE_FIXTURE(IRCaseTimeout, "instruction_properties") {
    IRInstruction* add_inst = ir_inst_create(IR_ADD, nullptr);
    REQUIRE_MESSAGE((!ir_is_terminator(add_inst)), "ADD should not be terminator");
    REQUIRE_MESSAGE((!ir_has_side_effects(add_inst)), "ADD should not have side effects");
    
    IRInstruction* store_inst = ir_inst_create(IR_STORE, nullptr);
    REQUIRE_MESSAGE((!ir_is_terminator(store_inst)), "STORE should not be terminator");
    REQUIRE_MESSAGE((ir_has_side_effects(store_inst)), "STORE should have side effects");

    IRInstruction* interface_call = ir_inst_create(IR_CALL_INTERFACE, nullptr);
    REQUIRE_MESSAGE((!ir_is_terminator(interface_call)), "Interface call should not be terminator");
    REQUIRE_MESSAGE((ir_has_side_effects(interface_call)), "Interface call should have call side effects");
    interface_call->interface_call.interface_id = ir_value_create_const_int(42, IR_TYPE_I32);
    interface_call->interface_call.receiver = ir_value_create_const_ptr(nullptr);
    interface_call->interface_call.method_index = ir_value_create_const_int(0, IR_TYPE_I32);
    interface_call->interface_call.arg_count = 0;
    REQUIRE_MESSAGE(((ir_get_operand_count(interface_call)) == (3)), "Interface call operand count includes interface id, receiver, and method index");
    
    IRInstruction* ret_inst = ir_inst_create(IR_RET, nullptr);
    REQUIRE_MESSAGE((ir_is_terminator(ret_inst)), "RET should be terminator");
    REQUIRE_MESSAGE((ir_has_side_effects(ret_inst)), "RET should have side effects");
    
    free(add_inst);
    free(store_inst);
    free(interface_call->interface_call.interface_id);
    free(interface_call->interface_call.receiver);
    free(interface_call->interface_call.method_index);
    free(interface_call);
    free(ret_inst);
}

