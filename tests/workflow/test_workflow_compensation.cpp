#include "vj/workflow.hpp"
#include "vj/workflow_runtime.hpp"

#include <cassert>
#include <vector>

namespace {
struct Host {
    std::vector<VjWorkflowOperationId> calls;
    std::vector<VjWorkflowOperationId> compensations;
    bool fail_latest_compensation = false;
};
bool task(void* raw, const VjWorkflowOperationSpec* operation,
          const VjWorkflowExecutionContext* /*unused*/) {
    Host* host = static_cast<Host*>(raw);
    host->calls.push_back(operation->id);
    return operation->id != 2 && (!host->fail_latest_compensation || operation->id != 5);
}
void audit_transition(void* raw, VjWorkflowRuntimeTransition transition,
                      VjWorkflowOperationId operation_id) {
    if (transition == VJ_WORKFLOW_RUNTIME_TRANSITION_COMPENSATION_EXECUTED) {
        static_cast<Host*>(raw)->compensations.push_back(operation_id);
    }
}
}

// NOLINTNEXTLINE(bugprone-exception-escape): standalone test entry; uncaught exceptions terminate the test process.
int main() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    assert(vj_workflow_ir_add_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_block(workflow, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_block(workflow, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec forward{1, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "forward", 7, 0};
    const VjWorkflowOperationSpec failure{2, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "failure", 7, 0};
    const VjWorkflowOperationSpec compensate{3, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "compensate", 10, 0};
    const VjWorkflowOperationSpec second_forward{4, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "secondForward", 13, 0};
    const VjWorkflowOperationSpec second_compensate{5, VJ_WORKFLOW_OPERATION_TASK, {1, 1, 1, 1}, "secondCompensate", 16, 0};
    assert(vj_workflow_ir_add_operation(workflow, &forward) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &failure) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &compensate) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &second_forward) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &second_compensate) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, 1) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, 4) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, 5) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 1, VJ_WORKFLOW_CHILD_COMPENSATION, 2) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 4, VJ_WORKFLOW_CHILD_COMPENSATION, 3) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);
    Host host;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.execute_task = task;
    callbacks.audit_transition = audit_transition;
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr);
    assert(vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_FAILED);
    assert((host.calls == std::vector<VjWorkflowOperationId>{1, 4, 2, 5, 3}));
    assert((host.compensations == std::vector<VjWorkflowOperationId>{4, 1}));
    vj_workflow_runtime_destroy(runtime);

    Host compensation_failure;
    compensation_failure.fail_latest_compensation = true;
    callbacks.context = &compensation_failure;
    runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr);
    assert(vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_FAILED);
    assert((compensation_failure.calls ==
            std::vector<VjWorkflowOperationId>{1, 4, 2, 5, 3}));
    assert((compensation_failure.compensations ==
            std::vector<VjWorkflowOperationId>{1}));
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_ir_destroy(workflow);
    return 0;
}
