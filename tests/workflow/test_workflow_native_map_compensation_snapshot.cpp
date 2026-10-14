#include "vj/workflow_native.hpp"

#include <cassert>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    std::mutex mutex;
    std::condition_variable condition;
    bool started = false;
    bool release = false;
    bool restored = false;
    std::vector<std::string> calls;
};

bool name_is(const VjWorkflowOperationSpec* operation, const char* expected) {
    return operation != nullptr && expected != nullptr && operation->binding != nullptr &&
           operation->binding_length == std::strlen(expected) &&
           std::memcmp(operation->binding, expected, operation->binding_length) == 0;
}

bool enumerate_records(void*, const VjWorkflowOperationSpec* operation, uint64_t* count) {
    if (operation == nullptr || count == nullptr || operation->kind != VJ_WORKFLOW_OPERATION_MAP ||
        !name_is(operation, "records")) return false;
    *count = 3;
    return true;
}

bool resolve_item(void*, const VjWorkflowOperationSpec* operation, uint64_t index,
                 VjWorkflowArgumentSpec* value) {
    if (operation == nullptr || value == nullptr || operation->kind != VJ_WORKFLOW_OPERATION_TASK || index >= 3) return false;
    *value = VjWorkflowArgumentSpec{};
    value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    value->integer_value = static_cast<int64_t>(index + 1);
    return true;
}

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec* arguments,
                      size_t argument_count, VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || arguments == nullptr || argument_count != 1 ||
        arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
    const int64_t item = arguments[0].integer_value;
    if (name_is(operation, "apply")) {
        {
            std::lock_guard<std::mutex> lock(host->mutex);
            host->calls.emplace_back("apply:" + std::to_string(item));
            if (!host->restored && item == 1) {
                host->started = true;
                host->condition.notify_all();
            }
        }
        if (!host->restored && item == 1) {
            std::unique_lock<std::mutex> lock(host->mutex);
            host->condition.wait(lock, [host]() { return host->release; });
        }
        if (item == 3 || result == nullptr) return false;
        *result = VjWorkflowArgumentSpec{};
        result->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        result->integer_value = item + 9;
        return true;
    }
    if (name_is(operation, "undo")) {
        if (result != nullptr) return false;
        std::lock_guard<std::mutex> lock(host->mutex);
        host->calls.emplace_back("undo:" + std::to_string(item));
        return true;
    }
    return false;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.enumerate_for_each = enumerate_records;
    callbacks.resolve_for_each_item = resolve_item;
    callbacks.execute_activity = execute_activity;
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    VjWorkflowNativeExecutionResult first_result{};
    std::thread runner([&]() { first_result = vj_workflow_native_instance_start(instance); });
    {
        std::unique_lock<std::mutex> lock(host.mutex);
        host.condition.wait(lock, [&host]() { return host.started; });
    }
    assert(vj_workflow_native_instance_request_map_checkpoint(instance));
    {
        std::lock_guard<std::mutex> lock(host.mutex);
        host.release = true;
    }
    host.condition.notify_all();
    runner.join();
    assert(first_result.status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowMapReduceSnapshot* snapshot =
        vj_workflow_native_instance_snapshot_map_reduce(instance);
    assert(snapshot != nullptr);
    const size_t size = vj_workflow_map_reduce_snapshot_serialized_size(snapshot);
    assert(size > 0);
    std::vector<uint8_t> bytes(size);
    assert(vj_workflow_map_reduce_snapshot_serialize(snapshot, bytes.data(), bytes.size()));
    vj_workflow_map_reduce_snapshot_destroy(snapshot);
    VjWorkflowMapReduceSnapshot* decoded =
        vj_workflow_map_reduce_snapshot_deserialize(bytes.data(), bytes.size());
    assert(decoded != nullptr);
    vj_workflow_native_instance_destroy(instance);
    host.restored = true;
    VjWorkflowNativeInstance* restored = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(restored != nullptr && vj_workflow_native_instance_restore_map_reduce(restored, decoded));
    vj_workflow_map_reduce_snapshot_destroy(decoded);
    const VjWorkflowNativeExecutionResult restored_result =
        vj_workflow_native_instance_start(restored);
    assert(restored_result.status == VJ_WORKFLOW_RUNTIME_FAILED);
    assert((host.calls == std::vector<std::string>{"apply:1", "apply:2", "apply:3", "undo:2", "undo:1"}));
    vj_workflow_native_instance_destroy(restored);
    return 0;
}
