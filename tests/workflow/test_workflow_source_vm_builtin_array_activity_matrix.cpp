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
    ASTProgram* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    assert(program != nullptr && !llstar_has_errors(parser));
    llstar_parser_destroy(parser);
    return program;
}

bool expect_activity(const VjWorkflowOperationSpec* operation,
                     const VjWorkflowActivitySpec* activity,
                     const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                     VjWorkflowArgumentSpec* out_result, const char* binding,
                     const char* type_name, const char* json) {
    return operation != nullptr && activity != nullptr && arguments != nullptr &&
           out_result == nullptr && argument_count == 1 &&
           operation->binding_length == std::strlen(binding) &&
           std::memcmp(operation->binding, binding, operation->binding_length) == 0 &&
           activity->host_bound && activity->parameter_count == 1 &&
           activity->parameter_type_name_lengths[0] == std::strlen(type_name) &&
           std::memcmp(activity->parameter_type_names[0], type_name,
                       activity->parameter_type_name_lengths[0]) == 0 &&
           arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           arguments[0].string_value != nullptr &&
           arguments[0].string_length == std::strlen(json) &&
           std::memcmp(arguments[0].string_value, json, arguments[0].string_length) == 0;
}

bool execute_activity(void*, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    if (operation == nullptr || operation->binding == nullptr) return false;
    if (std::strcmp(operation->binding, "consumeFloats") == 0) {
        return expect_activity(operation, activity, arguments, argument_count, out_result,
                               "consumeFloats", "[float]", "[1.5,2.25]");
    }
    if (std::strcmp(operation->binding, "consumeBools") == 0) {
        return expect_activity(operation, activity, arguments, argument_count, out_result,
                               "consumeBools", "[bool]", "[true,false]");
    }
    if (std::strcmp(operation->binding, "consumeStrings") == 0) {
        return expect_activity(operation, activity, arguments, argument_count, out_result,
                               "consumeStrings", "[string]", "[\"ready\",\"done\"]");
    }
    if (std::strcmp(operation->binding, "consumeObjects") == 0) {
        return expect_activity(operation, activity, arguments, argument_count, out_result,
                               "consumeObjects", "[object]", "[{\"value\":41},{\"value\":42}]");
    }
    if (std::strcmp(operation->binding, "consumeIntMatrix") == 0) {
        return expect_activity(operation, activity, arguments, argument_count, out_result,
                               "consumeIntMatrix", "[[int]]", "[[1,2],[3,4]]");
    }
    if (std::strcmp(operation->binding, "consumeFloatMatrix") == 0) {
        return expect_activity(operation, activity, arguments, argument_count, out_result,
                               "consumeFloatMatrix", "[[float]]", "[[1.5,2.25],[3.5,4.75]]");
    }
    return false;
}

}  // namespace

int main() {
    const char* source =
        "activity consumeFloats(values: [float]) effect external;\n"
        "activity consumeBools(values: [bool]) effect external;\n"
        "activity consumeStrings(values: [string]) effect external;\n"
        "activity consumeObjects(values: [object]) effect external;\n"
        "activity consumeIntMatrix(values: [[int]]) effect external;\n"
        "activity consumeFloatMatrix(values: [[float]]) effect external;\n"
        "func release() {\n"
        "  consumeFloats() with ([1.5, 2.25]);\n"
        "  consumeBools() with ([true, false]);\n"
        "  consumeStrings() with ([\"ready\", \"done\"]);\n"
        "  consumeObjects() with ([{value: 41}, {value: 42}]);\n"
        "  consumeIntMatrix() with ([[1, 2], [3, 4]]);\n"
        "  consumeFloatMatrix() with ([[1.5, 2.25], [3.5, 4.75]]);\n"
        "}\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer) &&
           semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-builtin-array-activity-matrix");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.execute_activity = execute_activity;
    VjWorkflowVmInstance* instance =
        vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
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
