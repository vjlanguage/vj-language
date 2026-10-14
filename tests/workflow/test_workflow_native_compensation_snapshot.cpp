#include "vj/workflow_native.hpp"
#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host {
    std::vector<std::string> calls;
};

bool register_wait(void*, const VjWorkflowOperationSpec* operation,
                  const VjWorkflowExecutionContext*) {
    return operation != nullptr && operation->kind == VJ_WORKFLOW_OPERATION_WAIT;
}

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || activity == nullptr ||
        arguments != nullptr || argument_count != 0 || out_result != nullptr ||
        !activity->host_bound || operation->binding == nullptr) return false;
    host->calls.emplace_back(operation->binding, operation->binding_length);
    return host->calls.back() != "explode";
}
}  // namespace

int main() {
    const char* database_path = "/tmp/vj-workflow-native-compensation.sqlite";
    std::remove(database_path);
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION);

    Host first;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &first;
    callbacks.register_wait = register_wait;
    callbacks.execute_activity = execute_activity;
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_native_instance_start(instance).status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_native_instance_pending_suspension(instance, &pending));
    VjWorkflowCompensationSnapshot* snapshot =
        vj_workflow_native_instance_snapshot_compensation(instance);
    assert(snapshot != nullptr);

    VjWorkflowStateStore* store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr);
    assert(vj_workflow_state_store_save_compensation_snapshot(
        store, "native-compensation-instance", 21, snapshot));
    vj_workflow_compensation_snapshot_destroy(snapshot);
    vj_workflow_native_instance_destroy(instance);
    vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr);
    uint64_t generation = 0;
    snapshot = vj_workflow_state_store_load_compensation_snapshot(
        store, "native-compensation-instance", &generation);
    assert(snapshot != nullptr && generation == 21);

    Host recovered;
    callbacks.context = &recovered;
    instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_native_instance_restore_compensation(instance, snapshot));
    vj_workflow_compensation_snapshot_destroy(snapshot);
    assert(vj_workflow_native_instance_resume_suspension(instance, pending.suspension_id).status ==
           VJ_WORKFLOW_RUNTIME_FAILED);
    assert((first.calls == std::vector<std::string>{"prepare"}));
    assert((recovered.calls == std::vector<std::string>{"explode", "undo"}));

    vj_workflow_native_instance_destroy(instance);
    vj_workflow_state_store_close(store);
    std::remove(database_path);
    return 0;
}
