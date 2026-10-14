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
#include <cstdio>
#include <cstring>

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
    uint64_t record_calls = 0;
    uint64_t unstable_calls = 0;
    uint64_t result_records = 0;
    uint64_t result_loads = 0;
};

VjWorkflowRuntimeIdempotencyClaimResult claim(
    void* raw, const VjWorkflowOperationSpec* operation,
    const VjWorkflowExecutionContext* /*execution*/) {
    auto* host = static_cast<Host*>(raw);
    assert(host != nullptr && host->store != nullptr && operation != nullptr);
    assert(operation->binding_length == std::strlen("release:retry-once") &&
           std::memcmp(operation->binding, "release:retry-once", operation->binding_length) == 0);
    const VjWorkflowIdempotencyClaimResult result =
        vj_workflow_state_store_claim_idempotency_result(
            host->store, "workflow-retry-once", operation->binding);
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
        host->store, "workflow-retry-once", operation->binding, stored_outcome, nullptr, 0);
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
            host->store, "workflow-retry-once", operation->binding, &stored_outcome) != 0) {
        return false;
    }
    if (!vj_workflow_state_store_load_idempotency_result(
            host->store, "workflow-retry-once", operation->binding, &stored_outcome, nullptr, 0)) {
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
    const char* source =
        "activity record() effect external;\n"
        "activity unstable() effect external;\n"
        "func release() {\n"
        "  retry max 2:\n"
        "    once with idempotencyKey \"release:retry-once\":\n"
        "      record();\n"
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
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    IRBuilder* builder = ir_builder_create("workflow-vm-retry-once");
    assert(builder != nullptr);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);

    const char* store_path = "/tmp/vj-workflow-vm-retry-once.sqlite";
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
    VjWorkflowVmInstance* instance =
        vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_vm_instance_start(instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(host.record_calls == 1 && host.unstable_calls == 2);
    assert(host.result_records == 1 && host.result_loads == 1);
    assert(vj_workflow_state_store_idempotency_audit_record_count(
               host.store, "workflow-retry-once", "release:retry-once") == 3);
    vj_workflow_vm_instance_destroy(instance);
    vj_workflow_state_store_close(host.store);
    vj_workflow_ir_destroy(workflow);
    vj_vm_destroy(vm);
    arena_destroy(arena);
    return 0;
}
