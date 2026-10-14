#include "../parser/llstar_test_helpers.h"
#include "vj/arena.hpp"
#include "vj/bytecode.hpp"
#include "vj/ir_builder.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/vm.hpp"
#include "vj/workflow_compiler.hpp"
#include "vj/workflow_vm.hpp"

#include <cassert>
#include <cstring>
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
    std::vector<VjWorkflowOperationId> waits;
    std::vector<VjWorkflowOperationId> timeouts;
    std::vector<VjWorkflowOperationId> cancelled_waits;
    std::vector<VjWorkflowOperationId> cancelled_timeouts;
};

bool register_wait(void* raw, const VjWorkflowOperationSpec* operation,
                   const VjWorkflowExecutionContext* /*execution*/) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr) return false;
    host->waits.push_back(operation->id);
    return true;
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

void cancel_wait(void* raw, VjWorkflowOperationId operation_id) {
    auto* host = static_cast<Host*>(raw);
    if (host != nullptr) host->cancelled_waits.push_back(operation_id);
}

} // namespace

int main() {
    const char* source =
        "activity handleTimeout() effect local { println(9); }\n"
        "func release() {\n"
        "  timeout 1000ms body:\n"
        "    wait for \"approval\";\n"
        "  onTimeout:\n"
        "    handleTimeout();\n"
        "}\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer) &&
           semantic_analyze(analyzer, program) && !analyzer->has_errors);

    IRBuilder* builder = ir_builder_create("workflow-vm-timeout-source");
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
    callbacks.register_wait = register_wait;
    callbacks.register_timeout = register_timeout;
    callbacks.cancel_timeout = cancel_timeout;
    callbacks.context = &host;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_vm_instance_start(instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(host.waits.size() == 1 && host.timeouts.size() == 1);
    assert(vj_workflow_vm_instance_expire_timeout(instance, 999).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_vm_instance_expire_timeout(instance, host.timeouts.front()).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(host.cancelled_timeouts.empty());

    vj_workflow_vm_instance_destroy(instance);
    Host cancel_host;
    VjWorkflowHostCallbacks cancel_callbacks = callbacks;
    cancel_callbacks.context = &cancel_host;
    cancel_callbacks.cancel_wait = cancel_wait;
    VjWorkflowVmInstance* cancel_instance =
        vj_workflow_vm_instance_create(vm, workflow, 1, &cancel_callbacks);
    assert(cancel_instance != nullptr);
    assert(vj_workflow_vm_instance_start(cancel_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_vm_instance_cancel(cancel_instance).workflow_status ==
           VJ_WORKFLOW_RUNTIME_CANCELLED);
    assert(cancel_host.cancelled_waits.size() == 1 &&
           cancel_host.cancelled_timeouts.size() == 1);
    vj_workflow_vm_instance_destroy(cancel_instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
