#include "../../include/vj/ir.hpp"
#include "../../include/vj/cfg.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <signal.h>
#include <setjmp.h>
#include <sys/signal.h>

#ifndef _WIN32
#include <unistd.h>
#endif

// Test timeout mechanism
static jmp_buf timeout_jump;
static volatile sig_atomic_t test_timed_out = 0;

#ifndef _WIN32
static void timeout_handler(int sig) {
    (void)sig;
    test_timed_out = 1;
    longjmp(timeout_jump, 1); /* NOLINT(cert-err52-cpp) test harness */
}

static void setup_timeout(unsigned int seconds) {
    test_timed_out = 0;
    signal(SIGALRM, timeout_handler);
    alarm(seconds);
}

static void cancel_timeout(void) {
    alarm(0);
    signal(SIGALRM, SIG_DFL);
}
#else
static void setup_timeout(unsigned int seconds) { (void)seconds; test_timed_out = 0; }
static void cancel_timeout(void) {}
#endif

// Test framework macros
#define TEST(name) [[maybe_unused]] static void test_##name(void)

#ifdef _WIN32
#define RUN_TEST(name) do { \
    printf("Running test_%s...\n", #name); \
    test_##name(); \
    printf("  ✓ test_%s passed\n", #name); \
} while(0)
#else
#define RUN_TEST(name) do { \
    printf("Running test_%s...\n", #name); \
    if (setjmp(timeout_jump) /* NOLINT(cert-err52-cpp) test harness */ == 0) { \
        setup_timeout(5); \
        test_##name(); \
        cancel_timeout(); \
        printf("  ✓ test_%s passed\n", #name); \
    } else { \
        cancel_timeout(); \
        fprintf(stderr, "  ✗ test_%s TIMEOUT (exceeded 5 seconds)\n", #name); \
        std::abort(); \
    } \
} while(0)
#endif

#define ASSERT(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "  ✗ Assertion failed: %s\n", msg); \
        fprintf(stderr, "    at %s:%d\n", __FILE__, __LINE__); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_EQ(a, b, msg) ASSERT((a) == (b), msg)
#define ASSERT_NE(a, b, msg) ASSERT((a) != (b), msg)
#define ASSERT_NULL(ptr, msg) ASSERT((ptr) == nullptr, msg)
#define ASSERT_NOT_NULL(ptr, msg) ASSERT((ptr) != nullptr, msg)

// ============================================================================
// Module and Function Tests
// ============================================================================

TEST(module_creation) {
    IRModule* module = ir_module_create("test_module");
    ASSERT_NOT_NULL(module, "Module should be created");
    ASSERT_EQ(strcmp(module->name, "test_module"), 0, "Module name should match");
    ASSERT_EQ(module->function_count, 0, "New module should have no functions");
    ir_module_destroy(module);
}

TEST(function_creation) {
    IRModule* module = ir_module_create("test");
    
    IRType* return_type = ir_type_create_primitive(IR_TYPE_I32);
    IRType* param_types[] = {
        ir_type_create_primitive(IR_TYPE_I32),
        ir_type_create_primitive(IR_TYPE_I32)
    };
    IRType* func_type = ir_type_create_function(return_type, param_types, 2);

    IRFunction const* func = ir_function_create(module, "add", func_type);
    ASSERT_NOT_NULL(func, "Function should be created");
    ASSERT_EQ(strcmp(func->name, "add"), 0, "Function name should match");
    ASSERT_EQ(module->function_count, 1, "Module should have one function");
    
    ir_module_destroy(module);
}

TEST(basic_block_creation) {
    IRModule* module = ir_module_create("test");
    IRType* func_type = ir_type_create_function(
        ir_type_create_primitive(IR_TYPE_VOID), nullptr, 0);
    IRFunction* func = ir_function_create(module, "test_func", func_type);

    IRBasicBlock const* bb1 = ir_block_create(func, "entry");
    ASSERT_NOT_NULL(bb1, "Basic block should be created");
    ASSERT_EQ(strcmp(bb1->name, "entry"), 0, "Block name should match");
    ASSERT_EQ(func->block_count, 1, "Function should have one block");
    
    (void)ir_block_create(func, "exit");  // Unused but needed for count check
    ASSERT_EQ(func->block_count, 2, "Function should have two blocks");
    
    ir_module_destroy(module);
}

// ============================================================================
// Type System Tests
// ============================================================================

TEST(primitive_types) {
    IRType* i32_type = ir_type_create_primitive(IR_TYPE_I32);
    ASSERT_NOT_NULL(i32_type, "i32 type should be created");
    ASSERT_EQ(i32_type->kind, IR_TYPE_I32, "Type kind should be i32");
    
    IRType* f64_type = ir_type_create_primitive(IR_TYPE_F64);
    ASSERT_EQ(f64_type->kind, IR_TYPE_F64, "Type kind should be f64");
    
    free(i32_type);
    free(f64_type);
}

TEST(pointer_type) {
    IRType* i32_type = ir_type_create_primitive(IR_TYPE_I32);
    IRType* ptr_type = ir_type_create_pointer(i32_type);
    
    ASSERT_NOT_NULL(ptr_type, "Pointer type should be created");
    ASSERT_EQ(ptr_type->kind, IR_TYPE_PTR, "Type kind should be pointer");
    ASSERT_EQ(ptr_type->pointer.pointee_type, i32_type, "Pointee type should match");
    
    free(ptr_type);
    free(i32_type);
}

TEST(array_type) {
    IRType* i32_type = ir_type_create_primitive(IR_TYPE_I32);
    IRType* arr_type = ir_type_create_array(i32_type, 10);
    
    ASSERT_NOT_NULL(arr_type, "Array type should be created");
    ASSERT_EQ(arr_type->kind, IR_TYPE_ARRAY, "Type kind should be array");
    ASSERT_EQ(arr_type->array.element_type, i32_type, "Element type should match");
    ASSERT_EQ(arr_type->array.length, 10, "Array length should be 10");
    
    free(arr_type);
    free(i32_type);
}

TEST(function_type) {
    IRType* return_type = ir_type_create_primitive(IR_TYPE_I32);
    IRType* params[] = {
        ir_type_create_primitive(IR_TYPE_I32),
        ir_type_create_primitive(IR_TYPE_F64)
    };
    
    IRType* func_type = ir_type_create_function(return_type, params, 2);
    
    ASSERT_NOT_NULL(func_type, "Function type should be created");
    ASSERT_EQ(func_type->kind, IR_TYPE_FUNCTION, "Type kind should be function");
    ASSERT_EQ(func_type->function.return_type, return_type, "Return type should match");
    ASSERT_EQ(func_type->function.param_count, 2, "Parameter count should be 2");
    
    free(reinterpret_cast<void*>(func_type->function.param_types));
    free(func_type);
    free(params[0]);
    free(params[1]);
    free(return_type);
}

// ============================================================================
// Value Tests
// ============================================================================

TEST(constant_values) {
    IRValue* int_const = ir_value_create_const_int(42, IR_TYPE_I32);
    ASSERT_NOT_NULL(int_const, "Integer constant should be created");
    ASSERT_EQ(int_const->kind, IR_VALUE_CONSTANT, "Value kind should be constant");
    ASSERT_EQ(int_const->constant.i, 42, "Constant value should be 42");
    
    IRValue* float_const = ir_value_create_const_float(3.14, IR_TYPE_F64);
    ASSERT_EQ(float_const->kind, IR_VALUE_CONSTANT, "Float constant should be constant");
    
    IRValue* str_const = ir_value_create_const_string("hello");
    ASSERT_EQ(str_const->kind, IR_VALUE_CONSTANT, "String constant should be constant");
    ASSERT_EQ(strcmp(str_const->constant.str, "hello"), 0, "String value should match");
    ASSERT_EQ(str_const->constant.str_len, 5, "String length should be tracked");

    const char binary_str[] = {'a', '\0', 'b'};
    IRValue* binary_const = ir_value_create_const_string_n(binary_str, 3);
    ASSERT_EQ(binary_const->constant.str_len, 3, "Binary string length should be preserved");
    ASSERT_EQ(memcmp(binary_const->constant.str, binary_str, 3), 0,
              "Binary string bytes should be preserved");
    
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

TEST(register_values) {
    IRType* i32_type = ir_type_create_primitive(IR_TYPE_I32);
    IRValue* reg = ir_value_create_register(i32_type, "temp");
    
    ASSERT_NOT_NULL(reg, "Register should be created");
    ASSERT_EQ(reg->kind, IR_VALUE_REGISTER, "Value kind should be register");
    ASSERT_EQ(strcmp(reg->name, "temp"), 0, "Register name should match");
    
    free(reg->name);
    free(reg);
    free(i32_type);
}

// ============================================================================
// Instruction Tests
// ============================================================================

TEST(arithmetic_instructions) {
    IRModule* module = ir_module_create("test");
    IRType* func_type = ir_type_create_function(
        ir_type_create_primitive(IR_TYPE_I32), nullptr, 0);
    IRFunction* func = ir_function_create(module, "test", func_type);
    IRBasicBlock* bb = ir_block_create(func, "entry");
    
    IRType* i32_type = ir_type_create_primitive(IR_TYPE_I32);
    
    // Create ADD instruction
    IRInstruction* add_inst = ir_inst_create(IR_ADD, i32_type);
    ASSERT_NOT_NULL(add_inst, "ADD instruction should be created");
    ASSERT_EQ(add_inst->opcode, IR_ADD, "Opcode should be ADD");
    
    IRValue* op1 = ir_value_create_const_int(10, IR_TYPE_I32);
    IRValue* op2 = ir_value_create_const_int(20, IR_TYPE_I32);
    ir_inst_add_operand(add_inst, op1);
    ir_inst_add_operand(add_inst, op2);
    
    ASSERT_EQ(add_inst->operand_count, 2, "Should have 2 operands");
    
    ir_block_append_inst(bb, add_inst);
    ASSERT_EQ(bb->inst_count, 1, "Block should have 1 instruction");
    
    // Create SUB instruction
    IRInstruction* sub_inst = ir_inst_create(IR_SUB, i32_type);
    ir_inst_add_operand(sub_inst, op1);
    ir_inst_add_operand(sub_inst, op2);
    ir_block_append_inst(bb, sub_inst);
    
    ASSERT_EQ(bb->inst_count, 2, "Block should have 2 instructions");
    
    ir_module_destroy(module);
}

TEST(comparison_instructions) {
    IRType* i32_type = ir_type_create_primitive(IR_TYPE_I32);
    
    IRInstruction* eq_inst = ir_inst_create(IR_CMP_EQ, i32_type);
    ASSERT_EQ(eq_inst->opcode, IR_CMP_EQ, "Opcode should be EQ");
    
    IRInstruction* lt_inst = ir_inst_create(IR_CMP_LT, i32_type);
    ASSERT_EQ(lt_inst->opcode, IR_CMP_LT, "Opcode should be LT");
    
    free(eq_inst);
    free(lt_inst);
    free(i32_type);
}

TEST(memory_instructions) {
    IRType* i32_type = ir_type_create_primitive(IR_TYPE_I32);
    IRType* ptr_type = ir_type_create_pointer(i32_type);
    
    IRInstruction* load_inst = ir_inst_create(IR_LOAD, i32_type);
    ASSERT_EQ(load_inst->opcode, IR_LOAD, "Opcode should be LOAD");
    
    IRInstruction* store_inst = ir_inst_create(IR_STORE, ptr_type);
    ASSERT_EQ(store_inst->opcode, IR_STORE, "Opcode should be STORE");
    
    IRInstruction* alloca_inst = ir_inst_create(IR_ALLOCA, ptr_type);
    ASSERT_EQ(alloca_inst->opcode, IR_ALLOCA, "Opcode should be ALLOCA");
    
    free(load_inst);
    free(store_inst);
    free(alloca_inst);
    free(ptr_type);
    free(i32_type);
}

TEST(control_flow_instructions) {
    IRInstruction* jump_inst = ir_inst_create(IR_JUMP, nullptr);
    ASSERT_EQ(jump_inst->opcode, IR_JUMP, "Opcode should be JUMP");
    ASSERT(ir_is_terminator(jump_inst), "JUMP should be terminator");
    
    IRInstruction* branch_inst = ir_inst_create(IR_BRANCH, nullptr);
    ASSERT_EQ(branch_inst->opcode, IR_BRANCH, "Opcode should be BRANCH");
    ASSERT(ir_is_terminator(branch_inst), "BRANCH should be terminator");
    
    IRType* i32_type = ir_type_create_primitive(IR_TYPE_I32);
    IRInstruction* ret_inst = ir_inst_create(IR_RET, i32_type);
    ASSERT_EQ(ret_inst->opcode, IR_RET, "Opcode should be RET");
    ASSERT(ir_is_terminator(ret_inst), "RET should be terminator");
    
    free(jump_inst);
    free(branch_inst);
    free(ret_inst);
    free(i32_type);
}

TEST(type_conversion_instructions) {
    IRType* i32_type = ir_type_create_primitive(IR_TYPE_I32);
    IRType* i64_type = ir_type_create_primitive(IR_TYPE_I64);
    IRType* f64_type = ir_type_create_primitive(IR_TYPE_F64);
    
    IRInstruction* sext_inst = ir_inst_create(IR_SEXT, i64_type);
    ASSERT_EQ(sext_inst->opcode, IR_SEXT, "Opcode should be SEXT");
    
    IRInstruction* trunc_inst = ir_inst_create(IR_TRUNC, i32_type);
    ASSERT_EQ(trunc_inst->opcode, IR_TRUNC, "Opcode should be TRUNC");
    
    IRInstruction* itof_inst = ir_inst_create(IR_ITOF, f64_type);
    ASSERT_EQ(itof_inst->opcode, IR_ITOF, "Opcode should be ITOF");
    
    IRInstruction* ftoi_inst = ir_inst_create(IR_FTOI, i32_type);
    ASSERT_EQ(ftoi_inst->opcode, IR_FTOI, "Opcode should be FTOI");
    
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

TEST(cfg_construction) {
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
    
    ASSERT_EQ(entry->succ_count, 1, "Entry should have 1 successor");
    ASSERT_EQ(bb1->pred_count, 1, "BB1 should have 1 predecessor");
    ASSERT_EQ(bb1->succ_count, 1, "BB1 should have 1 successor");
    ASSERT_EQ(bb2->pred_count, 1, "BB2 should have 1 predecessor");

    bool const valid = cfg_verify(func);
    ASSERT(valid, "CFG should be valid");
    
    ir_module_destroy(module);
}

TEST(cfg_dominance) {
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
    
    ASSERT(entry->idom == entry, "Entry dominates itself");
    ASSERT(bb1->idom == entry, "Entry dominates BB1");
    ASSERT(bb2->idom == entry, "Entry dominates BB2");
    ASSERT(merge->idom == entry, "Entry dominates merge");
    
    ASSERT(cfg_dominates(entry, merge), "Entry should dominate merge");
    ASSERT(!cfg_dominates(bb1, bb2), "BB1 should not dominate BB2");
    
    ir_module_destroy(module);
}

// ============================================================================
// Utility Tests
// ============================================================================

TEST(opcode_to_string) {
    const char* add_str = ir_opcode_to_string(IR_ADD);
    ASSERT_EQ(strcmp(add_str, "add"), 0, "ADD string should be 'add'");
    
    const char* mul_str = ir_opcode_to_string(IR_MUL);
    ASSERT_EQ(strcmp(mul_str, "mul"), 0, "MUL string should be 'mul'");
    
    const char* br_str = ir_opcode_to_string(IR_BRANCH);
    ASSERT_EQ(strcmp(br_str, "branch"), 0, "BRANCH string should be 'branch'");
}

TEST(instruction_properties) {
    IRInstruction* add_inst = ir_inst_create(IR_ADD, nullptr);
    ASSERT(!ir_is_terminator(add_inst), "ADD should not be terminator");
    ASSERT(!ir_has_side_effects(add_inst), "ADD should not have side effects");
    
    IRInstruction* store_inst = ir_inst_create(IR_STORE, nullptr);
    ASSERT(!ir_is_terminator(store_inst), "STORE should not be terminator");
    ASSERT(ir_has_side_effects(store_inst), "STORE should have side effects");

    IRInstruction* interface_call = ir_inst_create(IR_CALL_INTERFACE, nullptr);
    ASSERT(!ir_is_terminator(interface_call), "Interface call should not be terminator");
    ASSERT(ir_has_side_effects(interface_call),
           "Interface call should have call side effects");
    interface_call->interface_call.interface_id = ir_value_create_const_int(42, IR_TYPE_I32);
    interface_call->interface_call.receiver = ir_value_create_const_ptr(nullptr);
    interface_call->interface_call.method_index = ir_value_create_const_int(0, IR_TYPE_I32);
    interface_call->interface_call.arg_count = 0;
    ASSERT_EQ(ir_get_operand_count(interface_call), 3,
              "Interface call operand count includes interface id, receiver, and method index");
    
    IRInstruction* ret_inst = ir_inst_create(IR_RET, nullptr);
    ASSERT(ir_is_terminator(ret_inst), "RET should be terminator");
    ASSERT(ir_has_side_effects(ret_inst), "RET should have side effects");
    
    free(add_inst);
    free(store_inst);
    free(interface_call->interface_call.interface_id);
    free(interface_call->interface_call.receiver);
    free(interface_call->interface_call.method_index);
    free(interface_call);
    free(ret_inst);
}

// ============================================================================
// Main Test Runner
// ============================================================================

static void run_ir_module_tests(void) {
    printf("Module and Function Tests:\n");
    RUN_TEST(module_creation);
    RUN_TEST(function_creation);
    RUN_TEST(basic_block_creation);
}

static void run_ir_type_tests(void) {
    printf("\nType System Tests:\n");
    RUN_TEST(primitive_types);
    RUN_TEST(pointer_type);
    RUN_TEST(array_type);
    RUN_TEST(function_type);
}

static void run_ir_value_tests(void) {
    printf("\nValue Tests:\n");
    RUN_TEST(constant_values);
    RUN_TEST(register_values);
}

static void run_ir_instruction_tests(void) {
    printf("\nInstruction Tests:\n");
    RUN_TEST(arithmetic_instructions);
    RUN_TEST(comparison_instructions);
    RUN_TEST(memory_instructions);
    RUN_TEST(control_flow_instructions);
    RUN_TEST(type_conversion_instructions);
}

static void run_ir_cfg_tests(void) {
    printf("\nCFG Tests:\n");
    RUN_TEST(cfg_construction);
    RUN_TEST(cfg_dominance);
}

static void run_ir_utility_tests(void) {
    printf("\nUtility Tests:\n");
    RUN_TEST(opcode_to_string);
    RUN_TEST(instruction_properties);
}

int main(void) {
    printf("=== VJ Language IR Tests ===\n\n");
    run_ir_module_tests();
    run_ir_type_tests();
    run_ir_value_tests();
    run_ir_instruction_tests();
    run_ir_cfg_tests();
    run_ir_utility_tests();
    
    printf("\n=== All tests passed! ===\n");
    return 0;
}
