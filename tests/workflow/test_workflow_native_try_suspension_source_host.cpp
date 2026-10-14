#include "vj/workflow_native.hpp"
#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host {
    std::vector<std::string> calls;
    std::vector<VjWorkflowOperationId> waits;
    std::vector<VjWorkflowOperationId> cancelled_waits;
    bool fail_explode = false;
};

bool register_wait(void* raw, const VjWorkflowOperationSpec* operation,
                   const VjWorkflowExecutionContext* /*execution*/) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr) return false;
    host->waits.push_back(operation->id);
    return true;
}

void cancel_wait(void* raw, VjWorkflowOperationId operation_id) {
    static_cast<Host*>(raw)->cancelled_waits.push_back(operation_id);
}

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || activity == nullptr || arguments != nullptr ||
        argument_count != 0 || out_result != nullptr || !activity->host_bound) return false;
    host->calls.emplace_back(operation->binding, operation->binding_length);
    return !(host->fail_explode && operation->binding_length == 7 &&
             std::string(operation->binding, operation->binding_length) == "explode");
}
} // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr);
    Host host;
    host.fail_explode = true;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.register_wait = register_wait;
    callbacks.cancel_wait = cancel_wait;
    callbacks.execute_activity = execute_activity;
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_native_instance_start(instance).status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_native_instance_pending_suspension(instance, &pending));
    assert(host.waits.size() == 1 && host.calls.empty());
    assert(vj_workflow_native_instance_resume_suspension(instance, pending.suspension_id).status ==
           VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert((host.calls ==
            std::vector<std::string>{"explode", "recoverRuntime", "cleanup"}));
    vj_workflow_native_instance_destroy(instance);

    const char* database_path = "/tmp/vj-workflow-native-try-replay.sqlite";
    std::remove(database_path);
    Host snapshot_host;
    snapshot_host.fail_explode = true;
    VjWorkflowHostCallbacks snapshot_callbacks = callbacks;
    snapshot_callbacks.context = &snapshot_host;
    VjWorkflowNativeInstance* snapshot_instance =
        vj_workflow_native_instance_create(program, 1, &snapshot_callbacks);
    assert(snapshot_instance != nullptr &&
           vj_workflow_native_instance_start(snapshot_instance).status ==
               VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowTrySnapshot* try_snapshot =
        vj_workflow_native_instance_snapshot_try(snapshot_instance);
    assert(try_snapshot != nullptr);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr && vj_workflow_state_store_save_try_snapshot(
        store, "try-replay", 41, try_snapshot));
    vj_workflow_try_snapshot_destroy(try_snapshot);
    vj_workflow_native_instance_destroy(snapshot_instance);
    vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr);
    uint64_t snapshot_generation = 0;
    try_snapshot = vj_workflow_state_store_load_try_snapshot(
        store, "try-replay", &snapshot_generation);
    assert(try_snapshot != nullptr && snapshot_generation == 41);
    Host restored_host;
    restored_host.fail_explode = true;
    VjWorkflowHostCallbacks restored_callbacks = callbacks;
    restored_callbacks.context = &restored_host;
    VjWorkflowNativeInstance* restored_instance =
        vj_workflow_native_instance_create(program, 1, &restored_callbacks);
    assert(restored_instance != nullptr &&
           vj_workflow_native_instance_restore_try(restored_instance, try_snapshot));
    vj_workflow_try_snapshot_destroy(try_snapshot);
    VjWorkflowPendingSuspension restored_pending{};
    assert(vj_workflow_native_instance_pending_suspension(restored_instance,
                                                           &restored_pending));
    assert(vj_workflow_native_instance_resume_suspension(
               restored_instance, restored_pending.suspension_id)
               .status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert((restored_host.calls ==
            std::vector<std::string>{"explode", "recoverRuntime", "cleanup"}));
    assert(vj_workflow_state_store_complete_try_snapshot(
        store, "try-replay", 41, VJ_WORKFLOW_RUNTIME_SUCCEEDED, 42));
    vj_workflow_native_instance_destroy(restored_instance);
    vj_workflow_state_store_close(store);
    std::remove(database_path);

    Host cancelled_host;
    VjWorkflowHostCallbacks cancelled_callbacks = callbacks;
    cancelled_callbacks.context = &cancelled_host;
    instance = vj_workflow_native_instance_create(program, 1, &cancelled_callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_native_instance_start(instance).status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_native_instance_cancel(instance).status == VJ_WORKFLOW_RUNTIME_CANCELLED);
    assert(cancelled_host.waits.size() == 1 &&
           cancelled_host.cancelled_waits == cancelled_host.waits);
    assert(cancelled_host.calls.empty());
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
