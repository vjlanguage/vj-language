#pragma once
/**
 * @file workflow_ir_view.hpp
 * @brief C++20 enum views and ownership guard for Workflow IR.
 */

#include "vj/workflow.hpp"
#include "vj/workflow_runtime_view.hpp"

#include <span>
#include <string_view>

namespace vj {

enum class WorkflowOperationKind : int;
enum class WorkflowRetryBackoffKind : int;
enum class WorkflowArgumentKind : int;
enum class WorkflowDynamicSelectorKind : int;
enum class WorkflowChildBlockRole : int;
enum class WorkflowIrError : int;

class WorkflowSourceLocationView {
   public:
    explicit WorkflowSourceLocationView(const VjWorkflowSourceLocation* location) noexcept
        : location_(location) {}

    [[nodiscard]] uint32_t line() const noexcept { return location_ ? location_->line : 0; }
    [[nodiscard]] uint32_t column() const noexcept { return location_ ? location_->column : 0; }
    [[nodiscard]] uint32_t end_line() const noexcept {
        return location_ ? location_->end_line : 0;
    }
    [[nodiscard]] uint32_t end_column() const noexcept {
        return location_ ? location_->end_column : 0;
    }
    [[nodiscard]] const VjWorkflowSourceLocation* raw() const noexcept { return location_; }

   private:
    const VjWorkflowSourceLocation* location_;
};

class WorkflowDynamicSelectorView {
   public:
    explicit WorkflowDynamicSelectorView(const VjWorkflowDynamicSelectorSpec* selector) noexcept
        : selector_(selector) {}

    [[nodiscard]] WorkflowDynamicSelectorKind kind() const noexcept {
        return selector_ ? static_cast<WorkflowDynamicSelectorKind>(selector_->kind)
                         : static_cast<WorkflowDynamicSelectorKind>(0);
    }
    [[nodiscard]] std::string_view input_name() const noexcept {
        return selector_ && selector_->input_name
                   ? std::string_view(selector_->input_name, selector_->input_name_length)
                   : std::string_view{};
    }
    [[nodiscard]] std::string_view member_path() const noexcept {
        return selector_ && selector_->member_path
                   ? std::string_view(selector_->member_path, selector_->member_path_length)
                   : std::string_view{};
    }
    [[nodiscard]] const VjWorkflowDynamicSelectorSpec* raw() const noexcept { return selector_; }

   private:
    const VjWorkflowDynamicSelectorSpec* selector_;
};

class WorkflowArgumentView {
   public:
    explicit WorkflowArgumentView(const VjWorkflowArgumentSpec* argument) noexcept
        : argument_(argument) {}

    [[nodiscard]] WorkflowArgumentKind kind() const noexcept {
        return argument_ ? static_cast<WorkflowArgumentKind>(argument_->kind)
                         : static_cast<WorkflowArgumentKind>(0);
    }
    [[nodiscard]] int64_t integer_value() const noexcept {
        return argument_ ? argument_->integer_value : 0;
    }
    [[nodiscard]] double float_value() const noexcept {
        return argument_ ? argument_->float_value : 0.0;
    }
    [[nodiscard]] bool boolean_value() const noexcept {
        return argument_ && argument_->boolean_value;
    }
    [[nodiscard]] std::string_view string_value() const noexcept {
        return argument_ && argument_->string_value
                   ? std::string_view(argument_->string_value, argument_->string_length)
                   : std::string_view{};
    }
    [[nodiscard]] std::string_view input_type_name() const noexcept {
        return argument_ && argument_->input_type_name
                   ? std::string_view(argument_->input_type_name,
                                      argument_->input_type_name_length)
                   : std::string_view{};
    }
    [[nodiscard]] std::string_view member_path() const noexcept {
        return argument_ && argument_->member_path
                   ? std::string_view(argument_->member_path, argument_->member_path_length)
                   : std::string_view{};
    }
    [[nodiscard]] std::span<const VjWorkflowDynamicSelectorSpec> dynamic_input_selectors() const
        noexcept {
        return argument_ ? std::span(argument_->dynamic_input_selectors,
                                     argument_->dynamic_input_selector_count)
                          : std::span<const VjWorkflowDynamicSelectorSpec>{};
    }
    [[nodiscard]] std::span<const VjWorkflowDynamicSelectorSpec> dynamic_result_selectors() const
        noexcept {
        return argument_ ? std::span(argument_->dynamic_result_selectors,
                                     argument_->dynamic_result_selector_count)
                          : std::span<const VjWorkflowDynamicSelectorSpec>{};
    }
    [[nodiscard]] const VjWorkflowArgumentSpec* raw() const noexcept { return argument_; }

   private:
    const VjWorkflowArgumentSpec* argument_;
};

class WorkflowOperationView {
   public:
    explicit WorkflowOperationView(const VjWorkflowOperationSpec* operation) noexcept
        : operation_(operation) {}

    [[nodiscard]] VjWorkflowOperationId id() const noexcept { return operation_ ? operation_->id : 0; }
    [[nodiscard]] WorkflowOperationKind kind() const noexcept {
        return operation_ ? static_cast<WorkflowOperationKind>(operation_->kind)
                          : static_cast<WorkflowOperationKind>(0);
    }
    [[nodiscard]] WorkflowSourceLocationView source() const noexcept {
        return WorkflowSourceLocationView(operation_ ? &operation_->source : nullptr);
    }
    [[nodiscard]] std::string_view binding() const noexcept {
        return operation_ && operation_->binding
                   ? std::string_view(operation_->binding, operation_->binding_length)
                   : std::string_view{};
    }
    [[nodiscard]] std::span<const VjWorkflowArgumentSpec> arguments() const noexcept {
        return operation_ ? std::span(operation_->arguments, operation_->argument_count)
                          : std::span<const VjWorkflowArgumentSpec>{};
    }
    [[nodiscard]] WorkflowRetryBackoffKind retry_backoff_kind() const noexcept {
        return operation_ ? static_cast<WorkflowRetryBackoffKind>(operation_->retry_backoff_kind)
                          : static_cast<WorkflowRetryBackoffKind>(0);
    }
    [[nodiscard]] const VjWorkflowOperationSpec* raw() const noexcept { return operation_; }

   private:
    const VjWorkflowOperationSpec* operation_;
};

class WorkflowChildBlockView {
   public:
    explicit WorkflowChildBlockView(const VjWorkflowChildBlock* child) noexcept : child_(child) {}

    [[nodiscard]] WorkflowChildBlockRole role() const noexcept {
        return child_ ? static_cast<WorkflowChildBlockRole>(child_->role)
                      : static_cast<WorkflowChildBlockRole>(0);
    }
    [[nodiscard]] VjWorkflowBlockId block_id() const noexcept {
        return child_ ? child_->block_id : 0;
    }
    [[nodiscard]] std::string_view catch_type_name() const noexcept {
        return child_ && child_->catch_type_name
                   ? std::string_view(child_->catch_type_name, child_->catch_type_name_length)
                   : std::string_view{};
    }
    [[nodiscard]] const VjWorkflowChildBlock* raw() const noexcept { return child_; }

   private:
    const VjWorkflowChildBlock* child_;
};

class WorkflowChoiceArmView {
   public:
    explicit WorkflowChoiceArmView(const VjWorkflowChoiceArm* arm) noexcept : arm_(arm) {}

    [[nodiscard]] uint32_t arm_index() const noexcept { return arm_ ? arm_->arm_index : 0; }
    [[nodiscard]] bool is_else() const noexcept { return arm_ && arm_->is_else; }
    [[nodiscard]] std::string_view binding() const noexcept {
        return arm_ && arm_->binding ? std::string_view(arm_->binding, arm_->binding_length)
                                     : std::string_view{};
    }
    [[nodiscard]] VjWorkflowBlockId block_id() const noexcept { return arm_ ? arm_->block_id : 0; }
    [[nodiscard]] VjWorkflowOperationId condition_operation_id() const noexcept {
        return arm_ ? arm_->condition_operation_id : 0;
    }
    [[nodiscard]] const VjWorkflowChoiceArm* raw() const noexcept { return arm_; }

   private:
    const VjWorkflowChoiceArm* arm_;
};

class WorkflowMapView {
   public:
    explicit WorkflowMapView(const VjWorkflowMapSpec* map) noexcept : map_(map) {}

    [[nodiscard]] std::string_view result_binding() const noexcept {
        return map_ && map_->result_binding
                   ? std::string_view(map_->result_binding, map_->result_binding_length)
                   : std::string_view{};
    }
    [[nodiscard]] const VjWorkflowMapSpec* raw() const noexcept { return map_; }

   private:
    const VjWorkflowMapSpec* map_;
};

class WorkflowReduceView {
   public:
    explicit WorkflowReduceView(const VjWorkflowReduceSpec* reduce) noexcept : reduce_(reduce) {}

    [[nodiscard]] std::string_view reducer_binding() const noexcept {
        return reduce_ && reduce_->reducer_binding
                   ? std::string_view(reduce_->reducer_binding, reduce_->reducer_binding_length)
                   : std::string_view{};
    }
    [[nodiscard]] std::string_view result_binding() const noexcept {
        return reduce_ && reduce_->result_binding
                   ? std::string_view(reduce_->result_binding, reduce_->result_binding_length)
                   : std::string_view{};
    }
    [[nodiscard]] const VjWorkflowReduceSpec* raw() const noexcept { return reduce_; }

   private:
    const VjWorkflowReduceSpec* reduce_;
};

class WorkflowActivityView {
   public:
    explicit WorkflowActivityView(const VjWorkflowActivitySpec* activity) noexcept
        : activity_(activity) {}

    [[nodiscard]] std::string_view effect() const noexcept {
        return activity_ && activity_->effect
                   ? std::string_view(activity_->effect, activity_->effect_length)
                   : std::string_view{};
    }
    [[nodiscard]] std::string_view result_type_name() const noexcept {
        return activity_ && activity_->result_type_name
                   ? std::string_view(activity_->result_type_name,
                                      activity_->result_type_name_length)
                   : std::string_view{};
    }
    [[nodiscard]] size_t parameter_count() const noexcept {
        return activity_ ? activity_->parameter_count : 0;
    }
    [[nodiscard]] std::string_view parameter_type_name(size_t index) const noexcept {
        if (!activity_ || index >= activity_->parameter_count || !activity_->parameter_type_names ||
            !activity_->parameter_type_name_lengths || !activity_->parameter_type_names[index]) {
            return {};
        }
        return {activity_->parameter_type_names[index],
                activity_->parameter_type_name_lengths[index]};
    }
    [[nodiscard]] bool host_bound() const noexcept { return activity_ && activity_->host_bound; }
    [[nodiscard]] const VjWorkflowActivitySpec* raw() const noexcept { return activity_; }

   private:
    const VjWorkflowActivitySpec* activity_;
};

class WorkflowSchemaFieldView {
   public:
    explicit WorkflowSchemaFieldView(const VjWorkflowSchemaFieldSpec* field) noexcept
        : field_(field) {}

    [[nodiscard]] std::string_view name() const noexcept {
        return field_ && field_->name ? std::string_view(field_->name, field_->name_length)
                                      : std::string_view{};
    }
    [[nodiscard]] std::string_view type_name() const noexcept {
        return field_ && field_->type_name
                   ? std::string_view(field_->type_name, field_->type_name_length)
                   : std::string_view{};
    }
    [[nodiscard]] const VjWorkflowSchemaFieldSpec* raw() const noexcept { return field_; }

   private:
    const VjWorkflowSchemaFieldSpec* field_;
};

class WorkflowSchemaView {
   public:
    explicit WorkflowSchemaView(const VjWorkflowSchemaSpec* schema) noexcept : schema_(schema) {}

    [[nodiscard]] std::string_view name() const noexcept {
        return schema_ && schema_->name ? std::string_view(schema_->name, schema_->name_length)
                                        : std::string_view{};
    }
    [[nodiscard]] size_t field_count() const noexcept { return schema_ ? schema_->field_count : 0; }
    [[nodiscard]] WorkflowSchemaFieldView field(size_t index) const noexcept {
        if (!schema_ || index >= schema_->field_count || !schema_->fields) {
            return WorkflowSchemaFieldView(nullptr);
        }
        return WorkflowSchemaFieldView(&schema_->fields[index]);
    }
    [[nodiscard]] const VjWorkflowSchemaSpec* raw() const noexcept { return schema_; }

   private:
    const VjWorkflowSchemaSpec* schema_;
};

class WorkflowValidationResultView {
   public:
    explicit WorkflowValidationResultView(const VjWorkflowValidationResult* result) noexcept
        : result_(result) {}

    [[nodiscard]] WorkflowIrError error() const noexcept {
        return result_ ? static_cast<WorkflowIrError>(result_->error)
                       : static_cast<WorkflowIrError>(0);
    }
    [[nodiscard]] VjWorkflowBlockId related_block_id() const noexcept {
        return result_ ? result_->related_block_id : 0;
    }
    [[nodiscard]] VjWorkflowOperationId related_operation_id() const noexcept {
        return result_ ? result_->related_operation_id : 0;
    }
    [[nodiscard]] const VjWorkflowValidationResult* raw() const noexcept { return result_; }

   private:
    const VjWorkflowValidationResult* result_;
};

enum class WorkflowOperationKind : int {
    Invalid = VJ_WORKFLOW_OPERATION_INVALID,
    Task = VJ_WORKFLOW_OPERATION_TASK,
    If = VJ_WORKFLOW_OPERATION_IF,
    ForEach = VJ_WORKFLOW_OPERATION_FOR_EACH,
    Parallel = VJ_WORKFLOW_OPERATION_PARALLEL,
    Wait = VJ_WORKFLOW_OPERATION_WAIT,
    AwaitEvent = VJ_WORKFLOW_OPERATION_AWAIT_EVENT,
    Timeout = VJ_WORKFLOW_OPERATION_TIMEOUT,
    Retry = VJ_WORKFLOW_OPERATION_RETRY,
    Try = VJ_WORKFLOW_OPERATION_TRY,
    Cancel = VJ_WORKFLOW_OPERATION_CANCEL,
    Join = VJ_WORKFLOW_OPERATION_JOIN,
    Choose = VJ_WORKFLOW_OPERATION_CHOOSE,
    Race = VJ_WORKFLOW_OPERATION_RACE,
    Map = VJ_WORKFLOW_OPERATION_MAP,
    Reduce = VJ_WORKFLOW_OPERATION_REDUCE,
    Output = VJ_WORKFLOW_OPERATION_OUTPUT,
    Publish = VJ_WORKFLOW_OPERATION_PUBLISH,
    Artifact = VJ_WORKFLOW_OPERATION_ARTIFACT,
    Evaluate = VJ_WORKFLOW_OPERATION_EVALUATE,
    Once = VJ_WORKFLOW_OPERATION_ONCE,
    Delay = VJ_WORKFLOW_OPERATION_DELAY,
    Timer = VJ_WORKFLOW_OPERATION_TIMER,
};

enum class WorkflowJoinMode : int {
    None = VJ_WORKFLOW_JOIN_MODE_NONE,
    All = VJ_WORKFLOW_JOIN_MODE_ALL,
    Any = VJ_WORKFLOW_JOIN_MODE_ANY,
};

enum class WorkflowRaceMode : int {
    None = VJ_WORKFLOW_RACE_MODE_NONE,
    FirstSuccess = VJ_WORKFLOW_RACE_MODE_FIRST_SUCCESS,
};

enum class WorkflowRetryBackoffKind : int {
    None = VJ_WORKFLOW_RETRY_BACKOFF_NONE,
    Fixed = VJ_WORKFLOW_RETRY_BACKOFF_FIXED,
    Exponential = VJ_WORKFLOW_RETRY_BACKOFF_EXPONENTIAL,
    ExponentialJitter = VJ_WORKFLOW_RETRY_BACKOFF_EXPONENTIAL_JITTER,
};

enum class WorkflowChildBlockRole : int {
    Invalid = VJ_WORKFLOW_CHILD_INVALID,
    Then = VJ_WORKFLOW_CHILD_THEN,
    Else = VJ_WORKFLOW_CHILD_ELSE,
    Body = VJ_WORKFLOW_CHILD_BODY,
    Branch = VJ_WORKFLOW_CHILD_BRANCH,
    Catch = VJ_WORKFLOW_CHILD_CATCH,
    Finally = VJ_WORKFLOW_CHILD_FINALLY,
    Timeout = VJ_WORKFLOW_CHILD_TIMEOUT,
    Compensation = VJ_WORKFLOW_CHILD_COMPENSATION,
};

enum class WorkflowIrError : int {
    Ok = VJ_WORKFLOW_IR_OK,
    InvalidArgument = VJ_WORKFLOW_IR_INVALID_ARGUMENT,
    UnsupportedAbi = VJ_WORKFLOW_IR_UNSUPPORTED_ABI,
    DuplicateBlockId = VJ_WORKFLOW_IR_DUPLICATE_BLOCK_ID,
    DuplicateOperationId = VJ_WORKFLOW_IR_DUPLICATE_OPERATION_ID,
    UnknownBlock = VJ_WORKFLOW_IR_UNKNOWN_BLOCK,
    UnknownOperation = VJ_WORKFLOW_IR_UNKNOWN_OPERATION,
    RootNotSet = VJ_WORKFLOW_IR_ROOT_NOT_SET,
    OperationAlreadyOwned = VJ_WORKFLOW_IR_OPERATION_ALREADY_OWNED,
    InvalidOperationKind = VJ_WORKFLOW_IR_INVALID_OPERATION_KIND,
    InvalidOperationShape = VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
    UnreachableBlock = VJ_WORKFLOW_IR_UNREACHABLE_BLOCK,
    UnreachableOperation = VJ_WORKFLOW_IR_UNREACHABLE_OPERATION,
    CyclicBlockReference = VJ_WORKFLOW_IR_CYCLIC_BLOCK_REFERENCE,
};

enum class WorkflowArgumentKind : int {
    Invalid = VJ_WORKFLOW_ARGUMENT_INVALID,
    Integer = VJ_WORKFLOW_ARGUMENT_INTEGER,
    Float = VJ_WORKFLOW_ARGUMENT_FLOAT,
    Boolean = VJ_WORKFLOW_ARGUMENT_BOOLEAN,
    String = VJ_WORKFLOW_ARGUMENT_STRING,
    Json = VJ_WORKFLOW_ARGUMENT_JSON,
    Null = VJ_WORKFLOW_ARGUMENT_NULL,
    IterationItem = VJ_WORKFLOW_ARGUMENT_ITERATION_ITEM,
    Input = VJ_WORKFLOW_ARGUMENT_INPUT,
    MemberInput = VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT,
    DynamicMemberInput = VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT,
    OperationResult = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT,
    MemberResult = VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT,
    DynamicMemberResult = VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT,
};

enum class WorkflowDynamicSelectorKind : int {
    Integer = VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
    StringKey = VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY,
};

enum class WorkflowEvaluateResultKind : int {
    Unknown = VJ_WORKFLOW_EVALUATE_RESULT_UNKNOWN,
    Integer = VJ_WORKFLOW_EVALUATE_RESULT_INTEGER,
    Float = VJ_WORKFLOW_EVALUATE_RESULT_FLOAT,
    Boolean = VJ_WORKFLOW_EVALUATE_RESULT_BOOLEAN,
    String = VJ_WORKFLOW_EVALUATE_RESULT_STRING,
    Json = VJ_WORKFLOW_EVALUATE_RESULT_JSON,
    Null = VJ_WORKFLOW_EVALUATE_RESULT_NULL,
};

using WorkflowIrGuard = WorkflowHandleGuard<VjWorkflowIr, &vj_workflow_ir_destroy>;

static_assert(!std::is_copy_constructible_v<WorkflowIrGuard>);
static_assert(std::is_move_constructible_v<WorkflowIrGuard>);

}  // namespace vj
