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
struct Host { size_t activities = 0; };
bool execute(void* raw, const VjWorkflowOperationSpec* op, const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec* args, size_t count, VjWorkflowArgumentSpec* out) {
    auto* host = static_cast<Host*>(raw);
    if (!host || !op || !args || count != 1) return false;
    if (op->binding_length == 7 && std::memcmp(op->binding, "produce", 7) == 0) {
        if (!out || args[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER || args[0].integer_value != 41) return false;
        static const char json[] = "{\"value\":41,\"children\":null}";
        *out = VjWorkflowArgumentSpec{}; out->kind = VJ_WORKFLOW_ARGUMENT_JSON; out->string_value = json; out->string_length = sizeof(json) - 1; ++host->activities; return true;
    }
    if (op->binding_length == 7 && std::memcmp(op->binding, "consume", 7) == 0) {
        static const char json[] = "{\"value\":41,\"children\":null}";
        return out == nullptr && args[0].kind == VJ_WORKFLOW_ARGUMENT_JSON && args[0].string_length == sizeof(json) - 1 && std::memcmp(args[0].string_value, json, sizeof(json) - 1) == 0;
    }
    return false;
}
}
int main() {
    const char* source = "struct Tree<T> { value: T?, children: [Tree<T>?]? }\nactivity produce(value: int) -> Tree<int>? effect external;\nactivity consume(payload: Tree<int>?) effect external;\nfunc release() { consume() with produce(41); }\n";
    Arena* arena = arena_create(65536); assert(arena); auto* parser = llstar_parser_create(source, arena); assert(parser); auto* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser)); assert(program && !llstar_has_errors(parser)); llstar_parser_destroy(parser);
    auto* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext))); assert(types && type_context_init(types, arena)); auto* analyzer = semantic_analyzer_create(nullptr, types, arena); assert(analyzer && semantic_register_builtins(analyzer)); analyzer->source_path = "tests/workflow/workflowRecursiveNullableGenericReturningActivity.vj"; assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    auto* builder = ir_builder_create("workflow-vm-recursive-nullable-generic-returning-activity"); assert(builder); ir_builder_set_excluded_function(builder, "release", 7); assert(ir_builder_build_program(builder, program, analyzer->symbol_table, analyzer->module_loader)); auto* bytecode = bc_emit_module(ir_builder_get_module(builder)); assert(bytecode);
    VjWorkflowCompileContext context{static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path}; VjWorkflowCompileResult compile{}; auto* workflow = vj_workflow_compile_program_with_context(program, "release", 7, &context, &compile); assert(workflow && compile.error == VJ_WORKFLOW_COMPILE_OK);
    auto* vm = vj_vm_create(); assert(vm && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK); Host host; VjWorkflowHostCallbacks callbacks{}; callbacks.context = &host; callbacks.execute_activity = execute; auto* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks); assert(instance); auto result = vj_workflow_vm_instance_start(instance); assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && host.activities == 1);
    vj_workflow_vm_instance_destroy(instance); vj_vm_destroy(vm); vj_workflow_ir_destroy(workflow); bc_module_destroy(bytecode); ir_builder_destroy(builder); semantic_analyzer_destroy(analyzer); arena_destroy(arena);
}
