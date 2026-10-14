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
ASTProgram* parse(Arena* arena, const char* source) { LLStarParser* parser = llstar_parser_create(source, arena); assert(parser); ASTProgram* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser)); assert(program && !llstar_has_errors(parser)); llstar_parser_destroy(parser); return program; }
bool execute_activity(void*, const VjWorkflowOperationSpec* operation, const VjWorkflowActivitySpec* activity, const VjWorkflowArgumentSpec* arguments, size_t count, VjWorkflowArgumentSpec* result) {
    const char expected[] = "{\"value\":41}";
    if (operation == nullptr || activity == nullptr || arguments == nullptr || result != nullptr || count != 1) return false;
    return operation && activity && arguments && !result && count == 1 &&
           operation->binding_length == 7 &&
           std::memcmp(operation->binding, "consume", 7) == 0 &&
           activity->host_bound && activity->parameter_count == 1 &&
           activity->parameter_type_name_lengths[0] == 7 &&
           std::memcmp(activity->parameter_type_names[0], "Payload", 7) == 0 &&
           arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           arguments[0].string_length == std::strlen(expected) &&
           arguments[0].string_value != nullptr &&
           std::memcmp(arguments[0].string_value, expected, std::strlen(expected)) == 0;
}
}
int main() {
    const char* source = "import { identity } from \"./importedGenericWorkflowHelper\"\nstruct Payload { value: int }\nactivity consume(payload: Payload) effect external;\nfunc release() { consume(identity<Payload>(Payload { value: 41 })); }\n";
    Arena* arena = arena_create(64 * 1024); assert(arena); ASTProgram* program = parse(arena, source); TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext))); assert(types && type_context_init(types, arena)); SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena); assert(analyzer && semantic_register_builtins(analyzer)); analyzer->source_path = "tests/workflow/workflowImportedGenericAggregateActivityArgument.vj"; assert(semantic_analyze(analyzer, program) && !analyzer->has_errors); IRBuilder* builder = ir_builder_create("workflow-vm-imported-generic-aggregate-activity"); assert(builder); ir_builder_set_excluded_function(builder, "release", 7); assert(ir_builder_build_program(builder, program, analyzer->symbol_table, analyzer->module_loader)); BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder)); assert(bytecode); VjWorkflowCompileContext context{static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path}; VjWorkflowCompileResult cr{}; VjWorkflowIr* workflow = vj_workflow_compile_program_with_context(program, "release", 7, &context, &cr); assert(workflow && cr.error == VJ_WORKFLOW_COMPILE_OK); VjVM* vm = vj_vm_create(); assert(vm && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK); VjWorkflowHostCallbacks callbacks{}; callbacks.execute_activity = execute_activity;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks); assert(instance); const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance); assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && result.failed_operation_id == VJ_WORKFLOW_INVALID_ID); vj_workflow_vm_instance_destroy(instance); vj_vm_destroy(vm); vj_workflow_ir_destroy(workflow); bc_module_destroy(bytecode); ir_builder_destroy(builder); semantic_analyzer_destroy(analyzer); arena_destroy(arena); return 0;
}
