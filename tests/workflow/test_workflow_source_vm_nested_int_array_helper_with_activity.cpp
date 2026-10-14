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
bool execute_activity(void*, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t count,
                      VjWorkflowArgumentSpec* result) {
    static constexpr char expected[] = "[[41,42],[43,44]]";
    return operation && activity && arguments && result == nullptr && count == 1 &&
           operation->binding_length == 7 && std::memcmp(operation->binding, "consume", 7) == 0 &&
           activity->host_bound && activity->parameter_count == 1 &&
           activity->parameter_type_name_lengths[0] == 7 &&
           std::memcmp(activity->parameter_type_names[0], "[[int]]", 7) == 0 &&
           arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON && arguments[0].string_value &&
           arguments[0].string_length == sizeof(expected) - 1 &&
           std::memcmp(arguments[0].string_value, expected, sizeof(expected) - 1) == 0;
}
}  // namespace

int main() {
    const char* source =
        "func makeMatrix(value: int) -> [[int]] { return [[value, 42], [43, 44]]; }\n"
        "activity consume(value: [[int]]) effect external;\n"
        "func release() { consume() with makeMatrix(41); }\n";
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
    analyzer->source_path = "tests/workflow/workflowNestedIntArrayHelperWithActivity.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    auto* builder = ir_builder_create("workflow-vm-nested-int-array-helper-with-activity");
    assert(builder);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    auto* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode);
    VjWorkflowCompileResult compile{};
    auto* workflow = vj_workflow_compile_program(program, "release", 7, &compile);
    assert(workflow && compile.error == VJ_WORKFLOW_COMPILE_OK);
    auto* vm = vj_vm_create();
    assert(vm && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.execute_activity = execute_activity;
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
    return 0;
}
