#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>

int main() {
    const char* path = "/tmp/vj-workflow-idempotency-result.sqlite";
    std::remove(path);
    std::remove((std::string(path) + "-wal").c_str());
    std::remove((std::string(path) + "-shm").c_str());
    VjWorkflowStateStore* store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    assert(vj_workflow_state_store_claim_idempotency_result(
               store, "workflow-result", "release:42") == VJ_WORKFLOW_IDEMPOTENCY_CLAIMED);
    const uint8_t payload[] = "{\"receipt\":\"ok\"}";
    constexpr size_t payload_size = sizeof(payload) - 1;
    assert(vj_workflow_state_store_save_idempotency_result(
        store, "workflow-result", "release:42",
        VJ_WORKFLOW_IDEMPOTENCY_RESULT_SUCCEEDED, payload, payload_size));
    assert(!vj_workflow_state_store_save_idempotency_result(
        store, "workflow-result", "release:42",
        VJ_WORKFLOW_IDEMPOTENCY_RESULT_FAILED, payload, payload_size));
    VjWorkflowIdempotencyResultOutcome outcome = VJ_WORKFLOW_IDEMPOTENCY_RESULT_FAILED;
    assert(vj_workflow_state_store_idempotency_result_size(
               store, "workflow-result", "release:42", &outcome) == payload_size &&
           outcome == VJ_WORKFLOW_IDEMPOTENCY_RESULT_SUCCEEDED);
    vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    uint8_t loaded[sizeof(payload)]{};
    outcome = VJ_WORKFLOW_IDEMPOTENCY_RESULT_FAILED;
    assert(vj_workflow_state_store_load_idempotency_result(
        store, "workflow-result", "release:42", &outcome, loaded, sizeof(loaded)) &&
           outcome == VJ_WORKFLOW_IDEMPOTENCY_RESULT_SUCCEEDED &&
           std::memcmp(loaded, payload, payload_size) == 0);
    assert(!vj_workflow_state_store_load_idempotency_result(
        store, "workflow-result", "release:42", &outcome, loaded, payload_size - 1));
    assert(vj_workflow_state_store_idempotency_audit_record_count(
               store, "workflow-result", "release:42") == 2);
    VjWorkflowIdempotencyAuditRecord audit{};
    assert(vj_workflow_state_store_idempotency_audit_record_at(
               store, "workflow-result", "release:42", 1, &audit) &&
           audit.transition == VJ_WORKFLOW_IDEMPOTENCY_AUDIT_RESULT_SAVED);
    vj_workflow_state_store_close(store);
    std::remove(path);
    std::remove((std::string(path) + "-wal").c_str());
    std::remove((std::string(path) + "-shm").c_str());
    return 0;
}
