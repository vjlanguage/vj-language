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

struct Host { size_t envelope_count = 0; size_t matrix_count = 0; };

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    constexpr char envelope_name[] = "envelopeResult";
    constexpr char envelope_value[] =
        "{\"payload\":[{\"value\":10},{\"value\":7}],\"label\":\"ready\"}";
    constexpr char matrix_name[] = "matrixResult";
    constexpr char matrix_value[] =
        "[{\"payload\":{\"value\":7}},{\"payload\":{\"value\":20}}]";
    if (host == nullptr || name == nullptr || value == nullptr ||
        value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_value == nullptr) {
        return false;
    }
    if (name_length == sizeof(envelope_name) - 1 &&
        std::memcmp(name, envelope_name, sizeof(envelope_name) - 1) == 0 &&
        value->string_length == sizeof(envelope_value) - 1 &&
        std::memcmp(value->string_value, envelope_value, sizeof(envelope_value) - 1) == 0) {
        ++host->envelope_count;
        return true;
    }
    if (name_length == sizeof(matrix_name) - 1 &&
        std::memcmp(name, matrix_name, sizeof(matrix_name) - 1) == 0 &&
        value->string_length == sizeof(matrix_value) - 1 &&
        std::memcmp(value->string_value, matrix_value, sizeof(matrix_value) - 1) == 0) {
        ++host->matrix_count;
        return true;
    }
    return false;
}

void assert_immutable_assignment_rejected() {
    constexpr char source[] =
        "func makeEnvelope() -> object { return {payload: [{value: 10}]}; }\n"
        "func release() { let envelope = makeEnvelope(); "
        "envelope.payload[0] = {value: 7}; output invalid from envelope; }\n";
    Arena* arena = arena_create(32 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    const bool analyzed = semantic_analyze(analyzer, program);
    assert(!analyzed || analyzer->has_errors);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

} // namespace

int main() {
    assert_immutable_assignment_rejected();
    constexpr char source[] =
        "func makeEnvelope() -> object { return {payload: [{value: 10}, {value: 20}], label: \"ready\"}; }\n"
        "func makeMatrix() -> [object] { return [{payload: {value: 10}}, {payload: {value: 20}}]; }\n"
        "func release() { let mut envelope = makeEnvelope(); "
        "envelope.payload[1] = {value: 7}; output envelopeResult from envelope; "
        "let mut matrix = makeMatrix(); matrix[0].payload = {value: 7}; "
        "output matrixResult from matrix; }\n";
    Arena* arena = arena_create(96 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-mutable-nested-aggregate-path");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(program, "release", 7, &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    assert(vj_workflow_ir_block_operation_count(workflow, 1) == 10);
    constexpr const char* expected_bindings[] = {
        "makeEnvelope", "__vj.workflow.object.member.get", "__vj.workflow.array.index.set",
        "__vj.workflow.object.member.set", "envelopeResult", "makeMatrix",
        "__vj.workflow.array.index.get", "__vj.workflow.object.member.set",
        "__vj.workflow.array.index.set", "matrixResult"};
    for (size_t index = 0; index < sizeof(expected_bindings) / sizeof(expected_bindings[0]); ++index) {
        const VjWorkflowOperationId id = vj_workflow_ir_block_operation_at(workflow, 1, index);
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(workflow, id, &operation) == VJ_WORKFLOW_IR_OK);
        assert(operation.binding != nullptr &&
               operation.binding_length == std::strlen(expected_bindings[index]) &&
               std::memcmp(operation.binding, expected_bindings[index], operation.binding_length) == 0);
    }
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.emit_output = emit_output;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID &&
           host.envelope_count == 1 && host.matrix_count == 1);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
