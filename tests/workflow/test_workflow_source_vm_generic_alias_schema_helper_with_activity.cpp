#include "vj/arena.hpp"
#include "vj/bytecode.hpp"
#include "vj/ir_builder.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/vm.hpp"
#include "vj/workflow_compiler.hpp"
#include "vj/workflow_vm.hpp"

#include "../parser/llstar_test_helpers.h"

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
                      const VjWorkflowArgumentSpec* arguments, size_t count,
                      VjWorkflowArgumentSpec* result) {
    static constexpr char expected[] =
        "{\"value\":{\"id\":41},\"history\":[{\"id\":41},{\"id\":42}]}";
    return operation != nullptr && activity != nullptr && arguments != nullptr &&
           result == nullptr && count == 1 && operation->binding_length == 7 &&
           std::memcmp(operation->binding, "consume", 7) == 0 && activity->host_bound &&
           activity->parameter_count == 1 && activity->parameter_type_name_lengths[0] == 20 &&
           std::memcmp(activity->parameter_type_names[0], "EnvelopeAlias<Order>", 20) == 0 &&
           arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           arguments[0].string_value != nullptr &&
           arguments[0].string_length == sizeof(expected) - 1 &&
           std::memcmp(arguments[0].string_value, expected, sizeof(expected) - 1) == 0;
}
}  // namespace

int main() {
    const char* source =
        "struct Order { id: int, }\n"
        "struct Envelope<T> { value: T, history: [T], }\n"
        "type EnvelopeAlias<T> = Envelope<T>;\n"
        "func makeEnvelope(value: int) -> EnvelopeAlias<Order> { return Envelope { value: Order { id: value }, history: [Order { id: value }, Order { id: value + 1 }] }; }\n"
        "activity consume(value: EnvelopeAlias<Order>) effect external;\n"
        "func release() { consume() with makeEnvelope(41); }\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    auto* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowGenericAliasSchemaHelperWithActivity.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-generic-alias-schema-helper-with-activity");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", 7, &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.execute_activity = execute_activity;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult execution = vj_workflow_vm_instance_start(instance);
    assert(execution.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           execution.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
