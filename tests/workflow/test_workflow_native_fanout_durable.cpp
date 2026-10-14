#include "vj/workflow_native.hpp"
#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    uint64_t resolved_count = 0;
    uint64_t activity_count = 0;
    std::vector<VjWorkflowOperationId> waits;
    std::vector<int64_t> processed;
};

bool enumerate(void* raw_context, const VjWorkflowOperationSpec* operation,
               uint64_t* item_count) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || item_count == nullptr ||
        operation->kind != VJ_WORKFLOW_OPERATION_FOR_EACH ||
        operation->binding_length != std::strlen("records") ||
        std::memcmp(operation->binding, "records", operation->binding_length) != 0) {
        return false;
    }
    *item_count = 3;
    return true;
}

bool resolve_item(void* raw_context, const VjWorkflowOperationSpec* operation,
                  uint64_t iteration_index, VjWorkflowArgumentSpec* out_item) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || out_item == nullptr ||
        operation->kind != VJ_WORKFLOW_OPERATION_TASK || iteration_index >= 3) return false;
    *out_item = VjWorkflowArgumentSpec{};
    out_item->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    out_item->integer_value = static_cast<int64_t>(iteration_index + 41);
    ++host->resolved_count;
    return true;
}

bool register_wait(void* raw_context, const VjWorkflowOperationSpec* operation,
                   const VjWorkflowExecutionContext*) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr) return false;
    host->waits.push_back(operation->id);
    return true;
}

bool execute_activity(void* raw_context, const VjWorkflowOperationSpec*,
                      const VjWorkflowActivitySpec*,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || arguments == nullptr || argument_count != 1 || result != nullptr ||
        arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
    host->processed.push_back(arguments[0].integer_value);
    ++host->activity_count;
    return true;
}

VjWorkflowHostCallbacks callbacks_for(Host* host) {
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = host;
    callbacks.enumerate_for_each = enumerate;
    callbacks.resolve_for_each_item = resolve_item;
    callbacks.register_wait = register_wait;
    callbacks.execute_activity = execute_activity;
    return callbacks;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr);
    const char* path = "/tmp/vj-workflow-native-fanout-durable.sqlite";
    std::remove(path);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(path);
    assert(store != nullptr);

    Host first_host;
    VjWorkflowHostCallbacks first_callbacks = callbacks_for(&first_host);
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &first_callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_native_instance_start(instance).status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_native_instance_pending_suspension(instance, &pending));
    const VjWorkflowOperationId wait_operation = pending.operation_id;
    VjWorkflowForEachSnapshot* snapshot =
        vj_workflow_native_instance_snapshot_for_each(instance);
    assert(snapshot != nullptr);
    assert(vj_workflow_state_store_save_for_each_snapshot(
        store, "native-fanout", 11, snapshot));
    vj_workflow_for_each_snapshot_destroy(snapshot);
    vj_workflow_native_instance_destroy(instance);

    uint64_t generation = 0;
    snapshot = vj_workflow_state_store_load_for_each_snapshot(store, "native-fanout", &generation);
    assert(snapshot != nullptr && generation == 11);
    Host recovered_host;
    VjWorkflowHostCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    VjWorkflowNativeInstance* recovered =
        vj_workflow_native_instance_create(program, 1, &recovered_callbacks);
    assert(recovered != nullptr);
    assert(vj_workflow_native_instance_restore_for_each(recovered, snapshot));
    vj_workflow_for_each_snapshot_destroy(snapshot);
    for (size_t index = 0; index < 3; ++index) {
        assert(vj_workflow_native_instance_pending_suspension(recovered, &pending));
        assert(pending.operation_id == wait_operation);
        const VjWorkflowNativeExecutionResult result =
            vj_workflow_native_instance_resume_suspension(recovered, pending.suspension_id);
        if (index + 1 < 3) assert(result.status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
        else assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    }
    assert(recovered_host.processed == std::vector<int64_t>({41, 42, 43}));
    assert(recovered_host.resolved_count == 3 && recovered_host.activity_count == 3);
    vj_workflow_native_instance_destroy(recovered);
    vj_workflow_state_store_close(store);
    std::remove(path);
    return 0;
}
