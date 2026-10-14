#include "vj/workflow_native.hpp"
#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <cstdio>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host {
    VjWorkflowStateStore* store = nullptr;
    uint64_t record_calls = 0;
    uint64_t unstable_calls = 0;
    uint64_t result_records = 0;
    uint64_t result_loads = 0;
};

VjWorkflowRuntimeIdempotencyClaimResult claim(
    void* raw, const VjWorkflowOperationSpec* operation,
    const VjWorkflowExecutionContext* /*execution*/) {
    auto* host = static_cast<Host*>(raw);
    assert(host != nullptr && host->store != nullptr && operation != nullptr &&
           operation->binding_length == std::strlen("release:retry-once") &&
           std::memcmp(operation->binding, "release:retry-once", operation->binding_length) == 0);
    const VjWorkflowIdempotencyClaimResult result =
        vj_workflow_state_store_claim_idempotency_result(
            host->store, "workflow-native-retry-once", operation->binding);
    return result == VJ_WORKFLOW_IDEMPOTENCY_CLAIMED
               ? VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_CLAIMED
           : result == VJ_WORKFLOW_IDEMPOTENCY_DUPLICATE
               ? VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_DUPLICATE
               : VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_CLAIM_ERROR;
}

bool record_result(void* raw, const VjWorkflowOperationSpec* operation,
                  const VjWorkflowExecutionContext* /*execution*/,
                  VjWorkflowRuntimeIdempotencyResultOutcome outcome,
                  const VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw);
    assert(host != nullptr && host->store != nullptr && operation != nullptr && result == nullptr);
    ++host->result_records;
    const VjWorkflowIdempotencyResultOutcome stored_outcome =
        outcome == VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_RESULT_SUCCEEDED
            ? VJ_WORKFLOW_IDEMPOTENCY_RESULT_SUCCEEDED
            : VJ_WORKFLOW_IDEMPOTENCY_RESULT_FAILED;
    return vj_workflow_state_store_save_idempotency_result(
        host->store, "workflow-native-retry-once", operation->binding, stored_outcome, nullptr, 0);
}

bool load_result(void* raw, const VjWorkflowOperationSpec* operation,
                const VjWorkflowExecutionContext* /*execution*/,
                VjWorkflowRuntimeIdempotencyResultOutcome* out_outcome,
                VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(raw);
    assert(host != nullptr && host->store != nullptr && operation != nullptr &&
           out_outcome != nullptr && out_result != nullptr);
    *out_result = VjWorkflowArgumentSpec{};
    out_result->kind = VJ_WORKFLOW_ARGUMENT_NULL;
    ++host->result_loads;
    VjWorkflowIdempotencyResultOutcome stored_outcome{};
    if (vj_workflow_state_store_idempotency_result_size(
            host->store, "workflow-native-retry-once", operation->binding, &stored_outcome) != 0) {
        return false;
    }
    if (!vj_workflow_state_store_load_idempotency_result(
            host->store, "workflow-native-retry-once", operation->binding,
            &stored_outcome, nullptr, 0)) {
        return false;
    }
    *out_outcome = stored_outcome == VJ_WORKFLOW_IDEMPOTENCY_RESULT_SUCCEEDED
        ? VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_RESULT_SUCCEEDED
        : VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_RESULT_FAILED;
    return true;
}

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(raw);
    assert(host != nullptr && operation != nullptr && activity != nullptr &&
           arguments == nullptr && argument_count == 0 && out_result == nullptr &&
           activity->host_bound);
    if (operation->binding_length == std::strlen("record") &&
        std::memcmp(operation->binding, "record", operation->binding_length) == 0) {
        ++host->record_calls;
        return true;
    }
    assert(operation->binding_length == std::strlen("unstable") &&
           std::memcmp(operation->binding, "unstable", operation->binding_length) == 0);
    ++host->unstable_calls;
    return host->unstable_calls >= 2;
}
} // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr);
    const char* store_path = "/tmp/vj-workflow-native-retry-once.sqlite";
    std::remove(store_path);
    Host host;
    host.store = vj_workflow_state_store_open(store_path);
    assert(host.store != nullptr);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.claim_idempotency = claim;
    callbacks.record_idempotency_result = record_result;
    callbacks.load_idempotency_result = load_result;
    callbacks.execute_activity = execute_activity;
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_native_instance_start(instance).status ==
           VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(host.record_calls == 1 && host.unstable_calls == 2);
    assert(host.result_records == 1 && host.result_loads == 1);
    assert(vj_workflow_state_store_idempotency_audit_record_count(
               host.store, "workflow-native-retry-once", "release:retry-once") == 3);
    vj_workflow_native_instance_destroy(instance);
    vj_workflow_state_store_close(host.store);
    return 0;
}
