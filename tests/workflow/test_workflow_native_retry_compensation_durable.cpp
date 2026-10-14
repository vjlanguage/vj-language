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
    VjWorkflowOperationId retry_operation_id = VJ_WORKFLOW_INVALID_ID;
    std::vector<uint64_t> scheduled_attempts;
};

bool register_wait(void* /*raw*/, const VjWorkflowOperationSpec* /*operation*/,
                   const VjWorkflowExecutionContext* /*execution*/) {
    return true;
}

bool schedule_retry(void* raw, const VjWorkflowOperationSpec* operation,
                    const VjWorkflowExecutionContext* /*execution*/, uint64_t attempt) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || attempt == 0) return false;
    host->retry_operation_id = operation->id;
    host->scheduled_attempts.push_back(attempt);
    return true;
}

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || activity == nullptr ||
        arguments != nullptr || argument_count != 0 || out_result != nullptr ||
        !activity->host_bound) return false;
    host->calls.emplace_back(operation->binding, operation->binding_length);
    return host->calls.back() != "explode";
}
}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr);
    const char* database_path = "/tmp/vj-workflow-native-retry-compensation-durable.sqlite";
    std::remove(database_path);

    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.register_wait = register_wait;
    callbacks.schedule_retry = schedule_retry;
    callbacks.execute_activity = execute_activity;
    callbacks.durable_retry = true;

    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_native_instance_start(instance).status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_native_instance_pending_suspension(instance, &pending));
    VjWorkflowRetrySnapshot* snapshot = vj_workflow_native_instance_snapshot_retry(instance);
    assert(snapshot != nullptr);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr);
    const VjWorkflowDurableRetry retry_record{1, 1, 2, 100};
    assert(vj_workflow_state_store_save_retry_snapshot(
        store, "native-durable-retry-compensation", 9, &retry_record, snapshot));
    vj_workflow_retry_snapshot_destroy(snapshot);
    vj_workflow_native_instance_destroy(instance);
    vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr);
    uint64_t generation = 0;
    snapshot = vj_workflow_state_store_load_retry_snapshot(
        store, "native-durable-retry-compensation", &generation);
    assert(snapshot != nullptr && generation == 9);
    VjWorkflowNativeInstance* recovered = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(recovered != nullptr && vj_workflow_native_instance_restore_retry(recovered, snapshot));
    vj_workflow_retry_snapshot_destroy(snapshot);
    vj_workflow_state_store_close(store);

    assert(vj_workflow_native_instance_resume_suspension(recovered, pending.suspension_id).status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(host.scheduled_attempts == std::vector<uint64_t>{1});
    assert(vj_workflow_native_instance_resume_retry(recovered, host.retry_operation_id).status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension second{};
    assert(vj_workflow_native_instance_pending_suspension(recovered, &second));
    assert(vj_workflow_native_instance_resume_suspension(recovered, second.suspension_id).status ==
           VJ_WORKFLOW_RUNTIME_FAILED);
    assert((host.calls == std::vector<std::string>{
        "prepare", "explode", "prepare", "explode", "undo", "undo"}));
    vj_workflow_native_instance_destroy(recovered);
    std::remove(database_path);
    return 0;
}
