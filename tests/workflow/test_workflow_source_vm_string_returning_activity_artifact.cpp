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

struct Host {
    size_t activities = 0;
    size_t artifacts = 0;
};

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t count,
                      VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || activity == nullptr ||
        arguments == nullptr || result == nullptr || count != 1 ||
        operation->binding_length != 13 ||
        std::memcmp(operation->binding, "produceString", 13) != 0 ||
        arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER ||
        arguments[0].integer_value != 2 || activity->result_type_name_length != 6 ||
        std::memcmp(activity->result_type_name, "string", 6) != 0) {
        return false;
    }
    *result = VjWorkflowArgumentSpec{};
    result->kind = VJ_WORKFLOW_ARGUMENT_STRING;
    result->string_value = "ready";
    result->string_length = 5;
    ++host->activities;
    return true;
}

bool emit_artifact(void* raw, const char* name, size_t length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || name == nullptr || value == nullptr || length != 8 ||
        std::memcmp(name, "packaged", 8) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_STRING || value->string_value == nullptr ||
        value->string_length != 5 || std::memcmp(value->string_value, "ready", 5) != 0) {
        return false;
    }
    ++host->artifacts;
    return true;
}

}  // namespace

int main() {
    const char* source =
        "activity produceString(value: int) -> string effect external;\n"
        "func release() { artifact packaged from produceString(2); }\n";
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
    analyzer->source_path = "tests/workflow/workflowStringReturningActivityArtifact.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);

    auto* builder = ir_builder_create("workflow-vm-string-returning-activity-artifact");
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
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.execute_activity = execute_activity;
    callbacks.emit_artifact = emit_artifact;
    auto* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const auto result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.activities == 1 &&
           host.artifacts == 1);

    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
