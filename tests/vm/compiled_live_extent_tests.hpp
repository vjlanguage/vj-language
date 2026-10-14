// Regression: unused compiled operand capacity must not become GC roots when
// a native call reenters the VM. Keep live arguments, but reclaim dead padding.
static VjValue live_extent_reenter(int count, VjValue*) {
    ASSERT_EQ(count, 0);
    VjVM* vm = vj_vm_current();
    vm->gc_next_threshold = 0;
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "extentChild", nullptr, 0, &result), VJ_RESULT_OK);
    return result;
}

TEST(compiled_reentrant_gc_does_not_trace_unused_operand_capacity) {
    for (bool optimized : {false, true}) {
        auto* vm = vj_vm_create();
        ASSERT_NE(vm, nullptr);
        vm->baseline_tier_enabled = true;
        vm->mid_tier_enabled = false; // Install exact tiers without background timing.
        auto* mod = bc_module_create("compiled-live-extent");
        auto native_name = bc_const_add_string(mod, "extentReenter", 13);
        bc_emit_op_u8(mod, BC_CONST_I8, 0);
        bc_emit_op_u16(mod, BC_A_NEW, 0);
        bc_emit_op(mod, BC_POP);
        bc_emit_op_u8(mod, BC_CONST_I8, 7);
        bc_emit_op(mod, BC_RETURN);
        BCFuncDef child{};
        child.name_idx = bc_const_add_string(mod, "extentChild", 11);
        child.code_size = static_cast<uint32_t>(mod->code_size);
        child.max_stack = 2;
        child.flags = BC_FUNC_FLAG_EXPORTED;
        ASSERT_EQ(bc_func_add(mod, &child), 0U);
        BCFuncDef parent{};
        parent.name_idx = bc_const_add_string(mod, "extentParent", 12);
        parent.code_offset = static_cast<uint32_t>(mod->code_size);
        bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(native_name));
        const auto call_offset = static_cast<uint32_t>(mod->code_size);
        bc_emit_op_u8(mod, BC_CALL, 0);
        bc_emit_op(mod, BC_POP);
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        bc_emit_op(mod, BC_RETURN);
        parent.code_size = static_cast<uint32_t>(mod->code_size) - parent.code_offset;
        parent.max_stack = 8;
        parent.max_locals = 4;
        parent.param_count = 1;
        parent.flags = BC_FUNC_FLAG_EXPORTED;
        ASSERT_EQ(bc_func_add(mod, &parent), 1U);
        ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
        ASSERT_TRUE(vj_vm_register_native(vm, "extentReenter", live_extent_reenter, 0));
        VjValue target = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(vm, "extentReenter", &target));
        auto* manager = vj_runtime_feedback_manager_create();
        for (unsigned index : {0U, 1U}) {
            auto* fn = vm->constant_caches[0].functions[index]->function;
            fn->baseline_code = vj_baseline_compile(mod, index ? &parent : &child, nullptr);
            ASSERT_NE(fn->baseline_code, nullptr);
            if (optimized) {
                auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, index);
                if (index == 1) {
                    for (unsigned hit = 0; hit < 8; ++hit)
                        vj_runtime_feedback_record_call(profile, call_offset, 0, nullptr,
                            vj_runtime_feedback_observe_call_target(target));
                }
                fn->mid_tier_code = vj_mid_tier_compile(mod, index, profile, nullptr);
                ASSERT_NE(fn->mid_tier_code, nullptr);
            }
        }
        {
            VMAllocationScope scope(vm);
            auto* dead = vj_string_new("dead operand padding", 20);
            auto* live = vj_string_new("live argument", 13);
            ASSERT_NE(dead, nullptr);
            ASSERT_NE(live, nullptr);
            std::fill_n(vm->stack.value_stack.values, 80, vj_value_string(dead));
            ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
            VjValue argument = vj_value_string(live);
            VjValue result = vj_value_null();
            const auto collections = vm->gc_collections;
            ASSERT_EQ(vj_vm_call(vm, "extentParent", &argument, 1, &result), VJ_RESULT_OK);
            ASSERT_TRUE(vm->gc_collections > collections);
            ASSERT_TRUE(vj_is_string(result));
            ASSERT_EQ(vj_as_string(result), live);
            ASSERT_TRUE(vj_gc_is_registered_object(&live->obj, VJ_OBJ_STRING));
            ASSERT_FALSE(vj_gc_is_registered_object(&dead->obj, VJ_OBJ_STRING));
            ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
            ASSERT_EQ(vm->active_baseline_frame, nullptr);
            ASSERT_EQ(vm->constant_caches[0].functions[1]->function->mid_tier_execution_count,
                      optimized ? 1U : 0U);
        }
        vj_runtime_feedback_manager_destroy(manager);
        vj_vm_destroy(vm);
        bc_module_destroy(mod);
    }
}
