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
    auto* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    assert(program != nullptr && !llstar_has_errors(parser));
    llstar_parser_destroy(parser);
    return program;
}

bool execute_activity(void*, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t count,
                      VjWorkflowArgumentSpec* result) {
    const char expected[] =
        "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},\"tags\":[\"priority\",\"retail\"]}";
    return operation != nullptr && activity != nullptr && arguments != nullptr &&
           result == nullptr && count == 1 && operation->binding_length == 9 &&
           std::memcmp(operation->binding, "normalize", 9) == 0 &&
           activity->host_bound && activity->parameter_count == 1 &&
           activity->parameter_type_name_lengths[0] == 8 &&
           std::memcmp(activity->parameter_type_names[0], "Customer", 8) == 0 &&
           arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           arguments[0].string_length == std::strlen(expected) &&
           std::memcmp(arguments[0].string_value, expected, arguments[0].string_length) == 0;
}

bool resolve_input(void*, const char* input_name, size_t input_name_length,
                   const char* type_name, size_t type_name_length,
                   VjWorkflowArgumentSpec* out_value) {
    const char expected_name[] = "customer";
    const char expected_type[] = "Customer";
    static const char value[] =
        "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},\"tags\":[\"priority\",\"retail\"]}";
    if (out_value == nullptr || input_name == nullptr || type_name == nullptr ||
        input_name_length != sizeof(expected_name) - 1 ||
        std::memcmp(input_name, expected_name, sizeof(expected_name) - 1) != 0 ||
        type_name_length != sizeof(expected_type) - 1 ||
        std::memcmp(type_name, expected_type, sizeof(expected_type) - 1) != 0) {
        return false;
    }
    *out_value = VjWorkflowArgumentSpec{};
    out_value->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    out_value->string_value = value;
    out_value->string_length = sizeof(value) - 1;
    return true;
}
}

int main() {
    const char* source =
        "import { ImportedCustomer as Customer } from \"./importedCustomerSchema\"\n"
        "activity normalize(customer: Customer) effect external;\n"
        "func release() {\n"
        "  input customer: Customer\n"
        "  normalize() with customer\n"
        "}\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowImportedSchemaInputWithActivity.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-imported-schema-input-with-activity");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table,
                                    analyzer->module_loader));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    const VjWorkflowCompileContext context{
        static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path};
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program_with_context(
        program, "release", std::strlen("release"), &context, &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.resolve_input = resolve_input;
    callbacks.execute_activity = execute_activity;
    VjWorkflowVmInstance* instance =
        vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult execution = vj_workflow_vm_instance_start(instance);
    assert(execution.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           execution.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
