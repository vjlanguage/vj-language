// Graph-region admission must eliminate an ordinary child activation without
// losing managed roots or replaying effects when a later operation fails.
TEST(runtime_feedback_snapshot_freezes_dynamic_dependencies) {
    // Omitting BC_CALL dependency capture loses child specialization evidence
    // as soon as the owner manager is destroyed.
    for (unsigned scenario = 0; scenario < 8; ++scenario) {
        auto* module = bc_module_create("dynamicSnapshot");
        ASSERT_NE(module, nullptr);
        bc_emit_op(module, BC_NOP);
        bc_emit_op_u8(module, BC_CALL, 1);
        BCFuncDef caller{};
        caller.code_size = scenario == 7 ? 2 : 3;
        ASSERT_EQ(bc_func_add(module, &caller), 0U);
        BCFuncDef child{};
        child.code_offset = 3;
        child.code_size = 1;
        bc_emit_op(module, BC_I_ADD);
        ASSERT_EQ(bc_func_add(module, &child), 1U);
        VjFunction target{};
        target.module = module;
        target.func_idx = 1;
        VjClosure closure{};
        closure.function = &target;
        VjFunction other{};
        other.module = module;
        other.func_idx = 1;
        auto* manager = vj_runtime_feedback_manager_create();
        ASSERT_NE(manager, nullptr);
        auto* profile = vj_runtime_feedback_get_or_create_function(manager, module, 0);
        auto* dependency = vj_runtime_feedback_get_or_create_function(manager, module, 1);
        ASSERT_NE(profile, nullptr);
        ASSERT_NE(dependency, nullptr);
        vj_runtime_feedback_record_binary(dependency, 3,
            vj_value_int(2), vj_value_int(3), vj_value_int(5));
        auto observation = vj_runtime_feedback_observe_call_target(
            scenario == 1 ? vj_value_closure(&closure) : vj_value_function(&target));
        const VjValue argument = vj_value_int(2);
        if (scenario != 2) {
            vj_runtime_feedback_record_call(profile, scenario == 3 ? 0 : 1,
                scenario == 4 ? 0 : 1, &argument, observation);
        }
        if (scenario == 5)
            vj_runtime_feedback_record_call(profile, 1, 1, &argument,
                vj_runtime_feedback_observe_call_target(vj_value_function(&other)));
        if (scenario == 6)
            vj_runtime_feedback_record_call(profile, 1, 1, &argument, {});
        auto* frozen = vj_runtime_feedback_clone(profile);
        ASSERT_NE(frozen, nullptr);
        vj_runtime_feedback_manager_destroy(manager);
        const auto* selected = vj_runtime_feedback_related_function(frozen, module, 1);
        ASSERT_EQ(selected != nullptr, scenario < 2);
        if (selected) {
            const auto* operation = vj_runtime_feedback_get_operation(selected, 3);
            ASSERT_NE(operation, nullptr);
            ASSERT_EQ(operation->observation_count, 1U);
        }
        vj_runtime_feedback_destroy_clone(frozen);
        bc_module_destroy(module);
    }
}

TEST(runtime_feedback_snapshot_keeps_cross_module_dependencies_distinct) {
    auto* caller_module = bc_module_create("snapshotCaller");
    auto* left_module = bc_module_create("snapshotLeft");
    auto* right_module = bc_module_create("snapshotRight");
    ASSERT_NE(caller_module, nullptr);
    ASSERT_NE(left_module, nullptr);
    ASSERT_NE(right_module, nullptr);
    bc_emit_op_u8(caller_module, BC_CALL, 1);
    bc_emit_op_u8(caller_module, BC_CALL, 1);
    BCFuncDef caller{};
    caller.code_size = 4;
    ASSERT_EQ(bc_func_add(caller_module, &caller), 0U);
    BCFuncDef child{};
    child.code_size = 1;
    bc_emit_op(left_module, BC_RETURN);
    bc_emit_op(right_module, BC_RETURN);
    ASSERT_EQ(bc_func_add(left_module, &child), 0U);
    ASSERT_EQ(bc_func_add(right_module, &child), 0U);
    VjFunction left{};
    left.module = left_module;
    VjFunction right{};
    right.module = right_module;
    VjClosure closure{};
    closure.function = &right;
    auto* manager = vj_runtime_feedback_manager_create();
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, caller_module, 0);
    auto* left_profile = vj_runtime_feedback_get_or_create_function(manager, left_module, 0);
    auto* right_profile = vj_runtime_feedback_get_or_create_function(manager, right_module, 0);
    vj_runtime_feedback_record_binary(left_profile, 0, vj_value_int(1), vj_value_int(2), vj_value_int(3));
    vj_runtime_feedback_record_binary(left_profile, 0, vj_value_int(4), vj_value_int(5), vj_value_int(9));
    vj_runtime_feedback_record_binary(right_profile, 0, vj_value_bool(true), vj_value_bool(false), vj_value_bool(false));
    const auto argument = vj_value_int(1);
    vj_runtime_feedback_record_call(profile, 0, 1, &argument,
        vj_runtime_feedback_observe_call_target(vj_value_function(&left)));
    vj_runtime_feedback_record_call(profile, 2, 1, &argument,
        vj_runtime_feedback_observe_call_target(vj_value_closure(&closure)));
    auto* frozen = vj_runtime_feedback_clone(profile);
    ASSERT_NE(frozen, nullptr);
    vj_runtime_feedback_manager_destroy(manager);
    const auto* frozen_left = vj_runtime_feedback_related_function(frozen, left_module, 0);
    const auto* frozen_right = vj_runtime_feedback_related_function(frozen, right_module, 0);
    ASSERT_NE(frozen_left, nullptr);
    ASSERT_NE(frozen_right, nullptr);
    ASSERT_NE(frozen_left, frozen_right);
    ASSERT_NE(vj_runtime_feedback_get_operation(frozen_left, 0), nullptr);
    ASSERT_NE(vj_runtime_feedback_get_operation(frozen_right, 0), nullptr);
    ASSERT_EQ(vj_runtime_feedback_get_operation(frozen_left, 0)->observation_count, 2U);
    ASSERT_EQ(vj_runtime_feedback_get_operation(frozen_right, 0)->observation_count, 1U);
    vj_runtime_feedback_destroy_clone(frozen);
    bc_module_destroy(caller_module);
    bc_module_destroy(left_module);
    bc_module_destroy(right_module);
}

TEST(runtime_feedback_snapshot_accepts_stable_dynamic_dependency_after_early_miss) {
    auto* caller_module = bc_module_create("snapshotEarlyMissCaller");
    auto* callee_module = bc_module_create("snapshotEarlyMissCallee");
    ASSERT_NE(caller_module, nullptr);
    ASSERT_NE(callee_module, nullptr);
    bc_emit_op_u8(caller_module, BC_CALL, 0);
    BCFuncDef caller{};
    caller.code_size = 2;
    ASSERT_EQ(bc_func_add(caller_module, &caller), 0U);
    bc_emit_op(callee_module, BC_RETURN);
    BCFuncDef callee{};
    callee.code_size = 1;
    ASSERT_EQ(bc_func_add(callee_module, &callee), 0U);

    VjFunction target{};
    target.module = callee_module;
    target.func_idx = 0;
    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* caller_profile =
        vj_runtime_feedback_get_or_create_function(manager, caller_module, 0);
    auto* callee_profile =
        vj_runtime_feedback_get_or_create_function(manager, callee_module, 0);
    ASSERT_NE(caller_profile, nullptr);
    ASSERT_NE(callee_profile, nullptr);
    const auto early_miss = vj_runtime_feedback_observe_call_target(
        vj_value_null());
    vj_runtime_feedback_record_call(caller_profile, 0, 0, nullptr, early_miss);
    const auto target_observation = vj_runtime_feedback_observe_call_target(
        vj_value_function(&target));
    for (unsigned observation = 0; observation < 5; ++observation) {
        vj_runtime_feedback_record_call(
            caller_profile, 0, 0, nullptr, target_observation);
    }

    const auto* operation = vj_runtime_feedback_get_operation(caller_profile, 0);
    ASSERT_NE(operation, nullptr);
    ASSERT_EQ(operation->miss_count, 1U);
    ASSERT_EQ(operation->observation_count, 6U);
    ASSERT_EQ(operation->call_targets.state,
              VJ_RUNTIME_FEEDBACK_MONOMORPHIC);
    auto* frozen = vj_runtime_feedback_clone(caller_profile);
    ASSERT_NE(frozen, nullptr);
    vj_runtime_feedback_manager_destroy(manager);
    ASSERT_NE(vj_runtime_feedback_related_function(frozen, callee_module, 0),
              nullptr);
    vj_runtime_feedback_destroy_clone(frozen);
    bc_module_destroy(caller_module);
    bc_module_destroy(callee_module);
}

TEST(runtime_feedback_calls_function_includes_static_direct_call) {
    auto* module = bc_module_create("directDependencyCallers");
    ASSERT_NE(module, nullptr);
    bc_emit_op_u32(module, BC_CALL_W, 1);
    bc_emit_u8_raw(module, 0);
    bc_emit_op(module, BC_RETURN);
    const auto callee_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op(module, BC_RETURN);

    BCFuncDef caller{};
    caller.code_size = callee_offset;
    ASSERT_EQ(bc_func_add(module, &caller), 0U);
    BCFuncDef callee_definition{};
    callee_definition.code_offset = callee_offset;
    callee_definition.code_size = 1;
    ASSERT_EQ(bc_func_add(module, &callee_definition), 1U);

    VjFunction callee{};
    callee.module = module;
    callee.func_idx = 1;
    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* caller_profile = vj_runtime_feedback_get_or_create_function(
        manager, module, 0);
    ASSERT_NE(caller_profile, nullptr);
    ASSERT_TRUE(vj_runtime_feedback_calls_function(caller_profile, &callee));

    // A runtime call target can be recorded through a short-lived function
    // descriptor while the VM later resolves the same module/index to its
    // canonical materialized function. Dependency invalidation must use that
    // stable identity as well as pointer equality.
    VjFunction observed_target{};
    observed_target.module = module;
    observed_target.func_idx = 1;
    const auto observed = vj_runtime_feedback_observe_call_target(
        vj_value_function(&observed_target));
    vj_runtime_feedback_record_call(caller_profile, 5, 0, nullptr, observed);
    ASSERT_TRUE(vj_runtime_feedback_calls_function(caller_profile, &callee));

    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(module);
}

TEST(runtime_feedback_snapshot_freezes_transitive_dependencies) {
    // A worker compiling the root must retain the next call edge as well as
    // the direct child edge. Otherwise the child graph loses its own profile
    // when it is built from the immutable snapshot.
    auto* module = bc_module_create("transitiveSnapshot");
    ASSERT_NE(module, nullptr);
    bc_emit_op_u32(module, BC_CALL_W, 1);
    bc_emit_u8_raw(module, 0);
    bc_emit_op(module, BC_RETURN);
    const auto middle_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op_u32(module, BC_CALL_W, 2);
    bc_emit_u8_raw(module, 0);
    bc_emit_op(module, BC_RETURN);
    const auto leaf_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op(module, BC_I_ADD);
    bc_emit_op(module, BC_RETURN);

    BCFuncDef root{};
    root.code_size = middle_offset;
    ASSERT_EQ(bc_func_add(module, &root), 0U);
    BCFuncDef middle{};
    middle.code_offset = middle_offset;
    middle.code_size = leaf_offset - middle_offset;
    ASSERT_EQ(bc_func_add(module, &middle), 1U);
    BCFuncDef leaf{};
    leaf.code_offset = leaf_offset;
    leaf.code_size = 2;
    ASSERT_EQ(bc_func_add(module, &leaf), 2U);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* root_profile = vj_runtime_feedback_get_or_create_function(manager, module, 0);
    auto* middle_profile = vj_runtime_feedback_get_or_create_function(manager, module, 1);
    auto* leaf_profile = vj_runtime_feedback_get_or_create_function(manager, module, 2);
    ASSERT_NE(root_profile, nullptr);
    ASSERT_NE(middle_profile, nullptr);
    ASSERT_NE(leaf_profile, nullptr);
    vj_runtime_feedback_record_binary(leaf_profile, leaf_offset,
        vj_value_int(2), vj_value_int(3), vj_value_int(5));

    auto* frozen = vj_runtime_feedback_clone(root_profile);
    ASSERT_NE(frozen, nullptr);
    vj_runtime_feedback_manager_destroy(manager);
    const auto* frozen_middle =
        vj_runtime_feedback_related_function(frozen, module, 1);
    ASSERT_NE(frozen_middle, nullptr);
    const auto* frozen_leaf =
        vj_runtime_feedback_related_function(frozen_middle, module, 2);
    ASSERT_NE(frozen_leaf, nullptr);
    const auto* operation =
        vj_runtime_feedback_get_operation(frozen_leaf, leaf_offset);
    ASSERT_NE(operation, nullptr);
    ASSERT_EQ(operation->observation_count, 1U);
    vj_runtime_feedback_destroy_clone(frozen);
    bc_module_destroy(module);
}

TEST(runtime_feedback_snapshot_prioritizes_transitive_dynamic_dependencies) {
    // A hot dynamic edge below the first child must survive the shared
    // function cap even when the root has enough cold direct edges to fill it.
    // This models a promoted handler calling a helper that has its own stable
    // call target.
    auto* module = bc_module_create("snapshotDynamicClosurePriority");
    ASSERT_NE(module, nullptr);
    bc_emit_op_u8(module, BC_CALL, 0);
    for (unsigned target = 2; target <= 32; ++target) {
        bc_emit_op_u32(module, BC_CALL_W, target);
        bc_emit_u8_raw(module, 0);
    }
    const auto child_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op_u8(module, BC_CALL, 0);
    const auto leaf_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op(module, BC_RETURN);

    BCFuncDef root{};
    root.code_size = child_offset;
    ASSERT_EQ(bc_func_add(module, &root), 0U);
    for (unsigned target = 1; target <= 32; ++target) {
        BCFuncDef child{};
        child.code_offset = target == 1 ? child_offset : leaf_offset;
        child.code_size = target == 1 ? 2 : 1;
        ASSERT_EQ(bc_func_add(module, &child), target);
    }
    BCFuncDef leaf{};
    leaf.code_offset = leaf_offset;
    leaf.code_size = 1;
    ASSERT_EQ(bc_func_add(module, &leaf), 33U);

    VjFunction targets[34]{};
    for (unsigned target = 1; target <= 33; ++target) {
        targets[target].module = module;
        targets[target].func_idx = target;
    }
    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* root_profile =
        vj_runtime_feedback_get_or_create_function(manager, module, 0);
    auto* child_profile =
        vj_runtime_feedback_get_or_create_function(manager, module, 1);
    ASSERT_NE(root_profile, nullptr);
    ASSERT_NE(child_profile, nullptr);
    for (unsigned target = 2; target <= 33; ++target)
        ASSERT_NE(vj_runtime_feedback_get_or_create_function(
                      manager, module, target), nullptr);
    vj_runtime_feedback_record_call(
        root_profile, 0, 0, nullptr,
        vj_runtime_feedback_observe_call_target(
            vj_value_function(&targets[1])));
    vj_runtime_feedback_record_call(
        child_profile, child_offset, 0, nullptr,
        vj_runtime_feedback_observe_call_target(
            vj_value_function(&targets[33])));

    auto* frozen = vj_runtime_feedback_clone(root_profile);
    ASSERT_NE(frozen, nullptr);
    vj_runtime_feedback_manager_destroy(manager);
    const auto* frozen_child =
        vj_runtime_feedback_related_function(frozen, module, 1);
    ASSERT_NE(frozen_child, nullptr);
    ASSERT_NE(vj_runtime_feedback_related_function(frozen_child, module, 33),
              nullptr);
    // Root direct dependencies retain their own quota even though the hot
    // transitive edge is admitted before cold static edges.
    ASSERT_NE(vj_runtime_feedback_related_function(frozen, module, 32), nullptr);
    vj_runtime_feedback_destroy_clone(frozen);
    bc_module_destroy(module);
}

TEST(runtime_feedback_snapshot_deduplicates_before_capacity_limit) {
    auto* module = bc_module_create("snapshotCapacity");
    ASSERT_NE(module, nullptr);
    for (unsigned repeat = 0; repeat < 40; ++repeat) {
        bc_emit_op_u32(module, BC_CALL_W, 1);
        bc_emit_u8_raw(module, 0);
    }
    for (unsigned target = 2; target <= 33; ++target) {
        bc_emit_op_u32(module, BC_CALL_W, target);
        bc_emit_u8_raw(module, 0);
    }
    BCFuncDef caller{};
    caller.code_size = static_cast<uint32_t>(module->code_size);
    ASSERT_EQ(bc_func_add(module, &caller), 0U);
    BCFuncDef child{};
    for (unsigned target = 1; target <= 33; ++target)
        ASSERT_EQ(bc_func_add(module, &child), target);
    auto* manager = vj_runtime_feedback_manager_create();
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, module, 0);
    for (unsigned target = 33; target > 0; --target)
        ASSERT_NE(vj_runtime_feedback_get_or_create_function(manager, module, target), nullptr);
    auto* frozen = vj_runtime_feedback_clone(profile);
    ASSERT_NE(frozen, nullptr);
    vj_runtime_feedback_manager_destroy(manager);
    // Duplicates cannot crowd out later edges; source order, not registration
    // order, determines which dependency falls beyond the fixed capacity.
    for (unsigned target = 1; target <= 32; ++target)
        ASSERT_NE(vj_runtime_feedback_related_function(frozen, module, target), nullptr);
    ASSERT_EQ(vj_runtime_feedback_related_function(frozen, module, 33), nullptr);
    vj_runtime_feedback_destroy_clone(frozen);
    bc_module_destroy(module);
}

TEST(runtime_feedback_snapshot_rejects_truncated_direct_call) {
    for (unsigned length = 0; length <= 6; ++length) {
        auto* module = bc_module_create("snapshotTruncation");
        ASSERT_NE(module, nullptr);
        bc_emit_op_u32(module, BC_CALL_W, 1);
        bc_emit_u8_raw(module, 0);
        BCFuncDef caller{};
        caller.code_size = length;
        ASSERT_EQ(bc_func_add(module, &caller), 0U);
        BCFuncDef child{};
        ASSERT_EQ(bc_func_add(module, &child), 1U);
        auto* manager = vj_runtime_feedback_manager_create();
        auto* profile = vj_runtime_feedback_get_or_create_function(manager, module, 0);
        ASSERT_NE(vj_runtime_feedback_get_or_create_function(manager, module, 1), nullptr);
        auto* frozen = vj_runtime_feedback_clone(profile);
        ASSERT_NE(frozen, nullptr);
        vj_runtime_feedback_manager_destroy(manager);
        const auto* selected = vj_runtime_feedback_related_function(frozen, module, 1);
        ASSERT_EQ(selected != nullptr, length == 6U);
        vj_runtime_feedback_destroy_clone(frozen);
        bc_module_destroy(module);
    }
}

TEST(runtime_feedback_snapshot_mixed_calls_share_limits) {
    // Dynamic dependencies must not bypass the shared capacity/operation
    // limits or charge a repeated direct edge for the same child twice. They
    // do receive priority over later direct-only edges because they carry
    // actual runtime evidence.
    for (bool operation_budget : {false, true}) {
        auto* module = bc_module_create("mixedSnapshotLimits");
        ASSERT_NE(module, nullptr);
        std::vector<std::pair<uint32_t, unsigned>> dynamic_sites;
        auto emit = [&](unsigned target, bool dynamic) {
            if (dynamic) {
                dynamic_sites.emplace_back(static_cast<uint32_t>(module->code_size), target);
                bc_emit_op_u8(module, BC_CALL, 0);
            } else {
                bc_emit_op_u32(module, BC_CALL_W, target);
                bc_emit_u8_raw(module, 0);
            }
        };
        for (unsigned repeat = 0; repeat < 40; ++repeat) emit(1, repeat % 2 == 0);
        for (unsigned target = 2; target <= 33; ++target) emit(target, target % 2 != 0);
        BCFuncDef caller{};
        caller.code_size = static_cast<uint32_t>(module->code_size);
        ASSERT_EQ(bc_func_add(module, &caller), 0U);
        VjFunction targets[34]{};
        for (unsigned target = 1; target <= 33; ++target) {
            BCFuncDef child{};
            child.code_offset = static_cast<uint32_t>(module->code_size);
            child.code_size = operation_budget ? (target == 1 ? 1023 : target == 2 ? 2 : 1) : 0;
            for (unsigned pc = 0; pc < child.code_size; ++pc) bc_emit_op(module, BC_I_ADD);
            ASSERT_EQ(bc_func_add(module, &child), target);
            targets[target].module = module;
            targets[target].func_idx = target;
        }
        auto* manager = vj_runtime_feedback_manager_create();
        ASSERT_NE(manager, nullptr);
        auto* profile = vj_runtime_feedback_get_or_create_function(manager, module, 0);
        ASSERT_NE(profile, nullptr);
        for (unsigned target = 33; target > 0; --target) {
            auto* child_profile = vj_runtime_feedback_get_or_create_function(manager, module, target);
            ASSERT_NE(child_profile, nullptr);
            const auto* child = bc_func_get(module, target);
            for (unsigned pc = 0; pc < child->code_size; ++pc)
                vj_runtime_feedback_record_binary(child_profile, child->code_offset + pc,
                    vj_value_int(2), vj_value_int(3), vj_value_int(5));
        }
        for (const auto& site : dynamic_sites)
            vj_runtime_feedback_record_call(profile, site.first, 0, nullptr,
                vj_runtime_feedback_observe_call_target(vj_value_function(&targets[site.second])));
        auto* frozen = vj_runtime_feedback_clone(profile);
        ASSERT_NE(frozen, nullptr);
        vj_runtime_feedback_manager_destroy(manager);
        for (unsigned target = 1; target <= 33; ++target) {
            const auto* selected = vj_runtime_feedback_related_function(frozen, module, target);
            ASSERT_EQ(selected != nullptr,
                operation_budget ? (target == 1 || target == 3)
                                 : (target != 32U));
        }
        vj_runtime_feedback_destroy_clone(frozen);
        bc_module_destroy(module);
    }
}

TEST(runtime_feedback_snapshot_accounts_remaining_operation_budget) {
    auto* module = bc_module_create("snapshotOperations");
    ASSERT_NE(module, nullptr);
    for (unsigned target : {1U, 1U, 2U, 3U, 4U}) {
        bc_emit_op_u32(module, BC_CALL_W, target);
        bc_emit_u8_raw(module, 0);
    }
    BCFuncDef caller{};
    caller.code_size = static_cast<uint32_t>(module->code_size);
    ASSERT_EQ(bc_func_add(module, &caller), 0U);
    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, module, 0);
    const unsigned counts[] = {1023U, 2U, 1U, 1U};
    for (unsigned index = 0; index < 4; ++index) {
        BCFuncDef child{};
        child.code_offset = static_cast<uint32_t>(module->code_size);
        for (unsigned operation = 0; operation < counts[index]; ++operation)
            bc_emit_op(module, BC_I_ADD);
        child.code_size = counts[index];
        ASSERT_EQ(bc_func_add(module, &child), index + 1U);
        auto* feedback = vj_runtime_feedback_get_or_create_function(manager, module, index + 1U);
        ASSERT_NE(feedback, nullptr);
        for (unsigned operation = 0; operation < counts[index]; ++operation)
            vj_runtime_feedback_record_binary(feedback, child.code_offset + operation,
                vj_value_int(1), vj_value_int(1), vj_value_int(2));
    }
    auto* frozen = vj_runtime_feedback_clone(profile);
    ASSERT_NE(frozen, nullptr);
    vj_runtime_feedback_manager_destroy(manager);
    ASSERT_NE(vj_runtime_feedback_related_function(frozen, module, 1), nullptr);
    ASSERT_EQ(vj_runtime_feedback_related_function(frozen, module, 2), nullptr);
    ASSERT_NE(vj_runtime_feedback_related_function(frozen, module, 3), nullptr);
    ASSERT_EQ(vj_runtime_feedback_related_function(frozen, module, 4), nullptr);
    vj_runtime_feedback_destroy_clone(frozen);
    bc_module_destroy(module);
}

TEST(runtime_feedback_snapshot_skips_closure_descriptor_payload) {
    // Descriptor bytes deliberately resemble a complete call to target 1.
    // Only the actual instruction after the six descriptors calls target 2.
    for (unsigned length = 0; length <= 16; ++length) {
        auto* module = bc_module_create("snapshotClosureBoundary");
        ASSERT_NE(module, nullptr);
        bc_emit_op_u16(module, BC_CLOSURE_NEW, 0);
        bc_emit_u8_raw(module, 6);
        bc_emit_op_u32(module, BC_CALL_W, 1);
        bc_emit_u8_raw(module, 0);
        bc_emit_op_u32(module, BC_CALL_W, 2);
        bc_emit_u8_raw(module, 0);
        BCFuncDef caller{};
        caller.code_size = length;
        ASSERT_EQ(bc_func_add(module, &caller), 0U);
        BCFuncDef child{};
        ASSERT_EQ(bc_func_add(module, &child), 1U);
        ASSERT_EQ(bc_func_add(module, &child), 2U);
        auto* manager = vj_runtime_feedback_manager_create();
        ASSERT_NE(manager, nullptr);
        auto* profile = vj_runtime_feedback_get_or_create_function(manager, module, 0);
        ASSERT_NE(vj_runtime_feedback_get_or_create_function(manager, module, 1), nullptr);
        ASSERT_NE(vj_runtime_feedback_get_or_create_function(manager, module, 2), nullptr);
        auto* frozen = vj_runtime_feedback_clone(profile);
        ASSERT_NE(frozen, nullptr);
        vj_runtime_feedback_manager_destroy(manager);
        ASSERT_EQ(vj_runtime_feedback_related_function(frozen, module, 1), nullptr);
        ASSERT_EQ(vj_runtime_feedback_related_function(frozen, module, 2) != nullptr,
                  length == 16U);
        vj_runtime_feedback_destroy_clone(frozen);
        bc_module_destroy(module);
    }
}

static unsigned inline_region_collections = 0;
static VjValue expired_root_value = {};
static unsigned expired_root_collections = 0;

static VjValue remember_expiring_root(int count, VjValue* arguments) {
    ASSERT_EQ(count, 1);
    expired_root_value = arguments[0]; // Observation only, deliberately not a VM root.
    return vj_value_null();
}

static VjValue collect_expiring_root(int count, VjValue*) {
    ASSERT_EQ(count, 0);
    auto* vm = vj_vm_current();
    ASSERT_NE(vm, nullptr);
    vj_vm_collect_garbage(vm);
    ASSERT_FALSE(vj_gc_is_registered_object(vj_as_obj(expired_root_value), VJ_OBJ_OBJECT));
    ++expired_root_collections;
    return vj_value_null();
}

static void check_collected_dead_local(bool force_deopt) {
    const auto initial_bytes = vj_get_bytes_allocated();
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    auto* mod = bc_module_create("expired-root");
    ASSERT_NE(mod, nullptr);
    const auto name = [&](const char* text) {
        return static_cast<uint16_t>(bc_const_add_string(mod, text, std::strlen(text)));
    };
    const auto remember = name("rememberRoot");
    const auto collect = name("collectRoot");
    bc_emit_op_u16(mod, BC_O_NEW, name("test:ExpiredRoot:struct_1_id_419:value"));
    bc_emit_op(mod, BC_STORE_LOCAL_1);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, remember);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    const auto remember_pc = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 1);
    bc_emit_op(mod, BC_POP);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, collect);
    const auto collect_pc = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 0);
    bc_emit_op(mod, BC_POP);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u16(mod, BC_O_GET, 0);
    uint32_t deopt_pc = 0;
    if (force_deopt) {
        bc_emit_op(mod, BC_CONST_TRUE);
        deopt_pc = static_cast<uint32_t>(mod->code_size);
        bc_emit_op(mod, BC_I_SUB);
    }
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef definition{};
    definition.name_idx = name("expiredRoot");
    definition.code_size = static_cast<uint32_t>(mod->code_size);
    definition.max_locals = 2;
    definition.max_stack = 2;
    definition.param_count = 1;
    definition.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &definition), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    ASSERT_TRUE(vj_vm_register_native(vm, "rememberRoot", remember_expiring_root, 1));
    ASSERT_TRUE(vj_vm_register_native(vm, "collectRoot", collect_expiring_root, 0));
    auto* manager = vj_runtime_feedback_manager_create();
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    VjValue remember_value = vj_value_null(), collect_value = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "rememberRoot", &remember_value));
    ASSERT_TRUE(vj_vm_get_global(vm, "collectRoot", &collect_value));
    VjValue observed = vj_value_null();
    for (unsigned i = 0; i < 8; ++i) {
        vj_runtime_feedback_record_call(profile, remember_pc, 1, &observed,
            vj_runtime_feedback_observe_call_target(remember_value));
        vj_runtime_feedback_record_call(profile, collect_pc, 0, nullptr,
            vj_runtime_feedback_observe_call_target(collect_value));
    }
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, profile, &graph), VJ_MID_TIER_BUILD_OK);
    unsigned collecting_snapshots = 0;
    for (std::size_t i = 0; i < vj_mid_tier_graph_node_count(graph); ++i) {
        const auto* node = vj_mid_tier_graph_node(graph, i);
        if (node->opcode != VJ_MID_TIER_CALL_KNOWN_TARGET ||
            node->bytecode_offset != collect_pc) continue;
        ASSERT_NE(node->frame_state, nullptr);
        // Recovery after this collection must not restore the expired pointer.
        ASSERT_EQ(node->frame_state->locals[1].kind, VJ_MID_TIER_FRAME_VALUE_NULL);
        ++collecting_snapshots;
    }
    ASSERT_EQ(collecting_snapshots, 1U);
    vj_mid_tier_graph_destroy(graph);
    auto* function = vm->constant_caches[0].functions[0]->function;
    function->mid_tier_code = vj_mid_tier_compile(mod, 0, profile, nullptr);
    ASSERT_NE(function->mid_tier_code, nullptr);
    function->baseline_compile_attempted = true;
    vj_runtime_feedback_manager_destroy(manager);
    auto* receiver = vj_object_new(0, 1);
    ASSERT_NE(receiver, nullptr);
    ASSERT_TRUE(vj::vm::vj_object_set_lazy_source_impl(receiver,
        [](void* opaque, size_t index) {
            auto* vm = static_cast<VjVM*>(opaque);
            ASSERT_EQ(index, 0U);
            ASSERT_EQ(expired_root_collections, 1U);
            for (auto* frame = vm->active_baseline_frame; frame; frame = frame->parent)
                for (size_t i = 0; i < frame->jit_root_count; ++i)
                    ASSERT_NE(frame->jit_roots[i].bits, expired_root_value.bits);
            vj_vm_collect_garbage(vm);
            ++expired_root_collections;
            return vj_value_int(42);
        }, nullptr, vm));
    expired_root_collections = 0;
    VjValue argument = vj_value_object(receiver), result = vj_value_null();
    if (force_deopt) {
        const auto capacity = vj_mid_tier_slot_count(function->mid_tier_code);
        for (size_t i = 0; i <= capacity; ++i) ASSERT_TRUE(vj_vm_push(vm, vj_value_null()));
        VjBaselineFrame frame{};
        frame.vm = vm;
        frame.module = mod;
        frame.closure = vm->constant_caches[0].functions[0];
        frame.slots = vm->stack.value_stack.values + 1;
        frame.slots[0] = argument;
        frame.slots[1] = vj_value_int(456); // Recovery must actively clear this slot.
        frame.local_count = 2;
        frame.slot_capacity = capacity;
        frame.stack_top = 2;
        frame.result = &result;
        vm->stack.value_stack.top = frame.slots + 2;
        vm->active_baseline_frame = &frame;
        ASSERT_FALSE(vj_mid_tier_execute(function->mid_tier_code, &frame));
        ASSERT_FALSE(frame.call_error);
        ASSERT_NE(frame.deopt_state, nullptr);
        ASSERT_EQ(frame.bytecode_offset, deopt_pc);
        ASSERT_EQ(frame.deopt_state->resume_bytecode_offset, deopt_pc);
        ASSERT_EQ(frame.stack_top, 4U);
        ASSERT_EQ(frame.slots[1].bits, vj_value_null().bits);
        ASSERT_EQ(frame.slots[2].bits, vj_value_int(42).bits);
        ASSERT_EQ(frame.slots[3].bits, vj_value_bool(true).bits);
        ASSERT_EQ(frame.jit_root_count, 0U);
        // After the native frame unwinds, the physical recovery slots become
        // collector-visible. A stale pointer here must not survive this scan.
        vm->active_baseline_frame = nullptr;
        vm->stack.value_stack.top = frame.slots + frame.stack_top;
        vj_vm_collect_garbage(vm);
        ASSERT_TRUE(vj_gc_is_registered_object(&receiver->obj, VJ_OBJ_OBJECT));
        ASSERT_FALSE(vj_gc_is_registered_object(vj_as_obj(expired_root_value), VJ_OBJ_OBJECT));
    } else {
        ASSERT_EQ(vj_vm_call(vm, "expiredRoot", &argument, 1, &result), VJ_RESULT_OK);
        ASSERT_EQ(vj_as_int(result), 42);
        ASSERT_EQ(function->mid_tier_execution_count, 1U);
        ASSERT_EQ(function->mid_tier_deopt_count, 0U);
    }
    ASSERT_EQ(expired_root_collections, 2U);
    ASSERT_EQ(vm->active_baseline_frame, nullptr);
    expired_root_value = vj_value_null();
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(mid_tier_collected_dead_local_is_not_republished) {
    check_collected_dead_local(false);
}

TEST(mid_tier_collected_dead_local_stays_null_after_deopt) {
    check_collected_dead_local(true);
}

static VjArray* inline_region_expected_array = nullptr;
static bool inline_region_grow_stack = false;
static unsigned inline_region_relocations = 0;
static bool inline_region_native_error = false;
static bool inline_region_reentrant_error = false;
static unsigned inline_region_replacement_calls = 0;

static VjValue inline_region_replacement(int count, VjValue* arguments) {
    ASSERT_EQ(count, 2);
    ASSERT_TRUE(vj_is_array(arguments[0]));
    ASSERT_EQ(vj_as_int(arguments[1]), 0);
    ++inline_region_replacement_calls;
    return vj_value_int(41);
}

static VjValue inline_region_collect(int count, VjValue*) {
    ASSERT_EQ(count, 0);
    auto* array = inline_region_expected_array;
    auto* vm = vj_vm_current();
    ASSERT_NE(vm, nullptr);
    // No global or native-argument root may hide a missing inline-frame root.
    ASSERT_TRUE(vj_vm_set_global(vm, "regionRoot", vj_value_null()));
    const size_t original_depth = vj_stack_depth(&vm->stack);
    if (inline_region_grow_stack && vm->stack.value_stack.capacity < VJ_STACK_MAX) {
        const auto original = reinterpret_cast<uintptr_t>(vm->stack.value_stack.values);
        const size_t capacity = vm->stack.value_stack.capacity;
        for (size_t index = original_depth; index <= capacity; ++index)
            ASSERT_TRUE(vj_stack_push(&vm->stack, vj_value_null()));
        ASSERT_TRUE(vm->stack.value_stack.capacity > capacity);
        if (reinterpret_cast<uintptr_t>(vm->stack.value_stack.values) != original)
            ++inline_region_relocations;
    }
    ++inline_region_collections;
    vj_vm_collect_garbage(vm);
    while (vj_stack_depth(&vm->stack) > original_depth) vj_stack_pop(&vm->stack);
    ASSERT_TRUE(vj_gc_is_registered_object(&array->obj, VJ_OBJ_ARRAY));
    ASSERT_EQ(array->count, 1U);
    ASSERT_TRUE(vj_is_string(array->elements[0]));
    ASSERT_TRUE(vj_gc_is_registered_object(
        &vj_as_string(array->elements[0])->obj, VJ_OBJ_STRING));
    if (inline_region_native_error)
        vj_vm_runtime_error(vm, VJ_RESULT_INDEX_ERROR, "native region failure");
    if (inline_region_reentrant_error) {
        const bool baseline_enabled = vm->baseline_tier_enabled;
        vm->baseline_tier_enabled = false;
        VjValue argument = vj_value_array(array);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "regionReentrantError", &argument, 1, &result),
                  VJ_RESULT_INDEX_ERROR);
        vm->baseline_tier_enabled = baseline_enabled;
    }
    return vj_value_null();
}

static void check_managed_inline_region(bool grow_stack, bool check_trace = false,
                                        bool crowded_feedback = false,
                                        bool native_error_trace = false,
                                        bool reentrant_error_trace = false,
                                        bool array_write_trace = false,
                                        bool dynamic_call = false,
                                        bool bare_target = false,
                                        bool branched_child = false,
                                        bool dead_parent_branch = false) {
    inline_region_grow_stack = grow_stack;
    inline_region_relocations = 0;
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false; // Install exact code without a scheduler race.
    auto* mod = bc_module_create("managed-inline-region");
    ASSERT_NE(mod, nullptr);
    auto name = [&](const char* value) {
        return static_cast<uint16_t>(bc_const_add_string(mod, value, std::strlen(value)));
    };
    const auto effects = name("regionEffects");
    const auto observer = name("regionCollect");
    BCFuncDef child{};
    child.name_idx = name("regionChild");
    child.max_locals = 2;
    child.param_count = 2;
    child.max_stack = array_write_trace ? 4 : 3;
    child.flags = BC_FUNC_FLAG_EXPORTED;
    if (branched_child) {
        bc_emit_op(mod, BC_LOAD_LOCAL_1);
        bc_emit_op_u8(mod, BC_CONST_I8, 0);
        bc_emit_op(mod, BC_CMP_LT);
        const auto branch_pc = static_cast<uint32_t>(mod->code_size);
        bc_emit_op_u16(mod, BC_JUMP_IF_FALSE, 0);
        bc_emit_op_u16(mod, BC_S_NEW, name("Array index out of bounds"));
        bc_emit_op(mod, BC_THROW);
        bc_patch_u16(mod, branch_pc + 1,
            static_cast<uint16_t>(mod->code_size - (branch_pc + 3)));
    }
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, effects);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op_u16(mod, BC_STORE_GLOBAL, effects);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, observer);
    const auto collect_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 0);
    bc_emit_op(mod, BC_POP);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    const auto index_add_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_I_ADD);
    if (array_write_trace) {
        // Write the existing payload so the common lifetime/effect checks
        // apply, but fail at the supplied destination index, not this read.
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        bc_emit_op_u8(mod, BC_CONST_I8, 0);
        bc_emit_op(mod, BC_A_GET);
        bc_emit_op(mod, BC_A_SET);
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        bc_emit_op_u8(mod, BC_CONST_I8, 0);
    }
    bc_emit_op(mod, BC_A_GET);
    bc_emit_op(mod, BC_RETURN);
    child.code_size = static_cast<uint32_t>(mod->code_size);
    ASSERT_EQ(bc_func_add(mod, &child), 0U);
    BCFuncDef parent{};
    parent.name_idx = name("regionParent");
    parent.code_offset = static_cast<uint32_t>(mod->code_size);
    parent.max_locals = dead_parent_branch ? 3 : 2;
    parent.param_count = 2;
    parent.max_stack = dynamic_call ? 3 : 2;
    parent.flags = BC_FUNC_FLAG_EXPORTED;
    if (dead_parent_branch) {
        bc_emit_op(mod, BC_LOAD_LOCAL_1);
        const auto skip = static_cast<uint32_t>(mod->code_size);
        bc_emit_op_u16(mod, BC_JUMP_IF_FALSE, 0);
        bc_emit_op_u16(mod, BC_S_NEW, name("branch-only value"));
        bc_emit_op(mod, BC_STORE_LOCAL_2);
        const auto join = static_cast<uint32_t>(mod->code_size);
        bc_emit_op_u16(mod, BC_JUMP, 0);
        bc_patch_u16(mod, skip + 1, static_cast<uint16_t>(mod->code_size - skip - 3));
        bc_emit_op(mod, BC_CONST_NULL);
        bc_emit_op(mod, BC_POP);
        bc_patch_u16(mod, join + 1, static_cast<uint16_t>(mod->code_size - join - 3));
    }
    if (dynamic_call) bc_emit_op_u16(mod, BC_LOAD_GLOBAL, child.name_idx);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    const auto parent_call_offset = static_cast<uint32_t>(mod->code_size);
    if (dynamic_call) {
        bc_emit_op_u8(mod, BC_CALL, 2);
    } else {
        bc_emit_op_u32(mod, BC_CALL_W, 0);
        bc_emit_u8_raw(mod, 2);
    }
    bc_emit_op(mod, BC_RETURN);
    parent.code_size = static_cast<uint32_t>(mod->code_size) - parent.code_offset;
    ASSERT_EQ(bc_func_add(mod, &parent), 1U);
    if (reentrant_error_trace) {
        BCFuncDef reentrant{};
        reentrant.name_idx = name("regionReentrantError");
        reentrant.code_offset = static_cast<uint32_t>(mod->code_size);
        reentrant.max_locals = 1;
        reentrant.param_count = 1;
        reentrant.max_stack = 2;
        reentrant.flags = BC_FUNC_FLAG_EXPORTED;
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        bc_emit_op_u8(mod, BC_CONST_I8, 1);
        bc_emit_op(mod, BC_A_GET);
        bc_emit_op(mod, BC_RETURN);
        reentrant.code_size = static_cast<uint32_t>(mod->code_size) - reentrant.code_offset;
        ASSERT_EQ(bc_func_add(mod, &reentrant), 2U);
    }
    if (crowded_feedback) {
        for (unsigned index = 0; index < 33; ++index) {
            char label[32];
            std::snprintf(label, sizeof(label), "unrelated%u", index);
            BCFuncDef unrelated = child;
            unrelated.name_idx = name(label);
            ASSERT_EQ(bc_func_add(mod, &unrelated), index + 2U);
        }
    }
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    ASSERT_TRUE(vj_vm_define_global(vm, "regionEffects", vj_value_int(0)));
    ASSERT_TRUE(vj_vm_register_native(vm, "regionCollect", inline_region_collect, 0));
    auto* array = vj_array_new(1);
    auto* string = vj_string_new("region payload", 14);
    ASSERT_NE(array, nullptr);
    ASSERT_NE(string, nullptr);
    inline_region_expected_array = array;
    array->count = 1;
    array->elements[0] = vj_value_string(string);
    VjValue arguments[] = {vj_value_array(array), vj_value_int(0)};
    // Root the fixture independently of host C++ pointers between invocations.
    ASSERT_TRUE(vj_vm_define_global(vm, "regionRoot", arguments[0]));
    VjValue observer_value = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "regionCollect", &observer_value));
    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    if (crowded_feedback) {
        for (unsigned index = 2; index < 35; ++index)
            ASSERT_NE(vj_runtime_feedback_get_or_create_function(manager, mod, index), nullptr);
    }
    auto* child_profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    for (unsigned hit = 0; hit < 8; ++hit) {
        vj_runtime_feedback_record_call(child_profile, collect_offset, 0, nullptr,
            vj_runtime_feedback_observe_call_target(observer_value));
        vj_runtime_feedback_record_binary(child_profile, index_add_offset,
            vj_value_int(0), vj_value_int(0), vj_value_int(0));
    }
    auto* parent_profile = vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    auto* child_function = vm->constant_caches[0].functions[0]->function;
    auto* parent_function = vm->constant_caches[0].functions[1]->function;
    if (dynamic_call) {
        if (bare_target)
            ASSERT_TRUE(vj_vm_set_global(vm, "regionChild", vj_value_function(child_function)));
        VjValue callee = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(vm, "regionChild", &callee));
        for (unsigned hit = 0; hit < 8; ++hit)
            vj_runtime_feedback_record_call(parent_profile, parent_call_offset, 2,
                arguments, vj_runtime_feedback_observe_call_target(callee));
    }
    const char* child_baseline_rejection = nullptr;
    child_function->baseline_code = vj_baseline_compile(mod, &child, &child_baseline_rejection);
    if (!child_function->baseline_code)
        std::printf("    managed child baseline rejection=%s\n", child_baseline_rejection);
    child_function->mid_tier_code = vj_mid_tier_compile(mod, 0, child_profile, nullptr);
    parent_function->baseline_code = vj_baseline_compile(mod, &parent, nullptr);
    auto* frozen_profile = vj_runtime_feedback_clone(parent_profile);
    ASSERT_NE(frozen_profile, nullptr);
    if (dead_parent_branch) {
        VjMidTierGraph* graph = nullptr;
        ASSERT_EQ(vj_mid_tier_build_graph(mod, 1, frozen_profile, &graph), VJ_MID_TIER_BUILD_OK);
        unsigned ancestor_snapshots = 0;
        for (std::size_t i = 0; i < vj_mid_tier_graph_node_count(graph); ++i) {
            const auto* node = vj_mid_tier_graph_node(graph, i);
            if (!node->frame_state || !node->frame_state->parent) continue;
            const auto* ancestor = node->frame_state->parent;
            ASSERT_EQ(ancestor->function_index, 1U);
            ASSERT_EQ(ancestor->local_count, 3U);
            ASSERT_EQ(ancestor->locals[2].kind, VJ_MID_TIER_FRAME_VALUE_NULL);
            ++ancestor_snapshots;
        }
        ASSERT_TRUE(ancestor_snapshots > 0U);
        vj_mid_tier_graph_destroy(graph);
    }
    // A worker must use the captured integer shape, not a later live mutation.
    vj_runtime_feedback_record_binary(child_profile, index_add_offset,
        vj_value_double(0.0), vj_value_double(0.0), vj_value_double(0.0));
    parent_function->mid_tier_code = vj_mid_tier_compile(mod, 1, frozen_profile, nullptr);
    vj_runtime_feedback_destroy_clone(frozen_profile);
    vj_runtime_feedback_manager_destroy(manager);
    ASSERT_NE(child_function->baseline_code, nullptr);
    ASSERT_NE(child_function->mid_tier_code, nullptr);
    ASSERT_NE(parent_function->baseline_code, nullptr);
    ASSERT_NE(parent_function->mid_tier_code, nullptr);
    inline_region_collections = 0;
    auto check_effects = [&](int expected) {
        VjValue value = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(vm, "regionEffects", &value));
        ASSERT_EQ(vj_as_int(value), expected);
        ASSERT_EQ(inline_region_collections, static_cast<unsigned>(expected));
    };
    VjValue result = vj_value_null();
    if (grow_stack) {
        // Exercise the real machine-code ABI on a small VM stack. Public
        // root entry pre-reserves VJ_STACK_MAX and cannot test relocation.
        const size_t slots = vj_mid_tier_slot_count(parent_function->mid_tier_code);
        for (size_t index = 0; index <= slots; ++index)
            ASSERT_TRUE(vj_vm_push(vm, vj_value_null()));
        VjBaselineFrame frame{};
        frame.module = mod;
        frame.vm = vm;
        frame.closure = vm->constant_caches[0].functions[1];
        frame.slots = vm->stack.value_stack.values + 1;
        frame.local_count = 2;
        frame.slot_capacity = slots;
        frame.result = &result;
        for (unsigned invocation = 0; invocation < 2; ++invocation) {
            frame.slots[0] = arguments[0];
            frame.slots[1] = invocation ? vj_value_double(0.0) : vj_value_int(0);
            frame.stack_top = frame.local_count;
            vm->stack.value_stack.top = frame.slots + frame.stack_top;
            vm->active_baseline_frame = &frame;
            const bool completed = vj_mid_tier_execute(parent_function->mid_tier_code, &frame);
            vm->active_baseline_frame = nullptr;
            std::printf("    inline invocation=%u completed=%d error=%d pc=%u effects=%u\n",
                        invocation, completed, frame.call_error, frame.bytecode_offset,
                        inline_region_collections);
            ASSERT_EQ(completed, invocation == 0);
            ASSERT_EQ(frame.diagnostic_state, nullptr);
            ASSERT_FALSE(frame.call_error);
            ASSERT_EQ(frame.slots, vm->stack.value_stack.values + 1);
            check_effects(invocation + 1);
            if (completed) {
                ASSERT_EQ(result.bits, array->elements[0].bits);
            } else {
                ASSERT_NE(frame.deopt_state, nullptr);
                ASSERT_NE(frame.deopt_state->parent, nullptr);
                const auto* leaf = frame.deopt_state;
                ASSERT_EQ(leaf->local_count, 2U);
                ASSERT_EQ(leaf->stack_count, 3U);
                const VjValue* restored = frame.slots + leaf->slot_offset;
                ASSERT_EQ(restored[0].bits, arguments[0].bits);
                ASSERT_EQ(restored[1].bits, vj_value_double(0.0).bits);
                ASSERT_EQ(restored[2].bits, arguments[0].bits);
                ASSERT_EQ(restored[3].bits, vj_value_double(0.0).bits);
                ASSERT_EQ(restored[4].bits, vj_value_int(0).bits);
                ASSERT_TRUE(vj::vm::vj_vm_restore_mid_tier_frames_impl(
                    &frame, vm->stack.value_stack.values, 0));
                ASSERT_EQ(vm->stack.call_stack.frame_count, 2U);
                vm->stop_at_frame_depth = true;
                vm->target_frame_depth = 0;
                ASSERT_EQ(vj_vm_run(vm), VJ_RESULT_TYPE_ERROR);
                check_effects(2);
            }
        }
        ASSERT_EQ(child_function->baseline_child_execution_count, 0U);
        std::printf("    managed region stack relocations=%u\n", inline_region_relocations);
        ASSERT_TRUE(inline_region_relocations > 0U);
        vj_vm_destroy(vm);
        bc_module_destroy(mod);
        inline_region_expected_array = nullptr;
        inline_region_grow_stack = false;
        return;
    }
    ASSERT_EQ(vj_vm_call(vm, "regionParent", arguments, 2, &result), VJ_RESULT_OK);
    ASSERT_EQ(result.bits, array->elements[0].bits);
    check_effects(1);
    ASSERT_TRUE(vj_vm_set_global(vm, "regionRoot", arguments[0]));
    vj_vm_release_returned_value(vm, result);
    ASSERT_EQ(parent_function->mid_tier_execution_count, 1U);
    const auto ordinary_child_entries = child_function->baseline_child_execution_count;
    arguments[1] = vj_value_int(1);
    FILE* trace_output = check_trace ? std::tmpfile() : nullptr;
    if (check_trace) {
        ASSERT_NE(trace_output, nullptr);
        vm->config.error_output = trace_output;
    }
    inline_region_native_error = native_error_trace;
    inline_region_reentrant_error = reentrant_error_trace;
    ASSERT_EQ(vj_vm_call(vm, "regionParent", arguments, 2, &result), VJ_RESULT_INDEX_ERROR);
    inline_region_native_error = false;
    inline_region_reentrant_error = false;
    check_effects(2); // A post-effect guard must not restart the child's body.
    if (check_trace) {
        ASSERT_EQ(std::fflush(trace_output), 0);
        ASSERT_EQ(std::fseek(trace_output, 0, SEEK_SET), 0);
        char trace[1024] = {};
        const auto size = std::fread(trace, 1, sizeof(trace) - 1, trace_output);
        trace[size] = '\0';
        if (native_error_trace)
            ASSERT_NE(std::strstr(trace, "native region failure"), nullptr);
        vm->config.error_output = stderr;
        std::fclose(trace_output);
        // Removing inline diagnostic state must lose the real child here.
        std::printf("%s", trace);
        const char* child_name = std::strstr(trace, reentrant_error_trace
            ? "[1] regionChild" : "[0] regionChild");
        const char* parent_name = std::strstr(trace, reentrant_error_trace
            ? "[2] regionParent" : "[1] regionParent");
        if (reentrant_error_trace) {
            const char* reentrant_name = std::strstr(trace, "[0] regionReentrantError");
            ASSERT_NE(reentrant_name, nullptr);
            ASSERT_NE(child_name, nullptr);
            ASSERT_TRUE(reentrant_name < child_name);
        }
        ASSERT_NE(child_name, nullptr);
        ASSERT_NE(parent_name, nullptr);
        ASSERT_TRUE(child_name < parent_name);
        ASSERT_EQ(std::strstr(parent_name + std::strlen("[1] regionParent"),
                              "regionParent"), nullptr);
    }
    ASSERT_TRUE(vj_vm_set_global(vm, "regionRoot", arguments[0]));
    vj_vm_clear_error(vm);
    arguments[1] = vj_value_int(0);
    ASSERT_EQ(vj_vm_call(vm, "regionParent", arguments, 2, &result), VJ_RESULT_OK);
    ASSERT_EQ(result.bits, array->elements[0].bits);
    check_effects(3);
    vj_vm_release_returned_value(vm, result);
    ASSERT_TRUE(vj_vm_set_global(vm, "regionRoot", arguments[0]));
    // Unlike the bounds-error helper, this input must leave optimized integer
    // code after the earlier global/native effects and resume inside the child.
    const auto deopts_before = parent_function->mid_tier_deopt_count +
                               child_function->mid_tier_deopt_count;
    arguments[1] = vj_value_double(0.0);
    ASSERT_EQ(vj_vm_call(vm, "regionParent", arguments, 2, &result), VJ_RESULT_TYPE_ERROR);
    check_effects(4);
    ASSERT_EQ(parent_function->mid_tier_deopt_count + child_function->mid_tier_deopt_count,
              deopts_before + 1U);
    ASSERT_TRUE(vj_vm_set_global(vm, "regionRoot", arguments[0]));
    vj_vm_clear_error(vm);
    arguments[1] = vj_value_int(0);
    ASSERT_EQ(vj_vm_call(vm, "regionParent", arguments, 2, &result), VJ_RESULT_OK);
    ASSERT_EQ(result.bits, array->elements[0].bits);
    check_effects(5);
    vj_vm_release_returned_value(vm, result);
    ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
    ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
    ASSERT_EQ(vm->active_baseline_frame, nullptr);
    if (branched_child) {
        arguments[1] = vj_value_int(-1);
        ASSERT_TRUE(vj_vm_set_global(vm, "regionRoot", arguments[0]));
        ASSERT_EQ(vj_vm_call(vm, "regionParent", arguments, 2, &result),
                  VJ_RESULT_UNCAUGHT_EXCEPTION);
        const auto* exception = vj_vm_get_exception(vm);
        ASSERT_NE(exception, nullptr);
        ASSERT_TRUE(exception->value_valid);
        ASSERT_TRUE(vj_is_string(exception->value));
        ASSERT_EQ(std::strcmp(vj_as_string(exception->value)->chars,
                              "Array index out of bounds"), 0);
        check_effects(5); // The negative branch precedes child side effects.
        vj_vm_clear_exception(vm);
        vj_vm_clear_error(vm);
        arguments[1] = vj_value_int(0);
    }
    // This is the performance mechanism, not merely a semantic pass through
    // the existing non-inlined child ABI. No counter may be hidden/reset.
    std::printf("    managed region ordinary child entries=%llu\n",
                static_cast<unsigned long long>(ordinary_child_entries));
    ASSERT_EQ(ordinary_child_entries, 0U);
    if (dynamic_call) {
        // A target mismatch must recover the callee slot and both arguments
        // before executing any stale inlined child effects.
        VjValue original = vj_value_null();
        VjValue replacement = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(vm, "regionChild", &original));
        ASSERT_TRUE(vj_vm_register_native(vm, "regionReplacement", inline_region_replacement, 2));
        ASSERT_TRUE(vj_vm_get_global(vm, "regionReplacement", &replacement));
        ASSERT_TRUE(vj_vm_set_global(vm, "regionRoot", arguments[0]));
        ASSERT_TRUE(vj_vm_set_global(vm, "regionChild", replacement));
        inline_region_replacement_calls = 0;
        const auto target_deopts = parent_function->mid_tier_deopt_count;
        ASSERT_EQ(vj_vm_call(vm, "regionParent", arguments, 2, &result), VJ_RESULT_OK);
        ASSERT_EQ(vj_as_int(result), 41);
        ASSERT_EQ(inline_region_replacement_calls, 1U);
        ASSERT_EQ(parent_function->mid_tier_deopt_count, target_deopts + 1U);
        check_effects(5);
        ASSERT_TRUE(vj_vm_set_global(vm, "regionChild", original));
        const auto child_entries = child_function->baseline_child_execution_count;
        ASSERT_EQ(vj_vm_call(vm, "regionParent", arguments, 2, &result), VJ_RESULT_OK);
        ASSERT_EQ(result.bits, array->elements[0].bits);
        ASSERT_EQ(child_function->baseline_child_execution_count, child_entries);
        check_effects(6);
        vj_vm_release_returned_value(vm, result);
    }
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    inline_region_expected_array = nullptr;
    inline_region_grow_stack = false;
}

TEST(mid_tier_managed_region_preserves_effects_without_child_entry) {
    check_managed_inline_region(false);
}

TEST(mid_tier_inline_ancestor_drops_dead_branch_definition) {
    check_managed_inline_region(false, false, false, false, false, false,
                                false, false, false, true);
}

TEST(mid_tier_dynamic_managed_region_eliminates_child_entry) {
    check_managed_inline_region(false, true, false, false, false, false, true);
}

TEST(mid_tier_dynamic_managed_region_recovers_after_relocation) {
    check_managed_inline_region(true, false, false, false, false, false, true);
}

TEST(mid_tier_function_value_managed_region_preserves_gc_and_rebinding) {
    check_managed_inline_region(false, true, false, false, false, false, true, true);
}

TEST(mid_tier_function_value_managed_region_recovers_after_relocation) {
    check_managed_inline_region(true, false, false, false, false, false, true, true);
}

TEST(mid_tier_branched_managed_region_preserves_source_throw) {
    check_managed_inline_region(false, true, false, false, false, false, true, false, true);
}

static void check_cfg_splice_return_order(bool caller_loop) {
    for (bool dynamic : {false, true}) for (bool internal_merge : {false, true}) {
        auto* vm = vj_vm_create();
        ASSERT_NE(vm, nullptr);
        VMAllocationScope scope(vm);
        vm->baseline_tier_enabled = true;
        vm->mid_tier_enabled = false;
        auto* mod = bc_module_create("cfgReturnOrder");
        ASSERT_NE(mod, nullptr);
        BCFuncDef child{};
        child.name_idx = bc_const_add_string(mod, "chooseText", 10);
        child.max_locals = 3;
        child.param_count = 3;
        child.max_stack = 1;
        child.flags = BC_FUNC_FLAG_EXPORTED;
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        const auto branch = static_cast<uint32_t>(mod->code_size);
        bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
        bc_emit_op(mod, BC_LOAD_LOCAL_1);
        const auto jump = static_cast<uint32_t>(mod->code_size);
        if (internal_merge) bc_emit_op_i16(mod, BC_JUMP, 0);
        else bc_emit_op(mod, BC_RETURN);
        bc_patch_u16(mod, branch + 1, static_cast<uint16_t>(mod->code_size - branch - 3));
        bc_emit_op(mod, BC_LOAD_LOCAL_2);
        if (internal_merge)
            bc_patch_u16(mod, jump + 1, static_cast<uint16_t>(mod->code_size - jump - 3));
        bc_emit_op(mod, BC_RETURN);
        child.code_size = static_cast<uint32_t>(mod->code_size);
        ASSERT_EQ(bc_func_add(mod, &child), 0U);
        BCFuncDef parent{};
        parent.name_idx = bc_const_add_string(mod, "joinChoices", 11);
        parent.code_offset = static_cast<uint32_t>(mod->code_size);
        parent.max_locals = caller_loop ? 5 : 3;
        parent.param_count = 3;
        parent.max_stack = dynamic ? 5 : 4;
        parent.flags = BC_FUNC_FLAG_EXPORTED;
        uint32_t loop_start = 0;
        uint32_t loop_exit = 0;
        if (caller_loop) {
            bc_emit_op_u8(mod, BC_CONST_I8, 0);
            bc_emit_op(mod, BC_STORE_LOCAL_3);
            bc_emit_op_u16(mod, BC_S_NEW, bc_const_add_string(mod, "", 0));
            bc_emit_op_u8(mod, BC_STORE_LOCAL, 4);
            loop_start = static_cast<uint32_t>(mod->code_size);
            bc_emit_op(mod, BC_LOAD_LOCAL_3);
            bc_emit_op_u8(mod, BC_CONST_I8, 3);
            bc_emit_op(mod, BC_CMP_LT);
            loop_exit = static_cast<uint32_t>(mod->code_size);
            bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
        }
        uint32_t sites[2]{};
        for (unsigned call = 0; call < 2; ++call) {
            if (dynamic) bc_emit_op_u16(mod, BC_LOAD_GLOBAL, child.name_idx);
            bc_emit_op(mod, BC_LOAD_LOCAL_0);
            if (call) bc_emit_op(mod, BC_LOG_NOT);
            bc_emit_op(mod, BC_LOAD_LOCAL_1);
            bc_emit_op(mod, BC_LOAD_LOCAL_2);
            sites[call] = static_cast<uint32_t>(mod->code_size);
            if (dynamic) bc_emit_op_u8(mod, BC_CALL, 3);
            else {
                bc_emit_op_u32(mod, BC_CALL_W, 0);
                bc_emit_u8_raw(mod, 3);
            }
        }
        bc_emit_op(mod, BC_I_ADD);
        if (caller_loop) {
            bc_emit_op_u8(mod, BC_LOAD_LOCAL, 4);
            bc_emit_op(mod, BC_I_ADD);
            bc_emit_op_u8(mod, BC_STORE_LOCAL, 4);
            bc_emit_op(mod, BC_LOAD_LOCAL_3);
            bc_emit_op_u8(mod, BC_CONST_I8, 1);
            bc_emit_op(mod, BC_I_ADD);
            bc_emit_op(mod, BC_STORE_LOCAL_3);
            const auto backedge = static_cast<uint32_t>(mod->code_size);
            bc_emit_op_i16(mod, BC_JUMP, static_cast<int16_t>(
                static_cast<int32_t>(loop_start) - static_cast<int32_t>(backedge + 3)));
            bc_patch_u16(mod, loop_exit + 1,
                static_cast<uint16_t>(mod->code_size - loop_exit - 3));
            bc_emit_op_u8(mod, BC_LOAD_LOCAL, 4);
        }
        bc_emit_op(mod, BC_RETURN);
        parent.code_size = static_cast<uint32_t>(mod->code_size) - parent.code_offset;
        ASSERT_EQ(bc_func_add(mod, &parent), 1U);
        ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
        VjValue arguments[] = {vj_value_bool(true),
            vj_value_string(vj_string_new("left", 4)),
            vj_value_string(vj_string_new("RIGHT", 5))};
        ASSERT_TRUE(vj_vm_define_global(vm, "leftRoot", arguments[1]));
        ASSERT_TRUE(vj_vm_define_global(vm, "rightRoot", arguments[2]));
        auto* manager = vj_runtime_feedback_manager_create();
        ASSERT_NE(manager, nullptr);
        ASSERT_NE(vj_runtime_feedback_get_or_create_function(manager, mod, 0), nullptr);
        auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 1);
        auto* child_closure = vj::vm::vj_vm_get_module_function_impl(vm, mod, 0);
        auto* function = vj::vm::vj_vm_get_module_function_impl(vm, mod, 1)->function;
        if (dynamic) for (const auto site : sites)
            vj_runtime_feedback_record_call(profile, site, 3, arguments,
                vj_runtime_feedback_observe_call_target(vj_value_closure(child_closure)));
        auto* frozen = vj_runtime_feedback_clone(profile);
        ASSERT_NE(frozen, nullptr);
        vj_runtime_feedback_manager_destroy(manager);
        child_closure->function->baseline_code = vj_baseline_compile(mod, &child, nullptr);
        function->baseline_code = vj_baseline_compile(mod, &parent, nullptr);
        function->mid_tier_code = vj_mid_tier_compile(mod, 1, frozen, nullptr);
        vj_runtime_feedback_destroy_clone(frozen);
        ASSERT_NE(child_closure->function->baseline_code, nullptr);
        ASSERT_NE(function->baseline_code, nullptr);
        ASSERT_NE(function->mid_tier_code, nullptr);
        for (bool condition : {true, false, true}) {
            arguments[0] = vj_value_bool(condition);
            VjValue result = vj_value_null();
            ASSERT_EQ(vj_vm_call(vm, "joinChoices", arguments, 3, &result), VJ_RESULT_OK);
            ASSERT_TRUE(vj_is_string(result));
            const char* expected = caller_loop
                ? (condition ? "leftRIGHTleftRIGHTleftRIGHT" : "RIGHTleftRIGHTleftRIGHTleft")
                : (condition ? "leftRIGHT" : "RIGHTleft");
            ASSERT_EQ(std::strcmp(vj_as_string(result)->chars, expected), 0);
            vj_vm_release_returned_value(vm, result);
            vj_vm_collect_garbage(vm);
            ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
            ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
        }
        ASSERT_EQ(function->mid_tier_execution_count, 3U);
        ASSERT_EQ(function->mid_tier_deopt_count, 0U);
        ASSERT_EQ(child_closure->function->baseline_child_execution_count, 0U);
        vj_vm_destroy(vm);
        bc_module_destroy(mod);
    }
}

TEST(mid_tier_inline_recovery_preserves_parent_call_site) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    auto* mod = bc_module_create("parentContinuation");
    ASSERT_NE(mod, nullptr);
    BCFuncDef child{};
    child.name_idx = bc_const_add_string(mod, "negateChild", 11);
    child.max_locals = child.param_count = child.max_stack = 1;
    child.flags = BC_FUNC_FLAG_EXPORTED;
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_I_NEG);
    bc_emit_op(mod, BC_RETURN);
    child.code_size = static_cast<uint32_t>(mod->code_size);
    ASSERT_EQ(bc_func_add(mod, &child), 0U);
    BCFuncDef parent{};
    parent.name_idx = bc_const_add_string(mod, "resumeParent", 12);
    parent.code_offset = static_cast<uint32_t>(mod->code_size);
    parent.max_locals = parent.param_count = parent.max_stack = 2;
    parent.flags = BC_FUNC_FLAG_EXPORTED;
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    const auto branch = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_JUMP_IF_FALSE, 0);
    uint32_t resumes[2]{};
    for (unsigned site = 0; site < 2; ++site) {
        if (site) bc_patch_u16(mod, branch + 1,
            static_cast<uint16_t>(mod->code_size - branch - 3));
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        bc_emit_op_u32(mod, BC_CALL_W, 0);
        bc_emit_u8_raw(mod, 1);
        resumes[site] = static_cast<uint32_t>(mod->code_size);
        bc_emit_op_u8(mod, BC_CONST_I8, site ? 20 : 10);
        bc_emit_op(mod, BC_I_ADD);
        bc_emit_op(mod, BC_RETURN);
    }
    parent.code_size = static_cast<uint32_t>(mod->code_size) - parent.code_offset;
    ASSERT_EQ(bc_func_add(mod, &parent), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(vj_runtime_feedback_get_or_create_function(manager, mod, 0), nullptr);
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    auto* frozen = vj_runtime_feedback_clone(profile);
    ASSERT_NE(frozen, nullptr);
    vj_runtime_feedback_manager_destroy(manager);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 1, frozen, &graph), VJ_MID_TIER_BUILD_OK);
    bool seen[2]{};
    for (size_t i = 0; i < vj_mid_tier_graph_node_count(graph); ++i) {
        const auto* node = vj_mid_tier_graph_node(graph, i);
        if (node->opcode != VJ_MID_TIER_CHECK_INT64 || !node->frame_state ||
            !node->frame_state->parent) continue;
        ASSERT_EQ(node->frame_state->bytecode_offset, 1U);
        for (unsigned site = 0; site < 2; ++site)
            seen[site] |= node->frame_state->parent->resume_bytecode_offset == resumes[site];
    }
    ASSERT_TRUE(seen[0] && seen[1]);
    vj_mid_tier_graph_destroy(graph);
    auto* function = vm->constant_caches[0].functions[1]->function;
    function->baseline_code = vj_baseline_compile(mod, &parent, nullptr);
    function->mid_tier_code = vj_mid_tier_compile(mod, 1, frozen, nullptr);
    vj_runtime_feedback_destroy_clone(frozen);
    ASSERT_NE(function->baseline_code, nullptr);
    ASSERT_NE(function->mid_tier_code, nullptr);
    for (bool condition : {true, false, true}) {
        VjValue arguments[] = {vj_value_int(2), vj_value_bool(condition)};
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "resumeParent", arguments, 2, &result), VJ_RESULT_OK);
        ASSERT_EQ(vj_as_int(result), condition ? 8 : 18);
        const auto deopts = function->mid_tier_deopt_count;
        arguments[0] = vj_value_double(2.5);
        ASSERT_EQ(vj_vm_call(vm, "resumeParent", arguments, 2, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_double(result));
        ASSERT_EQ(vj_as_double(result), condition ? 7.5 : 17.5);
        ASSERT_EQ(function->mid_tier_deopt_count, deopts + 1U);
        ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
        ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
        ASSERT_EQ(vm->active_baseline_frame, nullptr);
    }
    ASSERT_EQ(vm->constant_caches[0].functions[0]->function->baseline_child_execution_count, 0U);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_cfg_splice_preserves_return_and_merge_order) {
    check_cfg_splice_return_order(false);
}

TEST(mid_tier_cfg_splice_preserves_caller_loop_phis) {
    check_cfg_splice_return_order(true);
}

TEST(mid_tier_managed_region_recovers_exact_slots_after_relocation) {
    check_managed_inline_region(true);
}

TEST(mid_tier_managed_region_preserves_terminal_error_trace) {
    check_managed_inline_region(false, true);
}

TEST(mid_tier_managed_region_preserves_native_error_trace) {
    check_managed_inline_region(false, true, false, true);
}

TEST(mid_tier_managed_region_preserves_reentrant_error_trace) {
    check_managed_inline_region(false, true, false, false, true);
}

TEST(mid_tier_managed_region_preserves_array_write_error_trace) {
    check_managed_inline_region(false, true, false, false, false, true);
}

TEST(mid_tier_managed_region_ignores_unrelated_feedback_registration_order) {
    check_managed_inline_region(false, false, true);
}

static void check_typed_object_cache_allocation_failure(unsigned mode, bool string_failure = false,
                                                       unsigned buffer_failure = 0) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    auto* mod = bc_module_create("typed-object-allocation-failure");
    ASSERT_NE(mod, nullptr);
    const std::string second_name = string_failure ? std::string(5000, 's') : "second";
    const std::string descriptor_text = "test:AllocationThing:struct_2_id_731:first," + second_name;
    const char* descriptor = descriptor_text.c_str();
    const auto type = bc_const_add_string(mod, descriptor, std::strlen(descriptor));
    BCFuncDef fn{};
    fn.name_idx = bc_const_add_string(mod, "makeObject", 10);
    fn.max_stack = 1;
    fn.flags = BC_FUNC_FLAG_EXPORTED;
    bc_emit_op_u16(mod, BC_O_NEW, static_cast<uint16_t>(type));
    bc_emit_op(mod, BC_RETURN);
    fn.code_size = static_cast<uint32_t>(mod->code_size);
    ASSERT_EQ(bc_func_add(mod, &fn), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    vm->baseline_tier_enabled = mode >= 2;
    vm->mid_tier_enabled = false;
    auto* function = vm->constant_caches[0].functions[0]->function;
    if (mode >= 2) {
        function->baseline_code = vj_baseline_compile(mod, &fn, nullptr);
        ASSERT_NE(function->baseline_code, nullptr);
    }
    if (mode == 3) {
        auto* manager = vj_runtime_feedback_manager_create();
        ASSERT_NE(manager, nullptr);
        auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
        ASSERT_NE(profile, nullptr);
        function->mid_tier_code = vj_mid_tier_compile(mod, 0, profile, nullptr);
        ASSERT_NE(function->mid_tier_code, nullptr);
        vj_runtime_feedback_manager_destroy(manager);
    }
    auto create = [&]() -> VjObject* {
        if (mode == 0) return vj::vm::vj_vm_new_typed_object_impl(vm, mod, type);
        VjValue result = vj_value_null();
        const auto status = vj_vm_call(vm, "makeObject", nullptr, 0, &result);
        ASSERT_EQ(status, vj_vm_get_error(vm));
        return status == VJ_RESULT_OK && vj_is_object(result) ? vj_as_object(result) : nullptr;
    };
    if (buffer_failure) {
        VjObject* object = create();
        ASSERT_NE(object, nullptr);
        TestHeapFailure failure{0, 1, 3 * sizeof(VjValue)};
        {
            TestHeapFailureScope fail(failure);
            ASSERT_FALSE(vj::vm::vj_object_set_field_impl(
                object, 2, vj_value_int(3)));
        }
        ASSERT_EQ(failure.hits, 1U);
        ASSERT_TRUE(object->fields_inline);
        ASSERT_EQ(object->inline_field_count, 2U);
        ASSERT_EQ(object->field_count, 2U);
        vj_vm_destroy(vm);
        bc_module_destroy(mod);
        return;
    }
    TestHeapFailure failure = string_failure
        ? TestHeapFailure{0, 1, sizeof(VjString) + second_name.size() + 1}
        : TestHeapFailure{2, 2, sizeof(VjString*)};
    VjObject* object = nullptr;
    {
        TestHeapFailureScope fail(failure);
        object = create();
    }
    ASSERT_EQ(failure.hits, 1U);
    ASSERT_EQ(object, nullptr);
    ASSERT_EQ(vj_vm_get_error(vm), VJ_RESULT_OUT_OF_MEMORY);
    auto& cache = vm->constant_caches[0].object_types[type];
    if (!buffer_failure) {
        ASSERT_TRUE(!cache.initialized);
        ASSERT_EQ(cache.field_names, nullptr);
    } else {
        ASSERT_TRUE(cache.initialized);
        ASSERT_NE(cache.field_names, nullptr);
    }
    vj_vm_clear_error(vm);
    vj_vm_collect_garbage(vm);
    object = create();
    ASSERT_NE(object, nullptr);
    ASSERT_EQ(object->field_count, 2U);
    ASSERT_EQ(vj_vm_get_error(vm), VJ_RESULT_OK);
    ASSERT_NE(cache.field_names, nullptr);
    ASSERT_EQ(cache.field_names[0]->length, 5U);
    ASSERT_EQ(std::memcmp(cache.field_names[0]->chars, "first", 5), 0);
    ASSERT_EQ(cache.field_names[1]->length, second_name.size());
    ASSERT_EQ(std::memcmp(cache.field_names[1]->chars, second_name.data(), second_name.size()), 0);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(typed_object_cache_allocation_failure_reports_oom) {
    check_typed_object_cache_allocation_failure(0);
}
TEST(interpreter_typed_object_allocation_failure_reports_oom) {
    check_typed_object_cache_allocation_failure(1);
}
TEST(baseline_typed_object_allocation_failure_reports_oom) {
    check_typed_object_cache_allocation_failure(2);
}
TEST(optimizing_typed_object_allocation_failure_reports_oom) {
    check_typed_object_cache_allocation_failure(3);
}

TEST(typed_object_partial_name_cache_failure_reports_oom) {
    check_typed_object_cache_allocation_failure(0, true);
}
TEST(interpreter_typed_object_partial_name_failure_reports_oom) {
    check_typed_object_cache_allocation_failure(1, true);
}
TEST(baseline_typed_object_partial_name_failure_reports_oom) {
    check_typed_object_cache_allocation_failure(2, true);
}
TEST(optimizing_typed_object_partial_name_failure_reports_oom) {
    check_typed_object_cache_allocation_failure(3, true);
}

TEST(typed_object_growth_buffer_failure_preserves_inline_object) {
    for (unsigned mode = 0; mode != 4; ++mode)
        for (unsigned buffer = 1; buffer != 2; ++buffer)
            check_typed_object_cache_allocation_failure(mode, false, buffer);
}

static void check_sized_array_initial_values_and_gc(unsigned tier) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = tier != 0;
    vm->mid_tier_enabled = false;
    auto* mod = bc_module_create("sized-array-initial-values");
    ASSERT_NE(mod, nullptr);
    BCFuncDef fn{};
    fn.name_idx = bc_const_add_string(mod, "makeArray", 9);
    fn.max_locals = fn.param_count = fn.max_stack = 1;
    fn.flags = BC_FUNC_FLAG_EXPORTED;
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u16(mod, BC_A_NEW, 0);
    bc_emit_op(mod, BC_RETURN);
    fn.code_size = static_cast<uint32_t>(mod->code_size);
    ASSERT_EQ(bc_func_add(mod, &fn), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    auto* function = vm->constant_caches[0].functions[0]->function;
    if (tier != 0) {
        function->baseline_code = vj_baseline_compile(mod, &fn, nullptr);
        ASSERT_NE(function->baseline_code, nullptr);
    }
    if (tier == 2) {
        auto* manager = vj_runtime_feedback_manager_create();
        ASSERT_NE(manager, nullptr);
        auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
        ASSERT_NE(profile, nullptr);
        function->mid_tier_code = vj_mid_tier_compile(mod, 0, profile, nullptr);
        ASSERT_NE(function->mid_tier_code, nullptr);
        vj_runtime_feedback_manager_destroy(manager);
    }
    for (int64_t size : {0, 1, 17, 257}) {
        VjValue argument = vj_value_int(size);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "makeArray", &argument, 1, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_array(result));
        auto* array = vj_as_array(result);
        ASSERT_EQ(array->count, static_cast<size_t>(size));
        for (size_t i = 0; i < array->count; ++i)
            ASSERT_TRUE(vj_is_null(array->elements[i]));
        ASSERT_TRUE(vj_vm_define_global(vm, "arrayRoot", result));
        vj_vm_collect_garbage(vm);
        VjValue rooted = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(vm, "arrayRoot", &rooted));
        ASSERT_EQ(rooted.bits, result.bits);
        ASSERT_EQ(vj_as_array(rooted)->count, static_cast<size_t>(size));
        for (size_t i = 0; i < array->count; ++i)
            ASSERT_TRUE(vj_is_null(array->elements[i]));
    }
    // The shared compiled-entry counter includes optimizing executions.
    ASSERT_EQ(function->baseline_execution_count, tier != 0 ? 4U : 0U);
    ASSERT_EQ(function->mid_tier_execution_count, tier == 2 ? 4U : 0U);
    ASSERT_EQ(function->mid_tier_deopt_count, 0U);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(interpreter_sized_array_initial_values_survive_gc) {
    check_sized_array_initial_values_and_gc(0);
}
TEST(baseline_sized_array_initial_values_survive_gc) {
    check_sized_array_initial_values_and_gc(1);
}
TEST(optimizing_sized_array_initial_values_survive_gc) {
    check_sized_array_initial_values_and_gc(2);
}

static void check_inline_generic_operator_trace(BCOpcode opcode, bool inspect_cleanup = false) {
    const bool field_access = opcode == BC_O_GET || opcode == BC_O_SET;
    const bool global_store = opcode == BC_STORE_GLOBAL || opcode == BC_STORE_GLOBAL_W;
    const bool object_creation = opcode == BC_O_NEW;
    const std::string stored_name = "operatorStored" + std::string(5000, 's');
    const bool global_access = opcode == BC_LOAD_GLOBAL || opcode == BC_LOAD_GLOBAL_W;
    const bool constant_access = opcode == BC_CONST || opcode == BC_CONST_W || opcode == BC_S_NEW;
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    auto* mod = bc_module_create("inline-generic-operator");
    ASSERT_NE(mod, nullptr);
    auto name = [&](const char* text) {
        return static_cast<uint16_t>(bc_const_add_string(mod, text, std::strlen(text)));
    };
    const auto effects = name("operatorEffects");
    BCFuncDef child{};
    child.name_idx = name("operatorChild");
    child.max_locals = child.param_count = 2;
    child.max_stack = 2;
    child.flags = BC_FUNC_FLAG_EXPORTED;
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, effects);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op_u16(mod, BC_STORE_GLOBAL, effects);
    if (global_store) {
        bc_emit_op(mod, BC_LOAD_LOCAL_1);
        const auto target = name(stored_name.c_str());
        if (opcode == BC_STORE_GLOBAL_W) bc_emit_op_u32(mod, opcode, target);
        else bc_emit_op_u16(mod, opcode, target);
        bc_emit_op(mod, BC_LOAD_LOCAL_1);
    } else if (opcode == BC_O_NEW) {
        bc_emit_op_u16(mod, opcode, name("test:InlineThing:struct_2_id_731:first,second"));
    } else if (constant_access) {
        // Construct malformed bytecode before loading; never mutate published code.
        const uint32_t index = opcode == BC_S_NEW ? bc_const_add_int(mod, 7) : 65000U;
        if (opcode == BC_CONST_W) bc_emit_op_u32(mod, opcode, index);
        else bc_emit_op_u16(mod, opcode, static_cast<uint16_t>(index));
    } else if (global_access) {
        const auto target = name("operatorLateBinding");
        if (opcode == BC_LOAD_GLOBAL_W) bc_emit_op_u32(mod, opcode, target);
        else bc_emit_op_u16(mod, opcode, target);
    } else {
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        if (opcode != BC_O_GET && opcode != BC_A_NEW) bc_emit_op(mod, BC_LOAD_LOCAL_1);
    }
    if (opcode == BC_A_NEW) {
        bc_emit_op_u16(mod, opcode, 0);
    } else if (field_access) {
        bc_emit_op_u16(mod, opcode, 0);
        if (opcode == BC_O_SET) bc_emit_op(mod, BC_LOAD_LOCAL_1);
    } else if (!global_access && !global_store && !constant_access && opcode != BC_O_NEW) {
        bc_emit_op(mod, opcode);
    }
    bc_emit_op(mod, BC_RETURN);
    child.code_size = static_cast<uint32_t>(mod->code_size);
    ASSERT_EQ(bc_func_add(mod, &child), 0U);
    BCFuncDef parent = child;
    parent.name_idx = name("operatorParent");
    parent.code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 2);
    bc_emit_op(mod, BC_RETURN);
    parent.code_size = static_cast<uint32_t>(mod->code_size) - parent.code_offset;
    ASSERT_EQ(bc_func_add(mod, &parent), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    ASSERT_TRUE(vj_vm_define_global(vm, "operatorEffects", vj_value_int(0)));
    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    ASSERT_NE(vj_runtime_feedback_get_or_create_function(manager, mod, 0), nullptr);
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    auto* frozen = vj_runtime_feedback_clone(profile);
    ASSERT_NE(frozen, nullptr);
    auto* child_function = vm->constant_caches[0].functions[0]->function;
    auto* parent_function = vm->constant_caches[0].functions[1]->function;
    child_function->baseline_code = vj_baseline_compile(mod, &child, nullptr);
    parent_function->baseline_code = vj_baseline_compile(mod, &parent, nullptr);
    parent_function->mid_tier_code = vj_mid_tier_compile(mod, 1, frozen, nullptr);
    if (opcode == BC_CONST || opcode == BC_CONST_W)
        ASSERT_EQ(child_function->baseline_code, nullptr);
    else
        ASSERT_NE(child_function->baseline_code, nullptr);
    ASSERT_NE(parent_function->baseline_code, nullptr);
    ASSERT_NE(parent_function->mid_tier_code, nullptr);
    vj_runtime_feedback_destroy_clone(frozen);
    vj_runtime_feedback_manager_destroy(manager);
    VjObject* object = nullptr;
    VjArray* appended = nullptr;
    if (opcode == BC_A_PUSH) {
        appended = vj_array_new(1);
        ASSERT_NE(appended, nullptr);
        ASSERT_TRUE(vj_vm_define_global(vm, "appendRoot", vj_value_array(appended)));
    }
    if (field_access) {
        object = vj_object_new(0, 1);
        ASSERT_NE(object, nullptr);
        object->fields[0] = vj_value_int(7);
        ASSERT_TRUE(vj_vm_define_global(vm, "operatorRoot", vj_value_object(object)));
    }
    FILE* trace_output = std::tmpfile();
    ASSERT_NE(trace_output, nullptr);
    vm->config.error_output = trace_output;
    VjBaselineFrame direct_frame{};
    if (inspect_cleanup) {
        const size_t slots = vj_mid_tier_slot_count(parent_function->mid_tier_code);
        for (size_t i = 0; i <= slots; ++i) ASSERT_TRUE(vj_vm_push(vm, vj_value_null()));
        direct_frame.module = mod;
        direct_frame.vm = vm;
        direct_frame.closure = vm->constant_caches[0].functions[1];
        direct_frame.slots = vm->stack.value_stack.values + 1;
        direct_frame.local_count = 2;
        direct_frame.slot_capacity = slots;
    }
    for (unsigned invocation = 0; invocation < 3; ++invocation) {
        const bool fails = constant_access ||
                           (!object_creation &&
                            ((global_access || global_store) ? invocation == 0 : invocation == 1));
        if (global_access && invocation == 1)
            ASSERT_TRUE(vj_vm_define_global(vm, "operatorLateBinding", vj_value_int(7)));
        if (global_access && invocation == 2)
            ASSERT_TRUE(vj_vm_set_global(vm, "operatorLateBinding", vj_value_int(9)));
        VjValue args[] = {invocation == 1 ? vj_value_null()
                          : appended ? vj_value_array(appended)
                          : field_access ? vj_value_object(object) : vj_value_int(2),
                          vj_value_int((field_access || global_store) && invocation == 2 ? 5 : 3)};
        VjValue result = vj_value_null();
        auto invoke = [&]() {
            if (!inspect_cleanup) return vj_vm_call(vm, "operatorParent", args, 2, &result);
            direct_frame.slots[0] = args[0];
            direct_frame.slots[1] = args[1];
            direct_frame.stack_top = 2;
            direct_frame.result = &result;
            direct_frame.call_error = false;
            vm->stack.value_stack.top = direct_frame.slots + 2;
            vm->active_baseline_frame = &direct_frame;
            const bool completed = vj_mid_tier_execute(parent_function->mid_tier_code, &direct_frame);
            vm->active_baseline_frame = nullptr;
            ASSERT_EQ(completed, !fails);
            ASSERT_EQ(direct_frame.call_error, fails);
            ASSERT_EQ(direct_frame.diagnostic_state, nullptr);
            ASSERT_EQ(direct_frame.deopt_state, nullptr);
            // A zero count makes the old spill address inactive; the GC does
            // not dereference it. Pointer zeroing is not the root ABI contract.
            ASSERT_EQ(direct_frame.jit_root_count, 0U);
            ASSERT_EQ(direct_frame.jit_roots_authoritative, 0U);
            ASSERT_EQ(direct_frame.entry_arguments, nullptr);
            return vj_vm_get_error(vm);
        };
        TestHeapFailure failure{0, 1, 2 * sizeof(VjValue)};
        if (global_store) failure = TestHeapFailure{0, 1, sizeof(VjString) + stored_name.size() + 1};
        VjResult status;
        if (global_store && fails) {
            TestHeapFailureScope fail(failure);
            status = invoke();
            ASSERT_EQ(failure.hits, 1U);
        } else {
            status = invoke();
        }
        ASSERT_EQ(status,
                  fails ? (constant_access ? VJ_RESULT_RUNTIME_ERROR
                          : global_store ? VJ_RESULT_OUT_OF_MEMORY
                          : global_access ? VJ_RESULT_UNDEFINED_VAR : VJ_RESULT_TYPE_ERROR)
                        : VJ_RESULT_OK);
        if (!fails && opcode == BC_O_NEW) {
            ASSERT_TRUE(vj_is_object(result));
            auto* created = vj_as_object(result);
            ASSERT_EQ(created->type_id, 731U);
            ASSERT_EQ(created->field_count, 2U);
            ASSERT_TRUE(created->fields_inline);
            ASSERT_EQ(created->inline_field_count, 2U);
            ASSERT_TRUE(vj_is_null(created->fields[0]));
            ASSERT_TRUE(vj_is_null(created->fields[1]));
        } else if (!fails && opcode == BC_A_PUSH) {
            ASSERT_EQ(result.bits, vj_value_array(appended).bits);
        } else if (!fails && opcode == BC_A_NEW) {
            ASSERT_TRUE(vj_is_array(result));
            ASSERT_EQ(vj_as_array(result)->count, 2U);
            ASSERT_TRUE(vj_is_null(vj_as_array(result)->elements[0]));
            ASSERT_TRUE(vj_is_null(vj_as_array(result)->elements[1]));
        } else if (!fails) {
            const auto expected = global_access ? vj_value_int(invocation == 1 ? 7 : 9)
                : opcode == BC_O_GET ? vj_value_int(7)
                : opcode == BC_O_SET || global_store ? args[1]
                : opcode == BC_I_ADD ? vj_value_int(5) : vj_value_bool(true);
            ASSERT_EQ(result.bits, expected.bits);
        }
        if (field_access)
            ASSERT_EQ(vj_as_int(object->fields[0]), opcode == BC_O_GET ? 7
                      : invocation == 2 ? 5 : 3);
        if (global_store) {
            VjValue stored = vj_value_null();
            ASSERT_TRUE(vj_vm_get_global(vm, stored_name.c_str(), &stored));
            ASSERT_EQ(stored.bits, fails ? vj_value_null().bits : args[1].bits);
        }
        if (appended) {
            ASSERT_EQ(appended->count, invocation == 2 ? 2U : 1U);
            for (size_t i = 0; i < appended->count; ++i)
                ASSERT_EQ(vj_as_int(appended->elements[i]), 3);
        }
        VjValue count = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(vm, "operatorEffects", &count));
        ASSERT_EQ(vj_as_int(count), static_cast<int64_t>(invocation + 1));
        vj_vm_clear_error(vm);
    }
    // The execution counter records successful compiled returns, not attempts.
    ASSERT_EQ(parent_function->mid_tier_execution_count,
              constant_access || inspect_cleanup ? 0U : object_creation ? 3U : 2U);
    ASSERT_EQ(parent_function->mid_tier_deopt_count, 0U);
    ASSERT_EQ(child_function->baseline_child_execution_count, 0U);
    if (!object_creation) {
        ASSERT_EQ(std::fflush(trace_output), 0);
        ASSERT_EQ(std::fseek(trace_output, 0, SEEK_SET), 0);
        char trace[1024] = {};
        std::fread(trace, 1, sizeof(trace) - 1, trace_output);
        std::printf("%s", trace);
        const char* child_name = std::strstr(trace, "[0] operatorChild");
        const char* parent_name = std::strstr(trace, "[1] operatorParent");
        ASSERT_NE(child_name, nullptr);
        ASSERT_NE(parent_name, nullptr);
        ASSERT_TRUE(child_name < parent_name);
    }
    vm->config.error_output = stderr;
    std::fclose(trace_output);
    ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
    ASSERT_EQ(vm->active_baseline_frame, nullptr);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_inline_tagged_add_preserves_error_trace) {
    check_inline_generic_operator_trace(BC_I_ADD);
}

TEST(mid_tier_inline_array_new_preserves_error_trace) {
    check_inline_generic_operator_trace(BC_A_NEW);
}

TEST(mid_tier_inline_array_push_preserves_error_trace) {
    check_inline_generic_operator_trace(BC_A_PUSH);
}

TEST(mid_tier_inline_object_new_preserves_inline_storage) {
    check_inline_generic_operator_trace(BC_O_NEW);
}

TEST(mid_tier_inline_global_store_preserves_oom_trace) {
    check_inline_generic_operator_trace(BC_STORE_GLOBAL);
}

TEST(mid_tier_inline_wide_global_store_preserves_oom_trace) {
    check_inline_generic_operator_trace(BC_STORE_GLOBAL_W);
}

TEST(mid_tier_inline_terminal_helpers_clear_frame_state) {
    for (const auto opcode : {BC_I_ADD, BC_CMP_LT, BC_O_GET, BC_O_SET,
                             BC_LOAD_GLOBAL, BC_LOAD_GLOBAL_W, BC_CONST,
                             BC_CONST_W, BC_S_NEW, BC_A_NEW, BC_A_PUSH,
                             BC_O_NEW, BC_STORE_GLOBAL, BC_STORE_GLOBAL_W})
        check_inline_generic_operator_trace(opcode, true);
}

TEST(mid_tier_inline_generic_compare_preserves_error_trace) {
    check_inline_generic_operator_trace(BC_CMP_LT);
}

TEST(mid_tier_inline_generic_field_load_preserves_error_trace) {
    check_inline_generic_operator_trace(BC_O_GET);
}

TEST(mid_tier_inline_generic_field_store_preserves_error_trace) {
    check_inline_generic_operator_trace(BC_O_SET);
}

TEST(mid_tier_inline_global_load_preserves_error_trace) {
    check_inline_generic_operator_trace(BC_LOAD_GLOBAL);
}

TEST(mid_tier_inline_wide_global_load_preserves_error_trace) {
    check_inline_generic_operator_trace(BC_LOAD_GLOBAL_W);
}

TEST(mid_tier_inline_constant_bounds_preserves_error_trace) {
    check_inline_generic_operator_trace(BC_CONST);
}

TEST(mid_tier_inline_wide_constant_bounds_preserves_error_trace) {
    check_inline_generic_operator_trace(BC_CONST_W);
}

TEST(mid_tier_inline_string_constant_type_preserves_error_trace) {
    check_inline_generic_operator_trace(BC_S_NEW);
}

static void check_direct_call_parameters_before_effects(bool compiled, bool dynamic_cleanup = false,
                                                       bool exception_transfer = false,
                                                       bool sparse_roots = false) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = compiled;
    vm->mid_tier_enabled = false;
    auto* mod = bc_module_create("inline-call-contract");
    ASSERT_NE(mod, nullptr);
    const auto counter = static_cast<uint16_t>(bc_const_add_string(mod, "effects", 7));
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, counter);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op_u16(mod, BC_STORE_GLOBAL, counter);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_RETURN);
    BCCallParameterConstraint constraint{1, VJ_TYPE_INT};
    BCFuncDef child{};
    child.name_idx = bc_const_add_string(mod, "checkedChild", 12);
    child.code_size = static_cast<uint32_t>(mod->code_size);
    child.max_stack = 2;
    child.max_locals = 1;
    child.param_count = 1;
    child.has_call_contract = true;
    child.constraint_count = 1;
    child.parameter_constraints = &constraint;
    ASSERT_EQ(bc_func_add(mod, &child), 0U);
    BCFuncDef parent{};
    parent.name_idx = bc_const_add_string(mod, "checkedParent", 13);
    parent.code_offset = static_cast<uint32_t>(mod->code_size);
    parent.max_locals = sparse_roots ? 8 : 1;
    parent.param_count = 1;
    parent.max_stack = dynamic_cleanup ? 2 : 1;
    parent.flags = BC_FUNC_FLAG_EXPORTED;
    if (dynamic_cleanup) bc_emit_op_u16(mod, BC_LOAD_GLOBAL, child.name_idx);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const auto call_offset = static_cast<uint32_t>(mod->code_size);
    if (dynamic_cleanup) {
        bc_emit_op_u8(mod, BC_CALL, 1);
    } else {
        bc_emit_op_u32(mod, BC_CALL_W, 0);
        bc_emit_u8_raw(mod, 1);
    }
    bc_emit_op(mod, BC_RETURN);
    parent.code_size = static_cast<uint32_t>(mod->code_size) - parent.code_offset;
    ASSERT_EQ(bc_func_add(mod, &parent), 1U);
    if (exception_transfer) {
        BCFuncDef owner{};
        owner.name_idx = bc_const_add_string(mod, "handlerOwner", 12);
        owner.code_offset = static_cast<uint32_t>(mod->code_size);
        owner.max_locals = 1;
        owner.param_count = 1;
        owner.max_stack = 2;
        owner.flags = BC_FUNC_FLAG_EXPORTED;
        const auto caught = static_cast<uint16_t>(bc_const_add_string(mod, "caught", 6));
        const auto finalized = static_cast<uint16_t>(bc_const_add_string(mod, "finalized", 9));
        const auto try_pc = static_cast<uint32_t>(mod->code_size);
        bc_emit_op_u16(mod, BC_TRY, 0);
        bc_emit_u16_raw(mod, 0);
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        bc_emit_op_u32(mod, BC_CALL_W, 1);
        bc_emit_u8_raw(mod, 1);
        bc_emit_op(mod, BC_POP);
        bc_emit_op(mod, BC_TRY_END);
        const auto catch_pc = static_cast<uint32_t>(mod->code_size);
        bc_emit_op(mod, BC_CATCH);
        bc_emit_op(mod, BC_POP);
        bc_emit_op_u16(mod, BC_LOAD_GLOBAL, caught);
        bc_emit_op_u8(mod, BC_CONST_I8, 1);
        bc_emit_op(mod, BC_I_ADD);
        bc_emit_op_u16(mod, BC_STORE_GLOBAL, caught);
        bc_emit_op(mod, BC_TRY_END);
        const auto finally_pc = static_cast<uint32_t>(mod->code_size);
        bc_emit_op(mod, BC_FINALLY);
        bc_emit_op_u16(mod, BC_LOAD_GLOBAL, finalized);
        bc_emit_op_u8(mod, BC_CONST_I8, 1);
        bc_emit_op(mod, BC_I_ADD);
        bc_emit_op_u16(mod, BC_STORE_GLOBAL, finalized);
        bc_emit_op(mod, BC_FINALLY_END);
        bc_emit_op_u8(mod, BC_CONST_I8, 42);
        bc_emit_op(mod, BC_RETURN);
        bc_patch_u16(mod, try_pc + 1, catch_pc - (try_pc + 3));
        bc_patch_u16(mod, try_pc + 3, finally_pc - (try_pc + 3));
        owner.code_size = static_cast<uint32_t>(mod->code_size) - owner.code_offset;
        ASSERT_EQ(bc_func_add(mod, &owner), 2U);
    }
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    ASSERT_TRUE(vj_vm_define_global(vm, "effects", vj_value_int(0)));
    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(vj_runtime_feedback_get_or_create_function(manager, mod, 0), nullptr);
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    auto* target = vj::vm::vj_vm_get_module_function_impl(vm, mod, 1)->function;
    if (dynamic_cleanup) {
        auto* closure = vj::vm::vj_vm_get_module_function_impl(vm, mod, 0);
        ASSERT_NE(closure, nullptr);
        const auto callee = vj_value_closure(closure);
        ASSERT_TRUE(vj_vm_define_global(vm, "checkedChild", callee));
        const auto argument = vj_value_int(42);
        vj_runtime_feedback_record_call(profile, call_offset, 1, &argument,
            vj_runtime_feedback_observe_call_target(callee));
    }
    if (compiled) {
        target->baseline_code = vj_baseline_compile(mod, &parent, nullptr);
        target->mid_tier_code = vj_mid_tier_compile(mod, 1, profile, nullptr);
        ASSERT_NE(target->mid_tier_code, nullptr);
    }
    VjValue argument = vj_value_bool(true);
    VjValue result = vj_value_null();
    if (dynamic_cleanup) {
        vj_runtime_feedback_manager_destroy(manager);
        if (exception_transfer) {
            ASSERT_TRUE(vj_vm_define_global(vm, "caught", vj_value_int(0)));
            ASSERT_TRUE(vj_vm_define_global(vm, "finalized", vj_value_int(0)));
            for (unsigned invocation = 0; invocation < 3; ++invocation) {
                argument = invocation == 1 ? vj_value_bool(true) : vj_value_int(42);
                ASSERT_EQ(vj_vm_call(vm, "handlerOwner", &argument, 1, &result), VJ_RESULT_OK);
                ASSERT_EQ(vj_as_int(result), 42);
                VjValue observed = vj_value_null();
                ASSERT_TRUE(vj_vm_get_global(vm, "effects", &observed));
                ASSERT_EQ(vj_as_int(observed), invocation == 2 ? 2 : 1);
                ASSERT_TRUE(vj_vm_get_global(vm, "caught", &observed));
                ASSERT_EQ(vj_as_int(observed), invocation == 0 ? 0 : 1);
                ASSERT_TRUE(vj_vm_get_global(vm, "finalized", &observed));
                ASSERT_EQ(vj_as_int(observed), invocation + 1);
                ASSERT_FALSE(vj_vm_has_exception(vm));
                ASSERT_EQ(vj_vm_get_error(vm), VJ_RESULT_OK);
                ASSERT_EQ(vm->exception_stack, nullptr);
                ASSERT_EQ(vm->active_baseline_frame, nullptr);
                ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
                ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
            }
            ASSERT_EQ(target->mid_tier_deopt_count, 1U);
            ASSERT_EQ(vj::vm::vj_vm_get_module_function_impl(vm, mod, 0)->function->baseline_child_execution_count, 0U);
            vj_vm_destroy(vm);
            bc_module_destroy(mod);
            return;
        }
        const auto slots = vj_mid_tier_slot_count(target->mid_tier_code);
        for (size_t index = 0; index <= slots; ++index)
            ASSERT_TRUE(vj_vm_push(vm, vj_value_null()));
        VjBaselineFrame frame{};
        frame.vm = vm;
        frame.module = mod;
        frame.closure = vj::vm::vj_vm_get_module_function_impl(vm, mod, 1);
        frame.slots = vm->stack.value_stack.values + 1;
        frame.local_count = parent.max_locals;
        frame.slot_capacity = slots;
        frame.result = &result;
        for (unsigned invocation = 0; invocation < 3; ++invocation) {
            const bool invalid = invocation == 1;
            vj_vm_clear_error(vm);
            frame.call_error = false; // The entry owner initializes each invocation.
            frame.slots[0] = invalid ? vj_value_bool(true) : vj_value_int(42);
            frame.stack_top = parent.max_locals;
            vm->stack.value_stack.top = frame.slots + parent.max_locals;
            vm->active_baseline_frame = &frame;
            const bool completed = vj_mid_tier_execute(target->mid_tier_code, &frame);
            vm->active_baseline_frame = nullptr;
            ASSERT_EQ(completed, !invalid);
            ASSERT_EQ(frame.call_error, invalid);
            ASSERT_EQ(frame.diagnostic_state, nullptr);
            ASSERT_EQ(frame.deopt_state, nullptr);
            ASSERT_EQ(frame.entry_arguments, nullptr);
            ASSERT_EQ(frame.jit_root_count, 0U);
            ASSERT_EQ(frame.jit_roots_authoritative, 0U);
            if (!invalid) ASSERT_EQ(vj_as_int(result), 42);
            VjValue effects = vj_value_null();
            ASSERT_TRUE(vj_vm_get_global(vm, "effects", &effects));
            ASSERT_EQ(vj_as_int(effects), invocation == 2 ? 2 : 1);
        }
        ASSERT_EQ(vj::vm::vj_vm_get_module_function_impl(vm, mod, 0)->function->baseline_child_execution_count, 0U);
        vj_vm_destroy(vm);
        bc_module_destroy(mod);
        return;
    }
    ASSERT_EQ(vj_vm_call(vm, "checkedParent", &argument, 1, &result), VJ_RESULT_UNCAUGHT_EXCEPTION);
    ASSERT_NE(vj_vm_get_exception(vm), nullptr);
    ASSERT_EQ(vj_vm_get_exception(vm)->type, VJ_EXCEPTION_TYPE_ERROR);
    VjValue effects = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "effects", &effects));
    ASSERT_EQ(vj_as_int(effects), 0);
    ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
    vj_vm_clear_exception(vm);
    vj_vm_clear_error(vm);
    argument = vj_value_int(42);
    ASSERT_EQ(vj_vm_call(vm, "checkedParent", &argument, 1, &result), VJ_RESULT_OK);
    ASSERT_EQ(vj_as_int(result), 42);
    ASSERT_TRUE(vj_vm_get_global(vm, "effects", &effects));
    ASSERT_EQ(vj_as_int(effects), 1);
    ASSERT_EQ(target->mid_tier_execution_count, compiled ? 1U : 0U);
    ASSERT_EQ(vj::vm::vj_vm_get_module_function_impl(vm, mod, 0)->function->baseline_child_execution_count, 0U);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_inline_call_checks_parameters_before_effects) {
    check_direct_call_parameters_before_effects(true);
}

TEST(mid_tier_dynamic_parameter_check_cleans_terminal_frame) {
    check_direct_call_parameters_before_effects(true, true);
}

TEST(mid_tier_sparse_root_prefix_preserves_dynamic_arguments) {
    check_direct_call_parameters_before_effects(true, true, false, true);
}

TEST(mid_tier_dynamic_parameter_check_transfers_to_catch_finally) {
    check_direct_call_parameters_before_effects(true, true, true);
}

TEST(interpreter_direct_call_checks_parameters_before_effects) {
    check_direct_call_parameters_before_effects(false);
}
