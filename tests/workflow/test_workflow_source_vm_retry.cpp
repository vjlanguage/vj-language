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
    uint64_t attempts = 0;
    VjWorkflowOperationId retry_operation_id = VJ_WORKFLOW_INVALID_ID;
    uint64_t scheduled_attempts = 0;
    uint64_t retry_backoff_ms = 0;
    VjWorkflowRetryBackoffKind retry_backoff_kind = VJ_WORKFLOW_RETRY_BACKOFF_NONE;
    std::string output;
};

bool schedule_retry(void* raw, const VjWorkflowOperationSpec* operation,
                    const VjWorkflowExecutionContext* /*execution*/, uint64_t failed_attempt) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || failed_attempt == 0) return false;
    host->retry_operation_id = operation->id;
    host->retry_backoff_kind = operation->retry_backoff_kind;
    host->retry_backoff_ms = vj_workflow_retry_backoff_for_attempt_seeded(
        operation->retry_backoff_ms, operation->retry_backoff_kind, failed_attempt,
        operation->id ^ 0xA0761D6478BD642FULL);
    ++host->scheduled_attempts;
    return true;
}

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || activity == nullptr ||
        arguments != nullptr || argument_count != 0 || out_result != nullptr ||
        !activity->host_bound || operation->binding_length != std::strlen("unstable") ||
        std::memcmp(operation->binding, "unstable", operation->binding_length) != 0) {
        return false;
    }
    ++host->attempts;
    return host->attempts >= 2;
}

bool emit_output(void* raw, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || name == nullptr || value == nullptr || name_length != 6 ||
        std::memcmp(name, "result", name_length) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_value == nullptr) {
        return false;
    }
    host->output.assign(value->string_value, value->string_length);
    return true;
}

} // namespace

int main() {
    const char* source =
        "func makeObject() -> object { return {count: 1}; }\n"
        "activity unstable() effect external;\n"
        "func canRetry() -> bool { return true; }\n"
        "func releaseMutation() {\n"
        "  let mut values = makeObject();\n"
        "  retry max 3 backoff exponential 10ms when canRetry():\n"
        "    values.count += 1;\n"
        "    unstable();\n"
        "  output result from values;\n"
        "}\n"
        "func release() {\n"
        "  retry max 3 backoff exponential 10ms when canRetry():\n"
        "    unstable();\n"
        "}\n"
        "func releaseJitter() {\n"
        "  retry max 3 backoff exponential jitter 10ms when canRetry():\n"
        "    unstable();\n"
        "}\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer) &&
           semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-retry-source");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* mutation_workflow = vj_workflow_compile_program(
        program, "releaseMutation", std::strlen("releaseMutation"), &compile_result);
    assert(mutation_workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjWorkflowOperationSpec retry_operation{};
    const VjWorkflowOperationId retry_operation_id =
        vj_workflow_ir_block_operation_at(mutation_workflow, 1, 1);
    assert(retry_operation_id != VJ_WORKFLOW_INVALID_ID &&
           vj_workflow_ir_get_operation_spec(mutation_workflow, retry_operation_id, &retry_operation) ==
               VJ_WORKFLOW_IR_OK);
    assert(retry_operation.retry_backoff_kind == VJ_WORKFLOW_RETRY_BACKOFF_EXPONENTIAL);
    assert(vj_workflow_retry_backoff_for_attempt(
               10, VJ_WORKFLOW_RETRY_BACKOFF_EXPONENTIAL, 1) == 10);
    assert(vj_workflow_retry_backoff_for_attempt(
               10, VJ_WORKFLOW_RETRY_BACKOFF_EXPONENTIAL, 2) == 20);
    assert(vj_workflow_retry_backoff_for_attempt(
               10, VJ_WORKFLOW_RETRY_BACKOFF_EXPONENTIAL, 3) == 40);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.execute_activity = execute_activity;
    callbacks.emit_output = emit_output;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, mutation_workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(host.attempts == 2);
    assert(host.output == "{\"count\":2}");
    vj_workflow_vm_instance_destroy(instance);

    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);

    Host durable_host;
    VjWorkflowHostCallbacks durable_callbacks = callbacks;
    durable_callbacks.context = &durable_host;
    durable_callbacks.schedule_retry = schedule_retry;
    durable_callbacks.durable_retry = true;
    durable_callbacks.retry_backoff_ms = 25;
    VjWorkflowVmInstance* durable_instance =
        vj_workflow_vm_instance_create(vm, workflow, 1, &durable_callbacks);
    assert(durable_instance != nullptr);
    assert(vj_workflow_vm_instance_start(durable_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(durable_host.attempts == 1 && durable_host.scheduled_attempts == 1 &&
           durable_host.retry_operation_id != VJ_WORKFLOW_INVALID_ID);
    assert(durable_host.retry_backoff_kind == VJ_WORKFLOW_RETRY_BACKOFF_EXPONENTIAL &&
           durable_host.retry_backoff_ms == 10);
    VjWorkflowRetrySnapshot* snapshot =
        vj_workflow_vm_instance_snapshot_retry(durable_instance);
    assert(snapshot != nullptr);
    const size_t snapshot_size = vj_workflow_retry_snapshot_serialized_size(snapshot);
    assert(snapshot_size != 0);
    std::vector<uint8_t> snapshot_bytes(snapshot_size);
    assert(vj_workflow_retry_snapshot_serialize(snapshot, snapshot_bytes.data(), snapshot_bytes.size()));
    vj_workflow_retry_snapshot_destroy(snapshot);
    VjWorkflowRetrySnapshot* restored_snapshot =
        vj_workflow_retry_snapshot_deserialize(snapshot_bytes.data(), snapshot_bytes.size());
    assert(restored_snapshot != nullptr);
    const char* store_path = "/tmp/vj-workflow-source-vm-retry.sqlite";
    std::remove(store_path);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(store_path);
    assert(store != nullptr);
    const VjWorkflowDurableRetry retry_record{
        durable_host.retry_operation_id, 1, 3, 5000};
    assert(vj_workflow_state_store_save_retry_snapshot(
        store, "source-vm-retry", 7, &retry_record, restored_snapshot));
    vj_workflow_retry_snapshot_destroy(restored_snapshot);
    vj_workflow_state_store_close(store);
    store = vj_workflow_state_store_open(store_path);
    assert(store != nullptr);
    uint64_t restored_generation = 0;
    restored_snapshot = vj_workflow_state_store_load_retry_snapshot(
        store, "source-vm-retry", &restored_generation);
    assert(restored_snapshot != nullptr && restored_generation == 7);
    vj_workflow_state_store_close(store);
    std::remove(store_path);
    VjWorkflowVmInstance* recovered_instance =
        vj_workflow_vm_instance_create(vm, workflow, 1, &durable_callbacks);
    assert(recovered_instance != nullptr);
    assert(vj_workflow_vm_instance_restore_retry(recovered_instance, restored_snapshot));
    vj_workflow_retry_snapshot_destroy(restored_snapshot);
    vj_workflow_vm_instance_destroy(durable_instance);
    const VjWorkflowVmExecutionResult recovered_result = vj_workflow_vm_instance_resume_retry(
        recovered_instance, durable_host.retry_operation_id);
    assert(recovered_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(durable_host.attempts == 2);
    vj_workflow_vm_instance_destroy(recovered_instance);

    VjWorkflowIr* jitter_workflow = vj_workflow_compile_program(
        program, "releaseJitter", std::strlen("releaseJitter"), &compile_result);
    assert(jitter_workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjWorkflowOperationSpec jitter_retry{};
    const VjWorkflowOperationId jitter_retry_id =
        vj_workflow_ir_block_operation_at(jitter_workflow, 1, 0);
    assert(jitter_retry_id != VJ_WORKFLOW_INVALID_ID &&
           vj_workflow_ir_get_operation_spec(jitter_workflow, jitter_retry_id, &jitter_retry) ==
               VJ_WORKFLOW_IR_OK &&
           jitter_retry.retry_backoff_kind == VJ_WORKFLOW_RETRY_BACKOFF_EXPONENTIAL_JITTER);
    Host jitter_host;
    VjWorkflowHostCallbacks jitter_callbacks = callbacks;
    jitter_callbacks.context = &jitter_host;
    jitter_callbacks.schedule_retry = schedule_retry;
    jitter_callbacks.durable_retry = true;
    VjWorkflowVmInstance* jitter_instance =
        vj_workflow_vm_instance_create(vm, jitter_workflow, 1, &jitter_callbacks);
    assert(jitter_instance != nullptr);
    assert(vj_workflow_vm_instance_start(jitter_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(jitter_host.attempts == 1 && jitter_host.scheduled_attempts == 1 &&
           jitter_host.retry_backoff_kind == VJ_WORKFLOW_RETRY_BACKOFF_EXPONENTIAL_JITTER &&
           jitter_host.retry_backoff_ms >= 1 && jitter_host.retry_backoff_ms <= 10);
    VjWorkflowRetrySnapshot* jitter_snapshot =
        vj_workflow_vm_instance_snapshot_retry(jitter_instance);
    assert(jitter_snapshot != nullptr);
    const size_t jitter_snapshot_size =
        vj_workflow_retry_snapshot_serialized_size(jitter_snapshot);
    assert(jitter_snapshot_size != 0);
    std::vector<uint8_t> jitter_bytes(jitter_snapshot_size);
    assert(vj_workflow_retry_snapshot_serialize(
        jitter_snapshot, jitter_bytes.data(), jitter_bytes.size()));
    vj_workflow_retry_snapshot_destroy(jitter_snapshot);
    jitter_snapshot = vj_workflow_retry_snapshot_deserialize(
        jitter_bytes.data(), jitter_bytes.size());
    assert(jitter_snapshot != nullptr);
    VjWorkflowVmInstance* recovered_jitter =
        vj_workflow_vm_instance_create(vm, jitter_workflow, 1, &jitter_callbacks);
    assert(recovered_jitter != nullptr &&
           vj_workflow_vm_instance_restore_retry(recovered_jitter, jitter_snapshot));
    vj_workflow_retry_snapshot_destroy(jitter_snapshot);
    vj_workflow_vm_instance_destroy(jitter_instance);
    assert(vj_workflow_vm_instance_resume_retry(recovered_jitter, jitter_retry_id).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(jitter_host.attempts == 2);
    vj_workflow_vm_instance_destroy(recovered_jitter);

    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(mutation_workflow);
    vj_workflow_ir_destroy(workflow);
    vj_workflow_ir_destroy(jitter_workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
