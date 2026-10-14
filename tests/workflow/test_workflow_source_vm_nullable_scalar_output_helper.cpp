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
bool emit_output(void*, const char* n, size_t l, const VjWorkflowArgumentSpec* v) {
    return n && l == 6 && !std::memcmp(n, "result", 6) && v && v->kind == VJ_WORKFLOW_ARGUMENT_NULL;
}
}
int main() {
    const char* source = "func maybeValue(value: int) -> int? { return null; }\nfunc release() { output result from maybeValue(41); }\n";
    Arena* arena = arena_create(64 * 1024); assert(arena); bool error = false;
    auto* program = test_parse_program_llstar(source, arena, &error); assert(program && !error);
    auto* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext))); assert(types && type_context_init(types, arena));
    auto* analyzer = semantic_analyzer_create(nullptr, types, arena); assert(analyzer && semantic_register_builtins(analyzer));
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    auto* builder = ir_builder_create("workflow-vm-nullable-scalar-output-helper"); assert(builder);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    auto* bytecode = bc_emit_module(ir_builder_get_module(builder)); assert(bytecode);
    VjWorkflowCompileResult compile{}; auto* workflow = vj_workflow_compile_program(program, "release", 7, &compile);
    assert(workflow && compile.error == VJ_WORKFLOW_COMPILE_OK);
    auto* vm = vj_vm_create(); assert(vm && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    VjWorkflowHostCallbacks callbacks{}; callbacks.emit_output = emit_output;
    auto* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks); assert(instance);
    auto result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_vm_instance_destroy(instance); vj_vm_destroy(vm); vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode); ir_builder_destroy(builder); semantic_analyzer_destroy(analyzer); arena_destroy(arena); return 0;
}
