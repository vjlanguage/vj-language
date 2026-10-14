#include "vj/workflow.hpp"
#include "vj/workflow_durable_runtime.hpp"
#include "vj/workflow_runtime.hpp"
#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

struct Host {
    mutable std::mutex mutex;
    std::vector<VjWorkflowOperationId> registered_waits;
    std::vector<VjWorkflowOperationId> registered_timeouts;
    std::vector<VjWorkflowOperationId> cancelled_timeouts;
    std::vector<std::string> executed_tasks;
    std::string selected_choice_binding;
    size_t choice_evaluations = 0;
    std::vector<uint32_t> cancelled_race_children;
};

VjWorkflowOperationSpec operation(VjWorkflowOperationId id, VjWorkflowOperationKind kind,
                                  const char* binding) {
    return VjWorkflowOperationSpec{id, kind, VjWorkflowSourceLocation{1, 1, 1, 1}, binding,
                                   std::strlen(binding), 0};
}

bool register_wait(void* raw_context, const VjWorkflowOperationSpec* operation_spec,
                   const VjWorkflowExecutionContext* /*unused*/) {
    auto* host = static_cast<Host*>(raw_context);
    std::lock_guard<std::mutex> lock(host->mutex);
    host->registered_waits.push_back(operation_spec->id);
    return true;
}

bool register_timeout(void* raw_context, const VjWorkflowOperationSpec* operation_spec,
                      const VjWorkflowExecutionContext* /*unused*/) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation_spec == nullptr) return false;
    std::lock_guard<std::mutex> lock(host->mutex);
    host->registered_timeouts.push_back(operation_spec->id);
    return true;
}

void cancel_timeout(void* raw_context, VjWorkflowOperationId operation_id) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr) return;
    std::lock_guard<std::mutex> lock(host->mutex);
    host->cancelled_timeouts.push_back(operation_id);
}

bool execute_task(void* raw_context, const VjWorkflowOperationSpec* operation_spec,
                  const VjWorkflowExecutionContext* /*unused*/) {
    auto* host = static_cast<Host*>(raw_context);
    std::lock_guard<std::mutex> lock(host->mutex);
    host->executed_tasks.emplace_back(operation_spec->binding, operation_spec->binding_length);
    return true;
}

bool evaluate_choice_arm(void* raw_context, const VjWorkflowOperationSpec* /*operation_spec*/,
                         const VjWorkflowChoiceArm* arm,
                         const VjWorkflowExecutionContext* /*execution_context*/, bool* result) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || arm == nullptr || result == nullptr) {
        return false;
    }
    std::lock_guard<std::mutex> lock(host->mutex);
    ++host->choice_evaluations;
    if (arm->condition_operation_id != 0) {
        *result = true;
        return true;
    }
    if (arm->binding == nullptr) return false;
    *result = host->selected_choice_binding ==
              std::string(arm->binding, arm->binding_length);
    return true;
}

bool evaluate_condition(void* /*raw_context*/, const VjWorkflowOperationSpec* operation_spec,
                        const VjWorkflowExecutionContext* /*execution_context*/, bool* result) {
    if (operation_spec == nullptr || result == nullptr ||
        operation_spec->kind != VJ_WORKFLOW_OPERATION_EVALUATE) return false;
    *result = true;
    return true;
}

bool execute_evaluate(void* /*raw_context*/, const VjWorkflowOperationSpec* operation_spec,
                      const VjWorkflowExecutionContext* /*execution_context*/,
                      VjWorkflowArgumentSpec* out_result) {
    if (operation_spec == nullptr || out_result == nullptr ||
        operation_spec->kind != VJ_WORKFLOW_OPERATION_EVALUATE) return false;
    *out_result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_BOOLEAN, 0, 0.0, true};
    return true;
}

bool request_race_child_cancel(void* raw_context,
                               const VjWorkflowOperationSpec* /*operation_spec*/,
                               uint32_t child_index,
                               const VjWorkflowExecutionContext* /*execution_context*/) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr) return false;
    std::lock_guard<std::mutex> lock(host->mutex);
    host->cancelled_race_children.push_back(child_index);
    return true;
}

bool enumerate_map(void* /*raw_context*/, const VjWorkflowOperationSpec* operation_spec,
                   uint64_t* item_count) {
    return operation_spec != nullptr && item_count != nullptr &&
           operation_spec->kind == VJ_WORKFLOW_OPERATION_MAP &&
           operation_spec->binding_length == 5 &&
           std::memcmp(operation_spec->binding, "items", 5) == 0 &&
           ((*item_count = 3), true);
}

bool enumerate_retry_for_each(void* /*raw_context*/,
                              const VjWorkflowOperationSpec* operation_spec,
                              uint64_t* item_count) {
    return operation_spec != nullptr && item_count != nullptr &&
           operation_spec->kind == VJ_WORKFLOW_OPERATION_FOR_EACH &&
           ((*item_count = 2), true);
}

bool execute_map_task(void* /*raw_context*/, const VjWorkflowOperationSpec* operation_spec,
                      const VjWorkflowExecutionContext* execution_context,
                      VjWorkflowArgumentSpec* out_result) {
    return operation_spec != nullptr && execution_context != nullptr &&
           execution_context->has_iteration && out_result != nullptr &&
           operation_spec->kind == VJ_WORKFLOW_OPERATION_TASK &&
           ((*out_result = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_INTEGER,
                static_cast<int64_t>(execution_context->iteration_index + 10)}), true);
}

struct BlockingMapHost {
    std::mutex mutex;
    std::condition_variable condition;
    bool started = false;
    bool release = false;
};

bool execute_blocking_map_task(void* raw_context, const VjWorkflowOperationSpec* operation_spec,
                               const VjWorkflowExecutionContext* execution_context,
                               VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<BlockingMapHost*>(raw_context);
    if (host == nullptr || operation_spec == nullptr || execution_context == nullptr ||
        out_result == nullptr || !execution_context->has_iteration) return false;
    if (execution_context->iteration_index == 0) {
        std::unique_lock<std::mutex> lock(host->mutex);
        host->started = true;
        host->condition.notify_all();
        host->condition.wait(lock, [host]() { return host->release; });
    }
    *out_result = VjWorkflowArgumentSpec{
        VJ_WORKFLOW_ARGUMENT_INTEGER,
        static_cast<int64_t>(execution_context->iteration_index + 100)};
    return operation_spec->kind == VJ_WORKFLOW_OPERATION_TASK;
}

bool register_blocking_wait(void* /*raw_context*/, const VjWorkflowOperationSpec* operation_spec,
                            const VjWorkflowExecutionContext* /*unused*/) {
    return operation_spec != nullptr;
}

VjWorkflowRuntimeCallbacks callbacks_for(Host* host) {
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.execute_task = execute_task;
    callbacks.execute_task_with_result = execute_evaluate;
    callbacks.evaluate_condition = evaluate_condition;
    callbacks.evaluate_choice_arm = evaluate_choice_arm;
    callbacks.request_race_child_cancel = request_race_child_cancel;
    callbacks.request_join_child_cancel = request_race_child_cancel;
    callbacks.register_wait = register_wait;
    callbacks.register_timeout = register_timeout;
    callbacks.cancel_timeout = cancel_timeout;
    callbacks.context = host;
    return callbacks;
}

void test_race_snapshot() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId id = 1; id <= 3; ++id) {
        assert(vj_workflow_ir_add_block(workflow, id) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec race{41, VJ_WORKFLOW_OPERATION_RACE,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0,
        VJ_WORKFLOW_RACE_MODE_FIRST_SUCCESS};
    const VjWorkflowOperationSpec first = operation(42, VJ_WORKFLOW_OPERATION_TASK, "first");
    const VjWorkflowOperationSpec second = operation(43, VJ_WORKFLOW_OPERATION_TASK, "second");
    const VjWorkflowOperationSpec wait = operation(44, VJ_WORKFLOW_OPERATION_WAIT, "approval");
    const VjWorkflowOperationSpec wait_again =
        operation(45, VJ_WORKFLOW_OPERATION_WAIT, "approval-again");
    assert(vj_workflow_ir_add_operation(workflow, &race) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &first) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &second) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &wait) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &wait_again) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, race.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, wait_again.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, first.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, second.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, race.id, VJ_WORKFLOW_CHILD_BRANCH, 2) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, race.id, VJ_WORKFLOW_CHILD_BRANCH, 3) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Host original_host;
    VjWorkflowRuntimeCallbacks original_callbacks = callbacks_for(&original_host);
    VjWorkflowRuntime* original = vj_workflow_runtime_create(workflow, &original_callbacks);
    assert(original != nullptr);
    assert(vj_workflow_runtime_run(original) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_runtime_pending_suspension(original, &pending));
    uint32_t selected_child = UINT32_MAX;
    assert(vj_workflow_runtime_selected_race(original, race.id, &selected_child));
    assert(original_host.cancelled_race_children.size() == 1);
    VjWorkflowRaceSnapshot* snapshot =
        vj_workflow_runtime_snapshot_race_suspension(original);
    assert(snapshot != nullptr);
    const size_t size = vj_workflow_race_snapshot_serialized_size(snapshot);
    assert(size > 0);
    assert(vj_workflow_race_snapshot_version_supported(
        VjWorkflowRaceSnapshotVersion::LegacyV2));
    assert(vj_workflow_race_snapshot_version_supported(
        VjWorkflowRaceSnapshotVersion::Current));
    assert(!vj_workflow_race_snapshot_version_supported(
        static_cast<VjWorkflowRaceSnapshotVersion>(1)));
    assert(!vj_workflow_race_snapshot_version_supported(
        static_cast<VjWorkflowRaceSnapshotVersion>(9)));
    std::vector<uint8_t> bytes(size);
    assert(vj_workflow_race_snapshot_serialize(snapshot, bytes.data(), bytes.size()));
    // ABI v2 has no scope metadata sections; verify snapshots without that state remain readable.
    assert(size >= 13 * sizeof(uint64_t));
    uint64_t frame_count = 0;
    uint64_t pending_count = 0;
    std::memcpy(&frame_count, bytes.data() + sizeof(uint64_t), sizeof(frame_count));
    std::memcpy(&pending_count, bytes.data() + 2 * sizeof(uint64_t), sizeof(pending_count));
    assert(frame_count > 0 && pending_count > 0);
    const size_t header_extension = 7 * sizeof(uint64_t);
    const size_t pending_extension = 3 * sizeof(uint64_t);
    assert(size >= header_extension + pending_count * pending_extension);
    std::vector<uint8_t> legacy_bytes(size - header_extension -
                                      pending_count * pending_extension);
    std::memcpy(legacy_bytes.data(), bytes.data(), 6 * sizeof(uint64_t));
    size_t source_offset = 13 * sizeof(uint64_t);
    size_t destination_offset = 6 * sizeof(uint64_t);
    const size_t frame_bytes = static_cast<size_t>(frame_count) * 4 * sizeof(uint64_t);
    std::memcpy(legacy_bytes.data() + destination_offset, bytes.data() + source_offset, frame_bytes);
    source_offset += frame_bytes;
    destination_offset += frame_bytes;
    for (uint64_t index = 0; index < pending_count; ++index) {
        std::memcpy(legacy_bytes.data() + destination_offset,
                    bytes.data() + source_offset, 3 * sizeof(uint64_t));
        source_offset += 6 * sizeof(uint64_t);
        destination_offset += 3 * sizeof(uint64_t);
    }
    std::memcpy(legacy_bytes.data() + destination_offset, bytes.data() + source_offset,
                size - source_offset);
    const uint64_t legacy_abi = static_cast<uint64_t>(VjWorkflowRaceSnapshotVersion::LegacyV2);
    std::memcpy(legacy_bytes.data(), &legacy_abi, sizeof(legacy_abi));
    VjWorkflowRaceSnapshot* legacy_snapshot =
        vj_workflow_race_snapshot_deserialize(legacy_bytes.data(), legacy_bytes.size());
    assert(legacy_snapshot != nullptr);
    vj_workflow_race_snapshot_destroy(legacy_snapshot);
    std::vector<uint8_t> unsupported_bytes = bytes;
    const uint64_t unsupported_abi = 9;
    std::memcpy(unsupported_bytes.data(), &unsupported_abi, sizeof(unsupported_abi));
    assert(vj_workflow_race_snapshot_deserialize(
               unsupported_bytes.data(), unsupported_bytes.size()) == nullptr);
    vj_workflow_race_snapshot_destroy(snapshot);
    snapshot = vj_workflow_race_snapshot_deserialize(bytes.data(), bytes.size());
    assert(snapshot != nullptr);
    vj_workflow_runtime_destroy(original);

    const char* store_path = "/tmp/vj-workflow-race-snapshot.sqlite";
    std::remove(store_path);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(store_path);
    assert(store != nullptr);
    assert(vj_workflow_state_store_save_race_snapshot(store, "race-instance", 43, snapshot));
    assert(vj_workflow_state_store_save_race_snapshot(
        store, "race-direct-instance", 43, snapshot));
    vj_workflow_race_snapshot_destroy(snapshot);
    vj_workflow_state_store_close(store);
    store = vj_workflow_state_store_open(store_path);
    assert(store != nullptr);
    uint64_t generation = 0;
    snapshot = vj_workflow_state_store_load_race_snapshot(
        store, "race-direct-instance", &generation);
    assert(snapshot != nullptr && generation == 43);

    Host recovered_host;
    VjWorkflowRuntimeCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    VjWorkflowRuntime* recovered = vj_workflow_runtime_restore_race_suspension(
        workflow, &recovered_callbacks, snapshot);
    assert(recovered != nullptr);
    uint32_t restored_child = UINT32_MAX;
    assert(vj_workflow_runtime_selected_race(recovered, race.id, &restored_child) &&
           restored_child == selected_child);
    assert(recovered_host.cancelled_race_children.empty());
    assert(vj_workflow_runtime_resume_suspension(recovered, pending.suspension_id));
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension pending_again{};
    assert(vj_workflow_runtime_pending_suspension(recovered, &pending_again));
    assert(pending_again.operation_id == wait_again.id);
    assert(vj_workflow_runtime_resume_suspension(recovered, pending_again.suspension_id));
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    vj_workflow_race_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(recovered);

    Host durable_host;
    VjWorkflowRuntimeCallbacks durable_callbacks = callbacks_for(&durable_host);
    assert(vj_workflow_durable_resume_race_instance(
               store, "race-instance", 100, 1000, workflow, &durable_callbacks) ==
           VJ_WORKFLOW_DURABLE_REPLAY_DELIVERED);
    assert(durable_host.cancelled_race_children.empty());
    assert(vj_workflow_durable_resume_race_instance(
               store, "race-instance", 100, 1000, workflow, &durable_callbacks) ==
           VJ_WORKFLOW_DURABLE_REPLAY_DELIVERED);
    assert(vj_workflow_durable_resume_race_instance(
               store, "race-instance", 100, 1000, workflow, &durable_callbacks) ==
           VJ_WORKFLOW_DURABLE_REPLAY_NO_SNAPSHOT);
    assert(vj_workflow_state_store_audit_record_count(store, "race-instance") == 7);
    VjWorkflowAuditRecord audit{};
    assert(vj_workflow_state_store_audit_record_at(store, "race-instance", 6, &audit));
    assert(audit.generation == 45 &&
           audit.transition == VJ_WORKFLOW_AUDIT_RACE_SNAPSHOT_COMPLETED);

    vj_workflow_state_store_close(store);
    std::remove(store_path);
    vj_workflow_ir_destroy(workflow);
}

void test_choice_snapshot() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId id = 1; id <= 3; ++id) {
        assert(vj_workflow_ir_add_block(workflow, id) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec evaluate = operation(30, VJ_WORKFLOW_OPERATION_EVALUATE,
                                                        "decision");
    const VjWorkflowOperationSpec choose{31, VJ_WORKFLOW_OPERATION_CHOOSE,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 0};
    const VjWorkflowOperationSpec wait = operation(32, VJ_WORKFLOW_OPERATION_WAIT, "approval");
    const VjWorkflowOperationSpec wait_again =
        operation(34, VJ_WORKFLOW_OPERATION_WAIT, "approval-again");
    const VjWorkflowOperationSpec fallback = operation(33, VJ_WORKFLOW_OPERATION_TASK, "fallback");
    assert(vj_workflow_ir_add_operation(workflow, &evaluate) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &choose) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &wait) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &wait_again) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &fallback) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, evaluate.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, choose.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, wait_again.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, fallback.id) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowChoiceArm selected{0, false, nullptr, 0, 2, evaluate.id};
    const VjWorkflowChoiceArm otherwise{1, true, nullptr, 0, 3};
    assert(vj_workflow_ir_add_choice_arm(workflow, choose.id, &selected) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_choice_arm(workflow, choose.id, &otherwise) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Host original_host;
    original_host.selected_choice_binding = "approved";
    VjWorkflowRuntimeCallbacks original_callbacks = callbacks_for(&original_host);
    VjWorkflowRuntime* original = vj_workflow_runtime_create(workflow, &original_callbacks);
    assert(original != nullptr);
    assert(vj_workflow_runtime_run(original) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(original_host.choice_evaluations == 1);
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_runtime_pending_suspension(original, &pending));
    uint32_t selected_arm = UINT32_MAX;
    assert(vj_workflow_runtime_selected_choice(original, choose.id, &selected_arm) &&
           selected_arm == 0);
    VjWorkflowArgumentSpec evaluated{};
    assert(vj_workflow_runtime_operation_result(original, evaluate.id, &evaluated) &&
           evaluated.kind == VJ_WORKFLOW_ARGUMENT_BOOLEAN && evaluated.boolean_value);
    VjWorkflowChoiceSnapshot* snapshot =
        vj_workflow_runtime_snapshot_choice_suspension(original);
    assert(snapshot != nullptr);
    const size_t size = vj_workflow_choice_snapshot_serialized_size(snapshot);
    assert(size > 0);
    std::vector<uint8_t> bytes(size);
    assert(vj_workflow_choice_snapshot_serialize(snapshot, bytes.data(), bytes.size()));
    vj_workflow_choice_snapshot_destroy(snapshot);
    snapshot = vj_workflow_choice_snapshot_deserialize(bytes.data(), bytes.size());
    assert(snapshot != nullptr);
    vj_workflow_runtime_destroy(original);

    const char* store_path = "/tmp/vj-workflow-choice-snapshot.sqlite";
    std::remove(store_path);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(store_path);
    assert(store != nullptr);
    assert(vj_workflow_state_store_save_choice_snapshot(store, "choice-instance", 41, snapshot));
    assert(vj_workflow_state_store_save_choice_snapshot(
        store, "choice-direct-instance", 41, snapshot));
    assert(vj_workflow_state_store_save_choice_snapshot(
        store, "choice-lease-instance", 41, snapshot));
    assert(vj_workflow_state_store_audit_record_count(store, "choice-direct-instance") == 1);
    VjWorkflowAuditRecord audit{};
    assert(vj_workflow_state_store_audit_record_at(store, "choice-direct-instance", 0, &audit));
    assert(audit.generation == 41 &&
           audit.transition == VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_SAVED);
    vj_workflow_choice_snapshot_destroy(snapshot);
    vj_workflow_state_store_close(store);
    store = vj_workflow_state_store_open(store_path);
    assert(store != nullptr);
    VjWorkflowSnapshotClaim first_claim{};
    assert(vj_workflow_state_store_claim_choice_snapshot(
               store, "choice-lease-instance", 100, 1000, &first_claim) ==
           VJ_WORKFLOW_SNAPSHOT_CLAIMED);
    VjWorkflowSnapshotClaim competing_claim{};
    assert(vj_workflow_state_store_claim_choice_snapshot(
               store, "choice-lease-instance", 101, 1000, &competing_claim) ==
           VJ_WORKFLOW_SNAPSHOT_CLAIM_RETRYABLE_FAILURE);
    VjWorkflowSnapshotClaim reclaimed_claim{};
    assert(vj_workflow_state_store_claim_choice_snapshot(
               store, "choice-lease-instance", 1100, 1000, &reclaimed_claim) ==
           VJ_WORKFLOW_SNAPSHOT_CLAIMED);
    assert(!vj_workflow_state_store_complete_choice_snapshot_claim(
        store, "choice-lease-instance", &first_claim,
        VJ_WORKFLOW_RUNTIME_SUCCEEDED, 42));
    assert(vj_workflow_state_store_complete_choice_snapshot_claim(
        store, "choice-lease-instance", &reclaimed_claim,
        VJ_WORKFLOW_RUNTIME_SUCCEEDED, 42));

    uint64_t restored_generation = 0;
    snapshot = vj_workflow_state_store_load_choice_snapshot(
        store, "choice-direct-instance", &restored_generation);
    assert(snapshot != nullptr && restored_generation == 41);
    assert(vj_workflow_state_store_audit_record_count(store, "choice-direct-instance") == 2);
    assert(vj_workflow_state_store_audit_record_at(store, "choice-direct-instance", 1, &audit));
    assert(audit.generation == 41 &&
           audit.transition == VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_RESTORED);

    Host recovered_host;
    VjWorkflowRuntimeCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    VjWorkflowRuntime* recovered = vj_workflow_runtime_restore_choice_suspension(
        workflow, &recovered_callbacks, snapshot);
    assert(recovered != nullptr);
    assert(recovered_host.choice_evaluations == 0);
    assert(vj_workflow_runtime_selected_choice(recovered, choose.id, &selected_arm) &&
           selected_arm == 0);
    evaluated = VjWorkflowArgumentSpec{};
    assert(vj_workflow_runtime_operation_result(recovered, evaluate.id, &evaluated) &&
           evaluated.kind == VJ_WORKFLOW_ARGUMENT_BOOLEAN && evaluated.boolean_value);
    assert(vj_workflow_runtime_resume_suspension(recovered, pending.suspension_id));
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension pending_again{};
    assert(vj_workflow_runtime_pending_suspension(recovered, &pending_again));
    assert(pending_again.operation_id == wait_again.id);
    assert(vj_workflow_runtime_resume_suspension(recovered, pending_again.suspension_id));
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(recovered_host.executed_tasks.empty());
    vj_workflow_choice_snapshot_destroy(snapshot);

    Host durable_host;
    VjWorkflowRuntimeCallbacks durable_callbacks = callbacks_for(&durable_host);
    assert(vj_workflow_durable_resume_choice_instance(
               store, "choice-instance", 100, 1000, workflow, &durable_callbacks) ==
           VJ_WORKFLOW_DURABLE_REPLAY_DELIVERED);
    assert(durable_host.choice_evaluations == 0);
    assert(vj_workflow_durable_resume_choice_instance(
               store, "choice-instance", 100, 1000, workflow, &durable_callbacks) ==
           VJ_WORKFLOW_DURABLE_REPLAY_DELIVERED);
    assert(vj_workflow_durable_resume_choice_instance(
               store, "choice-instance", 100, 1000, workflow, &durable_callbacks) ==
           VJ_WORKFLOW_DURABLE_REPLAY_NO_SNAPSHOT);
    assert(vj_workflow_state_store_audit_record_count(store, "choice-instance") == 7);
    assert(vj_workflow_state_store_audit_record_at(store, "choice-instance", 6, &audit));
    assert(audit.generation == 43 &&
           audit.transition == VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_COMPLETED);

    vj_workflow_state_store_close(store);
    std::remove(store_path);
    vj_workflow_runtime_destroy(recovered);
    vj_workflow_ir_destroy(workflow);
}

void test_map_result_snapshot() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    assert(vj_workflow_ir_add_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_block(workflow, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec map{21, VJ_WORKFLOW_OPERATION_MAP,
        VjWorkflowSourceLocation{1, 1, 1, 1}, "items", 5, 2};
    const VjWorkflowOperationSpec wait = operation(22, VJ_WORKFLOW_OPERATION_WAIT, "approval");
    const VjWorkflowOperationSpec task = operation(23, VJ_WORKFLOW_OPERATION_TASK, "normalize");
    assert(vj_workflow_ir_add_operation(workflow, &map) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &wait) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &task) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, map.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, task.id) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowMapSpec map_spec{"normalized", 10};
    assert(vj_workflow_ir_set_map_spec(workflow, map.id, &map_spec) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, map.id, VJ_WORKFLOW_CHILD_BODY, 2) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Host original_host;
    VjWorkflowRuntimeCallbacks original_callbacks = callbacks_for(&original_host);
    original_callbacks.enumerate_for_each = enumerate_map;
    original_callbacks.execute_task_with_result = execute_map_task;
    VjWorkflowRuntime* original = vj_workflow_runtime_create(workflow, &original_callbacks);
    assert(original != nullptr);
    assert(vj_workflow_runtime_run(original) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowMapReduceSnapshot* snapshot =
        vj_workflow_runtime_snapshot_map_reduce_suspension(original);
    assert(snapshot != nullptr);
    const size_t serialized_size = vj_workflow_map_reduce_snapshot_serialized_size(snapshot);
    assert(serialized_size > 0);
    std::vector<uint8_t> serialized(serialized_size);
    assert(vj_workflow_map_reduce_snapshot_serialize(
        snapshot, serialized.data(), serialized.size()));
    const char* store_path = "/tmp/vj-workflow-map-reduce-snapshot.sqlite";
    std::remove(store_path);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(store_path);
    assert(store != nullptr);
    assert(vj_workflow_state_store_save_map_reduce_snapshot(
        store, "map-result-instance", 37, snapshot));
    assert(vj_workflow_state_store_audit_record_count(store, "map-result-instance") == 1);
    VjWorkflowAuditRecord audit{};
    assert(vj_workflow_state_store_audit_record_at(store, "map-result-instance", 0, &audit));
    assert(audit.generation == 37 &&
           audit.transition == VJ_WORKFLOW_AUDIT_MAP_REDUCE_SNAPSHOT_SAVED &&
           audit.operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_map_reduce_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(original);
    vj_workflow_state_store_close(store);
    store = vj_workflow_state_store_open(store_path);
    assert(store != nullptr);
    uint64_t restored_generation = 0;
    VjWorkflowMapReduceSnapshot* restored_snapshot =
        vj_workflow_state_store_load_map_reduce_snapshot(
            store, "map-result-instance", &restored_generation);
    assert(restored_snapshot != nullptr);
    assert(restored_generation == 37);
    assert(vj_workflow_state_store_audit_record_count(store, "map-result-instance") == 2);
    assert(vj_workflow_state_store_audit_record_at(store, "map-result-instance", 1, &audit));
    assert(audit.generation == 37 &&
           audit.transition == VJ_WORKFLOW_AUDIT_MAP_REDUCE_SNAPSHOT_RESTORED &&
           audit.operation_id == VJ_WORKFLOW_INVALID_ID);
    Host recovered_host;
    VjWorkflowRuntimeCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    recovered_callbacks.enumerate_for_each = enumerate_map;
    recovered_callbacks.execute_task_with_result = execute_map_task;
    VjWorkflowRuntime* recovered = vj_workflow_runtime_restore_map_reduce_suspension(
        workflow, &recovered_callbacks, restored_snapshot);
    assert(recovered != nullptr);
    vj_workflow_map_reduce_snapshot_destroy(restored_snapshot);
    assert(vj_workflow_runtime_map_result_count(recovered, map.id) == 3);
    for (size_t index = 0; index < 3; ++index) {
        VjWorkflowArgumentSpec value{};
        assert(vj_workflow_runtime_map_result_at(recovered, map.id, index, &value));
        assert(value.kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
               value.integer_value == static_cast<int64_t>(index + 10));
    }
    assert(vj_workflow_runtime_resume_suspension(recovered, 1));
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    vj_workflow_runtime_destroy(recovered);
    vj_workflow_state_store_close(store);
    std::remove(store_path);
    vj_workflow_ir_destroy(workflow);
}

void test_mid_map_snapshot() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    assert(vj_workflow_ir_add_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_block(workflow, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec map{31, VJ_WORKFLOW_OPERATION_MAP,
        VjWorkflowSourceLocation{1, 1, 1, 1}, "items", 5, 1};
    const VjWorkflowOperationSpec wait = operation(32, VJ_WORKFLOW_OPERATION_WAIT, "approval");
    const VjWorkflowOperationSpec task = operation(33, VJ_WORKFLOW_OPERATION_TASK, "normalize");
    assert(vj_workflow_ir_add_operation(workflow, &map) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &wait) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &task) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, map.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, task.id) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowMapSpec map_spec{"normalized", 10};
    assert(vj_workflow_ir_set_map_spec(workflow, map.id, &map_spec) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, map.id, VJ_WORKFLOW_CHILD_BODY, 2) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    BlockingMapHost host;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.register_wait = register_blocking_wait;
    callbacks.enumerate_for_each = enumerate_map;
    callbacks.execute_task_with_result = execute_blocking_map_task;
    callbacks.context = &host;
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr);
    VjWorkflowRuntimeStatus run_status = VJ_WORKFLOW_RUNTIME_CREATED;
    std::thread runner([&]() { run_status = vj_workflow_runtime_run(runtime); });
    {
        std::unique_lock<std::mutex> lock(host.mutex);
        host.condition.wait(lock, [&host]() { return host.started; });
    }
    assert(vj_workflow_runtime_request_map_checkpoint(runtime));
    {
        std::lock_guard<std::mutex> lock(host.mutex);
        host.release = true;
    }
    host.condition.notify_all();
    runner.join();
    assert(run_status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowMapReduceSnapshot* snapshot =
        vj_workflow_runtime_snapshot_map_reduce_suspension(runtime);
    assert(snapshot != nullptr);
    const size_t serialized_size = vj_workflow_map_reduce_snapshot_serialized_size(snapshot);
    assert(serialized_size > 0);
    std::vector<uint8_t> bytes(serialized_size);
    assert(vj_workflow_map_reduce_snapshot_serialize(snapshot, bytes.data(), bytes.size()));
    vj_workflow_map_reduce_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(runtime);

    VjWorkflowMapReduceSnapshot* decoded =
        vj_workflow_map_reduce_snapshot_deserialize(bytes.data(), bytes.size());
    assert(decoded != nullptr);
    BlockingMapHost recovered_host;
    recovered_host.release = true;
    VjWorkflowRuntimeCallbacks recovered_callbacks{};
    recovered_callbacks.register_wait = register_blocking_wait;
    recovered_callbacks.enumerate_for_each = enumerate_map;
    recovered_callbacks.execute_task_with_result = execute_blocking_map_task;
    recovered_callbacks.context = &recovered_host;
    VjWorkflowRuntime* recovered = vj_workflow_runtime_restore_map_reduce_suspension(
        workflow, &recovered_callbacks, decoded);
    assert(recovered != nullptr);
    vj_workflow_map_reduce_snapshot_destroy(decoded);
    assert(vj_workflow_runtime_run(recovered) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_runtime_map_result_count(recovered, map.id) == 3);
    for (size_t index = 0; index < 3; ++index) {
        VjWorkflowArgumentSpec value{};
        assert(vj_workflow_runtime_map_result_at(recovered, map.id, index, &value));
        assert(value.kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
               value.integer_value == static_cast<int64_t>(index + 100));
    }
    assert(vj_workflow_runtime_resume_suspension(recovered, 1));
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    vj_workflow_runtime_destroy(recovered);
    vj_workflow_ir_destroy(workflow);
}

} // namespace

void test_choice_snapshot_try_scope() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId id = 1; id <= 5; ++id) {
        assert(vj_workflow_ir_add_block(workflow, id) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec evaluate = operation(140, VJ_WORKFLOW_OPERATION_EVALUATE,
                                                       "decision");
    const VjWorkflowOperationSpec choose{141, VJ_WORKFLOW_OPERATION_CHOOSE,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 0};
    const VjWorkflowOperationSpec try_operation = operation(142, VJ_WORKFLOW_OPERATION_TRY,
                                                             "try");
    const VjWorkflowOperationSpec wait = operation(143, VJ_WORKFLOW_OPERATION_WAIT,
                                                   "try-wait");
    const VjWorkflowOperationSpec finally_task = operation(144, VJ_WORKFLOW_OPERATION_TASK,
                                                           "finally");
    const VjWorkflowOperationSpec fallback = operation(145, VJ_WORKFLOW_OPERATION_TASK,
                                                       "fallback");
    assert(vj_workflow_ir_add_operation(workflow, &evaluate) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &choose) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &try_operation) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &wait) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &finally_task) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &fallback) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, evaluate.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, choose.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, try_operation.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 5, finally_task.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 4, fallback.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, try_operation.id,
                                          VJ_WORKFLOW_CHILD_BODY, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, try_operation.id,
                                          VJ_WORKFLOW_CHILD_FINALLY, 5) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowChoiceArm selected{0, false, nullptr, 0, 2, evaluate.id};
    const VjWorkflowChoiceArm otherwise{1, true, nullptr, 0, 4};
    assert(vj_workflow_ir_add_choice_arm(workflow, choose.id, &selected) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_choice_arm(workflow, choose.id, &otherwise) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Host original_host;
    original_host.selected_choice_binding = "unused";
    VjWorkflowRuntimeCallbacks callbacks = callbacks_for(&original_host);
    VjWorkflowRuntime* original = vj_workflow_runtime_create(workflow, &callbacks);
    assert(original != nullptr);
    assert(vj_workflow_runtime_run(original) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_runtime_pending_suspension(original, &pending) &&
           pending.operation_id == wait.id);
    VjWorkflowChoiceSnapshot* snapshot =
        vj_workflow_runtime_snapshot_choice_suspension(original);
    assert(snapshot != nullptr);
    const size_t size = vj_workflow_choice_snapshot_serialized_size(snapshot);
    assert(size > 0);
    std::vector<uint8_t> bytes(size);
    assert(vj_workflow_choice_snapshot_serialize(snapshot, bytes.data(), bytes.size()));
    vj_workflow_choice_snapshot_destroy(snapshot);
    snapshot = vj_workflow_choice_snapshot_deserialize(bytes.data(), bytes.size());
    assert(snapshot != nullptr);
    vj_workflow_runtime_destroy(original);

    Host recovered_host;
    VjWorkflowRuntimeCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    VjWorkflowRuntime* recovered = vj_workflow_runtime_restore_choice_suspension(
        workflow, &recovered_callbacks, snapshot);
    assert(recovered != nullptr);
    assert(vj_workflow_runtime_resume_suspension(recovered, pending.suspension_id));
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(recovered_host.executed_tasks.size() == 1 &&
           recovered_host.executed_tasks[0] == "finally");
    vj_workflow_choice_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(recovered);
    vj_workflow_ir_destroy(workflow);
}

void test_race_snapshot_try_scope() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId id = 1; id <= 5; ++id) {
        assert(vj_workflow_ir_add_block(workflow, id) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec race{150, VJ_WORKFLOW_OPERATION_RACE,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0,
        VJ_WORKFLOW_RACE_MODE_FIRST_SUCCESS};
    const VjWorkflowOperationSpec first = operation(151, VJ_WORKFLOW_OPERATION_TASK, "first");
    const VjWorkflowOperationSpec second = operation(152, VJ_WORKFLOW_OPERATION_TASK, "second");
    const VjWorkflowOperationSpec try_operation = operation(153, VJ_WORKFLOW_OPERATION_TRY,
                                                             "try");
    const VjWorkflowOperationSpec wait = operation(154, VJ_WORKFLOW_OPERATION_WAIT,
                                                   "try-wait");
    const VjWorkflowOperationSpec finally_task = operation(155, VJ_WORKFLOW_OPERATION_TASK,
                                                           "finally");
    assert(vj_workflow_ir_add_operation(workflow, &race) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &first) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &second) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &try_operation) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &wait) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &finally_task) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, race.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, try_operation.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, first.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, second.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 4, wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 5, finally_task.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, race.id, VJ_WORKFLOW_CHILD_BRANCH, 2) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, race.id, VJ_WORKFLOW_CHILD_BRANCH, 3) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, try_operation.id,
                                          VJ_WORKFLOW_CHILD_BODY, 4) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, try_operation.id,
                                          VJ_WORKFLOW_CHILD_FINALLY, 5) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Host original_host;
    VjWorkflowRuntimeCallbacks callbacks = callbacks_for(&original_host);
    VjWorkflowRuntime* original = vj_workflow_runtime_create(workflow, &callbacks);
    assert(original != nullptr);
    assert(vj_workflow_runtime_run(original) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_runtime_pending_suspension(original, &pending) &&
           pending.operation_id == wait.id);
    uint32_t selected_child = UINT32_MAX;
    assert(vj_workflow_runtime_selected_race(original, race.id, &selected_child) &&
           selected_child < 2);
    VjWorkflowRaceSnapshot* snapshot =
        vj_workflow_runtime_snapshot_race_suspension(original);
    assert(snapshot != nullptr);
    const size_t size = vj_workflow_race_snapshot_serialized_size(snapshot);
    assert(size > 0);
    std::vector<uint8_t> bytes(size);
    assert(vj_workflow_race_snapshot_serialize(snapshot, bytes.data(), bytes.size()));
    vj_workflow_race_snapshot_destroy(snapshot);
    snapshot = vj_workflow_race_snapshot_deserialize(bytes.data(), bytes.size());
    assert(snapshot != nullptr);
    vj_workflow_runtime_destroy(original);

    Host recovered_host;
    VjWorkflowRuntimeCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    VjWorkflowRuntime* recovered = vj_workflow_runtime_restore_race_suspension(
        workflow, &recovered_callbacks, snapshot);
    assert(recovered != nullptr);
    assert(vj_workflow_runtime_resume_suspension(recovered, pending.suspension_id));
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(recovered_host.executed_tasks.size() == 1 &&
           recovered_host.executed_tasks[0] == "finally");
    vj_workflow_race_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(recovered);
    vj_workflow_ir_destroy(workflow);
}

void test_choice_snapshot_timeout_scope() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId id = 1; id <= 5; ++id) {
        assert(vj_workflow_ir_add_block(workflow, id) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec evaluate = operation(160, VJ_WORKFLOW_OPERATION_EVALUATE,
                                                       "decision");
    const VjWorkflowOperationSpec choose{161, VJ_WORKFLOW_OPERATION_CHOOSE,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 0};
    const VjWorkflowOperationSpec chosen_task = operation(162, VJ_WORKFLOW_OPERATION_TASK,
                                                          "chosen");
    const VjWorkflowOperationSpec timeout{163, VJ_WORKFLOW_OPERATION_TIMEOUT,
        VjWorkflowSourceLocation{1, 1, 1, 1}, "timeout", 7, 1000};
    const VjWorkflowOperationSpec wait = operation(164, VJ_WORKFLOW_OPERATION_WAIT,
                                                   "timed-wait");
    const VjWorkflowOperationSpec handler = operation(165, VJ_WORKFLOW_OPERATION_TASK,
                                                      "timed-out");
    const VjWorkflowOperationSpec fallback = operation(166, VJ_WORKFLOW_OPERATION_TASK,
                                                       "fallback");
    assert(vj_workflow_ir_add_operation(workflow, &evaluate) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &choose) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &chosen_task) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &timeout) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &wait) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &handler) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &fallback) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, evaluate.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, choose.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, timeout.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, chosen_task.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 4, handler.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 5, fallback.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, timeout.id, VJ_WORKFLOW_CHILD_BODY, 3) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, timeout.id, VJ_WORKFLOW_CHILD_TIMEOUT, 4) ==
           VJ_WORKFLOW_IR_OK);
    const VjWorkflowChoiceArm selected{0, false, nullptr, 0, 2, evaluate.id};
    const VjWorkflowChoiceArm otherwise{1, true, nullptr, 0, 5};
    assert(vj_workflow_ir_add_choice_arm(workflow, choose.id, &selected) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_choice_arm(workflow, choose.id, &otherwise) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Host original_host;
    VjWorkflowRuntimeCallbacks callbacks = callbacks_for(&original_host);
    VjWorkflowRuntime* original = vj_workflow_runtime_create(workflow, &callbacks);
    assert(original != nullptr);
    assert(vj_workflow_runtime_run(original) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(original_host.registered_timeouts.size() == 1 &&
           original_host.registered_timeouts[0] == timeout.id);
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_runtime_pending_suspension(original, &pending) &&
           pending.operation_id == wait.id);
    VjWorkflowChoiceSnapshot* snapshot =
        vj_workflow_runtime_snapshot_choice_suspension(original);
    assert(snapshot != nullptr);
    const size_t size = vj_workflow_choice_snapshot_serialized_size(snapshot);
    assert(size > 0);
    std::vector<uint8_t> bytes(size);
    assert(vj_workflow_choice_snapshot_serialize(snapshot, bytes.data(), bytes.size()));
    vj_workflow_choice_snapshot_destroy(snapshot);
    snapshot = vj_workflow_choice_snapshot_deserialize(bytes.data(), bytes.size());
    assert(snapshot != nullptr);
    vj_workflow_runtime_destroy(original);

    Host recovered_host;
    VjWorkflowRuntimeCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    VjWorkflowRuntime* recovered = vj_workflow_runtime_restore_choice_suspension(
        workflow, &recovered_callbacks, snapshot);
    assert(recovered != nullptr);
    assert(vj_workflow_runtime_expire_timeout(recovered, timeout.id));
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(recovered_host.executed_tasks.size() == 1 &&
           recovered_host.executed_tasks[0] == "timed-out");
    vj_workflow_choice_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(recovered);
    vj_workflow_ir_destroy(workflow);
}

void test_race_snapshot_timeout_scope() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId id = 1; id <= 5; ++id) {
        assert(vj_workflow_ir_add_block(workflow, id) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec race{170, VJ_WORKFLOW_OPERATION_RACE,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0,
        VJ_WORKFLOW_RACE_MODE_FIRST_SUCCESS};
    const VjWorkflowOperationSpec first = operation(171, VJ_WORKFLOW_OPERATION_TASK, "first");
    const VjWorkflowOperationSpec second = operation(172, VJ_WORKFLOW_OPERATION_TASK, "second");
    const VjWorkflowOperationSpec timeout{173, VJ_WORKFLOW_OPERATION_TIMEOUT,
        VjWorkflowSourceLocation{1, 1, 1, 1}, "timeout", 7, 1000};
    const VjWorkflowOperationSpec wait = operation(174, VJ_WORKFLOW_OPERATION_WAIT,
                                                   "timed-wait");
    const VjWorkflowOperationSpec handler = operation(175, VJ_WORKFLOW_OPERATION_TASK,
                                                      "timed-out");
    assert(vj_workflow_ir_add_operation(workflow, &race) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &first) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &second) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &timeout) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &wait) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &handler) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, race.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, timeout.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, first.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, second.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 4, wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 5, handler.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, race.id, VJ_WORKFLOW_CHILD_BRANCH, 2) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, race.id, VJ_WORKFLOW_CHILD_BRANCH, 3) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, timeout.id, VJ_WORKFLOW_CHILD_BODY, 4) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, timeout.id, VJ_WORKFLOW_CHILD_TIMEOUT, 5) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Host original_host;
    VjWorkflowRuntimeCallbacks callbacks = callbacks_for(&original_host);
    VjWorkflowRuntime* original = vj_workflow_runtime_create(workflow, &callbacks);
    assert(original != nullptr);
    assert(vj_workflow_runtime_run(original) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(original_host.registered_timeouts.size() == 1 &&
           original_host.registered_timeouts[0] == timeout.id);
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_runtime_pending_suspension(original, &pending) &&
           pending.operation_id == wait.id);
    VjWorkflowRaceSnapshot* snapshot =
        vj_workflow_runtime_snapshot_race_suspension(original);
    assert(snapshot != nullptr);
    const size_t size = vj_workflow_race_snapshot_serialized_size(snapshot);
    assert(size > 0);
    std::vector<uint8_t> bytes(size);
    assert(vj_workflow_race_snapshot_serialize(snapshot, bytes.data(), bytes.size()));
    vj_workflow_race_snapshot_destroy(snapshot);
    snapshot = vj_workflow_race_snapshot_deserialize(bytes.data(), bytes.size());
    assert(snapshot != nullptr);
    vj_workflow_runtime_destroy(original);

    Host recovered_host;
    VjWorkflowRuntimeCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    VjWorkflowRuntime* recovered = vj_workflow_runtime_restore_race_suspension(
        workflow, &recovered_callbacks, snapshot);
    assert(recovered != nullptr);
    assert(vj_workflow_runtime_expire_timeout(recovered, timeout.id));
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(recovered_host.executed_tasks.size() == 1 &&
           recovered_host.executed_tasks[0] == "timed-out");
    vj_workflow_race_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(recovered);
    vj_workflow_ir_destroy(workflow);
}

void test_choice_snapshot_retry_scope() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId id = 1; id <= 6; ++id) {
        assert(vj_workflow_ir_add_block(workflow, id) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec evaluate = operation(180, VJ_WORKFLOW_OPERATION_EVALUATE,
                                                       "decision");
    const VjWorkflowOperationSpec choose{181, VJ_WORKFLOW_OPERATION_CHOOSE,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 0};
    const VjWorkflowOperationSpec chosen_task = operation(182, VJ_WORKFLOW_OPERATION_TASK,
                                                          "chosen");
    const VjWorkflowOperationSpec retry{183, VJ_WORKFLOW_OPERATION_RETRY,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 3};
    const VjWorkflowOperationSpec wait = operation(184, VJ_WORKFLOW_OPERATION_WAIT,
                                                   "retry-wait");
    const VjWorkflowOperationSpec fallback = operation(185, VJ_WORKFLOW_OPERATION_TASK,
                                                       "fallback");
    const VjWorkflowOperationSpec try_operation = operation(186, VJ_WORKFLOW_OPERATION_TRY,
                                                             "retry-try");
    const VjWorkflowOperationSpec finally_task = operation(187, VJ_WORKFLOW_OPERATION_TASK,
                                                           "retry-finally");
    assert(vj_workflow_ir_add_operation(workflow, &evaluate) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &choose) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &chosen_task) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &retry) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &wait) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &fallback) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &try_operation) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &finally_task) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, evaluate.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, choose.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, retry.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, chosen_task.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, try_operation.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 4, wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 5, finally_task.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 6, fallback.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, retry.id, VJ_WORKFLOW_CHILD_BODY, 3) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, try_operation.id,
                                          VJ_WORKFLOW_CHILD_BODY, 4) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, try_operation.id,
                                          VJ_WORKFLOW_CHILD_FINALLY, 5) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowChoiceArm selected{0, false, nullptr, 0, 2, evaluate.id};
    const VjWorkflowChoiceArm otherwise{1, true, nullptr, 0, 6};
    assert(vj_workflow_ir_add_choice_arm(workflow, choose.id, &selected) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_choice_arm(workflow, choose.id, &otherwise) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Host original_host;
    VjWorkflowRuntimeCallbacks callbacks = callbacks_for(&original_host);
    callbacks.durable_retry = true;
    VjWorkflowRuntime* original = vj_workflow_runtime_create(workflow, &callbacks);
    assert(original != nullptr);
    assert(vj_workflow_runtime_run(original) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_runtime_pending_suspension(original, &pending) &&
           pending.operation_id == wait.id);
    assert(original_host.choice_evaluations == 1);
    VjWorkflowChoiceSnapshot* snapshot =
        vj_workflow_runtime_snapshot_choice_suspension(original);
    assert(snapshot != nullptr);
    const size_t size = vj_workflow_choice_snapshot_serialized_size(snapshot);
    assert(size > 0);
    std::vector<uint8_t> bytes(size);
    assert(vj_workflow_choice_snapshot_serialize(snapshot, bytes.data(), bytes.size()));
    vj_workflow_choice_snapshot_destroy(snapshot);
    snapshot = vj_workflow_choice_snapshot_deserialize(bytes.data(), bytes.size());
    assert(snapshot != nullptr);
    vj_workflow_runtime_destroy(original);

    Host recovered_host;
    VjWorkflowRuntimeCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    recovered_callbacks.durable_retry = true;
    VjWorkflowRuntime* recovered = vj_workflow_runtime_restore_choice_suspension(
        workflow, &recovered_callbacks, snapshot);
    assert(recovered != nullptr);
    assert(vj_workflow_runtime_resume_suspension(recovered, pending.suspension_id));
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(recovered_host.choice_evaluations == 0);
    assert(recovered_host.executed_tasks.size() == 1 &&
           recovered_host.executed_tasks[0] == "retry-finally");
    vj_workflow_choice_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(recovered);
    vj_workflow_ir_destroy(workflow);
}

void test_race_snapshot_retry_scope() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId id = 1; id <= 6; ++id) {
        assert(vj_workflow_ir_add_block(workflow, id) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec race{190, VJ_WORKFLOW_OPERATION_RACE,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0,
        VJ_WORKFLOW_RACE_MODE_FIRST_SUCCESS};
    const VjWorkflowOperationSpec first = operation(191, VJ_WORKFLOW_OPERATION_TASK, "first");
    const VjWorkflowOperationSpec second = operation(192, VJ_WORKFLOW_OPERATION_TASK, "second");
    const VjWorkflowOperationSpec retry{193, VJ_WORKFLOW_OPERATION_RETRY,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 3};
    const VjWorkflowOperationSpec wait = operation(194, VJ_WORKFLOW_OPERATION_WAIT,
                                                   "retry-wait");
    const VjWorkflowOperationSpec timeout{195, VJ_WORKFLOW_OPERATION_TIMEOUT,
        VjWorkflowSourceLocation{1, 1, 1, 1}, "retry-timeout", 7, 1000};
    const VjWorkflowOperationSpec handler = operation(196, VJ_WORKFLOW_OPERATION_TASK,
                                                      "retry-timed-out");
    assert(vj_workflow_ir_add_operation(workflow, &race) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &first) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &second) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &retry) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &wait) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &timeout) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &handler) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, race.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, retry.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, first.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, second.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 4, timeout.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 5, wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 6, handler.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, race.id, VJ_WORKFLOW_CHILD_BRANCH, 2) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, race.id, VJ_WORKFLOW_CHILD_BRANCH, 3) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, retry.id, VJ_WORKFLOW_CHILD_BODY, 4) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, timeout.id, VJ_WORKFLOW_CHILD_BODY, 5) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, timeout.id, VJ_WORKFLOW_CHILD_TIMEOUT, 6) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Host original_host;
    VjWorkflowRuntimeCallbacks callbacks = callbacks_for(&original_host);
    callbacks.durable_retry = true;
    VjWorkflowRuntime* original = vj_workflow_runtime_create(workflow, &callbacks);
    assert(original != nullptr);
    assert(vj_workflow_runtime_run(original) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_runtime_pending_suspension(original, &pending) &&
           pending.operation_id == wait.id);
    uint32_t selected_child = UINT32_MAX;
    assert(vj_workflow_runtime_selected_race(original, race.id, &selected_child) &&
           selected_child < 2);
    VjWorkflowRaceSnapshot* snapshot =
        vj_workflow_runtime_snapshot_race_suspension(original);
    assert(snapshot != nullptr);
    const size_t size = vj_workflow_race_snapshot_serialized_size(snapshot);
    assert(size > 0);
    std::vector<uint8_t> bytes(size);
    assert(vj_workflow_race_snapshot_serialize(snapshot, bytes.data(), bytes.size()));
    vj_workflow_race_snapshot_destroy(snapshot);
    snapshot = vj_workflow_race_snapshot_deserialize(bytes.data(), bytes.size());
    assert(snapshot != nullptr);
    vj_workflow_runtime_destroy(original);

    Host recovered_host;
    VjWorkflowRuntimeCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    recovered_callbacks.durable_retry = true;
    VjWorkflowRuntime* recovered = vj_workflow_runtime_restore_race_suspension(
        workflow, &recovered_callbacks, snapshot);
    assert(recovered != nullptr);
    assert(vj_workflow_runtime_expire_timeout(recovered, timeout.id));
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(recovered_host.executed_tasks.size() == 1 &&
           recovered_host.executed_tasks[0] == "retry-timed-out");
    vj_workflow_race_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(recovered);
    vj_workflow_ir_destroy(workflow);
}

void test_choice_snapshot_retry_mixed_collection_scopes() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId id = 1; id <= 7; ++id) {
        assert(vj_workflow_ir_add_block(workflow, id) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec evaluate = operation(280, VJ_WORKFLOW_OPERATION_EVALUATE, "decision");
    const VjWorkflowOperationSpec choose{281, VJ_WORKFLOW_OPERATION_CHOOSE,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 0};
    const VjWorkflowOperationSpec retry{282, VJ_WORKFLOW_OPERATION_RETRY,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 3};
    const VjWorkflowOperationSpec parallel{283, VJ_WORKFLOW_OPERATION_PARALLEL,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 0};
    const VjWorkflowOperationSpec foreach_operation{284, VJ_WORKFLOW_OPERATION_FOR_EACH,
        VjWorkflowSourceLocation{1, 1, 1, 1}, "retryItems", 10, 2};
    const VjWorkflowOperationSpec wait = operation(285, VJ_WORKFLOW_OPERATION_WAIT, "foreach-wait");
    const VjWorkflowOperationSpec task = operation(286, VJ_WORKFLOW_OPERATION_TASK, "parallel-task");
    const VjWorkflowOperationSpec chosen = operation(287, VJ_WORKFLOW_OPERATION_TASK, "chosen");
    const VjWorkflowOperationSpec fallback = operation(288, VJ_WORKFLOW_OPERATION_TASK, "fallback");
    for (const VjWorkflowOperationSpec* spec : {&evaluate, &choose, &retry, &parallel,
                                                 &foreach_operation, &wait, &task, &chosen,
                                                 &fallback}) {
        assert(vj_workflow_ir_add_operation(workflow, spec) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_append_operation(workflow, 1, evaluate.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, choose.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, retry.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, chosen.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, parallel.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 4, foreach_operation.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 5, task.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 6, fallback.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 7, wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, retry.id, VJ_WORKFLOW_CHILD_BODY, 3) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, parallel.id, VJ_WORKFLOW_CHILD_BRANCH, 4) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, parallel.id, VJ_WORKFLOW_CHILD_BRANCH, 5) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, foreach_operation.id,
                                          VJ_WORKFLOW_CHILD_BODY, 7) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowChoiceArm selected{0, false, nullptr, 0, 2, evaluate.id};
    const VjWorkflowChoiceArm otherwise{1, true, nullptr, 0, 6};
    assert(vj_workflow_ir_add_choice_arm(workflow, choose.id, &selected) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_choice_arm(workflow, choose.id, &otherwise) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Host original_host;
    VjWorkflowRuntimeCallbacks callbacks = callbacks_for(&original_host);
    callbacks.durable_retry = true;
    callbacks.enumerate_for_each = enumerate_retry_for_each;
    VjWorkflowRuntime* original = vj_workflow_runtime_create(workflow, &callbacks);
    assert(original != nullptr);
    assert(vj_workflow_runtime_run(original) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_runtime_pending_suspension_count(original) == 2);
    std::vector<VjWorkflowPendingSuspension> pending_suspensions(2);
    for (size_t index = 0; index < pending_suspensions.size(); ++index) {
        assert(vj_workflow_runtime_pending_suspension_at(
            original, index, &pending_suspensions[index]));
        assert(pending_suspensions[index].operation_id == wait.id);
    }
    VjWorkflowChoiceSnapshot* snapshot = vj_workflow_runtime_snapshot_choice_suspension(original);
    assert(snapshot != nullptr);
    const size_t size = vj_workflow_choice_snapshot_serialized_size(snapshot);
    assert(size > 0);
    std::vector<uint8_t> bytes(size);
    assert(vj_workflow_choice_snapshot_serialize(snapshot, bytes.data(), bytes.size()));
    vj_workflow_choice_snapshot_destroy(snapshot);
    snapshot = vj_workflow_choice_snapshot_deserialize(bytes.data(), bytes.size());
    assert(snapshot != nullptr);
    vj_workflow_runtime_destroy(original);

    Host recovered_host;
    VjWorkflowRuntimeCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    recovered_callbacks.durable_retry = true;
    recovered_callbacks.enumerate_for_each = enumerate_retry_for_each;
    VjWorkflowRuntime* recovered = vj_workflow_runtime_restore_choice_suspension(
        workflow, &recovered_callbacks, snapshot);
    assert(recovered != nullptr);
    assert(vj_workflow_runtime_resume_suspension(
        recovered, pending_suspensions[0].suspension_id));
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_runtime_resume_suspension(
        recovered, pending_suspensions[1].suspension_id));
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(recovered_host.choice_evaluations == 0);
    // Completed branches are durable side effects and must not execute again after restore.
    assert(original_host.executed_tasks.size() == 2 &&
           original_host.executed_tasks[0] == "chosen" &&
           original_host.executed_tasks[1] == "parallel-task");
    assert(recovered_host.executed_tasks.empty());
    vj_workflow_choice_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(recovered);
    vj_workflow_ir_destroy(workflow);
}

void test_race_snapshot_retry_mixed_collection_scopes() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId id = 1; id <= 7; ++id) {
        assert(vj_workflow_ir_add_block(workflow, id) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec race{300, VJ_WORKFLOW_OPERATION_RACE,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0,
        VJ_WORKFLOW_RACE_MODE_FIRST_SUCCESS};
    const VjWorkflowOperationSpec first = operation(301, VJ_WORKFLOW_OPERATION_TASK, "first");
    const VjWorkflowOperationSpec second = operation(302, VJ_WORKFLOW_OPERATION_TASK, "second");
    const VjWorkflowOperationSpec retry{303, VJ_WORKFLOW_OPERATION_RETRY,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 3};
    const VjWorkflowOperationSpec parallel{304, VJ_WORKFLOW_OPERATION_PARALLEL,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 0};
    const VjWorkflowOperationSpec foreach_operation{305, VJ_WORKFLOW_OPERATION_FOR_EACH,
        VjWorkflowSourceLocation{1, 1, 1, 1}, "retryItems", 10, 2};
    const VjWorkflowOperationSpec wait = operation(306, VJ_WORKFLOW_OPERATION_WAIT, "foreach-wait");
    const VjWorkflowOperationSpec parallel_wait = operation(307, VJ_WORKFLOW_OPERATION_WAIT,
                                                            "parallel-wait");
    for (const VjWorkflowOperationSpec* spec : {&race, &first, &second, &retry, &parallel,
                                                 &foreach_operation, &wait, &parallel_wait}) {
        assert(vj_workflow_ir_add_operation(workflow, spec) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_append_operation(workflow, 1, race.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, retry.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, first.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, second.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 4, parallel.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 5, foreach_operation.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 6, parallel_wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 7, wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, race.id, VJ_WORKFLOW_CHILD_BRANCH, 2) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, race.id, VJ_WORKFLOW_CHILD_BRANCH, 3) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, retry.id, VJ_WORKFLOW_CHILD_BODY, 4) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, parallel.id, VJ_WORKFLOW_CHILD_BRANCH, 5) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, parallel.id, VJ_WORKFLOW_CHILD_BRANCH, 6) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, foreach_operation.id,
                                          VJ_WORKFLOW_CHILD_BODY, 7) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Host original_host;
    VjWorkflowRuntimeCallbacks callbacks = callbacks_for(&original_host);
    callbacks.durable_retry = true;
    callbacks.enumerate_for_each = enumerate_retry_for_each;
    VjWorkflowRuntime* original = vj_workflow_runtime_create(workflow, &callbacks);
    assert(original != nullptr);
    assert(vj_workflow_runtime_run(original) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    const size_t pending_count = vj_workflow_runtime_pending_suspension_count(original);
    assert(pending_count >= 1);
    std::vector<VjWorkflowPendingSuspension> pending_suspensions(pending_count);
    for (size_t index = 0; index < pending_suspensions.size(); ++index) {
        assert(vj_workflow_runtime_pending_suspension_at(
            original, index, &pending_suspensions[index]));
        assert(pending_suspensions[index].operation_id == wait.id ||
               pending_suspensions[index].operation_id == parallel_wait.id);
    }
    uint32_t selected_child = UINT32_MAX;
    assert(vj_workflow_runtime_selected_race(original, race.id, &selected_child));
    assert(selected_child < 2);
    VjWorkflowRaceSnapshot* snapshot = vj_workflow_runtime_snapshot_race_suspension(original);
    assert(snapshot != nullptr);
    const size_t size = vj_workflow_race_snapshot_serialized_size(snapshot);
    assert(size > 0);
    std::vector<uint8_t> bytes(size);
    assert(vj_workflow_race_snapshot_serialize(snapshot, bytes.data(), bytes.size()));
    vj_workflow_race_snapshot_destroy(snapshot);
    snapshot = vj_workflow_race_snapshot_deserialize(bytes.data(), bytes.size());
    assert(snapshot != nullptr);
    vj_workflow_runtime_destroy(original);

    Host recovered_host;
    VjWorkflowRuntimeCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    recovered_callbacks.durable_retry = true;
    recovered_callbacks.enumerate_for_each = enumerate_retry_for_each;
    VjWorkflowRuntime* recovered = vj_workflow_runtime_restore_race_suspension(
        workflow, &recovered_callbacks, snapshot);
    assert(recovered != nullptr);
    size_t resume_count = 0;
    while (vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUSPENDED) {
        assert(resume_count < 8);
        if (vj_workflow_runtime_pending_suspension_count(recovered) == 0) {
            assert(vj_workflow_runtime_run(recovered) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
            break;
        }
        VjWorkflowPendingSuspension pending{};
        assert(vj_workflow_runtime_pending_suspension_at(recovered, 0, &pending));
        assert(vj_workflow_runtime_resume_suspension(recovered, pending.suspension_id));
        ++resume_count;
    }
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(recovered_host.executed_tasks.empty());
    vj_workflow_race_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(recovered);
    vj_workflow_ir_destroy(workflow);
}

void test_choice_snapshot_retry_nested_parallel_scopes() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId id = 1; id <= 9; ++id) {
        assert(vj_workflow_ir_add_block(workflow, id) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec evaluate = operation(400, VJ_WORKFLOW_OPERATION_EVALUATE,
                                                       "decision");
    const VjWorkflowOperationSpec choose{401, VJ_WORKFLOW_OPERATION_CHOOSE,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 0};
    const VjWorkflowOperationSpec retry{402, VJ_WORKFLOW_OPERATION_RETRY,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 3};
    const VjWorkflowOperationSpec outer_parallel{403, VJ_WORKFLOW_OPERATION_PARALLEL,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 0};
    const VjWorkflowOperationSpec inner_parallel{404, VJ_WORKFLOW_OPERATION_PARALLEL,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 0};
    const VjWorkflowOperationSpec wait = operation(405, VJ_WORKFLOW_OPERATION_WAIT,
                                                   "nested-parallel-wait");
    const VjWorkflowOperationSpec branch_task = operation(406, VJ_WORKFLOW_OPERATION_TASK,
                                                          "outer-branch");
    const VjWorkflowOperationSpec chosen = operation(407, VJ_WORKFLOW_OPERATION_TASK, "chosen");
    const VjWorkflowOperationSpec fallback = operation(408, VJ_WORKFLOW_OPERATION_TASK, "fallback");
    const VjWorkflowOperationSpec inner_wait = operation(409, VJ_WORKFLOW_OPERATION_WAIT,
                                                         "nested-parallel-wait-2");
    const VjWorkflowOperationSpec nested_retry{410, VJ_WORKFLOW_OPERATION_RETRY,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 2};
    for (const VjWorkflowOperationSpec* spec : {&evaluate, &choose, &retry, &outer_parallel,
                                                 &inner_parallel, &wait, &branch_task, &chosen,
                                                 &fallback, &inner_wait, &nested_retry}) {
        assert(vj_workflow_ir_add_operation(workflow, spec) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_append_operation(workflow, 1, evaluate.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, choose.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, retry.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, chosen.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, outer_parallel.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 4, nested_retry.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 5, branch_task.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 6, wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 7, fallback.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 8, inner_wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 9, inner_parallel.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, retry.id, VJ_WORKFLOW_CHILD_BODY, 3) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, outer_parallel.id,
                                          VJ_WORKFLOW_CHILD_BRANCH, 4) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, outer_parallel.id,
                                          VJ_WORKFLOW_CHILD_BRANCH, 5) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, inner_parallel.id,
                                          VJ_WORKFLOW_CHILD_BRANCH, 6) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, inner_parallel.id,
                                          VJ_WORKFLOW_CHILD_BRANCH, 8) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, nested_retry.id,
                                          VJ_WORKFLOW_CHILD_BODY, 9) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowChoiceArm selected{0, false, nullptr, 0, 2, evaluate.id};
    const VjWorkflowChoiceArm otherwise{1, true, nullptr, 0, 7};
    assert(vj_workflow_ir_add_choice_arm(workflow, choose.id, &selected) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_choice_arm(workflow, choose.id, &otherwise) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Host original_host;
    VjWorkflowRuntimeCallbacks callbacks = callbacks_for(&original_host);
    callbacks.durable_retry = true;
    VjWorkflowRuntime* original = vj_workflow_runtime_create(workflow, &callbacks);
    assert(original != nullptr);
    assert(vj_workflow_runtime_run(original) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_runtime_pending_suspension_count(original) == 2);
    std::vector<VjWorkflowPendingSuspension> pending_suspensions(2);
    for (size_t index = 0; index < pending_suspensions.size(); ++index) {
        assert(vj_workflow_runtime_pending_suspension_at(
            original, index, &pending_suspensions[index]));
        assert(pending_suspensions[index].operation_id == wait.id ||
               pending_suspensions[index].operation_id == inner_wait.id);
    }
    VjWorkflowChoiceSnapshot* snapshot =
        vj_workflow_runtime_snapshot_choice_suspension(original);
    assert(snapshot != nullptr);
    const size_t size = vj_workflow_choice_snapshot_serialized_size(snapshot);
    assert(size > 0);
    std::vector<uint8_t> bytes(size);
    assert(vj_workflow_choice_snapshot_serialize(snapshot, bytes.data(), bytes.size()));
    vj_workflow_choice_snapshot_destroy(snapshot);
    snapshot = vj_workflow_choice_snapshot_deserialize(bytes.data(), bytes.size());
    assert(snapshot != nullptr);
    vj_workflow_runtime_destroy(original);

    Host recovered_host;
    VjWorkflowRuntimeCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    recovered_callbacks.durable_retry = true;
    VjWorkflowRuntime* recovered = vj_workflow_runtime_restore_choice_suspension(
        workflow, &recovered_callbacks, snapshot);
    assert(recovered != nullptr);
    assert(vj_workflow_runtime_resume_suspension(
        recovered, pending_suspensions[0].suspension_id));
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_runtime_resume_suspension(
        recovered, pending_suspensions[1].suspension_id));
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(recovered_host.choice_evaluations == 0);
    assert(recovered_host.executed_tasks.empty());
    vj_workflow_choice_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(recovered);
    vj_workflow_ir_destroy(workflow);
}

void test_race_snapshot_retry_nested_parallel_scopes() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId id = 1; id <= 9; ++id) {
        assert(vj_workflow_ir_add_block(workflow, id) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec race{500, VJ_WORKFLOW_OPERATION_RACE,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0,
        VJ_WORKFLOW_RACE_MODE_FIRST_SUCCESS};
    const VjWorkflowOperationSpec first = operation(501, VJ_WORKFLOW_OPERATION_TASK, "first");
    const VjWorkflowOperationSpec second = operation(502, VJ_WORKFLOW_OPERATION_TASK, "second");
    const VjWorkflowOperationSpec retry{503, VJ_WORKFLOW_OPERATION_RETRY,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 3};
    const VjWorkflowOperationSpec outer_parallel{504, VJ_WORKFLOW_OPERATION_PARALLEL,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 0};
    const VjWorkflowOperationSpec inner_parallel{505, VJ_WORKFLOW_OPERATION_PARALLEL,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 0};
    const VjWorkflowOperationSpec wait = operation(506, VJ_WORKFLOW_OPERATION_WAIT,
                                                   "nested-race-wait");
    const VjWorkflowOperationSpec branch_task = operation(507, VJ_WORKFLOW_OPERATION_TASK,
                                                          "outer-race-branch");
    const VjWorkflowOperationSpec inner_wait = operation(508, VJ_WORKFLOW_OPERATION_WAIT,
                                                         "nested-race-wait-2");
    const VjWorkflowOperationSpec nested_retry{509, VJ_WORKFLOW_OPERATION_RETRY,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 2};
    for (const VjWorkflowOperationSpec* spec : {&race, &first, &second, &retry, &outer_parallel,
                                                 &inner_parallel, &wait, &branch_task, &inner_wait,
                                                 &nested_retry}) {
        assert(vj_workflow_ir_add_operation(workflow, spec) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_append_operation(workflow, 1, race.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, retry.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, first.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, second.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 4, outer_parallel.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 5, nested_retry.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 6, wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 7, branch_task.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 8, inner_wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 9, inner_parallel.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, race.id, VJ_WORKFLOW_CHILD_BRANCH, 2) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, race.id, VJ_WORKFLOW_CHILD_BRANCH, 3) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, retry.id, VJ_WORKFLOW_CHILD_BODY, 4) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, outer_parallel.id,
                                          VJ_WORKFLOW_CHILD_BRANCH, 5) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, outer_parallel.id,
                                          VJ_WORKFLOW_CHILD_BRANCH, 7) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, inner_parallel.id,
                                          VJ_WORKFLOW_CHILD_BRANCH, 6) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, inner_parallel.id,
                                          VJ_WORKFLOW_CHILD_BRANCH, 8) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, nested_retry.id,
                                          VJ_WORKFLOW_CHILD_BODY, 9) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Host original_host;
    VjWorkflowRuntimeCallbacks callbacks = callbacks_for(&original_host);
    callbacks.durable_retry = true;
    VjWorkflowRuntime* original = vj_workflow_runtime_create(workflow, &callbacks);
    assert(original != nullptr);
    assert(vj_workflow_runtime_run(original) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_runtime_pending_suspension_count(original) == 2);
    std::vector<VjWorkflowPendingSuspension> pending_suspensions(2);
    for (size_t index = 0; index < pending_suspensions.size(); ++index) {
        assert(vj_workflow_runtime_pending_suspension_at(
            original, index, &pending_suspensions[index]));
        assert(pending_suspensions[index].operation_id == wait.id ||
               pending_suspensions[index].operation_id == inner_wait.id);
    }
    uint32_t selected_child = UINT32_MAX;
    assert(vj_workflow_runtime_selected_race(original, race.id, &selected_child) &&
           selected_child < 2);
    VjWorkflowRaceSnapshot* snapshot = vj_workflow_runtime_snapshot_race_suspension(original);
    assert(snapshot != nullptr);
    const size_t size = vj_workflow_race_snapshot_serialized_size(snapshot);
    assert(size > 0);
    std::vector<uint8_t> bytes(size);
    assert(vj_workflow_race_snapshot_serialize(snapshot, bytes.data(), bytes.size()));
    vj_workflow_race_snapshot_destroy(snapshot);
    snapshot = vj_workflow_race_snapshot_deserialize(bytes.data(), bytes.size());
    assert(snapshot != nullptr);
    vj_workflow_runtime_destroy(original);

    Host recovered_host;
    VjWorkflowRuntimeCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    recovered_callbacks.durable_retry = true;
    VjWorkflowRuntime* recovered = vj_workflow_runtime_restore_race_suspension(
        workflow, &recovered_callbacks, snapshot);
    assert(recovered != nullptr);
    assert(vj_workflow_runtime_resume_suspension(
        recovered, pending_suspensions[0].suspension_id));
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_runtime_resume_suspension(
        recovered, pending_suspensions[1].suspension_id));
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(recovered_host.executed_tasks.empty());
    vj_workflow_race_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(recovered);
    vj_workflow_ir_destroy(workflow);
}

void test_race_snapshot_retry_for_each_scope() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId id = 1; id <= 5; ++id) {
        assert(vj_workflow_ir_add_block(workflow, id) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec race{290, VJ_WORKFLOW_OPERATION_RACE,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0,
        VJ_WORKFLOW_RACE_MODE_FIRST_SUCCESS};
    const VjWorkflowOperationSpec first = operation(291, VJ_WORKFLOW_OPERATION_TASK, "first");
    const VjWorkflowOperationSpec second = operation(292, VJ_WORKFLOW_OPERATION_TASK, "second");
    const VjWorkflowOperationSpec retry{293, VJ_WORKFLOW_OPERATION_RETRY,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 3};
    const VjWorkflowOperationSpec foreach_operation{294, VJ_WORKFLOW_OPERATION_FOR_EACH,
        VjWorkflowSourceLocation{1, 1, 1, 1}, "retryItems", 10, 2};
    const VjWorkflowOperationSpec wait = operation(295, VJ_WORKFLOW_OPERATION_WAIT, "foreach-wait");
    const VjWorkflowOperationSpec after = operation(296, VJ_WORKFLOW_OPERATION_TASK, "foreach-after");
    for (const VjWorkflowOperationSpec* spec : {&race, &first, &second, &retry,
                                                 &foreach_operation, &wait, &after}) {
        assert(vj_workflow_ir_add_operation(workflow, spec) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_append_operation(workflow, 1, race.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, retry.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, first.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, second.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 4, foreach_operation.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 5, wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 5, after.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, race.id, VJ_WORKFLOW_CHILD_BRANCH, 2) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, race.id, VJ_WORKFLOW_CHILD_BRANCH, 3) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, retry.id, VJ_WORKFLOW_CHILD_BODY, 4) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, foreach_operation.id, VJ_WORKFLOW_CHILD_BODY, 5) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Host original_host;
    VjWorkflowRuntimeCallbacks callbacks = callbacks_for(&original_host);
    callbacks.durable_retry = true;
    callbacks.enumerate_for_each = enumerate_retry_for_each;
    VjWorkflowRuntime* original = vj_workflow_runtime_create(workflow, &callbacks);
    assert(original != nullptr);
    const VjWorkflowRuntimeStatus initial_status = vj_workflow_runtime_run(original);
    assert(initial_status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_runtime_pending_suspension_count(original) == 2);
    std::vector<VjWorkflowPendingSuspension> pending_suspensions(2);
    for (size_t index = 0; index < pending_suspensions.size(); ++index) {
        assert(vj_workflow_runtime_pending_suspension_at(
            original, index, &pending_suspensions[index]));
        assert(pending_suspensions[index].operation_id == wait.id);
    }
    VjWorkflowRaceSnapshot* snapshot = vj_workflow_runtime_snapshot_race_suspension(original);
    assert(snapshot != nullptr);
    const size_t size = vj_workflow_race_snapshot_serialized_size(snapshot);
    assert(size > 0);
    std::vector<uint8_t> bytes(size);
    assert(vj_workflow_race_snapshot_serialize(snapshot, bytes.data(), bytes.size()));
    vj_workflow_race_snapshot_destroy(snapshot);
    snapshot = vj_workflow_race_snapshot_deserialize(bytes.data(), bytes.size());
    assert(snapshot != nullptr);
    vj_workflow_runtime_destroy(original);

    Host recovered_host;
    VjWorkflowRuntimeCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    recovered_callbacks.durable_retry = true;
    recovered_callbacks.enumerate_for_each = enumerate_retry_for_each;
    VjWorkflowRuntime* recovered = vj_workflow_runtime_restore_race_suspension(
        workflow, &recovered_callbacks, snapshot);
    assert(recovered != nullptr);
    assert(vj_workflow_runtime_resume_suspension(
        recovered, pending_suspensions[0].suspension_id));
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_runtime_resume_suspension(
        recovered, pending_suspensions[1].suspension_id));
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(recovered_host.executed_tasks.size() == 2 &&
           recovered_host.executed_tasks[0] == "foreach-after" &&
           recovered_host.executed_tasks[1] == "foreach-after");
    vj_workflow_race_snapshot_destroy(snapshot);
    vj_workflow_runtime_destroy(recovered);
    vj_workflow_ir_destroy(workflow);
}

int main() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    assert(vj_workflow_ir_add_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec wait = operation(11, VJ_WORKFLOW_OPERATION_WAIT, "approval");
    const VjWorkflowOperationSpec after_wait = operation(12, VJ_WORKFLOW_OPERATION_TASK, "afterWait");
    assert(vj_workflow_ir_add_operation(workflow, &wait) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &after_wait) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, after_wait.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Host original_host;
    VjWorkflowRuntimeCallbacks const original_callbacks = callbacks_for(&original_host);
    VjWorkflowRuntime* original = vj_workflow_runtime_create(workflow, &original_callbacks);
    assert(original != nullptr);
    assert(vj_workflow_runtime_run(original) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(original_host.registered_waits.size() == 1 && original_host.registered_waits[0] == wait.id);

    VjWorkflowRuntimeSnapshot snapshot{};
    assert(vj_workflow_runtime_snapshot_root_suspension(original, &snapshot));
    assert(snapshot.abi_version == VJ_WORKFLOW_RUNTIME_SNAPSHOT_ABI_VERSION);
    assert(snapshot.block_id == 1 && snapshot.next_operation_index == 0);
    assert(snapshot.pending_suspension.kind == VJ_WORKFLOW_SUSPENSION_WAIT);
    assert(snapshot.pending_suspension.operation_id == wait.id);
    assert(snapshot.pending_suspension.suspension_id != 0);
    vj_workflow_runtime_destroy(original);

    Host recovered_host;
    VjWorkflowRuntimeCallbacks const recovered_callbacks = callbacks_for(&recovered_host);
    VjWorkflowRuntime* recovered =
        vj_workflow_runtime_restore_root_suspension(workflow, &recovered_callbacks, &snapshot);
    assert(recovered != nullptr);
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(recovered_host.registered_waits.empty());
    assert(!vj_workflow_runtime_resume_suspension(recovered, snapshot.pending_suspension.suspension_id + 1));
    assert(vj_workflow_runtime_resume_suspension(recovered, snapshot.pending_suspension.suspension_id));
    assert(vj_workflow_runtime_status(recovered) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(recovered_host.executed_tasks.size() == 1);
    assert(recovered_host.executed_tasks[0] == "afterWait");
    assert(!vj_workflow_runtime_snapshot_root_suspension(recovered, &snapshot));

    VjWorkflowRuntimeSnapshot invalid_snapshot = snapshot;
    invalid_snapshot.pending_suspension.kind = VJ_WORKFLOW_SUSPENSION_NONE;
    assert(vj_workflow_runtime_restore_root_suspension(workflow, &recovered_callbacks, &invalid_snapshot) == nullptr);
    vj_workflow_runtime_destroy(recovered);
    vj_workflow_ir_destroy(workflow);
    test_map_result_snapshot();
    test_mid_map_snapshot();
    test_choice_snapshot();
    test_choice_snapshot_try_scope();
    test_race_snapshot_try_scope();
    test_choice_snapshot_timeout_scope();
    test_race_snapshot_timeout_scope();
    test_choice_snapshot_retry_scope();
    test_race_snapshot_retry_scope();
    test_choice_snapshot_retry_mixed_collection_scopes();
    test_race_snapshot_retry_mixed_collection_scopes();
    test_choice_snapshot_retry_nested_parallel_scopes();
    test_race_snapshot_retry_nested_parallel_scopes();
    test_race_snapshot_retry_for_each_scope();
    test_race_snapshot();
    return 0;
}
