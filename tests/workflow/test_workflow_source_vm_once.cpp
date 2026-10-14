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
#include <atomic>
#include <cstring>
#include <cstdio>
#include <string>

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
    VjWorkflowStateStore* store = nullptr;
    std::atomic<uint64_t> calls{0};
    std::atomic<uint64_t> finish_calls{0};
    uint64_t result_records = 0;
    uint64_t result_loads = 0;
    std::string loaded_payload;
    bool omit_result = false;
};

VjWorkflowRuntimeIdempotencyClaimResult claim(void* raw,
                                              const VjWorkflowOperationSpec* operation,
                                              const VjWorkflowExecutionContext* /*execution*/) {
    auto* host = static_cast<Host*>(raw);
    assert(operation != nullptr && operation->binding_length == std::strlen("release:42") &&
           std::memcmp(operation->binding, "release:42", operation->binding_length) == 0);
    assert(host->store != nullptr);
    const VjWorkflowIdempotencyClaimResult result =
        vj_workflow_state_store_claim_idempotency_result(host->store, "workflow-vm-once",
                                                         operation->binding);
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
    assert(host != nullptr && host->store != nullptr && operation != nullptr && result != nullptr &&
           result->kind == VJ_WORKFLOW_ARGUMENT_JSON && result->string_value != nullptr &&
           result->string_length == std::strlen("{\"value\":7}") &&
           std::memcmp(result->string_value, "{\"value\":7}", result->string_length) == 0);
    ++host->result_records;
    if (host->omit_result) return true;
    const VjWorkflowIdempotencyResultOutcome stored_outcome =
        outcome == VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_RESULT_SUCCEEDED
            ? VJ_WORKFLOW_IDEMPOTENCY_RESULT_SUCCEEDED
            : VJ_WORKFLOW_IDEMPOTENCY_RESULT_FAILED;
    const auto* payload = reinterpret_cast<const uint8_t*>(result->string_value);
    return vj_workflow_state_store_save_idempotency_result(
        host->store, "workflow-vm-once", operation->binding, stored_outcome, payload,
        result->string_length);
}

bool load_result(void* raw, const VjWorkflowOperationSpec* operation,
                const VjWorkflowExecutionContext* /*execution*/,
                VjWorkflowRuntimeIdempotencyResultOutcome* out_outcome,
                VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(raw);
    assert(host != nullptr && host->store != nullptr && operation != nullptr && out_outcome != nullptr &&
           out_result != nullptr);
    *out_result = VjWorkflowArgumentSpec{};
    out_result->kind = VJ_WORKFLOW_ARGUMENT_NULL;
    ++host->result_loads;
    VjWorkflowIdempotencyResultOutcome stored_outcome{};
    const size_t payload_size = vj_workflow_state_store_idempotency_result_size(
        host->store, "workflow-vm-once", operation->binding, &stored_outcome);
    if (payload_size != std::strlen("{\"value\":7}")) return false;
    *out_outcome = stored_outcome == VJ_WORKFLOW_IDEMPOTENCY_RESULT_SUCCEEDED
        ? VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_RESULT_SUCCEEDED
        : VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_RESULT_FAILED;
    host->loaded_payload.assign(payload_size, '\0');
    if (!vj_workflow_state_store_load_idempotency_result(
            host->store, "workflow-vm-once", operation->binding, &stored_outcome,
            reinterpret_cast<uint8_t*>(host->loaded_payload.data()), payload_size)) return false;
    out_result->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    out_result->string_value = host->loaded_payload.data();
    out_result->string_length = host->loaded_payload.size();
    return host->loaded_payload == "{\"value\":7}";
}

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(raw);
    assert(operation != nullptr && activity != nullptr && arguments == nullptr && argument_count == 0 &&
           activity->host_bound);
    if (operation->binding_length == std::strlen("produce") &&
        std::memcmp(operation->binding, "produce", operation->binding_length) == 0) {
        assert(out_result != nullptr);
        ++host->calls;
        out_result->kind = VJ_WORKFLOW_ARGUMENT_JSON;
        out_result->string_value = "{\"value\":7}";
        out_result->string_length = std::strlen("{\"value\":7}");
        return true;
    }
    assert(operation->binding_length == std::strlen("finish") &&
           std::memcmp(operation->binding, "finish", operation->binding_length) == 0 &&
           out_result == nullptr);
    ++host->finish_calls;
    return true;
}
}

int main() {
    const char* store_path = "/tmp/vj-workflow-vm-once-idempotency.sqlite";
    std::remove(store_path);
    std::remove((std::string(store_path) + "-wal").c_str());
    std::remove((std::string(store_path) + "-shm").c_str());
    const char* source =
        "activity produce() -> object effect external;\n"
        "activity finish() effect external;\n"
        "func release() {\n"
        "  parallel:\n"
        "    once with idempotencyKey \"release:42\":\n"
        "      produce();\n"
        "    finish();\n"
        "}\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer) &&
           semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-once-source");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    assert(vj_workflow_ir_block_operation_count(workflow, 1) == 1);
    VjWorkflowOperationSpec parallel_operation{};
    const VjWorkflowOperationId parallel_id = vj_workflow_ir_block_operation_at(workflow, 1, 0);
    assert(vj_workflow_ir_get_operation_spec(workflow, parallel_id, &parallel_operation) == VJ_WORKFLOW_IR_OK &&
           parallel_operation.kind == VJ_WORKFLOW_OPERATION_PARALLEL &&
           vj_workflow_ir_operation_child_count(workflow, parallel_id) == 2);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    host.store = vj_workflow_state_store_open(store_path);
    assert(host.store != nullptr);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.claim_idempotency = claim;
    callbacks.record_idempotency_result = record_result;
    callbacks.load_idempotency_result = load_result;
    callbacks.execute_activity = execute_activity;
    VjWorkflowVmInstance* first = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(first != nullptr);
    const VjWorkflowVmExecutionResult first_result = vj_workflow_vm_instance_start(first);
    assert(first_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && host.calls == 1 &&
           host.finish_calls == 1);
    vj_workflow_vm_instance_destroy(first);
    vj_workflow_state_store_close(host.store);
    host.store = vj_workflow_state_store_open(store_path);
    assert(host.store != nullptr);
    VjWorkflowVmInstance* duplicate = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(duplicate != nullptr && vj_workflow_vm_instance_start(duplicate).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUCCEEDED && host.calls == 1 && host.finish_calls == 2);
    assert(host.result_records == 1 && host.result_loads == 1 && host.loaded_payload == "{\"value\":7}");
    vj_workflow_vm_instance_destroy(duplicate);
    assert(vj_workflow_state_store_idempotency_audit_record_count(
               host.store, "workflow-vm-once", "release:42") == 3);
    vj_workflow_state_store_close(host.store);
    std::remove(store_path);
    std::remove((std::string(store_path) + "-wal").c_str());
    std::remove((std::string(store_path) + "-shm").c_str());
    host.store = vj_workflow_state_store_open(store_path);
    assert(host.store != nullptr);
    host.calls = 0;
    host.finish_calls = 0;
    host.result_records = 0;
    host.result_loads = 0;
    host.loaded_payload.clear();
    host.omit_result = true;
    VjWorkflowVmInstance* interrupted = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(interrupted != nullptr && vj_workflow_vm_instance_start(interrupted).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUCCEEDED && host.calls == 1 && host.finish_calls == 1 &&
           host.result_records == 1);
    vj_workflow_vm_instance_destroy(interrupted);
    vj_workflow_state_store_close(host.store);
    host.store = vj_workflow_state_store_open(store_path);
    assert(host.store != nullptr);
    VjWorkflowVmInstance* unsafe_duplicate = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(unsafe_duplicate != nullptr && vj_workflow_vm_instance_start(unsafe_duplicate).workflow_status ==
           VJ_WORKFLOW_RUNTIME_FAILED && host.calls == 1 && host.finish_calls == 2 &&
           host.result_loads == 1);
    vj_workflow_vm_instance_destroy(unsafe_duplicate);
    host.omit_result = false;
    vj_workflow_state_store_close(host.store);
    vj_workflow_ir_destroy(workflow);
    vj_vm_destroy(vm);
    arena_destroy(arena);
    return 0;
}
