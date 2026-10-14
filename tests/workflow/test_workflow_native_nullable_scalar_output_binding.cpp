#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>
extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);
namespace {
bool resolve_input(void*, const char* n, size_t nl, const char* t, size_t tl, VjWorkflowArgumentSpec* o) {
    if (!o || !n || !t || nl != 5 || std::memcmp(n, "value", 5) || tl != 4 || std::memcmp(t, "int?", 4)) return false;
    *o = VjWorkflowArgumentSpec{}; o->kind = VJ_WORKFLOW_ARGUMENT_NULL; return true;
}
bool emit_output(void*, const char* n, size_t l, const VjWorkflowArgumentSpec* v) {
    return n && l == 6 && !std::memcmp(n, "result", 6) && v && v->kind == VJ_WORKFLOW_ARGUMENT_NULL;
}
}
int main() {
    const auto* p = vj_workflow_native_generated_program();
    assert(p && p->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION && p->operation_count == 1);
    const auto& o = p->operations[0];
    assert(o.kind == VJ_WORKFLOW_OPERATION_OUTPUT && o.binding_length == 6 && !std::memcmp(o.binding, "result", 6) &&
           o.argument_count == 1 && o.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           o.arguments[0].string_length == 5 && !std::memcmp(o.arguments[0].string_value, "value", 5));
    VjWorkflowHostCallbacks cb{}; cb.resolve_input = resolve_input; cb.emit_output = emit_output;
    auto* i = vj_workflow_native_instance_create(p, 1, &cb); assert(i);
    auto r = vj_workflow_native_instance_start(i);
    assert(r.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && r.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(i); return 0;
}
