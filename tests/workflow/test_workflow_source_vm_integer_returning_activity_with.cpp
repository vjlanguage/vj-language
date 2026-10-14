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

namespace {

ASTProgram* parse(Arena* arena, const char* source) {
    LLStarParser* parser = llstar_parser_create(source, arena);
    assert(parser != nullptr);
    ASTProgram* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    assert(program != nullptr && !llstar_has_errors(parser));
    llstar_parser_destroy(parser);
    return program;
}

bool execute_activity(void*, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    if (!operation || !activity || !arguments || !out_result || argument_count != 1 ||
        operation->binding_length != 7 || std::memcmp(operation->binding, "produce", 7) != 0 ||
        activity->result_type_name_length != 3 ||
        std::memcmp(activity->result_type_name, "int", 3) != 0 ||
        arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER || arguments[0].integer_value != 41) {
        return false;
    }
    *out_result = VjWorkflowArgumentSpec{};
    out_result->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    out_result->integer_value = 42;
    return true;
}

bool execute_consume(void*, const VjWorkflowOperationSpec* operation,
                    const VjWorkflowActivitySpec* activity,
                    const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                    VjWorkflowArgumentSpec* out_result) {
    return operation && activity && arguments && !out_result && argument_count == 1 &&
           operation->binding_length == 7 && std::memcmp(operation->binding, "consume", 7) == 0 &&
           activity->parameter_count == 1 &&
           arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           arguments[0].integer_value == 42;
}

}  // namespace

int main() {
    const char* source =
        "activity produce(value: int) -> int effect external;\n"
        "activity consume(value: int) effect external;\n"
        "func release() { consume() with produce(41); }\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer) &&
           semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-integer-returning-activity-with");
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
    VjWorkflowHostCallbacks callbacks{};
    callbacks.execute_activity = [](void* context, const VjWorkflowOperationSpec* operation,
                                    const VjWorkflowActivitySpec* activity,
                                    const VjWorkflowArgumentSpec* arguments, size_t count,
                                    VjWorkflowArgumentSpec* result) {
        if (operation->binding_length == 7 && std::memcmp(operation->binding, "produce", 7) == 0) {
            return execute_activity(context, operation, activity, arguments, count, result);
        }
        return execute_consume(context, operation, activity, arguments, count, result);
    };
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
