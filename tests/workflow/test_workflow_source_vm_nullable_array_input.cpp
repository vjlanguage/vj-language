#include "../parser/llstar_test_helpers.h"
#include "vj/arena.hpp"
#include "vj/bytecode.hpp"
#include "vj/ir_builder.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/vm.hpp"
#include "vj/workflow_compiler.hpp"
#include "vj/workflow_vm.hpp"
#include "../../src/workflow/runtime/workflow_argument_validation.hpp"
#include <cassert>
#include <cstring>

namespace {
ASTProgram* parse(Arena* a, const char* s) {
    auto* p = llstar_parser_create(s, a); assert(p);
    auto* r = reinterpret_cast<ASTProgram*>(llstar_parse_program(p));
    assert(r && !llstar_has_errors(p)); llstar_parser_destroy(p); return r;
}
bool resolve(void*, const char* n, size_t nl, const char* t, size_t tl,
             VjWorkflowArgumentSpec* out) {
    if (nl != 6 || std::memcmp(n, "values", 6) || tl != 6 ||
        std::memcmp(t, "[int?]", 6) || !out) return false;
    *out = VjWorkflowArgumentSpec{}; out->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    out->string_value = "[41,null,42]"; out->string_length = 12; return true;
}
bool execute(void*, const VjWorkflowOperationSpec* op,
             const VjWorkflowActivitySpec* act,
             const VjWorkflowArgumentSpec* args, size_t count,
             VjWorkflowArgumentSpec* result) {
    return op && act && args && !result && count == 1 &&
        op->binding_length == 15 && !std::memcmp(op->binding, "consumeNullable", 15) &&
        act->parameter_count == 1 && act->parameter_type_name_lengths[0] == 6 &&
        !std::memcmp(act->parameter_type_names[0], "[int?]", 6) &&
        args[0].kind == VJ_WORKFLOW_ARGUMENT_JSON && args[0].string_length == 12 &&
        !std::memcmp(args[0].string_value, "[41,null,42]", 12);
}
}
int main() {
    const char* source = "activity consumeNullable(values: [int?]) effect external;\n"
                         "func release() { input values: [int?]; consumeNullable(values); }\n";
    Arena* a = arena_create(65536); assert(a); auto* p = parse(a, source);
    auto* types = static_cast<TypeContext*>(arena_alloc(a, sizeof(TypeContext)));
    assert(types && type_context_init(types, a));
    auto* an = semantic_analyzer_create(nullptr, types, a);
    assert(an && semantic_register_builtins(an) && semantic_analyze(an, p) && !an->has_errors);
    auto* b = ir_builder_create("workflow-vm-nullable-array-input"); assert(b);
    ir_builder_set_excluded_function(b, "release", 7);
    assert(ir_builder_build_program(b, p, an->symbol_table, nullptr));
    auto* bc = bc_emit_module(ir_builder_get_module(b)); assert(bc);
    VjWorkflowCompileResult cr{}; auto* w = vj_workflow_compile_program(p, "release", 7, &cr);
    assert(w && cr.error == VJ_WORKFLOW_COMPILE_OK); auto* vm = vj_vm_create(); assert(vm);
    assert(vj_vm_load_module(vm, bc) == VJ_RESULT_OK);
    VjWorkflowHostCallbacks cb{}; cb.resolve_input = resolve; cb.execute_activity = execute;
    auto* i = vj_workflow_vm_instance_create(vm, w, 1, &cb); assert(i);
    auto r = vj_workflow_vm_instance_start(i);
    assert(r.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    vj_workflow_vm_instance_destroy(i); vj_vm_destroy(vm); vj_workflow_ir_destroy(w);
    bc_module_destroy(bc); ir_builder_destroy(b); semantic_analyzer_destroy(an); arena_destroy(a);
}
