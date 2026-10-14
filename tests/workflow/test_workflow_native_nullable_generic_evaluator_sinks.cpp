#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { size_t outputs = 0; size_t publishes = 0; size_t artifacts = 0; };

bool match(const char* name, size_t length, const char* expected_name,
           const VjWorkflowArgumentSpec* value, VjWorkflowArgumentKind kind,
           const char* json = nullptr) {
    return name != nullptr && expected_name != nullptr && value != nullptr &&
           length == std::strlen(expected_name) && std::memcmp(name, expected_name, length) == 0 &&
           value->kind == kind && (json == nullptr ||
           (value->string_value != nullptr && value->string_length == std::strlen(json) &&
            std::memcmp(value->string_value, json, value->string_length) == 0));
}

bool output(void* raw, const char* name, size_t length, const VjWorkflowArgumentSpec* value) {
    Host* host = static_cast<Host*>(raw);
    if (host == nullptr || !match(name, length, "result", value, VJ_WORKFLOW_ARGUMENT_JSON,
                                   "{\"value\":41}")) return false;
    ++host->outputs; return true;
}
bool publish(void* raw, const char* name, size_t length, const VjWorkflowArgumentSpec* value) {
    Host* host = static_cast<Host*>(raw);
    if (host == nullptr || !match(name, length, "published", value, VJ_WORKFLOW_ARGUMENT_NULL)) return false;
    ++host->publishes; return true;
}
bool artifact(void* raw, const char* name, size_t length, const VjWorkflowArgumentSpec* value) {
    Host* host = static_cast<Host*>(raw);
    if (host == nullptr || !match(name, length, "packaged", value, VJ_WORKFLOW_ARGUMENT_JSON,
                                   "{\"value\":43}")) return false;
    ++host->artifacts; return true;
}
}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 6);
    for (size_t index = 0; index < 6; index += 2) {
        assert(program->operations[index].kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
               program->operations[index + 1].arguments[0].kind ==
                   VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
               program->operations[index + 1].arguments[0].integer_value ==
                   static_cast<int64_t>(program->operations[index].id));
    }
    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, nullptr, output, publish, artifact, nullptr};
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.outputs == 1 &&
           host.publishes == 1 && host.artifacts == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
