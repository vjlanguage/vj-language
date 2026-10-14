#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>
extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);
namespace { bool emit_publish(void*, const char* n, size_t l, const VjWorkflowArgumentSpec* v) { return n && l == 9 && !std::memcmp(n, "published", 9) && v && v->kind == VJ_WORKFLOW_ARGUMENT_NULL; } }
int main() { const auto* p = vj_workflow_native_generated_program(); assert(p && p->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION && p->operation_count == 1); const auto& o = p->operations[0]; assert(o.kind == VJ_WORKFLOW_OPERATION_PUBLISH && o.binding_length == 9 && !std::memcmp(o.binding, "published", 9) && o.argument_count == 1 && o.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_NULL); VjWorkflowHostCallbacks cb{}; cb.emit_publish = emit_publish; auto* i = vj_workflow_native_instance_create(p, 1, &cb); assert(i); auto r = vj_workflow_native_instance_start(i); assert(r.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && r.failed_operation_id == VJ_WORKFLOW_INVALID_ID); vj_workflow_native_instance_destroy(i); }
