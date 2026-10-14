#include "vj/arena.hpp"
#include "vj/bytecode.hpp"
#include "vj/ir_builder.hpp"
#include "vj/llstar_parser.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/vm.hpp"
#include "vj/workflow_compiler.hpp"
#include "vj/workflow_vm.hpp"

#include <cassert>
#include <cstring>

namespace {

bool resolve_input(void*, const char* name, size_t name_length, const char* type,
                   size_t type_length, VjWorkflowArgumentSpec* out) {
    if (name == nullptr || type == nullptr || out == nullptr || name_length != 7 ||
        std::memcmp(name, "message", 7) != 0 || type_length != 6 ||
        std::memcmp(type, "string", 6) != 0) {
        return false;
    }
    *out = VjWorkflowArgumentSpec{};
    out->kind = VJ_WORKFLOW_ARGUMENT_STRING;
    out->string_value = "ready";
    out->string_length = 5;
    return true;
}

bool emit_artifact(void*, const char* name, size_t length,
                   const VjWorkflowArgumentSpec* value) {
    return name != nullptr && length == 8 && std::memcmp(name, "packaged", 8) == 0 &&
           value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_STRING &&
           value->string_value != nullptr && value->string_length == 5 &&
           std::memcmp(value->string_value, "ready", 5) == 0;
}

}  // namespace

int main() {
    const char* source =
        "func release() { input message: string; artifact packaged from message; }\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    auto* parser = llstar_parser_create(source, arena);
    assert(parser != nullptr);
    auto* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    assert(program != nullptr && !llstar_has_errors(parser));
    llstar_parser_destroy(parser);

    auto* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    auto* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowStringArtifactBinding.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);

    auto* builder = ir_builder_create("workflow-vm-string-artifact-binding");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table,
                                    analyzer->module_loader));
    auto* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);

    VjWorkflowCompileContext context{
        static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path};
    VjWorkflowCompileResult compile{};
    auto* workflow = vj_workflow_compile_program_with_context(
        program, "release", 7, &context, &compile);
    assert(workflow != nullptr && compile.error == VJ_WORKFLOW_COMPILE_OK);

    auto* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.resolve_input = resolve_input;
    callbacks.emit_artifact = emit_artifact;
    auto* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const auto result = vj_workflow_vm_instance_start(instance);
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
