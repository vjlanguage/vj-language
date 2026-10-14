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
    assert(parser);
    auto* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    assert(program && !llstar_has_errors(parser));
    llstar_parser_destroy(parser);
    return program;
}

bool resolve_input(void*, const char* name, size_t name_length, const char* type,
                  size_t type_length, VjWorkflowArgumentSpec* out) {
    static const char json[] = "{\"value\":41,\"children\":[{\"value\":null,\"children\":null},null]}";
    static const char expected_type[] = "Tree<int>?";
    if (!name || !type || !out || name_length != 7 || std::memcmp(name, "payload", 7) != 0 ||
        type_length != sizeof(expected_type) - 1 || std::memcmp(type, expected_type, type_length) != 0) return false;
    *out = VjWorkflowArgumentSpec{};
    out->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    out->string_value = json;
    out->string_length = sizeof(json) - 1;
    return true;
}

bool execute_activity(void*, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* args, size_t count,
                      VjWorkflowArgumentSpec* result) {
    static const char expected[] = "{\"value\":41,\"children\":[{\"value\":null,\"children\":null},null]}";
    static const char expected_type[] = "ImportedTree<int>?";
    return operation && activity && args && !result && count == 1 && operation->binding_length == 7 &&
           std::memcmp(operation->binding, "consume", 7) == 0 && activity->host_bound &&
           activity->parameter_count == 1 && activity->parameter_type_name_lengths[0] == sizeof(expected_type) - 1 &&
           std::memcmp(activity->parameter_type_names[0], expected_type, sizeof(expected_type) - 1) == 0 &&
           args[0].kind == VJ_WORKFLOW_ARGUMENT_JSON && args[0].string_length == sizeof(expected) - 1 &&
           std::memcmp(args[0].string_value, expected, sizeof(expected) - 1) == 0;
}
}

int main() {
    const char* source =
        "import { ImportedTree as Tree } from \"./importedRecursiveGenericSchema\"\n"
        "activity consume(payload: Tree<int>?) effect external;\n"
        "func release() { input payload: Tree<int>?; consume() with payload; }\n";
    Arena* arena = arena_create(64 * 1024); assert(arena);
    ASTProgram* program = parse(arena, source);
    auto* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types && type_context_init(types, arena));
    auto* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowRecursiveNullableGenericInputWithActivity.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    auto* builder = ir_builder_create("workflow-vm-recursive-nullable-generic-input-with-activity"); assert(builder);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, analyzer->module_loader));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder)); assert(bytecode);
    VjWorkflowCompileContext context{static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path};
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program_with_context(program, "release", 7, &context, &compile_result);
    assert(workflow && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create(); assert(vm && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    VjWorkflowHostCallbacks callbacks{}; callbacks.resolve_input = resolve_input; callbacks.execute_activity = execute_activity;
    auto* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks); assert(instance);
    const auto result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_vm_instance_destroy(instance); vj_vm_destroy(vm); vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode); ir_builder_destroy(builder); semantic_analyzer_destroy(analyzer); arena_destroy(arena);
    return 0;
}
