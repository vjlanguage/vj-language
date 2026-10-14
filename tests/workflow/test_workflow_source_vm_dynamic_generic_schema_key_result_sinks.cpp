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

struct Host { size_t input_count = 0; size_t output_count = 0; size_t publish_count = 0; size_t artifact_count = 0; };

bool resolve_input(void* context, const char* name, size_t name_length, const char* type_name,
                  size_t type_length, VjWorkflowArgumentSpec* out) {
    auto* host = static_cast<Host*>(context);
    if (host == nullptr || out == nullptr || name == nullptr || type_name == nullptr ||
        name_length != 5 || std::memcmp(name, "field", 5) != 0 || type_length != 6 ||
        std::memcmp(type_name, "string", 6) != 0) return false;
    *out = VjWorkflowArgumentSpec{};
    out->kind = VJ_WORKFLOW_ARGUMENT_STRING;
    out->string_value = "ready";
    out->string_length = 5;
    ++host->input_count;
    return true;
}

bool emit_value(void* context, const char* name, size_t length,
                const VjWorkflowArgumentSpec* value, const char* expected_name) {
    if (context == nullptr || name == nullptr || value == nullptr || expected_name == nullptr ||
        length != std::strlen(expected_name) || std::memcmp(name, expected_name, length) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_value == nullptr) return false;
    const char expected[] = "{\"id\":42,\"label\":\"ready\"}";
    return value->string_length == std::strlen(expected) &&
           std::memcmp(value->string_value, expected, value->string_length) == 0;
}
bool emit_output(void* context, const char* n, size_t l, const VjWorkflowArgumentSpec* v) {
    auto* h = static_cast<Host*>(context); if (!emit_value(context, n, l, v, "selected")) return false; ++h->output_count; return true;
}
bool emit_publish(void* context, const char* n, size_t l, const VjWorkflowArgumentSpec* v) {
    auto* h = static_cast<Host*>(context); if (!emit_value(context, n, l, v, "published")) return false; ++h->publish_count; return true;
}
bool emit_artifact(void* context, const char* n, size_t l, const VjWorkflowArgumentSpec* v) {
    auto* h = static_cast<Host*>(context); if (!emit_value(context, n, l, v, "packaged")) return false; ++h->artifact_count; return true;
}
}  // namespace

int main() {
    const char* source =
        "struct Order { id: int }\n"
        "struct Envelope<T> { value: T, payload: object }\n"
        "func makeEnvelope() -> Envelope<Order> { return Envelope { value: Order { id: 41 }, payload: {ready: {id: 42, label: \"ready\"}} }; }\n"
        "func release() { input field: string; output selected from makeEnvelope().payload[field]; publish makeEnvelope().payload[field] as published; artifact packaged from makeEnvelope().payload[field]; }\n";
    Arena* arena = arena_create(64 * 1024); assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer) && semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-dynamic-generic-schema-key-result-sinks"); assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", 7); assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder)); assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(program, "release", 7, &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create(); assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host; VjWorkflowHostCallbacks callbacks{}; callbacks.context = &host; callbacks.resolve_input = resolve_input;
    callbacks.emit_output = emit_output; callbacks.emit_publish = emit_publish; callbacks.emit_artifact = emit_artifact;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks); assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && result.failed_operation_id == VJ_WORKFLOW_INVALID_ID &&
           host.input_count == 3 && host.output_count == 1 && host.publish_count == 1 && host.artifact_count == 1);
    vj_workflow_vm_instance_destroy(instance); vj_vm_destroy(vm); vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode); ir_builder_destroy(builder); semantic_analyzer_destroy(analyzer); arena_destroy(arena);
    return 0;
}
