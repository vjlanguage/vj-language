// Protect the generated values-child boundary before changing argument storage.
// Removing the argument transfer, aliasing writable caller locals, or losing
// caller roots during native reentry must fail this real managed-value chain.
static bool managed_call_observe = false;
static unsigned managed_call_observations = 0;

static unsigned mid_tier_native_forwarding_calls = 0;
static VjValue mid_tier_native_forwarding_probe(int count, VjValue* args) {
    ASSERT_EQ(count, 2);
    ASSERT_TRUE(vj_is_int(args[0]));
    ASSERT_TRUE(vj_is_int(args[1]));
    ++mid_tier_native_forwarding_calls;
    return vj_value_int(vj_as_int(args[0]) + vj_as_int(args[1]));
}

TEST(runtime_feedback_snapshot_round_trips_relocatable_state) {
    auto* module = bc_module_create("runtime-feedback-snapshot");
    ASSERT_NE(module, nullptr);
    const auto code_offset = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op_u8(module, BC_CONST_I8, 7);
    bc_emit_op(module, BC_RETURN);
    BCFuncDef function{};
    function.name_idx = static_cast<std::uint16_t>(bc_const_add_string(
        module, "snapshotTarget", std::strlen("snapshotTarget")));
    function.code_offset = code_offset;
    function.code_size = static_cast<std::uint32_t>(module->code_size) - code_offset;
    function.max_stack = 1;
    function.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(module, &function), 0U);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, module, 0U);
    ASSERT_NE(profile, nullptr);
    for (unsigned count = 0; count < 7U; ++count) {
        vj_runtime_feedback_record_invocation(profile);
    }
    vj_runtime_feedback_record_branch(profile, 11U, true, false);
    vj_runtime_feedback_record_binary(profile, 22U, vj_value_int(1),
                                      vj_value_int(2), vj_value_int(3));
    vj_runtime_feedback_record_allocation(profile, 33U, 4U);

    std::uint8_t* serialized = nullptr;
    std::size_t serialized_size = 0;
    ASSERT_TRUE(vj_runtime_feedback_serialize_function(
        profile, &serialized, &serialized_size));
    ASSERT_NE(serialized, nullptr);
    ASSERT_TRUE(serialized_size > 32U);

    auto* restored_manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(restored_manager, nullptr);
    ASSERT_TRUE(vj_runtime_feedback_restore_function(
        restored_manager, module, serialized, serialized_size));
    auto* restored = vj_runtime_feedback_get_or_create_function(
        restored_manager, module, 0U);
    ASSERT_EQ(vj_runtime_feedback_invocation_count(restored), 7U);
    ASSERT_EQ(vj_runtime_feedback_allocation_count(restored), 1U);
    ASSERT_EQ(vj_runtime_feedback_allocation_slots(restored), 4U);
    const auto* branch = vj_runtime_feedback_get_operation(restored, 11U);
    ASSERT_NE(branch, nullptr);
    ASSERT_EQ(branch->taken_count, 1U);
    const auto* binary = vj_runtime_feedback_get_operation(restored, 22U);
    ASSERT_NE(binary, nullptr);
    ASSERT_EQ(binary->site_kind, VJ_RUNTIME_FEEDBACK_SITE_BINARY);
    ASSERT_EQ(binary->lhs_types.types[0].type, VJ_RUNTIME_FEEDBACK_INT);
    ASSERT_EQ(binary->result_types.types[0].count, 1U);

    serialized[0] ^= 0xFFU;
    ASSERT_FALSE(vj_runtime_feedback_restore_function(
        restored_manager, module, serialized, serialized_size));
    vj_runtime_feedback_free_serialized(serialized);
    vj_runtime_feedback_manager_destroy(restored_manager);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(module);
}

TEST(mid_tier_keeps_unobserved_direct_cold_branch_guarded) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    vm->native_tier_enabled = false;

    auto* module = bc_module_create("mid-tier-cold-direct-branch");
    ASSERT_NE(module, nullptr);

    const auto child_offset = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op(module, BC_CONST_TRUE);
    bc_emit_op_i16(module, BC_JUMP_IF_FALSE, 0);
    const auto child_false_patch = static_cast<std::uint32_t>(module->code_size - 2U);
    bc_emit_op_u8(module, BC_CONST_I8, 1);
    bc_emit_op(module, BC_RETURN);
    const auto child_false_offset = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op_u8(module, BC_CONST_I8, 2);
    bc_emit_op(module, BC_RETURN);
    bc_patch_u16(module, child_false_patch, static_cast<std::uint16_t>(
        child_false_offset - child_false_patch - 2U));
    BCFuncDef child{};
    child.name_idx = static_cast<std::uint16_t>(bc_const_add_string(
        module, "coldBranchedDirectChild", std::strlen("coldBranchedDirectChild")));
    child.code_offset = child_offset;
    child.code_size = static_cast<std::uint32_t>(module->code_size) - child_offset;
    child.max_locals = 0;
    child.max_stack = 1;
    child.param_count = 0;
    ASSERT_EQ(bc_func_add(module, &child), 0U);

    const auto parent_offset = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    const auto parent_branch_offset = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op_i16(module, BC_JUMP_IF_FALSE, 0);
    const auto parent_false_patch = static_cast<std::uint32_t>(module->code_size - 2U);
    bc_emit_op(module, BC_CONST_NULL);
    bc_emit_op(module, BC_RETURN);
    const auto parent_false_offset = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op_u32(module, BC_CALL_W, 0U);
    bc_emit_u8_raw(module, 0U);
    bc_emit_op(module, BC_RETURN);
    bc_patch_u16(module, parent_false_patch, static_cast<std::uint16_t>(
        parent_false_offset - parent_false_patch - 2U));
    BCFuncDef parent{};
    parent.name_idx = static_cast<std::uint16_t>(bc_const_add_string(
        module, "coldDirectBranchCaller", std::strlen("coldDirectBranchCaller")));
    parent.code_offset = parent_offset;
    parent.code_size = static_cast<std::uint32_t>(module->code_size) - parent_offset;
    parent.max_locals = 1;
    parent.max_stack = 1;
    parent.param_count = 1;
    parent.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(module, &parent), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, module), VJ_RESULT_OK);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* parent_profile = vj_runtime_feedback_get_or_create_function(
        manager, module, 1U);
    ASSERT_NE(parent_profile, nullptr);
    // The fallthrough branch is hot; the direct call is on the unobserved
    // jump-target edge. There is deliberately no call-site sample for it.
    for (unsigned hit = 0; hit < 16U; ++hit) {
        vj_runtime_feedback_record_branch(parent_profile,
            parent_branch_offset, false, false);
    }
    vj_runtime_feedback_record_branch(parent_profile,
        parent_branch_offset, true, false);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(module, 1U, parent_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    const auto* direct_call = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_CALL_DIRECT_TARGET);
    ASSERT_NE(direct_call, nullptr);
    ASSERT_EQ(direct_call->call_target_function_index, 0U);
    unsigned branch_count = 0;
    for (std::size_t index = 0; index < vj_mid_tier_graph_node_count(graph); ++index) {
        const auto* node = vj_mid_tier_graph_node(graph, index);
        if (node && node->opcode == VJ_MID_TIER_BRANCH) ++branch_count;
    }
    // Only the caller branch belongs in the graph. The cold child's branch
    // remains behind the direct call boundary until its call path is observed.
    ASSERT_EQ(branch_count, 1U);

    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(module);
}

TEST(mid_tier_multi_block_inline_budget_scales_with_feedback_heat) {
    ASSERT_EQ(vj_mid_tier_multi_block_inline_cost_for_invocations(0), 512U);
    ASSERT_EQ(vj_mid_tier_multi_block_inline_cost_for_invocations(1023), 512U);
    ASSERT_EQ(vj_mid_tier_multi_block_inline_cost_for_invocations(1024), 768U);
    ASSERT_EQ(vj_mid_tier_multi_block_inline_cost_for_invocations(4096), 1024U);
    ASSERT_EQ(vj_mid_tier_multi_block_inline_cost_for_invocations(16384), 1536U);
    ASSERT_EQ(vj_mid_tier_multi_block_inline_cost_for_invocations(65536), 2048U);
}

TEST(mid_tier_splices_only_hot_branched_call_with_cumulative_budget) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    vm->native_tier_enabled = false;

    auto* module = bc_module_create("mid-tier-hot-branched-call-order");
    ASSERT_NE(module, nullptr);
    BCCallParameterConstraint child_constraint[] = {{0, VJ_TYPE_INT}};

    const auto add_branched_child = [&](const char* name, unsigned operations) {
        const auto offset = static_cast<std::uint32_t>(module->code_size);
        bc_emit_op(module, BC_LOAD_LOCAL_0);
        bc_emit_op_i16(module, BC_JUMP_IF_FALSE, 0);
        const auto false_patch = static_cast<std::uint32_t>(module->code_size - 2U);
        const auto emit_chain = [&] {
            bc_emit_op(module, BC_LOAD_LOCAL_0);
            for (unsigned index = 0; index < operations; ++index) {
                bc_emit_op_u8(module, BC_CONST_I8, 1);
                bc_emit_op(module, BC_I_ADD);
            }
            bc_emit_op(module, BC_RETURN);
        };
        emit_chain();
        const auto false_offset = static_cast<std::uint32_t>(module->code_size);
        emit_chain();
        bc_patch_u16(module, false_patch,
            static_cast<std::uint16_t>(false_offset - false_patch - 2U));

        BCFuncDef child{};
        child.name_idx = static_cast<uint16_t>(bc_const_add_string(
            module, name, std::strlen(name)));
        child.code_offset = offset;
        child.code_size = static_cast<std::uint32_t>(module->code_size) - offset;
        child.max_locals = 1;
        child.max_stack = 2;
        child.param_count = 1;
        child.flags = BC_FUNC_FLAG_EXPORTED;
        child.has_call_contract = true;
        child.constraint_count = 1;
        child.parameter_constraints = child_constraint;
        return bc_func_add(module, &child);
    };

    const auto cold_child_index = add_branched_child("coldBranchedChild", 80U);
    const auto hot_child_index = add_branched_child("hotBranchedChild", 80U);
    ASSERT_EQ(cold_child_index, 0U);
    ASSERT_EQ(hot_child_index, 1U);

    const auto parent_offset = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    const auto cold_call_offset = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op_u32(module, BC_CALL_W, cold_child_index);
    bc_emit_u8_raw(module, 1U);
    bc_emit_op(module, BC_POP);
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    const auto hot_call_offset = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op_u32(module, BC_CALL_W, hot_child_index);
    bc_emit_u8_raw(module, 1U);
    bc_emit_op(module, BC_RETURN);
    BCFuncDef parent{};
    const char* const parent_name = "branchedCallOrderParent";
    parent.name_idx = static_cast<uint16_t>(bc_const_add_string(
        module, parent_name, std::strlen(parent_name)));
    parent.code_offset = parent_offset;
    parent.code_size = static_cast<std::uint32_t>(module->code_size) - parent_offset;
    parent.max_locals = 1;
    parent.max_stack = 3;
    parent.param_count = 1;
    parent.flags = BC_FUNC_FLAG_EXPORTED;
    const auto parent_index = bc_func_add(module, &parent);
    ASSERT_EQ(parent_index, 2U);
    ASSERT_EQ(vj_vm_load_module(vm, module), VJ_RESULT_OK);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* parent_profile = vj_runtime_feedback_get_or_create_function(
        manager, module, parent_index);
    auto* cold_profile = vj_runtime_feedback_get_or_create_function(
        manager, module, cold_child_index);
    auto* hot_profile = vj_runtime_feedback_get_or_create_function(
        manager, module, hot_child_index);
    ASSERT_NE(parent_profile, nullptr);
    ASSERT_NE(cold_profile, nullptr);
    ASSERT_NE(hot_profile, nullptr);
    auto* cold_closure = vj::vm::vj_vm_get_module_function_impl(
        vm, module, cold_child_index);
    auto* hot_closure = vj::vm::vj_vm_get_module_function_impl(
        vm, module, hot_child_index);
    ASSERT_NE(cold_closure, nullptr);
    ASSERT_NE(hot_closure, nullptr);
    VjValue argument = vj_value_int(1);
    const auto cold_target = vj_runtime_feedback_observe_call_target(
        vj_value_closure(cold_closure));
    vj_runtime_feedback_record_call(parent_profile, cold_call_offset, 1,
        &argument, cold_target);
    // The hot call site has only an early unresolved sample. Its related
    // callee profile still carries the real heat that the queue must use.
    vj_runtime_feedback_record_call(parent_profile, hot_call_offset, 1,
        &argument, vj_runtime_feedback_observe_call_target(vj_value_null()));
    for (unsigned invocation = 0; invocation < 1024U; ++invocation)
        vj_runtime_feedback_record_invocation(hot_profile);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(module, parent_index, parent_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    unsigned cold_calls = 0;
    unsigned hot_calls = 0;
    for (std::size_t index = 0; index < vj_mid_tier_graph_node_count(graph); ++index) {
        const auto* node = vj_mid_tier_graph_node(graph, index);
        if (!node || node->opcode != VJ_MID_TIER_CALL_DIRECT_TARGET) continue;
        if (node->call_target_function_index == cold_child_index) ++cold_calls;
        if (node->call_target_function_index == hot_child_index) ++hot_calls;
    }
    // Both children fit the 1024-node graph ceiling individually. Their
    // combined region cost exceeds the 512-unit multi-block budget, so the
    // feedback-ranked queue must spend that budget on the hot child, despite
    // its early miss, and keep the cold direct call as the fallback boundary.
    ASSERT_EQ(cold_calls, 1U);
    ASSERT_EQ(hot_calls, 0U);
    vj_mid_tier_graph_destroy(graph);

    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(module);
}

TEST(mid_tier_single_block_inline_budget_scales_with_feedback_heat) {
    ASSERT_EQ(vj_mid_tier_inline_cost_for_invocations(0), 256U);
    ASSERT_EQ(vj_mid_tier_inline_cost_for_invocations(127), 256U);
    ASSERT_EQ(vj_mid_tier_inline_cost_for_invocations(128), 512U);
}

TEST(mid_tier_inlines_one_block_child_with_static_direct_call) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    vm->native_tier_enabled = false;

    auto* module = bc_module_create("mid-tier-static-direct-child");
    ASSERT_NE(module, nullptr);

    const auto leaf_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    bc_emit_op(module, BC_CONST_I8);
    bc_emit_u8_raw(module, 1);
    bc_emit_op(module, BC_I_ADD);
    bc_emit_op(module, BC_RETURN);
    const auto leaf_name = static_cast<uint32_t>(bc_const_add_string(
        module, "staticDirectLeaf", std::strlen("staticDirectLeaf")));
    BCFuncDef leaf{};
    leaf.name_idx = static_cast<uint16_t>(leaf_name);
    leaf.code_offset = leaf_offset;
    leaf.code_size = static_cast<uint32_t>(module->code_size) - leaf_offset;
    leaf.max_locals = 1;
    leaf.max_stack = 2;
    leaf.param_count = 1;
    ASSERT_EQ(bc_func_add(module, &leaf), 0U);

    const auto child_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    bc_emit_op_u32(module, BC_CALL_W, 0U);
    bc_emit_u8_raw(module, 1U);
    bc_emit_op(module, BC_RETURN);
    const auto child_name = static_cast<uint32_t>(bc_const_add_string(
        module, "staticDirectChild", std::strlen("staticDirectChild")));
    BCFuncDef child{};
    child.name_idx = static_cast<uint16_t>(child_name);
    child.code_offset = child_offset;
    child.code_size = static_cast<uint32_t>(module->code_size) - child_offset;
    child.max_locals = 1;
    child.max_stack = 2;
    child.param_count = 1;
    ASSERT_EQ(bc_func_add(module, &child), 1U);

    const auto caller_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    bc_emit_op_u32(module, BC_CALL_W, 1U);
    bc_emit_u8_raw(module, 1U);
    bc_emit_op(module, BC_RETURN);
    const auto caller_name = static_cast<uint32_t>(bc_const_add_string(
        module, "staticDirectCaller", std::strlen("staticDirectCaller")));
    BCFuncDef caller{};
    caller.name_idx = static_cast<uint16_t>(caller_name);
    caller.code_offset = caller_offset;
    caller.code_size = static_cast<uint32_t>(module->code_size) - caller_offset;
    caller.max_locals = 1;
    caller.max_stack = 2;
    caller.param_count = 1;
    caller.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(module, &caller), 2U);
    ASSERT_EQ(vj_vm_load_module(vm, module), VJ_RESULT_OK);

    auto* leaf_closure = vj::vm::vj_vm_get_module_function_impl(vm, module, 0);
    auto* caller_closure = vj::vm::vj_vm_get_module_function_impl(vm, module, 2);
    ASSERT_NE(leaf_closure, nullptr);
    ASSERT_NE(caller_closure, nullptr);
    leaf_closure->function->baseline_code = vj_baseline_compile(module, &leaf, nullptr);
    ASSERT_NE(leaf_closure->function->baseline_code, nullptr);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* child_profile = vj_runtime_feedback_get_or_create_function(manager, module, 1);
    auto* caller_profile = vj_runtime_feedback_get_or_create_function(manager, module, 2);
    ASSERT_NE(child_profile, nullptr);
    ASSERT_NE(caller_profile, nullptr);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(module, 2, caller_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    unsigned direct_to_leaf = 0;
    unsigned direct_to_child = 0;
    for (std::size_t index = 0; index < vj_mid_tier_graph_node_count(graph); ++index) {
        const auto* node = vj_mid_tier_graph_node(graph, index);
        if (node->opcode != VJ_MID_TIER_CALL_DIRECT_TARGET) continue;
        if (node->call_target_function_index == 0U) ++direct_to_leaf;
        if (node->call_target_function_index == 1U) ++direct_to_child;
    }
    // The child may continue into the pure leaf during recursive admission;
    // the contract under test is that the intermediate static child is not
    // left as a direct call in the caller graph.
    ASSERT_TRUE(direct_to_leaf <= 1U);
    ASSERT_EQ(direct_to_child, 0U);
    vj_mid_tier_graph_destroy(graph);

    caller_closure->function->mid_tier_code = vj_mid_tier_compile(
        module, 2, caller_profile, nullptr);
    ASSERT_NE(caller_closure->function->mid_tier_code, nullptr);
    VjValue argument = vj_value_int(41);
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "staticDirectCaller", &argument, 1, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 42);
    vj_vm_release_returned_value(vm, result);

    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(module);
}

TEST(mid_tier_forwards_branched_typed_result_fields_to_value_slots) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    vm->native_tier_enabled = false;

    auto* module = bc_module_create("mid-tier-branched-typed-result-slots");
    ASSERT_NE(module, nullptr);
    const auto type_index = bc_const_add_type(
        module, BC_TYPE_OBJECT,
        "test:MidTierBranchedTypedResult:struct_2_id_1904:status,value");

    const auto child_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    bc_emit_op_i16(module, BC_JUMP_IF_FALSE, 0);
    const auto false_patch = static_cast<uint32_t>(module->code_size - 2U);
    bc_emit_op_u16(module, BC_O_NEW, static_cast<uint16_t>(type_index));
    bc_emit_op(module, BC_STORE_LOCAL_1);
    bc_emit_op(module, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(module, BC_CONST_I8, 0);
    bc_emit_op_u16(module, BC_O_SET, 0);
    bc_emit_op(module, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(module, BC_CONST_I8, 7);
    bc_emit_op_u16(module, BC_O_SET, 1);
    bc_emit_op(module, BC_LOAD_LOCAL_1);
    bc_emit_op(module, BC_RETURN);
    const auto false_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op_u16(module, BC_O_NEW, static_cast<uint16_t>(type_index));
    bc_emit_op(module, BC_STORE_LOCAL_1);
    bc_emit_op(module, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(module, BC_CONST_I8, 1);
    bc_emit_op_u16(module, BC_O_SET, 0);
    bc_emit_op(module, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(module, BC_CONST_I8, 0);
    bc_emit_op_u16(module, BC_O_SET, 1);
    bc_emit_op(module, BC_LOAD_LOCAL_1);
    bc_emit_op(module, BC_RETURN);
    bc_patch_u16(module, false_patch,
        static_cast<uint16_t>(false_offset - false_patch - 2U));
    BCFuncDef child{};
    child.name_idx = static_cast<uint16_t>(bc_const_add_string(
        module, "branchedTypedResult", std::strlen("branchedTypedResult")));
    child.code_offset = child_offset;
    child.code_size = static_cast<uint32_t>(module->code_size) - child_offset;
    child.max_locals = 2;
    child.max_stack = 3;
    child.param_count = 1;
    ASSERT_EQ(bc_func_add(module, &child), 0U);

    const auto caller_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    bc_emit_op_i16(module, BC_JUMP_IF_FALSE, 0);
    const auto caller_false_patch = static_cast<uint32_t>(module->code_size - 2U);
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    bc_emit_op_u32(module, BC_CALL_W, 0U);
    bc_emit_u8_raw(module, 1U);
    bc_emit_op(module, BC_STORE_LOCAL_1);
    bc_emit_op_i16(module, BC_JUMP, 0);
    const auto caller_end_patch = static_cast<uint32_t>(module->code_size - 2U);
    const auto caller_false_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    bc_emit_op_u32(module, BC_CALL_W, 0U);
    bc_emit_u8_raw(module, 1U);
    bc_emit_op(module, BC_STORE_LOCAL_1);
    const auto caller_end_offset = static_cast<uint32_t>(module->code_size);
    bc_patch_u16(module, caller_false_patch,
        static_cast<uint16_t>(caller_false_offset - caller_false_patch - 2U));
    bc_patch_u16(module, caller_end_patch,
        static_cast<uint16_t>(caller_end_offset - caller_end_patch - 2U));
    bc_emit_op(module, BC_LOAD_LOCAL_1);
    const auto field_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op_u16(module, BC_O_GET, 1);
    bc_emit_op(module, BC_RETURN);
    BCFuncDef caller{};
    caller.name_idx = static_cast<uint16_t>(bc_const_add_string(
        module, "readBranchedTypedResult", std::strlen("readBranchedTypedResult")));
    caller.code_offset = caller_offset;
    caller.code_size = static_cast<uint32_t>(module->code_size) - caller_offset;
    caller.max_locals = 2;
    caller.max_stack = 3;
    caller.param_count = 1;
    caller.return_type = BC_TYPE_I64;
    caller.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(module, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, module), VJ_RESULT_OK);

    auto* child_closure = vj::vm::vj_vm_get_module_function_impl(vm, module, 0);
    auto* caller_closure = vj::vm::vj_vm_get_module_function_impl(vm, module, 1);
    ASSERT_NE(child_closure, nullptr);
    ASSERT_NE(caller_closure, nullptr);
    auto* shape_object = vj::vm::vj_vm_new_typed_object_impl(vm, module, type_index);
    ASSERT_NE(shape_object, nullptr);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* child_profile = vj_runtime_feedback_get_or_create_function(manager, module, 0);
    auto* caller_profile = vj_runtime_feedback_get_or_create_function(manager, module, 1);
    ASSERT_NE(child_profile, nullptr);
    ASSERT_NE(caller_profile, nullptr);
    const auto shape = vj_runtime_feedback_observe_object_shape(
        vj_value_object(shape_object));
    vj_runtime_feedback_record_object_load(
        caller_profile, field_offset, 1, shape, vj_value_int(7));

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(module, 1, caller_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_LOAD_FIELD), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CHECK_OBJECT_SHAPE), nullptr);
    unsigned value_phis = 0;
    for (std::size_t index = 0; index < vj_mid_tier_graph_node_count(graph); ++index) {
        const auto* node = vj_mid_tier_graph_node(graph, index);
        if (node && node->opcode == VJ_MID_TIER_PHI && node->input_count == 2U)
            ++value_phis;
    }
    ASSERT_TRUE(value_phis >= 1U);
    VjMidTierGraphProfile branched_profile{};
    ASSERT_TRUE(vj_mid_tier_graph_profile(graph, &branched_profile));
    ASSERT_TRUE(branched_profile.scalar_replaced_field_load_count >= 1U);
    vj_mid_tier_graph_destroy(graph);

    caller_closure->function->baseline_code = vj_baseline_compile(module, &caller, nullptr);
    ASSERT_NE(caller_closure->function->baseline_code, nullptr);
    caller_closure->function->mid_tier_code = vj_mid_tier_compile(
        module, 1, caller_profile, nullptr);
    ASSERT_NE(caller_closure->function->mid_tier_code, nullptr);

    VjValue argument = vj_value_bool(true);
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "readBranchedTypedResult", &argument, 1, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 7);
    vj_vm_release_returned_value(vm, result);
    argument = vj_value_bool(false);
    ASSERT_EQ(vj_vm_call(vm, "readBranchedTypedResult", &argument, 1, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 0);
    vj_vm_release_returned_value(vm, result);
    ASSERT_EQ(child_closure->function->baseline_child_execution_count, 0U);

    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(module);
}

TEST(mid_tier_specializes_typed_call_result_field_load) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    vm->native_tier_enabled = false;

    auto* module = bc_module_create("mid-tier-typed-call-result-field");
    ASSERT_NE(module, nullptr);
    const auto type_index = bc_const_add_type(
        module, BC_TYPE_OBJECT,
        "test:TypedCallResult:struct_2_id_1905:status,value");

    const auto child_offset = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    bc_emit_op_i16(module, BC_JUMP_IF_FALSE, 0);
    const auto child_false_patch = static_cast<std::uint32_t>(
        module->code_size - 2U);
    bc_emit_op_u16(module, BC_O_NEW, static_cast<std::uint16_t>(type_index));
    bc_emit_op(module, BC_STORE_LOCAL_1);
    bc_emit_op(module, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(module, BC_CONST_I8, 1);
    bc_emit_op_u16(module, BC_O_SET, 0);
    bc_emit_op(module, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(module, BC_CONST_I8, 42);
    bc_emit_op_u16(module, BC_O_SET, 1);
    bc_emit_op(module, BC_LOAD_LOCAL_1);
    bc_emit_op(module, BC_RETURN);
    const auto child_false_offset = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op_u16(module, BC_O_NEW, static_cast<std::uint16_t>(type_index));
    bc_emit_op(module, BC_STORE_LOCAL_1);
    bc_emit_op(module, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(module, BC_CONST_I8, 0);
    bc_emit_op_u16(module, BC_O_SET, 0);
    bc_emit_op(module, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(module, BC_CONST_I8, 0);
    bc_emit_op_u16(module, BC_O_SET, 1);
    bc_emit_op(module, BC_LOAD_LOCAL_1);
    bc_emit_op(module, BC_RETURN);
    bc_patch_u16(module, child_false_patch, static_cast<std::uint16_t>(
        child_false_offset - child_false_patch - 2U));
    BCFuncDef child{};
    child.name_idx = static_cast<std::uint16_t>(bc_const_add_string(
        module, "typedCallResultChild", std::strlen("typedCallResultChild")));
    child.code_offset = child_offset;
    child.code_size = static_cast<std::uint32_t>(module->code_size) - child_offset;
    child.max_locals = 2;
    child.max_stack = 2;
    child.param_count = 1;
    ASSERT_EQ(bc_func_add(module, &child), 0U);

    const auto caller_offset = static_cast<std::uint32_t>(module->code_size);
    const auto target_name = bc_const_add_string(
        module, "typedCallResultTarget", std::strlen("typedCallResultTarget"));
    bc_emit_op_u16(module, BC_LOAD_GLOBAL, static_cast<std::uint16_t>(target_name));
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(module, BC_CALL, 1);
    bc_emit_op(module, BC_STORE_LOCAL_1);
    bc_emit_op(module, BC_LOAD_LOCAL_1);
    const auto field_offset = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op_u16(module, BC_O_GET, 1);
    bc_emit_op(module, BC_RETURN);
    BCFuncDef caller{};
    caller.name_idx = static_cast<std::uint16_t>(bc_const_add_string(
        module, "readTypedCallResult", std::strlen("readTypedCallResult")));
    caller.code_offset = caller_offset;
    caller.code_size = static_cast<std::uint32_t>(module->code_size) - caller_offset;
    caller.max_locals = 2;
    caller.max_stack = 2;
    caller.param_count = 1;
    caller.return_type = BC_TYPE_I64;
    caller.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(module, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, module), VJ_RESULT_OK);

    auto* child_closure = vj::vm::vj_vm_get_module_function_impl(vm, module, 0);
    auto* caller_closure = vj::vm::vj_vm_get_module_function_impl(vm, module, 1);
    ASSERT_NE(child_closure, nullptr);
    ASSERT_NE(caller_closure, nullptr);
    ASSERT_TRUE(vj_vm_define_global(
        vm, "typedCallResultTarget", vj_value_function(child_closure->function)));
    auto* shape_object = vj::vm::vj_vm_new_typed_object_impl(vm, module, type_index);
    ASSERT_NE(shape_object, nullptr);
    ASSERT_TRUE(vj_vm_define_global(
        vm, "typedCallResultRoot", vj_value_object(shape_object)));

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* caller_profile = vj_runtime_feedback_get_or_create_function(
        manager, module, 1U);
    auto* child_profile = vj_runtime_feedback_get_or_create_function(
        manager, module, 0U);
    ASSERT_NE(caller_profile, nullptr);
    ASSERT_NE(child_profile, nullptr);
    const auto shape = vj_runtime_feedback_observe_object_shape(
        vj_value_object(shape_object));
    vj_runtime_feedback_record_object_load(
        caller_profile, field_offset, 1U, shape, vj_value_int(42));
    vj_runtime_feedback_resolve_static_global_targets(caller_profile, vm);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(module, 1U, caller_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    const auto* known_call = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_CALL_KNOWN_TARGET);
    ASSERT_NE(known_call, nullptr);
    const auto* typed_load = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_TYPED_FIELD_LOAD);
    ASSERT_NE(typed_load, nullptr);
    ASSERT_EQ(typed_load->field_index, 1U);
    ASSERT_EQ(typed_load->typed_result_type_id, shape_object->type_id);
    ASSERT_EQ(typed_load->typed_result_field_count, 2U);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CHECK_INT64), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_GENERIC_LOAD_FIELD), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_LOAD_FIELD), nullptr);
    VjMidTierGraphProfile profile{};
    ASSERT_TRUE(vj_mid_tier_graph_profile(graph, &profile));
    ASSERT_EQ(profile.typed_field_load_operation_count, 1U);
    ASSERT_EQ(profile.dynamic_boundary_count, 0U);
    vj_mid_tier_graph_destroy(graph);

    caller_closure->function->baseline_code = vj_baseline_compile(
        module, &caller, nullptr);
    ASSERT_NE(caller_closure->function->baseline_code, nullptr);
    caller_closure->function->mid_tier_code = vj_mid_tier_compile(
        module, 1U, caller_profile, nullptr);
    ASSERT_NE(caller_closure->function->mid_tier_code, nullptr);

    VjValue argument = vj_value_bool(true);
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "readTypedCallResult", &argument, 1, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 42);
    vj_vm_release_returned_value(vm, result);
    argument = vj_value_bool(false);
    ASSERT_EQ(vj_vm_call(vm, "readTypedCallResult", &argument, 1, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 0);
    vj_vm_release_returned_value(vm, result);

    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(module);
}

TEST(vm_direct_dispatch_function_value_inlines_pure_handler) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = true;
    vm->native_tier_enabled = false;

    auto* mod = bc_module_create("direct-dispatch-function-tier");
    ASSERT_NE(mod, nullptr);
    const auto target_name = bc_const_add_string(mod, "ordinaryTarget", 14);
    const auto dispatch_name = bc_const_add_string(mod, "_call_fn2_direct", 16);

    const auto target_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef target{};
    target.name_idx = static_cast<uint16_t>(target_name);
    target.code_offset = target_offset;
    target.code_size = static_cast<uint32_t>(mod->code_size) - target_offset;
    target.max_locals = 2;
    target.max_stack = 1;
    target.param_count = 2;
    target.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &target), 0U);

    const auto caller_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(dispatch_name));
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(target_name));
    bc_emit_op_u8(mod, BC_CONST_I8, 41);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    const auto call_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 3);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef caller{};
    caller.name_idx = static_cast<uint16_t>(bc_const_add_string(
        mod, "dispatchCaller", 14));
    caller.code_offset = caller_offset;
    caller.code_size = static_cast<uint32_t>(mod->code_size) - caller_offset;
    caller.max_locals = 0;
    caller.max_stack = 5;
    caller.param_count = 0;
    caller.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    auto* target_closure = vj::vm::vj_vm_get_module_function_impl(vm, mod, 0);
    auto* caller_closure = vj::vm::vj_vm_get_module_function_impl(vm, mod, 1);
    ASSERT_NE(target_closure, nullptr);
    ASSERT_NE(caller_closure, nullptr);
    ASSERT_TRUE(vj_vm_define_global(
        vm, "ordinaryTarget", vj_value_function(target_closure->function)));

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* target_profile = vj_runtime_feedback_get_or_create_function(
        manager, mod, 0);
    ASSERT_NE(target_profile, nullptr);
    target_closure->function->runtime_profile = target_profile;
    target_closure->function->baseline_code = vj_baseline_compile(
        mod, &target, nullptr);
    target_closure->function->mid_tier_code = vj_mid_tier_compile(
        mod, 0, target_profile, nullptr);
    ASSERT_NE(target_closure->function->baseline_code, nullptr);
    ASSERT_NE(target_closure->function->mid_tier_code, nullptr);

    caller_closure->function->baseline_code = vj_baseline_compile(
        mod, &caller, nullptr);
    ASSERT_NE(caller_closure->function->baseline_code, nullptr);

    VjValue dispatch_value = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "_call_fn2_direct", &dispatch_value));
    VjRuntimeFunctionFeedback* const caller_profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    ASSERT_NE(caller_profile, nullptr);
    caller_closure->function->runtime_profile = caller_profile;
    VjValue dispatch_arguments[] = {
        dispatch_value, vj_value_int(41), vj_value_int(1),
    };
    vj_runtime_feedback_record_call(
        caller_profile, call_offset, 3, dispatch_arguments,
        vj_runtime_feedback_observe_call_target(dispatch_value));
    vj_runtime_feedback_record_dispatch_target(
        caller_profile, call_offset,
        vj_runtime_feedback_observe_call_target(
            vj_value_function(target_closure->function)));
    caller_closure->function->mid_tier_code = vj_mid_tier_compile(
        mod, 1, caller_profile, nullptr);
    ASSERT_NE(caller_closure->function->mid_tier_code, nullptr);

    VjMidTierGraph* caller_graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(
        mod, 1, caller_profile, &caller_graph), VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(caller_graph, nullptr);
    bool saw_dispatch_target_guard = false;
    bool saw_wrapper_target_guard = false;
    bool saw_residual_call = false;
    const auto dispatch_target_descriptor =
        vj_runtime_feedback_observe_call_target(dispatch_value);
    for (std::size_t index = 0;
         index < vj_mid_tier_graph_node_count(caller_graph); ++index) {
        const VjMidTierNodeView* const node =
            vj_mid_tier_graph_node(caller_graph, index);
        if (!node) continue;
        if (node->opcode == VJ_MID_TIER_CALL_KNOWN_TARGET ||
            node->opcode == VJ_MID_TIER_CALL_DIRECT_TARGET ||
            node->opcode == VJ_MID_TIER_CALL_GENERIC) {
            saw_residual_call = true;
        }
        if (node->opcode != VJ_MID_TIER_CHECK_CALL_TARGET) continue;
        if (node->call_target_identity == target_closure->function) {
            saw_dispatch_target_guard = true;
        }
        if (dispatch_target_descriptor.valid &&
            node->call_target_identity == dispatch_target_descriptor.identity &&
            node->argument_count == 3U) {
            saw_wrapper_target_guard = true;
        }
    }
    ASSERT_TRUE(saw_dispatch_target_guard);
    ASSERT_TRUE(saw_wrapper_target_guard);
    ASSERT_FALSE(saw_residual_call);
    vj_mid_tier_graph_destroy(caller_graph);

    VjValue result = vj_value_null();
    ASSERT_EQ(vj::vm::vj_vm_invoke_baseline_tier_impl(
        vm, caller_closure, 0, nullptr, &result),
        vj::vm::VjTierInvokeResult::Success);
    ASSERT_TRUE(vj_is_bool(result));
    ASSERT_TRUE(vj_as_bool(result));
    ASSERT_EQ(target_closure->function->mid_tier_execution_count, 0U);
    ASSERT_EQ(target_closure->function->baseline_child_execution_count, 0U);
    const VjRuntimeOperationFeedback* const dispatch_operation =
        vj_runtime_feedback_get_operation(caller_profile, call_offset);
    ASSERT_NE(dispatch_operation, nullptr);
    ASSERT_EQ(dispatch_operation->dispatch_targets.state,
              VJ_RUNTIME_FEEDBACK_MONOMORPHIC);
    ASSERT_EQ(dispatch_operation->dispatch_targets.targets[0].identity,
              target_closure->function);
    ASSERT_EQ(dispatch_operation->dispatch_targets.targets[0].function,
              target_closure->function);
    ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
    ASSERT_EQ(vm->active_baseline_frame, nullptr);

    VjNative* const rebound_handler = vj_native_new(
        "reboundDispatchHandler", 2, direct_dispatch_probe);
    ASSERT_NE(rebound_handler, nullptr);
    ASSERT_TRUE(vj_vm_define_global(
        vm, "ordinaryTarget",
        vj_value_obj(reinterpret_cast<VjObj*>(rebound_handler))));
    result = vj_value_null();
    ASSERT_EQ(vj::vm::vj_vm_invoke_baseline_tier_impl(
        vm, caller_closure, 0, nullptr, &result),
        vj::vm::VjTierInvokeResult::Success);
    ASSERT_TRUE(vj_is_bool(result));
    ASSERT_TRUE(vj_as_bool(result));
    ASSERT_TRUE(caller_closure->function->mid_tier_deopt_count > 0U);
    ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
    ASSERT_EQ(vm->active_baseline_frame, nullptr);

    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(vm_native_runtime_bridge_enters_installed_tier) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = true;
    vm->native_tier_enabled = false;

    auto* mod = bc_module_create("native-runtime-bridge-tier");
    ASSERT_NE(mod, nullptr);
    const auto target_name = bc_const_add_string(mod, "runtimeTarget", 13);
    const auto target_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef target{};
    target.name_idx = static_cast<uint16_t>(target_name);
    target.code_offset = target_offset;
    target.code_size = static_cast<uint32_t>(mod->code_size) - target_offset;
    target.max_locals = 2;
    target.max_stack = 1;
    target.param_count = 2;
    target.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &target), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    auto* closure = vj::vm::vj_vm_get_module_function_impl(vm, mod, 0);
    ASSERT_NE(closure, nullptr);
    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    closure->function->runtime_profile = profile;
    closure->function->baseline_code = vj_baseline_compile(mod, &target, nullptr);
    closure->function->mid_tier_code = vj_mid_tier_compile(mod, 0, profile, nullptr);
    ASSERT_NE(closure->function->baseline_code, nullptr);
    ASSERT_NE(closure->function->mid_tier_code, nullptr);

    VjVM* const previous_vm = vj::vm::vj_vm_native_enter_impl(vm);
    int const dispatch_result = vj_vm_try_native_dispatch_function_value_impl(
        static_cast<int64_t>(vj_value_function(closure->function).bits),
        static_cast<int64_t>(vj_value_int(41).bits),
        static_cast<int64_t>(vj_value_int(1).bits));
    vj::vm::vj_vm_native_leave_impl(previous_vm);

    ASSERT_EQ(dispatch_result, 1);
    ASSERT_EQ(closure->function->mid_tier_execution_count, 1U);
    ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
    ASSERT_EQ(vm->active_baseline_frame, nullptr);

    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(exception_unwind_closes_only_discarded_captures) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    auto* mod = bc_module_create("exception-capture-lifetime");
    bc_emit_op(mod, BC_HALT);
    BCFuncDef function{};
    function.name_idx = bc_const_add_string(mod, "captureOwner", 12);
    function.code_size = 1;
    function.max_locals = 1;
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    auto* closure = vj::vm::vj_vm_get_module_function_impl(vm, mod, 0);
    ASSERT_NE(closure, nullptr);
    ASSERT_TRUE(vj_vm_push(vm, vj_value_closure(closure)));
    ASSERT_TRUE(vj_stack_push_frame(&vm->stack, closure, 0));
    auto* owner_slot = vj_stack_current_frame(&vm->stack)->slots;
    *owner_slot = vj_value_int(17);
    auto* owner_capture = vj_stack_capture_upvalue(&vm->stack, owner_slot);
    ASSERT_NE(owner_capture, nullptr);
    ASSERT_TRUE(vj_vm_push_exception_handler(vm, mod->code, nullptr));
    ASSERT_TRUE(vj_vm_push(vm, vj_value_closure(closure)));
    ASSERT_TRUE(vj_stack_push_frame(&vm->stack, closure, 0));
    auto* child_slot = vj_stack_current_frame(&vm->stack)->slots;
    *child_slot = vj_value_int(29);
    auto* child_capture = vj_stack_capture_upvalue(&vm->stack, child_slot);
    ASSERT_NE(child_capture, nullptr);
    ASSERT_EQ(vj_vm_throw(vm, 0, "capture unwind"), VJ_RESULT_EXCEPTION);
    ASSERT_EQ(vm->stack.call_stack.frame_count, 1U);
    // Reusing discarded storage must not change the escaped capture.
    *child_slot = vj_value_int(99);
    ASSERT_EQ(vj_as_int(*child_capture->location), 29);
    ASSERT_TRUE(child_capture->is_closed);
    ASSERT_FALSE(owner_capture->is_closed);
    *owner_slot = vj_value_int(18);
    ASSERT_EQ(vj_as_int(*owner_capture->location), 18);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(nested_interpreter_yields_before_ancestor_exception_handler) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = false;
    auto* mod = bc_module_create("exception-transfer-boundary");
    const auto caught_name = bc_const_add_string(mod, "caughtCount", 11);
    bc_emit_op(mod, BC_CATCH);
    bc_emit_op(mod, BC_POP);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op_u16(mod, BC_STORE_GLOBAL, static_cast<uint16_t>(caught_name));
    bc_emit_op_u8(mod, BC_CONST_I8, 42);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef root{};
    root.name_idx = bc_const_add_string(mod, "handlerOwner", 12);
    root.code_size = static_cast<uint32_t>(mod->code_size);
    root.max_stack = 1;
    ASSERT_EQ(bc_func_add(mod, &root), 0U);
    BCFuncDef child{};
    child.name_idx = bc_const_add_string(mod, "throwChild", 10);
    child.code_offset = static_cast<uint32_t>(mod->code_size);
    const auto message = bc_const_add_string(mod, "boundary", 8);
    bc_emit_op_u16(mod, BC_CONST, static_cast<uint16_t>(message));
    bc_emit_op(mod, BC_THROW);
    child.code_size = static_cast<uint32_t>(mod->code_size) - child.code_offset;
    child.max_stack = 1;
    ASSERT_EQ(bc_func_add(mod, &child), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    ASSERT_TRUE(vj_vm_set_global(vm, "caughtCount", vj_value_int(0)));
    auto* root_closure = vj::vm::vj_vm_get_module_function_impl(vm, mod, 0);
    auto* child_closure = vj::vm::vj_vm_get_module_function_impl(vm, mod, 1);
    ASSERT_NE(root_closure, nullptr);
    ASSERT_NE(child_closure, nullptr);
    ASSERT_TRUE(vj_vm_push(vm, vj_value_closure(root_closure)));
    ASSERT_TRUE(vj_stack_push_frame(&vm->stack, root_closure, 0));
    ASSERT_TRUE(vj_vm_push_exception_handler(vm, mod->code, nullptr));
    ASSERT_TRUE(vj_vm_push(vm, vj_value_closure(child_closure)));
    ASSERT_TRUE(vj_stack_push_frame(&vm->stack, child_closure, 0));
    vm->current_module = mod;
    vm->ip = mod->code + child.code_offset;
    vm->stop_at_frame_depth = true;
    vm->target_frame_depth = 1;
    ASSERT_EQ(vj_vm_run(vm), VJ_RESULT_EXCEPTION);
    ASSERT_EQ(vm->stack.call_stack.frame_count, 1U);
    ASSERT_EQ(vm->ip, mod->code);
    VjValue caught = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "caughtCount", &caught));
    ASSERT_EQ(vj_as_int(caught), 0);
    ASSERT_TRUE(vj_vm_has_exception(vm));
    // Only the owning invocation resumes the catch and consumes its payload.
    vm->target_frame_depth = 0;
    ASSERT_EQ(vj_vm_run(vm), VJ_RESULT_OK);
    ASSERT_TRUE(vj_vm_get_global(vm, "caughtCount", &caught));
    ASSERT_EQ(vj_as_int(caught), 1);
    ASSERT_EQ(vj_as_int(vj_vm_pop(vm)), 42);
    ASSERT_FALSE(vj_vm_has_exception(vm));
    ASSERT_EQ(vj_vm_get_error(vm), VJ_RESULT_OK);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

static unsigned managed_entry_loop_ticks = 0;
static VjValue managed_entry_loop_tick(int count, VjValue*) {
    ASSERT_EQ(count, 0);
    return vj_value_bool(managed_entry_loop_ticks++ < 3);
}

TEST(mid_tier_entry_backedge_initializes_parameters_once) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    auto* mod = bc_module_create("borrowed-entry-loop");
    const auto tick_name = bc_const_add_string(mod, "entryLoopTick", 13);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(tick_name));
    const auto call_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 0);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const auto exit_patch = static_cast<uint32_t>(mod->code_size - 2);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    const auto add_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_STORE_LOCAL_0);
    const auto jump_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_i16(mod, BC_JUMP, -static_cast<int16_t>(jump_offset + 3));
    const auto exit_offset = static_cast<uint32_t>(mod->code_size);
    bc_patch_u16(mod, exit_patch, static_cast<uint16_t>(exit_offset - exit_patch - 2));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef definition{};
    definition.name_idx = bc_const_add_string(mod, "entryLoop", 9);
    definition.code_size = static_cast<uint32_t>(mod->code_size);
    definition.max_stack = 2;
    definition.max_locals = 1;
    definition.param_count = 1;
    definition.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &definition), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    ASSERT_TRUE(vj_vm_register_native(vm, "entryLoopTick", managed_entry_loop_tick, 0));
    VjValue tick = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "entryLoopTick", &tick));
    auto* manager = vj_runtime_feedback_manager_create();
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    for (unsigned i = 0; i < 8; ++i) {
        vj_runtime_feedback_record_call(profile, call_offset, 0, nullptr,
            vj_runtime_feedback_observe_call_target(tick));
        vj_runtime_feedback_record_binary(profile, add_offset,
            vj_value_int(41), vj_value_int(1), vj_value_int(42));
    }
    auto* closure = vm->constant_caches[0].functions[0];
    auto* fn = closure->function;
    fn->baseline_code = vj_baseline_compile(mod, &definition, nullptr);
    fn->mid_tier_code = vj_mid_tier_compile(mod, 0, profile, nullptr);
    ASSERT_NE(fn->baseline_code, nullptr);
    ASSERT_NE(fn->mid_tier_code, nullptr);
    VjBaselineFrame caller{};
    caller.vm = vm;
    caller.slots = vm->stack.value_stack.values;
    caller.slot_capacity = vm->stack.value_stack.capacity;
    VjValue input = vj_value_int(41);
    VjValue result = vj_value_null();
    managed_entry_loop_ticks = 0;
    ASSERT_EQ(vj::vm::vj_vm_invoke_baseline_child_values_impl(
        &caller, closure, 1, &input, &result), vj::vm::VjTierInvokeResult::Success);
    ASSERT_EQ(vj_as_int(result), 44);
    ASSERT_EQ(managed_entry_loop_ticks, 4U);
    ASSERT_EQ(vj_as_int(input), 41);
    ASSERT_EQ(fn->mid_tier_execution_count, 1U);
    ASSERT_EQ(fn->mid_tier_deopt_count, 0U);
    ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_reads_borrowed_parameters_and_materializes_deopt) {
    auto* mod = bc_module_create("borrowed-parameter-inputs");
    ASSERT_NE(mod, nullptr);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    const auto add_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef definition{};
    definition.name_idx = bc_const_add_string(mod, "borrowedAdd", 11);
    definition.code_size = static_cast<uint32_t>(mod->code_size);
    definition.max_stack = 2;
    definition.max_locals = 2;
    definition.param_count = 2;
    ASSERT_EQ(bc_func_add(mod, &definition), 0U);
    auto* manager = vj_runtime_feedback_manager_create();
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    for (unsigned i = 0; i < 8; ++i)
        vj_runtime_feedback_record_binary(profile, add_offset,
            vj_value_int(41), vj_value_int(1), vj_value_int(42));
    auto* code = vj_mid_tier_compile(mod, 0, profile, nullptr);
    ASSERT_NE(code, nullptr);
    VjValue slots[4] = {vj_value_int(9), vj_value_int(8)};
    VjValue inputs[] = {vj_value_int(41), vj_value_int(1)};
    VjValue result = vj_value_null();
    VjBaselineFrame frame{};
    frame.module = mod;
    frame.slots = slots;
    frame.local_count = 2;
    frame.slot_capacity = 4;
    frame.stack_top = 2;
    frame.result = &result;
    frame.entry_arguments = inputs;
    ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
    ASSERT_EQ(vj_as_int(result), 42);
    ASSERT_EQ(vj_as_int(slots[0]), 9);
    ASSERT_EQ(vj_as_int(slots[1]), 8);
    ASSERT_EQ(vj_as_int(inputs[0]), 41);
    ASSERT_EQ(vj_as_int(inputs[1]), 1);
    inputs[1] = vj_value_bool(true);
    ASSERT_FALSE(vj_mid_tier_execute(code, &frame));
    // The compiler's temporary graph is gone. Recovery must still expose
    // the identity and exact state selected by the generated guard exit.
    ASSERT_NE(frame.deopt_state, nullptr);
    ASSERT_EQ(frame.deopt_state->module, mod);
    ASSERT_EQ(frame.deopt_state->function_index, 0U);
    ASSERT_EQ(frame.deopt_state->bytecode_offset, add_offset);
    ASSERT_EQ(frame.deopt_state->local_count, 2U);
    ASSERT_EQ(frame.deopt_state->stack_count, 2U);
    ASSERT_EQ(frame.deopt_state->locals[0].kind, VJ_MID_TIER_FRAME_VALUE_NODE);
    ASSERT_EQ(frame.bytecode_offset, add_offset);
    ASSERT_EQ(frame.stack_top, 4U);
    ASSERT_EQ(slots[0].bits, inputs[0].bits);
    ASSERT_EQ(slots[1].bits, inputs[1].bits);
    ASSERT_EQ(slots[2].bits, inputs[0].bits);
    ASSERT_EQ(slots[3].bits, inputs[1].bits);
    ASSERT_EQ(vj_as_int(inputs[0]), 41);
    ASSERT_TRUE(vj_is_bool(inputs[1]));
    // A reused standalone frame without a borrowed view still reads its
    // current physical locals, not a pointer retained by the previous entry.
    frame.entry_arguments = nullptr;
    frame.stack_top = 2;
    slots[0] = vj_value_int(9);
    slots[1] = vj_value_int(8);
    ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
    ASSERT_EQ(vj_as_int(result), 17);
    ASSERT_EQ(frame.deopt_state, nullptr);
    ASSERT_EQ(frame.entry_arguments, nullptr);
    vj_mid_tier_destroy(code);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(mid_tier_nested_typed_managed_call_preserves_scalar_frame) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    vm->native_tier_enabled = false;
    auto* module = bc_module_create("nested-typed-entry-scalar");
    ASSERT_NE(module, nullptr);
    BCCallParameterConstraint constraint[] = {{0, VJ_TYPE_INT}};

    const auto target_offset = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    const auto jump = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op_i16(module, BC_JUMP_IF_FALSE, 0);
    bc_emit_op_u8(module, BC_CONST_I8, 1);
    bc_emit_op_u16(module, BC_A_NEW, 0);
    bc_emit_op(module, BC_POP);
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    bc_emit_op(module, BC_RETURN);
    const auto false_offset = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op_u8(module, BC_CONST_I8, 0);
    bc_emit_op(module, BC_RETURN);
    bc_patch_u16(module, jump + 1,
                 static_cast<std::uint16_t>(false_offset - jump - 3U));
    const auto target_name = bc_const_add_string(
        module, "nestedTypedTarget", std::strlen("nestedTypedTarget"));
    BCFuncDef target{};
    target.name_idx = static_cast<std::uint16_t>(target_name);
    target.code_offset = target_offset;
    target.code_size = static_cast<std::uint32_t>(module->code_size) - target_offset;
    target.max_locals = 1;
    target.max_stack = 2;
    target.param_count = 1;
    target.return_type = BC_TYPE_I64;
    target.flags = BC_FUNC_FLAG_EXPORTED;
    target.has_call_contract = true;
    target.constraint_count = 1;
    target.parameter_constraints = constraint;
    ASSERT_EQ(bc_func_add(module, &target), 0U);

    const auto child_offset = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    const auto child_jump = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op_i16(module, BC_JUMP_IF_FALSE, 0);
    bc_emit_op_u16(module, BC_LOAD_GLOBAL,
                   static_cast<std::uint16_t>(target_name));
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    const auto child_call_offset = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op_u8(module, BC_CALL, 1);
    bc_emit_op(module, BC_RETURN);
    const auto child_false_offset = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op_u16(module, BC_LOAD_GLOBAL,
                   static_cast<std::uint16_t>(target_name));
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(module, BC_CALL, 1);
    bc_emit_op(module, BC_RETURN);
    bc_patch_u16(module, child_jump + 1,
                 static_cast<std::uint16_t>(child_false_offset - child_jump - 3U));
    const auto child_name = bc_const_add_string(
        module, "nestedTypedChild", std::strlen("nestedTypedChild"));
    BCFuncDef child{};
    child.name_idx = static_cast<std::uint16_t>(child_name);
    child.code_offset = child_offset;
    child.code_size = static_cast<std::uint32_t>(module->code_size) - child_offset;
    child.max_locals = 1;
    child.max_stack = 2;
    child.param_count = 1;
    child.return_type = BC_TYPE_I64;
    child.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(module, &child), 1U);

    const auto parent_offset = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(module, BC_CONST_I8, 0);
    const auto parent_add_offset = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op(module, BC_I_ADD);
    bc_emit_op(module, BC_STORE_LOCAL_1);
    bc_emit_op_u16(module, BC_LOAD_GLOBAL,
                   static_cast<std::uint16_t>(child_name));
    bc_emit_op(module, BC_LOAD_LOCAL_1);
    const auto parent_call_offset = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op_u8(module, BC_CALL, 1);
    bc_emit_op(module, BC_RETURN);
    const auto parent_name = bc_const_add_string(
        module, "nestedTypedParent", std::strlen("nestedTypedParent"));
    BCFuncDef parent{};
    parent.name_idx = static_cast<std::uint16_t>(parent_name);
    parent.code_offset = parent_offset;
    parent.code_size = static_cast<std::uint32_t>(module->code_size) - parent_offset;
    parent.max_locals = 2;
    parent.max_stack = 2;
    parent.param_count = 1;
    parent.return_type = BC_TYPE_I64;
    parent.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(module, &parent), 2U);
    ASSERT_EQ(vj_vm_load_module(vm, module), VJ_RESULT_OK);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, module, 2U);
    auto* child_profile = vj_runtime_feedback_get_or_create_function(
        manager, module, 1U);
    ASSERT_NE(profile, nullptr);
    ASSERT_NE(child_profile, nullptr);
    auto* target_closure = vj::vm::vj_vm_get_module_function_impl(vm, module, 0U);
    auto* child_closure = vj::vm::vj_vm_get_module_function_impl(vm, module, 1U);
    ASSERT_NE(target_closure, nullptr);
    ASSERT_NE(child_closure, nullptr);
    ASSERT_TRUE(vj_vm_define_global(vm, "nestedTypedTarget",
                                    vj_value_function(target_closure->function)));
    ASSERT_TRUE(vj_vm_define_global(vm, "nestedTypedChild",
                                    vj_value_function(child_closure->function)));
    VjValue argument = vj_value_int(41);
    const auto target_value = vj_value_function(target_closure->function);
    const auto child_value = vj_value_function(child_closure->function);
    vj_runtime_feedback_record_call(
        child_profile, child_call_offset, 1, &argument,
        vj_runtime_feedback_observe_call_target(target_value));
    vj_runtime_feedback_record_call(
        profile, parent_call_offset, 1, &argument,
        vj_runtime_feedback_observe_call_target(child_value));
    for (std::int64_t value = 0; value < 24; ++value) {
        vj_runtime_feedback_record_binary(
            profile, parent_add_offset, vj_value_int(value), vj_value_int(0),
            vj_value_int(value));
    }
    vj_runtime_feedback_resolve_static_global_targets(profile, vm);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(module, 2U, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    const VjMidTierNodeView* call = nullptr;
    for (std::size_t index = 0; index < vj_mid_tier_graph_node_count(graph);
         ++index) {
        const auto* candidate = vj_mid_tier_graph_node(graph, index);
        if (candidate->opcode == VJ_MID_TIER_CALL_KNOWN_TARGET &&
            candidate->call_target_function_index == 0U) {
            call = candidate;
            break;
        }
    }
    ASSERT_NE(call, nullptr);
    ASSERT_EQ(call->call_target_function_index, 0U);
    ASSERT_EQ(call->argument_count, 1U);
    ASSERT_NE(call->frame_state, nullptr);
    const auto argument_stack = call->frame_state->result_stack_index + 1U;
    ASSERT_TRUE(argument_stack < call->frame_state->stack_count);
    ASSERT_EQ(call->frame_state->stack[argument_stack].representation,
              VJ_MID_TIER_REP_INT64);

    VjValue invocation_argument = vj_value_int(41);
    auto* parent_closure = vj::vm::vj_vm_get_module_function_impl(vm, module, 2U);
    ASSERT_NE(parent_closure, nullptr);
    parent_closure->function->baseline_code = vj_baseline_compile(
        module, &parent, nullptr);
    ASSERT_NE(parent_closure->function->baseline_code, nullptr);
    parent_closure->function->mid_tier_code = vj_mid_tier_compile(
        module, 2U, profile, nullptr);
    ASSERT_NE(parent_closure->function->mid_tier_code, nullptr);
    VjValue result = vj_value_null();
    vm->gc_next_threshold = 0;
    const auto collections_before = vm->gc_collections;
    ASSERT_EQ(vj_vm_call(vm, "nestedTypedParent", &invocation_argument, 1, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 41);
    ASSERT_TRUE(vm->gc_collections > collections_before);

    VjValue invalid_argument = vj_value_bool(true);
    result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "nestedTypedParent", &invalid_argument, 1, &result),
              VJ_RESULT_TYPE_ERROR);
    ASSERT_EQ(parent_closure->function->mid_tier_deopt_count, 1U);
    vj_vm_clear_error(vm);

    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(module);
}

TEST(mid_tier_recovers_inlined_entry_arguments_after_root_slot_materialization) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = true;
    auto* mod = bc_module_create("inlined-entry-argument-recovery");
    ASSERT_NE(mod, nullptr);

    const char* const type_descriptor =
        "test:EntryArgumentThing:struct_1_id_901:value";
    const char* const other_type_descriptor =
        "test:OtherEntryArgumentThing:struct_1_id_902:value";
    const auto type_index = bc_const_add_string(
        mod, type_descriptor, std::strlen(type_descriptor));
    const auto other_type_index = bc_const_add_string(
        mod, other_type_descriptor, std::strlen(other_type_descriptor));
    BCCallParameterConstraint child_constraints[] = {
        {0, VJ_TYPE_ANY}, {1, VJ_TYPE_INT},
    };

    const auto child_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const auto branch_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const auto first_load_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_GET, 0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const auto second_path_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_patch_u16(mod, branch_offset + 1,
                 static_cast<std::uint16_t>(second_path_offset -
                                            (branch_offset + 3)));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const auto second_load_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_GET, 0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef child{};
    child.name_idx = bc_const_add_string(mod, "readEntryArgument", 17);
    child.code_offset = child_offset;
    child.code_size = static_cast<std::uint32_t>(mod->code_size) - child_offset;
    child.max_stack = 3;
    child.max_locals = 2;
    child.param_count = 2;
    child.flags = BC_FUNC_FLAG_EXPORTED;
    child.has_call_contract = true;
    child.constraint_count = 2;
    child.parameter_constraints = child_constraints;
    ASSERT_EQ(bc_func_add(mod, &child), 0U);

    const auto parent_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 2);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef parent{};
    parent.name_idx = bc_const_add_string(mod, "forwardEntryArgument", 20);
    parent.code_offset = parent_offset;
    parent.code_size = static_cast<std::uint32_t>(mod->code_size) - parent_offset;
    parent.max_stack = 3;
    parent.max_locals = 2;
    parent.param_count = 2;
    parent.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &parent), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjObject* const object = vj::vm::vj_vm_new_typed_object_impl(
        vm, mod, type_index);
    VjObject* const other_object = vj::vm::vj_vm_new_typed_object_impl(
        vm, mod, other_type_index);
    ASSERT_NE(object, nullptr);
    ASSERT_NE(other_object, nullptr);
    object->fields[0] = vj_value_int(41);
    other_object->fields[0] = vj_value_int(73);
    const auto shape = vj_runtime_feedback_observe_object_shape(
        vj_value_object(object));
    ASSERT_TRUE(shape.valid);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* child_profile = vj_runtime_feedback_get_or_create_function(
        manager, mod, 0);
    auto* parent_profile = vj_runtime_feedback_get_or_create_function(
        manager, mod, 1);
    ASSERT_NE(child_profile, nullptr);
    ASSERT_NE(parent_profile, nullptr);
    for (unsigned sample = 0; sample < 24; ++sample) {
        vj_runtime_feedback_record_object_load(
            child_profile, first_load_offset, 0, shape, vj_value_int(41));
        vj_runtime_feedback_record_object_load(
            child_profile, second_load_offset, 0, shape, vj_value_int(41));
    }

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 1, parent_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_TRUE(vj_mid_tier_graph_block_count(graph) >= 2U);
    const auto* const shape_check = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_CHECK_OBJECT_SHAPE);
    ASSERT_NE(shape_check, nullptr);
    bool saw_entry_argument = false;
    bool saw_entry_integer_argument = false;
    for (std::size_t index = 0; index < vj_mid_tier_graph_node_count(graph);
         ++index) {
        const auto* const node = vj_mid_tier_graph_node(graph, index);
        for (const auto* frame = node->frame_state; frame; frame = frame->parent) {
            for (std::size_t value_index = 0;
                 value_index < frame->local_count; ++value_index) {
                saw_entry_argument |= frame->locals[value_index].kind ==
                    VJ_MID_TIER_FRAME_VALUE_ENTRY_ARGUMENT;
                saw_entry_integer_argument |=
                    frame->locals[value_index].kind ==
                        VJ_MID_TIER_FRAME_VALUE_ENTRY_ARGUMENT &&
                    frame->locals[value_index].representation ==
                        VJ_MID_TIER_REP_INT64;
            }
            for (std::size_t value_index = 0;
                 value_index < frame->stack_count; ++value_index) {
                saw_entry_argument |= frame->stack[value_index].kind ==
                    VJ_MID_TIER_FRAME_VALUE_ENTRY_ARGUMENT;
                saw_entry_integer_argument |=
                    frame->stack[value_index].kind ==
                        VJ_MID_TIER_FRAME_VALUE_ENTRY_ARGUMENT &&
                    frame->stack[value_index].representation ==
                        VJ_MID_TIER_REP_INT64;
            }
        }
    }
    ASSERT_TRUE(saw_entry_argument);
    ASSERT_TRUE(saw_entry_integer_argument);
    vj_mid_tier_graph_destroy(graph);

    auto* const function = vm->constant_caches[0].functions[1]->function;
    function->baseline_code = vj_baseline_compile(mod, &parent, nullptr);
    function->mid_tier_code = vj_mid_tier_compile(mod, 1, parent_profile, nullptr);
    ASSERT_NE(function->baseline_code, nullptr);
    ASSERT_NE(function->mid_tier_code, nullptr);

    VjValue same_arguments[] = {vj_value_object(object), vj_value_int(1)};
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "forwardEntryArgument", same_arguments, 2, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 42);

    const auto deopts = function->mid_tier_deopt_count;
    VjValue different_arguments[] = {vj_value_object(other_object), vj_value_int(1)};
    ASSERT_EQ(vj_vm_call(vm, "forwardEntryArgument", different_arguments, 2,
                         &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 74);
    ASSERT_EQ(function->mid_tier_deopt_count, deopts + 1U);

    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_restores_cross_module_inline_continuations) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = false;
    auto* child_module = bc_module_create("recovery-child");
    auto* parent_module = bc_module_create("recovery-parent");
    ASSERT_NE(child_module, nullptr);
    ASSERT_NE(parent_module, nullptr);
    const auto effects = static_cast<uint16_t>(
        bc_const_add_string(child_module, "recoveryEffects", 15));
    bc_emit_op_u16(child_module, BC_LOAD_GLOBAL, effects);
    bc_emit_op_u8(child_module, BC_CONST_I8, 1);
    bc_emit_op(child_module, BC_I_ADD);
    bc_emit_op_u16(child_module, BC_STORE_GLOBAL, effects);
    const auto child_resume = static_cast<uint32_t>(child_module->code_size);
    bc_emit_op(child_module, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(child_module, BC_CONST_I8, 0);
    bc_emit_op(child_module, BC_A_GET);
    bc_emit_op(child_module, BC_RETURN);
    BCFuncDef child{};
    child.name_idx = bc_const_add_string(child_module, "recoveryChild", 13);
    child.code_size = static_cast<uint32_t>(child_module->code_size);
    child.param_count = 1;
    child.max_locals = 1;
    child.max_stack = 2;
    ASSERT_EQ(bc_func_add(child_module, &child), 0U);
    const auto target = static_cast<uint16_t>(
        bc_const_add_string(parent_module, "recoveryTarget", 14));
    bc_emit_op_u16(parent_module, BC_LOAD_GLOBAL, target);
    bc_emit_op(parent_module, BC_LOAD_LOCAL_0);
    const auto parent_call = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op_u8(parent_module, BC_CALL, 1);
    const auto parent_resume = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op_u8(parent_module, BC_CONST_I8, 2);
    bc_emit_op(parent_module, BC_I_ADD);
    bc_emit_op(parent_module, BC_RETURN);
    BCFuncDef parent{};
    parent.name_idx = bc_const_add_string(parent_module, "recoveryParent", 14);
    parent.code_size = static_cast<uint32_t>(parent_module->code_size);
    parent.param_count = 1;
    parent.max_locals = 1;
    parent.max_stack = 2;
    ASSERT_EQ(bc_func_add(parent_module, &parent), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, child_module), VJ_RESULT_OK);
    ASSERT_EQ(vj_vm_load_module(vm, parent_module), VJ_RESULT_OK);
    auto* child_closure = vj::vm::vj_vm_get_module_function_impl(vm, child_module, 0);
    auto* parent_closure = vj::vm::vj_vm_get_module_function_impl(vm, parent_module, 0);
    ASSERT_NE(child_closure, nullptr);
    ASSERT_NE(parent_closure, nullptr);
    ASSERT_TRUE(vj_vm_define_global(vm, "recoveryTarget", vj_value_closure(child_closure)));
    auto* array = vj_array_new(1);
    ASSERT_NE(array, nullptr);
    array->count = 1;
    array->elements[0] = vj_value_int(40);

    // Deliberately synthesize an exit after the child's effect. This tests
    // the real interpreter recovery consumer, not graph admission/emission.
    VjMidTierFrameStateView outer{};
    outer.module = parent_module;
    outer.function_index = 0;
    outer.bytecode_offset = parent_call;
    outer.resume_bytecode_offset = parent_resume;
    outer.local_count = 1;
    outer.stack_count = 2;
    outer.result_stack_index = 0;
    outer.result_count = 1;
    VjMidTierFrameStateView inner{};
    inner.module = child_module;
    inner.function_index = 0;
    inner.bytecode_offset = child_resume;
    inner.resume_bytecode_offset = child_resume;
    inner.local_count = 1;
    inner.parent = &outer;
    inner.slot_offset = 8;
    VjBaselineFrame machine{};
    machine.vm = vm;
    machine.module = parent_module;
    machine.closure = parent_closure;
    machine.slots = vm->stack.value_stack.values + 1;
    machine.local_count = 1;
    machine.slot_capacity = 16;
    machine.stack_top = 9;
    machine.deopt_state = &inner;
    ASSERT_TRUE(vj_vm_define_global(vm, "recoveryEffects", vj_value_int(1)));
    for (bool existing_root : {false, true}) {
        for (size_t i = 0; i < machine.slot_capacity; ++i)
            machine.slots[i] = vj_value_null();
        machine.slots[0] = vj_value_array(array);
        machine.slots[1] = vj_value_closure(child_closure);
        machine.slots[2] = vj_value_array(array);
        machine.slots[8] = vj_value_array(array);
        vm->stack.value_stack.top = machine.slots + machine.stack_top;
        if (existing_root) {
            auto* root_frame =
                vj_callstack_push(&vm->stack.call_stack, parent_closure, machine.slots);
            ASSERT_NE(root_frame, nullptr);
            root_frame->ip = parent_module->code + parent_call;
        }
        const auto saved_depth = vm->stack.call_stack.frame_count;
        auto* saved_ip = vm->ip;
        auto* saved_module = vm->current_module;
        auto* saved_top = vm->stack.value_stack.top;
        auto reject_unchanged = [&] {
            ASSERT_FALSE(vj::vm::vj_vm_restore_mid_tier_frames_impl(
                &machine, vm->stack.value_stack.values, 0));
            ASSERT_EQ(vm->stack.call_stack.frame_count, saved_depth);
            ASSERT_EQ(vm->ip, saved_ip);
            ASSERT_EQ(vm->current_module, saved_module);
            ASSERT_EQ(vm->stack.value_stack.top, saved_top);
            if (existing_root) {
                ASSERT_EQ(vm->stack.call_stack.frames[0].closure, parent_closure);
                ASSERT_EQ(vm->stack.call_stack.frames[0].slots, machine.slots);
                ASSERT_EQ(vm->stack.call_stack.frames[0].ip, parent_module->code + parent_call);
            }
        };
        inner.slot_offset = 0;  // Overlapping activation windows.
        reject_unchanged();
        inner.slot_offset = 8;
        machine.slot_capacity = 8;
        reject_unchanged();
        machine.slot_capacity = 16;
        outer.parent = &inner;  // A malformed cycle must terminate.
        reject_unchanged();
        outer.parent = nullptr;
        outer.resume_bytecode_offset = static_cast<uint32_t>(parent_module->code_size);
        reject_unchanged();
        outer.resume_bytecode_offset = parent_resume;
        outer.result_stack_index = 3;
        reject_unchanged();
        outer.result_stack_index = 0;
        inner.function_index = 1;
        reject_unchanged();
        inner.function_index = 0;
        const auto saved_max_depth = vm->stack.call_stack.max_depth;
        vm->stack.call_stack.max_depth = 1;
        reject_unchanged();
        vm->stack.call_stack.max_depth = saved_max_depth;
        ASSERT_TRUE(
            vj::vm::vj_vm_restore_mid_tier_frames_impl(&machine, vm->stack.value_stack.values, 0));
        ASSERT_EQ(vm->stack.call_stack.frame_count, 2U);
        ASSERT_EQ(vm->current_module, child_module);
        vj_vm_collect_garbage(vm);
        ASSERT_TRUE(vj_gc_is_registered_object(&array->obj, VJ_OBJ_ARRAY));
        vm->stop_at_frame_depth = true;
        vm->target_frame_depth = 0;
        const auto recovered = vj_vm_run(vm);
        std::printf("    inline recovery status=%d frames=%zu depth=%zu\n",
                    static_cast<int>(recovered), vm->stack.call_stack.frame_count,
                    vj_stack_depth(&vm->stack));
        ASSERT_TRUE(recovered == VJ_RESULT_FRAME_RETURN || recovered == VJ_RESULT_OK);
        ASSERT_EQ(vj_as_int(vj_stack_pop(&vm->stack)), 42);
        ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
        ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
        VjValue observed = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(vm, "recoveryEffects", &observed));
        ASSERT_EQ(vj_as_int(observed), 1);
    }
    vj_vm_destroy(vm);
    bc_module_destroy(parent_module);
    bc_module_destroy(child_module);
}

TEST(mid_tier_inlines_context_free_cross_module_managed_child) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    auto* child_module = bc_module_create("cross-module-inline-child");
    auto* parent_module = bc_module_create("cross-module-inline-parent");
    ASSERT_NE(child_module, nullptr);
    ASSERT_NE(parent_module, nullptr);

    const auto child_name = static_cast<uint16_t>(
        bc_const_add_string(child_module, "crossIdentity", 13));
    bc_emit_op(child_module, BC_LOAD_LOCAL_0);
    bc_emit_op(child_module, BC_RETURN);
    BCFuncDef child{};
    child.name_idx = child_name;
    child.code_size = static_cast<uint32_t>(child_module->code_size);
    child.max_locals = 1;
    child.max_stack = 1;
    child.param_count = 1;
    child.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(child_module, &child), 0U);

    const auto replacement_name = static_cast<uint16_t>(
        bc_const_add_string(child_module, "crossReplacement", 16));
    const auto replacement_offset = static_cast<uint32_t>(child_module->code_size);
    bc_emit_op(child_module, BC_CONST_NULL);
    bc_emit_op(child_module, BC_RETURN);
    BCFuncDef replacement{};
    replacement.name_idx = replacement_name;
    replacement.code_offset = replacement_offset;
    replacement.code_size = static_cast<uint32_t>(child_module->code_size) -
                            replacement_offset;
    replacement.max_locals = 1;
    replacement.max_stack = 1;
    replacement.param_count = 1;
    replacement.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(child_module, &replacement), 1U);

    const auto child_global_name = static_cast<uint16_t>(
        bc_const_add_string(child_module, "childValue", 10));
    const auto global_reader_offset = static_cast<uint32_t>(child_module->code_size);
    bc_emit_op_u16(child_module, BC_LOAD_GLOBAL, child_global_name);
    bc_emit_op(child_module, BC_RETURN);
    BCFuncDef global_reader{};
    global_reader.name_idx = static_cast<uint16_t>(
        bc_const_add_string(child_module, "crossGlobalReader", 17));
    global_reader.code_offset = global_reader_offset;
    global_reader.code_size = static_cast<uint32_t>(child_module->code_size) -
                              global_reader_offset;
    global_reader.max_locals = 1;
    global_reader.max_stack = 1;
    global_reader.param_count = 1;
    global_reader.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(child_module, &global_reader), 2U);

    const auto target_name = static_cast<uint16_t>(
        bc_const_add_string(parent_module, "crossTarget", 11));
    bc_emit_op_u16(parent_module, BC_LOAD_GLOBAL, target_name);
    bc_emit_op(parent_module, BC_LOAD_LOCAL_0);
    const auto call_offset = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op_u8(parent_module, BC_CALL, 1);
    bc_emit_op(parent_module, BC_RETURN);
    BCFuncDef parent{};
    parent.name_idx = static_cast<uint16_t>(
        bc_const_add_string(parent_module, "crossCaller", 11));
    parent.code_size = static_cast<uint32_t>(parent_module->code_size);
    parent.max_locals = 1;
    parent.max_stack = 2;
    parent.param_count = 1;
    parent.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(parent_module, &parent), 0U);

    const auto global_parent_offset = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op_u16(parent_module, BC_LOAD_GLOBAL, target_name);
    bc_emit_op(parent_module, BC_LOAD_LOCAL_0);
    const auto global_parent_call_offset = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op_u8(parent_module, BC_CALL, 1);
    bc_emit_op(parent_module, BC_RETURN);
    BCFuncDef global_parent{};
    global_parent.name_idx = static_cast<uint16_t>(
        bc_const_add_string(parent_module, "crossGlobalCaller", 17));
    global_parent.code_offset = global_parent_offset;
    global_parent.code_size = static_cast<uint32_t>(parent_module->code_size) -
                              global_parent_offset;
    global_parent.max_locals = 1;
    global_parent.max_stack = 2;
    global_parent.param_count = 1;
    global_parent.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(parent_module, &global_parent), 1U);

    ASSERT_EQ(vj_vm_load_module(vm, child_module), VJ_RESULT_OK);
    ASSERT_EQ(vj_vm_load_module(vm, parent_module), VJ_RESULT_OK);
    auto* child_closure = vj::vm::vj_vm_get_module_function_impl(vm, child_module, 0);
    auto* replacement_closure = vj::vm::vj_vm_get_module_function_impl(vm, child_module, 1);
    auto* global_reader_closure = vj::vm::vj_vm_get_module_function_impl(vm, child_module, 2);
    auto* parent_closure = vj::vm::vj_vm_get_module_function_impl(vm, parent_module, 0);
    auto* global_parent_closure = vj::vm::vj_vm_get_module_function_impl(vm, parent_module, 1);
    ASSERT_NE(child_closure, nullptr);
    ASSERT_NE(replacement_closure, nullptr);
    ASSERT_NE(global_reader_closure, nullptr);
    ASSERT_NE(parent_closure, nullptr);
    ASSERT_NE(global_parent_closure, nullptr);
    ASSERT_TRUE(vj_vm_define_global(vm, "crossTarget", vj_value_closure(child_closure)));
    ASSERT_TRUE(vj_vm_define_global(vm, "childValue", vj_value_int(11)));

    auto* array = vj_array_new(0);
    ASSERT_NE(array, nullptr);
    ASSERT_TRUE(vj_vm_define_global(vm, "crossRoot", vj_value_array(array)));
    VjValue arguments[] = {vj_value_array(array)};
    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* child_profile = vj_runtime_feedback_get_or_create_function(manager, child_module, 0);
    auto* global_reader_profile = vj_runtime_feedback_get_or_create_function(manager, child_module, 2);
    auto* parent_profile = vj_runtime_feedback_get_or_create_function(manager, parent_module, 0);
    auto* global_parent_profile = vj_runtime_feedback_get_or_create_function(manager, parent_module, 1);
    ASSERT_NE(child_profile, nullptr);
    ASSERT_NE(global_reader_profile, nullptr);
    ASSERT_NE(parent_profile, nullptr);
    ASSERT_NE(global_parent_profile, nullptr);
    const auto target = vj_value_closure(child_closure);
    for (unsigned hit = 0; hit < 8; ++hit)
        vj_runtime_feedback_record_call(parent_profile, call_offset, 1, arguments,
            vj_runtime_feedback_observe_call_target(target));
    const auto global_target = vj_value_closure(global_reader_closure);
    for (unsigned hit = 0; hit < 8; ++hit)
        vj_runtime_feedback_record_call(global_parent_profile, global_parent_call_offset, 1,
            arguments, vj_runtime_feedback_observe_call_target(global_target));

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(parent_module, 0, parent_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    bool has_call = false;
    bool has_target_guard = false;
    for (std::size_t index = 0; index < vj_mid_tier_graph_node_count(graph); ++index) {
        const auto* node = vj_mid_tier_graph_node(graph, index);
        has_call |= node->opcode == VJ_MID_TIER_CALL_KNOWN_TARGET;
        if (node->opcode == VJ_MID_TIER_CHECK_CALL_TARGET) {
            has_target_guard = true;
            ASSERT_EQ(node->call_target_module, child_module);
            ASSERT_EQ(node->call_target_function_index, 0U);
        }
    }
    ASSERT_FALSE(has_call);
    ASSERT_TRUE(has_target_guard);
    vj_mid_tier_graph_destroy(graph);

    VjMidTierGraph* global_graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(parent_module, 1, global_parent_profile, &global_graph),
              VJ_MID_TIER_BUILD_OK);
    bool has_global_reader_call = false;
    bool forwards_child_environment = false;
    for (std::size_t index = 0; index < vj_mid_tier_graph_node_count(global_graph); ++index) {
        const auto* node = vj_mid_tier_graph_node(global_graph, index);
        has_global_reader_call |= node->opcode == VJ_MID_TIER_CALL_KNOWN_TARGET;
        if (node->opcode == VJ_MID_TIER_LOAD_GLOBAL && node->frame_state &&
            node->frame_state->module == child_module) {
            forwards_child_environment = true;
        }
    }
    ASSERT_FALSE(has_global_reader_call);
    ASSERT_TRUE(forwards_child_environment);
    vj_mid_tier_graph_destroy(global_graph);

    auto* parent_function = parent_closure->function;
    parent_function->baseline_code = vj_baseline_compile(parent_module, &parent, nullptr);
    ASSERT_NE(parent_function->baseline_code, nullptr);
    parent_function->mid_tier_code = vj_mid_tier_compile(parent_module, 0, parent_profile, nullptr);
    ASSERT_NE(parent_function->mid_tier_code, nullptr);
    auto* global_parent_function = global_parent_closure->function;
    global_parent_function->baseline_code =
        vj_baseline_compile(parent_module, &global_parent, nullptr);
    ASSERT_NE(global_parent_function->baseline_code, nullptr);
    global_parent_function->mid_tier_code =
        vj_mid_tier_compile(parent_module, 1, global_parent_profile, nullptr);
    ASSERT_NE(global_parent_function->mid_tier_code, nullptr);
    vj_runtime_feedback_manager_destroy(manager);

    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "crossCaller", arguments, 1, &result), VJ_RESULT_OK);
    ASSERT_EQ(result.bits, arguments[0].bits);
    ASSERT_EQ(parent_function->mid_tier_execution_count, 1U);
    ASSERT_EQ(child_closure->function->baseline_child_execution_count, 0U);
    vj_vm_release_returned_value(vm, result);
    vj_vm_collect_garbage(vm);
    ASSERT_TRUE(vj_gc_is_registered_object(&array->obj, VJ_OBJ_ARRAY));

    ASSERT_TRUE(vj_vm_set_global(vm, "crossTarget", vj_value_closure(replacement_closure)));
    ASSERT_EQ(vj_vm_call(vm, "crossCaller", arguments, 1, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_null(result));
    ASSERT_EQ(parent_function->mid_tier_deopt_count, 1U);

    ASSERT_TRUE(vj_vm_set_global(vm, "crossTarget", vj_value_closure(child_closure)));
    ASSERT_EQ(vj_vm_call(vm, "crossCaller", arguments, 1, &result), VJ_RESULT_OK);
    ASSERT_EQ(result.bits, arguments[0].bits);
    ASSERT_EQ(parent_function->mid_tier_deopt_count, 1U);
    ASSERT_EQ(child_closure->function->baseline_child_execution_count, 0U);
    vj_vm_release_returned_value(vm, result);
    ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
    ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
    ASSERT_EQ(vm->active_baseline_frame, nullptr);

    ASSERT_TRUE(vj_vm_set_global(vm, "crossTarget",
                                 vj_value_closure(global_reader_closure)));
    ASSERT_EQ(vj_vm_call(vm, "crossGlobalCaller", arguments, 1, &result), VJ_RESULT_OK);
    ASSERT_EQ(vj_as_int(result), 11);
    ASSERT_EQ(global_parent_function->mid_tier_execution_count, 1U);
    vj_vm_release_returned_value(vm, result);

    ASSERT_TRUE(vj_vm_set_global(vm, "childValue", vj_value_int(23)));
    ASSERT_EQ(vj_vm_call(vm, "crossGlobalCaller", arguments, 1, &result), VJ_RESULT_OK);
    ASSERT_EQ(vj_as_int(result), 23);
    ASSERT_EQ(global_parent_function->mid_tier_execution_count, 2U);
    vj_vm_release_returned_value(vm, result);

    ASSERT_TRUE(vj_vm_set_global(vm, "crossTarget",
                                 vj_value_closure(replacement_closure)));
    ASSERT_EQ(vj_vm_call(vm, "crossGlobalCaller", arguments, 1, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_null(result));
    ASSERT_EQ(global_parent_function->mid_tier_deopt_count, 1U);

    ASSERT_TRUE(vj_vm_set_global(vm, "crossTarget",
                                 vj_value_closure(global_reader_closure)));
    ASSERT_EQ(vj_vm_call(vm, "crossGlobalCaller", arguments, 1, &result), VJ_RESULT_OK);
    ASSERT_EQ(vj_as_int(result), 23);
    vj_vm_release_returned_value(vm, result);
    ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
    ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
    ASSERT_EQ(vm->active_baseline_frame, nullptr);
    vj_vm_destroy(vm);
    bc_module_destroy(parent_module);
    bc_module_destroy(child_module);
}

TEST(mid_tier_admits_stable_cross_module_call_after_early_miss) {
    auto* child_module = bc_module_create("early-miss-inline-child");
    auto* parent_module = bc_module_create("early-miss-inline-parent");
    ASSERT_NE(child_module, nullptr);
    ASSERT_NE(parent_module, nullptr);

    const auto child_name = static_cast<uint16_t>(
        bc_const_add_string(child_module, "identity", 8));
    bc_emit_op(child_module, BC_LOAD_LOCAL_0);
    bc_emit_op(child_module, BC_RETURN);
    BCFuncDef child{};
    child.name_idx = child_name;
    child.code_size = static_cast<uint32_t>(child_module->code_size);
    child.max_locals = 1;
    child.max_stack = 1;
    child.param_count = 1;
    child.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(child_module, &child), 0U);

    const auto target_name = static_cast<uint16_t>(
        bc_const_add_string(parent_module, "earlyMissTarget", 15));
    bc_emit_op_u16(parent_module, BC_LOAD_GLOBAL, target_name);
    bc_emit_op(parent_module, BC_LOAD_LOCAL_0);
    const auto call_offset = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op_u8(parent_module, BC_CALL, 1);
    bc_emit_op(parent_module, BC_RETURN);
    BCFuncDef parent{};
    parent.name_idx = static_cast<uint16_t>(
        bc_const_add_string(parent_module, "earlyMissCaller", 15));
    parent.code_size = static_cast<uint32_t>(parent_module->code_size);
    parent.max_locals = 1;
    parent.max_stack = 2;
    parent.param_count = 1;
    parent.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(parent_module, &parent), 0U);

    VjFunction target_function{};
    target_function.module = child_module;
    target_function.func_idx = 0;
    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* parent_profile = vj_runtime_feedback_get_or_create_function(
        manager, parent_module, 0);
    auto* child_profile = vj_runtime_feedback_get_or_create_function(
        manager, child_module, 0);
    ASSERT_NE(parent_profile, nullptr);
    ASSERT_NE(child_profile, nullptr);

    const auto early_miss = vj_runtime_feedback_observe_call_target(
        vj_value_null());
    vj_runtime_feedback_record_call(parent_profile, call_offset, 1, nullptr,
                                    early_miss);
    const auto stable_target = vj_runtime_feedback_observe_call_target(
        vj_value_function(&target_function));
    for (unsigned hit = 0; hit < 8; ++hit) {
        vj_runtime_feedback_record_call(parent_profile, call_offset, 1,
                                        nullptr, stable_target);
    }

    const auto* operation = vj_runtime_feedback_get_operation(
        parent_profile, call_offset);
    ASSERT_NE(operation, nullptr);
    ASSERT_EQ(operation->observation_count, 9U);
    ASSERT_EQ(operation->miss_count, 1U);
    ASSERT_EQ(operation->call_targets.state,
              VJ_RUNTIME_FEEDBACK_MONOMORPHIC);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(parent_module, 0, parent_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CHECK_CALL_TARGET), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_KNOWN_TARGET), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_GENERIC), nullptr);
    VjMidTierGraphProfile graph_profile{};
    ASSERT_TRUE(vj_mid_tier_graph_profile(graph, &graph_profile));
    ASSERT_EQ(graph_profile.generic_call_count, 0U);
    ASSERT_EQ(graph_profile.direct_call_count, 0U);
    ASSERT_EQ(graph_profile.dynamic_boundary_count, 0U);
    ASSERT_EQ(graph_profile.call_target_guard_count, 1U);
    const char* rejection = nullptr;
    auto* code = vj_mid_tier_compile(parent_module, 0, parent_profile, &rejection);
    ASSERT_NE(code, nullptr);
    VjMidTierGraphProfile code_profile{};
    ASSERT_TRUE(vj_mid_tier_code_profile(code, &code_profile));
    ASSERT_EQ(code_profile.generic_call_count, 0U);
    ASSERT_EQ(code_profile.direct_call_count, 0U);
    ASSERT_EQ(code_profile.dynamic_boundary_count, 0U);
    ASSERT_EQ(code_profile.call_target_guard_count, 1U);
    vj_mid_tier_destroy(code);
    vj_mid_tier_graph_destroy(graph);

    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(parent_module);
    bc_module_destroy(child_module);
}

TEST(mid_tier_inlines_cross_module_object_constructor_with_owner_module) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;

    auto* child_module = bc_module_create("cross-module-object-child");
    auto* parent_module = bc_module_create("cross-module-object-parent");
    ASSERT_NE(child_module, nullptr);
    ASSERT_NE(parent_module, nullptr);

    const auto descriptor = static_cast<uint16_t>(bc_const_add_string(
        child_module, "test:InlineObject:struct_1_id_911:value", 42));
    const auto child_offset = static_cast<uint32_t>(child_module->code_size);
    bc_emit_op_u16(child_module, BC_O_NEW, descriptor);
    bc_emit_op(child_module, BC_RETURN);
    BCFuncDef child{};
    child.name_idx = static_cast<uint16_t>(
        bc_const_add_string(child_module, "makeInlineObject", 17));
    child.code_offset = child_offset;
    child.code_size = static_cast<uint32_t>(child_module->code_size) - child_offset;
    child.max_stack = 1;
    child.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(child_module, &child), 0U);

    const auto target_name = static_cast<uint16_t>(
        bc_const_add_string(parent_module, "crossObjectTarget", 17));
    const auto caller_offset = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op_u16(parent_module, BC_LOAD_GLOBAL, target_name);
    const auto call_offset = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op_u8(parent_module, BC_CALL, 0);
    bc_emit_op(parent_module, BC_RETURN);
    BCFuncDef caller{};
    caller.name_idx = static_cast<uint16_t>(
        bc_const_add_string(parent_module, "crossObjectCaller", 17));
    caller.code_offset = caller_offset;
    caller.code_size = static_cast<uint32_t>(parent_module->code_size) - caller_offset;
    caller.max_stack = 2;
    caller.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(parent_module, &caller), 0U);

    ASSERT_EQ(vj_vm_load_module(vm, child_module), VJ_RESULT_OK);
    ASSERT_EQ(vj_vm_load_module(vm, parent_module), VJ_RESULT_OK);
    auto* child_closure = vj::vm::vj_vm_get_module_function_impl(vm, child_module, 0);
    auto* parent_closure = vj::vm::vj_vm_get_module_function_impl(vm, parent_module, 0);
    ASSERT_NE(child_closure, nullptr);
    ASSERT_NE(parent_closure, nullptr);
    ASSERT_TRUE(vj_vm_define_global(vm, "crossObjectTarget",
                                    vj_value_closure(child_closure)));

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* child_profile = vj_runtime_feedback_get_or_create_function(
        manager, child_module, 0);
    auto* parent_profile = vj_runtime_feedback_get_or_create_function(
        manager, parent_module, 0);
    ASSERT_NE(child_profile, nullptr);
    ASSERT_NE(parent_profile, nullptr);
    const auto target = vj_value_closure(child_closure);
    for (unsigned hit = 0; hit < 8; ++hit) {
        vj_runtime_feedback_record_call(
            parent_profile, call_offset, 0, nullptr,
            vj_runtime_feedback_observe_call_target(target));
    }

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(parent_module, 0, parent_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    auto* object_new = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_OBJECT_NEW);
    ASSERT_NE(object_new, nullptr);
    ASSERT_EQ(object_new->owner_module, child_module);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_KNOWN_TARGET), nullptr);
    vj_mid_tier_graph_destroy(graph);

    auto* parent_function = parent_closure->function;
    parent_function->baseline_code = vj_baseline_compile(parent_module, &caller, nullptr);
    ASSERT_NE(parent_function->baseline_code, nullptr);
    parent_function->mid_tier_code = vj_mid_tier_compile(
        parent_module, 0, parent_profile, nullptr);
    ASSERT_NE(parent_function->mid_tier_code, nullptr);
    vj_runtime_feedback_manager_destroy(manager);

    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "crossObjectCaller", nullptr, 0, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_object(result));
    auto* object = vj_as_object(result);
    ASSERT_EQ(object->field_count, 1U);
    ASSERT_TRUE(vj_is_null(object->fields[0]));
    vj_vm_release_returned_value(vm, result);

    vj_vm_destroy(vm);
    bc_module_destroy(parent_module);
    bc_module_destroy(child_module);
}

TEST(mid_tier_inlines_cross_module_fused_object_initializer) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;

    auto* child_module = bc_module_create("cross-module-fused-object-child");
    auto* parent_module = bc_module_create("cross-module-fused-object-parent");
    ASSERT_NE(child_module, nullptr);
    ASSERT_NE(parent_module, nullptr);

    const auto descriptor = bc_const_add_type(
        child_module, BC_TYPE_OBJECT,
        "test:InlineObject:struct_2_id_912:first,second");
    const auto child_offset = static_cast<uint32_t>(child_module->code_size);
    bc_emit_op_u16(child_module, BC_O_NEW, static_cast<uint16_t>(descriptor));
    bc_emit_op(child_module, BC_STORE_LOCAL_0);
    bc_emit_op(child_module, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(child_module, BC_CONST_I8, 7);
    bc_emit_op_u16(child_module, BC_O_SET, 0);
    bc_emit_op(child_module, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(child_module, BC_CONST_I8, 9);
    bc_emit_op_u16(child_module, BC_O_SET, 1);
    bc_emit_op(child_module, BC_LOAD_LOCAL_0);
    bc_emit_op(child_module, BC_RETURN);
    BCFuncDef child{};
    child.name_idx = static_cast<uint16_t>(bc_const_add_string(
        child_module, "makeFusedObject", 15));
    child.code_offset = child_offset;
    child.code_size = static_cast<uint32_t>(child_module->code_size) - child_offset;
    child.max_locals = 1;
    child.max_stack = 2;
    child.param_count = 0;
    child.return_type = BC_TYPE_OBJECT;
    child.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(child_module, &child), 0U);

    const auto target_name = static_cast<uint16_t>(bc_const_add_string(
        parent_module, "crossFusedObjectTarget", 22));
    const auto parent_offset = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op_u16(parent_module, BC_LOAD_GLOBAL, target_name);
    const auto call_offset = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op_u8(parent_module, BC_CALL, 0);
    bc_emit_op(parent_module, BC_RETURN);
    BCFuncDef parent{};
    parent.name_idx = static_cast<uint16_t>(bc_const_add_string(
        parent_module, "crossFusedObjectCaller", 22));
    parent.code_offset = parent_offset;
    parent.code_size = static_cast<uint32_t>(parent_module->code_size) - parent_offset;
    parent.max_stack = 2;
    parent.param_count = 0;
    parent.return_type = BC_TYPE_OBJECT;
    parent.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(parent_module, &parent), 0U);

    ASSERT_EQ(vj_vm_load_module(vm, child_module), VJ_RESULT_OK);
    ASSERT_EQ(vj_vm_load_module(vm, parent_module), VJ_RESULT_OK);
    auto* child_closure = vj::vm::vj_vm_get_module_function_impl(vm, child_module, 0);
    auto* parent_closure = vj::vm::vj_vm_get_module_function_impl(vm, parent_module, 0);
    ASSERT_NE(child_closure, nullptr);
    ASSERT_NE(parent_closure, nullptr);
    ASSERT_TRUE(vj_vm_define_global(vm, "crossFusedObjectTarget",
                                    vj_value_closure(child_closure)));

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* child_profile = vj_runtime_feedback_get_or_create_function(
        manager, child_module, 0);
    auto* parent_profile = vj_runtime_feedback_get_or_create_function(
        manager, parent_module, 0);
    ASSERT_NE(child_profile, nullptr);
    ASSERT_NE(parent_profile, nullptr);
    const auto target = vj_value_closure(child_closure);
    for (unsigned hit = 0; hit < 8; ++hit) {
        vj_runtime_feedback_record_call(
            parent_profile, call_offset, 0, nullptr,
            vj_runtime_feedback_observe_call_target(target));
    }

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(parent_module, 0, parent_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_OBJECT_NEW), nullptr);
    ASSERT_TRUE(vj_mid_tier_graph_find_first_node(
                    graph, VJ_MID_TIER_OBJECT_NEW_INIT_FIELDS) != nullptr ||
                vj_mid_tier_graph_find_first_node(
                    graph, VJ_MID_TIER_OBJECT_NEW_INIT_FIELDS_MIXED) != nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_KNOWN_TARGET), nullptr);
    vj_mid_tier_graph_destroy(graph);

    auto* parent_function = parent_closure->function;
    parent_function->baseline_code = vj_baseline_compile(parent_module, &parent, nullptr);
    ASSERT_NE(parent_function->baseline_code, nullptr);
    parent_function->mid_tier_code = vj_mid_tier_compile(
        parent_module, 0, parent_profile, nullptr);
    ASSERT_NE(parent_function->mid_tier_code, nullptr);
    vj_runtime_feedback_manager_destroy(manager);

    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "crossFusedObjectCaller", nullptr, 0, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_object(result));
    auto* object = vj_as_object(result);
    ASSERT_EQ(object->field_count, 2U);
    ASSERT_TRUE(vj_is_int(object->fields[0]));
    ASSERT_TRUE(vj_is_int(object->fields[1]));
    ASSERT_EQ(vj_as_int(object->fields[0]), 7);
    ASSERT_EQ(vj_as_int(object->fields[1]), 9);
    ASSERT_EQ(parent_function->mid_tier_execution_count, 1U);
    ASSERT_EQ(child_closure->function->baseline_child_execution_count, 0U);
    vj_vm_release_returned_value(vm, result);

    vj_vm_destroy(vm);
    bc_module_destroy(parent_module);
    bc_module_destroy(child_module);
}

TEST(mid_tier_inlines_same_module_leaf_inside_cross_module_graph) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    auto* child_module = bc_module_create("cross-module-nested-leaf-child");
    auto* parent_module = bc_module_create("cross-module-nested-leaf-parent");
    ASSERT_NE(child_module, nullptr);
    ASSERT_NE(parent_module, nullptr);

    const auto leaf_offset = static_cast<uint32_t>(child_module->code_size);
    bc_emit_op(child_module, BC_LOAD_LOCAL_0);
    bc_emit_op(child_module, BC_RETURN);
    BCFuncDef leaf{};
    leaf.name_idx = static_cast<uint16_t>(bc_const_add_string(
        child_module, "nestedLeaf", 10));
    leaf.code_offset = leaf_offset;
    leaf.code_size = static_cast<uint32_t>(child_module->code_size) - leaf_offset;
    leaf.max_locals = 1;
    leaf.max_stack = 1;
    leaf.param_count = 1;
    leaf.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(child_module, &leaf), 0U);

    const auto wrapper_offset = static_cast<uint32_t>(child_module->code_size);
    bc_emit_op(child_module, BC_LOAD_LOCAL_0);
    bc_emit_op_u32(child_module, BC_CALL_W, 0);
    bc_emit_u8_raw(child_module, 1);
    bc_emit_op(child_module, BC_RETURN);
    BCFuncDef wrapper{};
    wrapper.name_idx = static_cast<uint16_t>(bc_const_add_string(
        child_module, "nestedWrapper", 13));
    wrapper.code_offset = wrapper_offset;
    wrapper.code_size = static_cast<uint32_t>(child_module->code_size) - wrapper_offset;
    wrapper.max_locals = 1;
    wrapper.max_stack = 1;
    wrapper.param_count = 1;
    wrapper.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(child_module, &wrapper), 1U);

    const auto target_name = static_cast<uint16_t>(bc_const_add_string(
        parent_module, "nestedWrapperTarget", 19));
    const auto parent_offset = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op_u16(parent_module, BC_LOAD_GLOBAL, target_name);
    bc_emit_op(parent_module, BC_LOAD_LOCAL_0);
    const auto parent_call_offset = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op_u8(parent_module, BC_CALL, 1);
    bc_emit_op(parent_module, BC_RETURN);
    BCFuncDef parent{};
    parent.name_idx = static_cast<uint16_t>(bc_const_add_string(
        parent_module, "nestedLeafCaller", 16));
    parent.code_offset = parent_offset;
    parent.code_size = static_cast<uint32_t>(parent_module->code_size) - parent_offset;
    parent.max_locals = 1;
    parent.max_stack = 2;
    parent.param_count = 1;
    parent.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(parent_module, &parent), 0U);

    ASSERT_EQ(vj_vm_load_module(vm, child_module), VJ_RESULT_OK);
    ASSERT_EQ(vj_vm_load_module(vm, parent_module), VJ_RESULT_OK);
    auto* leaf_closure = vj::vm::vj_vm_get_module_function_impl(vm, child_module, 0);
    auto* wrapper_closure = vj::vm::vj_vm_get_module_function_impl(vm, child_module, 1);
    auto* parent_closure = vj::vm::vj_vm_get_module_function_impl(vm, parent_module, 0);
    ASSERT_NE(leaf_closure, nullptr);
    ASSERT_NE(wrapper_closure, nullptr);
    ASSERT_NE(parent_closure, nullptr);
    ASSERT_TRUE(vj_vm_define_global(vm, "nestedWrapperTarget",
                                    vj_value_closure(wrapper_closure)));

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* leaf_profile = vj_runtime_feedback_get_or_create_function(
        manager, child_module, 0);
    auto* wrapper_profile = vj_runtime_feedback_get_or_create_function(
        manager, child_module, 1);
    auto* parent_profile = vj_runtime_feedback_get_or_create_function(
        manager, parent_module, 0);
    ASSERT_NE(leaf_profile, nullptr);
    ASSERT_NE(wrapper_profile, nullptr);
    ASSERT_NE(parent_profile, nullptr);
    VjValue argument = vj_value_int(41);
    const auto target = vj_value_closure(wrapper_closure);
    for (unsigned hit = 0; hit < 8; ++hit)
        vj_runtime_feedback_record_call(parent_profile, parent_call_offset, 1,
                                         &argument,
                                         vj_runtime_feedback_observe_call_target(target));

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(parent_module, 0, parent_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_KNOWN_TARGET), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_DIRECT_TARGET), nullptr);
    vj_mid_tier_graph_destroy(graph);

    auto* parent_function = parent_closure->function;
    parent_function->baseline_code = vj_baseline_compile(parent_module, &parent, nullptr);
    ASSERT_NE(parent_function->baseline_code, nullptr);
    parent_function->mid_tier_code = vj_mid_tier_compile(
        parent_module, 0, parent_profile, nullptr);
    ASSERT_NE(parent_function->mid_tier_code, nullptr);
    vj_runtime_feedback_manager_destroy(manager);

    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "nestedLeafCaller", &argument, 1, &result),
              VJ_RESULT_OK);
    ASSERT_EQ(vj_as_int(result), 41);
    ASSERT_EQ(parent_function->mid_tier_execution_count, 1U);
    ASSERT_EQ(wrapper_closure->function->baseline_child_execution_count, 0U);
    ASSERT_EQ(leaf_closure->function->baseline_child_execution_count, 0U);
    vj_vm_release_returned_value(vm, result);
    ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
    ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
    ASSERT_EQ(vm->active_baseline_frame, nullptr);
    vj_vm_destroy(vm);
    bc_module_destroy(parent_module);
    bc_module_destroy(child_module);
}

TEST(mid_tier_splices_multi_block_direct_child_with_forwarded_global) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    vm->native_tier_enabled = false;
    auto* dependency_module = bc_module_create("direct-child-managed-dependency");
    auto* parent_module = bc_module_create("direct-child-managed-parent");
    ASSERT_NE(dependency_module, nullptr);
    ASSERT_NE(parent_module, nullptr);

    const auto dependency_value_name = static_cast<uint16_t>(bc_const_add_string(
        dependency_module, "directManagedValue", std::strlen("directManagedValue")));
    const auto dependency_offset = static_cast<uint32_t>(dependency_module->code_size);
    bc_emit_op_u16(dependency_module, BC_LOAD_GLOBAL, dependency_value_name);
    bc_emit_op(dependency_module, BC_RETURN);
    BCFuncDef dependency{};
    dependency.name_idx = static_cast<uint16_t>(bc_const_add_string(
        dependency_module, "dependency.vj::read", std::strlen("dependency.vj::read")));
    dependency.code_offset = dependency_offset;
    dependency.code_size = static_cast<uint32_t>(dependency_module->code_size) -
        dependency_offset;
    dependency.max_stack = 1;
    dependency.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(dependency_module, &dependency), 0U);

    const auto target_name = static_cast<uint16_t>(bc_const_add_string(
        parent_module, "directManagedTarget", std::strlen("directManagedTarget")));
    const auto branch_offset = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op(parent_module, BC_LOAD_LOCAL_1);
    bc_emit_op_i16(parent_module, BC_JUMP_IF_FALSE, 0);
    const auto false_patch = static_cast<uint32_t>(parent_module->code_size - 2U);
    bc_emit_op(parent_module, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(parent_module, BC_CONST_I8, 5);
    bc_emit_op(parent_module, BC_I_MOD);
    bc_emit_op(parent_module, BC_POP);
    bc_emit_op_u16(parent_module, BC_LOAD_GLOBAL, target_name);
    const auto managed_call_offset = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op_u8(parent_module, BC_CALL, 0);
    bc_emit_op(parent_module, BC_RETURN);
    const auto false_offset = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op(parent_module, BC_CONST_NULL);
    bc_emit_op(parent_module, BC_RETURN);
    bc_patch_u16(parent_module, false_patch,
        static_cast<uint16_t>(false_offset - false_patch - 2U));
    BCFuncDef branch{};
    branch.name_idx = static_cast<uint16_t>(bc_const_add_string(
        parent_module, "child.vj::branchedEntry", std::strlen("child.vj::branchedEntry")));
    branch.code_offset = branch_offset;
    branch.code_size = static_cast<uint32_t>(parent_module->code_size) - branch_offset;
    branch.max_locals = 2;
    branch.max_stack = 2;
    branch.param_count = 2;
    BCCallParameterConstraint branch_constraints[] = {
        {0, VJ_TYPE_INT}, {1, VJ_TYPE_BOOL},
    };
    branch.flags = BC_FUNC_FLAG_EXPORTED;
    branch.has_call_contract = true;
    branch.constraint_count = 2;
    branch.parameter_constraints = branch_constraints;
    ASSERT_EQ(bc_func_add(parent_module, &branch), 0U);

    const auto parent_offset = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op(parent_module, BC_LOAD_LOCAL_0);
    // Pass the third parent entry argument into the child's second parameter.
    // Recovery must validate this ENTRY_ARGUMENT against the root invocation,
    // not against the child function's two-parameter declaration.
    bc_emit_op(parent_module, BC_LOAD_LOCAL_2);
    bc_emit_op_u32(parent_module, BC_CALL_W, 0);
    bc_emit_u8_raw(parent_module, 2);
    bc_emit_op(parent_module, BC_RETURN);
    BCFuncDef parent{};
    parent.name_idx = static_cast<uint16_t>(bc_const_add_string(
        parent_module, "parent.vj::directCaller", std::strlen("parent.vj::directCaller")));
    parent.code_offset = parent_offset;
    parent.code_size = static_cast<uint32_t>(parent_module->code_size) - parent_offset;
    parent.max_locals = 3;
    parent.max_stack = 2;
    parent.param_count = 3;
    parent.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(parent_module, &parent), 1U);

    ASSERT_EQ(vj_vm_load_module(vm, dependency_module), VJ_RESULT_OK);
    ASSERT_EQ(vj_vm_load_module(vm, parent_module), VJ_RESULT_OK);
    auto* dependency_closure = vj::vm::vj_vm_get_module_function_impl(
        vm, dependency_module, 0);
    auto* parent_closure = vj::vm::vj_vm_get_module_function_impl(
        vm, parent_module, 1);
    ASSERT_NE(dependency_closure, nullptr);
    ASSERT_NE(parent_closure, nullptr);
    ASSERT_TRUE(vj_vm_define_global(vm, "directManagedValue", vj_value_int(41)));
    ASSERT_TRUE(vj_vm_define_global(vm, "directManagedTarget",
                                    vj_value_closure(dependency_closure)));

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* dependency_profile = vj_runtime_feedback_get_or_create_function(
        manager, dependency_module, 0);
    auto* branch_profile = vj_runtime_feedback_get_or_create_function(
        manager, parent_module, 0);
    auto* parent_profile = vj_runtime_feedback_get_or_create_function(
        manager, parent_module, 1);
    ASSERT_NE(dependency_profile, nullptr);
    ASSERT_NE(branch_profile, nullptr);
    ASSERT_NE(parent_profile, nullptr);
    const auto managed_target = vj_value_closure(dependency_closure);
    for (unsigned hit = 0; hit < 8; ++hit) {
        vj_runtime_feedback_record_call(branch_profile, managed_call_offset, 0,
            nullptr, vj_runtime_feedback_observe_call_target(managed_target));
    }

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(parent_module, 1, parent_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_BRANCH), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_KNOWN_TARGET), nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CHECK_INT64), nullptr);
    const auto* remainder = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_INT64_MOD);
    ASSERT_NE(remainder, nullptr);
    ASSERT_EQ(remainder->input_count, 2U);
    for (std::size_t index = 0; index < remainder->input_count; ++index) {
        const auto* input = vj_mid_tier_graph_node(graph, remainder->inputs[index]);
        ASSERT_NE(input, nullptr);
        ASSERT_EQ(input->representation, VJ_MID_TIER_REP_INT64);
    }
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_DIRECT_TARGET), nullptr);
    VjMidTierGraphProfile graph_profile{};
    ASSERT_TRUE(vj_mid_tier_graph_profile(graph, &graph_profile));
    ASSERT_EQ(graph_profile.max_multi_block_inline_cost, 512U);
    vj_mid_tier_graph_destroy(graph);

    dependency_closure->function->baseline_code = vj_baseline_compile(
        dependency_module, &dependency, nullptr);
    ASSERT_NE(dependency_closure->function->baseline_code, nullptr);
    parent_closure->function->baseline_code = vj_baseline_compile(
        parent_module, &parent, nullptr);
    ASSERT_NE(parent_closure->function->baseline_code, nullptr);
    parent_closure->function->mid_tier_code = vj_mid_tier_compile(
        parent_module, 1, parent_profile, nullptr);
    ASSERT_NE(parent_closure->function->mid_tier_code, nullptr);
    VjMidTierGraphProfile code_profile{};
    ASSERT_TRUE(vj_mid_tier_code_profile(
        parent_closure->function->mid_tier_code, &code_profile));
    ASSERT_EQ(code_profile.max_multi_block_inline_cost, 512U);
    vj_runtime_feedback_manager_destroy(manager);

    VjValue arguments[] = {
        vj_value_int(17), vj_value_bool(true), vj_value_bool(true),
    };
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "parent.vj::directCaller", arguments, 3, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 41);
    ASSERT_EQ(parent_closure->function->mid_tier_execution_count, 1U);
    ASSERT_EQ(parent_closure->function->mid_tier_deopt_count, 0U);
    ASSERT_EQ(parent_closure->function->baseline_child_execution_count, 0U);
    ASSERT_EQ(dependency_closure->function->baseline_child_execution_count, 0U);
    vj_vm_release_returned_value(vm, result);

    arguments[2] = vj_value_bool(false);
    ASSERT_EQ(vj_vm_call(vm, "parent.vj::directCaller", arguments, 3, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_null(result));
    ASSERT_EQ(parent_closure->function->mid_tier_execution_count, 2U);
    ASSERT_EQ(parent_closure->function->baseline_child_execution_count, 0U);
    ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
    ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
    ASSERT_EQ(vm->active_baseline_frame, nullptr);
    vj_vm_destroy(vm);
    bc_module_destroy(parent_module);
    bc_module_destroy(dependency_module);
}

TEST(mid_tier_inlines_cross_module_native_forwarding_wrapper) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    vm->native_tier_enabled = false;

    auto* wrapper_module = bc_module_create("cross-module-native-wrapper");
    auto* parent_module = bc_module_create("cross-module-native-parent");
    ASSERT_NE(wrapper_module, nullptr);
    ASSERT_NE(parent_module, nullptr);

    const auto native_name = static_cast<uint16_t>(bc_const_add_string(
        wrapper_module, "dbForwardingProbe", std::strlen("dbForwardingProbe")));
    const auto wrapper_offset = static_cast<uint32_t>(wrapper_module->code_size);
    bc_emit_op_u16(wrapper_module, BC_LOAD_GLOBAL, native_name);
    bc_emit_op(wrapper_module, BC_LOAD_LOCAL_0);
    bc_emit_op(wrapper_module, BC_LOAD_LOCAL_1);
    const auto wrapper_call_offset = static_cast<uint32_t>(wrapper_module->code_size);
    bc_emit_op_u8(wrapper_module, BC_CALL, 2);
    bc_emit_op(wrapper_module, BC_RETURN);
    BCFuncDef wrapper{};
    wrapper.name_idx = static_cast<uint16_t>(bc_const_add_string(
        wrapper_module, "stdlib/std/db.vj::getInt", std::strlen(
            "stdlib/std/db.vj::getInt")));
    wrapper.code_offset = wrapper_offset;
    wrapper.code_size = static_cast<uint32_t>(wrapper_module->code_size) - wrapper_offset;
    wrapper.max_locals = 2;
    wrapper.max_stack = 3;
    wrapper.param_count = 2;
    wrapper.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(wrapper_module, &wrapper), 0U);

    const auto wrapper_target_name = static_cast<uint16_t>(bc_const_add_string(
        parent_module, "dbGetIntTarget", std::strlen("dbGetIntTarget")));
    const auto parent_offset = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op_u16(parent_module, BC_LOAD_GLOBAL, wrapper_target_name);
    bc_emit_op(parent_module, BC_LOAD_LOCAL_0);
    bc_emit_op(parent_module, BC_LOAD_LOCAL_1);
    const auto parent_call_offset = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op_u8(parent_module, BC_CALL, 2);
    bc_emit_op(parent_module, BC_RETURN);
    BCFuncDef parent{};
    parent.name_idx = static_cast<uint16_t>(bc_const_add_string(
        parent_module, "parent.vj::callWrapper", std::strlen(
            "parent.vj::callWrapper")));
    parent.code_offset = parent_offset;
    parent.code_size = static_cast<uint32_t>(parent_module->code_size) - parent_offset;
    parent.max_locals = 2;
    parent.max_stack = 3;
    parent.param_count = 2;
    parent.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(parent_module, &parent), 0U);

    ASSERT_EQ(vj_vm_register_native(vm, "dbForwardingProbe",
                                    mid_tier_native_forwarding_probe, 2), true);
    ASSERT_EQ(vj_vm_load_module(vm, wrapper_module), VJ_RESULT_OK);
    ASSERT_EQ(vj_vm_load_module(vm, parent_module), VJ_RESULT_OK);
    auto* wrapper_closure = vj::vm::vj_vm_get_module_function_impl(
        vm, wrapper_module, 0);
    auto* parent_closure = vj::vm::vj_vm_get_module_function_impl(
        vm, parent_module, 0);
    ASSERT_NE(wrapper_closure, nullptr);
    ASSERT_NE(parent_closure, nullptr);
    ASSERT_TRUE(vj_vm_define_global(vm, "dbGetIntTarget",
                                    vj_value_function(wrapper_closure->function)));

    VjValue native_value = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "dbForwardingProbe", &native_value));
    ASSERT_TRUE(vj_is_obj(native_value));
    ASSERT_EQ(vj_as_obj(native_value)->type, VJ_OBJ_NATIVE);
    const auto native_target = vj_runtime_feedback_observe_call_target(native_value);
    ASSERT_TRUE(native_target.valid);
    ASSERT_EQ(native_target.kind, VJ_RUNTIME_CALL_TARGET_NATIVE);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    vm->runtime_profile_manager = manager;
    auto* wrapper_profile = vj_runtime_feedback_get_or_create_function(
        manager, wrapper_module, 0);
    auto* parent_profile = vj_runtime_feedback_get_or_create_function(
        manager, parent_module, 0);
    ASSERT_NE(wrapper_profile, nullptr);
    ASSERT_NE(parent_profile, nullptr);
    auto* wrapper_function = wrapper_closure->function;
    auto* parent_function = parent_closure->function;
    wrapper_function->runtime_profile = wrapper_profile;
    parent_function->runtime_profile = parent_profile;
    wrapper_function->baseline_code = vj_baseline_compile(
        wrapper_module, &wrapper, nullptr);
    parent_function->baseline_code = vj_baseline_compile(
        parent_module, &parent, nullptr);
    ASSERT_NE(wrapper_function->baseline_code, nullptr);
    ASSERT_NE(parent_function->baseline_code, nullptr);
    VjValue arguments[] = {vj_value_int(17), vj_value_int(25)};
    const auto wrapper_target = vj_value_function(wrapper_closure->function);

    VjBaselineFrame forwarding_frame{};
    forwarding_frame.vm = vm;
    forwarding_frame.slots = arguments;
    forwarding_frame.local_count = 0;
    forwarding_frame.stack_top = 2;
    ASSERT_EQ(vj_baseline_forwarding_native_target_impl(
                  &forwarding_frame, wrapper_closure, 2, false),
              native_target.native);
    const auto* forwarded_feedback = vj_runtime_feedback_get_operation(
        wrapper_profile, wrapper_module->func_table.functions[0].code_offset +
            wrapper_call_offset);
    ASSERT_NE(forwarded_feedback, nullptr);
    ASSERT_EQ(forwarded_feedback->miss_count, 0U);
    ASSERT_EQ(forwarded_feedback->call_targets.state,
              VJ_RUNTIME_FEEDBACK_MONOMORPHIC);
    ASSERT_EQ(forwarded_feedback->call_targets.target_count, 1U);
    ASSERT_EQ(forwarded_feedback->call_targets.targets[0].identity,
              native_target.identity);

    for (unsigned hit = 0; hit < 8; ++hit) {
        vj_runtime_feedback_record_call(wrapper_profile, wrapper_call_offset, 2,
            arguments, native_target);
        vj_runtime_feedback_record_call(parent_profile, parent_call_offset, 2,
            arguments, vj_runtime_feedback_observe_call_target(wrapper_target));
    }

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(parent_module, 0, parent_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    unsigned native_calls = 0;
    unsigned managed_calls = 0;
    for (std::size_t index = 0; index < vj_mid_tier_graph_node_count(graph); ++index) {
        const auto* node = vj_mid_tier_graph_node(graph, index);
        if (node->opcode != VJ_MID_TIER_CALL_KNOWN_TARGET) continue;
        if (node->call_target_kind == VJ_RUNTIME_CALL_TARGET_NATIVE) {
            ++native_calls;
            ASSERT_EQ(node->call_target_identity, native_target.identity);
        } else {
            ++managed_calls;
        }
    }
    ASSERT_EQ(native_calls, 1U);
    ASSERT_EQ(managed_calls, 0U);
    vj_mid_tier_graph_destroy(graph);

    parent_function->mid_tier_code = vj_mid_tier_compile(
        parent_module, 0, parent_profile, nullptr);
    ASSERT_NE(parent_function->mid_tier_code, nullptr);

    mid_tier_native_forwarding_calls = 0;
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "parent.vj::callWrapper", arguments, 2, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 42);
    ASSERT_EQ(mid_tier_native_forwarding_calls, 1U);
    ASSERT_EQ(parent_function->mid_tier_execution_count, 1U);
    ASSERT_EQ(wrapper_function->baseline_child_execution_count, 0U);
    vj_vm_release_returned_value(vm, result);
    ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
    ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
    ASSERT_EQ(vm->active_baseline_frame, nullptr);
    vj_vm_destroy(vm);
    bc_module_destroy(parent_module);
    bc_module_destroy(wrapper_module);
}

TEST(mid_tier_inlines_nested_cross_module_wrapper_through_same_module_direct_child) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    vm->native_tier_enabled = false;

    auto* wrapper_module = bc_module_create("nested-same-module-native-wrapper");
    auto* app_module = bc_module_create("nested-same-module-app");
    ASSERT_NE(wrapper_module, nullptr);
    ASSERT_NE(app_module, nullptr);

    const auto native_name = static_cast<uint16_t>(bc_const_add_string(
        wrapper_module, "nestedForwardingProbe", std::strlen("nestedForwardingProbe")));
    const auto wrapper_offset = static_cast<uint32_t>(wrapper_module->code_size);
    bc_emit_op_u16(wrapper_module, BC_LOAD_GLOBAL, native_name);
    bc_emit_op(wrapper_module, BC_LOAD_LOCAL_0);
    bc_emit_op(wrapper_module, BC_LOAD_LOCAL_1);
    const auto wrapper_call_offset = static_cast<uint32_t>(wrapper_module->code_size);
    bc_emit_op_u8(wrapper_module, BC_CALL, 2);
    bc_emit_op(wrapper_module, BC_RETURN);
    BCFuncDef wrapper{};
    wrapper.name_idx = static_cast<uint16_t>(bc_const_add_string(
        wrapper_module, "stdlib/std/db.vj::getInt", std::strlen(
            "stdlib/std/db.vj::getInt")));
    wrapper.code_offset = wrapper_offset;
    wrapper.code_size = static_cast<uint32_t>(wrapper_module->code_size) - wrapper_offset;
    wrapper.max_locals = 2;
    wrapper.max_stack = 3;
    wrapper.param_count = 2;
    wrapper.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(wrapper_module, &wrapper), 0U);

    const auto wrapper_target_name = static_cast<uint16_t>(bc_const_add_string(
        app_module, "nestedForwardingTarget", std::strlen("nestedForwardingTarget")));
    const auto child_offset = static_cast<uint32_t>(app_module->code_size);
    bc_emit_op_u16(app_module, BC_LOAD_GLOBAL, wrapper_target_name);
    bc_emit_op(app_module, BC_LOAD_LOCAL_0);
    bc_emit_op(app_module, BC_LOAD_LOCAL_1);
    const auto child_call_offset = static_cast<uint32_t>(app_module->code_size);
    bc_emit_op_u8(app_module, BC_CALL, 2);
    bc_emit_op(app_module, BC_RETURN);
    BCFuncDef child{};
    child.name_idx = static_cast<uint16_t>(bc_const_add_string(
        app_module, "app.vj::sameModuleChild", std::strlen(
            "app.vj::sameModuleChild")));
    child.code_offset = child_offset;
    child.code_size = static_cast<uint32_t>(app_module->code_size) - child_offset;
    child.max_locals = 2;
    child.max_stack = 3;
    child.param_count = 2;
    child.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(app_module, &child), 0U);

    const auto outer_offset = static_cast<uint32_t>(app_module->code_size);
    bc_emit_op(app_module, BC_LOAD_LOCAL_0);
    bc_emit_op(app_module, BC_LOAD_LOCAL_1);
    bc_emit_op_u32(app_module, BC_CALL_W, 0);
    bc_emit_u8_raw(app_module, 2);
    bc_emit_op(app_module, BC_RETURN);
    BCFuncDef outer{};
    outer.name_idx = static_cast<uint16_t>(bc_const_add_string(
        app_module, "app.vj::sameModuleOuter", std::strlen(
            "app.vj::sameModuleOuter")));
    outer.code_offset = outer_offset;
    outer.code_size = static_cast<uint32_t>(app_module->code_size) - outer_offset;
    outer.max_locals = 2;
    outer.max_stack = 2;
    outer.param_count = 2;
    outer.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(app_module, &outer), 1U);

    ASSERT_EQ(vj_vm_register_native(vm, "nestedForwardingProbe",
                                    mid_tier_native_forwarding_probe, 2), true);
    ASSERT_EQ(vj_vm_load_module(vm, wrapper_module), VJ_RESULT_OK);
    ASSERT_EQ(vj_vm_load_module(vm, app_module), VJ_RESULT_OK);
    auto* wrapper_closure = vj::vm::vj_vm_get_module_function_impl(
        vm, wrapper_module, 0);
    auto* child_closure = vj::vm::vj_vm_get_module_function_impl(vm, app_module, 0);
    auto* outer_closure = vj::vm::vj_vm_get_module_function_impl(vm, app_module, 1);
    ASSERT_NE(wrapper_closure, nullptr);
    ASSERT_NE(child_closure, nullptr);
    ASSERT_NE(outer_closure, nullptr);
    ASSERT_TRUE(vj_vm_define_global(vm, "nestedForwardingTarget",
                                    vj_value_function(wrapper_closure->function)));

    VjValue native_value = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "nestedForwardingProbe", &native_value));
    const auto native_target = vj_runtime_feedback_observe_call_target(native_value);
    ASSERT_TRUE(native_target.valid);
    ASSERT_EQ(native_target.kind, VJ_RUNTIME_CALL_TARGET_NATIVE);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    vm->runtime_profile_manager = manager;
    auto* wrapper_profile = vj_runtime_feedback_get_or_create_function(
        manager, wrapper_module, 0);
    auto* child_profile = vj_runtime_feedback_get_or_create_function(
        manager, app_module, 0);
    auto* outer_profile = vj_runtime_feedback_get_or_create_function(
        manager, app_module, 1);
    ASSERT_NE(wrapper_profile, nullptr);
    ASSERT_NE(child_profile, nullptr);
    ASSERT_NE(outer_profile, nullptr);
    wrapper_closure->function->runtime_profile = wrapper_profile;
    child_closure->function->runtime_profile = child_profile;
    outer_closure->function->runtime_profile = outer_profile;
    wrapper_closure->function->baseline_code = vj_baseline_compile(
        wrapper_module, &wrapper, nullptr);
    outer_closure->function->baseline_code = vj_baseline_compile(
        app_module, &outer, nullptr);
    ASSERT_NE(wrapper_closure->function->baseline_code, nullptr);

    VjValue arguments[] = {vj_value_int(17), vj_value_int(25)};
    VjBaselineFrame forwarding_frame{};
    forwarding_frame.vm = vm;
    forwarding_frame.slots = arguments;
    forwarding_frame.local_count = 0;
    forwarding_frame.stack_top = 2;
    ASSERT_EQ(vj_baseline_forwarding_native_target_impl(
                  &forwarding_frame, wrapper_closure, 2, false),
              native_target.native);
    const auto* forwarded_feedback = vj_runtime_feedback_get_operation(
        wrapper_profile, wrapper_module->func_table.functions[0].code_offset +
            wrapper_call_offset);
    ASSERT_NE(forwarded_feedback, nullptr);
    ASSERT_EQ(forwarded_feedback->miss_count, 0U);
    ASSERT_EQ(forwarded_feedback->call_targets.state,
              VJ_RUNTIME_FEEDBACK_MONOMORPHIC);

    const auto wrapper_target = vj_value_function(wrapper_closure->function);
    for (unsigned hit = 0; hit < 8; ++hit) {
        vj_runtime_feedback_record_call(child_profile, child_call_offset, 2,
            arguments, vj_runtime_feedback_observe_call_target(wrapper_target));
    }

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(app_module, 1, outer_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    unsigned native_calls = 0;
    unsigned managed_calls = 0;
    unsigned direct_calls = 0;
    for (std::size_t index = 0; index < vj_mid_tier_graph_node_count(graph); ++index) {
        const auto* node = vj_mid_tier_graph_node(graph, index);
        if (node->opcode == VJ_MID_TIER_CALL_DIRECT_TARGET) {
            ++direct_calls;
        } else if (node->opcode == VJ_MID_TIER_CALL_KNOWN_TARGET) {
            if (node->call_target_kind == VJ_RUNTIME_CALL_TARGET_NATIVE) {
                ++native_calls;
                ASSERT_EQ(node->call_target_identity, native_target.identity);
            } else {
                ++managed_calls;
            }
        }
    }
    ASSERT_EQ(native_calls, 1U);
    ASSERT_EQ(managed_calls, 0U);
    ASSERT_EQ(direct_calls, 0U);
    vj_mid_tier_graph_destroy(graph);

    outer_closure->function->mid_tier_code = vj_mid_tier_compile(
        app_module, 1, outer_profile, nullptr);
    ASSERT_NE(outer_closure->function->mid_tier_code, nullptr);
    mid_tier_native_forwarding_calls = 0;
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "app.vj::sameModuleOuter", arguments, 2, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 42);
    ASSERT_EQ(mid_tier_native_forwarding_calls, 1U);
    ASSERT_EQ(outer_closure->function->mid_tier_execution_count, 1U);
    ASSERT_EQ(child_closure->function->baseline_child_execution_count, 0U);
    vj_vm_release_returned_value(vm, result);
    ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
    ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
    ASSERT_EQ(vm->active_baseline_frame, nullptr);
    vj_vm_destroy(vm);
    bc_module_destroy(app_module);
    bc_module_destroy(wrapper_module);
}

TEST(mid_tier_splices_branched_context_free_cross_module_managed_child) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    auto* child_module = bc_module_create("cross-module-branch-child");
    auto* parent_module = bc_module_create("cross-module-branch-parent");
    ASSERT_NE(child_module, nullptr);
    ASSERT_NE(parent_module, nullptr);

    const auto branch_offset = static_cast<uint32_t>(child_module->code_size);
    bc_emit_op(child_module, BC_LOAD_LOCAL_1);
    bc_emit_op_i16(child_module, BC_JUMP_IF_FALSE, 0);
    const auto false_patch = static_cast<uint32_t>(child_module->code_size - 2);
    bc_emit_op(child_module, BC_LOAD_LOCAL_0);
    bc_emit_op(child_module, BC_RETURN);
    const auto false_offset = static_cast<uint32_t>(child_module->code_size);
    bc_emit_op(child_module, BC_CONST_NULL);
    bc_emit_op(child_module, BC_RETURN);
    bc_patch_u16(child_module, false_patch,
        static_cast<uint16_t>(false_offset - false_patch - 2));
    BCFuncDef branch{};
    branch.name_idx = static_cast<uint16_t>(
        bc_const_add_string(child_module, "crossBranch", 11));
    branch.code_offset = branch_offset;
    branch.code_size = static_cast<uint32_t>(child_module->code_size) - branch_offset;
    branch.max_locals = 2;
    branch.max_stack = 1;
    branch.param_count = 2;
    branch.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(child_module, &branch), 0U);

    const auto target_name = static_cast<uint16_t>(
        bc_const_add_string(parent_module, "crossBranchTarget", 17));
    bc_emit_op_u16(parent_module, BC_LOAD_GLOBAL, target_name);
    bc_emit_op(parent_module, BC_LOAD_LOCAL_0);
    bc_emit_op(parent_module, BC_LOAD_LOCAL_1);
    const auto call_offset = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op_u8(parent_module, BC_CALL, 2);
    bc_emit_op(parent_module, BC_RETURN);
    BCFuncDef parent{};
    parent.name_idx = static_cast<uint16_t>(
        bc_const_add_string(parent_module, "crossBranchCaller", 17));
    parent.code_size = static_cast<uint32_t>(parent_module->code_size);
    parent.max_locals = 2;
    parent.max_stack = 3;
    parent.param_count = 2;
    parent.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(parent_module, &parent), 0U);

    ASSERT_EQ(vj_vm_load_module(vm, child_module), VJ_RESULT_OK);
    ASSERT_EQ(vj_vm_load_module(vm, parent_module), VJ_RESULT_OK);
    auto* branch_closure = vj::vm::vj_vm_get_module_function_impl(vm, child_module, 0);
    auto* parent_closure = vj::vm::vj_vm_get_module_function_impl(vm, parent_module, 0);
    ASSERT_NE(branch_closure, nullptr);
    ASSERT_NE(parent_closure, nullptr);
    ASSERT_TRUE(vj_vm_define_global(vm, "crossBranchTarget",
                                    vj_value_closure(branch_closure)));

    auto* array = vj_array_new(0);
    ASSERT_NE(array, nullptr);
    ASSERT_TRUE(vj_vm_define_global(vm, "crossBranchRoot", vj_value_array(array)));
    VjValue arguments[] = {vj_value_array(array), vj_value_bool(true)};
    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* child_profile = vj_runtime_feedback_get_or_create_function(manager,
        child_module, 0);
    auto* parent_profile = vj_runtime_feedback_get_or_create_function(manager,
        parent_module, 0);
    ASSERT_NE(child_profile, nullptr);
    ASSERT_NE(parent_profile, nullptr);
    const auto target = vj_value_closure(branch_closure);
    for (unsigned hit = 0; hit < 8; ++hit)
        vj_runtime_feedback_record_call(parent_profile, call_offset, 2, arguments,
            vj_runtime_feedback_observe_call_target(target));

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(parent_module, 0, parent_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_KNOWN_TARGET), nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_BRANCH), nullptr);
    auto* target_guard = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_CHECK_CALL_TARGET);
    ASSERT_NE(target_guard, nullptr);
    ASSERT_EQ(target_guard->call_target_module, child_module);
    ASSERT_EQ(target_guard->call_target_function_index, 0U);
    vj_mid_tier_graph_destroy(graph);

    auto* parent_function = parent_closure->function;
    parent_function->baseline_code = vj_baseline_compile(parent_module, &parent, nullptr);
    ASSERT_NE(parent_function->baseline_code, nullptr);
    parent_function->mid_tier_code = vj_mid_tier_compile(parent_module, 0,
                                                         parent_profile, nullptr);
    ASSERT_NE(parent_function->mid_tier_code, nullptr);
    vj_runtime_feedback_manager_destroy(manager);

    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "crossBranchCaller", arguments, 2, &result), VJ_RESULT_OK);
    ASSERT_EQ(result.bits, arguments[0].bits);
    ASSERT_EQ(parent_function->mid_tier_execution_count, 1U);
    ASSERT_EQ(branch_closure->function->baseline_child_execution_count, 0U);
    vj_vm_release_returned_value(vm, result);
    vj_vm_collect_garbage(vm);
    ASSERT_TRUE(vj_gc_is_registered_object(&array->obj, VJ_OBJ_ARRAY));

    arguments[1] = vj_value_bool(false);
    ASSERT_EQ(vj_vm_call(vm, "crossBranchCaller", arguments, 2, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_null(result));
    ASSERT_EQ(parent_function->mid_tier_execution_count, 2U);
    ASSERT_EQ(branch_closure->function->baseline_child_execution_count, 0U);
    ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
    ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
    ASSERT_EQ(vm->active_baseline_frame, nullptr);
    vj_vm_destroy(vm);
    bc_module_destroy(parent_module);
    bc_module_destroy(child_module);
}

TEST(mid_tier_splices_cross_module_constants_and_direct_calls) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    vm->native_tier_enabled = false;

    auto* child_module = bc_module_create("cross-module-constant-direct-child");
    auto* parent_module = bc_module_create("cross-module-constant-direct-parent");
    ASSERT_NE(child_module, nullptr);
    ASSERT_NE(parent_module, nullptr);

    const auto constant_index = bc_const_add_int(child_module, 99);
    const auto divide_offset = static_cast<uint32_t>(child_module->code_size);
    bc_emit_op(child_module, BC_LOAD_LOCAL_0);
    bc_emit_op(child_module, BC_LOAD_LOCAL_1);
    bc_emit_op(child_module, BC_I_DIV);
    bc_emit_op(child_module, BC_RETURN);
    BCFuncDef divide{};
    divide.name_idx = static_cast<uint16_t>(bc_const_add_string(
        child_module, "child.vj::divide", std::strlen("child.vj::divide")));
    divide.code_offset = divide_offset;
    divide.code_size = static_cast<uint32_t>(child_module->code_size) - divide_offset;
    divide.max_locals = 2;
    divide.max_stack = 2;
    divide.param_count = 2;
    divide.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(child_module, &divide), 0U);

    const auto branch_offset = static_cast<uint32_t>(child_module->code_size);
    bc_emit_op(child_module, BC_LOAD_LOCAL_2);
    bc_emit_op_i16(child_module, BC_JUMP_IF_FALSE, 0);
    const auto false_patch = static_cast<uint32_t>(child_module->code_size - 2U);
    bc_emit_op(child_module, BC_LOAD_LOCAL_0);
    bc_emit_op(child_module, BC_LOAD_LOCAL_1);
    bc_emit_op_u32(child_module, BC_CALL_W, 0U);
    bc_emit_u8_raw(child_module, 2U);
    bc_emit_op(child_module, BC_RETURN);
    const auto false_offset = static_cast<uint32_t>(child_module->code_size);
    bc_emit_op_u32(child_module, BC_CONST_W, constant_index);
    bc_emit_op(child_module, BC_RETURN);
    bc_patch_u16(child_module, false_patch,
        static_cast<uint16_t>(false_offset - false_patch - 2U));
    BCFuncDef branch{};
    branch.name_idx = static_cast<uint16_t>(bc_const_add_string(
        child_module, "child.vj::branchedDivide", std::strlen("child.vj::branchedDivide")));
    branch.code_offset = branch_offset;
    branch.code_size = static_cast<uint32_t>(child_module->code_size) - branch_offset;
    branch.max_locals = 3;
    branch.max_stack = 3;
    branch.param_count = 3;
    branch.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(child_module, &branch), 1U);

    const auto target_name = static_cast<uint16_t>(bc_const_add_string(
        parent_module, "crossConstantDirectTarget",
        std::strlen("crossConstantDirectTarget")));
    const auto parent_offset = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op_u16(parent_module, BC_LOAD_GLOBAL, target_name);
    bc_emit_op(parent_module, BC_LOAD_LOCAL_0);
    bc_emit_op(parent_module, BC_LOAD_LOCAL_1);
    bc_emit_op(parent_module, BC_LOAD_LOCAL_2);
    const auto call_offset = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op_u8(parent_module, BC_CALL, 3U);
    bc_emit_op(parent_module, BC_RETURN);
    BCFuncDef parent{};
    parent.name_idx = static_cast<uint16_t>(bc_const_add_string(
        parent_module, "parent.vj::crossConstantDirectCaller",
        std::strlen("parent.vj::crossConstantDirectCaller")));
    parent.code_offset = parent_offset;
    parent.code_size = static_cast<uint32_t>(parent_module->code_size) - parent_offset;
    parent.max_locals = 3;
    parent.max_stack = 4;
    parent.param_count = 3;
    parent.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(parent_module, &parent), 0U);

    ASSERT_EQ(vj_vm_load_module(vm, child_module), VJ_RESULT_OK);
    ASSERT_EQ(vj_vm_load_module(vm, parent_module), VJ_RESULT_OK);
    auto* branch_closure = vj::vm::vj_vm_get_module_function_impl(vm, child_module, 1);
    auto* parent_closure = vj::vm::vj_vm_get_module_function_impl(vm, parent_module, 0);
    ASSERT_NE(branch_closure, nullptr);
    ASSERT_NE(parent_closure, nullptr);
    ASSERT_TRUE(vj_vm_define_global(vm, "crossConstantDirectTarget",
                                    vj_value_closure(branch_closure)));

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* branch_profile = vj_runtime_feedback_get_or_create_function(
        manager, child_module, 1);
    auto* parent_profile = vj_runtime_feedback_get_or_create_function(
        manager, parent_module, 0);
    ASSERT_NE(branch_profile, nullptr);
    ASSERT_NE(parent_profile, nullptr);
    VjValue arguments[] = {vj_value_int(20), vj_value_int(4), vj_value_bool(true)};
    const auto target = vj_value_closure(branch_closure);
    for (unsigned hit = 0; hit < 8; ++hit) {
        vj_runtime_feedback_record_call(parent_profile, call_offset, 3,
            arguments, vj_runtime_feedback_observe_call_target(target));
    }

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(parent_module, 0, parent_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_BRANCH), nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_DIRECT_TARGET), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_KNOWN_TARGET), nullptr);
    bool saw_entry_argument_location = false;
    for (std::size_t index = 0; index < vj_mid_tier_graph_node_count(graph); ++index) {
        const auto* node = vj_mid_tier_graph_node(graph, index);
        if (!node->frame_state) continue;
        for (std::size_t local = 0; local < node->frame_state->local_count; ++local)
            saw_entry_argument_location |=
                node->frame_state->locals[local].kind ==
                VJ_MID_TIER_FRAME_VALUE_ENTRY_ARGUMENT;
        for (std::size_t stack = 0; stack < node->frame_state->stack_count; ++stack)
            saw_entry_argument_location |=
                node->frame_state->stack[stack].kind ==
                VJ_MID_TIER_FRAME_VALUE_ENTRY_ARGUMENT;
        for (auto* parent = node->frame_state->parent; parent; parent = parent->parent)
            for (std::size_t local = 0; local < parent->local_count; ++local)
                saw_entry_argument_location |=
                    parent->locals[local].kind == VJ_MID_TIER_FRAME_VALUE_ENTRY_ARGUMENT;
    }
    ASSERT_TRUE(saw_entry_argument_location);
    vj_mid_tier_graph_destroy(graph);

    auto* parent_function = parent_closure->function;
    parent_function->baseline_code = vj_baseline_compile(parent_module, &parent, nullptr);
    ASSERT_NE(parent_function->baseline_code, nullptr);
    parent_function->mid_tier_code = vj_mid_tier_compile(
        parent_module, 0, parent_profile, nullptr);
    ASSERT_NE(parent_function->mid_tier_code, nullptr);
    vj_runtime_feedback_manager_destroy(manager);

    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call_value(vm, vj_value_closure(parent_closure),
                               arguments, 3, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 5);
    ASSERT_EQ(parent_function->mid_tier_execution_count, 1U);
    ASSERT_EQ(branch_closure->function->baseline_child_execution_count, 0U);
    vj_vm_release_returned_value(vm, result);

    arguments[2] = vj_value_bool(false);
    ASSERT_EQ(vj_vm_call_value(vm, vj_value_closure(parent_closure),
                               arguments, 3, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 99);
    ASSERT_EQ(parent_function->mid_tier_execution_count, 2U);
    ASSERT_EQ(branch_closure->function->baseline_child_execution_count, 0U);
    vj_vm_release_returned_value(vm, result);
    ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
    ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
    ASSERT_EQ(vm->active_baseline_frame, nullptr);
    vj_vm_destroy(vm);
    bc_module_destroy(parent_module);
    bc_module_destroy(child_module);
}

TEST(mid_tier_splices_cross_module_loop_region_without_child_entry) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    vm->native_tier_enabled = false;

    auto* child_module = bc_module_create("cross-module-loop-child");
    auto* parent_module = bc_module_create("cross-module-loop-parent");
    ASSERT_NE(child_module, nullptr);
    ASSERT_NE(parent_module, nullptr);

    const auto step_name = static_cast<uint16_t>(bc_const_add_string(
        child_module, "crossModuleLoopStep", std::strlen("crossModuleLoopStep")));
    const auto child_offset = static_cast<uint32_t>(child_module->code_size);
    bc_emit_op_u8(child_module, BC_CONST_I8, 0);
    bc_emit_op(child_module, BC_STORE_LOCAL_1);
    bc_emit_op_u8(child_module, BC_CONST_I8, 0);
    bc_emit_op(child_module, BC_STORE_LOCAL_2);
    const auto loop_offset = static_cast<uint32_t>(child_module->code_size);
    bc_emit_op(child_module, BC_LOAD_LOCAL_2);
    bc_emit_op(child_module, BC_LOAD_LOCAL_0);
    bc_emit_op(child_module, BC_CMP_LT);
    const auto exit_patch = static_cast<uint32_t>(child_module->code_size);
    bc_emit_op_i16(child_module, BC_JUMP_IF_FALSE, 0);
    bc_emit_op_u16(child_module, BC_LOAD_GLOBAL, step_name);
    bc_emit_op(child_module, BC_LOAD_LOCAL_1);
    bc_emit_op(child_module, BC_LOAD_LOCAL_2);
    bc_emit_op_u8(child_module, BC_CALL, 2U);
    bc_emit_op(child_module, BC_STORE_LOCAL_1);
    bc_emit_op(child_module, BC_LOAD_LOCAL_2);
    bc_emit_op_u8(child_module, BC_CONST_I8, 1);
    bc_emit_op(child_module, BC_I_ADD);
    bc_emit_op(child_module, BC_STORE_LOCAL_2);
    const auto backedge = static_cast<uint32_t>(child_module->code_size);
    bc_emit_op_i16(child_module, BC_JUMP, static_cast<int16_t>(
        static_cast<int32_t>(loop_offset) - static_cast<int32_t>(backedge + 3U)));
    const auto exit_offset = static_cast<uint32_t>(child_module->code_size);
    bc_patch_u16(child_module, exit_patch + 1U, static_cast<uint16_t>(
        static_cast<int16_t>(static_cast<int32_t>(exit_offset) -
                             static_cast<int32_t>(exit_patch + 3U))));
    bc_emit_op(child_module, BC_LOAD_LOCAL_1);
    bc_emit_op(child_module, BC_RETURN);
    BCFuncDef child{};
    child.name_idx = static_cast<uint16_t>(bc_const_add_string(
        child_module, "child.vj::sumTo", std::strlen("child.vj::sumTo")));
    child.code_offset = child_offset;
    child.code_size = static_cast<uint32_t>(child_module->code_size) - child_offset;
    child.max_locals = 3;
    // The loop's BC_CALL has a callee plus two arguments on the operand stack.
    child.max_stack = 3;
    child.param_count = 1;
    child.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(child_module, &child), 0U);

    const auto step_offset = static_cast<uint32_t>(child_module->code_size);
    bc_emit_op(child_module, BC_LOAD_LOCAL_0);
    bc_emit_op(child_module, BC_LOAD_LOCAL_1);
    bc_emit_op(child_module, BC_I_ADD);
    bc_emit_op(child_module, BC_RETURN);
    BCFuncDef step{};
    step.name_idx = step_name;
    step.code_offset = step_offset;
    step.code_size = static_cast<uint32_t>(child_module->code_size) - step_offset;
    step.max_locals = 2;
    step.max_stack = 2;
    step.param_count = 2;
    step.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(child_module, &step), 1U);

    const auto target_name = static_cast<uint16_t>(bc_const_add_string(
        parent_module, "crossModuleLoopTarget",
        std::strlen("crossModuleLoopTarget")));
    const auto parent_offset = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op_u16(parent_module, BC_LOAD_GLOBAL, target_name);
    bc_emit_op(parent_module, BC_LOAD_LOCAL_0);
    const auto call_offset = static_cast<uint32_t>(parent_module->code_size);
    bc_emit_op_u8(parent_module, BC_CALL, 1U);
    bc_emit_op(parent_module, BC_RETURN);
    BCFuncDef parent{};
    parent.name_idx = static_cast<uint16_t>(bc_const_add_string(
        parent_module, "parent.vj::callSum", std::strlen("parent.vj::callSum")));
    parent.code_offset = parent_offset;
    parent.code_size = static_cast<uint32_t>(parent_module->code_size) - parent_offset;
    parent.max_locals = 1;
    parent.max_stack = 2;
    parent.param_count = 1;
    parent.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(parent_module, &parent), 0U);

    ASSERT_EQ(vj_vm_load_module(vm, child_module), VJ_RESULT_OK);
    ASSERT_EQ(vj_vm_load_module(vm, parent_module), VJ_RESULT_OK);
    auto* child_closure = vj::vm::vj_vm_get_module_function_impl(vm, child_module, 0);
    auto* step_closure = vj::vm::vj_vm_get_module_function_impl(vm, child_module, 1);
    auto* parent_closure = vj::vm::vj_vm_get_module_function_impl(vm, parent_module, 0);
    ASSERT_NE(child_closure, nullptr);
    ASSERT_NE(step_closure, nullptr);
    ASSERT_NE(parent_closure, nullptr);
    ASSERT_TRUE(vj_vm_define_global(vm, "crossModuleLoopTarget",
                                    vj_value_closure(child_closure)));
    ASSERT_TRUE(vj_vm_define_global(vm, "crossModuleLoopStep",
                                    vj_value_closure(step_closure)));

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* child_profile = vj_runtime_feedback_get_or_create_function(
        manager, child_module, 0);
    auto* parent_profile = vj_runtime_feedback_get_or_create_function(
        manager, parent_module, 0);
    ASSERT_NE(child_profile, nullptr);
    ASSERT_NE(parent_profile, nullptr);
    VjValue arguments[] = {vj_value_int(5)};
    const auto target = vj_value_closure(child_closure);
    vj_runtime_feedback_record_call(parent_profile, call_offset, 1,
        arguments, vj_runtime_feedback_observe_call_target(target));

    VjMidTierGraph* child_graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(child_module, 0, child_profile, &child_graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(child_graph, nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  child_graph, VJ_MID_TIER_PHI), nullptr);
    bool has_loop_header = false;
    for (std::size_t index = 0; index < vj_mid_tier_graph_block_count(child_graph);
         ++index) {
        const auto* block = vj_mid_tier_graph_block(child_graph, index);
        if (block && block->is_loop_header) has_loop_header = true;
    }
    ASSERT_TRUE(has_loop_header);
    vj_mid_tier_graph_destroy(child_graph);

    VjMidTierGraph* parent_graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(parent_module, 0, parent_profile, &parent_graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(parent_graph, nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  parent_graph, VJ_MID_TIER_PHI), nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  parent_graph, VJ_MID_TIER_BRANCH), nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  parent_graph, VJ_MID_TIER_CALL_GENERIC), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  parent_graph, VJ_MID_TIER_CALL_KNOWN_TARGET), nullptr);
    vj_mid_tier_graph_destroy(parent_graph);

    auto* parent_function = parent_closure->function;
    parent_function->baseline_code = vj_baseline_compile(parent_module, &parent, nullptr);
    ASSERT_NE(parent_function->baseline_code, nullptr);
    parent_function->mid_tier_code = vj_mid_tier_compile(
        parent_module, 0, parent_profile, nullptr);
    ASSERT_NE(parent_function->mid_tier_code, nullptr);
    vj_runtime_feedback_manager_destroy(manager);

    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call_value(vm, vj_value_closure(parent_closure),
                               arguments, 1, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 10);
    ASSERT_EQ(parent_function->mid_tier_execution_count, 1U);
    ASSERT_EQ(child_closure->function->baseline_execution_count, 0U);
    vj_vm_release_returned_value(vm, result);
    ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
    ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
    ASSERT_EQ(vm->active_baseline_frame, nullptr);
    vj_vm_destroy(vm);
    bc_module_destroy(parent_module);
    bc_module_destroy(child_module);
}

TEST(mid_tier_splices_branched_logical_cross_module_managed_child) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    auto* module = bc_module_create("aggregate-logical-module");
    ASSERT_NE(module, nullptr);

    const auto branch_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op(module, BC_LOAD_LOCAL_1);
    bc_emit_op_i16(module, BC_JUMP_IF_FALSE, 0);
    const auto false_patch = static_cast<uint32_t>(module->code_size - 2);
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    bc_emit_op(module, BC_RETURN);
    const auto false_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op(module, BC_CONST_NULL);
    bc_emit_op(module, BC_RETURN);
    bc_patch_u16(module, false_patch,
        static_cast<uint16_t>(false_offset - false_patch - 2));
    BCFuncDef branch{};
    branch.name_idx = static_cast<uint16_t>(bc_const_add_string(
        module, "logical/child.vj::crossBranch", std::strlen(
            "logical/child.vj::crossBranch")));
    branch.code_offset = branch_offset;
    branch.code_size = static_cast<uint32_t>(module->code_size) - branch_offset;
    branch.max_locals = 2;
    branch.max_stack = 1;
    branch.param_count = 2;
    branch.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(module, &branch), 0U);

    const auto target_name = static_cast<uint16_t>(bc_const_add_string(
        module, "logicalTarget", 13));
    const auto parent_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op_u16(module, BC_LOAD_GLOBAL, target_name);
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    bc_emit_op(module, BC_LOAD_LOCAL_1);
    const auto call_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op_u8(module, BC_CALL, 2);
    bc_emit_op(module, BC_RETURN);
    BCFuncDef parent{};
    parent.name_idx = static_cast<uint16_t>(bc_const_add_string(
        module, "logical/parent.vj::crossBranchCaller", std::strlen(
            "logical/parent.vj::crossBranchCaller")));
    parent.code_offset = parent_offset;
    parent.code_size = static_cast<uint32_t>(module->code_size) - parent_offset;
    parent.max_locals = 2;
    parent.max_stack = 3;
    parent.param_count = 2;
    parent.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(module, &parent), 1U);

    ASSERT_EQ(vj_vm_load_module(vm, module), VJ_RESULT_OK);
    auto* branch_closure = vj::vm::vj_vm_get_module_function_impl(vm, module, 0);
    auto* parent_closure = vj::vm::vj_vm_get_module_function_impl(vm, module, 1);
    ASSERT_NE(branch_closure, nullptr);
    ASSERT_NE(parent_closure, nullptr);
    ASSERT_TRUE(vj_vm_define_global(vm, "logicalTarget",
                                    vj_value_closure(branch_closure)));

    auto* array = vj_array_new(0);
    ASSERT_NE(array, nullptr);
    ASSERT_TRUE(vj_vm_define_global(vm, "logicalRoot", vj_value_array(array)));
    VjValue arguments[] = {vj_value_array(array), vj_value_bool(true)};
    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* branch_profile = vj_runtime_feedback_get_or_create_function(manager,
        module, 0);
    auto* parent_profile = vj_runtime_feedback_get_or_create_function(manager,
        module, 1);
    ASSERT_NE(branch_profile, nullptr);
    ASSERT_NE(parent_profile, nullptr);
    const auto target = vj_value_closure(branch_closure);
    for (unsigned hit = 0; hit < 8; ++hit)
        vj_runtime_feedback_record_call(parent_profile, call_offset, 2, arguments,
            vj_runtime_feedback_observe_call_target(target));

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(module, 1, parent_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_KNOWN_TARGET), nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_BRANCH), nullptr);
    auto* target_guard = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_CHECK_CALL_TARGET);
    ASSERT_NE(target_guard, nullptr);
    ASSERT_EQ(target_guard->call_target_module, module);
    ASSERT_EQ(target_guard->call_target_function_index, 0U);
    vj_mid_tier_graph_destroy(graph);

    auto* parent_function = parent_closure->function;
    parent_function->baseline_code = vj_baseline_compile(module, &parent, nullptr);
    ASSERT_NE(parent_function->baseline_code, nullptr);
    parent_function->mid_tier_code = vj_mid_tier_compile(module, 1,
                                                         parent_profile, nullptr);
    ASSERT_NE(parent_function->mid_tier_code, nullptr);
    vj_runtime_feedback_manager_destroy(manager);

    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "logical/parent.vj::crossBranchCaller",
                         arguments, 2, &result), VJ_RESULT_OK);
    ASSERT_EQ(result.bits, arguments[0].bits);
    ASSERT_EQ(parent_function->mid_tier_execution_count, 1U);
    ASSERT_EQ(branch_closure->function->baseline_child_execution_count, 0U);
    vj_vm_release_returned_value(vm, result);
    vj_vm_collect_garbage(vm);
    ASSERT_TRUE(vj_gc_is_registered_object(&array->obj, VJ_OBJ_ARRAY));

    arguments[1] = vj_value_bool(false);
    ASSERT_EQ(vj_vm_call(vm, "logical/parent.vj::crossBranchCaller",
                         arguments, 2, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_null(result));
    ASSERT_EQ(parent_function->mid_tier_execution_count, 2U);
    ASSERT_EQ(branch_closure->function->baseline_child_execution_count, 0U);
    ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
    ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
    ASSERT_EQ(vm->active_baseline_frame, nullptr);
    vj_vm_destroy(vm);
    bc_module_destroy(module);
}

TEST(mid_tier_splices_nested_branched_logical_cross_module_managed_child) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    auto* module = bc_module_create("nested-aggregate-logical-module");
    ASSERT_NE(module, nullptr);

    const auto branch_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op(module, BC_LOAD_LOCAL_1);
    bc_emit_op_i16(module, BC_JUMP_IF_FALSE, 0);
    const auto false_patch = static_cast<uint32_t>(module->code_size - 2);
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    bc_emit_op(module, BC_RETURN);
    const auto false_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op(module, BC_CONST_NULL);
    bc_emit_op(module, BC_RETURN);
    bc_patch_u16(module, false_patch,
        static_cast<uint16_t>(false_offset - false_patch - 2));
    BCFuncDef branch{};
    branch.name_idx = static_cast<uint16_t>(bc_const_add_string(
        module, "nested/leaf.vj::branch", std::strlen("nested/leaf.vj::branch")));
    branch.code_offset = branch_offset;
    branch.code_size = static_cast<uint32_t>(module->code_size) - branch_offset;
    branch.max_locals = 2;
    branch.max_stack = 1;
    branch.param_count = 2;
    branch.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(module, &branch), 0U);

    const auto leaf_target_name = static_cast<uint16_t>(bc_const_add_string(
        module, "nestedLeafTarget", std::strlen("nestedLeafTarget")));
    const auto wrapper_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op_u16(module, BC_LOAD_GLOBAL, leaf_target_name);
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    bc_emit_op(module, BC_LOAD_LOCAL_1);
    const auto wrapper_call_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op_u8(module, BC_CALL, 2);
    bc_emit_op(module, BC_RETURN);
    BCFuncDef wrapper{};
    wrapper.name_idx = static_cast<uint16_t>(bc_const_add_string(
        module, "nested/wrapper.vj::entry", std::strlen("nested/wrapper.vj::entry")));
    wrapper.code_offset = wrapper_offset;
    wrapper.code_size = static_cast<uint32_t>(module->code_size) - wrapper_offset;
    wrapper.max_locals = 2;
    wrapper.max_stack = 3;
    wrapper.param_count = 2;
    wrapper.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(module, &wrapper), 1U);

    const auto wrapper_target_name = static_cast<uint16_t>(bc_const_add_string(
        module, "nestedWrapperTarget", std::strlen("nestedWrapperTarget")));
    const auto parent_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op_u16(module, BC_LOAD_GLOBAL, wrapper_target_name);
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    bc_emit_op(module, BC_LOAD_LOCAL_1);
    const auto parent_call_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op_u8(module, BC_CALL, 2);
    bc_emit_op(module, BC_STORE_LOCAL_2);
    bc_emit_op_u8(module, BC_CONST_I8, 0);
    bc_emit_op_u16(module, BC_CLOSURE_NEW, 0);
    bc_emit_u8_raw(module, 1);
    bc_emit_u8_raw(module, BC_CAPTURE_OPEN);
    bc_emit_op(module, BC_POP);
    bc_emit_op(module, BC_LOAD_LOCAL_2);
    bc_emit_op(module, BC_RETURN);
    BCFuncDef parent{};
    parent.name_idx = static_cast<uint16_t>(bc_const_add_string(
        module, "nested/parent.vj::entry", std::strlen("nested/parent.vj::entry")));
    parent.code_offset = parent_offset;
    parent.code_size = static_cast<uint32_t>(module->code_size) - parent_offset;
    parent.max_locals = 3;
    parent.max_stack = 3;
    parent.param_count = 2;
    parent.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(module, &parent), 2U);

    ASSERT_EQ(vj_vm_load_module(vm, module), VJ_RESULT_OK);
    auto* branch_closure = vj::vm::vj_vm_get_module_function_impl(vm, module, 0);
    auto* wrapper_closure = vj::vm::vj_vm_get_module_function_impl(vm, module, 1);
    auto* parent_closure = vj::vm::vj_vm_get_module_function_impl(vm, module, 2);
    ASSERT_NE(branch_closure, nullptr);
    ASSERT_NE(wrapper_closure, nullptr);
    ASSERT_NE(parent_closure, nullptr);
    ASSERT_TRUE(vj_vm_define_global(vm, "nestedLeafTarget",
                                    vj_value_closure(branch_closure)));
    ASSERT_TRUE(vj_vm_define_global(vm, "nestedWrapperTarget",
                                    vj_value_closure(wrapper_closure)));

    auto* array = vj_array_new(0);
    ASSERT_NE(array, nullptr);
    ASSERT_TRUE(vj_vm_define_global(vm, "nestedRoot", vj_value_array(array)));
    VjValue arguments[] = {vj_value_array(array), vj_value_bool(true)};
    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* branch_profile = vj_runtime_feedback_get_or_create_function(manager,
        module, 0);
    auto* wrapper_profile = vj_runtime_feedback_get_or_create_function(manager,
        module, 1);
    auto* parent_profile = vj_runtime_feedback_get_or_create_function(manager,
        module, 2);
    ASSERT_NE(branch_profile, nullptr);
    ASSERT_NE(wrapper_profile, nullptr);
    ASSERT_NE(parent_profile, nullptr);
    for (unsigned hit = 0; hit < 8; ++hit) {
        vj_runtime_feedback_record_call(wrapper_profile, wrapper_call_offset, 2, arguments,
            vj_runtime_feedback_observe_call_target(vj_value_closure(branch_closure)));
        vj_runtime_feedback_record_call(parent_profile, parent_call_offset, 2, arguments,
            vj_runtime_feedback_observe_call_target(vj_value_closure(wrapper_closure)));
    }

    VjMidTierGraph* wrapper_graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(module, 1, wrapper_profile, &wrapper_graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(wrapper_graph, nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  wrapper_graph, VJ_MID_TIER_CALL_KNOWN_TARGET), nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  wrapper_graph, VJ_MID_TIER_BRANCH), nullptr);
    vj_mid_tier_graph_destroy(wrapper_graph);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(module, 2, parent_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_KNOWN_TARGET), nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_BRANCH), nullptr);
    unsigned target_guards = 0;
    for (std::size_t index = 0; index < vj_mid_tier_graph_node_count(graph); ++index) {
        const auto* node = vj_mid_tier_graph_node(graph, index);
        if (node->opcode != VJ_MID_TIER_CHECK_CALL_TARGET) continue;
        ++target_guards;
        ASSERT_EQ(node->call_target_module, module);
        ASSERT_TRUE(node->call_target_function_index == 0U ||
                    node->call_target_function_index == 1U);
    }
    ASSERT_EQ(target_guards, 2U);
    vj_mid_tier_graph_destroy(graph);

    auto* parent_function = parent_closure->function;
    parent_function->baseline_code = vj_baseline_compile(module, &parent, nullptr);
    ASSERT_NE(parent_function->baseline_code, nullptr);
    parent_function->mid_tier_code = vj_mid_tier_compile(module, 2,
                                                         parent_profile, nullptr);
    ASSERT_NE(parent_function->mid_tier_code, nullptr);
    vj_runtime_feedback_manager_destroy(manager);

    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "nested/parent.vj::entry", arguments, 2, &result),
              VJ_RESULT_OK);
    ASSERT_EQ(result.bits, arguments[0].bits);
    ASSERT_EQ(parent_function->mid_tier_execution_count, 1U);
    ASSERT_EQ(wrapper_closure->function->baseline_child_execution_count, 0U);
    ASSERT_EQ(branch_closure->function->baseline_child_execution_count, 0U);
    vj_vm_release_returned_value(vm, result);
    vj_vm_collect_garbage(vm);
    ASSERT_TRUE(vj_gc_is_registered_object(&array->obj, VJ_OBJ_ARRAY));

    arguments[1] = vj_value_bool(false);
    ASSERT_EQ(vj_vm_call(vm, "nested/parent.vj::entry", arguments, 2, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_null(result));
    ASSERT_EQ(parent_function->mid_tier_execution_count, 2U);
    ASSERT_EQ(wrapper_closure->function->baseline_child_execution_count, 0U);
    ASSERT_EQ(branch_closure->function->baseline_child_execution_count, 0U);
    ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
    ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
    ASSERT_EQ(vm->active_baseline_frame, nullptr);
    vj_vm_destroy(vm);
    bc_module_destroy(module);
}

static bool managed_call_expect_inline = false;

static VjValue managed_call_collect(int count, VjValue* args) {
    ASSERT_EQ(count, 2);
    ASSERT_TRUE(vj_is_array(args[0]));
    ASSERT_TRUE(vj_is_string(args[1]));
    if (!managed_call_observe) return vj_value_null();
    auto* vm = vj_vm_current();
    ASSERT_NE(vm, nullptr);
    auto* child = vm->active_baseline_frame;
    ASSERT_NE(child, nullptr);
    if (managed_call_expect_inline) ASSERT_EQ(child->parent, nullptr);
    auto* parent = managed_call_expect_inline ? child : child->parent;
    ASSERT_NE(parent, nullptr);
    ASSERT_EQ(parent->jit_roots_authoritative, 1U);
    bool array_root = false;
    bool string_root = false;
    std::size_t array_root_entries = 0;
    std::size_t string_root_entries = 0;
    for (size_t i = 0; i < parent->jit_root_count; ++i) {
        if (parent->jit_roots[i].bits == args[0].bits) {
            array_root = true;
            ++array_root_entries;
        }
        if (parent->jit_roots[i].bits == args[1].bits) {
            string_root = true;
            ++string_root_entries;
        }
    }
    ASSERT_TRUE(array_root);
    ASSERT_TRUE(string_root);
    if (managed_call_expect_inline) {
        // The inlined child keeps one positional entry for each current-frame
        // operand and one ancestor entry is removed by the compiler. The
        // current-frame duplicates cannot be removed because they also back
        // the native argument window.
        ASSERT_EQ(array_root_entries, 2U);
        ASSERT_EQ(string_root_entries, 1U);
    }
    auto* array = vj_as_array(args[0]);
    auto* string = vj_as_string(args[1]);
    const auto collections = vm->gc_collections;
    vj_vm_collect_garbage(vm);
    ASSERT_TRUE(vm->gc_collections > collections);
    ASSERT_TRUE(vj_gc_is_registered_object(&array->obj, VJ_OBJ_ARRAY));
    ASSERT_TRUE(vj_gc_is_registered_object(&string->obj, VJ_OBJ_STRING));
    VjValue nested = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "managedReentry", nullptr, 0, &nested), VJ_RESULT_OK);
    ASSERT_EQ(vj_as_int(nested), 7);
    ASSERT_EQ(vm->active_baseline_frame, child);
    ASSERT_EQ(std::strcmp(string->chars, "managed argument"), 0);
    ++managed_call_observations;
    return vj_value_null();
}

TEST(vm_generated_and_inlined_managed_child_preserves_arguments_across_gc) {
    const auto initial_bytes = vj_get_bytes_allocated();
    for (const bool inline_child : {false, true}) {
    managed_call_expect_inline = inline_child;
    for (const bool optimized_child : {false, true}) {
        auto* vm = vj_vm_create();
        ASSERT_NE(vm, nullptr);
        VMAllocationScope scope(vm);
        vm->baseline_tier_enabled = true;
        vm->mid_tier_enabled = false; // Install exact tiers without a scheduling race.
        auto* mod = bc_module_create("generated-managed-call");
        ASSERT_NE(mod, nullptr);
        auto name = [&](const char* text) {
            return static_cast<uint16_t>(bc_const_add_string(mod, text, std::strlen(text)));
        };
        const auto collector_name = name("managedCollect");
        const auto child_name = name("managedChild");
        const auto result_name = name("managedChildResult");
        BCFuncDef definitions[4]{};
        definitions[0].name_idx = child_name;
        // Save the array, overwrite the child's first parameter with the
        // string, collect using both values, and return the original array.
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        bc_emit_op(mod, BC_STORE_LOCAL_2);
        bc_emit_op(mod, BC_LOAD_LOCAL_1);
        bc_emit_op(mod, BC_STORE_LOCAL_0);
        bc_emit_op_u16(mod, BC_LOAD_GLOBAL, collector_name);
        bc_emit_op(mod, BC_LOAD_LOCAL_2);
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        const auto child_call = static_cast<uint32_t>(mod->code_size);
        bc_emit_op_u8(mod, BC_CALL, 2);
        bc_emit_op(mod, BC_POP);
        bc_emit_op(mod, BC_LOAD_LOCAL_2);
        bc_emit_op(mod, BC_RETURN);
        definitions[0].code_size = static_cast<uint32_t>(mod->code_size);
        definitions[0].max_stack = 3;
        definitions[0].max_locals = 3;
        definitions[0].param_count = 2;

        definitions[1].name_idx = name("managedParent");
        definitions[1].code_offset = static_cast<uint32_t>(mod->code_size);
        bc_emit_op_u16(mod, BC_LOAD_GLOBAL, child_name);
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        bc_emit_op(mod, BC_LOAD_LOCAL_1);
        const auto parent_call = static_cast<uint32_t>(mod->code_size);
        bc_emit_op_u8(mod, BC_CALL, 2);
        bc_emit_op_u16(mod, BC_STORE_GLOBAL, result_name);
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        bc_emit_op(mod, BC_RETURN);
        definitions[1].code_size = static_cast<uint32_t>(mod->code_size) - definitions[1].code_offset;
        definitions[1].max_stack = 3;
        definitions[1].max_locals = 2;
        definitions[1].param_count = 2;

        definitions[2].name_idx = name("managedReentry");
        definitions[2].code_offset = static_cast<uint32_t>(mod->code_size);
        bc_emit_op_u8(mod, BC_CONST_I8, 7);
        bc_emit_op(mod, BC_RETURN);
        definitions[2].code_size = 3;
        definitions[2].max_stack = 1;
        definitions[3].name_idx = name("managedReplacement");
        definitions[3].code_offset = static_cast<uint32_t>(mod->code_size);
        bc_emit_op(mod, BC_LOAD_LOCAL_1);
        bc_emit_op(mod, BC_RETURN);
        definitions[3].code_size = 2;
        definitions[3].max_stack = 1;
        definitions[3].max_locals = 2;
        definitions[3].param_count = 2;
        for (unsigned i = 0; i < 4; ++i) {
            definitions[i].flags = BC_FUNC_FLAG_EXPORTED;
            ASSERT_EQ(bc_func_add(mod, &definitions[i]), i);
        }
        ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
        ASSERT_TRUE(vj_vm_register_native(vm, "managedCollect", managed_call_collect, 2));
        ASSERT_TRUE(vj_vm_define_global(vm, "managedChildResult", vj_value_null()));
        VjValue native = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(vm, "managedCollect", &native));
        auto* child = vm->constant_caches[0].functions[0]->function;
        auto* parent = vm->constant_caches[0].functions[1]->function;
        auto* manager = vj_runtime_feedback_manager_create();
        ASSERT_NE(manager, nullptr);
        auto* array = vj_array_new(0);
        auto* string = vj_string_new("managed argument", 16);
        ASSERT_NE(array, nullptr);
        ASSERT_NE(string, nullptr);
        VjValue arguments[] = {vj_value_array(array), vj_value_string(string)};
        for (unsigned i = 0; i < 2; ++i) {
            if (i && !inline_child) {
                // Preserve ordinary child-ABI coverage when the caller has no
                // related specialization profile; the second lane supplies it.
                vj_runtime_feedback_manager_destroy(manager);
                manager = vj_runtime_feedback_manager_create();
                ASSERT_NE(manager, nullptr);
            }
            auto* function = i ? parent : child;
            function->baseline_code = vj_baseline_compile(mod, &definitions[i], nullptr);
            ASSERT_NE(function->baseline_code, nullptr);
            auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, i);
            const auto target = i
                ? vj_value_closure(vm->constant_caches[0].functions[0]) : native;
            for (unsigned hit = 0; hit < 8; ++hit)
                vj_runtime_feedback_record_call(profile, i ? parent_call : child_call,
                    2, arguments, vj_runtime_feedback_observe_call_target(target));
            if (i || optimized_child) {
                VjMidTierGraph* graph = nullptr;
                ASSERT_EQ(vj_mid_tier_build_graph(mod, i, profile, &graph), VJ_MID_TIER_BUILD_OK);
                ASSERT_NE(vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_CALL_KNOWN_TARGET), nullptr);
                vj_mid_tier_graph_destroy(graph);
                function->mid_tier_code = vj_mid_tier_compile(mod, i, profile, nullptr);
                ASSERT_NE(function->mid_tier_code, nullptr);
            }
        }
        managed_call_observations = 0;
        managed_call_observe = true;
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "managedParent", arguments, 2, &result), VJ_RESULT_OK);
        ASSERT_EQ(result.bits, arguments[0].bits);
        VjValue child_result = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(vm, "managedChildResult", &child_result));
        ASSERT_EQ(child_result.bits, arguments[0].bits);
        ASSERT_EQ(managed_call_observations, 1U);
        ASSERT_EQ(parent->mid_tier_execution_count, 1U);
        ASSERT_EQ(child->baseline_child_execution_count, inline_child ? 0U : 1U);
        ASSERT_EQ(child->mid_tier_execution_count, optimized_child && !inline_child ? 1U : 0U);
        ASSERT_EQ(parent->baseline_deopt_count, 0U);
        ASSERT_EQ(child->baseline_deopt_count, 0U);
        ASSERT_EQ(vm->baseline_generic_child_frame_count, 0U);
        ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
        ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
        ASSERT_EQ(vm->active_baseline_frame, nullptr);
        managed_call_observe = false;
        vj_vm_release_returned_value(vm, result);

        // Attribution only: time an actual optimized caller, not a host-driven
        // leaf. Collection/reentry assertions above remain outside this loop.
        const char* probe = std::getenv("VJ_VM_GENERATED_MANAGED_ENTRY_PROBE");
        const unsigned calls = probe && std::strcmp(probe, "1") == 0 ? 100000 : 100;
        const auto parent_before = parent->mid_tier_execution_count;
        const auto child_before = child->baseline_child_execution_count;
        const auto start = std::chrono::steady_clock::now();
        for (unsigned i = 0; i < calls; ++i) {
            ASSERT_EQ(vj_vm_call(vm, "managedParent", arguments, 2, &result), VJ_RESULT_OK);
            ASSERT_EQ(result.bits, arguments[0].bits);
            ASSERT_TRUE(vj_vm_get_global(vm, "managedChildResult", &child_result));
            ASSERT_EQ(child_result.bits, arguments[0].bits);
            vj_vm_release_returned_value(vm, result);
        }
        const auto elapsed = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - start).count();
        ASSERT_EQ(parent->mid_tier_execution_count - parent_before, calls);
        ASSERT_EQ(child->baseline_child_execution_count - child_before, inline_child ? 0U : calls);
        ASSERT_EQ(parent->baseline_deopt_count, 0U);
        ASSERT_EQ(child->baseline_deopt_count, 0U);
        if (probe && std::strcmp(probe, "1") == 0)
            std::printf("    generated-managed-entry child=%s calls=%u elapsed_ms=%.3f\n",
                optimized_child ? "mid" : "baseline", calls, elapsed);

        // Invalidate the actual compiled caller's target guard, then restore
        // it. The replacement returns the string rather than the array.
        const auto executions = parent->mid_tier_execution_count;
        ASSERT_TRUE(vj_vm_set_global(vm, "managedChild",
            vj_value_closure(vm->constant_caches[0].functions[3])));
        ASSERT_EQ(vj_vm_call(vm, "managedParent", arguments, 2, &result), VJ_RESULT_OK);
        ASSERT_EQ(result.bits, arguments[0].bits);
        ASSERT_TRUE(vj_vm_get_global(vm, "managedChildResult", &child_result));
        ASSERT_EQ(child_result.bits, arguments[1].bits);
        ASSERT_EQ(parent->mid_tier_execution_count, executions);
        ASSERT_EQ(parent->mid_tier_deopt_count, 1U);
        vj_vm_release_returned_value(vm, result);
        ASSERT_TRUE(vj_vm_set_global(vm, "managedChild",
            vj_value_closure(vm->constant_caches[0].functions[0])));
        ASSERT_EQ(vj_vm_call(vm, "managedParent", arguments, 2, &result), VJ_RESULT_OK);
        ASSERT_EQ(result.bits, arguments[0].bits);
        ASSERT_TRUE(vj_vm_get_global(vm, "managedChildResult", &child_result));
        ASSERT_EQ(child_result.bits, arguments[0].bits);
        ASSERT_EQ(parent->mid_tier_execution_count, executions + 1U);
        ASSERT_EQ(parent->mid_tier_deopt_count, 1U);
        ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
        ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
        ASSERT_EQ(vm->active_baseline_frame, nullptr);
        vj_vm_release_returned_value(vm, result);
        ASSERT_TRUE(vj_vm_set_global(vm, "managedChildResult", vj_value_null()));
        vj_vm_collect_garbage(vm);
        ASSERT_FALSE(vj_gc_is_registered_object(&array->obj, VJ_OBJ_ARRAY));
        ASSERT_FALSE(vj_gc_is_registered_object(&string->obj, VJ_OBJ_STRING));
        vj_runtime_feedback_manager_destroy(manager);
        vj_vm_destroy(vm);
        bc_module_destroy(mod);
    }
    }
    managed_call_expect_inline = false;
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}
