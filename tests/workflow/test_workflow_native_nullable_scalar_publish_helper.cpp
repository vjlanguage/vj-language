#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>
extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);
int main() {
    const auto* p = vj_workflow_native_generated_program(); assert(p && p->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION && p->operation_count == 2);
    const auto& e = p->operations[0]; const auto& s = p->operations[1];
    assert(e.kind == VJ_WORKFLOW_OPERATION_EVALUATE && e.binding_length == 10 && !std::memcmp(e.binding, "maybeValue", 10) && e.argument_count == 1 && e.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER && e.arguments[0].integer_value == 41);
    assert(s.kind == VJ_WORKFLOW_OPERATION_PUBLISH && s.binding_length == 9 && !std::memcmp(s.binding, "published", 9) && s.argument_count == 1 && s.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT && s.arguments[0].integer_value == static_cast<int64_t>(e.id));
    VjWorkflowHostCallbacks cb{}; cb.emit_publish = [](void*, const char* n, size_t l, const VjWorkflowArgumentSpec* v) { return n && l == 9 && !std::memcmp(n, "published", 9) && v && v->kind == VJ_WORKFLOW_ARGUMENT_NULL; };
    auto* i = vj_workflow_native_instance_create(p, 1, &cb); assert(i); auto r = vj_workflow_native_instance_start(i); assert(r.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && r.failed_operation_id == VJ_WORKFLOW_INVALID_ID); vj_workflow_native_instance_destroy(i); return 0;
}
