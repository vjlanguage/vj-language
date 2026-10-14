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
bool sink(void*, const char* name, size_t length, const VjWorkflowArgumentSpec* value) {
    static const char json[] = "{\"value\":41,\"children\":[null]}";
    return name && length == 8 && std::memcmp(name, "selected", 8) == 0 && value && value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_length == sizeof(json) - 1 && std::memcmp(value->string_value, json, sizeof(json) - 1) == 0;
}
}
int main() {
    const char* source = "struct Tree { value: int?, children: [Tree?]? }\nfunc release() { output selected from Tree { value: 41, children: [null] }; }\n";
    Arena* arena=arena_create(65536); assert(arena); auto* parser=llstar_parser_create(source,arena); assert(parser); auto* program=(ASTProgram*)llstar_parse_program(parser); assert(program&&!llstar_has_errors(parser)); llstar_parser_destroy(parser); auto* types=(TypeContext*)arena_alloc(arena,sizeof(TypeContext)); assert(types&&type_context_init(types,arena)); auto* analyzer=semantic_analyzer_create(nullptr,types,arena); assert(analyzer&&semantic_register_builtins(analyzer)); analyzer->source_path="tests/workflow/workflowRecursiveNullableGenericStaticOutput.vj"; assert(semantic_analyze(analyzer,program)&&!analyzer->has_errors); auto* builder=ir_builder_create("workflow-vm-recursive-nullable-generic-static-output"); assert(builder); ir_builder_set_excluded_function(builder,"release",7); assert(ir_builder_build_program(builder,program,analyzer->symbol_table,analyzer->module_loader)); auto* bytecode=bc_emit_module(ir_builder_get_module(builder)); assert(bytecode); VjWorkflowCompileContext context{(VJModuleLoader*)analyzer->module_loader,analyzer->source_path}; VjWorkflowCompileResult compile{}; auto* workflow=vj_workflow_compile_program_with_context(program,"release",7,&context,&compile); assert(workflow&&compile.error==VJ_WORKFLOW_COMPILE_OK); auto* vm=vj_vm_create(); assert(vm&&vj_vm_load_module(vm,bytecode)==VJ_RESULT_OK); VjWorkflowHostCallbacks callbacks{}; callbacks.emit_output=sink; auto* instance=vj_workflow_vm_instance_create(vm,workflow,1,&callbacks); assert(instance); auto result=vj_workflow_vm_instance_start(instance); assert(result.workflow_status==VJ_WORKFLOW_RUNTIME_SUCCEEDED); vj_workflow_vm_instance_destroy(instance); vj_vm_destroy(vm); vj_workflow_ir_destroy(workflow); bc_module_destroy(bytecode); ir_builder_destroy(builder); semantic_analyzer_destroy(analyzer); arena_destroy(arena);
}
