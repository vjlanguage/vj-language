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

bool is_name(const char* name, size_t length, const char* expected) {
    return name != nullptr && expected != nullptr && length == std::strlen(expected) &&
           std::memcmp(name, expected, length) == 0;
}

bool is_value(const VjWorkflowArgumentSpec* value) {
    return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           value->integer_value == 41;
}

bool is_history(const VjWorkflowArgumentSpec* value) {
    const char expected[] = "[1,null,3]";
    return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           value->string_value != nullptr && value->string_length == std::strlen(expected) &&
           std::memcmp(value->string_value, expected, value->string_length) == 0;
}

bool emit_output(void* context, const char* name, size_t length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (host == nullptr) return false;
    if (is_name(name, length, "value") && is_value(value)) {
        ++host->output_count;
        return true;
    }
    if (is_name(name, length, "history") && is_history(value)) {
        ++host->output_count;
        return true;
    }
    return false;
}

bool emit_publish(void* context, const char* name, size_t length,
                  const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (host == nullptr) return false;
    const bool valid = (is_name(name, length, "published") && is_value(value)) ||
                       (is_name(name, length, "historyPublished") && is_history(value));
    if (!valid) return false;
    ++host->publish_count;
    return true;
}

bool emit_artifact(void* context, const char* name, size_t length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (host == nullptr) return false;
    const bool valid = (is_name(name, length, "packaged") && is_value(value)) ||
                       (is_name(name, length, "historyPackaged") && is_history(value));
    if (!valid) return false;
    ++host->artifact_count;
    return true;
}

}  // namespace

int main() {
    const char* source =
        "struct Envelope<T> { value: T?, history: [T?]? }\n"
        "func makeEnvelope() -> Envelope<int> { return Envelope { value: 41, history: [1, null, 3] }; }\n"
        "func release() { output value from makeEnvelope().value; "
        "publish makeEnvelope().value as published; artifact packaged from makeEnvelope().value; "
        "output history from makeEnvelope().history; "
        "publish makeEnvelope().history as historyPublished; "
        "artifact historyPackaged from makeEnvelope().history; }\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowNullableGenericSchemaResult.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-nullable-generic-schema-result");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(program, "release", 7, &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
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
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.output_count == 2 &&
           host.publish_count == 2 && host.artifact_count == 2);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
