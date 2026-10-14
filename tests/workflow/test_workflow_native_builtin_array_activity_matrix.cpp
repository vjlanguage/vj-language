#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

bool expect_activity(const VjWorkflowOperationSpec* operation,
                     const VjWorkflowActivitySpec* activity,
                     const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                     VjWorkflowArgumentSpec* out_result, const char* binding,
                     const char* type_name, const char* json) {
    return operation != nullptr && activity != nullptr && arguments != nullptr &&
           out_result == nullptr && argument_count == 1 &&
           operation->binding_length == std::strlen(binding) &&
           std::memcmp(operation->binding, binding, operation->binding_length) == 0 &&
           activity->host_bound && activity->parameter_count == 1 &&
           activity->parameter_type_name_lengths[0] == std::strlen(type_name) &&
           std::memcmp(activity->parameter_type_names[0], type_name,
                       activity->parameter_type_name_lengths[0]) == 0 &&
           arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           arguments[0].string_value != nullptr &&
           arguments[0].string_length == std::strlen(json) &&
           std::memcmp(arguments[0].string_value, json, arguments[0].string_length) == 0;
}

bool execute_activity(void*, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    if (operation == nullptr || operation->binding == nullptr) return false;
    if (std::strcmp(operation->binding, "consumeFloats") == 0) {
        return expect_activity(operation, activity, arguments, argument_count, out_result,
                               "consumeFloats", "[float]", "[1.5,2.25]");
    }
    if (std::strcmp(operation->binding, "consumeBools") == 0) {
        return expect_activity(operation, activity, arguments, argument_count, out_result,
                               "consumeBools", "[bool]", "[true,false]");
    }
    if (std::strcmp(operation->binding, "consumeStrings") == 0) {
        return expect_activity(operation, activity, arguments, argument_count, out_result,
                               "consumeStrings", "[string]", "[\"ready\",\"done\"]");
    }
    if (std::strcmp(operation->binding, "consumeObjects") == 0) {
        return expect_activity(operation, activity, arguments, argument_count, out_result,
                               "consumeObjects", "[object]", "[{\"value\":41},{\"value\":42}]");
    }
    if (std::strcmp(operation->binding, "consumeIntMatrix") == 0) {
        return expect_activity(operation, activity, arguments, argument_count, out_result,
                               "consumeIntMatrix", "[[int]]", "[[1,2],[3,4]]");
    }
    if (std::strcmp(operation->binding, "consumeFloatMatrix") == 0) {
        return expect_activity(operation, activity, arguments, argument_count, out_result,
                               "consumeFloatMatrix", "[[float]]", "[[1.5,2.25],[3.5,4.75]]");
    }
    return false;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 6);
    VjWorkflowHostCallbacks callbacks{};
    callbacks.execute_activity = execute_activity;
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
