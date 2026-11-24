#include <memory>

#include "doctest/doctest.h"
#include "vj/devirt.hpp"
#include "vj/ir.hpp"
#include "vj_alloc.hpp"

namespace {

struct HeapFreeDeleter {
    void operator()(void* pointer) const { vj_heap_free(pointer); }
};

using IrModuleOwner = std::unique_ptr<IRModule, decltype(&ir_module_destroy)>;
using DevirtContextOwner = std::unique_ptr<DevirtContext, decltype(&devirt_context_destroy)>;
using HeapValueOwner = std::unique_ptr<IRValue, HeapFreeDeleter>;
using HeapNameOwner = std::unique_ptr<char, HeapFreeDeleter>;
using HeapMethodsOwner = std::unique_ptr<IRValue*, HeapFreeDeleter>;

}  // namespace

TEST_CASE("wrapped interface calls become direct calls") {
    IrModuleOwner module(ir_module_create("devirt_test"), ir_module_destroy);
    REQUIRE(module != nullptr);
    IRType* function_type = ir_type_create_function(
        ir_type_create_primitive(IR_TYPE_I64), nullptr, 0);
    IRFunction* caller = ir_function_create(module.get(), "caller", function_type);
    IRBasicBlock* entry = ir_block_create(caller, "entry");

    IRValue* concrete = ir_value_create_const_int(7, IR_TYPE_I64);
    HeapValueOwner target_owner(
        static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue))));
    IRValue* target = target_owner.get();
    REQUIRE(target != nullptr);
    target->kind = IR_VALUE_FUNCTION;
    HeapNameOwner target_name_owner(vj_heap_strdup("Person::speak"));
    REQUIRE(target_name_owner != nullptr);
    target->name = target_name_owner.get();
    target->type = function_type;

    HeapMethodsOwner methods_owner(
        static_cast<IRValue**>(vj_heap_alloc(sizeof(IRValue*))));
    REQUIRE(methods_owner != nullptr);
    IRInstruction* wrap = ir_inst_create(IR_INTERFACE_WRAP, function_type);
    wrap->interface_wrap.concrete = concrete;
    wrap->interface_wrap.method_count = 1;
    wrap->interface_wrap.methods = methods_owner.get();
    wrap->interface_wrap.methods[0] = target;
    wrap->result = ir_value_create_register(function_type, "speaker");
    wrap->result->reg.def = wrap;
    ir_block_append_inst(entry, wrap);
    target_owner.release();
    target_name_owner.release();
    methods_owner.release();

    IRInstruction* call = ir_inst_create(IR_CALL_INTERFACE, ir_type_create_primitive(IR_TYPE_I64));
    call->interface_call.receiver = wrap->result;
    call->interface_call.method_index = ir_value_create_const_int(0, IR_TYPE_I32);
    call->interface_call.arg_count = 0;
    ir_block_append_inst(entry, call);

    DevirtContextOwner context(devirt_context_create(nullptr), devirt_context_destroy);
    REQUIRE(context != nullptr);
    const size_t transformed = devirt_optimize_module(context.get(), module.get());
    CHECK(transformed == 1);
    CHECK(call->opcode == IR_CALL);
    CHECK(call->call.function == target);
    CHECK(call->call.arg_count == 1);
    CHECK(call->call.args[0] == concrete);
}

TEST_CASE("unknown interface receivers keep dynamic dispatch") {
    IrModuleOwner module(ir_module_create("devirt_dynamic_test"), ir_module_destroy);
    REQUIRE(module != nullptr);
    IRType* interface_type = ir_type_create_primitive(IR_TYPE_PTR);
    IRType* result_type = ir_type_create_primitive(IR_TYPE_I64);
    IRType* function_type = ir_type_create_function(result_type, nullptr, 0);
    IRFunction* caller = ir_function_create(module.get(), "caller", function_type);
    IRBasicBlock* entry = ir_block_create(caller, "entry");

    IRInstruction* call = ir_inst_create(IR_CALL_INTERFACE, result_type);
    call->interface_call.receiver = ir_value_create_register(interface_type, "unknownSpeaker");
    call->interface_call.method_index = ir_value_create_const_int(0, IR_TYPE_I32);
    ir_block_append_inst(entry, call);

    DevirtContextOwner context(devirt_context_create(nullptr), devirt_context_destroy);
    REQUIRE(context != nullptr);
    const size_t transformed = devirt_optimize_module(context.get(), module.get());
    CHECK(transformed == 0);
    CHECK(call->opcode == IR_CALL_INTERFACE);
}
