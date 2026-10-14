/**
 * @file test_devirt.cpp
 * @brief Focused IR tests for compile-time interface-call devirtualization.
 */

#include "vj/devirt.hpp"
#include "vj/ir.hpp"
#include "vj_alloc.hpp"

#include <cstdio>
#include <cstring>

static int failures = 0;

#define CHECK(condition, message)                                             \
    do {                                                                       \
        if (!(condition)) {                                                    \
            std::fprintf(stderr, "FAIL: %s\n", message);                     \
            ++failures;                                                        \
        }                                                                      \
    } while (false)

static void test_wrapped_interface_call_becomes_direct_call() {
    IRModule* module = ir_module_create("devirt_test");
    IRType* function_type = ir_type_create_function(
        ir_type_create_primitive(IR_TYPE_I64), nullptr, 0);
    IRFunction* caller = ir_function_create(module, "caller", function_type);
    IRBasicBlock* entry = ir_block_create(caller, "entry");

    IRValue* concrete = ir_value_create_const_int(7, IR_TYPE_I64);
    IRValue* target = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
    target->kind = IR_VALUE_FUNCTION;
    target->name = vj_heap_strdup("Person::speak");
    target->type = function_type;

    IRInstruction* wrap = ir_inst_create(IR_INTERFACE_WRAP, function_type);
    wrap->interface_wrap.concrete = concrete;
    wrap->interface_wrap.method_count = 1;
    wrap->interface_wrap.methods = static_cast<IRValue**>(vj_heap_alloc(sizeof(IRValue*)));
    wrap->interface_wrap.methods[0] = target;
    wrap->result = ir_value_create_register(function_type, "speaker");
    wrap->result->reg.def = wrap;
    ir_block_append_inst(entry, wrap);

    IRInstruction* call = ir_inst_create(IR_CALL_INTERFACE, ir_type_create_primitive(IR_TYPE_I64));
    call->interface_call.receiver = wrap->result;
    call->interface_call.method_index = ir_value_create_const_int(0, IR_TYPE_I32);
    call->interface_call.arg_count = 0;
    ir_block_append_inst(entry, call);

    DevirtContext* context = devirt_context_create(nullptr);
    CHECK(context != nullptr, "devirtualization context must be created");
    size_t const transformed = devirt_optimize_module(context, module);
    CHECK(transformed == 1, "one wrapped interface call must be transformed");
    CHECK(call->opcode == IR_CALL, "interface call must become a direct call");
    CHECK(call->call.function == target, "direct call must use the wrapper method value");
    CHECK(call->call.arg_count == 1, "direct call must preserve the receiver argument");
    CHECK(call->call.args[0] == concrete, "direct call must pass the concrete receiver");

    devirt_context_destroy(context);
    ir_module_destroy(module);
}

static void test_unknown_interface_receiver_stays_dynamic() {
    IRModule* module = ir_module_create("devirt_dynamic_test");
    IRType* interface_type = ir_type_create_primitive(IR_TYPE_PTR);
    IRType* result_type = ir_type_create_primitive(IR_TYPE_I64);
    IRType* function_type = ir_type_create_function(result_type, nullptr, 0);
    IRFunction* caller = ir_function_create(module, "caller", function_type);
    IRBasicBlock* entry = ir_block_create(caller, "entry");

    IRInstruction* call = ir_inst_create(IR_CALL_INTERFACE, result_type);
    call->interface_call.receiver = ir_value_create_register(interface_type, "unknownSpeaker");
    call->interface_call.method_index = ir_value_create_const_int(0, IR_TYPE_I32);
    ir_block_append_inst(entry, call);

    DevirtContext* context = devirt_context_create(nullptr);
    size_t const transformed = devirt_optimize_module(context, module);
    CHECK(transformed == 0, "unknown interface receivers must not be devirtualized");
    CHECK(call->opcode == IR_CALL_INTERFACE,
          "unknown interface receivers must retain dynamic dispatch");

    devirt_context_destroy(context);
    ir_module_destroy(module);
}

int main() {
    test_wrapped_interface_call_becomes_direct_call();
    test_unknown_interface_receiver_stays_dynamic();
    if (failures != 0) {
        return 1;
    }
    std::printf("Devirtualization tests: 2 passed\n");
    return 0;
}
