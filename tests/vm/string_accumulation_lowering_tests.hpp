#pragma once

#include "vj/ir.hpp"

namespace {
static VjValue accumulation_shadowed_helper(int, VjValue *);
static VjValue accumulation_collect(int, VjValue *) {
    auto *vm = vj_vm_current();
    ASSERT_NE(vm, nullptr);
    vj_vm_collect_garbage(vm);
    auto rebind = vj_value_null();
    if (vj_vm_get_global(vm, "rebindAccumulation", &rebind) && vj_is_bool(rebind) &&
        vj_as_bool(rebind)) {
        vj_vm_register_native(vm, "_string_concat", accumulation_shadowed_helper, 2);
        vj_vm_set_global(vm, "rebindAccumulation", vj_value_bool(false));
    }
    auto fail = vj_value_null();
    if (vj_vm_get_global(vm, "failAccumulation", &fail) && vj_is_bool(fail) && vj_as_bool(fail))
        vj_vm_runtime_error(vm, VJ_RESULT_TYPE_ERROR, "accumulation effect failure");
    return vj_value_null();
}

static VjValue accumulation_shadowed_helper(int, VjValue *) {
    vj_vm_runtime_error(vj_vm_current(), VJ_RESULT_TYPE_ERROR,
                        "compiler accumulation called a redefined helper");
    return vj_value_null();
}

// Build ordinary concat IR independently of the lowering implementation.
static IRModule *accumulation_runtime_module(bool optimize) {
    auto *module = ir_module_create("accumulation-runtime");
    auto *text = ir_type_create_primitive(IR_TYPE_STRING);
    auto *any = ir_type_create_primitive(IR_TYPE_ANY);
    IRType *parameters[] = {any};
    auto *function =
        ir_function_create(module, "collect", ir_type_create_function(text, parameters, 1));
    function->is_exported = true;
    auto *input = ir_value_create_register(any, "input");
    input->kind = IR_VALUE_ARGUMENT;
    input->arg.function = function;
    input->arg.index = 0;
    input->id = module->next_value_id++;
    ir_function_add_param(function, input);
    auto *block = ir_block_create(function, "entry");
    auto emit = [&](IROpcode op, IRType *type, std::initializer_list<IRValue *> operands) {
        auto *inst = ir_inst_create(op, type);
        if (type) {
            inst->result = ir_value_create_register(type, nullptr);
            inst->result->id = module->next_value_id++;
            inst->result->reg.def = inst;
        }
        for (auto *value : operands)
            ir_inst_add_operand(inst, value);
        ir_block_append_inst(block, inst);
        return inst;
    };
    auto *local = emit(IR_ALLOCA, ir_type_create_pointer(text), {})->result;
    emit(IR_STORE, nullptr, {ir_value_create_const_string(""), local});
    IRType *concat_parameters[] = {text, any};
    auto *target = ir_value_create_register(ir_type_create_function(text, concat_parameters, 2),
                                            "_string_concat");
    target->kind = IR_VALUE_FUNCTION;
    target->function_effect = optimize ? IR_CALL_EFFECT_STRING_CONCAT : IR_CALL_EFFECT_UNKNOWN;
    ir_module_register_owned_value(module, target);
    for (auto *fragment :
         {ir_value_create_const_string("head"), input, ir_value_create_const_string("!"),
          ir_value_create_const_string("tail")}) {
        auto *current = emit(IR_LOAD, text, {local})->result;
        auto *append = emit(IR_CALL, text, {});
        append->call.function = target;
        append->call.arg_count = 2;
        append->call.args = static_cast<IRValue **>(vj_heap_alloc(2 * sizeof(IRValue *)));
        append->call.args[0] = current;
        append->call.args[1] = fragment;
        emit(IR_STORE, nullptr, {append->result, local});
        if (fragment == input) {
            auto *collect = ir_value_create_register(ir_type_create_function(any, nullptr, 0),
                                                     "accumulationCollect");
            collect->kind = IR_VALUE_FUNCTION;
            ir_module_register_owned_value(module, collect);
            emit(IR_CALL, any, {})->call.function = collect;
        }
    }
    emit(IR_RET, nullptr, {emit(IR_LOAD, text, {local})->result});
    return module;
}

// Adding deferred storage must not introduce user-rebindable dependencies.
// The unoptimized function never calls these names. Test every name separately
// so fixing array construction alone cannot hide append/materialization lookup.
TEST(vm_accumulation_ignores_redefined_helpers) {
    bool preserved = true;
    for (int tier = 0; tier < 3; ++tier) {
        ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", tier ? "1" : "0", 1), 0);
        ASSERT_EQ(setenv("VJ_VM_MID_TIER", tier == 2 ? "1" : "0", 1), 0);
        for (const char *helper : {"_array_new", "_array_push", "_string_concat_parts"}) {
            for (bool optimize : {false, true}) {
                auto *ir = accumulation_runtime_module(optimize);
                auto *module = bc_emit_module(ir);
                ASSERT_NE(module, nullptr);
                // Exercise immutable operations after serialization, not only
                // through an in-memory compiler-owned module.
                size_t serialized_size = 0;
                auto *serialized = bc_serialize(module, &serialized_size);
                ASSERT_NE(serialized, nullptr);
                bc_module_destroy(module);
                module = bc_deserialize(serialized, serialized_size);
                vj_heap_free(serialized);
                ASSERT_NE(module, nullptr);
                auto *vm = vj_vm_create();
                ASSERT_NE(vm, nullptr);
                vm->config.suppress_errors = true;
                ASSERT_TRUE(
                    vj_vm_register_native(vm, "accumulationCollect", accumulation_collect, 0));
                ASSERT_EQ(vj_vm_load_module(vm, module), VJ_RESULT_OK);
                ASSERT_TRUE(vj_vm_register_native(vm, helper, accumulation_shadowed_helper, -1));
                {
                    vj::vm::VmExecutionScope allocation_scope(vm);
                    ASSERT_TRUE(allocation_scope);
                    ASSERT_TRUE(vj_vm_set_global(
                        vm, "fragment", vj_value_string(vj_string_new("x", 1))));
                }
                bool correct = true;
                for (int round = 0; round < 300; ++round) {
                    auto input = vj_value_null();
                    ASSERT_TRUE(vj_vm_get_global(vm, "fragment", &input));
                    auto result = vj_value_null();
                    const auto status = vj_vm_call(vm, "collect", &input, 1, &result);
                    correct = status == VJ_RESULT_OK && vj_is_string(result) &&
                              strcmp(vj_as_string(result)->chars, "headx!tail") == 0;
                    if (status == VJ_RESULT_OK)
                        vj_vm_release_returned_value(vm, result);
                    if (!correct)
                        break;
                }
                if (!correct)
                    fprintf(stderr, "accumulation helper rebinding: %s tier=%d optimize=%d\n",
                            helper, tier, optimize);
                preserved = preserved && correct;
                vj_vm_destroy(vm);
                bc_module_destroy(module);
                ir_module_destroy(ir);
            }
        }
    }
    unsetenv("VJ_VM_BASELINE_TIER");
    unsetenv("VJ_VM_MID_TIER");
    ASSERT_TRUE(preserved);
}
} // namespace

TEST(vm_managed_sequence_single_step) {
    auto *module = bc_module_create("sequence-step");
    const auto text = bc_const_add_string(module, "\xc3\xa9\0!", 4);
    bc_emit_op_u8(module, BC_CONST_I8, 0);
    bc_emit_op_u16(module, BC_A_NEW, 0);
    bc_emit_op_u16(module, BC_S_NEW, static_cast<uint16_t>(text));
    bc_emit_op(module, BC_A_PUSH);
    bc_emit_op(module, BC_S_CONCAT_PARTS);
    bc_emit_op(module, BC_S_CONCAT_GUARD);
    bc_emit_op(module, BC_HALT);
    auto *vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    ASSERT_EQ(vj_vm_load_module(vm, module), VJ_RESULT_OK);
    vm->ip = module->code;
    for (int step = 0; step < 6; ++step) {
        const auto executed = vm->instructions_executed;
        ASSERT_EQ(vj_interpret_step(vm), VJ_RESULT_OK);
        ASSERT_EQ(vm->instructions_executed, executed + 1);
        vj_vm_collect_garbage(vm);
    }
    ASSERT_TRUE(vj_as_bool(vj_vm_peek(vm, 0)));
    auto result = vj_vm_peek(vm, 1);
    ASSERT_TRUE(vj_is_string(result));
    ASSERT_EQ(vj_as_string(result)->length, 4U);
    ASSERT_EQ(memcmp(vj_as_string(result)->chars, "\xc3\xa9\0!", 4), 0);
    ASSERT_EQ(vj_interpret_step(vm), VJ_RESULT_HALTED);
    vj_vm_destroy(vm);
    bc_module_destroy(module);
}

TEST(vm_accumulation_preserves_redefined_source_callee) {
    // Unlike newly introduced helpers, the original concat callee must still
    // be observed when the host replaces it through the supported global API.
    for (int tier = 0; tier < 3; ++tier) {
        ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", tier ? "1" : "0", 1), 0);
        ASSERT_EQ(setenv("VJ_VM_MID_TIER", tier == 2 ? "1" : "0", 1), 0);
        for (bool during_call : {false, true}) {
            for (bool optimize : {false, true}) {
                auto *ir = accumulation_runtime_module(optimize);
                auto *module = bc_emit_module(ir);
                ASSERT_NE(module, nullptr);
                auto *vm = vj_vm_create();
                ASSERT_NE(vm, nullptr);
                vm->config.suppress_errors = true;
                ASSERT_TRUE(
                    vj_vm_register_native(vm, "accumulationCollect", accumulation_collect, 0));
                ASSERT_EQ(vj_vm_load_module(vm, module), VJ_RESULT_OK);
                {
                    vj::vm::VmExecutionScope allocation_scope(vm);
                    ASSERT_TRUE(allocation_scope);
                    ASSERT_TRUE(vj_vm_set_global(
                        vm, "fragment", vj_value_string(vj_string_new("x", 1))));
                }
                auto input = vj_value_null();
                auto result = vj_value_null();
                for (int round = 0; round < 300; ++round) {
                    ASSERT_TRUE(vj_vm_get_global(vm, "fragment", &input));
                    ASSERT_EQ(vj_vm_call(vm, "collect", &input, 1, &result), VJ_RESULT_OK);
                    ASSERT_TRUE(vj_is_string(result));
                    ASSERT_EQ(strcmp(vj_as_string(result)->chars, "headx!tail"), 0);
                    vj_vm_release_returned_value(vm, result);
                }
                if (during_call)
                    ASSERT_TRUE(vj_vm_set_global(vm, "rebindAccumulation", vj_value_bool(true)));
                else
                    ASSERT_TRUE(vj_vm_register_native(vm, "_string_concat",
                                                      accumulation_shadowed_helper, 2));
                ASSERT_TRUE(vj_vm_get_global(vm, "fragment", &input));
                const auto status = vj_vm_call(vm, "collect", &input, 1, &result);
                if (status == VJ_RESULT_OK)
                    vj_vm_release_returned_value(vm, result);
                vj_vm_destroy(vm);
                bc_module_destroy(module);
                ir_module_destroy(ir);
                ASSERT_EQ(status, VJ_RESULT_TYPE_ERROR);
            }
        }
    }
    unsetenv("VJ_VM_BASELINE_TIER");
    unsetenv("VJ_VM_MID_TIER");
}

TEST(vm_accumulation_guard_exit_and_gc) {
    for (int tier = 0; tier < 3; ++tier) {
        ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", tier ? "1" : "0", 1), 0);
        ASSERT_EQ(setenv("VJ_VM_MID_TIER", tier == 2 ? "1" : "0", 1), 0);
        for (bool optimize : {false, true}) {
            auto *ir = accumulation_runtime_module(optimize);
            auto *module = bc_emit_module(ir);
            ASSERT_NE(module, nullptr);
            size_t guards = 0;
            for (auto *block = ir->first_function->first_block; block; block = block->next)
                for (auto *inst = block->first_inst; inst; inst = inst->next)
                    if (inst->opcode == IR_TYPE_IS)
                        ++guards;
            ASSERT_EQ(guards, optimize ? 1U : 0U);
            auto *vm = vj_vm_create();
            ASSERT_NE(vm, nullptr);
            ASSERT_TRUE(vj_vm_register_native(vm, "accumulationCollect", accumulation_collect, 0));
            ASSERT_EQ(vj_vm_load_module(vm, module), VJ_RESULT_OK);
            {
                vj::vm::VmExecutionScope allocation_scope(vm);
                ASSERT_TRUE(allocation_scope);
                ASSERT_TRUE(vj_vm_set_global(
                    vm, "fragment", vj_value_string(vj_string_new("x", 1))));
            }
            const auto collections = vm->gc_collections;
            for (int round = 0; round < 300; ++round) {
                VjValue input = vj_value_null();
                if (round % 3 == 0)
                    ASSERT_TRUE(vj_vm_get_global(vm, "fragment", &input));
                else if (round % 3 == 1)
                    input = vj_value_int(7);
                auto result = vj_value_null();
                ASSERT_EQ(vj_vm_call(vm, "collect", &input, 1, &result), VJ_RESULT_OK);
                ASSERT_TRUE(vj_is_string(result));
                const char *expected = round % 3 == 0 ? "headx!tail" : "!tail";
                ASSERT_EQ(vj_as_string(result)->length, strlen(expected));
                ASSERT_EQ(memcmp(vj_as_string(result)->chars, expected, strlen(expected)), 0);
                vj_vm_release_returned_value(vm, result);
            }
            ASSERT_TRUE(vm->gc_collections >= collections + 300);
            vm->config.suppress_errors = true;
            ASSERT_TRUE(vj_vm_set_global(vm, "failAccumulation", vj_value_bool(true)));
            auto input = vj_value_null();
            ASSERT_TRUE(vj_vm_get_global(vm, "fragment", &input));
            auto result = vj_value_null();
            ASSERT_EQ(vj_vm_call(vm, "collect", &input, 1, &result), VJ_RESULT_TYPE_ERROR);
            vj_vm_clear_error(vm);
            ASSERT_TRUE(vj_vm_set_global(vm, "failAccumulation", vj_value_bool(false)));
            vj_vm_collect_garbage(vm);
            ASSERT_TRUE(vj_vm_get_global(vm, "fragment", &input));
            ASSERT_EQ(vj_vm_call(vm, "collect", &input, 1, &result), VJ_RESULT_OK);
            ASSERT_TRUE(vj_is_string(result));
            ASSERT_EQ(strcmp(vj_as_string(result)->chars, "headx!tail"), 0);
            vj_vm_release_returned_value(vm, result);
            vj_vm_destroy(vm);
            bc_module_destroy(module);
            ir_module_destroy(ir);
        }
    }
    unsetenv("VJ_VM_BASELINE_TIER");
    unsetenv("VJ_VM_MID_TIER");
}
