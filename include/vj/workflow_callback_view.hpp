#pragma once
/**
 * @file workflow_callback_view.hpp
 * @brief C++20 callable adapters for context-bearing Workflow host callbacks.
 */

#include "vj/workflow_runtime.hpp"

#include <functional>
#include <string_view>
#include <type_traits>
#include <utility>

namespace vj {

/**
 * Adapter for the Workflow ABI convention `result(void* context, args...)`.
 * The adapter is non-owning from the runtime's perspective and must outlive
 * the runtime instance that receives `user_data()`.
 */
template <typename Result, typename... Args>
class WorkflowContextCallback {
   public:
    using Function = std::function<Result(Args...)>;
    using CFunction = Result(void*, Args...);

    explicit WorkflowContextCallback(Function function) : function_(std::move(function)) {}

    WorkflowContextCallback(const WorkflowContextCallback&) = delete;
    WorkflowContextCallback& operator=(const WorkflowContextCallback&) = delete;
    WorkflowContextCallback(WorkflowContextCallback&&) noexcept = default;
    WorkflowContextCallback& operator=(WorkflowContextCallback&&) noexcept = default;

    [[nodiscard]] CFunction* c_function() const noexcept { return &bridge; }
    [[nodiscard]] void* user_data() const noexcept {
        return const_cast<WorkflowContextCallback*>(this);
    }
    [[nodiscard]] explicit operator bool() const noexcept { return static_cast<bool>(function_); }

   private:
    static Result bridge(void* context, Args... args) {
        auto* callback = static_cast<WorkflowContextCallback*>(context);
        if constexpr (std::is_void_v<Result>) {
            callback->function_(args...);
        } else {
            return callback->function_(args...);
        }
    }

    Function function_;
};

using WorkflowTaskCallback = WorkflowContextCallback<
    bool, const VjWorkflowOperationSpec*, const VjWorkflowExecutionContext*>;
using WorkflowConditionCallback = WorkflowContextCallback<
    bool, const VjWorkflowOperationSpec*, const VjWorkflowExecutionContext*, bool*>;
using WorkflowActivityCallback = WorkflowContextCallback<
    bool, const VjWorkflowOperationSpec*, const VjWorkflowActivitySpec*,
    const VjWorkflowArgumentSpec*, size_t, VjWorkflowArgumentSpec*>;
using WorkflowOutputCallback = WorkflowContextCallback<
    bool, const char*, size_t, const VjWorkflowArgumentSpec*>;
using WorkflowCancellationCallback = WorkflowContextCallback<
    bool, const VjWorkflowOperationSpec*, const VjWorkflowExecutionContext*>;

using WorkflowFailureTypeCallback = WorkflowContextCallback<
    bool, const VjWorkflowOperationSpec*, const VjWorkflowExecutionContext*,
    const char**, size_t*>;
using WorkflowTaskResultCallback = WorkflowContextCallback<
    bool, const VjWorkflowOperationSpec*, const VjWorkflowExecutionContext*,
    VjWorkflowArgumentSpec*>;
using WorkflowReducerCallback = WorkflowContextCallback<
    bool, const VjWorkflowOperationSpec*, const VjWorkflowReduceSpec*,
    const VjWorkflowArgumentSpec*, size_t, VjWorkflowArgumentSpec*>;
using WorkflowChoiceArmCallback = WorkflowContextCallback<
    bool, const VjWorkflowOperationSpec*, const VjWorkflowChoiceArm*,
    const VjWorkflowExecutionContext*, bool*>;
using WorkflowForEachEnumeratorCallback = WorkflowContextCallback<
    bool, const VjWorkflowOperationSpec*, uint64_t*>;
using WorkflowForEachItemCallback = WorkflowContextCallback<
    bool, const VjWorkflowOperationSpec*, uint64_t, VjWorkflowArgumentSpec*>;
using WorkflowInputCallback = WorkflowContextCallback<
    bool, const char*, size_t, const char*, size_t, VjWorkflowArgumentSpec*>;
using WorkflowOutputSinkCallback = WorkflowContextCallback<
    bool, const char*, size_t, const VjWorkflowArgumentSpec*>;
using WorkflowOutputEmitterCallback = WorkflowContextCallback<
    bool, const VjWorkflowOperationSpec*, const VjWorkflowExecutionContext*>;
using WorkflowSuspensionCallback = WorkflowContextCallback<
    bool, const VjWorkflowOperationSpec*, const VjWorkflowExecutionContext*>;
using WorkflowTimerCallback = WorkflowContextCallback<
    bool, const VjWorkflowOperationSpec*, const VjWorkflowExecutionContext*, uint64_t>;
using WorkflowSuspensionCancelCallback =
    WorkflowContextCallback<void, VjWorkflowOperationId>;
using WorkflowRetryCallback = WorkflowContextCallback<
    bool, const VjWorkflowOperationSpec*, const VjWorkflowExecutionContext*, uint64_t>;
using WorkflowIdempotencyClaimCallback = WorkflowContextCallback<
    VjWorkflowRuntimeIdempotencyClaimResult, const VjWorkflowOperationSpec*,
    const VjWorkflowExecutionContext*>;
using WorkflowIdempotencyRecordCallback = WorkflowContextCallback<
    bool, const VjWorkflowOperationSpec*, const VjWorkflowExecutionContext*,
    VjWorkflowRuntimeIdempotencyResultOutcome, const VjWorkflowArgumentSpec*>;
using WorkflowIdempotencyLoadCallback = WorkflowContextCallback<
    bool, const VjWorkflowOperationSpec*, const VjWorkflowExecutionContext*,
    VjWorkflowRuntimeIdempotencyResultOutcome*, VjWorkflowArgumentSpec*>;
using WorkflowChildCancellationCallback = WorkflowContextCallback<
    bool, const VjWorkflowOperationSpec*, uint32_t, const VjWorkflowExecutionContext*>;
using WorkflowTransitionAuditCallback =
    WorkflowContextCallback<void, VjWorkflowRuntimeTransition, VjWorkflowOperationId>;
using WorkflowRaceTransitionAuditCallback = WorkflowContextCallback<
    void, VjWorkflowRuntimeTransition, VjWorkflowOperationId, uint32_t>;

static_assert(std::is_move_constructible_v<WorkflowTaskCallback>);
static_assert(!std::is_copy_constructible_v<WorkflowTaskCallback>);

/**
 * Owns typed host callables and exposes one stable shared-context ABI table.
 * The set must outlive the Workflow instance created from `raw()`.
 */
class WorkflowHostCallbackSet {
   public:
    using InputFunction =
        std::function<bool(std::string_view, std::string_view, VjWorkflowArgumentSpec&)>;
    using ActivityFunction = std::function<bool(const VjWorkflowOperationSpec*,
                                                const VjWorkflowActivitySpec*,
                                                const VjWorkflowArgumentSpec*, size_t,
                                                VjWorkflowArgumentSpec*)>;
    using OutputFunction =
        std::function<bool(std::string_view, const VjWorkflowArgumentSpec*)>;

    WorkflowHostCallbackSet() noexcept {
        callbacks_.context = this;
        callbacks_.resolve_input = &resolve_input_bridge;
        callbacks_.execute_activity = &execute_activity_bridge;
        callbacks_.emit_output = &emit_output_bridge;
    }

    WorkflowHostCallbackSet(const WorkflowHostCallbackSet&) = delete;
    WorkflowHostCallbackSet& operator=(const WorkflowHostCallbackSet&) = delete;
    WorkflowHostCallbackSet(WorkflowHostCallbackSet&&) = delete;
    WorkflowHostCallbackSet& operator=(WorkflowHostCallbackSet&&) = delete;

    void set_resolve_input(InputFunction function) { resolve_input_ = std::move(function); }
    void set_execute_activity(ActivityFunction function) {
        execute_activity_ = std::move(function);
    }
    void set_emit_output(OutputFunction function) { emit_output_ = std::move(function); }

    [[nodiscard]] const VjWorkflowHostCallbacks* raw() const noexcept { return &callbacks_; }

   private:
    static bool resolve_input_bridge(void* context, const char* input_name, size_t input_length,
                                     const char* type_name, size_t type_length,
                                     VjWorkflowArgumentSpec* out_value) {
        auto* self = static_cast<WorkflowHostCallbackSet*>(context);
        return self->resolve_input_
                   ? self->resolve_input_(std::string_view(input_name, input_length),
                                          std::string_view(type_name, type_length), *out_value)
                   : false;
    }

    static bool execute_activity_bridge(void* context, const VjWorkflowOperationSpec* operation,
                                        const VjWorkflowActivitySpec* activity,
                                        const VjWorkflowArgumentSpec* arguments,
                                        size_t argument_count,
                                        VjWorkflowArgumentSpec* out_result) {
        auto* self = static_cast<WorkflowHostCallbackSet*>(context);
        return self->execute_activity_
                   ? self->execute_activity_(operation, activity, arguments, argument_count,
                                             out_result)
                   : false;
    }

    static bool emit_output_bridge(void* context, const char* output_name, size_t output_length,
                                   const VjWorkflowArgumentSpec* value) {
        auto* self = static_cast<WorkflowHostCallbackSet*>(context);
        return self->emit_output_
                   ? self->emit_output_(std::string_view(output_name, output_length), value)
                   : false;
    }

    VjWorkflowHostCallbacks callbacks_{};
    InputFunction resolve_input_;
    ActivityFunction execute_activity_;
    OutputFunction emit_output_;
};

}  // namespace vj
