#include "vj/workflow.hpp"
#include "vj/workflow_runtime.hpp"
#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

namespace {

struct Host {
    VjWorkflowStateStore* store = nullptr;
    uint64_t effect_calls = 0;
};

VjWorkflowRuntimeIdempotencyClaimResult claim_once(
    void* raw_context, const VjWorkflowOperationSpec* operation,
    const VjWorkflowExecutionContext*) {
    auto* host = static_cast<Host*>(raw_context);
    assert(host != nullptr && host->store != nullptr && operation != nullptr);
    const VjWorkflowIdempotencyClaimResult result =
        vj_workflow_state_store_claim_idempotency_result(
            host->store, "workflow-once-recovery", operation->binding);
    return result == VJ_WORKFLOW_IDEMPOTENCY_CLAIMED
        ? VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_CLAIMED
        : result == VJ_WORKFLOW_IDEMPOTENCY_DUPLICATE
            ? VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_DUPLICATE
            : VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_CLAIM_ERROR;
}

bool execute_effect(void* raw_context, const VjWorkflowOperationSpec* operation,
                    const VjWorkflowExecutionContext*) {
    auto* host = static_cast<Host*>(raw_context);
    assert(host != nullptr && operation != nullptr);
    ++host->effect_calls;
    return true;
}

bool load_recovered_result(
    void* raw_context, const VjWorkflowOperationSpec* operation,
    const VjWorkflowExecutionContext*,
    VjWorkflowRuntimeIdempotencyResultOutcome* out_outcome,
    VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(raw_context);
    assert(host != nullptr && host->store != nullptr && operation != nullptr &&
           out_outcome != nullptr && out_result != nullptr);
    *out_result = VjWorkflowArgumentSpec{};
    out_result->kind = VJ_WORKFLOW_ARGUMENT_NULL;
    VjWorkflowIdempotencyResultOutcome stored_outcome{};
    const size_t payload_size = vj_workflow_state_store_idempotency_result_size(
        host->store, "workflow-once-recovery", operation->binding, &stored_outcome);
    if (payload_size == 0) return false;
    std::vector<uint8_t> payload(payload_size);
    if (!vj_workflow_state_store_load_idempotency_result(
            host->store, "workflow-once-recovery", operation->binding,
            &stored_outcome, payload.data(), payload.size())) {
        return false;
    }
    *out_outcome = stored_outcome == VJ_WORKFLOW_IDEMPOTENCY_RESULT_SUCCEEDED
        ? VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_RESULT_SUCCEEDED
        : VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_RESULT_FAILED;
    return true;
}

VjWorkflowIr* create_workflow() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    assert(vj_workflow_ir_add_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_block(workflow, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    static const VjWorkflowOperationSpec once{
        11, VJ_WORKFLOW_OPERATION_ONCE,
        VjWorkflowSourceLocation{1, 1, 1, 1}, "release:recovery", 16, 0};
    static const VjWorkflowOperationSpec effect{
        12, VJ_WORKFLOW_OPERATION_TASK,
        VjWorkflowSourceLocation{2, 1, 2, 1}, "externalEffect", 14, 0};
    assert(vj_workflow_ir_add_operation(workflow, &once) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_operation(workflow, &effect) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, once.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, effect.id) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(
               workflow, once.id, VJ_WORKFLOW_CHILD_BODY, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);
    return workflow;
}

VjWorkflowRuntimeCallbacks callbacks_for(Host* host, bool explicit_recovery) {
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.claim_idempotency = claim_once;
    callbacks.execute_task = execute_effect;
    callbacks.context = host;
    if (explicit_recovery) callbacks.load_idempotency_result = load_recovered_result;
    return callbacks;
}

} // namespace

// NOLINTNEXTLINE(bugprone-exception-escape): standalone test entry.
int main() {
    const char* path = "/tmp/vj-workflow-once-external-recovery.sqlite";
    std::remove(path);
    std::remove((std::string(path) + "-wal").c_str());
    std::remove((std::string(path) + "-shm").c_str());

    VjWorkflowStateStore* store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    VjWorkflowIr* workflow = create_workflow();
    Host host{store, 0};

    VjWorkflowRuntimeCallbacks first_callbacks = callbacks_for(&host, false);
    VjWorkflowRuntime* first = vj_workflow_runtime_create(workflow, &first_callbacks);
    assert(first != nullptr && vj_workflow_runtime_run(first) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(host.effect_calls == 1);
    vj_workflow_runtime_destroy(first);

    // A committed claim without a result is not permission to silently skip
    // the external effect. It fails closed and never executes the body again.
    VjWorkflowRuntimeCallbacks unresolved_callbacks = callbacks_for(&host, false);
    VjWorkflowRuntime* unresolved =
        vj_workflow_runtime_create(workflow, &unresolved_callbacks);
    assert(unresolved != nullptr &&
           vj_workflow_runtime_run(unresolved) == VJ_WORKFLOW_RUNTIME_FAILED);
    assert(host.effect_calls == 1);
    vj_workflow_runtime_destroy(unresolved);

    // The host resolves the in-flight effect explicitly by persisting a
    // result; only then may a duplicate replay complete successfully.
    assert(vj_workflow_state_store_save_idempotency_result(
        store, "workflow-once-recovery", "release:recovery",
        VJ_WORKFLOW_IDEMPOTENCY_RESULT_SUCCEEDED,
        reinterpret_cast<const uint8_t*>("receipt:ok"), 10));
    VjWorkflowRuntimeCallbacks recovery_callbacks = callbacks_for(&host, true);
    VjWorkflowRuntime* recovered =
        vj_workflow_runtime_create(workflow, &recovery_callbacks);
    assert(recovered != nullptr &&
           vj_workflow_runtime_run(recovered) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(host.effect_calls == 1);
    vj_workflow_runtime_destroy(recovered);

    vj_workflow_ir_destroy(workflow);
    vj_workflow_state_store_close(store);
    std::remove(path);
    std::remove((std::string(path) + "-wal").c_str());
    std::remove((std::string(path) + "-shm").c_str());
    return 0;
}
