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
#include <string>
#include <vector>

namespace {
struct Host {
    std::vector<std::string> calls;
    std::vector<std::string> cancel_targets;
};

ASTProgram* parse(Arena* arena, const char* source) {
    LLStarParser* parser = llstar_parser_create(source, arena);
    assert(parser != nullptr);
    ASTProgram* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    assert(program != nullptr && !llstar_has_errors(parser));
    llstar_parser_destroy(parser);
    return program;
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
    return true;
}

bool request_cancel(void* raw, const VjWorkflowOperationSpec* operation,
                    const VjWorkflowExecutionContext*) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || operation->binding == nullptr) return false;
    host->cancel_targets.emplace_back(operation->binding, operation->binding_length);
    return true;
}
} // namespace

int main() {
    const char* source =
        "activity stopWorker() effect external;\n"
        "activity after() effect external;\n"
        "func release() {\n"
        "  stopWorker();\n"
        "  cancel stopWorker;\n"
        "  after();\n"
        "}\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer) &&
           semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-cancel-expression-source");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    const VjWorkflowBlockId root = vj_workflow_ir_root_block(workflow);
    bool saw_cancel = false;
    for (size_t index = 0; index < vj_workflow_ir_block_operation_count(workflow, root); ++index) {
        VjWorkflowOperationSpec operation{};
        const VjWorkflowOperationId operation_id =
            vj_workflow_ir_block_operation_at(workflow, root, index);
        assert(vj_workflow_ir_get_operation_spec(workflow, operation_id, &operation) ==
               VJ_WORKFLOW_IR_OK);
        if (operation.kind == VJ_WORKFLOW_OPERATION_CANCEL) {
            saw_cancel = true;
            assert(operation.binding_length == std::strlen("stopWorker") &&
                   std::memcmp(operation.binding, "stopWorker", operation.binding_length) == 0);
        }
    }
    assert(saw_cancel);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.execute_activity = execute_activity;
    callbacks.request_cancel = request_cancel;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_vm_instance_start(instance).workflow_status == VJ_WORKFLOW_RUNTIME_CANCELLED);
    assert((host.calls == std::vector<std::string>{"stopWorker"}));
    assert((host.cancel_targets == std::vector<std::string>{"stopWorker"}));
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
