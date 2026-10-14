#include "../parser/llstar_test_helpers.h"
#include "vj/bytecode.hpp"
#include "vj/ir_builder.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/vm.hpp"
#include "vj/workflow_compiler.hpp"
#include "vj/workflow_vm.hpp"

#include <cassert>
#include <cstring>
#include <cstdio>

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
};

bool resolve_input(void* raw_context, const char* input_name, size_t input_name_length,
                   const char* type_name, size_t type_name_length,
                   VjWorkflowArgumentSpec* out_value) {
    auto* host = static_cast<Host*>(raw_context);
    static constexpr const char input[] = "payload";
    static constexpr const char type[] = "Envelope<int>";
    static constexpr const char value[] = "{\"payload\":{\"value\":41}}";
    if (host == nullptr || out_value == nullptr || input_name == nullptr || type_name == nullptr ||
        input_name_length != sizeof(input) - 1 || std::memcmp(input_name, input, sizeof(input) - 1) != 0 ||
        type_name_length != sizeof(type) - 1 || std::memcmp(type_name, type, sizeof(type) - 1) != 0) {
        return false;
    }
    *out_value = VjWorkflowArgumentSpec{
        VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, sizeof(value) - 1};
    ++host->input_count;
    return true;
}

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || value == nullptr || name_length != 12 ||
        std::memcmp(name, "memberResult", 12) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_INTEGER || value->integer_value != 41) return false;
    ++host->output_count;
    return true;
}

}  // namespace

int main() {
    const char* source =
        "struct InnerValue<T> { value: T, }\n"
        "struct Envelope<T> { payload: InnerValue<T>, }\n"
        "func identity<T>(value: T) -> T { return value }\n"
        "func release() {\n"
        "  input payload: Envelope<int>\n"
        "  output memberResult from identity<Envelope<int>>(payload).payload.value;\n"
        "}\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer) &&
           semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-nested-applied-schema-result-member");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table,
                                    analyzer->module_loader));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjWorkflowOperationSpec evaluator_spec{};
    assert(vj_workflow_ir_get_operation_spec(
               workflow, vj_workflow_ir_block_operation_at(workflow, 1, 0),
               &evaluator_spec) == VJ_WORKFLOW_IR_OK &&
           evaluator_spec.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           evaluator_spec.argument_count == 1 && evaluator_spec.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_INPUT && evaluator_spec.arguments[0].string_value != nullptr &&
           evaluator_spec.arguments[0].input_type_name != nullptr);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.resolve_input = resolve_input;
    callbacks.emit_output = emit_output;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           host.input_count == 1 && host.output_count == 1);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
