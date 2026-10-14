#include "vj/workflow.hpp"
#include "vj/workflow_runtime.hpp"

#include <cassert>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

namespace {

struct Context {
    bool fail_tasks = false;
    std::vector<std::string> tasks;
    std::vector<VjWorkflowOperationId> waits;
    std::vector<uint32_t> cancelled_children;
    std::mutex mutex;
};

VjWorkflowOperationSpec operation(VjWorkflowOperationId id,
                                  VjWorkflowOperationKind kind,
                                  const char* binding = nullptr) {
    return VjWorkflowOperationSpec{
        id, kind, VjWorkflowSourceLocation{1, 1, 1, 1}, binding,
        binding == nullptr ? 0 : std::strlen(binding), 0, nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
}

bool execute_task(void* raw, const VjWorkflowOperationSpec* operation_spec,
                  const VjWorkflowExecutionContext* /*execution_context*/) {
    Context* context = static_cast<Context*>(raw);
    std::lock_guard<std::mutex> const lock(context->mutex);
    context->tasks.emplace_back(operation_spec->binding, operation_spec->binding_length);
    return !context->fail_tasks;
}

bool request_join_child_cancel(void* raw, const VjWorkflowOperationSpec* /*operation_spec*/,
                               uint32_t child_index,
                               const VjWorkflowExecutionContext* /*execution_context*/) {
    Context* context = static_cast<Context*>(raw);
    std::lock_guard<std::mutex> const lock(context->mutex);
    context->cancelled_children.push_back(child_index);
    return true;
}

bool register_wait(void* raw, const VjWorkflowOperationSpec* operation_spec,
                   const VjWorkflowExecutionContext* /*execution_context*/) {
    Context* context = static_cast<Context*>(raw);
    std::lock_guard<std::mutex> const lock(context->mutex);
    context->waits.push_back(operation_spec->id);
    return true;
}

void cancel_wait(void* /*raw*/, VjWorkflowOperationId /*operation_id*/) {}

void add_block(VjWorkflowIr* workflow, VjWorkflowBlockId block_id) {
    assert(vj_workflow_ir_add_block(workflow, block_id) == VJ_WORKFLOW_IR_OK);
}

void add_operation(VjWorkflowIr* workflow, const VjWorkflowOperationSpec& operation_spec,
                   VjWorkflowBlockId block_id) {
    assert(vj_workflow_ir_add_operation(workflow, &operation_spec) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, block_id, operation_spec.id) ==
           VJ_WORKFLOW_IR_OK);
}

VjWorkflowIr* make_workflow() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId block_id = 1; block_id <= 4; ++block_id) {
        add_block(workflow, block_id);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    VjWorkflowOperationSpec join = operation(10, VJ_WORKFLOW_OPERATION_JOIN);
    join.numeric_value = VJ_WORKFLOW_JOIN_MODE_ANY;
    add_operation(workflow, join, 1);
    add_operation(workflow, operation(11, VJ_WORKFLOW_OPERATION_TASK, "primary"), 2);
    add_operation(workflow, operation(12, VJ_WORKFLOW_OPERATION_TASK, "fallback"), 3);
    add_operation(workflow, operation(13, VJ_WORKFLOW_OPERATION_TASK, "last"), 4);
    for (VjWorkflowBlockId block_id = 2; block_id <= 4; ++block_id) {
        assert(vj_workflow_ir_add_child_block(workflow, 10, VJ_WORKFLOW_CHILD_BRANCH,
                                              block_id) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);
    return workflow;
}

VjWorkflowRuntimeCallbacks callbacks_for(Context* context) {
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.execute_task = execute_task;
    callbacks.max_worker_count = 1;
    callbacks.context = context;
    callbacks.request_join_child_cancel = request_join_child_cancel;
    return callbacks;
}

VjWorkflowIr* make_suspended_workflow() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId block_id = 1; block_id <= 3; ++block_id) {
        add_block(workflow, block_id);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    VjWorkflowOperationSpec join = operation(20, VJ_WORKFLOW_OPERATION_JOIN);
    join.numeric_value = VJ_WORKFLOW_JOIN_MODE_ANY;
    add_operation(workflow, join, 1);
    add_operation(workflow, operation(21, VJ_WORKFLOW_OPERATION_WAIT, "approval"), 2);
    add_operation(workflow, operation(22, VJ_WORKFLOW_OPERATION_WAIT, "fallback"), 3);
    assert(vj_workflow_ir_add_child_block(workflow, 20, VJ_WORKFLOW_CHILD_BRANCH, 2) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 20, VJ_WORKFLOW_CHILD_BRANCH, 3) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);
    return workflow;
}

void test_first_terminal_success() {
    VjWorkflowIr* workflow = make_workflow();
    Context context;
    VjWorkflowRuntimeCallbacks callbacks = callbacks_for(&context);
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr);
    assert(vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert((context.tasks == std::vector<std::string>{"primary"}));
    assert((context.cancelled_children == std::vector<uint32_t>{1, 2}));
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_ir_destroy(workflow);
}

void test_first_terminal_failure() {
    VjWorkflowIr* workflow = make_workflow();
    Context context;
    context.fail_tasks = true;
    VjWorkflowRuntimeCallbacks callbacks = callbacks_for(&context);
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr);
    assert(vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_FAILED);
    assert((context.tasks == std::vector<std::string>{"primary"}));
    assert((context.cancelled_children == std::vector<uint32_t>{1, 2}));
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_ir_destroy(workflow);
}

void test_first_terminal_after_suspension() {
    VjWorkflowIr* workflow = make_suspended_workflow();
    Context context;
    VjWorkflowRuntimeCallbacks callbacks = callbacks_for(&context);
    callbacks.register_wait = register_wait;
    callbacks.cancel_wait = cancel_wait;
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr);
    assert(vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert((context.waits == std::vector<VjWorkflowOperationId>{21, 22}));
    assert(vj_workflow_runtime_resume_suspension(runtime, 1));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert((context.tasks == std::vector<std::string>{}));
    assert((context.cancelled_children == std::vector<uint32_t>{1}));
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_ir_destroy(workflow);
}

} // namespace

int main() {
    test_first_terminal_success();
    test_first_terminal_failure();
    test_first_terminal_after_suspension();
    return 0;
}
