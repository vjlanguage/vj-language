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

bool check_value(const VjWorkflowArgumentSpec* value) {
    const char expected[] = "{\"id\":41,\"tags\":[\"priority\"]}";
    return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           value->string_value != nullptr && value->string_length == std::strlen(expected) &&
           std::memcmp(value->string_value, expected, value->string_length) == 0;
}

struct Host {
    size_t outputs = 0;
    size_t publishes = 0;
    size_t artifacts = 0;
};

bool emit_output(void* raw, const char* name, size_t length,
                 const VjWorkflowArgumentSpec* value) {
    Host* host = static_cast<Host*>(raw);
    return host != nullptr && name != nullptr && length == 8 &&
           std::memcmp(name, "selected", 8) == 0 && check_value(value) && ++host->outputs;
}

bool emit_publish(void* raw, const char* name, size_t length,
                  const VjWorkflowArgumentSpec* value) {
    Host* host = static_cast<Host*>(raw);
    return host != nullptr && name != nullptr && length == 9 &&
           std::memcmp(name, "published", 9) == 0 && check_value(value) && ++host->publishes;
}

bool emit_artifact(void* raw, const char* name, size_t length,
                   const VjWorkflowArgumentSpec* value) {
    Host* host = static_cast<Host*>(raw);
    return host != nullptr && name != nullptr && length == 8 &&
           std::memcmp(name, "packaged", 8) == 0 && check_value(value) && ++host->artifacts;
}

}  // namespace

int main() {
    const char* source =
        "struct Order { id: int, tags: [string] }\n"
        "func release() {\n"
        "  output selected from Order { id: 41, tags: [\"priority\"] };\n"
        "  publish Order { id: 41, tags: [\"priority\"] } as published;\n"
        "  artifact packaged from Order { id: 41, tags: [\"priority\"] };\n"
        "}\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowStaticStructResultSinks.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-static-struct-result-sinks");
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
    const VjWorkflowVmExecutionResult execution = vj_workflow_vm_instance_start(instance);
    assert(execution.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           execution.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.outputs == 1 &&
           host.publishes == 1 && host.artifacts == 1);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
