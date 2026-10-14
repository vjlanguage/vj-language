#include "vj/workflow.hpp"
#include "vj/workflow_native.hpp"
#include "vj/workflow_runtime.hpp"
#include "vj/workflow_state_store.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

std::vector<std::string> trace;
std::vector<int64_t> received_item_values;
std::vector<VjWorkflowArgumentKind> received_scalar_item_kinds;
std::vector<double> received_scalar_item_floats;
std::vector<std::string> received_scalar_item_strings;
std::atomic<int> parallel_active{0};
std::atomic<int> parallel_peak{0};
std::atomic<int> parallel_sibling_completed{0};
std::mutex blocked_map_mutex;
std::condition_variable blocked_map_condition;
bool blocked_map_enabled = false;
bool blocked_map_started = false;
bool blocked_map_release = false;

struct SuspensionHost {
    std::vector<VjWorkflowOperationId> waits;
    std::vector<VjWorkflowOperationId> timeouts;
    std::vector<VjWorkflowOperationId> cancelled_timeouts;
};

struct FanoutHost {
    uint64_t item_count;
    std::vector<VjWorkflowOperationId> waits;
};

struct ScalarFanoutHost {
    uint64_t item_count;
};

void prepare() {
    trace.emplace_back("prepare");
}

void publish() {
    trace.emplace_back("publish");
}

int64_t received_native_argument = 0;

void prepare_with_input(const VjWorkflowArgumentSpec* arguments, size_t argument_count) {
    assert(arguments != nullptr && argument_count == 1);
    assert(arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER);
    received_native_argument = arguments[0].integer_value;
}

void record_item_input(const VjWorkflowArgumentSpec* arguments, size_t argument_count) {
    assert(arguments != nullptr && argument_count == 1);
    assert(arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER);
    received_item_values.push_back(arguments[0].integer_value);
}

bool normalize_item_result(const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                           VjWorkflowArgumentSpec* out_result) {
    if (arguments == nullptr || argument_count != 1 || out_result == nullptr ||
        arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) {
        return false;
    }
    if (blocked_map_enabled && arguments[0].integer_value == 20) {
        std::unique_lock<std::mutex> lock(blocked_map_mutex);
        blocked_map_started = true;
        blocked_map_condition.notify_all();
        blocked_map_condition.wait(lock, []() { return blocked_map_release; });
    }
    *out_result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER,
                                         arguments[0].integer_value * 3};
    return true;
}

bool sum_item_results(const VjWorkflowArgumentSpec* values, size_t value_count,
                      VjWorkflowArgumentSpec* out_result) {
    if (values == nullptr || value_count != 2 || out_result == nullptr) return false;
    int64_t total = 0;
    for (size_t index = 0; index < value_count; ++index) {
        if (values[index].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
        total += values[index].integer_value;
    }
    *out_result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, total};
    return true;
}

void accepted() {
    trace.emplace_back("accepted");
}

void rejected() {
    trace.emplace_back("rejected");
}

bool is_approved() {
    return true;
}

bool is_paid() {
    return false;
}

bool is_canceled() {
    return true;
}

int durable_choice_evaluations = 0;

bool is_durable_choice() {
    ++durable_choice_evaluations;
    return true;
}

void ship() {
    trace.emplace_back("ship");
}

void cancel() {
    trace.emplace_back("cancel");
}

void request_payment() {
    trace.emplace_back("requestPayment");
}

void record_parallel_task() {
    const int active = parallel_active.fetch_add(1) + 1;
    int observed_peak = parallel_peak.load();
    while (active > observed_peak &&
           !parallel_peak.compare_exchange_weak(observed_peak, active)) {
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    parallel_active.fetch_sub(1);
}

void record_parallel_sibling() {
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    parallel_sibling_completed.fetch_add(1);
}

bool reject_parallel_activity(void* /*context*/, const VjWorkflowOperationSpec* operation,
                              const VjWorkflowActivitySpec* /*activity*/,
                              const VjWorkflowArgumentSpec* /*arguments*/,
                              size_t /*argument_count*/, VjWorkflowArgumentSpec* /*out_result*/) {
    return operation != nullptr && operation->id != 31;
}

void before_cancel() {
    trace.emplace_back("beforeCancel");
}

void after_cancel() {
    trace.emplace_back("afterCancel");
}

bool register_wait(void* raw_context, const VjWorkflowOperationSpec* operation,
                   const VjWorkflowExecutionContext* /*unused*/) {
    auto* host = static_cast<SuspensionHost*>(raw_context);
    if (host == nullptr || operation == nullptr) {
        return false;
    }
    host->waits.push_back(operation->id);
    return true;
}

bool register_timeout(void* raw_context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowExecutionContext* /*unused*/) {
    auto* host = static_cast<SuspensionHost*>(raw_context);
    if (host == nullptr || operation == nullptr) return false;
    host->timeouts.push_back(operation->id);
    return true;
}

void cancel_timeout(void* raw_context, VjWorkflowOperationId operation_id) {
    auto* host = static_cast<SuspensionHost*>(raw_context);
    if (host != nullptr) host->cancelled_timeouts.push_back(operation_id);
}

bool enumerate_for_each(void* raw_context, const VjWorkflowOperationSpec* operation,
                        uint64_t* item_count) {
    auto* host = static_cast<FanoutHost*>(raw_context);
    return host != nullptr && operation != nullptr && item_count != nullptr &&
           (operation->kind == VJ_WORKFLOW_OPERATION_FOR_EACH ||
            operation->kind == VJ_WORKFLOW_OPERATION_MAP) &&
           operation->binding_length == std::strlen("items") &&
           std::memcmp(operation->binding, "items", operation->binding_length) == 0 &&
           ((*item_count = host->item_count), true);
}

bool register_fanout_wait(void* raw_context, const VjWorkflowOperationSpec* operation,
                          const VjWorkflowExecutionContext* /*unused*/) {
    auto* host = static_cast<FanoutHost*>(raw_context);
    if (host == nullptr || operation == nullptr) return false;
    host->waits.push_back(operation->id);
    return true;
}

bool resolve_for_each_item(void* raw_context, const VjWorkflowOperationSpec* operation,
                           uint64_t iteration_index, VjWorkflowArgumentSpec* out_item) {
    auto* host = static_cast<FanoutHost*>(raw_context);
    if (host == nullptr || operation == nullptr || out_item == nullptr ||
        iteration_index >= host->item_count) return false;
    *out_item = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER,
                                       static_cast<int64_t>(iteration_index + 20), 0.0, false, nullptr, 0};
    return true;
}

void record_scalar_item_input(const VjWorkflowArgumentSpec* arguments, size_t argument_count) {
    assert(arguments != nullptr && argument_count == 1);
    received_scalar_item_kinds.push_back(arguments[0].kind);
    switch (arguments[0].kind) {
        case VJ_WORKFLOW_ARGUMENT_INTEGER:
            assert(arguments[0].integer_value == 10);
            break;
        case VJ_WORKFLOW_ARGUMENT_BOOLEAN:
            assert(arguments[0].boolean_value);
            break;
        case VJ_WORKFLOW_ARGUMENT_FLOAT:
            received_scalar_item_floats.push_back(arguments[0].float_value);
            assert(arguments[0].float_value == 2.5);
            break;
        case VJ_WORKFLOW_ARGUMENT_STRING:
            received_scalar_item_strings.emplace_back(arguments[0].string_value,
                                                       arguments[0].string_length);
            assert(received_scalar_item_strings.back() == "item");
            break;
        case VJ_WORKFLOW_ARGUMENT_NULL:
            break;
        default:
            assert(false);
    }
}

bool enumerate_scalar_for_each(void* raw_context, const VjWorkflowOperationSpec* operation,
                               uint64_t* item_count) {
    auto* host = static_cast<ScalarFanoutHost*>(raw_context);
    return host != nullptr && operation != nullptr && item_count != nullptr &&
           operation->kind == VJ_WORKFLOW_OPERATION_FOR_EACH &&
           operation->binding_length == std::strlen("scalarItems") &&
           std::memcmp(operation->binding, "scalarItems", operation->binding_length) == 0 &&
           ((*item_count = host->item_count), true);
}

bool resolve_scalar_for_each_item(void* raw_context, const VjWorkflowOperationSpec* operation,
                                  uint64_t iteration_index, VjWorkflowArgumentSpec* out_item) {
    auto* host = static_cast<ScalarFanoutHost*>(raw_context);
    if (host == nullptr || operation == nullptr || out_item == nullptr ||
        iteration_index >= host->item_count) return false;
    switch (iteration_index) {
        case 0:
            *out_item = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 10, 0.0, false,
                                               nullptr, 0};
            return true;
        case 1:
            *out_item = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_BOOLEAN, 0, 0.0, true,
                                               nullptr, 0};
            return true;
        case 2:
            *out_item = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_FLOAT, 0, 2.5, false,
                                               nullptr, 0};
            return true;
        case 3:
            *out_item = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false,
                                               "item", 4};
            return true;
        case 4:
            *out_item = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_NULL, 0, 0.0, false,
                                               nullptr, 0};
            return true;
        default:
            return false;
    }
}

} // namespace

// NOLINTNEXTLINE(bugprone-exception-escape): standalone test entry; uncaught exceptions terminate the test process.
int main() {
    const VjWorkflowNativeOperation operations[] = {
        {1, VJ_WORKFLOW_OPERATION_TASK, "prepare", 7, prepare, nullptr, 0},
        {2, VJ_WORKFLOW_OPERATION_TASK, "publish", 7, publish, nullptr, 0},
    };
    const VjWorkflowOperationId root_operations[] = {1, 2};
    const VjWorkflowNativeBlock blocks[] = {{1, root_operations, 2}};
    const VjWorkflowNativeProgram program{
        VJ_WORKFLOW_NATIVE_ABI_VERSION, operations, sizeof(operations) / sizeof(operations[0]),
        blocks, sizeof(blocks) / sizeof(blocks[0]), nullptr, 0, 1};

    const VjWorkflowNativeExecutionResult result = vj_workflow_native_execute(&program, 2);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    assert((trace == std::vector<std::string>{"prepare", "publish"}));

    const VjWorkflowNativeOperation failing_parallel_operations[] = {
        {30, VJ_WORKFLOW_OPERATION_PARALLEL, nullptr, 0, nullptr, nullptr,
         VJ_WORKFLOW_JOIN_MODE_NONE},
        {31, VJ_WORKFLOW_OPERATION_TASK, "failParallel", 12, nullptr, nullptr, 0},
        {32, VJ_WORKFLOW_OPERATION_TASK, "parallelSibling", 15, record_parallel_sibling,
         nullptr, 0},
    };
    const VjWorkflowOperationId failing_parallel_root_operations[] = {30};
    const VjWorkflowOperationId failing_parallel_first_operations[] = {31};
    const VjWorkflowOperationId failing_parallel_second_operations[] = {32};
    const VjWorkflowNativeBlock failing_parallel_blocks[] = {
        {1, failing_parallel_root_operations, 1},
        {2, failing_parallel_first_operations, 1},
        {3, failing_parallel_second_operations, 1},
    };
    const VjWorkflowNativeChildBlock failing_parallel_children[] = {
        {30, VJ_WORKFLOW_CHILD_BRANCH, 2},
        {30, VJ_WORKFLOW_CHILD_BRANCH, 3},
    };
    const VjWorkflowNativeActivitySpec failing_parallel_activities[] = {
        {31, "external", 8, "void", 4, nullptr, nullptr, 0, true},
    };
    const VjWorkflowNativeProgram failing_parallel_program{
        VJ_WORKFLOW_NATIVE_ABI_VERSION, failing_parallel_operations, 3,
        failing_parallel_blocks, 3, failing_parallel_children, 2, 1,
        nullptr, 0, nullptr, 0, nullptr, 0,
        failing_parallel_activities, 1, nullptr, 0};
    VjWorkflowHostCallbacks failing_parallel_callbacks{};
    failing_parallel_callbacks.execute_activity = reject_parallel_activity;
    for (int attempt = 0; attempt < 100; ++attempt) {
        parallel_sibling_completed.store(0);
        VjWorkflowNativeInstance* failing_parallel_instance = vj_workflow_native_instance_create(
            &failing_parallel_program, 2, &failing_parallel_callbacks);
        assert(failing_parallel_instance != nullptr);
        const VjWorkflowNativeExecutionResult failing_parallel_result =
            vj_workflow_native_instance_start(failing_parallel_instance);
        assert(failing_parallel_result.status == VJ_WORKFLOW_RUNTIME_FAILED);
        assert(failing_parallel_result.failed_operation_id == 31);
        assert(parallel_sibling_completed.load() == 1);
        vj_workflow_native_instance_destroy(failing_parallel_instance);
    }

    const VjWorkflowArgumentSpec input{VJ_WORKFLOW_ARGUMENT_INTEGER, 7, 0.0, false, nullptr, 0};
    const VjWorkflowNativeOperation input_operations[] = {
        {6, VJ_WORKFLOW_OPERATION_TASK, "prepareWithInput", 16, nullptr, nullptr, 0,
         prepare_with_input, &input, 1},
    };
    const VjWorkflowOperationId input_root_operations[] = {6};
    const VjWorkflowNativeBlock input_blocks[] = {{1, input_root_operations, 1}};
    const VjWorkflowNativeProgram input_program{
        VJ_WORKFLOW_NATIVE_ABI_VERSION, input_operations, 1, input_blocks, 1, nullptr, 0, 1};
    received_native_argument = 0;
    const VjWorkflowNativeExecutionResult input_result =
        vj_workflow_native_execute(&input_program, 1);
    assert(input_result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(received_native_argument == 7);

    const VjWorkflowNativeOperation malformed_input_operation[] = {
        {6, VJ_WORKFLOW_OPERATION_TASK, "prepareWithInput", 16, nullptr, nullptr, 0,
         prepare_with_input, nullptr, 1},
    };
    const VjWorkflowNativeProgram malformed_input_program{
        VJ_WORKFLOW_NATIVE_ABI_VERSION, malformed_input_operation, 1,
        input_blocks, 1, nullptr, 0, 1};
    assert(vj_workflow_native_execute(&malformed_input_program, 1).status ==
           VJ_WORKFLOW_RUNTIME_FAILED);

    const VjWorkflowNativeOperation branch_operations[] = {
        {3, VJ_WORKFLOW_OPERATION_IF, "isApproved", 10, nullptr, is_approved, 0},
        {4, VJ_WORKFLOW_OPERATION_TASK, "accepted", 8, accepted, nullptr, 0},
        {5, VJ_WORKFLOW_OPERATION_TASK, "rejected", 8, rejected, nullptr, 0},
    };
    const VjWorkflowOperationId branch_root_operations[] = {3};
    const VjWorkflowOperationId accepted_operations[] = {4};
    const VjWorkflowOperationId rejected_operations[] = {5};
    const VjWorkflowNativeBlock branch_blocks[] = {
        {1, branch_root_operations, 1}, {2, accepted_operations, 1}, {3, rejected_operations, 1},
    };
    const VjWorkflowNativeChildBlock branch_children[] = {
        {3, VJ_WORKFLOW_CHILD_THEN, 2}, {3, VJ_WORKFLOW_CHILD_ELSE, 3},
    };
    const VjWorkflowNativeProgram branch_program{
        VJ_WORKFLOW_NATIVE_ABI_VERSION, branch_operations,
        sizeof(branch_operations) / sizeof(branch_operations[0]), branch_blocks,
        sizeof(branch_blocks) / sizeof(branch_blocks[0]), branch_children,
        sizeof(branch_children) / sizeof(branch_children[0]), 1};
    const VjWorkflowNativeExecutionResult branch_result = vj_workflow_native_execute(&branch_program, 2);
    assert(branch_result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert((trace == std::vector<std::string>{"prepare", "publish", "accepted"}));

    const VjWorkflowNativeOperation parallel_operations[] = {
        {6, VJ_WORKFLOW_OPERATION_PARALLEL, nullptr, 0, nullptr, nullptr, 0},
        {7, VJ_WORKFLOW_OPERATION_TASK, "parallelA", 9, record_parallel_task, nullptr, 0},
        {8, VJ_WORKFLOW_OPERATION_TASK, "parallelB", 9, record_parallel_task, nullptr, 0},
        {9, VJ_WORKFLOW_OPERATION_TASK, "parallelC", 9, record_parallel_task, nullptr, 0},
    };
    const VjWorkflowOperationId parallel_root_operations[] = {6};
    const VjWorkflowOperationId parallel_a_operations[] = {7};
    const VjWorkflowOperationId parallel_b_operations[] = {8};
    const VjWorkflowOperationId parallel_c_operations[] = {9};
    const VjWorkflowNativeBlock parallel_blocks[] = {
        {1, parallel_root_operations, 1},
        {2, parallel_a_operations, 1},
        {3, parallel_b_operations, 1},
        {4, parallel_c_operations, 1},
    };
    const VjWorkflowNativeChildBlock parallel_children[] = {
        {6, VJ_WORKFLOW_CHILD_BRANCH, 2},
        {6, VJ_WORKFLOW_CHILD_BRANCH, 3},
        {6, VJ_WORKFLOW_CHILD_BRANCH, 4},
    };
    const VjWorkflowNativeProgram parallel_program{
        VJ_WORKFLOW_NATIVE_ABI_VERSION, parallel_operations,
        sizeof(parallel_operations) / sizeof(parallel_operations[0]), parallel_blocks,
        sizeof(parallel_blocks) / sizeof(parallel_blocks[0]), parallel_children,
        sizeof(parallel_children) / sizeof(parallel_children[0]), 1};
    parallel_active.store(0);
    parallel_peak.store(0);
    const VjWorkflowNativeExecutionResult parallel_result =
        vj_workflow_native_execute(&parallel_program, 2);
    assert(parallel_result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(parallel_active.load() == 0);
    assert(parallel_peak.load() == 2);

    const VjWorkflowArgumentSpec fanout_item_argument{
        VJ_WORKFLOW_ARGUMENT_ITERATION_ITEM, 0, 0.0, false, nullptr, 0};
    const VjWorkflowNativeOperation fanout_operations[] = {
        {40, VJ_WORKFLOW_OPERATION_FOR_EACH, "items", 5, nullptr, nullptr, 2},
        {41, VJ_WORKFLOW_OPERATION_TASK, "process", 7, nullptr, nullptr, 0,
         record_item_input, &fanout_item_argument, 1},
    };
    const VjWorkflowOperationId fanout_root_operations[] = {40};
    const VjWorkflowOperationId fanout_body_operations[] = {41};
    const VjWorkflowNativeBlock fanout_blocks[] = {
        {1, fanout_root_operations, 1}, {2, fanout_body_operations, 1},
    };
    const VjWorkflowNativeChildBlock fanout_children[] = {{40, VJ_WORKFLOW_CHILD_BODY, 2}};
    const VjWorkflowNativeProgram fanout_program{
        VJ_WORKFLOW_NATIVE_ABI_VERSION, fanout_operations, 2, fanout_blocks, 2,
        fanout_children, 1, 1};
    FanoutHost fanout_host{3};
    const VjWorkflowHostCallbacks fanout_callbacks{
        nullptr, nullptr, &fanout_host, enumerate_for_each, resolve_for_each_item};
    received_item_values.clear();
    VjWorkflowNativeInstance* fanout_instance =
        vj_workflow_native_instance_create(&fanout_program, 1, &fanout_callbacks);
    assert(fanout_instance != nullptr);
    assert(vj_workflow_native_instance_start(fanout_instance).status ==
           VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert((received_item_values == std::vector<int64_t>{20, 21, 22}));
    vj_workflow_native_instance_destroy(fanout_instance);

    const VjWorkflowArgumentSpec scalar_item_argument{
        VJ_WORKFLOW_ARGUMENT_ITERATION_ITEM, 0, 0.0, false, nullptr, 0};
    const VjWorkflowNativeOperation scalar_fanout_operations[] = {
        {45, VJ_WORKFLOW_OPERATION_FOR_EACH, "scalarItems", 11, nullptr, nullptr, 1},
        {46, VJ_WORKFLOW_OPERATION_TASK, "recordScalarItem", 16, nullptr, nullptr, 0,
         record_scalar_item_input, &scalar_item_argument, 1},
    };
    const VjWorkflowOperationId scalar_root_operations[] = {45};
    const VjWorkflowOperationId scalar_body_operations[] = {46};
    const VjWorkflowNativeBlock scalar_blocks[] = {
        {1, scalar_root_operations, 1}, {2, scalar_body_operations, 1},
    };
    const VjWorkflowNativeChildBlock scalar_children[] = {{45, VJ_WORKFLOW_CHILD_BODY, 2}};
    const VjWorkflowNativeProgram scalar_program{
        VJ_WORKFLOW_NATIVE_ABI_VERSION, scalar_fanout_operations, 2, scalar_blocks, 2,
        scalar_children, 1, 1};
    ScalarFanoutHost scalar_host{5};
    const VjWorkflowHostCallbacks scalar_callbacks{
        nullptr, nullptr, &scalar_host, enumerate_scalar_for_each, resolve_scalar_for_each_item};
    received_scalar_item_kinds.clear();
    received_scalar_item_floats.clear();
    received_scalar_item_strings.clear();
    VjWorkflowNativeInstance* scalar_instance =
        vj_workflow_native_instance_create(&scalar_program, 1, &scalar_callbacks);
    assert(scalar_instance != nullptr);
    assert(vj_workflow_native_instance_start(scalar_instance).status ==
           VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert((received_scalar_item_kinds == std::vector<VjWorkflowArgumentKind>{
                VJ_WORKFLOW_ARGUMENT_INTEGER, VJ_WORKFLOW_ARGUMENT_BOOLEAN,
                VJ_WORKFLOW_ARGUMENT_FLOAT, VJ_WORKFLOW_ARGUMENT_STRING,
                VJ_WORKFLOW_ARGUMENT_NULL}));
    assert((received_scalar_item_floats == std::vector<double>{2.5}));
    assert((received_scalar_item_strings == std::vector<std::string>{"item"}));
    vj_workflow_native_instance_destroy(scalar_instance);

    const VjWorkflowNativeOperation map_operations[] = {
        {50, VJ_WORKFLOW_OPERATION_MAP, "items", 5, nullptr, nullptr, 2},
        {51, VJ_WORKFLOW_OPERATION_TASK, "normalize", 9, nullptr, nullptr, 0,
         nullptr, &fanout_item_argument, 1, normalize_item_result},
        {52, VJ_WORKFLOW_OPERATION_REDUCE, "normalized", 10, nullptr, nullptr, 0},
        {53, VJ_WORKFLOW_OPERATION_WAIT, "approval", 8, nullptr, nullptr, 0},
    };
    const VjWorkflowOperationId map_root_operations[] = {50, 52, 53};
    const VjWorkflowOperationId map_body_operations[] = {51};
    const VjWorkflowNativeBlock map_blocks[] = {
        {1, map_root_operations, 3}, {2, map_body_operations, 1},
    };
    const VjWorkflowNativeChildBlock map_children[] = {{50, VJ_WORKFLOW_CHILD_BODY, 2}};
    const VjWorkflowNativeMapSpec map_specs[] = {{50, "normalized", 10}};
    const VjWorkflowNativeReduceSpec reduce_specs[] = {
        {52, "sum", 3, "total", 5, sum_item_results},
    };
    const VjWorkflowNativeProgram map_program{
        VJ_WORKFLOW_NATIVE_ABI_VERSION, map_operations, 4, map_blocks, 2, map_children, 1,
        1, nullptr, 0, map_specs, 1, reduce_specs, 1};
    FanoutHost map_host{3};
    const VjWorkflowHostCallbacks map_callbacks{
        register_fanout_wait, nullptr, &map_host, enumerate_for_each, resolve_for_each_item};
    VjWorkflowNativeInstance* map_instance =
        vj_workflow_native_instance_create(&map_program, 2, &map_callbacks);
    assert(map_instance != nullptr);
    assert(vj_workflow_native_instance_start(map_instance).status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert((map_host.waits == std::vector<VjWorkflowOperationId>{53}));
    VjWorkflowPendingSuspension map_pending{};
    assert(vj_workflow_native_instance_pending_suspension(map_instance, &map_pending));
    VjWorkflowMapReduceSnapshot* map_snapshot =
        vj_workflow_native_instance_snapshot_map_reduce(map_instance);
    assert(map_snapshot != nullptr);
    const size_t map_snapshot_size = vj_workflow_map_reduce_snapshot_serialized_size(map_snapshot);
    assert(map_snapshot_size > 0);
    std::vector<uint8_t> map_snapshot_bytes(map_snapshot_size);
    assert(vj_workflow_map_reduce_snapshot_serialize(
        map_snapshot, map_snapshot_bytes.data(), map_snapshot_bytes.size()));
    vj_workflow_map_reduce_snapshot_destroy(map_snapshot);
    map_snapshot = vj_workflow_map_reduce_snapshot_deserialize(
        map_snapshot_bytes.data(), map_snapshot_bytes.size());
    assert(map_snapshot != nullptr);
    assert(vj_workflow_native_instance_restore_map_reduce(map_instance, map_snapshot));
    vj_workflow_map_reduce_snapshot_destroy(map_snapshot);
    assert(vj_workflow_native_instance_map_result_count(map_instance, 50) == 3);
    for (size_t index = 0; index < 3; ++index) {
        VjWorkflowArgumentSpec result_value{};
        assert(vj_workflow_native_instance_map_result_at(map_instance, 50, index, &result_value));
        assert(result_value.kind == VJ_WORKFLOW_ARGUMENT_INTEGER);
        assert(result_value.integer_value == static_cast<int64_t>((index + 20) * 3));
    }
    VjWorkflowArgumentSpec reduce_result{};
    assert(vj_workflow_native_instance_reduce_result(map_instance, 52, &reduce_result));
    assert(reduce_result.kind == VJ_WORKFLOW_ARGUMENT_INTEGER && reduce_result.integer_value == 189);
    assert(vj_workflow_native_instance_resume_suspension(map_instance, map_pending.suspension_id).status ==
           VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    vj_workflow_native_instance_destroy(map_instance);

    FanoutHost checkpoint_host{3};
    VjWorkflowNativeInstance* checkpoint_instance =
        vj_workflow_native_instance_create(&map_program, 1, &map_callbacks);
    assert(checkpoint_instance != nullptr);
    {
        std::lock_guard<std::mutex> lock(blocked_map_mutex);
        blocked_map_enabled = true;
        blocked_map_started = false;
        blocked_map_release = false;
    }
    VjWorkflowNativeExecutionResult checkpoint_start{};
    std::thread checkpoint_runner([&]() {
        checkpoint_start = vj_workflow_native_instance_start(checkpoint_instance);
    });
    {
        std::unique_lock<std::mutex> lock(blocked_map_mutex);
        blocked_map_condition.wait(lock, []() { return blocked_map_started; });
    }
    assert(vj_workflow_native_instance_request_map_checkpoint(checkpoint_instance));
    {
        std::lock_guard<std::mutex> lock(blocked_map_mutex);
        blocked_map_release = true;
    }
    blocked_map_condition.notify_all();
    checkpoint_runner.join();
    assert(checkpoint_start.status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowMapReduceSnapshot* checkpoint_snapshot =
        vj_workflow_native_instance_snapshot_map_reduce(checkpoint_instance);
    assert(checkpoint_snapshot != nullptr);
    const size_t checkpoint_size =
        vj_workflow_map_reduce_snapshot_serialized_size(checkpoint_snapshot);
    assert(checkpoint_size > 0);
    std::vector<uint8_t> checkpoint_bytes(checkpoint_size);
    assert(vj_workflow_map_reduce_snapshot_serialize(
        checkpoint_snapshot, checkpoint_bytes.data(), checkpoint_bytes.size()));
    const char* checkpoint_store_path = "/tmp/vj-workflow-native-mid-map.sqlite";
    std::remove(checkpoint_store_path);
    VjWorkflowStateStore* checkpoint_store =
        vj_workflow_state_store_open(checkpoint_store_path);
    assert(checkpoint_store != nullptr);
    assert(vj_workflow_state_store_save_map_reduce_snapshot(
        checkpoint_store, "native-mid-map", 29, checkpoint_snapshot));
    vj_workflow_map_reduce_snapshot_destroy(checkpoint_snapshot);
    vj_workflow_native_instance_destroy(checkpoint_instance);
    {
        std::lock_guard<std::mutex> lock(blocked_map_mutex);
        blocked_map_enabled = false;
    }

    vj_workflow_state_store_close(checkpoint_store);
    checkpoint_store = vj_workflow_state_store_open(checkpoint_store_path);
    assert(checkpoint_store != nullptr);
    uint64_t checkpoint_generation = 0;
    VjWorkflowMapReduceSnapshot* decoded_checkpoint =
        vj_workflow_state_store_load_map_reduce_snapshot(
            checkpoint_store, "native-mid-map", &checkpoint_generation);
    assert(decoded_checkpoint != nullptr);
    assert(checkpoint_generation == 29);
    FanoutHost recovered_checkpoint_host{3};
    const VjWorkflowHostCallbacks recovered_map_callbacks{
        register_fanout_wait, nullptr, &recovered_checkpoint_host,
        enumerate_for_each, resolve_for_each_item};
    VjWorkflowNativeInstance* recovered_checkpoint =
        vj_workflow_native_instance_create(&map_program, 1, &recovered_map_callbacks);
    assert(recovered_checkpoint != nullptr);
    assert(vj_workflow_native_instance_restore_map_reduce(
        recovered_checkpoint, decoded_checkpoint));
    vj_workflow_map_reduce_snapshot_destroy(decoded_checkpoint);
    assert(vj_workflow_native_instance_start(recovered_checkpoint).status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_native_instance_map_result_count(recovered_checkpoint, 50) == 3);
    VjWorkflowPendingSuspension recovered_pending{};
    assert(vj_workflow_native_instance_pending_suspension(
        recovered_checkpoint, &recovered_pending));
    assert(vj_workflow_native_instance_resume_suspension(
        recovered_checkpoint, recovered_pending.suspension_id).status ==
           VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    vj_workflow_native_instance_destroy(recovered_checkpoint);
    vj_workflow_state_store_close(checkpoint_store);
    std::remove(checkpoint_store_path);

    const VjWorkflowNativeOperation cancellation_operations[] = {
        {10, VJ_WORKFLOW_OPERATION_TASK, "beforeCancel", 12, before_cancel, nullptr, 0},
        {11, VJ_WORKFLOW_OPERATION_CANCEL, "workflow", 8, nullptr, nullptr, 0},
        {12, VJ_WORKFLOW_OPERATION_TASK, "afterCancel", 11, after_cancel, nullptr, 0},
    };
    const VjWorkflowOperationId cancellation_root_operations[] = {10, 11, 12};
    const VjWorkflowNativeBlock cancellation_blocks[] = {{1, cancellation_root_operations, 3}};
    const VjWorkflowNativeProgram cancellation_program{
        VJ_WORKFLOW_NATIVE_ABI_VERSION, cancellation_operations,
        sizeof(cancellation_operations) / sizeof(cancellation_operations[0]), cancellation_blocks,
        sizeof(cancellation_blocks) / sizeof(cancellation_blocks[0]), nullptr, 0, 1};
    trace.clear();
    const VjWorkflowNativeExecutionResult cancellation_result =
        vj_workflow_native_execute(&cancellation_program, 2);
    assert(cancellation_result.status == VJ_WORKFLOW_RUNTIME_CANCELLED);
    assert(cancellation_result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    assert((trace == std::vector<std::string>{"beforeCancel"}));

    const VjWorkflowNativeOperation suspended_operations[] = {
        {13, VJ_WORKFLOW_OPERATION_WAIT, "approval", 8, nullptr, nullptr, 0},
        {14, VJ_WORKFLOW_OPERATION_TASK, "publish", 7, publish, nullptr, 0},
    };
    const VjWorkflowOperationId suspended_root_operations[] = {13, 14};
    const VjWorkflowNativeBlock suspended_blocks[] = {{1, suspended_root_operations, 2}};
    const VjWorkflowNativeProgram suspended_program{
        VJ_WORKFLOW_NATIVE_ABI_VERSION, suspended_operations,
        sizeof(suspended_operations) / sizeof(suspended_operations[0]), suspended_blocks,
        sizeof(suspended_blocks) / sizeof(suspended_blocks[0]), nullptr, 0, 1};
    SuspensionHost host;
    const VjWorkflowHostCallbacks host_callbacks{register_wait, nullptr, &host};
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(&suspended_program, 2, &host_callbacks);
    assert(instance != nullptr);
    trace.clear();
    const VjWorkflowNativeExecutionResult suspended_result =
        vj_workflow_native_instance_start(instance);
    assert(suspended_result.status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(host.waits == std::vector<VjWorkflowOperationId>{13});
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_native_instance_pending_suspension(instance, &pending));
    assert(pending.kind == VJ_WORKFLOW_SUSPENSION_WAIT && pending.operation_id == 13);
    assert(vj_workflow_native_instance_resume_suspension(instance, pending.suspension_id + 1)
               .status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_native_instance_resume_suspension(instance, pending.suspension_id)
               .status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert((trace == std::vector<std::string>{"publish"}));
    vj_workflow_native_instance_destroy(instance);

    const VjWorkflowNativeOperation timeout_operations[] = {
        {41, VJ_WORKFLOW_OPERATION_TIMEOUT, nullptr, 0, nullptr, nullptr, 1000},
        {42, VJ_WORKFLOW_OPERATION_WAIT, "slowOperation", 13, nullptr, nullptr, 0},
        {43, VJ_WORKFLOW_OPERATION_TASK, "onTimeout", 9, publish, nullptr, 0},
    };
    const VjWorkflowOperationId timeout_root_operations[] = {41};
    const VjWorkflowOperationId timeout_body_operations[] = {42};
    const VjWorkflowOperationId timeout_handler_operations[] = {43};
    const VjWorkflowNativeBlock timeout_blocks[] = {
        {1, timeout_root_operations, 1},
        {2, timeout_body_operations, 1},
        {3, timeout_handler_operations, 1},
    };
    const VjWorkflowNativeChildBlock timeout_children[] = {
        {41, VJ_WORKFLOW_CHILD_BODY, 2},
        {41, VJ_WORKFLOW_CHILD_TIMEOUT, 3},
    };
    const VjWorkflowNativeProgram timeout_program{
        VJ_WORKFLOW_NATIVE_ABI_VERSION, timeout_operations, 3, timeout_blocks, 3,
        timeout_children, 2, 1};
    SuspensionHost timeout_host;
    VjWorkflowHostCallbacks timeout_callbacks{};
    timeout_callbacks.register_timeout = register_timeout;
    timeout_callbacks.cancel_timeout = cancel_timeout;
    timeout_callbacks.register_wait = register_wait;
    timeout_callbacks.context = &timeout_host;
    VjWorkflowNativeInstance* timeout_instance =
        vj_workflow_native_instance_create(&timeout_program, 1, &timeout_callbacks);
    assert(timeout_instance != nullptr);
    trace.clear();
    assert(vj_workflow_native_instance_start(timeout_instance).status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(timeout_host.timeouts == std::vector<VjWorkflowOperationId>{41});
    assert(timeout_host.waits == std::vector<VjWorkflowOperationId>{42});
    assert(vj_workflow_native_instance_expire_timeout(timeout_instance, 999).status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_native_instance_expire_timeout(timeout_instance, 41).status ==
           VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(timeout_host.cancelled_timeouts.empty());
    assert((trace == std::vector<std::string>{"publish"}));
    vj_workflow_native_instance_destroy(timeout_instance);

    const VjWorkflowNativeOperation choose_operations[] = {
        {15, VJ_WORKFLOW_OPERATION_CHOOSE, nullptr, 0, nullptr, nullptr, 0},
        {16, VJ_WORKFLOW_OPERATION_TASK, "ship", 4, ship, nullptr, 0},
        {17, VJ_WORKFLOW_OPERATION_TASK, "cancel", 6, cancel, nullptr, 0},
        {18, VJ_WORKFLOW_OPERATION_TASK, "requestPayment", 14, request_payment, nullptr, 0},
    };
    const VjWorkflowOperationId choose_root_operations[] = {15};
    const VjWorkflowOperationId ship_operations[] = {16};
    const VjWorkflowOperationId cancel_operations[] = {17};
    const VjWorkflowOperationId payment_operations[] = {18};
    const VjWorkflowNativeBlock choose_blocks[] = {
        {1, choose_root_operations, 1}, {2, ship_operations, 1},
        {3, cancel_operations, 1}, {4, payment_operations, 1},
    };
    const VjWorkflowNativeChoiceArm choose_arms[] = {
        {15, 0, false, "order.isPaid", 12, 2, is_paid},
        {15, 1, false, "order.isCanceled", 16, 3, is_canceled},
        {15, 2, true, nullptr, 0, 4, nullptr},
    };
    const VjWorkflowNativeProgram choose_program{
        VJ_WORKFLOW_NATIVE_ABI_VERSION, choose_operations,
        sizeof(choose_operations) / sizeof(choose_operations[0]), choose_blocks,
        sizeof(choose_blocks) / sizeof(choose_blocks[0]), nullptr, 0, 1,
        choose_arms, sizeof(choose_arms) / sizeof(choose_arms[0])};
    trace.clear();
    const VjWorkflowNativeExecutionResult choose_result =
        vj_workflow_native_execute(&choose_program, 2);
    assert(choose_result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert((trace == std::vector<std::string>{"cancel"}));

    const VjWorkflowNativeOperation durable_choice_operations[] = {
        {115, VJ_WORKFLOW_OPERATION_CHOOSE, nullptr, 0, nullptr, nullptr, 0},
        {116, VJ_WORKFLOW_OPERATION_WAIT, "approval", 8, nullptr, nullptr, 0},
    };
    const VjWorkflowOperationId durable_choice_root_operations[] = {115};
    const VjWorkflowOperationId durable_choice_arm_operations[] = {116};
    const VjWorkflowNativeBlock durable_choice_blocks[] = {
        {1, durable_choice_root_operations, 1},
        {2, durable_choice_arm_operations, 1},
    };
    const VjWorkflowNativeChoiceArm durable_choice_arms[] = {
        {115, 0, false, "approved", 8, 2, is_durable_choice},
    };
    const VjWorkflowNativeProgram durable_choice_program{
        VJ_WORKFLOW_NATIVE_ABI_VERSION, durable_choice_operations, 2,
        durable_choice_blocks, 2, nullptr, 0, 1,
        durable_choice_arms, 1};
    SuspensionHost durable_choice_host;
    const VjWorkflowHostCallbacks durable_choice_callbacks{
        register_wait, nullptr, &durable_choice_host};
    durable_choice_evaluations = 0;
    VjWorkflowNativeInstance* durable_choice_instance =
        vj_workflow_native_instance_create(&durable_choice_program, 1,
                                            &durable_choice_callbacks);
    assert(durable_choice_instance != nullptr);
    assert(vj_workflow_native_instance_start(durable_choice_instance).status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(durable_choice_evaluations == 1);
    assert(durable_choice_host.waits == std::vector<VjWorkflowOperationId>{116});
    VjWorkflowPendingSuspension durable_choice_pending{};
    assert(vj_workflow_native_instance_pending_suspension(
        durable_choice_instance, &durable_choice_pending));
    VjWorkflowChoiceSnapshot* durable_choice_snapshot =
        vj_workflow_native_instance_snapshot_choice(durable_choice_instance);
    assert(durable_choice_snapshot != nullptr);
    const size_t durable_choice_snapshot_size =
        vj_workflow_choice_snapshot_serialized_size(durable_choice_snapshot);
    assert(durable_choice_snapshot_size > 0);
    std::vector<uint8_t> durable_choice_bytes(durable_choice_snapshot_size);
    assert(vj_workflow_choice_snapshot_serialize(
        durable_choice_snapshot, durable_choice_bytes.data(), durable_choice_bytes.size()));
    vj_workflow_choice_snapshot_destroy(durable_choice_snapshot);
    durable_choice_snapshot = vj_workflow_choice_snapshot_deserialize(
        durable_choice_bytes.data(), durable_choice_bytes.size());
    assert(durable_choice_snapshot != nullptr);
    assert(vj_workflow_native_instance_restore_choice(
        durable_choice_instance, durable_choice_snapshot));
    vj_workflow_choice_snapshot_destroy(durable_choice_snapshot);
    assert(durable_choice_evaluations == 1);
    assert(vj_workflow_native_instance_resume_suspension(
               durable_choice_instance, durable_choice_pending.suspension_id).status ==
           VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(durable_choice_evaluations == 1);
    vj_workflow_native_instance_destroy(durable_choice_instance);

    const VjWorkflowNativeOperation race_operations[] = {
        {19, VJ_WORKFLOW_OPERATION_RACE, nullptr, 0, nullptr, nullptr,
         VJ_WORKFLOW_RACE_MODE_FIRST_SUCCESS},
        {20, VJ_WORKFLOW_OPERATION_TASK, "prepare", 7, prepare, nullptr, 0},
        {21, VJ_WORKFLOW_OPERATION_TASK, "publish", 7, publish, nullptr, 0},
    };
    const VjWorkflowOperationId race_root_operations[] = {19};
    const VjWorkflowOperationId race_first_operations[] = {20};
    const VjWorkflowOperationId race_second_operations[] = {21};
    const VjWorkflowNativeBlock race_blocks[] = {
        {1, race_root_operations, 1}, {2, race_first_operations, 1}, {3, race_second_operations, 1},
    };
    const VjWorkflowNativeChildBlock race_children[] = {
        {19, VJ_WORKFLOW_CHILD_BRANCH, 2}, {19, VJ_WORKFLOW_CHILD_BRANCH, 3},
    };
    const VjWorkflowNativeProgram race_program{
        VJ_WORKFLOW_NATIVE_ABI_VERSION, race_operations, 3, race_blocks, 3,
        race_children, 2, 1};
    trace.clear();
    const VjWorkflowNativeExecutionResult race_result =
        vj_workflow_native_execute(&race_program, 1);
    assert(race_result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert((trace == std::vector<std::string>{"prepare"}));

    const VjWorkflowNativeOperation durable_race_operations[] = {
        {119, VJ_WORKFLOW_OPERATION_RACE, nullptr, 0, nullptr, nullptr,
         VJ_WORKFLOW_RACE_MODE_FIRST_SUCCESS},
        {120, VJ_WORKFLOW_OPERATION_TASK, "prepare", 7, prepare, nullptr, 0},
        {121, VJ_WORKFLOW_OPERATION_TASK, "publish", 7, publish, nullptr, 0},
        {122, VJ_WORKFLOW_OPERATION_WAIT, "approval", 8, nullptr, nullptr, 0},
    };
    const VjWorkflowOperationId durable_race_root_operations[] = {119, 122};
    const VjWorkflowOperationId durable_race_first_operations[] = {120};
    const VjWorkflowOperationId durable_race_second_operations[] = {121};
    const VjWorkflowNativeBlock durable_race_blocks[] = {
        {1, durable_race_root_operations, 2},
        {2, durable_race_first_operations, 1},
        {3, durable_race_second_operations, 1},
    };
    const VjWorkflowNativeChildBlock durable_race_children[] = {
        {119, VJ_WORKFLOW_CHILD_BRANCH, 2}, {119, VJ_WORKFLOW_CHILD_BRANCH, 3},
    };
    const VjWorkflowNativeProgram durable_race_program{
        VJ_WORKFLOW_NATIVE_ABI_VERSION, durable_race_operations, 4,
        durable_race_blocks, 3, durable_race_children, 2, 1};
    SuspensionHost durable_race_host;
    const VjWorkflowHostCallbacks durable_race_callbacks{
        register_wait, nullptr, &durable_race_host};
    trace.clear();
    VjWorkflowNativeInstance* durable_race_instance =
        vj_workflow_native_instance_create(&durable_race_program, 1,
                                            &durable_race_callbacks);
    assert(durable_race_instance != nullptr);
    assert(vj_workflow_native_instance_start(durable_race_instance).status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert((trace == std::vector<std::string>{"prepare"}));
    assert((durable_race_host.waits == std::vector<VjWorkflowOperationId>{122}));
    VjWorkflowPendingSuspension durable_race_pending{};
    assert(vj_workflow_native_instance_pending_suspension(
        durable_race_instance, &durable_race_pending));
    VjWorkflowRaceSnapshot* durable_race_snapshot =
        vj_workflow_native_instance_snapshot_race(durable_race_instance);
    assert(durable_race_snapshot != nullptr);
    const size_t durable_race_snapshot_size =
        vj_workflow_race_snapshot_serialized_size(durable_race_snapshot);
    assert(durable_race_snapshot_size > 0);
    std::vector<uint8_t> durable_race_bytes(durable_race_snapshot_size);
    assert(vj_workflow_race_snapshot_serialize(
        durable_race_snapshot, durable_race_bytes.data(), durable_race_bytes.size()));
    vj_workflow_race_snapshot_destroy(durable_race_snapshot);
    durable_race_snapshot = vj_workflow_race_snapshot_deserialize(
        durable_race_bytes.data(), durable_race_bytes.size());
    assert(durable_race_snapshot != nullptr);
    assert(vj_workflow_native_instance_restore_race(
        durable_race_instance, durable_race_snapshot));
    vj_workflow_race_snapshot_destroy(durable_race_snapshot);
    assert((trace == std::vector<std::string>{"prepare"}));
    assert(vj_workflow_native_instance_resume_suspension(
               durable_race_instance, durable_race_pending.suspension_id).status ==
           VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert((trace == std::vector<std::string>{"prepare"}));
    vj_workflow_native_instance_destroy(durable_race_instance);

    const VjWorkflowNativeProgram incompatible{
        VJ_WORKFLOW_NATIVE_ABI_VERSION + 1, operations, 2, blocks, 1, nullptr, 0, 1};
    assert(vj_workflow_native_execute(&incompatible, 2).status == VJ_WORKFLOW_RUNTIME_FAILED);

    const VjWorkflowSchemaFieldSpec unknown_schema_fields[] = {
        {"value", 5, "Missing", 7},
    };
    const VjWorkflowSchemaSpec unknown_schemas[] = {
        {"Envelope", 8, unknown_schema_fields, 1},
    };
    const VjWorkflowNativeProgram unknown_schema_program{
        VJ_WORKFLOW_NATIVE_ABI_VERSION, operations, 2, blocks, 1, nullptr, 0, 1,
        nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0, unknown_schemas, 1};
    assert(vj_workflow_native_execute(&unknown_schema_program, 2).status ==
           VJ_WORKFLOW_RUNTIME_FAILED);

    const VjWorkflowSchemaFieldSpec cyclic_schema_fields[] = {
        {"next", 4, "Node", 4},
    };
    const VjWorkflowSchemaSpec cyclic_schemas[] = {
        {"Node", 4, cyclic_schema_fields, 1},
    };
    const VjWorkflowNativeProgram cyclic_schema_program{
        VJ_WORKFLOW_NATIVE_ABI_VERSION, operations, 2, blocks, 1, nullptr, 0, 1,
        nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0, cyclic_schemas, 1};
    assert(vj_workflow_native_execute(&cyclic_schema_program, 2).status ==
           VJ_WORKFLOW_RUNTIME_FAILED);
    return 0;
}
