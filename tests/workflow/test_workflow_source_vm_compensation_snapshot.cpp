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

struct Host { std::vector<std::string> calls; };

bool register_wait(void*, const VjWorkflowOperationSpec* operation,
                  const VjWorkflowExecutionContext*) {
    return operation != nullptr && operation->kind == VJ_WORKFLOW_OPERATION_WAIT;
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
        "  prepare();\n"
        "  compensate:\n"
        "    undo();\n"
        "  wait for \"approval\";\n"
        "  explode();\n"
        "}\n";
    const char* database_path = "/tmp/vj-workflow-vm-compensation.sqlite";
    std::remove(database_path);
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer) &&
           semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-compensation-snapshot");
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
    Host first;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &first;
    callbacks.register_wait = register_wait;
    callbacks.execute_activity = execute_activity;
    VjWorkflowVmInstance* instance =
        vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_vm_instance_start(instance).workflow_status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_vm_instance_pending_suspension(instance, &pending));
    VjWorkflowCompensationSnapshot* snapshot =
        vj_workflow_vm_instance_snapshot_compensation(instance);
    assert(snapshot != nullptr);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr && vj_workflow_state_store_save_compensation_snapshot(
        store, "vm-compensation-instance", 31, snapshot));
    vj_workflow_compensation_snapshot_destroy(snapshot);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_state_store_close(store);

    store = vj_workflow_state_store_open(database_path);
    assert(store != nullptr);
    uint64_t generation = 0;
    snapshot = vj_workflow_state_store_load_compensation_snapshot(
        store, "vm-compensation-instance", &generation);
    assert(snapshot != nullptr && generation == 31);
    vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host recovered;
    callbacks.context = &recovered;
    instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr && vj_workflow_vm_instance_restore_compensation(instance, snapshot));
    vj_workflow_compensation_snapshot_destroy(snapshot);
    assert(vj_workflow_vm_instance_resume_suspension(instance, pending.suspension_id).workflow_status ==
           VJ_WORKFLOW_RUNTIME_FAILED);
    assert((first.calls == std::vector<std::string>{"prepare"}));
    assert((recovered.calls == std::vector<std::string>{"explode", "undo"}));

    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_state_store_close(store);
    std::remove(database_path);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
