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
namespace { bool emit_publish(void*, const char* n, size_t l, const VjWorkflowArgumentSpec* v) { return n && l == 9 && !std::memcmp(n, "published", 9) && v && v->kind == VJ_WORKFLOW_ARGUMENT_NULL; } }
int main() {
    const char* s = "func release() { publish null as published; }\n"; Arena* a = arena_create(65536); assert(a);
    auto* p = llstar_parser_create(s, a); assert(p); auto* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(p)); assert(program && !llstar_has_errors(p)); llstar_parser_destroy(p);
    auto* t = static_cast<TypeContext*>(arena_alloc(a, sizeof(TypeContext))); assert(t && type_context_init(t, a)); auto* an = semantic_analyzer_create(nullptr, t, a); assert(an && semantic_register_builtins(an) && semantic_analyze(an, program) && !an->has_errors);
    auto* b = ir_builder_create("workflow-vm-null-publish-literal"); assert(b); ir_builder_set_excluded_function(b, "release", 7); assert(ir_builder_build_program(b, program, an->symbol_table, an->module_loader)); auto* bc = bc_emit_module(ir_builder_get_module(b)); assert(bc);
    VjWorkflowCompileContext cc{static_cast<VJModuleLoader*>(an->module_loader), nullptr}; VjWorkflowCompileResult cr{}; auto* w = vj_workflow_compile_program_with_context(program, "release", 7, &cc, &cr); assert(w && cr.error == VJ_WORKFLOW_COMPILE_OK);
    auto* vm = vj_vm_create(); assert(vm && vj_vm_load_module(vm, bc) == VJ_RESULT_OK); VjWorkflowHostCallbacks cb{}; cb.emit_publish = emit_publish; auto* i = vj_workflow_vm_instance_create(vm, w, 1, &cb); assert(i); auto r = vj_workflow_vm_instance_start(i); assert(r.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && r.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_vm_instance_destroy(i); vj_vm_destroy(vm); vj_workflow_ir_destroy(w); bc_module_destroy(bc); ir_builder_destroy(b); semantic_analyzer_destroy(an); arena_destroy(a); return 0;
}
