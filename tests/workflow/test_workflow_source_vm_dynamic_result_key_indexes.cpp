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
    size_t publish_count = 0;
    size_t artifact_count = 0;
};

bool resolve_input(void* raw_context, const char* name, size_t name_length,
                  const char* type_name, size_t type_name_length,
                  VjWorkflowArgumentSpec* out_value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || type_name == nullptr || out_value == nullptr) {
        return false;
    }
    *out_value = VjWorkflowArgumentSpec{};
    if (name_length == 5 && std::memcmp(name, "field", 5) == 0 &&
        type_name_length == 6 && std::memcmp(type_name, "string", 6) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
        out_value->string_value = "items";
        out_value->string_length = 5;
    } else if ((name_length == 8 && std::memcmp(name, "position", 8) == 0) ||
               (name_length == 5 && std::memcmp(name, "other", 5) == 0)) {
        if (type_name_length != 3 || std::memcmp(type_name, "int", 3) != 0) return false;
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else {
        return false;
    }
    ++host->input_count;
    return true;
}

bool emit_value(void* raw_context, const char* name, size_t name_length,
                const VjWorkflowArgumentSpec* value, const char* expected_name) {
    auto* host = static_cast<Host*>(raw_context);
    const char expected[] = "{\"value\":42,\"label\":\"ready\"}";
    return host != nullptr && name != nullptr && value != nullptr && expected_name != nullptr &&
           name_length == std::strlen(expected_name) &&
           std::memcmp(name, expected_name, name_length) == 0 &&
           value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_value != nullptr &&
           value->string_length == std::strlen(expected) &&
           std::memcmp(value->string_value, expected, value->string_length) == 0;
}

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (!emit_value(raw_context, name, name_length, value, "selected")) return false;
    ++host->output_count;
    return true;
}

bool emit_publish(void* raw_context, const char* name, size_t name_length,
                  const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (!emit_value(raw_context, name, name_length, value, "published")) return false;
    ++host->publish_count;
    return true;
}

bool emit_artifact(void* raw_context, const char* name, size_t name_length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (!emit_value(raw_context, name, name_length, value, "packaged")) return false;
    ++host->artifact_count;
    return true;
}

}  // namespace

int main() {
    const char* source =
        "struct Envelope { payload: object, }\n"
        "func makeEnvelope() -> Envelope {\n"
        "  return Envelope { payload: {items: [[{value: 42, label: \"ready\"}]]} };\n"
        "}\n"
        "func release() {\n"
        "  input field: string;\n"
        "  input position: int;\n"
        "  input other: int;\n"
        "  output selected from makeEnvelope().payload[field][position][other];\n"
        "  publish makeEnvelope().payload[field][position][other] as published;\n"
        "  artifact packaged from makeEnvelope().payload[field][position][other];\n"
        "}\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer) &&
           semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-dynamic-result-key-index-index-sinks");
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
    callbacks.context = &host;
    callbacks.resolve_input = resolve_input;
    callbacks.emit_output = emit_output;
    callbacks.emit_publish = emit_publish;
    callbacks.emit_artifact = emit_artifact;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.input_count == 9 &&
           host.output_count == 1 && host.publish_count == 1 && host.artifact_count == 1);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
