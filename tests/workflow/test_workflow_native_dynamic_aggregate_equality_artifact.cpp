#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

#if defined(VJ_EXPECT_DYNAMIC_AGGREGATE_INEQUALITY)
constexpr const char* kExpectedBinding = "__vj.workflow.binary.json.ne";
constexpr const char* kExpectedName = "different";
constexpr const char* kExpectedSecond = "makeDifferent";
#else
constexpr const char* kExpectedBinding = "__vj.workflow.binary.json.eq";
constexpr const char* kExpectedName = "equal";
constexpr const char* kExpectedSecond = "makeSecond";
#endif

struct Host {
    size_t input_count = 0;
    size_t artifact_count = 0;
    bool result = false;
};

bool resolve_input(void* raw_context, const char* name, size_t name_length,
                  const char* type_name, size_t type_name_length,
                  VjWorkflowArgumentSpec* out_value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || type_name == nullptr || out_value == nullptr) {
        return false;
    }
    *out_value = VjWorkflowArgumentSpec{};
    if (name_length == 8 && std::memcmp(name, "position", 8) == 0 &&
        type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 5 && std::memcmp(name, "field", 5) == 0 &&
               type_name_length == 6 && std::memcmp(type_name, "string", 6) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
        out_value->string_value = "customer";
        out_value->string_length = 8;
    } else {
        return false;
    }
    ++host->input_count;
    return true;
}

bool emit_artifact(void* raw_context, const char* name, size_t name_length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || value == nullptr ||
        name_length != std::strlen(kExpectedName) ||
        std::memcmp(name, kExpectedName, name_length) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_BOOLEAN || !value->boolean_value) {
        return false;
    }
    host->result = value->boolean_value;
    ++host->artifact_count;
    return true;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 4);
    const VjWorkflowNativeOperation& second = program->operations[1];
    assert(second.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           second.binding_length == std::strlen(kExpectedSecond) &&
           std::memcmp(second.binding, kExpectedSecond, second.binding_length) == 0);
    const VjWorkflowNativeOperation& equality = program->operations[2];
    assert(equality.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           equality.binding_length == std::strlen(kExpectedBinding) &&
           std::memcmp(equality.binding, kExpectedBinding, equality.binding_length) == 0 &&
           equality.argument_count == 2 &&
           equality.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
           equality.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT);
    const VjWorkflowNativeOperation& artifact = program->operations[3];
    assert(artifact.kind == VJ_WORKFLOW_OPERATION_ARTIFACT &&
           artifact.binding_length == std::strlen(kExpectedName) &&
           std::memcmp(artifact.binding, kExpectedName, artifact.binding_length) == 0 &&
           artifact.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           artifact.arguments[0].integer_value == static_cast<int64_t>(equality.id));

    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, resolve_input,
        nullptr, nullptr, emit_artifact, nullptr};
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.input_count == 4 &&
           host.artifact_count == 1 && host.result);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
