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

bool emit_artifact(void*, const char* name, size_t length,
                   const VjWorkflowArgumentSpec* value) {
    static constexpr char expected[] =
        "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},\"tags\":[\"ready\"]}";
    return name != nullptr && length == 8 && std::memcmp(name, "packaged", 8) == 0 &&
           value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           value->string_value != nullptr && value->string_length == sizeof(expected) - 1 &&
           std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
}
}  // namespace

int main() {
    const char* source =
        "import { ImportedCustomer as Customer } from \"./importedCustomerSchema\"\n"
        "import { ImportedAddress as Address } from \"./importedAddressSchema\"\n"
        "func makeCustomer(value: int) -> Customer { return Customer { id: value, active: true, address: Address { city: \"Singapore\" }, tags: [\"ready\"] }; }\n"
        "func release() { artifact packaged from makeCustomer(41); }\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    auto* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowImportedSchemaHelperArtifact.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-imported-schema-helper-artifact");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table,
                                    analyzer->module_loader));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    const VjWorkflowCompileContext context{
        static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path};
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program_with_context(
        program, "release", 7, &context, &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.emit_artifact = emit_artifact;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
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
