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

struct Host {
    size_t input_count = 0;
    size_t output_count = 0;
    const char* const* names;
    const int64_t* values;
    size_t input_total;
    int64_t expected_result;
};

bool resolve_input(void* raw_context, const char* name, size_t name_length,
                   const char* type_name, size_t type_name_length,
                   VjWorkflowArgumentSpec* out_value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || out_value == nullptr ||
        type_name == nullptr || type_name_length != 3 ||
        std::memcmp(type_name, "int", 3) != 0) return false;
    for (size_t index = 0; index < host->input_total; ++index) {
        if (name_length == std::strlen(host->names[index]) &&
            std::memcmp(name, host->names[index], name_length) == 0) {
            *out_value = VjWorkflowArgumentSpec{};
            out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
            out_value->integer_value = host->values[index];
            ++host->input_count;
            return true;
        }
    }
    return false;
}

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || value == nullptr ||
        name_length != 6 || std::memcmp(name, "result", 6) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_INTEGER ||
        value->integer_value != host->expected_result) return false;
    ++host->output_count;
    return true;
}

void run_case(const char* source, const char* source_path, const char* const* names,
              const int64_t* values, size_t input_total, int64_t expected_result) {
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = source_path;
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-dynamic-result-multi-index-expression");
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
    Host host{0, 0, names, values, input_total, expected_result};
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.resolve_input = resolve_input;
    callbacks.emit_output = emit_output;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID &&
           host.input_count == input_total && host.output_count == 1);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

}  // namespace

int main() {
    const char* dual_source =
        "struct MatrixEnvelope { matrix: [[int]] }\n"
        "func makeMatrix() -> MatrixEnvelope { return MatrixEnvelope { matrix: [[11, 12], [21, 22]] }; }\n"
        "func release() { input row: int; input column: int; output result from makeMatrix().matrix[row][column] + 1; }\n";
    const char* dual_names[] = {"row", "column"};
    const int64_t dual_values[] = {1, 1};
    run_case(dual_source, "tests/workflow/workflowDynamicSchemaResultIndexesExpression.vj",
             dual_names, dual_values, 2, 23);

    const char* triple_source =
        "struct CubeEnvelope { cube: [[[int]]] }\n"
        "func makeCube() -> CubeEnvelope { return CubeEnvelope { cube: [[[111, 112], [121, 122]], [[211, 212], [221, 222]]] }; }\n"
        "func release() { input row: int; input layer: int; input column: int; output result from makeCube().cube[row][layer][column] + 1; }\n";
    const char* triple_names[] = {"row", "layer", "column"};
    const int64_t triple_values[] = {1, 0, 1};
    run_case(triple_source, "tests/workflow/workflowDynamicSchemaResultTripleIndexExpression.vj",
             triple_names, triple_values, 3, 213);
    return 0;
}
