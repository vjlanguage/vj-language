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

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t count,
                      VjWorkflowArgumentSpec* result) {
    size_t* calls = static_cast<size_t*>(raw);
    assert(calls != nullptr && operation != nullptr && activity != nullptr && result == nullptr);
    if (operation->binding_length == 7 && std::memcmp(operation->binding, "consume", 7) == 0) {
        const char expected[] = "{\"id\":41,\"tags\":[\"priority\"]}";
        assert(count == 1 && arguments != nullptr &&
               arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               arguments[0].string_length == std::strlen(expected) &&
               std::memcmp(arguments[0].string_value, expected, arguments[0].string_length) == 0);
    } else {
        assert(operation->binding_length == 6 && std::memcmp(operation->binding, "finish", 6) == 0);
        assert(count == 0 && arguments == nullptr);
    }
    ++*calls;
    return activity->host_bound;
}

}  // namespace

int main() {
    const char* source =
        "struct Order { id: int, tags: [string] }\n"
        "activity consume(value: Order) effect external;\n"
        "activity finish() effect external;\n"
        "func release() {\n"
        "    parallel:\n"
        "        consume() with (Order { id: 41, tags: [\"priority\"] });\n"
        "        finish;\n"
        "}\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowStaticStructWithActivityParallel.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-static-struct-with-activity-parallel");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table,
                                    analyzer->module_loader));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileContext context{static_cast<VJModuleLoader*>(analyzer->module_loader),
                                     analyzer->source_path};
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program_with_context(
        program, "release", 7, &context, &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    size_t calls = 0;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &calls;
    callbacks.execute_activity = execute_activity;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult execution = vj_workflow_vm_instance_start(instance);
    assert(execution.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           execution.failed_operation_id == VJ_WORKFLOW_INVALID_ID && calls == 2);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
