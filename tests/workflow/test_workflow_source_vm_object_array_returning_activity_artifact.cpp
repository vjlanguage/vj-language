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
    static constexpr char json[] = "[{\"value\":41},{\"value\":42}]";
    if (!host || !operation || !activity || !arguments || !result || count != 1 ||
        operation->binding_length != 7 || std::memcmp(operation->binding, "produce", 7) != 0 ||
        activity->result_type_name_length != 8 ||
        std::memcmp(activity->result_type_name, "[object]", 8) != 0 ||
        arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER || arguments[0].integer_value != 41) {
        return false;
    }
    *result = VjWorkflowArgumentSpec{};
    result->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    result->string_value = json;
    result->string_length = sizeof(json) - 1;
    ++host->activities;
    return true;
}

bool emit_artifact(void* raw, const char* name, size_t length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw);
    static constexpr char expected[] = "[{\"value\":41},{\"value\":42}]";
    if (!host || !name || !value || length != 8 || std::memcmp(name, "packaged", 8) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_JSON || !value->string_value ||
        value->string_length != sizeof(expected) - 1 ||
        std::memcmp(value->string_value, expected, sizeof(expected) - 1) != 0) {
        return false;
    }
    ++host->artifacts;
    return true;
}

}  // namespace

int main() {
    const char* source =
        "activity produce(value: int) -> [object] effect external;\n"
        "func release() { artifact packaged from produce(41); }\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena);
    auto* parser = llstar_parser_create(source, arena);
    assert(parser);
    auto* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    assert(program && !llstar_has_errors(parser));
    llstar_parser_destroy(parser);
    auto* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types && type_context_init(types, arena));
    auto* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowObjectArrayReturningActivityArtifact.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    auto* builder = ir_builder_create("workflow-vm-object-array-returning-activity-artifact");
    assert(builder);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table,
                                    analyzer->module_loader));
    auto* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode);
    VjWorkflowCompileContext context{static_cast<VJModuleLoader*>(analyzer->module_loader),
                                     analyzer->source_path};
    VjWorkflowCompileResult compile{};
    auto* workflow = vj_workflow_compile_program_with_context(
        program, "release", 7, &context, &compile);
    assert(workflow && compile.error == VJ_WORKFLOW_COMPILE_OK);
    auto* vm = vj_vm_create();
    assert(vm && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.execute_activity = execute_activity;
    callbacks.emit_artifact = emit_artifact;
    auto* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance);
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
