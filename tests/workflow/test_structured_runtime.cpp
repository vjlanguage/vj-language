#include "vj/workflow.hpp"
#include "vj/workflow_runtime.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

struct Context {
    std::mutex mutex;
    std::vector<std::string> tasks;
    std::atomic<int> active{0};
    std::atomic<int> max_active{0};
    bool condition = true;
    std::vector<uint64_t> iteration_indices;
    std::vector<VjWorkflowOperationId> waits;
    std::vector<VjWorkflowOperationId> events;
    std::vector<VjWorkflowOperationId> timeouts;
    std::vector<VjWorkflowOperationId> timers;
    std::vector<uint64_t> timer_suspension_ids;
    std::vector<VjWorkflowOperationId> cancelled_waits;
    std::vector<VjWorkflowOperationId> cancelled_events;
    std::vector<VjWorkflowOperationId> cancelled_timeouts;
    std::vector<VjWorkflowOperationId> cancelled_timers;
    std::string failing_binding;
    std::string selected_choice_binding;
    uint64_t remaining_failures = 0;
    bool fail_all_tasks = false;
    std::vector<std::string> attempted_tasks;
    std::vector<uint64_t> retry_attempts;
    std::vector<std::string> cancellation_requests;
    std::vector<uint32_t> race_cancellation_requests;
    std::vector<uint64_t> race_audit_events;
    uint64_t item_count = 5;
    std::atomic<int> reducer_calls{0};
};

VjWorkflowOperationSpec operation(uint64_t id, VjWorkflowOperationKind kind, const char* binding = nullptr) {
    return VjWorkflowOperationSpec{id, kind, VjWorkflowSourceLocation{1, 1, 1, 1}, binding,
        binding == nullptr ? 0 : std::strlen(binding), 0};
}

VjWorkflowOperationSpec timed_operation(uint64_t id, VjWorkflowOperationKind kind,
                                        uint64_t duration_ms) {
    VjWorkflowOperationSpec result = operation(id, kind);
    result.numeric_value = duration_ms;
    return result;
}

void block(VjWorkflowIr* workflow, uint64_t id) {
    assert(vj_workflow_ir_add_block(workflow, id) == VJ_WORKFLOW_IR_OK);
}

void add(VjWorkflowIr* workflow, const VjWorkflowOperationSpec& spec, uint64_t block_id) {
    assert(vj_workflow_ir_add_operation(workflow, &spec) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, block_id, spec.id) == VJ_WORKFLOW_IR_OK);
}

bool run_task(void* raw, const VjWorkflowOperationSpec* operation_spec,
              const VjWorkflowExecutionContext* execution_context) {
    Context* context = static_cast<Context*>(raw);
    const int active = context->active.fetch_add(1) + 1;
    int observed = context->max_active.load();
    while (active > observed && !context->max_active.compare_exchange_weak(observed, active)) {
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    bool should_fail = false;
    {
        std::lock_guard<std::mutex> const lock(context->mutex);
        const std::string binding(operation_spec->binding, operation_spec->binding_length);
        context->attempted_tasks.push_back(binding);
        if (context->fail_all_tasks ||
            (binding == context->failing_binding && context->remaining_failures > 0)) {
            --context->remaining_failures;
            should_fail = true;
        } else {
            context->tasks.push_back(binding);
            if (execution_context->has_iteration) {
                context->iteration_indices.push_back(execution_context->iteration_index);
            }
        }
    }
    context->active.fetch_sub(1);
    return !should_fail;
}

bool run_task_with_result(void* raw, const VjWorkflowOperationSpec* operation_spec,
                          const VjWorkflowExecutionContext* execution_context,
                          VjWorkflowArgumentSpec* out_result) {
    if (!run_task(raw, operation_spec, execution_context) || out_result == nullptr ||
        execution_context == nullptr || !execution_context->has_iteration) {
        return false;
    }
    *out_result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER,
                                         static_cast<int64_t>(execution_context->iteration_index)};
    return true;
}

bool run_task_with_empty_string_result(void* raw,
                                       const VjWorkflowOperationSpec* operation_spec,
                                       const VjWorkflowExecutionContext* execution_context,
                                       VjWorkflowArgumentSpec* out_result) {
    if (!run_task(raw, operation_spec, execution_context) || out_result == nullptr ||
        execution_context == nullptr || !execution_context->has_iteration) {
        return false;
    }
    // Exercise the ABI's valid zero-length/null-pointer representation.
    *out_result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, nullptr, 0};
    return true;
}

bool sum_reduce(void* raw, const VjWorkflowOperationSpec* /*operation*/,
                const VjWorkflowReduceSpec* spec, const VjWorkflowArgumentSpec* values,
                size_t value_count, VjWorkflowArgumentSpec* out_result) {
    Context* context = static_cast<Context*>(raw);
    if (context == nullptr || spec == nullptr || value_count != 2 ||
        spec->reducer_binding_length != std::strlen("sum") ||
        std::memcmp(spec->reducer_binding, "sum", spec->reducer_binding_length) != 0 ||
        out_result == nullptr) {
        return false;
    }
    context->reducer_calls.fetch_add(1);
    int64_t total = 0;
    for (size_t index = 0; index < value_count; ++index) {
        if (values[index].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
        total += values[index].integer_value;
    }
    *out_result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, total};
    return true;
}

bool evaluate_condition(void* raw, const VjWorkflowOperationSpec* /*unused*/,
                        const VjWorkflowExecutionContext* /*unused*/, bool* result) {
    *result = static_cast<Context*>(raw)->condition;
    return true;
}

bool evaluate_choice_arm(void* raw, const VjWorkflowOperationSpec* /*unused*/,
                         const VjWorkflowChoiceArm* arm,
                         const VjWorkflowExecutionContext* /*unused*/, bool* result) {
    Context* context = static_cast<Context*>(raw);
    *result = arm->binding != nullptr &&
              context->selected_choice_binding == std::string(arm->binding, arm->binding_length);
    return true;
}

bool enumerate_for_each(void* raw, const VjWorkflowOperationSpec* /*unused*/,
                        uint64_t* item_count) {
    Context* context = static_cast<Context*>(raw);
    if (context == nullptr || item_count == nullptr) return false;
    *item_count = context->item_count;
    return true;
}

bool register_wait(void* raw, const VjWorkflowOperationSpec* operation_spec,
                   const VjWorkflowExecutionContext* /*unused*/) {
    Context* context = static_cast<Context*>(raw);
    std::lock_guard<std::mutex> const lock(context->mutex);
    context->waits.push_back(operation_spec->id);
    return true;
}

bool register_event(void* raw, const VjWorkflowOperationSpec* operation_spec,
                    const VjWorkflowExecutionContext* /*unused*/) {
    Context* context = static_cast<Context*>(raw);
    std::lock_guard<std::mutex> const lock(context->mutex);
    context->events.push_back(operation_spec->id);
    return true;
}

bool register_timeout(void* raw, const VjWorkflowOperationSpec* operation_spec,
                      const VjWorkflowExecutionContext* /*unused*/) {
    Context* context = static_cast<Context*>(raw);
    std::lock_guard<std::mutex> const lock(context->mutex);
    context->timeouts.push_back(operation_spec->id);
    return true;
}

void cancel_wait(void* raw, VjWorkflowOperationId operation_id) {
    Context* context = static_cast<Context*>(raw);
    std::lock_guard<std::mutex> const lock(context->mutex);
    context->cancelled_waits.push_back(operation_id);
}

void cancel_event(void* raw, VjWorkflowOperationId operation_id) {
    Context* context = static_cast<Context*>(raw);
    std::lock_guard<std::mutex> const lock(context->mutex);
    context->cancelled_events.push_back(operation_id);
}

void cancel_timeout(void* raw, VjWorkflowOperationId operation_id) {
    Context* context = static_cast<Context*>(raw);
    std::lock_guard<std::mutex> const lock(context->mutex);
    context->cancelled_timeouts.push_back(operation_id);
}

bool register_timer(void* raw, const VjWorkflowOperationSpec* operation_spec,
                    const VjWorkflowExecutionContext* /*unused*/, uint64_t suspension_id) {
    Context* context = static_cast<Context*>(raw);
    std::lock_guard<std::mutex> const lock(context->mutex);
    context->timers.push_back(operation_spec->id);
    context->timer_suspension_ids.push_back(suspension_id);
    return true;
}

void cancel_timer(void* raw, VjWorkflowOperationId operation_id) {
    Context* context = static_cast<Context*>(raw);
    std::lock_guard<std::mutex> const lock(context->mutex);
    context->cancelled_timers.push_back(operation_id);
}

bool schedule_retry(void* raw, const VjWorkflowOperationSpec* /*unused*/,
                    const VjWorkflowExecutionContext* /*unused*/, uint64_t failed_attempt) {
    Context* context = static_cast<Context*>(raw);
    std::lock_guard<std::mutex> const lock(context->mutex);
    context->retry_attempts.push_back(failed_attempt);
    return true;
}

bool request_cancel(void* raw, const VjWorkflowOperationSpec* operation_spec,
                    const VjWorkflowExecutionContext* /*unused*/) {
    Context* context = static_cast<Context*>(raw);
    std::lock_guard<std::mutex> const lock(context->mutex);
    context->cancellation_requests.emplace_back(operation_spec->binding, operation_spec->binding_length);
    return true;
}

bool request_race_child_cancel(void* raw, const VjWorkflowOperationSpec* /*unused*/,
                               uint32_t child_index,
                               const VjWorkflowExecutionContext* /*unused*/) {
    Context* context = static_cast<Context*>(raw);
    std::lock_guard<std::mutex> const lock(context->mutex);
    context->race_cancellation_requests.push_back(child_index);
    return true;
}

void audit_race_transition(void* raw, VjWorkflowRuntimeTransition transition,
                           VjWorkflowOperationId /*unused*/, uint32_t child_index) {
    Context* context = static_cast<Context*>(raw);
    std::lock_guard<std::mutex> const lock(context->mutex);
    context->race_audit_events.push_back(static_cast<uint64_t>(transition) * 10 + child_index);
}

VjWorkflowRuntimeCallbacks callbacks_for(Context* context, uint64_t max_worker_count = 0) {
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.execute_task = run_task;
    callbacks.evaluate_condition = evaluate_condition;
    callbacks.enumerate_for_each = enumerate_for_each;
    callbacks.register_wait = register_wait;
    callbacks.register_event = register_event;
    callbacks.register_timeout = register_timeout;
    callbacks.register_timer = register_timer;
    callbacks.cancel_wait = cancel_wait;
    callbacks.cancel_event = cancel_event;
    callbacks.cancel_timeout = cancel_timeout;
    callbacks.cancel_timer = cancel_timer;
    callbacks.schedule_retry = schedule_retry;
    callbacks.request_cancel = request_cancel;
    callbacks.max_worker_count = max_worker_count;
    callbacks.context = context;
    callbacks.evaluate_choice_arm = evaluate_choice_arm;
    callbacks.request_race_child_cancel = request_race_child_cancel;
    callbacks.request_join_child_cancel = request_race_child_cancel;
    callbacks.audit_race_transition = audit_race_transition;
    callbacks.execute_task_with_result = run_task_with_result;
    callbacks.execute_reducer = sum_reduce;
    return callbacks;
}

void test_basic_and_bounded_parallel() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    block(workflow, 1);
    block(workflow, 2);
    block(workflow, 3);
    block(workflow, 4);
    block(workflow, 5);
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec first = operation(1, VJ_WORKFLOW_OPERATION_TASK, "first");
    const VjWorkflowOperationSpec conditional = operation(2, VJ_WORKFLOW_OPERATION_IF, "enabled");
    const VjWorkflowOperationSpec then_task = operation(3, VJ_WORKFLOW_OPERATION_TASK, "then");
    const VjWorkflowOperationSpec else_task = operation(4, VJ_WORKFLOW_OPERATION_TASK, "else");
    const VjWorkflowOperationSpec parallel = operation(5, VJ_WORKFLOW_OPERATION_PARALLEL);
    const VjWorkflowOperationSpec branch_a = operation(6, VJ_WORKFLOW_OPERATION_TASK, "branchA");
    const VjWorkflowOperationSpec branch_b = operation(7, VJ_WORKFLOW_OPERATION_TASK, "branchB");
    add(workflow, first, 1);
    add(workflow, conditional, 1);
    add(workflow, parallel, 1);
    add(workflow, then_task, 2);
    add(workflow, else_task, 3);
    add(workflow, branch_a, 4);
    add(workflow, branch_b, 5);
    assert(vj_workflow_ir_add_child_block(workflow, 2, VJ_WORKFLOW_CHILD_THEN, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 2, VJ_WORKFLOW_CHILD_ELSE, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 5, VJ_WORKFLOW_CHILD_BRANCH, 4) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 5, VJ_WORKFLOW_CHILD_BRANCH, 5) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);
    Context context;
    VjWorkflowRuntimeCallbacks const callbacks = callbacks_for(&context);
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr);
    assert(vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(context.tasks.size() == 4);
    assert(context.tasks[0] == "first");
    assert(context.tasks[1] == "then");
    assert(context.max_active.load() >= 2);
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_ir_destroy(workflow);

    VjWorkflowIr* bounded_parallel_workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    block(bounded_parallel_workflow, 1);
    block(bounded_parallel_workflow, 2);
    block(bounded_parallel_workflow, 3);
    block(bounded_parallel_workflow, 4);
    assert(vj_workflow_ir_set_root_block(bounded_parallel_workflow, 1) == VJ_WORKFLOW_IR_OK);
    add(bounded_parallel_workflow, operation(8, VJ_WORKFLOW_OPERATION_PARALLEL), 1);
    add(bounded_parallel_workflow, operation(9, VJ_WORKFLOW_OPERATION_TASK, "boundedA"), 2);
    add(bounded_parallel_workflow, operation(10, VJ_WORKFLOW_OPERATION_TASK, "boundedB"), 3);
    add(bounded_parallel_workflow, operation(11, VJ_WORKFLOW_OPERATION_TASK, "boundedC"), 4);
    assert(vj_workflow_ir_add_child_block(bounded_parallel_workflow, 8, VJ_WORKFLOW_CHILD_BRANCH, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(bounded_parallel_workflow, 8, VJ_WORKFLOW_CHILD_BRANCH, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(bounded_parallel_workflow, 8, VJ_WORKFLOW_CHILD_BRANCH, 4) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(bounded_parallel_workflow).error == VJ_WORKFLOW_IR_OK);
    Context bounded_parallel_context;
    VjWorkflowRuntimeCallbacks const bounded_parallel_callbacks = callbacks_for(&bounded_parallel_context, 2);
    VjWorkflowRuntime* bounded_parallel_runtime = vj_workflow_runtime_create(
        bounded_parallel_workflow, &bounded_parallel_callbacks);
    assert(bounded_parallel_runtime != nullptr);
    assert(vj_workflow_runtime_run(bounded_parallel_runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(bounded_parallel_context.tasks.size() == 3);
    assert(bounded_parallel_context.max_active.load() == 2);
    vj_workflow_runtime_destroy(bounded_parallel_runtime);
    vj_workflow_ir_destroy(bounded_parallel_workflow);
}

void test_iteration_and_suspension() {
    VjWorkflowIr* for_each_workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    block(for_each_workflow, 1);
    block(for_each_workflow, 2);
    assert(vj_workflow_ir_set_root_block(for_each_workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec for_each{11, VJ_WORKFLOW_OPERATION_FOR_EACH,
        VjWorkflowSourceLocation{1, 1, 1, 1}, "items", 5, 2};
    const VjWorkflowOperationSpec item_task = operation(12, VJ_WORKFLOW_OPERATION_TASK, "item");
    add(for_each_workflow, for_each, 1);
    add(for_each_workflow, item_task, 2);
    assert(vj_workflow_ir_add_child_block(for_each_workflow, 11, VJ_WORKFLOW_CHILD_BODY, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(for_each_workflow).error == VJ_WORKFLOW_IR_OK);
    Context for_each_context;
    VjWorkflowRuntimeCallbacks const for_each_callbacks = callbacks_for(&for_each_context);
    VjWorkflowRuntime* for_each_runtime = vj_workflow_runtime_create(
        for_each_workflow, &for_each_callbacks);
    assert(for_each_runtime != nullptr);
    assert(vj_workflow_runtime_run(for_each_runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(for_each_context.iteration_indices.size() == 5);
    assert(for_each_context.max_active.load() == 2);
    vj_workflow_runtime_destroy(for_each_runtime);
    vj_workflow_ir_destroy(for_each_workflow);

    VjWorkflowIr* wait_workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    block(wait_workflow, 1);
    assert(vj_workflow_ir_set_root_block(wait_workflow, 1) == VJ_WORKFLOW_IR_OK);
    add(wait_workflow, operation(21, VJ_WORKFLOW_OPERATION_WAIT, "delay"), 1);
    add(wait_workflow, operation(22, VJ_WORKFLOW_OPERATION_TASK, "afterWait"), 1);
    assert(vj_workflow_ir_validate(wait_workflow).error == VJ_WORKFLOW_IR_OK);
    Context wait_context;
    VjWorkflowRuntimeCallbacks const wait_callbacks = callbacks_for(&wait_context);
    VjWorkflowRuntime* wait_runtime = vj_workflow_runtime_create(wait_workflow, &wait_callbacks);
    assert(wait_runtime != nullptr);
    assert(vj_workflow_runtime_run(wait_runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_runtime_pending_suspension(wait_runtime, &pending));
    assert(pending.kind == VJ_WORKFLOW_SUSPENSION_WAIT && pending.operation_id == 21);
    assert(wait_context.waits.size() == 1 && wait_context.tasks.empty());
    assert(!vj_workflow_runtime_resume(wait_runtime, 999));
    assert(vj_workflow_runtime_status(wait_runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(wait_context.tasks.empty());
    assert(vj_workflow_runtime_resume(wait_runtime, 21));
    assert(vj_workflow_runtime_status(wait_runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(wait_context.tasks.size() == 1 && wait_context.tasks[0] == "afterWait");
    vj_workflow_runtime_destroy(wait_runtime);
    vj_workflow_ir_destroy(wait_workflow);

    VjWorkflowIr* event_workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    block(event_workflow, 1);
    block(event_workflow, 2);
    block(event_workflow, 3);
    assert(vj_workflow_ir_set_root_block(event_workflow, 1) == VJ_WORKFLOW_IR_OK);
    add(event_workflow, operation(31, VJ_WORKFLOW_OPERATION_IF, "enabled"), 1);
    add(event_workflow, operation(32, VJ_WORKFLOW_OPERATION_AWAIT_EVENT, "approval"), 2);
    add(event_workflow, operation(33, VJ_WORKFLOW_OPERATION_TASK, "afterEvent"), 2);
    assert(vj_workflow_ir_add_child_block(event_workflow, 31, VJ_WORKFLOW_CHILD_THEN, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(event_workflow, 31, VJ_WORKFLOW_CHILD_ELSE, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(event_workflow).error == VJ_WORKFLOW_IR_OK);
    Context event_context;
    VjWorkflowRuntimeCallbacks const event_callbacks = callbacks_for(&event_context);
    VjWorkflowRuntime* event_runtime = vj_workflow_runtime_create(event_workflow, &event_callbacks);
    assert(event_runtime != nullptr);
    assert(vj_workflow_runtime_run(event_runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_runtime_pending_suspension(event_runtime, &pending));
    assert(pending.kind == VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT && pending.operation_id == 32);
    assert(event_context.events.size() == 1 && event_context.tasks.empty());
    assert(vj_workflow_runtime_resume(event_runtime, 32));
    assert(vj_workflow_runtime_status(event_runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(event_context.tasks.size() == 1 && event_context.tasks[0] == "afterEvent");
    vj_workflow_runtime_destroy(event_runtime);
    vj_workflow_ir_destroy(event_workflow);
}

void test_map_result_ordering() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    block(workflow, 1);
    block(workflow, 2);
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec map{31, VJ_WORKFLOW_OPERATION_MAP,
        VjWorkflowSourceLocation{1, 1, 1, 1}, "items", 5, 2};
    add(workflow, map, 1);
    const VjWorkflowOperationSpec reduce{33, VJ_WORKFLOW_OPERATION_REDUCE,
        VjWorkflowSourceLocation{1, 1, 1, 1}, "normalized", 10, 0};
    add(workflow, reduce, 1);
    add(workflow, operation(32, VJ_WORKFLOW_OPERATION_TASK, "normalize"), 2);
    const VjWorkflowMapSpec map_spec{"normalized", 10};
    assert(vj_workflow_ir_set_map_spec(workflow, 31, &map_spec) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowReduceSpec reduce_spec{"sum", 3, "total", 5};
    assert(vj_workflow_ir_set_reduce_spec(workflow, 33, &reduce_spec) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 31, VJ_WORKFLOW_CHILD_BODY, 2) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);
    Context context;
    VjWorkflowRuntimeCallbacks callbacks = callbacks_for(&context, 2);
    callbacks.execute_task_with_result = run_task_with_result;
    callbacks.execute_reducer = sum_reduce;
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr);
    assert(vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(vj_workflow_runtime_map_result_count(runtime, 31) == 5);
    for (size_t index = 0; index < 5; ++index) {
        VjWorkflowArgumentSpec result{};
        assert(vj_workflow_runtime_map_result_at(runtime, 31, index, &result));
        assert(result.kind == VJ_WORKFLOW_ARGUMENT_INTEGER);
        assert(result.integer_value == static_cast<int64_t>(index));
    }
    VjWorkflowArgumentSpec reduced{};
    assert(vj_workflow_runtime_reduce_result(runtime, 33, &reduced));
    assert(reduced.kind == VJ_WORKFLOW_ARGUMENT_INTEGER && reduced.integer_value == 10);
    assert(context.reducer_calls.load() == 4);
    assert(!vj_workflow_runtime_map_result_at(runtime, 31, 5, nullptr));
    vj_workflow_runtime_destroy(runtime);

    Context singleton_context;
    singleton_context.item_count = 1;
    callbacks = callbacks_for(&singleton_context, 2);
    callbacks.execute_task_with_result = run_task_with_result;
    callbacks.execute_reducer = sum_reduce;
    runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr && vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(vj_workflow_runtime_map_result_count(runtime, 31) == 1);
    assert(vj_workflow_runtime_reduce_result(runtime, 33, &reduced));
    assert(reduced.kind == VJ_WORKFLOW_ARGUMENT_INTEGER && reduced.integer_value == 0);
    assert(singleton_context.reducer_calls.load() == 0);
    vj_workflow_runtime_destroy(runtime);

    Context empty_string_context;
    empty_string_context.item_count = 1;
    callbacks = callbacks_for(&empty_string_context, 2);
    callbacks.execute_task_with_result = run_task_with_empty_string_result;
    callbacks.execute_reducer = sum_reduce;
    runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr && vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    VjWorkflowArgumentSpec empty_string_result{};
    assert(vj_workflow_runtime_map_result_at(runtime, 31, 0, &empty_string_result));
    assert(empty_string_result.kind == VJ_WORKFLOW_ARGUMENT_STRING);
    assert(empty_string_result.string_value != nullptr && empty_string_result.string_length == 0);
    assert(vj_workflow_runtime_reduce_result(runtime, 33, &empty_string_result));
    assert(empty_string_result.kind == VJ_WORKFLOW_ARGUMENT_STRING);
    assert(empty_string_result.string_value != nullptr && empty_string_result.string_length == 0);
    vj_workflow_runtime_destroy(runtime);

    Context empty_context;
    empty_context.item_count = 0;
    callbacks = callbacks_for(&empty_context, 2);
    callbacks.execute_task_with_result = run_task_with_result;
    callbacks.execute_reducer = sum_reduce;
    runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr && vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_FAILED);
    assert(vj_workflow_runtime_map_result_count(runtime, 31) == 0);
    assert(!vj_workflow_runtime_reduce_result(runtime, 33, &reduced));
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_ir_destroy(workflow);
}

void test_contextual_timer_registration() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    block(workflow, 1);
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    add(workflow, timed_operation(401, VJ_WORKFLOW_OPERATION_DELAY, 250), 1);
    add(workflow, timed_operation(402, VJ_WORKFLOW_OPERATION_TIMER, 5000), 1);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Context context;
    VjWorkflowRuntimeCallbacks callbacks = callbacks_for(&context);
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr);
    assert(vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(context.timers.size() == 1 && context.timers[0] == 401);
    assert(context.timer_suspension_ids.size() == 1 && context.timer_suspension_ids[0] == 1);
    assert(context.timeouts.empty());
    assert(vj_workflow_runtime_resume(runtime, 401));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(context.timers.size() == 2 && context.timers[1] == 402);
    assert(context.timer_suspension_ids.size() == 2 && context.timer_suspension_ids[1] == 2);
    assert(context.timeouts.empty());
    assert(vj_workflow_runtime_cancel(runtime));
    assert(context.cancelled_timers.size() == 1 && context.cancelled_timers[0] == 402);
    assert(context.cancelled_timeouts.empty());

    vj_workflow_runtime_destroy(runtime);
    vj_workflow_ir_destroy(workflow);
}

void test_timeout_behaviour() {
    VjWorkflowIr* timeout_workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    block(timeout_workflow, 1);
    block(timeout_workflow, 2);
    block(timeout_workflow, 3);
    assert(vj_workflow_ir_set_root_block(timeout_workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec timeout_operation{41, VJ_WORKFLOW_OPERATION_TIMEOUT,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 1000};
    add(timeout_workflow, timeout_operation, 1);
    add(timeout_workflow, operation(42, VJ_WORKFLOW_OPERATION_WAIT, "slowOperation"), 2);
    add(timeout_workflow, operation(43, VJ_WORKFLOW_OPERATION_TASK, "onTimeout"), 3);
    assert(vj_workflow_ir_add_child_block(timeout_workflow, 41, VJ_WORKFLOW_CHILD_BODY, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(timeout_workflow, 41, VJ_WORKFLOW_CHILD_TIMEOUT, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(timeout_workflow).error == VJ_WORKFLOW_IR_OK);
    Context timeout_context;
    VjWorkflowRuntimeCallbacks const timeout_callbacks = callbacks_for(&timeout_context);
    VjWorkflowRuntime* timeout_runtime = vj_workflow_runtime_create(
        timeout_workflow, &timeout_callbacks);
    assert(timeout_runtime != nullptr);
    assert(vj_workflow_runtime_run(timeout_runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(timeout_context.timeouts.size() == 1 && timeout_context.timeouts[0] == 41);
    assert(timeout_context.waits.size() == 1 && timeout_context.waits[0] == 42);
    assert(!vj_workflow_runtime_expire_timeout(timeout_runtime, 999));
    assert(vj_workflow_runtime_status(timeout_runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_runtime_expire_timeout(timeout_runtime, 41));
    assert(vj_workflow_runtime_status(timeout_runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(timeout_context.cancelled_waits.size() == 1 && timeout_context.cancelled_waits[0] == 42);
    assert(timeout_context.cancelled_timeouts.empty());
    assert(timeout_context.tasks.size() == 1 && timeout_context.tasks[0] == "onTimeout");
    vj_workflow_runtime_destroy(timeout_runtime);
    vj_workflow_ir_destroy(timeout_workflow);

    VjWorkflowIr* completed_timeout_workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    block(completed_timeout_workflow, 1);
    block(completed_timeout_workflow, 2);
    block(completed_timeout_workflow, 3);
    assert(vj_workflow_ir_set_root_block(completed_timeout_workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec completed_timeout{51, VJ_WORKFLOW_OPERATION_TIMEOUT,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 1000};
    add(completed_timeout_workflow, completed_timeout, 1);
    add(completed_timeout_workflow, operation(52, VJ_WORKFLOW_OPERATION_TASK, "insideTimeout"), 2);
    add(completed_timeout_workflow, operation(53, VJ_WORKFLOW_OPERATION_TASK, "unusedTimeout"), 3);
    assert(vj_workflow_ir_add_child_block(completed_timeout_workflow, 51, VJ_WORKFLOW_CHILD_BODY, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(completed_timeout_workflow, 51, VJ_WORKFLOW_CHILD_TIMEOUT, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(completed_timeout_workflow).error == VJ_WORKFLOW_IR_OK);
    Context completed_timeout_context;
    VjWorkflowRuntimeCallbacks const completed_timeout_callbacks = callbacks_for(&completed_timeout_context);
    VjWorkflowRuntime* completed_timeout_runtime = vj_workflow_runtime_create(
        completed_timeout_workflow, &completed_timeout_callbacks);
    assert(completed_timeout_runtime != nullptr);
    assert(vj_workflow_runtime_run(completed_timeout_runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(completed_timeout_context.cancelled_timeouts.size() == 1 &&
           completed_timeout_context.cancelled_timeouts[0] == 51);
    assert(completed_timeout_context.tasks.size() == 1 &&
           completed_timeout_context.tasks[0] == "insideTimeout");
    vj_workflow_runtime_destroy(completed_timeout_runtime);
    vj_workflow_ir_destroy(completed_timeout_workflow);
}

void test_retry_and_try_behaviour() {
    VjWorkflowIr* retry_workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    block(retry_workflow, 1);
    block(retry_workflow, 2);
    assert(vj_workflow_ir_set_root_block(retry_workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec retry_operation{61, VJ_WORKFLOW_OPERATION_RETRY,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 3};
    add(retry_workflow, retry_operation, 1);
    add(retry_workflow, operation(62, VJ_WORKFLOW_OPERATION_TASK, "flaky"), 2);
    assert(vj_workflow_ir_add_child_block(retry_workflow, 61, VJ_WORKFLOW_CHILD_BODY, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(retry_workflow).error == VJ_WORKFLOW_IR_OK);
    Context retry_context;
    retry_context.failing_binding = "flaky";
    retry_context.remaining_failures = 2;
    VjWorkflowRuntimeCallbacks const retry_callbacks = callbacks_for(&retry_context);
    VjWorkflowRuntime* retry_runtime = vj_workflow_runtime_create(retry_workflow, &retry_callbacks);
    assert(retry_runtime != nullptr);
    assert(vj_workflow_runtime_run(retry_runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(retry_context.attempted_tasks.size() == 3);
    assert(retry_context.tasks.size() == 1 && retry_context.tasks[0] == "flaky");
    assert(retry_context.retry_attempts.size() == 2 && retry_context.retry_attempts[0] == 1 &&
           retry_context.retry_attempts[1] == 2);
    vj_workflow_runtime_destroy(retry_runtime);
    vj_workflow_ir_destroy(retry_workflow);

    VjWorkflowIr* exhausted_retry_workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    block(exhausted_retry_workflow, 1);
    block(exhausted_retry_workflow, 2);
    assert(vj_workflow_ir_set_root_block(exhausted_retry_workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec exhausted_retry{71, VJ_WORKFLOW_OPERATION_RETRY,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 2};
    add(exhausted_retry_workflow, exhausted_retry, 1);
    add(exhausted_retry_workflow, operation(72, VJ_WORKFLOW_OPERATION_TASK, "alwaysFail"), 2);
    assert(vj_workflow_ir_add_child_block(exhausted_retry_workflow, 71, VJ_WORKFLOW_CHILD_BODY, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(exhausted_retry_workflow).error == VJ_WORKFLOW_IR_OK);
    Context exhausted_retry_context;
    exhausted_retry_context.failing_binding = "alwaysFail";
    exhausted_retry_context.remaining_failures = 2;
    VjWorkflowRuntimeCallbacks const exhausted_retry_callbacks = callbacks_for(&exhausted_retry_context);
    VjWorkflowRuntime* exhausted_retry_runtime = vj_workflow_runtime_create(
        exhausted_retry_workflow, &exhausted_retry_callbacks);
    assert(exhausted_retry_runtime != nullptr);
    assert(vj_workflow_runtime_run(exhausted_retry_runtime) == VJ_WORKFLOW_RUNTIME_FAILED);
    assert(exhausted_retry_context.attempted_tasks.size() == 2);
    assert(exhausted_retry_context.retry_attempts.size() == 1 && exhausted_retry_context.retry_attempts[0] == 1);
    vj_workflow_runtime_destroy(exhausted_retry_runtime);
    vj_workflow_ir_destroy(exhausted_retry_workflow);

    VjWorkflowIr* handled_try_workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    block(handled_try_workflow, 1);
    block(handled_try_workflow, 2);
    block(handled_try_workflow, 3);
    block(handled_try_workflow, 4);
    assert(vj_workflow_ir_set_root_block(handled_try_workflow, 1) == VJ_WORKFLOW_IR_OK);
    add(handled_try_workflow, operation(81, VJ_WORKFLOW_OPERATION_TRY), 1);
    add(handled_try_workflow, operation(82, VJ_WORKFLOW_OPERATION_TASK, "afterTry"), 1);
    add(handled_try_workflow, operation(83, VJ_WORKFLOW_OPERATION_TASK, "tryFail"), 2);
    add(handled_try_workflow, operation(84, VJ_WORKFLOW_OPERATION_TASK, "caught"), 3);
    add(handled_try_workflow, operation(85, VJ_WORKFLOW_OPERATION_TASK, "finally"), 4);
    assert(vj_workflow_ir_add_child_block(handled_try_workflow, 81, VJ_WORKFLOW_CHILD_BODY, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(handled_try_workflow, 81, VJ_WORKFLOW_CHILD_CATCH, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(handled_try_workflow, 81, VJ_WORKFLOW_CHILD_FINALLY, 4) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(handled_try_workflow).error == VJ_WORKFLOW_IR_OK);
    Context handled_try_context;
    handled_try_context.failing_binding = "tryFail";
    handled_try_context.remaining_failures = 1;
    VjWorkflowRuntimeCallbacks const handled_try_callbacks = callbacks_for(&handled_try_context);
    VjWorkflowRuntime* handled_try_runtime = vj_workflow_runtime_create(
        handled_try_workflow, &handled_try_callbacks);
    assert(handled_try_runtime != nullptr);
    assert(vj_workflow_runtime_run(handled_try_runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(handled_try_context.tasks.size() == 3);
    assert(handled_try_context.tasks[0] == "caught");
    assert(handled_try_context.tasks[1] == "finally");
    assert(handled_try_context.tasks[2] == "afterTry");
    vj_workflow_runtime_destroy(handled_try_runtime);
    vj_workflow_ir_destroy(handled_try_workflow);

    VjWorkflowIr* unhandled_try_workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    block(unhandled_try_workflow, 1);
    block(unhandled_try_workflow, 2);
    block(unhandled_try_workflow, 3);
    assert(vj_workflow_ir_set_root_block(unhandled_try_workflow, 1) == VJ_WORKFLOW_IR_OK);
    add(unhandled_try_workflow, operation(91, VJ_WORKFLOW_OPERATION_TRY), 1);
    add(unhandled_try_workflow, operation(92, VJ_WORKFLOW_OPERATION_TASK, "unhandled"), 2);
    add(unhandled_try_workflow, operation(93, VJ_WORKFLOW_OPERATION_TASK, "finallyUnhandled"), 3);
    assert(vj_workflow_ir_add_child_block(unhandled_try_workflow, 91, VJ_WORKFLOW_CHILD_BODY, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(unhandled_try_workflow, 91, VJ_WORKFLOW_CHILD_FINALLY, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(unhandled_try_workflow).error == VJ_WORKFLOW_IR_OK);
    Context unhandled_try_context;
    unhandled_try_context.failing_binding = "unhandled";
    unhandled_try_context.remaining_failures = 1;
    VjWorkflowRuntimeCallbacks const unhandled_try_callbacks = callbacks_for(&unhandled_try_context);
    VjWorkflowRuntime* unhandled_try_runtime = vj_workflow_runtime_create(
        unhandled_try_workflow, &unhandled_try_callbacks);
    assert(unhandled_try_runtime != nullptr);
    assert(vj_workflow_runtime_run(unhandled_try_runtime) == VJ_WORKFLOW_RUNTIME_FAILED);
    assert(unhandled_try_context.tasks.size() == 1 &&
           unhandled_try_context.tasks[0] == "finallyUnhandled");
    vj_workflow_runtime_destroy(unhandled_try_runtime);
    vj_workflow_ir_destroy(unhandled_try_workflow);
}

void test_suspended_resume_cases() {
    VjWorkflowIr* suspended_parallel_resume_workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    block(suspended_parallel_resume_workflow, 1);
    block(suspended_parallel_resume_workflow, 2);
    block(suspended_parallel_resume_workflow, 3);
    assert(vj_workflow_ir_set_root_block(suspended_parallel_resume_workflow, 1) == VJ_WORKFLOW_IR_OK);
    add(suspended_parallel_resume_workflow, operation(141, VJ_WORKFLOW_OPERATION_PARALLEL), 1);
    add(suspended_parallel_resume_workflow, operation(142, VJ_WORKFLOW_OPERATION_TASK, "afterJoin"), 1);
    add(suspended_parallel_resume_workflow, operation(143, VJ_WORKFLOW_OPERATION_WAIT, "branchWait"), 2);
    add(suspended_parallel_resume_workflow, operation(144, VJ_WORKFLOW_OPERATION_TASK, "afterWait"), 2);
    add(suspended_parallel_resume_workflow, operation(145, VJ_WORKFLOW_OPERATION_AWAIT_EVENT, "branchEvent"), 3);
    add(suspended_parallel_resume_workflow, operation(146, VJ_WORKFLOW_OPERATION_TASK, "afterEvent"), 3);
    assert(vj_workflow_ir_add_child_block(suspended_parallel_resume_workflow, 141, VJ_WORKFLOW_CHILD_BRANCH, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(suspended_parallel_resume_workflow, 141, VJ_WORKFLOW_CHILD_BRANCH, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(suspended_parallel_resume_workflow).error == VJ_WORKFLOW_IR_OK);
    Context suspended_parallel_resume_context;
    VjWorkflowRuntimeCallbacks const suspended_parallel_resume_callbacks = callbacks_for(&suspended_parallel_resume_context);
    VjWorkflowRuntime* suspended_parallel_resume_runtime = vj_workflow_runtime_create(
        suspended_parallel_resume_workflow, &suspended_parallel_resume_callbacks);
    assert(suspended_parallel_resume_runtime != nullptr);
    assert(vj_workflow_runtime_run(suspended_parallel_resume_runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_runtime_pending_suspension_count(suspended_parallel_resume_runtime) == 2);
    VjWorkflowPendingSuspension pending_a{};
    VjWorkflowPendingSuspension pending_b{};
    assert(vj_workflow_runtime_pending_suspension_at(suspended_parallel_resume_runtime, 0, &pending_a));
    assert(vj_workflow_runtime_pending_suspension_at(suspended_parallel_resume_runtime, 1, &pending_b));
    assert(pending_a.operation_id == 143 && pending_a.kind == VJ_WORKFLOW_SUSPENSION_WAIT);
    assert(pending_b.operation_id == 145 && pending_b.kind == VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT);
    assert(!vj_workflow_runtime_pending_suspension(suspended_parallel_resume_runtime, &pending_a));
    assert(vj_workflow_runtime_resume(suspended_parallel_resume_runtime, 143));
    assert(vj_workflow_runtime_status(suspended_parallel_resume_runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_runtime_pending_suspension_count(suspended_parallel_resume_runtime) == 1);
    assert(suspended_parallel_resume_context.tasks.size() == 1 && suspended_parallel_resume_context.tasks[0] == "afterWait");
    assert(vj_workflow_runtime_resume(suspended_parallel_resume_runtime, 145));
    assert(vj_workflow_runtime_status(suspended_parallel_resume_runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(suspended_parallel_resume_context.tasks.size() == 3);
    assert(suspended_parallel_resume_context.tasks[1] == "afterEvent");
    assert(suspended_parallel_resume_context.tasks[2] == "afterJoin");
    vj_workflow_runtime_destroy(suspended_parallel_resume_runtime);
    vj_workflow_ir_destroy(suspended_parallel_resume_workflow);

    VjWorkflowIr* suspended_for_each_resume_workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    block(suspended_for_each_resume_workflow, 1);
    block(suspended_for_each_resume_workflow, 2);
    assert(vj_workflow_ir_set_root_block(suspended_for_each_resume_workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec resumable_for_each{151, VJ_WORKFLOW_OPERATION_FOR_EACH,
        VjWorkflowSourceLocation{1, 1, 1, 1}, "items", 5, 2};
    add(suspended_for_each_resume_workflow, resumable_for_each, 1);
    add(suspended_for_each_resume_workflow, operation(152, VJ_WORKFLOW_OPERATION_WAIT, "itemWait"), 2);
    add(suspended_for_each_resume_workflow, operation(153, VJ_WORKFLOW_OPERATION_TASK, "afterItem"), 2);
    assert(vj_workflow_ir_add_child_block(suspended_for_each_resume_workflow, 151, VJ_WORKFLOW_CHILD_BODY, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(suspended_for_each_resume_workflow).error == VJ_WORKFLOW_IR_OK);
    Context suspended_for_each_resume_context;
    VjWorkflowRuntimeCallbacks const suspended_for_each_resume_callbacks = callbacks_for(&suspended_for_each_resume_context);
    VjWorkflowRuntime* suspended_for_each_resume_runtime = vj_workflow_runtime_create(
        suspended_for_each_resume_workflow, &suspended_for_each_resume_callbacks);
    assert(suspended_for_each_resume_runtime != nullptr);
    assert(vj_workflow_runtime_run(suspended_for_each_resume_runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_runtime_pending_suspension_count(suspended_for_each_resume_runtime) == 2);
    VjWorkflowPendingSuspension item_pending{};
    assert(vj_workflow_runtime_pending_suspension_at(suspended_for_each_resume_runtime, 0, &item_pending));
    assert(!vj_workflow_runtime_resume(suspended_for_each_resume_runtime, 152));
    assert(vj_workflow_runtime_resume_suspension(suspended_for_each_resume_runtime, item_pending.suspension_id));
    assert(vj_workflow_runtime_status(suspended_for_each_resume_runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(suspended_for_each_resume_context.tasks.size() == 1 && suspended_for_each_resume_context.iteration_indices[0] == 0);
    for (uint64_t index = 1; index < 5; ++index) {
        assert(vj_workflow_runtime_pending_suspension_at(suspended_for_each_resume_runtime, 0, &item_pending));
        assert(vj_workflow_runtime_resume_suspension(suspended_for_each_resume_runtime, item_pending.suspension_id));
        if (index < 4) {
            assert(vj_workflow_runtime_status(suspended_for_each_resume_runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
        }
    }
    assert(vj_workflow_runtime_status(suspended_for_each_resume_runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(suspended_for_each_resume_context.tasks.size() == 5);
    assert(suspended_for_each_resume_context.iteration_indices.size() == 5);
    for (uint64_t index = 0; index < 5; ++index) {
        assert(suspended_for_each_resume_context.iteration_indices[static_cast<size_t>(index)] == index);
    }
    assert(suspended_for_each_resume_context.max_active.load() <= 2);
    vj_workflow_runtime_destroy(suspended_for_each_resume_runtime);
    vj_workflow_ir_destroy(suspended_for_each_resume_workflow);
}

void test_cancellation_and_suspension() {
    VjWorkflowIr* cancel_workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    block(cancel_workflow, 1);
    assert(vj_workflow_ir_set_root_block(cancel_workflow, 1) == VJ_WORKFLOW_IR_OK);
    add(cancel_workflow, operation(101, VJ_WORKFLOW_OPERATION_TASK, "beforeCancel"), 1);
    add(cancel_workflow, operation(102, VJ_WORKFLOW_OPERATION_CANCEL, "workflow"), 1);
    add(cancel_workflow, operation(103, VJ_WORKFLOW_OPERATION_TASK, "afterCancel"), 1);
    assert(vj_workflow_ir_validate(cancel_workflow).error == VJ_WORKFLOW_IR_OK);
    Context cancel_context;
    VjWorkflowRuntimeCallbacks const cancel_callbacks = callbacks_for(&cancel_context);
    VjWorkflowRuntime* cancel_runtime = vj_workflow_runtime_create(cancel_workflow, &cancel_callbacks);
    assert(cancel_runtime != nullptr);
    assert(vj_workflow_runtime_run(cancel_runtime) == VJ_WORKFLOW_RUNTIME_CANCELLED);
    assert(cancel_context.tasks.size() == 1 && cancel_context.tasks[0] == "beforeCancel");
    assert(cancel_context.cancellation_requests.size() == 1 &&
           cancel_context.cancellation_requests[0] == "workflow");
    vj_workflow_runtime_destroy(cancel_runtime);
    vj_workflow_ir_destroy(cancel_workflow);

    VjWorkflowIr* suspended_cancel_workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    block(suspended_cancel_workflow, 1);
    block(suspended_cancel_workflow, 2);
    block(suspended_cancel_workflow, 3);
    assert(vj_workflow_ir_set_root_block(suspended_cancel_workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec suspended_timeout{111, VJ_WORKFLOW_OPERATION_TIMEOUT,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 1000};
    add(suspended_cancel_workflow, suspended_timeout, 1);
    add(suspended_cancel_workflow, operation(112, VJ_WORKFLOW_OPERATION_WAIT, "cancelWait"), 2);
    add(suspended_cancel_workflow, operation(113, VJ_WORKFLOW_OPERATION_TASK, "shouldNotRun"), 3);
    assert(vj_workflow_ir_add_child_block(suspended_cancel_workflow, 111, VJ_WORKFLOW_CHILD_BODY, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(suspended_cancel_workflow, 111, VJ_WORKFLOW_CHILD_TIMEOUT, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(suspended_cancel_workflow).error == VJ_WORKFLOW_IR_OK);
    Context suspended_cancel_context;
    VjWorkflowRuntimeCallbacks const suspended_cancel_callbacks = callbacks_for(&suspended_cancel_context);
    VjWorkflowRuntime* suspended_cancel_runtime = vj_workflow_runtime_create(
        suspended_cancel_workflow, &suspended_cancel_callbacks);
    assert(suspended_cancel_runtime != nullptr);
    assert(vj_workflow_runtime_run(suspended_cancel_runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_runtime_cancel(suspended_cancel_runtime));
    assert(vj_workflow_runtime_status(suspended_cancel_runtime) == VJ_WORKFLOW_RUNTIME_CANCELLED);
    assert(suspended_cancel_context.cancelled_waits.size() == 1 && suspended_cancel_context.cancelled_waits[0] == 112);
    assert(suspended_cancel_context.cancelled_timeouts.size() == 1 && suspended_cancel_context.cancelled_timeouts[0] == 111);
    assert(!vj_workflow_runtime_resume(suspended_cancel_runtime, 112));
    assert(!vj_workflow_runtime_expire_timeout(suspended_cancel_runtime, 111));
    assert(suspended_cancel_context.tasks.empty());
    vj_workflow_runtime_destroy(suspended_cancel_runtime);
    vj_workflow_ir_destroy(suspended_cancel_workflow);

    VjWorkflowIr* suspended_parallel_workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    block(suspended_parallel_workflow, 1);
    block(suspended_parallel_workflow, 2);
    block(suspended_parallel_workflow, 3);
    block(suspended_parallel_workflow, 4);
    assert(vj_workflow_ir_set_root_block(suspended_parallel_workflow, 1) == VJ_WORKFLOW_IR_OK);
    add(suspended_parallel_workflow, operation(121, VJ_WORKFLOW_OPERATION_PARALLEL), 1);
    const VjWorkflowOperationSpec retry_scope{122, VJ_WORKFLOW_OPERATION_RETRY,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 1};
    add(suspended_parallel_workflow, retry_scope, 2);
    add(suspended_parallel_workflow, operation(123, VJ_WORKFLOW_OPERATION_WAIT, "branchWait"), 3);
    add(suspended_parallel_workflow, operation(124, VJ_WORKFLOW_OPERATION_TASK, "mustNotStart"), 4);
    assert(vj_workflow_ir_add_child_block(suspended_parallel_workflow, 121, VJ_WORKFLOW_CHILD_BRANCH, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(suspended_parallel_workflow, 121, VJ_WORKFLOW_CHILD_BRANCH, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(suspended_parallel_workflow, 122, VJ_WORKFLOW_CHILD_BODY, 4) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(suspended_parallel_workflow).error == VJ_WORKFLOW_IR_OK);
    Context suspended_parallel_context;
    VjWorkflowRuntimeCallbacks const suspended_parallel_callbacks = callbacks_for(&suspended_parallel_context);
    VjWorkflowRuntime* suspended_parallel_runtime = vj_workflow_runtime_create(
        suspended_parallel_workflow, &suspended_parallel_callbacks);
    assert(suspended_parallel_runtime != nullptr);
    assert(vj_workflow_runtime_run(suspended_parallel_runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(suspended_parallel_context.tasks.size() == 1 &&
           suspended_parallel_context.waits.size() == 1 &&
           suspended_parallel_context.waits[0] == 123);
    vj_workflow_runtime_destroy(suspended_parallel_runtime);
    vj_workflow_ir_destroy(suspended_parallel_workflow);

    VjWorkflowIr* suspended_for_each_workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    block(suspended_for_each_workflow, 1);
    block(suspended_for_each_workflow, 2);
    block(suspended_for_each_workflow, 3);
    assert(vj_workflow_ir_set_root_block(suspended_for_each_workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec suspended_for_each{131, VJ_WORKFLOW_OPERATION_FOR_EACH,
        VjWorkflowSourceLocation{1, 1, 1, 1}, "items", 5, 2};
    add(suspended_for_each_workflow, suspended_for_each, 1);
    const VjWorkflowOperationSpec unsupported_for_each_retry{132, VJ_WORKFLOW_OPERATION_RETRY,
        VjWorkflowSourceLocation{1, 1, 1, 1}, nullptr, 0, 1};
    add(suspended_for_each_workflow, unsupported_for_each_retry, 2);
    add(suspended_for_each_workflow, operation(133, VJ_WORKFLOW_OPERATION_WAIT, "itemWait"), 3);
    assert(vj_workflow_ir_add_child_block(suspended_for_each_workflow, 131, VJ_WORKFLOW_CHILD_BODY, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(suspended_for_each_workflow, 132, VJ_WORKFLOW_CHILD_BODY, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(suspended_for_each_workflow).error == VJ_WORKFLOW_IR_OK);
    Context suspended_for_each_context;
    VjWorkflowRuntimeCallbacks const suspended_for_each_callbacks = callbacks_for(&suspended_for_each_context);
    VjWorkflowRuntime* suspended_for_each_runtime = vj_workflow_runtime_create(
        suspended_for_each_workflow, &suspended_for_each_callbacks);
    assert(suspended_for_each_runtime != nullptr);
    assert(vj_workflow_runtime_run(suspended_for_each_runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(suspended_for_each_context.tasks.empty() &&
           suspended_for_each_context.waits.size() == 1 &&
           suspended_for_each_context.waits[0] == 133);
    vj_workflow_runtime_destroy(suspended_for_each_runtime);
    vj_workflow_ir_destroy(suspended_for_each_workflow);
    test_suspended_resume_cases();
}

void test_choose_execution() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    for (VjWorkflowBlockId id = 1; id <= 4; ++id) block(workflow, id);
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    add(workflow, operation(171, VJ_WORKFLOW_OPERATION_CHOOSE), 1);
    add(workflow, operation(172, VJ_WORKFLOW_OPERATION_TASK, "ship"), 2);
    add(workflow, operation(173, VJ_WORKFLOW_OPERATION_TASK, "cancel"), 3);
    add(workflow, operation(174, VJ_WORKFLOW_OPERATION_TASK, "requestPayment"), 4);
    const VjWorkflowChoiceArm paid{0, false, "order.isPaid", 12, 2};
    const VjWorkflowChoiceArm canceled{1, false, "order.isCanceled", 16, 3};
    const VjWorkflowChoiceArm fallback{2, true, nullptr, 0, 4};
    assert(vj_workflow_ir_add_choice_arm(workflow, 171, &paid) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_choice_arm(workflow, 171, &canceled) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_choice_arm(workflow, 171, &fallback) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Context matched_context;
    matched_context.selected_choice_binding = "order.isCanceled";
    VjWorkflowRuntimeCallbacks const matched_callbacks = callbacks_for(&matched_context);
    VjWorkflowRuntime* matched_runtime = vj_workflow_runtime_create(workflow, &matched_callbacks);
    assert(matched_runtime != nullptr);
    assert(vj_workflow_runtime_run(matched_runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert((matched_context.tasks == std::vector<std::string>{"cancel"}));
    uint32_t selected_arm = UINT32_MAX;
    assert(vj_workflow_runtime_selected_choice(matched_runtime, 171, &selected_arm) && selected_arm == 1);
    vj_workflow_runtime_destroy(matched_runtime);

    Context fallback_context;
    VjWorkflowRuntimeCallbacks const fallback_callbacks = callbacks_for(&fallback_context);
    VjWorkflowRuntime* fallback_runtime = vj_workflow_runtime_create(workflow, &fallback_callbacks);
    assert(fallback_runtime != nullptr);
    assert(vj_workflow_runtime_run(fallback_runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert((fallback_context.tasks == std::vector<std::string>{"requestPayment"}));
    assert(vj_workflow_runtime_selected_choice(fallback_runtime, 171, &selected_arm) && selected_arm == 2);
    vj_workflow_runtime_destroy(fallback_runtime);
    vj_workflow_ir_destroy(workflow);
}

void test_race_first_success_execution() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    for (VjWorkflowBlockId id = 1; id <= 4; ++id) block(workflow, id);
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    VjWorkflowOperationSpec race = operation(181, VJ_WORKFLOW_OPERATION_RACE);
    race.numeric_value = VJ_WORKFLOW_RACE_MODE_FIRST_SUCCESS;
    add(workflow, race, 1);
    add(workflow, operation(182, VJ_WORKFLOW_OPERATION_TASK, "first"), 2);
    add(workflow, operation(183, VJ_WORKFLOW_OPERATION_TASK, "second"), 3);
    add(workflow, operation(184, VJ_WORKFLOW_OPERATION_TASK, "third"), 4);
    assert(vj_workflow_ir_add_child_block(workflow, 181, VJ_WORKFLOW_CHILD_BRANCH, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 181, VJ_WORKFLOW_CHILD_BRANCH, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 181, VJ_WORKFLOW_CHILD_BRANCH, 4) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);

    Context context;
    VjWorkflowRuntimeCallbacks callbacks = callbacks_for(&context, 1);
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr);
    assert(vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    uint32_t selected_child = UINT32_MAX;
    assert(vj_workflow_runtime_selected_race(runtime, 181, &selected_child) && selected_child == 0);
    assert((context.tasks == std::vector<std::string>{"first"}));
    assert((context.race_cancellation_requests == std::vector<uint32_t>{1, 2}));
    assert((context.race_audit_events == std::vector<uint64_t>{30, 41, 42}));
    vj_workflow_runtime_destroy(runtime);

    Context all_failed_context;
    all_failed_context.fail_all_tasks = true;
    VjWorkflowRuntimeCallbacks all_failed_callbacks = callbacks_for(&all_failed_context, 3);
    runtime = vj_workflow_runtime_create(workflow, &all_failed_callbacks);
    assert(runtime != nullptr);
    assert(vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_FAILED);
    assert(vj_workflow_runtime_failed_race(runtime, 181, &selected_child) && selected_child == 0);
    vj_workflow_runtime_destroy(runtime);

    callbacks.request_race_child_cancel = nullptr;
    runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr);
    assert(vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_FAILED);
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_ir_destroy(workflow);
}

} // namespace

// NOLINTNEXTLINE(bugprone-exception-escape): standalone test entry; uncaught exceptions terminate the test process.
int main() {
    test_basic_and_bounded_parallel();
    test_iteration_and_suspension();
    test_map_result_ordering();
    test_contextual_timer_registration();
    test_timeout_behaviour();

    test_retry_and_try_behaviour();

    test_cancellation_and_suspension();
    test_choose_execution();
    test_race_first_success_execution();
    return 0;
}
