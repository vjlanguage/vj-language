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
static constexpr char kJson[] = "{\"value\":{\"id\":41},\"history\":[{\"id\":42},{\"id\":43}]}";
bool execute(void*, const VjWorkflowOperationSpec* operation,
             const VjWorkflowActivitySpec* activity,
             const VjWorkflowArgumentSpec* arguments, size_t count,
             VjWorkflowArgumentSpec* result) {
    if (!operation || !activity || !arguments || count != 1) return false;
    if (operation->binding_length == 7 && std::memcmp(operation->binding, "produce", 7) == 0) {
        if (!result || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER ||
            arguments[0].integer_value != 41 || activity->result_type_name_length != 20 ||
            std::memcmp(activity->result_type_name, "EnvelopeAlias<Order>", 20) != 0) return false;
        *result = VjWorkflowArgumentSpec{};
        result->kind = VJ_WORKFLOW_ARGUMENT_JSON;
        result->string_value = kJson;
        result->string_length = sizeof(kJson) - 1;
        return true;
    }
    return operation->binding_length == 7 && std::memcmp(operation->binding, "consume", 7) == 0 &&
           result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           arguments[0].string_length == sizeof(kJson) - 1 &&
           std::memcmp(arguments[0].string_value, kJson, sizeof(kJson) - 1) == 0;
}
}

int main() {
    const char* source =
        "struct Order { id: int, }\n"
        "struct Envelope<T> { value: T, history: [T], }\n"
        "type EnvelopeAlias<T> = Envelope<T>;\n"
        "activity produce(value: int) -> EnvelopeAlias<Order> effect external;\n"
        "activity consume(value: EnvelopeAlias<Order>) effect external;\n"
        "func release() { consume() with produce(41); }\n";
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
    analyzer->source_path = "tests/workflow/workflowGenericAliasSchemaReturningActivityWith.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    auto* builder = ir_builder_create("workflow-vm-generic-alias-schema-returning-activity-with");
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
    VjWorkflowHostCallbacks callbacks{};
    callbacks.execute_activity = execute;
    auto* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance);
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
}
