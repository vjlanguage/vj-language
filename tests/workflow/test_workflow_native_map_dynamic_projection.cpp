#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { size_t inputs = 0, maps = 0, outputs = 0, publishes = 0, artifacts = 0; };
bool name_is(const char* name, size_t length, const char* expected) {
    return name && expected && length == std::strlen(expected) && !std::memcmp(name, expected, length);
}
bool enumerate_records(void*, const VjWorkflowOperationSpec* op, uint64_t* count) {
    if (!op || !count || op->kind != VJ_WORKFLOW_OPERATION_MAP ||
        !name_is(op->binding, op->binding_length, "records")) return false;
    *count = 3; return true;
}
bool resolve_item(void*, const VjWorkflowOperationSpec* op, uint64_t index, VjWorkflowArgumentSpec* out) {
    if (!op || !out || op->kind != VJ_WORKFLOW_OPERATION_TASK || index >= 3) return false;
    *out = VjWorkflowArgumentSpec{}; out->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    out->integer_value = static_cast<int64_t>(index + 41); return true;
}
bool resolve_input(void* raw, const char* name, size_t length, const char* type, size_t type_length,
                   VjWorkflowArgumentSpec* out) {
    auto* host = static_cast<Host*>(raw);
    if (!host || !out || !type || !name_is(name, length, "position") || type_length != 3 ||
        std::memcmp(type, "int", 3)) return false;
    *out = VjWorkflowArgumentSpec{}; out->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    out->integer_value = 1; ++host->inputs; return true;
}
bool execute_activity(void* raw, const VjWorkflowOperationSpec* op, const VjWorkflowActivitySpec*,
                      const VjWorkflowArgumentSpec* args, size_t count, VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw);
    if (!host || !op || !args || count != 1 || !result || args[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER)
        return false;
    static constexpr char envelope[] = "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}";
    static constexpr char tree[] = "{\"value\":7,\"children\":[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]}]}";
    const char* json = name_is(op->binding, op->binding_length, "mapEnvelopeDynamicProjection") ? envelope : tree;
    if (!name_is(op->binding, op->binding_length, "mapEnvelopeDynamicProjection") &&
        !name_is(op->binding, op->binding_length, "mapTreeDynamicProjection")) return false;
    *result = VjWorkflowArgumentSpec{}; result->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    result->string_value = json; result->string_length = std::strlen(json); ++host->maps; return true;
}
bool sink(void* raw, const char* name, size_t length, const VjWorkflowArgumentSpec* value,
          const char* envelope, const char* tree, size_t* count) {
    auto* host = static_cast<Host*>(raw);
    if (!host || !value || !count || (!name_is(name, length, envelope) && !name_is(name, length, tree))) return false;
    if (name_is(name, length, envelope)) {
        if (value->kind != VJ_WORKFLOW_ARGUMENT_INTEGER || value->integer_value != 7) return false;
    } else if (value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_length != std::strlen("{\"value\":7,\"children\":[]}") ||
               std::memcmp(value->string_value, "{\"value\":7,\"children\":[]}", value->string_length)) return false;
    ++*count; return true;
}
bool output(void* r, const char* n, size_t l, const VjWorkflowArgumentSpec* v) { return sink(r,n,l,v,"mappedEnvelopeDynamicId","mappedTreeDynamicChild",&static_cast<Host*>(r)->outputs); }
bool publish(void* r, const char* n, size_t l, const VjWorkflowArgumentSpec* v) { return sink(r,n,l,v,"publishedMappedEnvelopeDynamicId","publishedMappedTreeDynamicChild",&static_cast<Host*>(r)->publishes); }
bool artifact(void* r, const char* n, size_t l, const VjWorkflowArgumentSpec* v) { return sink(r,n,l,v,"packagedMappedEnvelopeDynamicId","packagedMappedTreeDynamicChild",&static_cast<Host*>(r)->artifacts); }
}

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION);
    Host host; VjWorkflowHostCallbacks callbacks{}; callbacks.context = &host;
    callbacks.enumerate_for_each = enumerate_records; callbacks.resolve_for_each_item = resolve_item;
    callbacks.resolve_input = resolve_input; callbacks.execute_activity = execute_activity;
    callbacks.emit_output = output; callbacks.emit_publish = publish; callbacks.emit_artifact = artifact;
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks); assert(instance);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && result.failed_operation_id == VJ_WORKFLOW_INVALID_ID &&
           host.inputs == 6 && host.maps == 6 && host.outputs == 2 && host.publishes == 2 && host.artifacts == 2);
    vj_workflow_native_instance_destroy(instance); return 0;
}
