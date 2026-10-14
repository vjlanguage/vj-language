#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>
extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);
namespace {
bool resolve(void*, const char* n, size_t nl, const char* t, size_t tl, VjWorkflowArgumentSpec* out) {
    static const char type[] = "EnvelopeAlias<Order>";
    static const char json[] = "{\"value\":{\"id\":41},\"history\":[{\"id\":40}]}";
    if (!out || nl != 7 || std::memcmp(n, "payload", 7) || tl != sizeof(type)-1 || std::memcmp(t, type, tl)) return false;
    *out = VjWorkflowArgumentSpec{}; out->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    out->string_value = json; out->string_length = sizeof(json)-1; return true;
}
bool activity(void*, const VjWorkflowOperationSpec* op, const VjWorkflowActivitySpec* a,
              const VjWorkflowArgumentSpec* args, size_t count, VjWorkflowArgumentSpec* result) {
    static const char type[] = "EnvelopeAlias<Order>";
    static const char json[] = "{\"value\":{\"id\":41},\"history\":[{\"id\":40}]}";
    return op && a && args && !result && count == 1 && op->binding_length == 7 &&
           !std::memcmp(op->binding, "consume", 7) && a->host_bound && a->parameter_count == 1 &&
           a->parameter_type_name_lengths[0] == sizeof(type)-1 &&
           !std::memcmp(a->parameter_type_names[0], type, sizeof(type)-1) &&
           args[0].kind == VJ_WORKFLOW_ARGUMENT_JSON && args[0].string_length == sizeof(json)-1 &&
           !std::memcmp(args[0].string_value, json, sizeof(json)-1);
}
}
int main() {
    const auto* p = vj_workflow_native_generated_program();
    assert(p && p->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION && p->operation_count == 1);
    VjWorkflowHostCallbacks cb{}; cb.resolve_input = resolve; cb.execute_activity = activity;
    auto* i = vj_workflow_native_instance_create(p, 1, &cb); assert(i);
    const auto r = vj_workflow_native_instance_start(i);
    assert(r.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && r.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(i);
}
