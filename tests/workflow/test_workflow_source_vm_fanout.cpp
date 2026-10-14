#include "../parser/llstar_test_helpers.h"
#include "vj/bytecode.hpp"
#include "vj/ir_builder.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/vm.hpp"
#include "vj/workflow_compiler.hpp"
#include "vj/workflow_vm.hpp"

#include <cassert>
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
    uint64_t item_count = 3;
    uint64_t resolved_count = 0;
};

bool enumerate(void* raw_context, const VjWorkflowOperationSpec* operation,
               uint64_t* item_count) {
    const auto* host = static_cast<const Host*>(raw_context);
    return host != nullptr && operation != nullptr && item_count != nullptr &&
           operation->kind == VJ_WORKFLOW_OPERATION_FOR_EACH &&
           operation->binding_length == std::strlen("records") &&
           std::memcmp(operation->binding, "records", operation->binding_length) == 0 &&
           ((*item_count = host->item_count), true);
}

bool resolve_item(void* raw_context, const VjWorkflowOperationSpec* operation,
                  uint64_t iteration_index, VjWorkflowArgumentSpec* out_item) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || out_item == nullptr ||
        operation->kind != VJ_WORKFLOW_OPERATION_TASK ||
        iteration_index >= host->item_count) {
        return false;
    }
    *out_item = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER,
                                       static_cast<int64_t>(iteration_index + 1), 0.0, false,
                                       nullptr, 0};
    ++host->resolved_count;
    return true;
}

}  // namespace

int main() {
    const char* source =
        "activity normalize(value: any) -> int effect local { return 1 }\n"
        "func release() {\n"
        "  foreach item in records:\n"
        "    normalize(item)\n"
        "  parallelFor item in records limit 2:\n"
        "    normalize(item)\n"
        "}\n";

    Arena* arena = arena_create(128 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);

    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);

    IRBuilder* builder = ir_builder_create("workflow-vm-source-fanout");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);

    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow =
        vj_workflow_compile_program(program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    assert(vj_workflow_ir_block_operation_count(workflow, 1) == 2);

    for (size_t index = 0; index < 2; ++index) {
        VjWorkflowOperationSpec operation{};
        const VjWorkflowOperationId id = vj_workflow_ir_block_operation_at(workflow, 1, index);
        assert(vj_workflow_ir_get_operation_spec(workflow, id, &operation) == VJ_WORKFLOW_IR_OK);
        assert(operation.kind == VJ_WORKFLOW_OPERATION_FOR_EACH);
        assert(operation.binding_length == std::strlen("records"));
        assert(std::memcmp(operation.binding, "records", operation.binding_length) == 0);
        VjWorkflowChildBlock child{};
        assert(vj_workflow_ir_operation_child_at(workflow, id, 0, &child) == VJ_WORKFLOW_IR_OK);
        const VjWorkflowOperationId task_id = vj_workflow_ir_block_operation_at(workflow, child.block_id, 0);
        VjWorkflowOperationSpec task{};
        assert(vj_workflow_ir_get_operation_spec(workflow, task_id, &task) == VJ_WORKFLOW_IR_OK);
    }

    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    const VjWorkflowHostCallbacks callbacks{nullptr, nullptr, &host, enumerate, resolve_item};
    VjWorkflowVmInstance* instance =
        vj_workflow_vm_instance_create(vm, workflow, 2, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(result.vm_result == VJ_RESULT_OK || result.vm_result == VJ_RESULT_HALTED);
    assert(host.resolved_count == host.item_count * 2);

    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
