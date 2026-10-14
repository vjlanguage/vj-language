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

struct Host {
    size_t output_count = 0;
    size_t publish_count = 0;
    size_t artifact_count = 0;
};

bool check_sink(const char* name, size_t length, const VjWorkflowArgumentSpec* value,
               const char* expected_name, const char* expected_json) {
    return name != nullptr && value != nullptr && expected_name != nullptr &&
           expected_json != nullptr && length == std::strlen(expected_name) &&
           std::memcmp(name, expected_name, length) == 0 &&
           value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_value != nullptr &&
           value->string_length == std::strlen(expected_json) &&
           std::memcmp(value->string_value, expected_json, value->string_length) == 0;
}

bool emit_output(void* raw, const char* name, size_t length,
                 const VjWorkflowArgumentSpec* value) {
    Host* host = static_cast<Host*>(raw);
    const char* expected = host != nullptr && host->output_count == 0
        ? "{\"value\":41,\"tags\":[\"ready\"]}" : nullptr;
    if (!check_sink(name, length, value, "result", expected)) return false;
    ++host->output_count;
    return true;
}

bool emit_publish(void* raw, const char* name, size_t length,
                  const VjWorkflowArgumentSpec* value) {
    Host* host = static_cast<Host*>(raw);
    if (!check_sink(name, length, value, "published",
                    "{\"value\":42,\"tags\":[\"published\"]}")) return false;
    ++host->publish_count;
    return true;
}

bool emit_artifact(void* raw, const char* name, size_t length,
                   const VjWorkflowArgumentSpec* value) {
    Host* host = static_cast<Host*>(raw);
    if (!check_sink(name, length, value, "packaged",
                    "{\"value\":43,\"tags\":[\"packaged\"]}")) return false;
    ++host->artifact_count;
    return true;
}

}  // namespace

int main() {
    const char* source =
        "struct Payload { value: int, tags: [string] }\n"
        "func identity<T>(value: T) -> T { return value }\n"
        "func release() {\n"
        "  output result from identity<Payload>(Payload { value: 41, tags: [\"ready\"] });\n"
        "  publish identity<Payload>(Payload { value: 42, tags: [\"published\"] }) as published;\n"
        "  artifact packaged from identity<Payload>(Payload { value: 43, tags: [\"packaged\"] });\n"
        "}\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowGenericNamedSchemaEvaluatorSinks.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-generic-named-schema-evaluator-sinks");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table,
                                    analyzer->module_loader));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileContext context{static_cast<VJModuleLoader*>(analyzer->module_loader),
                                     analyzer->source_path};
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program_with_context(
        program, "release", 7, &context, &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(workflow, 1) == 6);
    for (size_t index = 0; index < 6; index += 2) {
        VjWorkflowOperationSpec evaluator{};
        VjWorkflowOperationSpec sink{};
        assert(vj_workflow_ir_get_operation_spec(
                   workflow, vj_workflow_ir_block_operation_at(workflow, 1, index),
                   &evaluator) == VJ_WORKFLOW_IR_OK &&
               evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
               evaluator.numeric_value == VJ_WORKFLOW_EVALUATE_RESULT_JSON);
        assert(vj_workflow_ir_get_operation_spec(
                   workflow, vj_workflow_ir_block_operation_at(workflow, 1, index + 1),
                   &sink) == VJ_WORKFLOW_IR_OK && sink.argument_count == 1 &&
               sink.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
               sink.arguments[0].integer_value == static_cast<int64_t>(evaluator.id));
    }
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.emit_output = emit_output;
    callbacks.emit_publish = emit_publish;
    callbacks.emit_artifact = emit_artifact;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.output_count == 1 &&
           host.publish_count == 1 && host.artifact_count == 1);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
