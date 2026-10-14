#include "../parser/llstar_test_helpers.h"
#include "vj/arena.hpp"
#include "vj/bytecode.hpp"
#include "vj/ir_builder.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/vm.hpp"
#include "vj/workflow_compiler.hpp"
#include "vj/workflow_state_store.hpp"
#include "vj/workflow_vm.hpp"

#include <cassert>
#include <algorithm>
#include <cstring>
#include <cstdio>
#include <string>
#include <vector>

namespace {
ASTProgram* parse(Arena* arena, const char* source) {
    LLStarParser* parser = llstar_parser_create(source, arena);
    assert(parser != nullptr);
    ASTProgram* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    assert(program != nullptr && !llstar_has_errors(parser));
    llstar_parser_destroy(parser);
    return program;
}

struct Host {
    std::vector<std::string> calls;
    std::vector<VjWorkflowOperationId> waits;
    std::vector<VjWorkflowOperationId> cancelled_waits;
    std::vector<VjWorkflowOperationId> timeouts;
    std::vector<VjWorkflowOperationId> cancelled_timeouts;
    uint64_t item_count = 1;
    VjWorkflowOperationId retry_operation_id = VJ_WORKFLOW_INVALID_ID;
    std::vector<uint64_t> scheduled_attempts;
};

bool register_wait(void* raw, const VjWorkflowOperationSpec* operation,
                   const VjWorkflowExecutionContext* /*execution*/) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr) return false;
    host->waits.push_back(operation->id);
    return true;
}

void cancel_wait(void* raw, VjWorkflowOperationId operation_id) {
    auto* host = static_cast<Host*>(raw);
    if (host != nullptr) host->cancelled_waits.push_back(operation_id);
}

bool register_timeout(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowExecutionContext* /*execution*/) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr) return false;
    host->timeouts.push_back(operation->id);
    return true;
}

void cancel_timeout(void* raw, VjWorkflowOperationId operation_id) {
    auto* host = static_cast<Host*>(raw);
    if (host != nullptr) host->cancelled_timeouts.push_back(operation_id);
}

bool enumerate_for_each(void* raw, const VjWorkflowOperationSpec* operation,
                        uint64_t* item_count) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || item_count == nullptr ||
        operation->kind != VJ_WORKFLOW_OPERATION_FOR_EACH) return false;
    *item_count = host->item_count;
    return true;
}

bool schedule_retry(void* raw, const VjWorkflowOperationSpec* operation,
                    const VjWorkflowExecutionContext* /*execution*/, uint64_t attempt) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || attempt == 0) return false;
    host->retry_operation_id = operation->id;
    host->scheduled_attempts.push_back(attempt);
    return true;
}

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || activity == nullptr ||
        arguments != nullptr || argument_count != 0 || out_result != nullptr ||
        !activity->host_bound) return false;
    host->calls.emplace_back(operation->binding, operation->binding_length);
    return host->calls.back() != "explode";
}
}  // namespace

int main() {
    const char* source =
        "activity prepare() effect external;\n"
        "activity undo() effect external;\n"
        "activity explode() effect external;\n"
        "func release() {\n"
        "  retry max 2:\n"
        "    prepare();\n"
        "    compensate:\n"
        "      undo();\n"
        "    explode();\n"
        "}\n"
        "func releaseDurable() {\n"
        "  retry max 2:\n"
        "    prepare();\n"
        "    compensate:\n"
        "      undo();\n"
        "    wait for \"approval\";\n"
        "    explode();\n"
        "}\n"
        "func releaseParallel() {\n"
        "  retry max 2:\n"
        "    parallel:\n"
        "      prepare();\n"
        "      explode();\n"
        "}\n"
        "func releaseParallelRetry() {\n"
        "  parallel:\n"
        "    retry max 2:\n"
        "      prepare();\n"
        "      explode();\n"
        "    prepare();\n"
        "}\n"
        "func releaseParallelRetrySuspension() {\n"
        "  parallel:\n"
        "    retry max 2:\n"
        "      wait for \"approval\";\n"
        "      explode();\n"
        "    prepare();\n"
        "}\n"
        "func releaseRetryTimeoutSuspension() {\n"
        "  retry max 2:\n"
        "    timeout 1000ms body:\n"
        "      wait for \"approval\";\n"
        "    onTimeout:\n"
        "      explode();\n"
        "}\n"
        "func releaseRetryCancellation() {\n"
        "  retry max 2:\n"
        "    wait for \"approval\";\n"
        "    explode();\n"
        "}\n"
        "activity timedOut() effect external;\n"
        "activity siblingDone() effect external;\n"
        "func releaseParallelTimeout() {\n"
        "  parallel:\n"
        "    timeout 1000ms body:\n"
        "      wait for \"slow\";\n"
        "    onTimeout:\n"
        "      timedOut();\n"
        "    wait for \"sibling\";\n"
        "  siblingDone();\n"
        "}\n"
        "func releaseForEachParallelRetrySuspension() {\n"
        "  foreach item in records:\n"
        "    parallel:\n"
        "      retry max 2:\n"
        "        wait for \"approval\";\n"
        "        explode();\n"
        "      prepare();\n"
        "}\n"
        "func releaseForEachRetrySuspension() {\n"
        "  foreach item in records:\n"
        "    retry max 2:\n"
        "      wait for \"approval\";\n"
        "      explode();\n"
        "}\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer) &&
           semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-retry-compensation");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.execute_activity = execute_activity;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_vm_instance_start(instance).workflow_status == VJ_WORKFLOW_RUNTIME_FAILED);
    assert((host.calls == std::vector<std::string>{
        "prepare", "explode", "prepare", "explode", "undo", "undo"}));
    vj_workflow_vm_instance_destroy(instance);

    VjWorkflowIr* durable_workflow = vj_workflow_compile_program(
        program, "releaseDurable", std::strlen("releaseDurable"), &compile_result);
    assert(durable_workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    Host durable_host;
    VjWorkflowHostCallbacks durable_callbacks{};
    durable_callbacks.context = &durable_host;
    durable_callbacks.register_wait = register_wait;
    durable_callbacks.schedule_retry = schedule_retry;
    durable_callbacks.execute_activity = execute_activity;
    durable_callbacks.durable_retry = true;
    VjWorkflowVmInstance* durable_instance =
        vj_workflow_vm_instance_create(vm, durable_workflow, 1, &durable_callbacks);
    assert(durable_instance != nullptr);
    assert(vj_workflow_vm_instance_start(durable_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_vm_instance_pending_suspension(durable_instance, &pending));
    VjWorkflowRetrySnapshot* snapshot =
        vj_workflow_vm_instance_snapshot_retry(durable_instance);
    assert(snapshot != nullptr);
    const char* database_path = "/tmp/vj-workflow-source-vm-retry-compensation-durable.sqlite";
    std::remove(database_path);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr);
    const VjWorkflowDurableRetry retry_record{1, 1, 2, 100};
    assert(vj_workflow_state_store_save_retry_snapshot(
        store, "source-vm-durable-retry-compensation", 9, &retry_record, snapshot));
    vj_workflow_retry_snapshot_destroy(snapshot);
    vj_workflow_vm_instance_destroy(durable_instance);
    vj_workflow_state_store_close(store);
    store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr);
    uint64_t generation = 0;
    snapshot = vj_workflow_state_store_load_retry_snapshot(
        store, "source-vm-durable-retry-compensation", &generation);
    assert(snapshot != nullptr && generation == 9);
    durable_instance = vj_workflow_vm_instance_create(vm, durable_workflow, 1, &durable_callbacks);
    assert(durable_instance != nullptr &&
           vj_workflow_vm_instance_restore_retry(durable_instance, snapshot));
    vj_workflow_retry_snapshot_destroy(snapshot);
    vj_workflow_state_store_close(store);
    assert(vj_workflow_vm_instance_resume_suspension(durable_instance, pending.suspension_id).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(durable_host.scheduled_attempts == std::vector<uint64_t>{1});
    assert(vj_workflow_vm_instance_resume_retry(
               durable_instance, durable_host.retry_operation_id).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension second{};
    assert(vj_workflow_vm_instance_pending_suspension(durable_instance, &second));
    assert(vj_workflow_vm_instance_resume_suspension(
               durable_instance, second.suspension_id).workflow_status ==
           VJ_WORKFLOW_RUNTIME_FAILED);
    assert((durable_host.calls == std::vector<std::string>{
        "prepare", "explode", "prepare", "explode", "undo", "undo"}));
    vj_workflow_vm_instance_destroy(durable_instance);
    vj_workflow_ir_destroy(durable_workflow);
    std::remove(database_path);

    VjWorkflowIr* retry_parallel_workflow = vj_workflow_compile_program(
        program, "releaseParallel", std::strlen("releaseParallel"), &compile_result);
    assert(retry_parallel_workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    Host retry_parallel_host;
    VjWorkflowHostCallbacks retry_parallel_callbacks{};
    retry_parallel_callbacks.context = &retry_parallel_host;
    retry_parallel_callbacks.execute_activity = execute_activity;
    VjWorkflowVmInstance* retry_parallel_instance = vj_workflow_vm_instance_create(
        vm, retry_parallel_workflow, 2, &retry_parallel_callbacks);
    assert(retry_parallel_instance != nullptr);
    assert(vj_workflow_vm_instance_start(retry_parallel_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_FAILED);
    assert((retry_parallel_host.calls == std::vector<std::string>{
        "prepare", "explode", "prepare", "explode"}));
    vj_workflow_vm_instance_destroy(retry_parallel_instance);
    vj_workflow_ir_destroy(retry_parallel_workflow);

    VjWorkflowIr* parallel_retry_workflow = vj_workflow_compile_program(
        program, "releaseParallelRetry", std::strlen("releaseParallelRetry"), &compile_result);
    assert(parallel_retry_workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    Host parallel_retry_host;
    VjWorkflowHostCallbacks parallel_retry_callbacks{};
    parallel_retry_callbacks.context = &parallel_retry_host;
    parallel_retry_callbacks.execute_activity = execute_activity;
    VjWorkflowVmInstance* parallel_retry_instance = vj_workflow_vm_instance_create(
        vm, parallel_retry_workflow, 2, &parallel_retry_callbacks);
    assert(parallel_retry_instance != nullptr);
    assert(vj_workflow_vm_instance_start(parallel_retry_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_FAILED);
    std::sort(parallel_retry_host.calls.begin(), parallel_retry_host.calls.end());
    assert((parallel_retry_host.calls == std::vector<std::string>{
        "explode", "explode", "prepare", "prepare", "prepare"}));
    vj_workflow_vm_instance_destroy(parallel_retry_instance);
    vj_workflow_ir_destroy(parallel_retry_workflow);

    VjWorkflowIr* parallel_retry_suspension_workflow = vj_workflow_compile_program(
        program, "releaseParallelRetrySuspension", std::strlen("releaseParallelRetrySuspension"),
        &compile_result);
    assert(parallel_retry_suspension_workflow != nullptr &&
           compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    Host parallel_retry_suspension_host;
    VjWorkflowHostCallbacks parallel_retry_suspension_callbacks{};
    parallel_retry_suspension_callbacks.context = &parallel_retry_suspension_host;
    parallel_retry_suspension_callbacks.register_wait = register_wait;
    parallel_retry_suspension_callbacks.cancel_wait = cancel_wait;
    parallel_retry_suspension_callbacks.schedule_retry = schedule_retry;
    parallel_retry_suspension_callbacks.execute_activity = execute_activity;
    VjWorkflowVmInstance* parallel_retry_suspension_instance = vj_workflow_vm_instance_create(
        vm, parallel_retry_suspension_workflow, 2, &parallel_retry_suspension_callbacks);
    assert(parallel_retry_suspension_instance != nullptr);
    assert(vj_workflow_vm_instance_start(parallel_retry_suspension_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension first_suspension{};
    assert(vj_workflow_vm_instance_pending_suspension(
        parallel_retry_suspension_instance, &first_suspension));
    assert(parallel_retry_suspension_host.waits.size() == 1);
    assert((parallel_retry_suspension_host.calls == std::vector<std::string>{"prepare"}));
    assert(vj_workflow_vm_instance_resume_suspension(
               parallel_retry_suspension_instance, first_suspension.suspension_id)
               .workflow_status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(parallel_retry_suspension_host.scheduled_attempts == std::vector<uint64_t>{1});
    assert(vj_workflow_vm_instance_resume_retry(
               parallel_retry_suspension_instance,
               parallel_retry_suspension_host.retry_operation_id)
               .workflow_status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension second_suspension{};
    assert(vj_workflow_vm_instance_pending_suspension(
        parallel_retry_suspension_instance, &second_suspension));
    assert(second_suspension.suspension_id != first_suspension.suspension_id);
    assert(vj_workflow_vm_instance_resume_suspension(
               parallel_retry_suspension_instance, second_suspension.suspension_id)
               .workflow_status == VJ_WORKFLOW_RUNTIME_FAILED);
    assert((parallel_retry_suspension_host.calls ==
            std::vector<std::string>{"prepare", "explode", "explode"}));
    vj_workflow_vm_instance_destroy(parallel_retry_suspension_instance);

    const char* nested_retry_state_path =
        "/tmp/vj-workflow-source-vm-parallel-retry.sqlite";
    std::remove(nested_retry_state_path);
    Host nested_retry_host;
    VjWorkflowHostCallbacks nested_retry_callbacks = parallel_retry_suspension_callbacks;
    nested_retry_callbacks.context = &nested_retry_host;
    nested_retry_callbacks.durable_retry = true;
    VjWorkflowVmInstance* nested_retry_instance = vj_workflow_vm_instance_create(
        vm, parallel_retry_suspension_workflow, 2, &nested_retry_callbacks);
    assert(nested_retry_instance != nullptr);
    assert(vj_workflow_vm_instance_start(nested_retry_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension nested_first{};
    assert(vj_workflow_vm_instance_pending_suspension(nested_retry_instance, &nested_first));
    VjWorkflowRetrySnapshot* nested_snapshot =
        vj_workflow_vm_instance_snapshot_retry(nested_retry_instance);
    assert(nested_snapshot != nullptr);
    VjWorkflowRetrySnapshotState nested_state{};
    assert(vj_workflow_retry_snapshot_state(nested_snapshot, &nested_state));
    VjWorkflowStateStore* nested_store = vj_workflow_state_store_open(nested_retry_state_path);
    assert(nested_store != nullptr);
    const VjWorkflowDurableRetry nested_record{
        nested_state.operation_id, nested_state.attempt, nested_state.max_attempts, 100};
    const size_t nested_payload_size = vj_workflow_retry_snapshot_serialized_size(nested_snapshot);
    std::vector<uint8_t> nested_payload(nested_payload_size);
    assert(nested_payload_size != 0);
    assert(vj_workflow_retry_snapshot_serialize(
        nested_snapshot, nested_payload.data(), nested_payload.size()));
    assert(vj_workflow_state_store_save_retry_snapshot(
        nested_store, "source-vm-parallel-retry", 13, &nested_record, nested_snapshot));
    vj_workflow_retry_snapshot_destroy(nested_snapshot);
    vj_workflow_vm_instance_destroy(nested_retry_instance);
    vj_workflow_state_store_close(nested_store);

    nested_store = vj_workflow_state_store_open(nested_retry_state_path);
    assert(nested_store != nullptr);
    uint64_t nested_generation = 0;
    nested_snapshot = vj_workflow_state_store_load_retry_snapshot(
        nested_store, "source-vm-parallel-retry", &nested_generation);
    assert(nested_snapshot != nullptr && nested_generation == 13);
    Host nested_recovered_host;
    VjWorkflowHostCallbacks nested_recovered_callbacks = nested_retry_callbacks;
    nested_recovered_callbacks.context = &nested_recovered_host;
    nested_retry_instance = vj_workflow_vm_instance_create(
        vm, parallel_retry_suspension_workflow, 2, &nested_recovered_callbacks);
    assert(nested_retry_instance != nullptr &&
           vj_workflow_vm_instance_restore_retry(nested_retry_instance, nested_snapshot));
    vj_workflow_retry_snapshot_destroy(nested_snapshot);
    vj_workflow_state_store_close(nested_store);
    assert(vj_workflow_vm_instance_resume_suspension(
               nested_retry_instance, nested_first.suspension_id)
               .workflow_status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(nested_recovered_host.scheduled_attempts == std::vector<uint64_t>{1});
    assert(vj_workflow_vm_instance_resume_retry(
               nested_retry_instance, nested_recovered_host.retry_operation_id)
               .workflow_status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension nested_second{};
    assert(vj_workflow_vm_instance_pending_suspension(nested_retry_instance, &nested_second));
    assert(vj_workflow_vm_instance_resume_suspension(
               nested_retry_instance, nested_second.suspension_id)
               .workflow_status == VJ_WORKFLOW_RUNTIME_FAILED);
    assert((nested_retry_host.calls == std::vector<std::string>{"prepare"}));
    assert((nested_recovered_host.calls == std::vector<std::string>{"explode", "explode"}));
    vj_workflow_vm_instance_destroy(nested_retry_instance);
    std::remove(nested_retry_state_path);

    VjWorkflowIr* for_each_retry_workflow = vj_workflow_compile_program(
        program, "releaseForEachRetrySuspension", std::strlen("releaseForEachRetrySuspension"),
        &compile_result);
    assert(for_each_retry_workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    const char* for_each_retry_state_path = "/tmp/vj-workflow-source-vm-foreach-retry.sqlite";
    std::remove(for_each_retry_state_path);
    Host for_each_retry_host;
    VjWorkflowHostCallbacks for_each_retry_callbacks = parallel_retry_suspension_callbacks;
    for_each_retry_callbacks.context = &for_each_retry_host;
    for_each_retry_callbacks.enumerate_for_each = enumerate_for_each;
    for_each_retry_callbacks.durable_retry = true;
    VjWorkflowVmInstance* for_each_retry_instance = vj_workflow_vm_instance_create(
        vm, for_each_retry_workflow, 1, &for_each_retry_callbacks);
    assert(for_each_retry_instance != nullptr);
    assert(vj_workflow_vm_instance_start(for_each_retry_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension for_each_first{};
    assert(vj_workflow_vm_instance_pending_suspension(for_each_retry_instance, &for_each_first));
    VjWorkflowRetrySnapshot* for_each_snapshot =
        vj_workflow_vm_instance_snapshot_retry(for_each_retry_instance);
    assert(for_each_snapshot != nullptr);
    VjWorkflowRetrySnapshotState for_each_state{};
    assert(vj_workflow_retry_snapshot_state(for_each_snapshot, &for_each_state));
    VjWorkflowStateStore* for_each_store = vj_workflow_state_store_open(for_each_retry_state_path);
    assert(for_each_store != nullptr);
    const VjWorkflowDurableRetry for_each_record{
        for_each_state.operation_id, for_each_state.attempt, for_each_state.max_attempts, 100};
    assert(vj_workflow_state_store_save_retry_snapshot(
        for_each_store, "source-vm-foreach-retry", 19, &for_each_record, for_each_snapshot));
    vj_workflow_retry_snapshot_destroy(for_each_snapshot);
    vj_workflow_vm_instance_destroy(for_each_retry_instance);
    vj_workflow_state_store_close(for_each_store);
    for_each_store = vj_workflow_state_store_open(for_each_retry_state_path);
    assert(for_each_store != nullptr);
    uint64_t for_each_generation = 0;
    for_each_snapshot = vj_workflow_state_store_load_retry_snapshot(
        for_each_store, "source-vm-foreach-retry", &for_each_generation);
    assert(for_each_snapshot != nullptr && for_each_generation == 19);
    Host for_each_recovered_host;
    VjWorkflowHostCallbacks for_each_recovered_callbacks = for_each_retry_callbacks;
    for_each_recovered_callbacks.context = &for_each_recovered_host;
    for_each_retry_instance = vj_workflow_vm_instance_create(
        vm, for_each_retry_workflow, 1, &for_each_recovered_callbacks);
    assert(for_each_retry_instance != nullptr &&
           vj_workflow_vm_instance_restore_retry(for_each_retry_instance, for_each_snapshot));
    vj_workflow_retry_snapshot_destroy(for_each_snapshot);
    vj_workflow_state_store_close(for_each_store);
    assert(vj_workflow_vm_instance_resume_suspension(
               for_each_retry_instance, for_each_first.suspension_id)
               .workflow_status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(for_each_recovered_host.scheduled_attempts == std::vector<uint64_t>{1});
    assert(vj_workflow_vm_instance_resume_retry(
               for_each_retry_instance, for_each_recovered_host.retry_operation_id)
               .workflow_status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension for_each_second{};
    assert(vj_workflow_vm_instance_pending_suspension(
        for_each_retry_instance, &for_each_second));
    assert(vj_workflow_vm_instance_resume_suspension(
               for_each_retry_instance, for_each_second.suspension_id)
               .workflow_status == VJ_WORKFLOW_RUNTIME_FAILED);
    assert(for_each_retry_host.calls.empty());
    assert((for_each_recovered_host.calls ==
            std::vector<std::string>{"explode", "explode"}));
    vj_workflow_vm_instance_destroy(for_each_retry_instance);

    Host cancelled_for_each_retry_host;
    VjWorkflowHostCallbacks cancelled_for_each_retry_callbacks = for_each_retry_callbacks;
    cancelled_for_each_retry_callbacks.context = &cancelled_for_each_retry_host;
    for_each_retry_instance = vj_workflow_vm_instance_create(
        vm, for_each_retry_workflow, 1, &cancelled_for_each_retry_callbacks);
    assert(for_each_retry_instance != nullptr);
    assert(vj_workflow_vm_instance_start(for_each_retry_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_vm_instance_cancel(for_each_retry_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_CANCELLED);
    assert(cancelled_for_each_retry_host.cancelled_waits.size() == 1);
    assert(cancelled_for_each_retry_host.scheduled_attempts.empty());
    assert(cancelled_for_each_retry_host.calls.empty());
    vj_workflow_vm_instance_destroy(for_each_retry_instance);
    vj_workflow_ir_destroy(for_each_retry_workflow);
    std::remove(for_each_retry_state_path);

    VjWorkflowIr* mixed_retry_workflow = vj_workflow_compile_program(
        program, "releaseForEachParallelRetrySuspension",
        std::strlen("releaseForEachParallelRetrySuspension"), &compile_result);
    assert(mixed_retry_workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    const char* mixed_retry_state_path = "/tmp/vj-workflow-source-vm-mixed-retry.sqlite";
    std::remove(mixed_retry_state_path);
    Host mixed_retry_host;
    VjWorkflowHostCallbacks mixed_retry_callbacks = parallel_retry_suspension_callbacks;
    mixed_retry_callbacks.context = &mixed_retry_host;
    mixed_retry_callbacks.enumerate_for_each = enumerate_for_each;
    mixed_retry_callbacks.durable_retry = true;
    VjWorkflowVmInstance* mixed_retry_instance = vj_workflow_vm_instance_create(
        vm, mixed_retry_workflow, 1, &mixed_retry_callbacks);
    assert(mixed_retry_instance != nullptr);
    assert(vj_workflow_vm_instance_start(mixed_retry_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension mixed_first{};
    assert(vj_workflow_vm_instance_pending_suspension(mixed_retry_instance, &mixed_first));
    assert((mixed_retry_host.calls == std::vector<std::string>{"prepare"}));
    VjWorkflowRetrySnapshot* mixed_snapshot =
        vj_workflow_vm_instance_snapshot_retry(mixed_retry_instance);
    assert(mixed_snapshot != nullptr);
    VjWorkflowRetrySnapshotState mixed_state{};
    assert(vj_workflow_retry_snapshot_state(mixed_snapshot, &mixed_state));
    VjWorkflowStateStore* mixed_store = vj_workflow_state_store_open(mixed_retry_state_path);
    assert(mixed_store != nullptr);
    const VjWorkflowDurableRetry mixed_record{
        mixed_state.operation_id, mixed_state.attempt, mixed_state.max_attempts, 100};
    assert(vj_workflow_state_store_save_retry_snapshot(
        mixed_store, "source-vm-mixed-retry", 29, &mixed_record, mixed_snapshot));
    vj_workflow_retry_snapshot_destroy(mixed_snapshot);
    vj_workflow_vm_instance_destroy(mixed_retry_instance);
    vj_workflow_state_store_close(mixed_store);
    mixed_store = vj_workflow_state_store_open(mixed_retry_state_path);
    assert(mixed_store != nullptr);
    uint64_t mixed_generation = 0;
    mixed_snapshot = vj_workflow_state_store_load_retry_snapshot(
        mixed_store, "source-vm-mixed-retry", &mixed_generation);
    assert(mixed_snapshot != nullptr && mixed_generation == 29);
    Host mixed_recovered_host;
    VjWorkflowHostCallbacks mixed_recovered_callbacks = mixed_retry_callbacks;
    mixed_recovered_callbacks.context = &mixed_recovered_host;
    mixed_retry_instance = vj_workflow_vm_instance_create(
        vm, mixed_retry_workflow, 1, &mixed_recovered_callbacks);
    assert(mixed_retry_instance != nullptr &&
           vj_workflow_vm_instance_restore_retry(mixed_retry_instance, mixed_snapshot));
    vj_workflow_retry_snapshot_destroy(mixed_snapshot);
    vj_workflow_state_store_close(mixed_store);
    assert(vj_workflow_vm_instance_resume_suspension(
               mixed_retry_instance, mixed_first.suspension_id)
               .workflow_status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(mixed_recovered_host.scheduled_attempts == std::vector<uint64_t>{1});
    assert(vj_workflow_vm_instance_resume_retry(
               mixed_retry_instance, mixed_recovered_host.retry_operation_id)
               .workflow_status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension mixed_second{};
    assert(vj_workflow_vm_instance_pending_suspension(mixed_retry_instance, &mixed_second));
    assert(vj_workflow_vm_instance_resume_suspension(
               mixed_retry_instance, mixed_second.suspension_id)
               .workflow_status == VJ_WORKFLOW_RUNTIME_FAILED);
    assert((mixed_recovered_host.calls == std::vector<std::string>{"explode", "explode"}));
    vj_workflow_vm_instance_destroy(mixed_retry_instance);
    vj_workflow_ir_destroy(mixed_retry_workflow);
    std::remove(mixed_retry_state_path);

    VjWorkflowIr* retry_timeout_workflow = vj_workflow_compile_program(
        program, "releaseRetryTimeoutSuspension", std::strlen("releaseRetryTimeoutSuspension"),
        &compile_result);
    assert(retry_timeout_workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    const char* retry_timeout_state_path = "/tmp/vj-workflow-source-vm-retry-timeout.sqlite";
    std::remove(retry_timeout_state_path);
    Host retry_timeout_host;
    VjWorkflowHostCallbacks retry_timeout_callbacks = parallel_retry_suspension_callbacks;
    retry_timeout_callbacks.context = &retry_timeout_host;
    retry_timeout_callbacks.register_timeout = register_timeout;
    retry_timeout_callbacks.cancel_timeout = cancel_timeout;
    retry_timeout_callbacks.durable_retry = true;
    VjWorkflowVmInstance* retry_timeout_instance = vj_workflow_vm_instance_create(
        vm, retry_timeout_workflow, 1, &retry_timeout_callbacks);
    assert(retry_timeout_instance != nullptr);
    assert(vj_workflow_vm_instance_start(retry_timeout_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension retry_timeout_first{};
    assert(vj_workflow_vm_instance_pending_suspension(
        retry_timeout_instance, &retry_timeout_first));
    assert(retry_timeout_host.timeouts.size() == 1);
    const VjWorkflowOperationId timeout_operation = retry_timeout_host.timeouts.front();
    VjWorkflowRetrySnapshot* retry_timeout_snapshot =
        vj_workflow_vm_instance_snapshot_retry(retry_timeout_instance);
    assert(retry_timeout_snapshot != nullptr);
    VjWorkflowRetrySnapshotState retry_timeout_state{};
    assert(vj_workflow_retry_snapshot_state(retry_timeout_snapshot, &retry_timeout_state));
    VjWorkflowStateStore* retry_timeout_store =
        vj_workflow_state_store_open(retry_timeout_state_path);
    assert(retry_timeout_store != nullptr);
    const VjWorkflowDurableRetry retry_timeout_record{
        retry_timeout_state.operation_id, retry_timeout_state.attempt,
        retry_timeout_state.max_attempts, 100};
    assert(vj_workflow_state_store_save_retry_snapshot(
        retry_timeout_store, "source-vm-retry-timeout", 37, &retry_timeout_record,
        retry_timeout_snapshot));
    vj_workflow_retry_snapshot_destroy(retry_timeout_snapshot);
    vj_workflow_vm_instance_destroy(retry_timeout_instance);
    vj_workflow_state_store_close(retry_timeout_store);
    retry_timeout_store = vj_workflow_state_store_open(retry_timeout_state_path);
    assert(retry_timeout_store != nullptr);
    uint64_t retry_timeout_generation = 0;
    retry_timeout_snapshot = vj_workflow_state_store_load_retry_snapshot(
        retry_timeout_store, "source-vm-retry-timeout", &retry_timeout_generation);
    assert(retry_timeout_snapshot != nullptr && retry_timeout_generation == 37);
    Host retry_timeout_recovered_host;
    VjWorkflowHostCallbacks retry_timeout_recovered_callbacks = retry_timeout_callbacks;
    retry_timeout_recovered_callbacks.context = &retry_timeout_recovered_host;
    retry_timeout_instance = vj_workflow_vm_instance_create(
        vm, retry_timeout_workflow, 1, &retry_timeout_recovered_callbacks);
    assert(retry_timeout_instance != nullptr &&
           vj_workflow_vm_instance_restore_retry(
               retry_timeout_instance, retry_timeout_snapshot));
    vj_workflow_retry_snapshot_destroy(retry_timeout_snapshot);
    vj_workflow_state_store_close(retry_timeout_store);
    assert(vj_workflow_vm_instance_expire_timeout(
               retry_timeout_instance, timeout_operation)
               .workflow_status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(retry_timeout_recovered_host.calls == std::vector<std::string>{"explode"});
    assert(retry_timeout_recovered_host.scheduled_attempts == std::vector<uint64_t>{1});
    assert(vj_workflow_vm_instance_resume_retry(
               retry_timeout_instance, retry_timeout_recovered_host.retry_operation_id)
               .workflow_status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(retry_timeout_host.timeouts.size() == 1);
    assert(retry_timeout_recovered_host.timeouts.size() == 1);
    assert(retry_timeout_recovered_host.timeouts.front() == timeout_operation);
    assert(vj_workflow_vm_instance_expire_timeout(
               retry_timeout_instance, retry_timeout_recovered_host.timeouts.back())
               .workflow_status == VJ_WORKFLOW_RUNTIME_FAILED);
    assert((retry_timeout_recovered_host.calls ==
            std::vector<std::string>{"explode", "explode"}));
    vj_workflow_vm_instance_destroy(retry_timeout_instance);
    vj_workflow_ir_destroy(retry_timeout_workflow);
    std::remove(retry_timeout_state_path);

    Host cancelled_retry_timeout_host;
    VjWorkflowHostCallbacks cancelled_retry_timeout_callbacks = retry_timeout_callbacks;
    cancelled_retry_timeout_callbacks.context = &cancelled_retry_timeout_host;
    retry_timeout_workflow = vj_workflow_compile_program(
        program, "releaseRetryTimeoutSuspension", std::strlen("releaseRetryTimeoutSuspension"),
        &compile_result);
    assert(retry_timeout_workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    retry_timeout_instance = vj_workflow_vm_instance_create(
        vm, retry_timeout_workflow, 1, &cancelled_retry_timeout_callbacks);
    assert(retry_timeout_instance != nullptr);
    assert(vj_workflow_vm_instance_start(retry_timeout_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_vm_instance_cancel(retry_timeout_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_CANCELLED);
    assert(cancelled_retry_timeout_host.cancelled_waits.size() == 1);
    assert(cancelled_retry_timeout_host.cancelled_timeouts.size() == 1);
    assert(cancelled_retry_timeout_host.scheduled_attempts.empty());
    assert(cancelled_retry_timeout_host.calls.empty());
    vj_workflow_vm_instance_destroy(retry_timeout_instance);
    vj_workflow_ir_destroy(retry_timeout_workflow);

    VjWorkflowIr* retry_cancellation_workflow = vj_workflow_compile_program(
        program, "releaseRetryCancellation", std::strlen("releaseRetryCancellation"),
        &compile_result);
    assert(retry_cancellation_workflow != nullptr &&
           compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    Host cancelled_retry_host;
    VjWorkflowHostCallbacks cancelled_retry_callbacks = parallel_retry_suspension_callbacks;
    cancelled_retry_callbacks.context = &cancelled_retry_host;
    cancelled_retry_callbacks.durable_retry = true;
    VjWorkflowVmInstance* cancelled_retry_instance = vj_workflow_vm_instance_create(
        vm, retry_cancellation_workflow, 1, &cancelled_retry_callbacks);
    assert(cancelled_retry_instance != nullptr);
    assert(vj_workflow_vm_instance_start(cancelled_retry_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_vm_instance_cancel(cancelled_retry_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_CANCELLED);
    assert(cancelled_retry_host.cancelled_waits.size() == 1);
    assert(cancelled_retry_host.scheduled_attempts.empty());
    assert(cancelled_retry_host.calls.empty());
    vj_workflow_vm_instance_destroy(cancelled_retry_instance);
    vj_workflow_ir_destroy(retry_cancellation_workflow);

    VjWorkflowIr* parallel_timeout_workflow = vj_workflow_compile_program(
        program, "releaseParallelTimeout", std::strlen("releaseParallelTimeout"),
        &compile_result);
    assert(parallel_timeout_workflow != nullptr &&
           compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    Host parallel_timeout_host;
    VjWorkflowHostCallbacks parallel_timeout_callbacks = parallel_retry_suspension_callbacks;
    parallel_timeout_callbacks.context = &parallel_timeout_host;
    parallel_timeout_callbacks.register_timeout = register_timeout;
    parallel_timeout_callbacks.cancel_timeout = cancel_timeout;
    VjWorkflowVmInstance* parallel_timeout_instance = vj_workflow_vm_instance_create(
        vm, parallel_timeout_workflow, 1, &parallel_timeout_callbacks);
    assert(parallel_timeout_instance != nullptr);
    assert(vj_workflow_vm_instance_start(parallel_timeout_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(parallel_timeout_host.timeouts.size() == 1);
    assert(parallel_timeout_host.waits.size() == 2);
    const VjWorkflowOperationId parallel_timeout_id = parallel_timeout_host.timeouts.front();
    VjWorkflowParallelSnapshot* parallel_timeout_snapshot =
        vj_workflow_vm_instance_snapshot_parallel(parallel_timeout_instance);
    assert(parallel_timeout_snapshot != nullptr);
    const char* parallel_timeout_state_path =
        "/tmp/vj-workflow-source-vm-parallel-timeout.sqlite";
    std::remove(parallel_timeout_state_path);
    VjWorkflowStateStore* parallel_timeout_store =
        vj_workflow_state_store_open(parallel_timeout_state_path);
    assert(parallel_timeout_store != nullptr);
    assert(vj_workflow_state_store_save_parallel_snapshot(
        parallel_timeout_store, "source-vm-parallel-timeout", 43, parallel_timeout_snapshot));
    vj_workflow_parallel_snapshot_destroy(parallel_timeout_snapshot);
    vj_workflow_vm_instance_destroy(parallel_timeout_instance);
    vj_workflow_state_store_close(parallel_timeout_store);
    parallel_timeout_store = vj_workflow_state_store_open(parallel_timeout_state_path);
    assert(parallel_timeout_store != nullptr);
    uint64_t parallel_timeout_generation = 0;
    parallel_timeout_snapshot = vj_workflow_state_store_load_parallel_snapshot(
        parallel_timeout_store, "source-vm-parallel-timeout", &parallel_timeout_generation);
    assert(parallel_timeout_snapshot != nullptr && parallel_timeout_generation == 43);
    Host parallel_timeout_recovered_host;
    VjWorkflowHostCallbacks parallel_timeout_recovered_callbacks = parallel_timeout_callbacks;
    parallel_timeout_recovered_callbacks.context = &parallel_timeout_recovered_host;
    parallel_timeout_instance = vj_workflow_vm_instance_create(
        vm, parallel_timeout_workflow, 1, &parallel_timeout_recovered_callbacks);
    assert(parallel_timeout_instance != nullptr &&
           vj_workflow_vm_instance_restore_parallel(
               parallel_timeout_instance, parallel_timeout_snapshot));
    vj_workflow_parallel_snapshot_destroy(parallel_timeout_snapshot);
    vj_workflow_state_store_close(parallel_timeout_store);
    assert(vj_workflow_vm_instance_expire_timeout(
               parallel_timeout_instance, parallel_timeout_id)
               .workflow_status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(parallel_timeout_recovered_host.cancelled_waits.size() == 1);
    assert((parallel_timeout_recovered_host.calls == std::vector<std::string>{"timedOut"}));
    VjWorkflowPendingSuspension parallel_sibling_pending{};
    assert(vj_workflow_vm_instance_pending_suspension(
        parallel_timeout_instance, &parallel_sibling_pending));
    assert(vj_workflow_vm_instance_resume_suspension(
               parallel_timeout_instance, parallel_sibling_pending.suspension_id)
               .workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert((parallel_timeout_recovered_host.calls ==
            std::vector<std::string>{"timedOut", "siblingDone"}));
    vj_workflow_vm_instance_destroy(parallel_timeout_instance);
    std::remove(parallel_timeout_state_path);
    vj_workflow_ir_destroy(parallel_timeout_workflow);

    Host cancelled_parallel_retry_host;
    parallel_retry_suspension_callbacks.context = &cancelled_parallel_retry_host;
    VjWorkflowVmInstance* cancelled_parallel_retry_instance = vj_workflow_vm_instance_create(
        vm, parallel_retry_suspension_workflow, 2, &parallel_retry_suspension_callbacks);
    assert(cancelled_parallel_retry_instance != nullptr);
    assert(vj_workflow_vm_instance_start(cancelled_parallel_retry_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_vm_instance_cancel(cancelled_parallel_retry_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_CANCELLED);
    assert(cancelled_parallel_retry_host.cancelled_waits.size() == 1);
    assert((cancelled_parallel_retry_host.calls == std::vector<std::string>{"prepare"}));
    vj_workflow_vm_instance_destroy(cancelled_parallel_retry_instance);
    vj_workflow_ir_destroy(parallel_retry_suspension_workflow);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
