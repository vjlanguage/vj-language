#include "vj/workflow.hpp"

#include <cassert>
#include <cstdint>
#include <cstddef>

namespace {
VjWorkflowOperationSpec operation(VjWorkflowOperationId id, VjWorkflowOperationKind kind,
                                  const char* binding = nullptr, uint64_t numeric_value = 0) {
    size_t length = 0;
    while (binding != nullptr && binding[length] != '\0') ++length;
    return VjWorkflowOperationSpec{id, kind, {1, 1, 1, 1}, binding, length, numeric_value};
}

void add(VjWorkflowIr* workflow, const VjWorkflowOperationSpec& spec, VjWorkflowBlockId block) {
    assert(vj_workflow_ir_add_operation(workflow, &spec) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, block, spec.id) == VJ_WORKFLOW_IR_OK);
}

void assert_compensation_policy(VjWorkflowOperationKind owner_kind) {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    const VjWorkflowBlockId last_block = owner_kind == VJ_WORKFLOW_OPERATION_PARALLEL ? 4 : 3;
    for (VjWorkflowBlockId block = 1; block <= last_block; ++block) {
        assert(vj_workflow_ir_add_block(workflow, block) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec owner = operation(1, owner_kind, nullptr,
        owner_kind == VJ_WORKFLOW_OPERATION_RETRY ? 2 : 0);
    const VjWorkflowOperationSpec forward = operation(2, VJ_WORKFLOW_OPERATION_TASK, "forward");
    const VjWorkflowOperationSpec compensation = operation(3, VJ_WORKFLOW_OPERATION_TASK, "undo");
    const VjWorkflowOperationSpec sibling = operation(4, VJ_WORKFLOW_OPERATION_TASK, "sibling");
    add(workflow, owner, 1); add(workflow, forward, 2); add(workflow, compensation, 3);
    const VjWorkflowChildBlockRole owner_role = owner_kind == VJ_WORKFLOW_OPERATION_RETRY
        ? VJ_WORKFLOW_CHILD_BODY : VJ_WORKFLOW_CHILD_BRANCH;
    assert(vj_workflow_ir_add_child_block(workflow, 1, owner_role, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 2, VJ_WORKFLOW_CHILD_COMPENSATION, 3) ==
           VJ_WORKFLOW_IR_OK);
    if (owner_kind == VJ_WORKFLOW_OPERATION_PARALLEL) {
        add(workflow, sibling, 4);
        assert(vj_workflow_ir_add_child_block(workflow, 1, VJ_WORKFLOW_CHILD_BRANCH, 4) ==
               VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(workflow);
}
}

int main() {
    assert_compensation_policy(VJ_WORKFLOW_OPERATION_PARALLEL);
    assert_compensation_policy(VJ_WORKFLOW_OPERATION_RETRY);
    return 0;
}
