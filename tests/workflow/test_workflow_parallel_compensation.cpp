#include "vj/workflow.hpp"
#include "vj/workflow_runtime.hpp"

#include <cassert>
#include <mutex>
#include <string>
#include <vector>

namespace {
struct Host {
    std::mutex mutex;
    std::vector<VjWorkflowOperationId> calls;
};

bool task(void* raw, const VjWorkflowOperationSpec* operation,
          const VjWorkflowExecutionContext*) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr) return false;
    {
        std::lock_guard<std::mutex> lock(host->mutex);
        host->calls.push_back(operation->id);
    }
    return operation->id != 3;
}

VjWorkflowIr* workflow() {
    VjWorkflowIr* ir = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(ir != nullptr);
    for (VjWorkflowBlockId block = 1; block <= 6; ++block) {
        assert(vj_workflow_ir_add_block(ir, block) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_set_root_block(ir, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec parallel{
        10, VJ_WORKFLOW_OPERATION_PARALLEL, {1, 1, 1, 1}, nullptr, 0, 0,
        nullptr, 0, 0, VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    const VjWorkflowOperationSpec prepare_a{
        1, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "prepareA", 8, 0,
        nullptr, 0, 0, VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    const VjWorkflowOperationSpec prepare_b{
        2, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "prepareB", 8, 0,
        nullptr, 0, 0, VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    const VjWorkflowOperationSpec explode{
        3, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "explode", 7, 0,
        nullptr, 0, 0, VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    const VjWorkflowOperationSpec undo_a{
        4, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "undoA", 5, 0,
        nullptr, 0, 0, VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    const VjWorkflowOperationSpec undo_b{
        5, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "undoB", 5, 0,
        nullptr, 0, 0, VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    for (const VjWorkflowOperationSpec* operation :
         {&parallel, &prepare_a, &prepare_b, &explode, &undo_a, &undo_b}) {
        assert(vj_workflow_ir_add_operation(ir, operation) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_append_operation(ir, 1, parallel.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(ir, 2, prepare_a.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(ir, 3, prepare_b.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(ir, 4, explode.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(ir, 5, undo_a.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(ir, 6, undo_b.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(ir, prepare_a.id,
                                          VJ_WORKFLOW_CHILD_COMPENSATION, 5) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(ir, prepare_b.id,
                                          VJ_WORKFLOW_CHILD_COMPENSATION, 6) == VJ_WORKFLOW_IR_OK);
    for (const VjWorkflowBlockId child : {2u, 3u, 4u}) {
        assert(vj_workflow_ir_add_child_block(ir, parallel.id,
                                              VJ_WORKFLOW_CHILD_BRANCH, child) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_validate(ir).error == VJ_WORKFLOW_IR_OK);
    return ir;
}
}  // namespace

int main() {
    for (int iteration = 0; iteration < 20; ++iteration) {
        VjWorkflowIr* ir = workflow();
        Host host;
        VjWorkflowRuntimeCallbacks callbacks{};
        callbacks.context = &host;
        callbacks.execute_task = task;
        callbacks.max_worker_count = 3;
        VjWorkflowRuntime* runtime = vj_workflow_runtime_create(ir, &callbacks);
        assert(runtime != nullptr);
        assert(vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_FAILED);
        std::lock_guard<std::mutex> lock(host.mutex);
        assert(host.calls.size() == 5);
        assert(host.calls[3] == 5 && host.calls[4] == 4);
        vj_workflow_runtime_destroy(runtime);
        vj_workflow_ir_destroy(ir);
    }
    return 0;
}
