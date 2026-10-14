#include "vj/workflow_state_store.hpp"

#include <cassert>
#include <cstdio>
#include <string>

#include <sys/wait.h>
#include <unistd.h>

namespace {

const char* store_path() {
    return "/tmp/vj-workflow-idempotency-crash.sqlite";
}

void remove_store_files() {
    std::remove(store_path());
    std::remove((std::string(store_path()) + "-wal").c_str());
    std::remove((std::string(store_path()) + "-shm").c_str());
}

} // namespace

int main() {
    remove_store_files();
    const pid_t child = fork();
    assert(child >= 0);
    if (child == 0) {
        VjWorkflowStateStore* store = vj_workflow_state_store_open(store_path());
        assert(store != nullptr);
        assert(vj_workflow_state_store_claim_idempotency_result(
                   store, "workflow-crash", "release:42") ==
               VJ_WORKFLOW_IDEMPOTENCY_CLAIMED);
        // Deliberately skip the close path: the parent must verify SQLite WAL
        // recovery after an abrupt process termination.
        _exit(137);
    }

    int status = 0;
    assert(waitpid(child, &status, 0) == child);
    assert(WIFEXITED(status) && WEXITSTATUS(status) == 137);

    VjWorkflowStateStore* recovered = vj_workflow_state_store_open(store_path());
    assert(recovered != nullptr);
    assert(vj_workflow_state_store_claim_idempotency_result(
               recovered, "workflow-crash", "release:42") ==
           VJ_WORKFLOW_IDEMPOTENCY_DUPLICATE);
    assert(vj_workflow_state_store_idempotency_audit_record_count(
               recovered, "workflow-crash", "release:42") == 2);
    VjWorkflowIdempotencyAuditRecord audit{};
    assert(vj_workflow_state_store_idempotency_audit_record_at(
               recovered, "workflow-crash", "release:42", 0, &audit));
    assert(audit.transition == VJ_WORKFLOW_IDEMPOTENCY_AUDIT_CLAIMED);
    assert(vj_workflow_state_store_idempotency_audit_record_at(
               recovered, "workflow-crash", "release:42", 1, &audit));
    assert(audit.transition == VJ_WORKFLOW_IDEMPOTENCY_AUDIT_DUPLICATE_REJECTED);
    vj_workflow_state_store_close(recovered);
    remove_store_files();
    return 0;
}
