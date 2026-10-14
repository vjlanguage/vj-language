#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>
extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);
int main() {
    const auto* p = vj_workflow_native_generated_program(); assert(p && p->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION && p->operation_count == 2);
    const auto& e = p->operations[0]; const auto& o = p->operations[1];
    assert(e.kind == VJ_WORKFLOW_OPERATION_EVALUATE && e.binding_length == 10 && !std::memcmp(e.binding, "maybeValue", 10) &&
           e.argument_count == 1 && e.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER && e.arguments[0].integer_value == 41);
    assert(o.kind == VJ_WORKFLOW_OPERATION_OUTPUT && o.binding_length == 6 && !std::memcmp(o.binding, "result", 6) &&
           o.argument_count == 1 && o.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           o.arguments[0].integer_value == static_cast<int64_t>(e.id));
    VjWorkflowHostCallbacks cb{};
    cb.emit_output = [](void*, const char* n, size_t l, const VjWorkflowArgumentSpec* v) { return n && l == 6 && !std::memcmp(n, "result", 6) && v && v->kind == VJ_WORKFLOW_ARGUMENT_NULL; };
    auto* i = vj_workflow_native_instance_create(p, 1, &cb); assert(i); auto r = vj_workflow_native_instance_start(i);
    assert(r.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && r.failed_operation_id == VJ_WORKFLOW_INVALID_ID); vj_workflow_native_instance_destroy(i); return 0;
}
