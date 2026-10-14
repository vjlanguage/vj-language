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
    bool fail_explode = false;
};

bool register_wait(void* raw, const VjWorkflowOperationSpec* operation,
                   const VjWorkflowExecutionContext* /*execution*/) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr) return false;
    host->waits.push_back(operation->id);
    return true;
}

void cancel_wait(void* raw, VjWorkflowOperationId operation_id) {
    static_cast<Host*>(raw)->cancelled_waits.push_back(operation_id);
}

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || activity == nullptr || arguments != nullptr ||
        argument_count != 0 || out_result != nullptr || !activity->host_bound) return false;
    host->calls.emplace_back(operation->binding, operation->binding_length);
    return !(host->fail_explode && operation->binding_length == 7 &&
             std::memcmp(operation->binding, "explode", 7) == 0);
}
} // namespace

int main() {
    const char* source =
        "activity recover() effect external;\n"
        "activity cleanup() effect external;\n"
        "activity explode() effect external;\n"
        "activity recoverType() effect external;\n"
        "activity recoverRuntime() effect external;\n"
        "activity recoverGeneric() effect external;\n"
        "func release() {\n"
        "  try { wait for \"approval\"; }\n"
        "  catch(error) { recover(); }\n"
        "  finally { cleanup(); }\n"
        "}\n"
        "func releaseRecovery() {\n"
        "  try { wait for \"approval\"; explode(); }\n"
        "  catch(error: RuntimeError) { recoverRuntime(); }\n"
        "  finally { cleanup(); }\n"
        "}\n"
        "func releaseMultiple() {\n"
        "  try { explode(); }\n"
        "  catch(error: TypeError) { recoverType(); }\n"
        "  catch(error: RuntimeError) { recoverRuntime(); }\n"
        "  catch(error) { recoverGeneric(); }\n"
        "}\n"
        "func releaseUnmatched() {\n"
        "  try { explode(); }\n"
        "  catch(error: TypeError) { recoverType(); }\n"
        "}\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer) &&
           semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-try-suspension-source");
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
    callbacks.register_wait = register_wait;
    callbacks.cancel_wait = cancel_wait;
    callbacks.execute_activity = execute_activity;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_vm_instance_start(instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_vm_instance_pending_suspension(instance, &pending));
    assert(host.waits.size() == 1 && host.calls.empty());
    assert(vj_workflow_vm_instance_resume_suspension(instance, pending.suspension_id)
               .workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert((host.calls == std::vector<std::string>{"cleanup"}));
    vj_workflow_vm_instance_destroy(instance);

    VjWorkflowCompileResult recovery_compile{};
    VjWorkflowIr* recovery_workflow = vj_workflow_compile_program(
        program, "releaseRecovery", std::strlen("releaseRecovery"), &recovery_compile);
    assert(recovery_workflow != nullptr &&
           recovery_compile.error == VJ_WORKFLOW_COMPILE_OK);
    Host recovery_host;
    recovery_host.fail_explode = true;
    VjWorkflowHostCallbacks recovery_callbacks = callbacks;
    recovery_callbacks.context = &recovery_host;
    VjWorkflowVmInstance* recovery_instance = vj_workflow_vm_instance_create(
        vm, recovery_workflow, 1, &recovery_callbacks);
    assert(recovery_instance != nullptr);
    assert(vj_workflow_vm_instance_start(recovery_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension recovery_pending{};
    assert(vj_workflow_vm_instance_pending_suspension(recovery_instance,
                                                       &recovery_pending));
    assert(vj_workflow_vm_instance_resume_suspension(
               recovery_instance, recovery_pending.suspension_id)
               .workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert((recovery_host.calls ==
            std::vector<std::string>{"explode", "recoverRuntime", "cleanup"}));
    vj_workflow_vm_instance_destroy(recovery_instance);

    const char* database_path = "/tmp/vj-workflow-source-vm-try-replay.sqlite";
    std::remove(database_path);
    Host snapshot_host;
    snapshot_host.fail_explode = true;
    VjWorkflowHostCallbacks snapshot_callbacks = callbacks;
    snapshot_callbacks.context = &snapshot_host;
    VjWorkflowVmInstance* snapshot_instance = vj_workflow_vm_instance_create(
        vm, recovery_workflow, 1, &snapshot_callbacks);
    assert(snapshot_instance != nullptr &&
           vj_workflow_vm_instance_start(snapshot_instance).workflow_status ==
               VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowTrySnapshot* try_snapshot =
        vj_workflow_vm_instance_snapshot_try(snapshot_instance);
    assert(try_snapshot != nullptr);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr && vj_workflow_state_store_save_try_snapshot(
        store, "try-replay", 41, try_snapshot));
    vj_workflow_try_snapshot_destroy(try_snapshot);
    vj_workflow_vm_instance_destroy(snapshot_instance);
    vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr);
    uint64_t snapshot_generation = 0;
    try_snapshot = vj_workflow_state_store_load_try_snapshot(
        store, "try-replay", &snapshot_generation);
    assert(try_snapshot != nullptr && snapshot_generation == 41);
    Host restored_host;
    restored_host.fail_explode = true;
    VjWorkflowHostCallbacks restored_callbacks = callbacks;
    restored_callbacks.context = &restored_host;
    VjWorkflowVmInstance* restored_instance = vj_workflow_vm_instance_create(
        vm, recovery_workflow, 1, &restored_callbacks);
    assert(restored_instance != nullptr &&
           vj_workflow_vm_instance_restore_try(restored_instance, try_snapshot));
    vj_workflow_try_snapshot_destroy(try_snapshot);
    VjWorkflowPendingSuspension restored_pending{};
    assert(vj_workflow_vm_instance_pending_suspension(restored_instance,
                                                       &restored_pending));
    assert(vj_workflow_vm_instance_resume_suspension(
               restored_instance, restored_pending.suspension_id)
               .workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert((restored_host.calls ==
            std::vector<std::string>{"explode", "recoverRuntime", "cleanup"}));
    assert(vj_workflow_state_store_complete_try_snapshot(
        store, "try-replay", 41, VJ_WORKFLOW_RUNTIME_SUCCEEDED, 42));
    vj_workflow_vm_instance_destroy(restored_instance);
    vj_workflow_state_store_close(store);
    std::remove(database_path);
    vj_workflow_ir_destroy(recovery_workflow);

    VjWorkflowCompileResult multiple_compile{};
    VjWorkflowIr* multiple_workflow = vj_workflow_compile_program(
        program, "releaseMultiple", std::strlen("releaseMultiple"), &multiple_compile);
    assert(multiple_workflow != nullptr &&
           multiple_compile.error == VJ_WORKFLOW_COMPILE_OK);
    Host multiple_host;
    multiple_host.fail_explode = true;
    VjWorkflowHostCallbacks multiple_callbacks = callbacks;
    multiple_callbacks.context = &multiple_host;
    VjWorkflowVmInstance* multiple_instance = vj_workflow_vm_instance_create(
        vm, multiple_workflow, 1, &multiple_callbacks);
    assert(multiple_instance != nullptr);
    assert(vj_workflow_vm_instance_start(multiple_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert((multiple_host.calls == std::vector<std::string>{"explode", "recoverRuntime"}));
    vj_workflow_vm_instance_destroy(multiple_instance);
    vj_workflow_ir_destroy(multiple_workflow);

    VjWorkflowCompileResult unmatched_compile{};
    VjWorkflowIr* unmatched_workflow = vj_workflow_compile_program(
        program, "releaseUnmatched", std::strlen("releaseUnmatched"), &unmatched_compile);
    assert(unmatched_workflow != nullptr &&
           unmatched_compile.error == VJ_WORKFLOW_COMPILE_OK);
    Host unmatched_host;
    unmatched_host.fail_explode = true;
    VjWorkflowHostCallbacks unmatched_callbacks = callbacks;
    unmatched_callbacks.context = &unmatched_host;
    VjWorkflowVmInstance* unmatched_instance = vj_workflow_vm_instance_create(
        vm, unmatched_workflow, 1, &unmatched_callbacks);
    assert(unmatched_instance != nullptr);
    assert(vj_workflow_vm_instance_start(unmatched_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_FAILED);
    assert((unmatched_host.calls == std::vector<std::string>{"explode"}));
    vj_workflow_vm_instance_destroy(unmatched_instance);
    vj_workflow_ir_destroy(unmatched_workflow);

    Host cancelled_host;
    VjWorkflowHostCallbacks cancelled_callbacks = callbacks;
    cancelled_callbacks.context = &cancelled_host;
    instance = vj_workflow_vm_instance_create(vm, workflow, 1, &cancelled_callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_vm_instance_start(instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_vm_instance_cancel(instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_CANCELLED);
    assert(cancelled_host.waits.size() == 1 &&
           cancelled_host.cancelled_waits == cancelled_host.waits);
    assert(cancelled_host.calls.empty());
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
