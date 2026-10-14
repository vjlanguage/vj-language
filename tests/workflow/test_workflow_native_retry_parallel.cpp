#include "vj/workflow_native.hpp"

#include <cassert>
#include <algorithm>
#include <mutex>
#include <string>
#include <vector>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { std::mutex mutex; std::vector<std::string> calls; };

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || activity == nullptr ||
        arguments != nullptr || argument_count != 0 || out_result != nullptr ||
        !activity->host_bound) return false;
    const std::string binding(operation->binding, operation->binding_length);
    {
        std::lock_guard<std::mutex> lock(host->mutex);
        host->calls.push_back(binding);
    }
    return binding != "explode";
}
}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.execute_activity = execute_activity;
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 2, &callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_native_instance_start(instance).status == VJ_WORKFLOW_RUNTIME_FAILED);
    std::lock_guard<std::mutex> lock(host.mutex);
    std::vector<std::string> calls = host.calls;
    std::sort(calls.begin(), calls.end());
    assert((calls == std::vector<std::string>{
        "explode", "explode", "prepare", "prepare"}));
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
