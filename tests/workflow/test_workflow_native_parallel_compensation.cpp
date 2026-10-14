#include "vj/workflow_native.hpp"

#include <cassert>
#include <mutex>
#include <string>
#include <vector>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host {
    std::mutex mutex;
    std::vector<std::string> calls;
};

bool name_is(const VjWorkflowOperationSpec* operation, const char* expected) {
    if (operation == nullptr || expected == nullptr || operation->binding == nullptr) return false;
    const std::string actual(operation->binding, operation->binding_length);
    return actual == expected;
}

bool enumerate_records(void*, const VjWorkflowOperationSpec* operation, uint64_t* count) {
    if (operation == nullptr || count == nullptr || operation->kind != VJ_WORKFLOW_OPERATION_MAP ||
        !name_is(operation, "records")) return false;
    *count = 2;
    return true;
}

bool resolve_item(void*, const VjWorkflowOperationSpec* operation, uint64_t index,
                 VjWorkflowArgumentSpec* value) {
    if (operation == nullptr || value == nullptr || operation->kind != VJ_WORKFLOW_OPERATION_TASK ||
        index >= 2) return false;
    *value = VjWorkflowArgumentSpec{};
    value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    value->integer_value = static_cast<int64_t>(index + 1);
    return true;
}

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec* arguments,
                      size_t argument_count, VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr) return false;
    if (name_is(operation, "apply")) {
        if (arguments == nullptr || argument_count != 1 ||
            arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER || result == nullptr) return false;
        {
            std::lock_guard<std::mutex> lock(host->mutex);
            host->calls.push_back("apply:" + std::to_string(arguments[0].integer_value));
        }
        *result = VjWorkflowArgumentSpec{};
        result->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        result->integer_value = arguments[0].integer_value + 10;
        return true;
    }
    if (name_is(operation, "undo")) {
        if (arguments == nullptr || argument_count != 1 ||
            arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER || result != nullptr) return false;
        std::lock_guard<std::mutex> lock(host->mutex);
        host->calls.push_back("undo:" + std::to_string(arguments[0].integer_value));
        return true;
    }
    if (name_is(operation, "explode")) {
        if (arguments != nullptr || argument_count != 0 || result != nullptr) return false;
        std::lock_guard<std::mutex> lock(host->mutex);
        host->calls.push_back("explode");
        return false;
    }
    return false;
}
}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.enumerate_for_each = enumerate_records;
    callbacks.resolve_for_each_item = resolve_item;
    callbacks.execute_activity = execute_activity;
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 2, &callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_native_instance_start(instance).status == VJ_WORKFLOW_RUNTIME_FAILED);
    std::lock_guard<std::mutex> lock(host.mutex);
    assert(host.calls.size() == 5);
    assert(host.calls[3] == "undo:2" && host.calls[4] == "undo:1");
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
