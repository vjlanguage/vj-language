#include "vj/workflow.hpp"
#include "vj/workflow_runtime.hpp"
#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {
struct Host {
    std::vector<VjWorkflowOperationId> waits;
    std::vector<VjWorkflowOperationId> timeouts;
    std::vector<VjWorkflowOperationId> cancelled_waits;
    std::vector<std::string> tasks;
};
bool enumerate(void* /*unused*/, const VjWorkflowOperationSpec* /*unused*/, uint64_t* count) {
    *count = 1;
    return true;
}
bool register_wait(void* raw, const VjWorkflowOperationSpec* op,
                   const VjWorkflowExecutionContext* /*unused*/) {
    static_cast<Host*>(raw)->waits.push_back(op->id); return true;
}
bool register_timeout(void* raw, const VjWorkflowOperationSpec* op,
                      const VjWorkflowExecutionContext* /*unused*/) {
    static_cast<Host*>(raw)->timeouts.push_back(op->id); return true;
}
void cancel_wait(void* raw, VjWorkflowOperationId id) { static_cast<Host*>(raw)->cancelled_waits.push_back(id); }
void cancel_timeout(void* /*unused*/, VjWorkflowOperationId /*unused*/) {}
bool task(void* raw, const VjWorkflowOperationSpec* op,
          const VjWorkflowExecutionContext* /*unused*/) {
    static_cast<Host*>(raw)->tasks.emplace_back(op->binding, op->binding_length); return true;
}
VjWorkflowRuntimeCallbacks callbacks_for(Host* host) {
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.enumerate_for_each = enumerate; callbacks.register_wait = register_wait;
    callbacks.register_timeout = register_timeout; callbacks.cancel_wait = cancel_wait;
    callbacks.cancel_timeout = cancel_timeout; callbacks.execute_task = task; callbacks.context = host;
    return callbacks;
}
VjWorkflowOperationSpec op(uint64_t id, VjWorkflowOperationKind kind, const char* binding = nullptr,
                           uint64_t numeric = 0) {
    return VjWorkflowOperationSpec{id, kind, {1, 1, 1, 1}, binding,
        binding == nullptr ? 0 : std::strlen(binding), numeric};
}
void add(VjWorkflowIr* workflow, const VjWorkflowOperationSpec& spec, uint64_t block) {
    assert(vj_workflow_ir_add_operation(workflow, &spec) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, block, spec.id) == VJ_WORKFLOW_IR_OK);
}
} // namespace

int main() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (uint64_t block = 1; block <= 4; ++block) assert(vj_workflow_ir_add_block(workflow, block) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    add(workflow, op(1, VJ_WORKFLOW_OPERATION_FOR_EACH, "items", 1), 1);
    add(workflow, op(2, VJ_WORKFLOW_OPERATION_TIMEOUT, nullptr, 1000), 2);
    add(workflow, op(3, VJ_WORKFLOW_OPERATION_WAIT, "timedWait"), 3);
    add(workflow, op(4, VJ_WORKFLOW_OPERATION_TASK, "timedOut"), 4);
    assert(vj_workflow_ir_add_child_block(workflow, 1, VJ_WORKFLOW_CHILD_BODY, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 2, VJ_WORKFLOW_CHILD_BODY, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 2, VJ_WORKFLOW_CHILD_TIMEOUT, 4) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Host original;
    VjWorkflowRuntimeCallbacks const callbacks = callbacks_for(&original);
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr && vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(original.timeouts.size() == 1 && original.timeouts[0] == 2);
    VjWorkflowForEachSnapshot* snapshot = vj_workflow_runtime_snapshot_for_each_suspension(runtime);
    assert(snapshot != nullptr);
    const char* path = "/tmp/vj-workflow-for-each-timeout.sqlite";
    std::remove(path);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(path);
    assert(store != nullptr && vj_workflow_state_store_save_for_each_snapshot(store, "for-each-timeout", 37, snapshot));
    vj_workflow_for_each_snapshot_destroy(snapshot); vj_workflow_runtime_destroy(runtime); vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(path); assert(store != nullptr);
    uint64_t generation = 0;
    snapshot = vj_workflow_state_store_load_for_each_snapshot(store, "for-each-timeout", &generation);
    assert(snapshot != nullptr && generation == 37);
    Host recovered;
    VjWorkflowRuntimeCallbacks const recovered_callbacks = callbacks_for(&recovered);
    runtime = vj_workflow_runtime_restore_for_each_suspension(workflow, &recovered_callbacks, snapshot);
    vj_workflow_for_each_snapshot_destroy(snapshot);
    assert(runtime != nullptr && recovered.waits.empty() && recovered.timeouts.empty());
    assert(vj_workflow_runtime_expire_timeout(runtime, 2));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(recovered.cancelled_waits.size() == 1 && recovered.cancelled_waits[0] == 3);
    assert(recovered.tasks.size() == 1 && recovered.tasks[0] == "timedOut");
    vj_workflow_runtime_destroy(runtime); vj_workflow_state_store_close(store); std::remove(path);
    vj_workflow_ir_destroy(workflow);
    return 0;
}
