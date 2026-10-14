#include "vj/workflow.hpp"
#include "vj/workflow_artifact.hpp"
#include "vj/workflow_runtime.hpp"
#include "workflow_argument_validation.hpp"
#include "vj/json.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <atomic>
#include <cstdint>
#include <condition_variable>
#include <cstdlib>
#include <new>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace {

uint64_t exponential_backoff_cap(uint64_t base_backoff_ms, uint64_t attempt) {
    if (base_backoff_ms == 0 || attempt == 0) return 0;
    uint64_t result = base_backoff_ms;
    for (uint64_t step = 1; step < attempt; ++step) {
        if (result > UINT64_MAX / 2) return UINT64_MAX;
        result *= 2;
    }
    return result;
}

uint64_t splitmix64(uint64_t value) {
    value += 0x9E3779B97F4A7C15ULL;
    value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9ULL;
    value = (value ^ (value >> 27)) * 0x94D049BB133111EBULL;
    return value ^ (value >> 31);
}

uint64_t retry_backoff_for_attempt(uint64_t base_backoff_ms,
                                   VjWorkflowRetryBackoffKind kind,
                                   uint64_t attempt, uint64_t seed) {
    if (base_backoff_ms == 0 || attempt == 0) return 0;
    if (kind == VJ_WORKFLOW_RETRY_BACKOFF_FIXED) return base_backoff_ms;
    const uint64_t cap = exponential_backoff_cap(base_backoff_ms, attempt);
    if (kind != VJ_WORKFLOW_RETRY_BACKOFF_EXPONENTIAL_JITTER || cap <= 1) return cap;
    if (cap == UINT64_MAX) {
        const uint64_t random = splitmix64(seed ^ attempt);
        return random == UINT64_MAX ? UINT64_MAX : random + 1;
    }
    const uint64_t threshold = (0 - cap) % cap;
    uint64_t random = splitmix64(seed ^ (attempt * 0xD1B54A32D192ED03ULL));
    while (random < threshold) {
        random = splitmix64(random);
    }
    return (random % cap) + 1;
}

struct Operation {
    VjWorkflowOperationSpec spec{};
    std::string binding;
    bool has_activity_spec = false;
    std::string activity_result_type;
    std::vector<VjWorkflowChildBlock> children;
    std::vector<VjWorkflowChoiceArm> choice_arms;
    std::vector<std::string> choice_arm_bindings;
    std::string map_result_binding;
    std::string reduce_reducer_binding;
    std::string reduce_result_binding;
};

struct MapResultValue {
    VjWorkflowArgumentSpec value{};
    std::string string_value;
    std::string type_name;
};

struct Block {
    std::vector<VjWorkflowOperationId> operations;
};

struct Frame {
    VjWorkflowBlockId block_id;
    size_t next_operation_index;
    VjWorkflowExecutionContext execution_context;
};

enum class SuspensionOwner : std::uint8_t {
    ROOT,
    PARALLEL,
    FOR_EACH,
    RETRY,
};

struct TimeoutScope {
    SuspensionOwner owner;
    VjWorkflowOperationId owner_operation_id;
    size_t child_index;
    VjWorkflowOperationId operation_id;
    size_t parent_frame_depth;
    size_t body_frame_depth;
    VjWorkflowBlockId timeout_block_id;
};

struct PendingSuspension {
    VjWorkflowPendingSuspension suspension;
    SuspensionOwner owner;
    VjWorkflowOperationId parallel_operation_id;
    size_t child_index;
};

struct ParallelChild {
    std::vector<Frame> frames;
    uint8_t state = 0; // 0 active, 1 succeeded, 2 failed, 3 cancelled
};

struct RetryScope {
    SuspensionOwner owner;
    VjWorkflowOperationId owner_operation_id;
    size_t owner_child_index;
    size_t parallel_scope_depth;
    size_t for_each_scope_depth;
    VjWorkflowOperationId operation_id;
    VjWorkflowBlockId body_block_id;
    size_t parent_frame_depth;
    uint64_t attempt;
    uint64_t max_attempts;
    std::vector<ParallelChild> children;
};

enum class TryPhase : std::uint8_t {
    BODY,
    CATCH,
    FINALLY,
};

struct TryScope {
    SuspensionOwner owner;
    VjWorkflowOperationId owner_operation_id;
    size_t child_index;
    size_t parent_frame_depth;
    size_t active_frame_depth;
    VjWorkflowBlockId catch_block_id;
    VjWorkflowBlockId finally_block_id;
    TryPhase phase;
    bool propagate_failure;
};

struct CompensationEntry {
    VjWorkflowBlockId block_id;
    VjWorkflowExecutionContext execution_context;
    VjWorkflowOperationId operation_id;
};

// Parallel workers collect their own compensation entries. The collector is
// thread-local so nested sequential execution keeps the same ownership while
// the parent merges completed branches deterministically after join.
thread_local std::vector<CompensationEntry>* active_compensation_collector = nullptr;

struct ParallelScope {
    VjWorkflowOperationId operation_id;
    std::vector<ParallelChild> children;
    VjWorkflowJoinMode join_mode = VJ_WORKFLOW_JOIN_MODE_NONE;
    bool terminal = false;
    bool terminal_success = false;
    size_t terminal_child_index = 0;
    std::vector<uint8_t> cancellation_requested;
    std::vector<uint8_t> late_terminal;
};

struct ForEachScope {
    VjWorkflowOperationId operation_id;
    VjWorkflowBlockId body_block_id;
    uint64_t item_count;
    uint64_t next_item_index;
    std::vector<ParallelChild> children;
};

struct MapScope {
    VjWorkflowOperationId operation_id;
    VjWorkflowBlockId body_block_id;
    VjWorkflowOperationId task_operation_id;
    uint64_t item_count;
    uint64_t next_item_index;
    uint64_t worker_limit;
    std::vector<MapResultValue> results;
    std::vector<CompensationEntry> item_compensations;
};

} // namespace

uint64_t vj_workflow_retry_backoff_for_attempt(
    uint64_t base_backoff_ms, VjWorkflowRetryBackoffKind kind, uint64_t attempt) {
    return retry_backoff_for_attempt(base_backoff_ms, kind, attempt,
                                     0xA0761D6478BD642FULL);
}

uint64_t vj_workflow_retry_backoff_for_attempt_seeded(
    uint64_t base_backoff_ms, VjWorkflowRetryBackoffKind kind, uint64_t attempt,
    uint64_t seed) {
    return retry_backoff_for_attempt(base_backoff_ms, kind, attempt, seed);
}

struct VjWorkflowRuntime {
    const VjWorkflowIr* workflow = nullptr;
    std::unordered_map<VjWorkflowBlockId, Block> blocks;
    std::unordered_map<VjWorkflowOperationId, Operation> operations;
    VjWorkflowBlockId root_block = VJ_WORKFLOW_INVALID_ID;
    VjWorkflowRuntimeCallbacks callbacks{};
    std::atomic<VjWorkflowRuntimeStatus> status{VJ_WORKFLOW_RUNTIME_CREATED};
    std::vector<Frame> frames;
    std::vector<TimeoutScope> timeout_scopes;
    std::vector<TryScope> try_scopes;
    std::vector<RetryScope> retry_scopes;
    std::vector<PendingSuspension> pending_suspensions;
    std::vector<ParallelScope> parallel_scopes;
    std::vector<ForEachScope> for_each_scopes;
    std::vector<MapScope> map_scopes;
    std::vector<CompensationEntry> compensations;
    mutable std::mutex selected_choices_mutex;
    std::unordered_map<VjWorkflowOperationId, uint32_t> selected_choices;
    mutable std::mutex selected_races_mutex;
    std::unordered_map<VjWorkflowOperationId, uint32_t> selected_races;
    mutable std::mutex failed_races_mutex;
    std::unordered_map<VjWorkflowOperationId, uint32_t> failed_races;
    mutable std::mutex map_results_mutex;
    std::unordered_map<VjWorkflowOperationId, std::vector<MapResultValue>> map_results;
    std::unordered_map<VjWorkflowOperationId, MapResultValue> reduce_results;
    std::unordered_map<VjWorkflowOperationId, MapResultValue> operation_results;
    bool running_compensations = false;
    VjWorkflowOperationId parent_scope_cancelled_operation = VJ_WORKFLOW_INVALID_ID;
    uint64_t next_suspension_id = 1;
    mutable std::mutex map_checkpoint_mutex;
    mutable std::condition_variable map_checkpoint_cv;
    mutable bool map_checkpoint_requested = false;
    mutable bool map_checkpoint_ready = false;
};

struct VjWorkflowMapReduceSnapshot {
    VjWorkflowRuntimeSnapshot root_snapshot{};
    bool active_map = false;
    VjWorkflowOperationId active_map_operation_id = VJ_WORKFLOW_INVALID_ID;
    VjWorkflowBlockId active_map_body_block_id = VJ_WORKFLOW_INVALID_ID;
    VjWorkflowOperationId active_map_task_operation_id = VJ_WORKFLOW_INVALID_ID;
    uint64_t active_map_item_count = 0;
    uint64_t active_map_next_item_index = 0;
    uint64_t active_map_worker_limit = 0;
    std::vector<MapResultValue> active_map_results;
    std::vector<CompensationEntry> active_map_compensations;
    std::unordered_map<VjWorkflowOperationId, std::vector<MapResultValue>> map_results;
    std::unordered_map<VjWorkflowOperationId, MapResultValue> reduce_results;
    std::unordered_map<VjWorkflowOperationId, MapResultValue> operation_results;
};

struct VjWorkflowChoiceSnapshot {
    std::vector<Frame> frames;
    std::vector<TryScope> try_scopes;
    std::vector<TimeoutScope> timeout_scopes;
    bool has_retry_scope = false;
    RetryScope retry_scope{};
    std::vector<RetryScope> retry_scopes;
    std::vector<TryScope> retry_try_scopes;
    std::vector<TimeoutScope> retry_timeout_scopes;
    std::vector<ParallelScope> retry_parallel_scopes;
    std::vector<ForEachScope> retry_for_each_scopes;
    std::vector<VjWorkflowPendingSuspension> pending_suspensions;
    std::vector<PendingSuspension> pending_records;
    uint64_t next_suspension_id = 0;
    std::unordered_map<VjWorkflowOperationId, uint32_t> selected_choices;
    std::unordered_map<VjWorkflowOperationId, MapResultValue> operation_results;
};

struct VjWorkflowRaceSnapshot {
    std::vector<Frame> frames;
    std::vector<TryScope> try_scopes;
    std::vector<TimeoutScope> timeout_scopes;
    bool has_retry_scope = false;
    RetryScope retry_scope{};
    std::vector<RetryScope> retry_scopes;
    std::vector<TryScope> retry_try_scopes;
    std::vector<TimeoutScope> retry_timeout_scopes;
    std::vector<ParallelScope> retry_parallel_scopes;
    std::vector<ForEachScope> retry_for_each_scopes;
    std::vector<VjWorkflowPendingSuspension> pending_suspensions;
    std::vector<PendingSuspension> pending_records;
    uint64_t next_suspension_id = 0;
    std::unordered_map<VjWorkflowOperationId, uint32_t> selected_races;
    std::unordered_map<VjWorkflowOperationId, MapResultValue> operation_results;
};

constexpr uint64_t kRetryScopeExtensionMagic = 0x564A525953434F50ULL;
constexpr size_t kRetryScopeExtensionWords = 12;

namespace {

void snapshot_value_rebind(MapResultValue* value) {
    if (value == nullptr) return;
    if (value->value.kind == VJ_WORKFLOW_ARGUMENT_STRING ||
        value->value.kind == VJ_WORKFLOW_ARGUMENT_JSON) {
        value->value.string_value = value->string_value.c_str();
        value->value.string_length = value->string_value.size();
    }
    if (!value->type_name.empty()) {
        value->value.canonical_input_type_name = value->type_name.c_str();
        value->value.canonical_input_type_name_length = value->type_name.size();
    }
}

bool snapshot_value_copy(const MapResultValue& source, MapResultValue* destination) {
    if (destination == nullptr) return false;
    destination->value = source.value;
    destination->string_value = source.string_value;
    if (source.type_name.empty()) {
        const char* type_name = source.value.canonical_input_type_name != nullptr
            ? source.value.canonical_input_type_name : source.value.input_type_name;
        const size_t type_name_length = source.value.canonical_input_type_name != nullptr
            ? source.value.canonical_input_type_name_length : source.value.input_type_name_length;
        if (type_name != nullptr && type_name_length != 0) {
            destination->type_name.assign(type_name, type_name_length);
        }
    } else {
        destination->type_name = source.type_name;
    }
    snapshot_value_rebind(destination);
    return true;
}

bool snapshot_value_supported(const MapResultValue& value) {
    switch (value.value.kind) {
        case VJ_WORKFLOW_ARGUMENT_INTEGER:
        case VJ_WORKFLOW_ARGUMENT_FLOAT:
        case VJ_WORKFLOW_ARGUMENT_BOOLEAN:
        case VJ_WORKFLOW_ARGUMENT_NULL:
        case VJ_WORKFLOW_ARGUMENT_STRING:
        case VJ_WORKFLOW_ARGUMENT_JSON:
            if (value.value.kind != VJ_WORKFLOW_ARGUMENT_JSON) return true;
            if (value.string_value.size() != value.value.string_length) return false;
            {
                VjJsonResult parsed = vj_json_parse_n(value.string_value.data(), value.string_value.size());
                const bool valid = parsed.value != nullptr;
                vj_json_result_free(&parsed);
                return valid;
            }
        default:
            return false;
    }
}

const VjWorkflowChildBlock* child_for_role(const Operation& operation,
                                           VjWorkflowChildBlockRole role);

const std::string* map_task_result_type(const VjWorkflowRuntime* runtime,
                                        VjWorkflowOperationId map_operation_id) {
    if (runtime == nullptr) return nullptr;
    const auto map_it = runtime->operations.find(map_operation_id);
    if (map_it == runtime->operations.end() || map_it->second.spec.kind != VJ_WORKFLOW_OPERATION_MAP) {
        return nullptr;
    }
    const VjWorkflowChildBlock* body = child_for_role(map_it->second, VJ_WORKFLOW_CHILD_BODY);
    if (body == nullptr) return nullptr;
    const auto block_it = runtime->blocks.find(body->block_id);
    if (block_it == runtime->blocks.end() || block_it->second.operations.size() != 1) return nullptr;
    const auto task_it = runtime->operations.find(block_it->second.operations.front());
    if (task_it == runtime->operations.end() || task_it->second.spec.kind != VJ_WORKFLOW_OPERATION_TASK) {
        return nullptr;
    }
    return &task_it->second.activity_result_type;
}

bool snapshot_values_match_map_type(const VjWorkflowRuntime* runtime,
                                    VjWorkflowOperationId map_operation_id,
                                    const std::vector<MapResultValue>& values) {
    const std::string* expected_type = map_task_result_type(runtime, map_operation_id);
    if (expected_type == nullptr || expected_type->empty()) return true;
    for (const MapResultValue& value : values) {
        if (value.type_name != *expected_type) return false;
    }
    return true;
}

VjWorkflowOperationId reduce_source_map(const VjWorkflowRuntime* runtime,
                                        VjWorkflowOperationId reduce_operation_id) {
    if (runtime == nullptr) return VJ_WORKFLOW_INVALID_ID;
    const auto reduce_it = runtime->operations.find(reduce_operation_id);
    if (reduce_it == runtime->operations.end() ||
        reduce_it->second.spec.kind != VJ_WORKFLOW_OPERATION_REDUCE ||
        reduce_it->second.spec.binding == nullptr) return VJ_WORKFLOW_INVALID_ID;
    VjWorkflowOperationId source_map = VJ_WORKFLOW_INVALID_ID;
    for (const auto& [operation_id, operation] : runtime->operations) {
        if (operation.spec.kind != VJ_WORKFLOW_OPERATION_MAP ||
            operation.map_result_binding.size() != reduce_it->second.spec.binding_length ||
            std::memcmp(operation.map_result_binding.data(), reduce_it->second.spec.binding,
                        reduce_it->second.spec.binding_length) != 0) continue;
        if (source_map != VJ_WORKFLOW_INVALID_ID) return VJ_WORKFLOW_INVALID_ID;
        source_map = operation_id;
    }
    return source_map;
}

size_t snapshot_value_size(const MapResultValue& value) {
    if (!snapshot_value_supported(value)) return 0;
    const size_t payload = value.value.kind == VJ_WORKFLOW_ARGUMENT_STRING ||
                                   value.value.kind == VJ_WORKFLOW_ARGUMENT_JSON
                               ? value.string_value.size()
                               : 0;
    if (value.type_name.size() > SIZE_MAX - (sizeof(uint64_t) * 3) - payload) return 0;
    return (sizeof(uint64_t) * 3) + payload + value.type_name.size();
}

void snapshot_write_value(uint8_t** cursor, const MapResultValue& value) {
    const auto write64 = [cursor](uint64_t number) {
        std::memcpy(*cursor, &number, sizeof(number));
        *cursor += sizeof(number);
    };
    write64(static_cast<uint64_t>(value.value.kind));
    if (value.value.kind == VJ_WORKFLOW_ARGUMENT_INTEGER) {
        write64(static_cast<uint64_t>(value.value.integer_value));
    } else if (value.value.kind == VJ_WORKFLOW_ARGUMENT_FLOAT) {
        uint64_t bits = 0;
        std::memcpy(&bits, &value.value.float_value, sizeof(bits));
        write64(bits);
    } else if (value.value.kind == VJ_WORKFLOW_ARGUMENT_BOOLEAN) {
        write64(value.value.boolean_value ? 1 : 0);
    } else if (value.value.kind == VJ_WORKFLOW_ARGUMENT_STRING ||
               value.value.kind == VJ_WORKFLOW_ARGUMENT_JSON) {
        write64(value.string_value.size());
        std::memcpy(*cursor, value.string_value.data(), value.string_value.size());
        *cursor += value.string_value.size();
    } else {
        write64(0);
    }
    write64(value.type_name.size());
    if (!value.type_name.empty()) {
        std::memcpy(*cursor, value.type_name.data(), value.type_name.size());
        *cursor += value.type_name.size();
    }
}

bool snapshot_read_value(const uint8_t** cursor, const uint8_t* end,
                         MapResultValue* out_value) {
    if (cursor == nullptr || *cursor == nullptr || out_value == nullptr) return false;
    const auto read64 = [cursor, end](uint64_t* number) {
        if (static_cast<size_t>(end - *cursor) < sizeof(*number)) return false;
        std::memcpy(number, *cursor, sizeof(*number));
        *cursor += sizeof(*number);
        return true;
    };
    uint64_t kind = 0;
    uint64_t payload = 0;
    if (!read64(&kind) || !read64(&payload) ||
        (kind != VJ_WORKFLOW_ARGUMENT_INTEGER &&
         kind != VJ_WORKFLOW_ARGUMENT_FLOAT &&
         kind != VJ_WORKFLOW_ARGUMENT_BOOLEAN &&
         kind != VJ_WORKFLOW_ARGUMENT_STRING &&
         kind != VJ_WORKFLOW_ARGUMENT_JSON &&
         kind != VJ_WORKFLOW_ARGUMENT_NULL)) return false;
    *out_value = MapResultValue{};
    out_value->value.kind = static_cast<VjWorkflowArgumentKind>(kind);
    bool valid = true;
    switch (out_value->value.kind) {
        case VJ_WORKFLOW_ARGUMENT_INTEGER:
            out_value->value.integer_value = static_cast<int64_t>(payload);
            break;
        case VJ_WORKFLOW_ARGUMENT_FLOAT:
            std::memcpy(&out_value->value.float_value, &payload, sizeof(payload));
            break;
        case VJ_WORKFLOW_ARGUMENT_BOOLEAN:
            if (payload > 1) return false;
            out_value->value.boolean_value = payload != 0;
            break;
        case VJ_WORKFLOW_ARGUMENT_NULL:
            if (payload != 0) return false;
            break;
        case VJ_WORKFLOW_ARGUMENT_STRING:
        case VJ_WORKFLOW_ARGUMENT_JSON:
            if (payload > static_cast<uint64_t>(end - *cursor)) return false;
            out_value->string_value.assign(reinterpret_cast<const char*>(*cursor),
                                           static_cast<size_t>(payload));
            *cursor += static_cast<size_t>(payload);
            if (out_value->value.kind == VJ_WORKFLOW_ARGUMENT_JSON) {
                VjJsonResult parsed = vj_json_parse_n(out_value->string_value.data(),
                                                      out_value->string_value.size());
                valid = parsed.value != nullptr;
                vj_json_result_free(&parsed);
            }
            out_value->value.string_value = out_value->string_value.c_str();
            out_value->value.string_length = out_value->string_value.size();
            break;
        default:
            return false;
    }
    if (!valid || !read64(&payload) || payload > static_cast<uint64_t>(end - *cursor)) return false;
    out_value->type_name.assign(reinterpret_cast<const char*>(*cursor), static_cast<size_t>(payload));
    *cursor += static_cast<size_t>(payload);
    snapshot_value_rebind(out_value);
    return true;
}

size_t snapshot_vector_map_size(
    const std::unordered_map<VjWorkflowOperationId, std::vector<MapResultValue>>& values) {
    size_t size = sizeof(uint64_t);
    for (const auto& [operation_id, entries] : values) {
        (void)operation_id;
        if (entries.size() > (SIZE_MAX - size - sizeof(uint64_t)) / sizeof(uint64_t)) return 0;
        size += sizeof(uint64_t) * 2;
        for (const MapResultValue& value : entries) {
            const size_t value_size = snapshot_value_size(value);
            if (value_size == 0 || size > SIZE_MAX - value_size) return 0;
            size += value_size;
        }
    }
    return size;
}

size_t snapshot_single_map_size(
    const std::unordered_map<VjWorkflowOperationId, MapResultValue>& values) {
    size_t size = sizeof(uint64_t);
    for (const auto& [operation_id, value] : values) {
        (void)operation_id;
        const size_t value_size = snapshot_value_size(value);
        if (value_size == 0 || size > SIZE_MAX - sizeof(uint64_t) - value_size) return 0;
        size += sizeof(uint64_t) + value_size;
    }
    return size;
}

} // namespace

static void emit_audit_transition(VjWorkflowRuntime* runtime,
                                  VjWorkflowRuntimeTransition transition,
                                  VjWorkflowOperationId operation_id) {
    if (runtime->callbacks.audit_transition != nullptr) {
        runtime->callbacks.audit_transition(runtime->callbacks.context, transition, operation_id);
    }
    if (runtime->callbacks.durable_audit_transition != nullptr) {
        runtime->callbacks.durable_audit_transition(runtime->callbacks.durable_audit_context,
                                                    transition, operation_id);
    }
}

static void emit_race_audit_transition(VjWorkflowRuntime* runtime,
                                       VjWorkflowRuntimeTransition transition,
                                       VjWorkflowOperationId operation_id,
                                       uint32_t child_index) {
    if (runtime->callbacks.audit_race_transition != nullptr) {
        runtime->callbacks.audit_race_transition(runtime->callbacks.context, transition, operation_id,
                                                 child_index);
    }
    if (runtime->callbacks.durable_audit_race_transition != nullptr) {
        runtime->callbacks.durable_audit_race_transition(runtime->callbacks.durable_audit_context,
                                                         transition, operation_id, child_index);
    }
}

struct VjWorkflowParallelSnapshot {
    std::vector<Frame> root_frames;
    ParallelScope parallel_scope;
    std::vector<TimeoutScope> timeout_scopes;
    std::vector<PendingSuspension> pending_suspensions;
    std::vector<CompensationEntry> compensations;
    uint64_t next_suspension_id;
};

struct VjWorkflowForEachSnapshot {
    std::vector<Frame> root_frames;
    ForEachScope for_each_scope;
    std::vector<TimeoutScope> timeout_scopes;
    std::vector<PendingSuspension> pending_suspensions;
    uint64_t next_suspension_id;
};

struct VjWorkflowRetrySnapshot {
    std::vector<Frame> root_frames;
    RetryScope retry_scope;
    std::vector<ParallelScope> parallel_scopes;
    std::vector<ForEachScope> for_each_scopes;
    std::vector<TryScope> try_scopes;
    std::vector<TimeoutScope> timeout_scopes;
    std::vector<PendingSuspension> pending_suspensions;
    std::vector<CompensationEntry> compensations;
    std::unordered_map<VjWorkflowOperationId, MapResultValue> operation_results;
    uint64_t next_suspension_id;
};

struct VjWorkflowCompensationSnapshot {
    VjWorkflowRuntimeSnapshot root_snapshot;
    std::vector<CompensationEntry> compensations;
};

struct VjWorkflowTrySnapshot {
    std::vector<Frame> frames;
    std::vector<TryScope> try_scopes;
    std::vector<VjWorkflowPendingSuspension> pending_suspensions;
    uint64_t next_suspension_id = 0;
};

namespace {

bool retry_predicate_allows(VjWorkflowRuntime* runtime, const Operation& operation,
                            const VjWorkflowExecutionContext& execution_context);

bool copy_block(const VjWorkflowIr* workflow, VjWorkflowBlockId block_id,
                VjWorkflowRuntime* runtime, std::unordered_set<VjWorkflowBlockId>* copied) {
    if (!copied->insert(block_id).second) {
        return true;
    }
    Block block;
    const size_t operation_count = vj_workflow_ir_block_operation_count(workflow, block_id);
    for (size_t index = 0; index < operation_count; ++index) {
        const VjWorkflowOperationId operation_id =
            vj_workflow_ir_block_operation_at(workflow, block_id, index);
        if (operation_id == VJ_WORKFLOW_INVALID_ID) {
            return false;
        }
        block.operations.push_back(operation_id);
        if (!runtime->operations.contains(operation_id)) {
            VjWorkflowOperationSpec spec{};
            if (vj_workflow_ir_get_operation_spec(workflow, operation_id, &spec) != VJ_WORKFLOW_IR_OK) {
                return false;
            }
            Operation operation;
            operation.spec = spec;
            if (spec.binding != nullptr) {
                operation.binding.assign(spec.binding, spec.binding_length);
            }
            operation.spec.binding = operation.binding.empty() ? nullptr : operation.binding.c_str();
            operation.spec.binding_length = operation.binding.size();
            if (spec.kind == VJ_WORKFLOW_OPERATION_TASK) {
                VjWorkflowActivitySpec activity{};
                const VjWorkflowIrError activity_error =
                    vj_workflow_ir_get_activity_spec(workflow, operation_id, &activity);
                if (activity_error == VJ_WORKFLOW_IR_OK) {
                    operation.has_activity_spec = true;
                    operation.activity_result_type.assign(
                        activity.canonical_result_type_name != nullptr
                            ? activity.canonical_result_type_name : activity.result_type_name,
                        activity.canonical_result_type_name != nullptr
                            ? activity.canonical_result_type_name_length
                            : activity.result_type_name_length);
                } else if (activity_error != VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE) {
                    return false;
                }
            }
            if (spec.kind == VJ_WORKFLOW_OPERATION_MAP) {
                VjWorkflowMapSpec map{};
                if (vj_workflow_ir_get_map_spec(workflow, operation_id, &map) != VJ_WORKFLOW_IR_OK) {
                    return false;
                }
                operation.map_result_binding.assign(map.result_binding, map.result_binding_length);
            }
            if (spec.kind == VJ_WORKFLOW_OPERATION_REDUCE) {
                VjWorkflowReduceSpec reduce{};
                if (vj_workflow_ir_get_reduce_spec(workflow, operation_id, &reduce) !=
                    VJ_WORKFLOW_IR_OK) {
                    return false;
                }
                operation.reduce_reducer_binding.assign(reduce.reducer_binding,
                                                        reduce.reducer_binding_length);
                operation.reduce_result_binding.assign(reduce.result_binding,
                                                       reduce.result_binding_length);
            }
            const size_t child_count = vj_workflow_ir_operation_child_count(workflow, operation_id);
            for (size_t child_index = 0; child_index < child_count; ++child_index) {
                VjWorkflowChildBlock child{};
                if (vj_workflow_ir_operation_child_at(workflow, operation_id, child_index, &child) !=
                    VJ_WORKFLOW_IR_OK) {
                    return false;
                }
                operation.children.push_back(child);
            }
            const size_t choice_arm_count = vj_workflow_ir_choice_arm_count(workflow, operation_id);
            operation.choice_arms.reserve(choice_arm_count);
            operation.choice_arm_bindings.reserve(choice_arm_count);
            for (size_t arm_index = 0; arm_index < choice_arm_count; ++arm_index) {
                VjWorkflowChoiceArm arm{};
                if (vj_workflow_ir_choice_arm_at(workflow, operation_id, arm_index, &arm) !=
                    VJ_WORKFLOW_IR_OK) {
                    return false;
                }
                operation.choice_arm_bindings.emplace_back(
                    arm.binding == nullptr ? "" : arm.binding, arm.binding_length);
                arm.binding = nullptr;
                operation.choice_arms.push_back(arm);
            }
            for (size_t arm_index = 0; arm_index < operation.choice_arms.size(); ++arm_index) {
                VjWorkflowChoiceArm& arm = operation.choice_arms[arm_index];
                arm.binding = arm.is_else || arm.condition_operation_id != 0
                                  ? nullptr
                                  : operation.choice_arm_bindings[arm_index].c_str();
                arm.binding_length = arm.is_else || arm.condition_operation_id != 0
                                         ? 0
                                         : operation.choice_arm_bindings[arm_index].size();
            }
            auto inserted = runtime->operations.emplace(operation_id, std::move(operation));
            if (!inserted.second) {
                return false;
            }
            inserted.first->second.spec.binding = inserted.first->second.binding.empty()
                                                       ? nullptr
                                                       : inserted.first->second.binding.c_str();
        }
        const Operation& operation = runtime->operations.at(operation_id);
        for (const VjWorkflowChildBlock& child : operation.children) {
            if (!copy_block(workflow, child.block_id, runtime, copied)) {
                return false;
            }
        }
        for (const VjWorkflowChoiceArm& arm : operation.choice_arms) {
            if (!copy_block(workflow, arm.block_id, runtime, copied)) {
                return false;
            }
        }
    }
    runtime->blocks.emplace(block_id, std::move(block));
    return true;
}

const VjWorkflowChildBlock* child_for_role(const Operation& operation,
                                           VjWorkflowChildBlockRole role) {
    for (const VjWorkflowChildBlock& child : operation.children) {
        if (child.role == role) {
            return &child;
        }
    }
    return nullptr;
}

const VjWorkflowChildBlock* select_try_catch(
    VjWorkflowRuntime* runtime, const Operation& operation,
    const VjWorkflowExecutionContext& execution_context,
    const Operation* failure_operation = nullptr) {
    const char* failure_type_name = nullptr;
    size_t failure_type_name_length = 0;
    const bool has_failure_type = runtime->callbacks.resolve_failure_type != nullptr &&
        runtime->callbacks.resolve_failure_type(
            runtime->callbacks.context,
            failure_operation != nullptr ? &failure_operation->spec : &operation.spec,
                                                &execution_context, &failure_type_name,
                                                &failure_type_name_length) &&
        failure_type_name != nullptr && failure_type_name_length != 0;
    for (const VjWorkflowChildBlock& child : operation.children) {
        if (child.role != VJ_WORKFLOW_CHILD_CATCH) continue;
        if (child.catch_type_name == nullptr || child.catch_type_name_length == 0) {
            return &child;
        }
        if (has_failure_type && child.catch_type_name_length == failure_type_name_length &&
            std::memcmp(child.catch_type_name, failure_type_name,
                        failure_type_name_length) == 0) {
            return &child;
        }
    }
    return nullptr;
}

const VjWorkflowChoiceArm* select_choice_arm(VjWorkflowRuntime* runtime,
                                              const Operation& operation,
                                              const VjWorkflowExecutionContext& execution_context) {
    if (runtime->callbacks.evaluate_choice_arm == nullptr) return nullptr;
    for (const VjWorkflowChoiceArm& arm : operation.choice_arms) {
        bool selected = arm.is_else;
        if (!arm.is_else &&
            !runtime->callbacks.evaluate_choice_arm(runtime->callbacks.context, &operation.spec, &arm,
                                                    &execution_context, &selected)) {
            return nullptr;
        }
        if (selected) {
            std::lock_guard<std::mutex> const lock(runtime->selected_choices_mutex);
            runtime->selected_choices[operation.spec.id] = arm.arm_index;
            return &arm;
        }
    }
    return nullptr;
}

bool block_requires_child_suspension(const VjWorkflowRuntime* runtime, VjWorkflowBlockId block_id,
                                     std::unordered_set<VjWorkflowBlockId>* visiting) {
    if (!visiting->insert(block_id).second) {
        return true;
    }
    const auto block_it = runtime->blocks.find(block_id);
    if (block_it == runtime->blocks.end()) {
        return true;
    }
    for (VjWorkflowOperationId const operation_id : block_it->second.operations) {
        const auto operation_it = runtime->operations.find(operation_id);
        if (operation_it == runtime->operations.end()) {
            return true;
        }
        const Operation& operation = operation_it->second;
        if (operation.spec.kind == VJ_WORKFLOW_OPERATION_WAIT ||
            operation.spec.kind == VJ_WORKFLOW_OPERATION_AWAIT_EVENT ||
            operation.spec.kind == VJ_WORKFLOW_OPERATION_DELAY ||
            operation.spec.kind == VJ_WORKFLOW_OPERATION_TIMER ||
            operation.spec.kind == VJ_WORKFLOW_OPERATION_TIMEOUT) {
            return true;
        }
        for (const VjWorkflowChildBlock& child : operation.children) {
            if (block_requires_child_suspension(runtime, child.block_id, visiting)) {
                return true;
            }
        }
        for (const VjWorkflowChoiceArm& arm : operation.choice_arms) {
            if (block_requires_child_suspension(runtime, arm.block_id, visiting)) {
                return true;
            }
        }
    }
    visiting->erase(block_id);
    return false;
}

bool block_requires_child_suspension(const VjWorkflowRuntime* runtime, VjWorkflowBlockId block_id) {
    std::unordered_set<VjWorkflowBlockId> visiting;
    return block_requires_child_suspension(runtime, block_id, &visiting);
}

bool block_supports_parallel_suspension(const VjWorkflowRuntime* runtime, VjWorkflowBlockId block_id,
                                        std::unordered_set<VjWorkflowBlockId>* visiting) {
    if (!visiting->insert(block_id).second) {
        return false;
    }
    const auto block_it = runtime->blocks.find(block_id);
    if (block_it == runtime->blocks.end()) {
        return false;
    }
    for (VjWorkflowOperationId const operation_id : block_it->second.operations) {
        const auto operation_it = runtime->operations.find(operation_id);
        if (operation_it == runtime->operations.end()) {
            return false;
        }
        const Operation& operation = operation_it->second;
        if (operation.spec.kind == VJ_WORKFLOW_OPERATION_TASK ||
            operation.spec.kind == VJ_WORKFLOW_OPERATION_WAIT ||
            operation.spec.kind == VJ_WORKFLOW_OPERATION_AWAIT_EVENT ||
            operation.spec.kind == VJ_WORKFLOW_OPERATION_DELAY ||
            operation.spec.kind == VJ_WORKFLOW_OPERATION_TIMER ||
            operation.spec.kind == VJ_WORKFLOW_OPERATION_CANCEL) {
            continue;
        }
        if (operation.spec.kind == VJ_WORKFLOW_OPERATION_PARALLEL ||
            operation.spec.kind == VJ_WORKFLOW_OPERATION_JOIN) {
            if (operation.children.empty()) return false;
            for (const VjWorkflowChildBlock& child : operation.children) {
                if (!block_supports_parallel_suspension(runtime, child.block_id, visiting)) {
                    return false;
                }
            }
            continue;
        }
        if (operation.spec.kind == VJ_WORKFLOW_OPERATION_FOR_EACH) {
            const VjWorkflowChildBlock* body = child_for_role(operation, VJ_WORKFLOW_CHILD_BODY);
            if (body == nullptr ||
                !block_supports_parallel_suspension(runtime, body->block_id, visiting)) {
                return false;
            }
            continue;
        }
        if (operation.spec.kind == VJ_WORKFLOW_OPERATION_TIMEOUT ||
            operation.spec.kind == VJ_WORKFLOW_OPERATION_TRY) {
            for (const VjWorkflowChildBlock& child : operation.children) {
                if (!block_supports_parallel_suspension(runtime, child.block_id, visiting)) {
                    return false;
                }
            }
            continue;
        }
        if (operation.spec.kind == VJ_WORKFLOW_OPERATION_RETRY) {
            const VjWorkflowChildBlock* body = child_for_role(operation, VJ_WORKFLOW_CHILD_BODY);
            if (body == nullptr ||
                !block_supports_parallel_suspension(runtime, body->block_id, visiting)) {
                return false;
            }
            continue;
        }
        if (operation.spec.kind != VJ_WORKFLOW_OPERATION_IF &&
            operation.spec.kind != VJ_WORKFLOW_OPERATION_CHOOSE) {
            return false;
        }
        for (const VjWorkflowChildBlock& child : operation.children) {
            if (!block_supports_parallel_suspension(runtime, child.block_id, visiting)) {
                return false;
            }
        }
        for (const VjWorkflowChoiceArm& arm : operation.choice_arms) {
            if (!block_supports_parallel_suspension(runtime, arm.block_id, visiting)) {
                return false;
            }
        }
    }
    visiting->erase(block_id);
    return true;
}

bool block_supports_parallel_suspension(const VjWorkflowRuntime* runtime, VjWorkflowBlockId block_id) {
    std::unordered_set<VjWorkflowBlockId> visiting;
    return block_supports_parallel_suspension(runtime, block_id, &visiting);
}

bool register_task_compensation(VjWorkflowRuntime* runtime, const Operation& operation,
                                const VjWorkflowExecutionContext& execution_context) {
    if (runtime->running_compensations) return true;
    const VjWorkflowChildBlock* compensation =
        child_for_role(operation, VJ_WORKFLOW_CHILD_COMPENSATION);
    if (compensation == nullptr) return true;
    if (block_requires_child_suspension(runtime, compensation->block_id)) return false;
    std::vector<CompensationEntry>* destination = active_compensation_collector != nullptr
        ? active_compensation_collector : &runtime->compensations;
    destination->push_back(
        CompensationEntry{compensation->block_id, execution_context, operation.spec.id});
    return true;
}

bool map_item_compensation(const VjWorkflowRuntime* runtime, const Operation& operation,
                           uint64_t item_index, CompensationEntry* entry) {
    if (runtime == nullptr || entry == nullptr) return false;
    *entry = CompensationEntry{VJ_WORKFLOW_INVALID_ID, {}, VJ_WORKFLOW_INVALID_ID};
    const VjWorkflowChildBlock* compensation =
        child_for_role(operation, VJ_WORKFLOW_CHILD_COMPENSATION);
    if (compensation == nullptr) return true;
    if (compensation->block_id == VJ_WORKFLOW_INVALID_ID ||
        block_requires_child_suspension(runtime, compensation->block_id)) return false;
    *entry = CompensationEntry{compensation->block_id,
                               VjWorkflowExecutionContext{item_index, true}, operation.spec.id};
    return true;
}

void move_map_compensations_to_runtime(VjWorkflowRuntime* runtime,
                                       std::vector<CompensationEntry>* source) {
    if (runtime == nullptr || source == nullptr || source->empty()) return;
    runtime->compensations.insert(runtime->compensations.end(), source->begin(), source->end());
    source->clear();
}

bool execute_block_immediate(VjWorkflowRuntime* runtime, VjWorkflowBlockId block_id,
                             const VjWorkflowExecutionContext& execution_context);

bool execute_parallel_immediate(VjWorkflowRuntime* runtime, const Operation& operation,
                                const VjWorkflowExecutionContext& execution_context) {
    for (const VjWorkflowChildBlock& child : operation.children) {
        if (block_requires_child_suspension(runtime, child.block_id)) return false;
    }
    std::vector<unsigned char> results(operation.children.size(), 0);
    const size_t worker_count = runtime->callbacks.max_worker_count == 0
        ? operation.children.size()
        : static_cast<size_t>(std::min<uint64_t>(runtime->callbacks.max_worker_count,
                                                  operation.children.size()));
    std::vector<std::vector<CompensationEntry>> child_compensations(operation.children.size());
    for (size_t begin = 0; begin < operation.children.size(); begin += worker_count) {
        const size_t count = std::min(worker_count, operation.children.size() - begin);
        std::vector<std::thread> workers;
        workers.reserve(count);
        for (size_t offset = 0; offset < count; ++offset) {
            const size_t index = begin + offset;
            const VjWorkflowChildBlock child = operation.children[index];
            workers.emplace_back([runtime, child, execution_context, &results,
                                  &child_compensations, index]() {
                std::vector<CompensationEntry>* previous_collector = active_compensation_collector;
                active_compensation_collector = &child_compensations[index];
                results[index] = execute_block_immediate(runtime, child.block_id, execution_context) ? 1 : 0;
                active_compensation_collector = previous_collector;
            });
        }
        for (std::thread& worker : workers) worker.join();
    }
    std::vector<CompensationEntry>* destination = active_compensation_collector != nullptr
        ? active_compensation_collector : &runtime->compensations;
    for (const std::vector<CompensationEntry>& child_entries : child_compensations) {
        destination->insert(destination->end(), child_entries.begin(), child_entries.end());
    }
    return std::all_of(results.begin(), results.end(), [](unsigned char result) { return result != 0; });
}

bool execute_join_any_immediate(VjWorkflowRuntime* runtime, const Operation& operation,
                                const VjWorkflowExecutionContext& execution_context) {
    if (operation.spec.numeric_value != VJ_WORKFLOW_JOIN_MODE_ANY ||
        operation.children.size() < 2 ||
        runtime->callbacks.request_join_child_cancel == nullptr) {
        return false;
    }
    for (const VjWorkflowChildBlock& child : operation.children) {
        if (block_requires_child_suspension(runtime, child.block_id)) return false;
    }

    const size_t child_count = operation.children.size();
    const size_t worker_count = runtime->callbacks.max_worker_count == 0
        ? child_count
        : static_cast<size_t>(std::min<uint64_t>(runtime->callbacks.max_worker_count,
                                                  child_count));
    std::atomic<size_t> terminal_child{child_count};
    std::atomic<bool> terminal_success{false};
    std::atomic<bool> cancellation_failed{false};
    std::atomic<size_t> next_child{0};
    std::vector<std::thread> workers;
    workers.reserve(worker_count);
    for (size_t worker_index = 0; worker_index < worker_count; ++worker_index) {
        workers.emplace_back([runtime, &operation, execution_context, &terminal_child,
                              &terminal_success, &cancellation_failed, &next_child,
                              child_count]() {
            while (terminal_child.load(std::memory_order_acquire) == child_count) {
                const size_t child_index = next_child.fetch_add(1, std::memory_order_relaxed);
                if (child_index >= child_count) return;
                if (terminal_child.load(std::memory_order_acquire) != child_count) return;
                const bool success = execute_block_immediate(
                    runtime, operation.children[child_index].block_id, execution_context);
                size_t no_terminal = child_count;
                if (!terminal_child.compare_exchange_strong(
                        no_terminal, child_index, std::memory_order_acq_rel)) {
                    return;
                }
                terminal_success.store(success, std::memory_order_release);
                for (size_t loser_index = 0; loser_index < child_count; ++loser_index) {
                    if (loser_index == child_index) continue;
                    if (!runtime->callbacks.request_join_child_cancel(
                            runtime->callbacks.context, &operation.spec,
                            static_cast<uint32_t>(loser_index), &execution_context)) {
                        cancellation_failed.store(true, std::memory_order_release);
                    }
                }
                return;
            }
        });
    }
    for (std::thread& worker : workers) worker.join();
    return terminal_child.load(std::memory_order_acquire) != child_count &&
           terminal_success.load(std::memory_order_acquire) &&
           !cancellation_failed.load(std::memory_order_acquire);
}

bool execute_race_immediate(VjWorkflowRuntime* runtime, const Operation& operation,
                            const VjWorkflowExecutionContext& execution_context) {
    if (operation.spec.numeric_value != VJ_WORKFLOW_RACE_MODE_FIRST_SUCCESS ||
        operation.children.size() < 2 || runtime->callbacks.request_race_child_cancel == nullptr) {
        return false;
    }
    for (const VjWorkflowChildBlock& child : operation.children) {
        if (child.role != VJ_WORKFLOW_CHILD_BRANCH ||
            block_requires_child_suspension(runtime, child.block_id)) {
            return false;
        }
    }

    const size_t child_count = operation.children.size();
    const size_t worker_count = runtime->callbacks.max_worker_count == 0
        ? child_count
        : static_cast<size_t>(std::min<uint64_t>(runtime->callbacks.max_worker_count, child_count));
    std::atomic<size_t> next_child{0};
    std::atomic<size_t> winner{child_count};
    std::atomic<size_t> lowest_failure{child_count};
    std::atomic<bool> cancellation_failed{false};
    std::vector<std::thread> workers;
    workers.reserve(worker_count);
    for (size_t worker_index = 0; worker_index < worker_count; ++worker_index) {
        workers.emplace_back([runtime, &operation, execution_context, &next_child, &winner,
                              &lowest_failure, &cancellation_failed, child_count]() {
            while (winner.load(std::memory_order_acquire) == child_count) {
                const size_t child_index = next_child.fetch_add(1, std::memory_order_relaxed);
                if (child_index >= child_count) return;
                if (winner.load(std::memory_order_acquire) != child_count) return;
                const VjWorkflowChildBlock& child = operation.children[child_index];
                if (execute_block_immediate(runtime, child.block_id, execution_context)) {
                    size_t no_winner = child_count;
                    if (winner.compare_exchange_strong(no_winner, child_index,
                                                       std::memory_order_acq_rel)) {
                        emit_race_audit_transition(runtime,
                                                   VJ_WORKFLOW_RUNTIME_TRANSITION_RACE_WINNER_SELECTED,
                                                   operation.spec.id, static_cast<uint32_t>(child_index));
                        for (size_t loser_index = 0; loser_index < child_count; ++loser_index) {
                            if (loser_index == child_index) continue;
                            emit_race_audit_transition(runtime,
                                                       VJ_WORKFLOW_RUNTIME_TRANSITION_RACE_CHILD_CANCEL_REQUESTED,
                                                       operation.spec.id,
                                                       static_cast<uint32_t>(loser_index));
                            if (!runtime->callbacks.request_race_child_cancel(
                                    runtime->callbacks.context, &operation.spec,
                                    static_cast<uint32_t>(loser_index), &execution_context)) {
                                cancellation_failed.store(true, std::memory_order_release);
                            }
                        }
                    }
                    return;
                }
                size_t observed_failure = lowest_failure.load(std::memory_order_relaxed);
                while (child_index < observed_failure &&
                       !lowest_failure.compare_exchange_weak(observed_failure, child_index,
                                                             std::memory_order_release,
                                                             std::memory_order_relaxed)) {
                }
            }
        });
    }
    for (std::thread& worker : workers) worker.join();

    const size_t winner_index = winner.load(std::memory_order_acquire);
    if (winner_index == child_count) {
        const size_t failure_index = lowest_failure.load(std::memory_order_acquire);
        if (failure_index < child_count) {
            std::lock_guard<std::mutex> const lock(runtime->failed_races_mutex);
            runtime->failed_races[operation.spec.id] = static_cast<uint32_t>(failure_index);
        }
        return false;
    }
    if (cancellation_failed.load(std::memory_order_acquire)) return false;
    {
        std::lock_guard<std::mutex> const lock(runtime->selected_races_mutex);
        runtime->selected_races[operation.spec.id] = static_cast<uint32_t>(winner_index);
    }
    return true;
}

bool execute_for_each_immediate(VjWorkflowRuntime* runtime, const Operation& operation) {
    if (runtime->callbacks.enumerate_for_each == nullptr) return false;
    const VjWorkflowChildBlock* body = child_for_role(operation, VJ_WORKFLOW_CHILD_BODY);
    if (body == nullptr || block_requires_child_suspension(runtime, body->block_id)) return false;
    uint64_t item_count = 0;
    if (!runtime->callbacks.enumerate_for_each(runtime->callbacks.context, &operation.spec, &item_count)) {
        return false;
    }
    const uint64_t concurrency_limit = runtime->callbacks.max_worker_count == 0
        ? operation.spec.numeric_value
        : std::min(operation.spec.numeric_value, runtime->callbacks.max_worker_count);
    for (uint64_t begin = 0; begin < item_count;) {
        const uint64_t count = std::min(concurrency_limit, item_count - begin);
        std::vector<std::thread> workers;
        std::vector<unsigned char> results(static_cast<size_t>(count), 0);
        workers.reserve(static_cast<size_t>(count));
        for (uint64_t offset = 0; offset < count; ++offset) {
            const VjWorkflowExecutionContext item_context{begin + offset, true};
            workers.emplace_back([runtime, body, item_context, &results, offset]() {
                results[static_cast<size_t>(offset)] =
                    execute_block_immediate(runtime, body->block_id, item_context) ? 1 : 0;
            });
        }
        for (std::thread& worker : workers) worker.join();
        if (std::any_of(results.begin(), results.end(), [](unsigned char result) { return result == 0; })) {
            return false;
        }
        // Advance by the batch actually processed.  Advancing by the limit
        // can wrap uint64_t on the final batch and revisit earlier items.
        begin += count;
    }
    return true;
}

bool copy_map_result(const VjWorkflowIr* workflow, const VjWorkflowArgumentSpec& source,
                     MapResultValue* destination,
                     const std::string* declared_type_name = nullptr) {
    if (destination == nullptr || source.kind == VJ_WORKFLOW_ARGUMENT_ITERATION_ITEM) {
        return false;
    }
    if (declared_type_name != nullptr && !declared_type_name->empty() &&
        !vj_workflow_argument_matches_input_type(
            workflow, &source, declared_type_name->c_str(), declared_type_name->size())) {
        return false;
    }
    switch (source.kind) {
        case VJ_WORKFLOW_ARGUMENT_INTEGER:
        case VJ_WORKFLOW_ARGUMENT_FLOAT:
        case VJ_WORKFLOW_ARGUMENT_BOOLEAN:
        case VJ_WORKFLOW_ARGUMENT_NULL:
            destination->value = source;
            break;
        case VJ_WORKFLOW_ARGUMENT_STRING:
            // An empty string is a valid scalar result.  The callback ABI permits a
            // null pointer when the length is zero, so normalize that representation
            // into owned storage instead of rejecting it as if it were a missing value.
            destination->string_value.assign(source.string_value == nullptr ? "" : source.string_value,
                                             source.string_length);
            destination->value = source;
            destination->value.string_value = destination->string_value.c_str();
            destination->value.string_length = destination->string_value.size();
            break;
        case VJ_WORKFLOW_ARGUMENT_JSON: {
            if (source.string_value == nullptr) return false;
            VjJsonResult parsed = vj_json_parse_n(source.string_value, source.string_length);
            const bool valid = parsed.value != nullptr;
            vj_json_result_free(&parsed);
            if (!valid) return false;
            destination->string_value.assign(source.string_value, source.string_length);
            destination->value = source;
            destination->value.string_value = destination->string_value.c_str();
            destination->value.string_length = destination->string_value.size();
            break;
        }
        default:
            return false;
    }
    const char* source_type_name = source.canonical_input_type_name != nullptr
        ? source.canonical_input_type_name : source.input_type_name;
    const size_t source_type_name_length = source.canonical_input_type_name != nullptr
        ? source.canonical_input_type_name_length : source.input_type_name_length;
    if (source_type_name != nullptr && source_type_name_length != 0) {
        destination->type_name.assign(source_type_name, source_type_name_length);
    } else if (declared_type_name != nullptr && !declared_type_name->empty()) {
        destination->type_name = *declared_type_name;
    }
    snapshot_value_rebind(destination);
    return true;
}

bool copy_stored_map_result(const MapResultValue& source, MapResultValue* destination) {
    if (destination == nullptr) return false;
    destination->value = source.value;
    destination->string_value = source.string_value;
    destination->type_name = source.type_name;
    if (destination->value.kind == VJ_WORKFLOW_ARGUMENT_STRING ||
        destination->value.kind == VJ_WORKFLOW_ARGUMENT_JSON) {
        destination->value.string_value = destination->string_value.c_str();
        destination->value.string_length = destination->string_value.size();
    }
    return true;
}

bool capture_choice_result(VjWorkflowRuntime* runtime, const Operation& choose,
                           const VjWorkflowChoiceArm& arm) {
    if (runtime == nullptr || choose.spec.kind != VJ_WORKFLOW_OPERATION_CHOOSE) return false;
    if (choose.binding.empty()) return true;
    const auto block_it = runtime->blocks.find(arm.block_id);
    if (block_it == runtime->blocks.end()) return false;
    std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
    for (auto operation_it = block_it->second.operations.rbegin();
         operation_it != block_it->second.operations.rend(); ++operation_it) {
        const auto result_it = runtime->operation_results.find(*operation_it);
        if (result_it == runtime->operation_results.end()) continue;
        MapResultValue copied;
        if (!copy_stored_map_result(result_it->second, &copied)) return false;
        runtime->operation_results[choose.spec.id] = std::move(copied);
        snapshot_value_rebind(&runtime->operation_results[choose.spec.id]);
        return true;
    }
    return false;
}

VjJsonValue* map_result_json_value(const MapResultValue& source) {
    switch (source.value.kind) {
        case VJ_WORKFLOW_ARGUMENT_INTEGER:
            return vj_json_integer(source.value.integer_value);
        case VJ_WORKFLOW_ARGUMENT_FLOAT:
            return vj_json_number(source.value.float_value);
        case VJ_WORKFLOW_ARGUMENT_BOOLEAN:
            return vj_json_bool(source.value.boolean_value);
        case VJ_WORKFLOW_ARGUMENT_NULL:
            return vj_json_null();
        case VJ_WORKFLOW_ARGUMENT_STRING:
            return vj_json_string_n(source.string_value.data(), source.string_value.size());
        case VJ_WORKFLOW_ARGUMENT_JSON: {
            VjJsonResult parsed = vj_json_parse_n(source.string_value.data(), source.string_value.size());
            if (parsed.value == nullptr) {
                vj_json_result_free(&parsed);
                return nullptr;
            }
            VjJsonValue* value = parsed.value;
            parsed.value = nullptr;
            vj_json_result_free(&parsed);
            return value;
        }
        default:
            return nullptr;
    }
}

bool copy_map_results_as_operation_result(const VjWorkflowIr* workflow,
                                          const std::vector<MapResultValue>& source,
                                          const std::string& element_type,
                                          MapResultValue* destination) {
    if (workflow == nullptr || destination == nullptr || element_type.empty()) return false;
    VjJsonValue* array = vj_json_array();
    if (array == nullptr) return false;
    for (const MapResultValue& item : source) {
        VjJsonValue* value = map_result_json_value(item);
        if (value == nullptr || !vj_json_array_push(array, value)) {
            if (value != nullptr) vj_json_free(value);
            vj_json_free(array);
            return false;
        }
    }
    char* serialized = vj_json_stringify(array);
    vj_json_free(array);
    if (serialized == nullptr) return false;
    destination->string_value.assign(serialized);
    std::free(serialized);
    destination->type_name = "[" + element_type + "]";
    destination->value = VjWorkflowArgumentSpec{};
    destination->value.kind = VJ_WORKFLOW_ARGUMENT_JSON;
    destination->value.string_value = destination->string_value.c_str();
    destination->value.string_length = destination->string_value.size();
    snapshot_value_rebind(destination);
    // Item-level validation covers freshly executed map callbacks.  The
    // aggregate may also be assembled from restored snapshot state, where
    // those callbacks are not re-run.  Validate the complete [T] value at
    // this boundary so restored or otherwise stale item values cannot cross
    // the operation-result ABI with an invalid declared shape.
    return vj_workflow_argument_matches_input_type(
        workflow, &destination->value, destination->type_name.c_str(),
        destination->type_name.size());
}

bool execute_map_immediate(VjWorkflowRuntime* runtime, const Operation& operation) {
    if (runtime->callbacks.enumerate_for_each == nullptr ||
        runtime->callbacks.execute_task_with_result == nullptr) return false;
    const VjWorkflowChildBlock* body = child_for_role(operation, VJ_WORKFLOW_CHILD_BODY);
    if (body == nullptr || block_requires_child_suspension(runtime, body->block_id)) return false;
    const auto block_it = runtime->blocks.find(body->block_id);
    if (block_it == runtime->blocks.end() || block_it->second.operations.size() != 1) return false;
    const auto task_it = runtime->operations.find(block_it->second.operations.front());
    if (task_it == runtime->operations.end() || task_it->second.spec.kind != VJ_WORKFLOW_OPERATION_TASK) {
        return false;
    }
    uint64_t item_count = 0;
    if (!runtime->callbacks.enumerate_for_each(runtime->callbacks.context, &operation.spec, &item_count) ||
        item_count > SIZE_MAX) return false;
    const uint64_t worker_limit = operation.spec.numeric_value == 0
        ? (runtime->callbacks.max_worker_count == 0 ? 1 : runtime->callbacks.max_worker_count)
        : (runtime->callbacks.max_worker_count == 0
               ? operation.spec.numeric_value
               : std::min(operation.spec.numeric_value, runtime->callbacks.max_worker_count));
    if (worker_limit == 0) return false;
    std::vector<MapResultValue> results(static_cast<size_t>(item_count));
    for (uint64_t begin = 0; begin < item_count;) {
        const uint64_t count = std::min(worker_limit, item_count - begin);
        std::vector<std::thread> workers;
        std::vector<unsigned char> succeeded(static_cast<size_t>(count), 0);
        workers.reserve(static_cast<size_t>(count));
        for (uint64_t offset = 0; offset < count; ++offset) {
            workers.emplace_back([runtime, &task = task_it->second, &results, &succeeded, begin, offset]() {
                VjWorkflowArgumentSpec result{};
                const VjWorkflowExecutionContext context{begin + offset, true};
                if (runtime->callbacks.execute_task_with_result(runtime->callbacks.context, &task.spec,
                                                                &context, &result) &&
                    copy_map_result(runtime->workflow, result,
                                    &results[static_cast<size_t>(begin + offset)],
                                    &task.activity_result_type)) {
                    succeeded[static_cast<size_t>(offset)] = 1;
                }
            });
        }
        for (std::thread& worker : workers) worker.join();
        for (uint64_t offset = 0; offset < count; ++offset) {
            if (succeeded[static_cast<size_t>(offset)] == 0) continue;
            CompensationEntry entry{};
            if (!map_item_compensation(runtime, task_it->second, begin + offset, &entry)) return false;
            if (entry.block_id != VJ_WORKFLOW_INVALID_ID) runtime->compensations.push_back(entry);
        }
        if (std::any_of(succeeded.begin(), succeeded.end(),
                        [](unsigned char succeeded_item) { return succeeded_item == 0; })) {
            return false;
        }
        // Advance by the batch actually processed so the final partial batch
        // cannot overflow the uint64_t cursor.
        begin += count;
    }
    std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
    runtime->map_results[operation.spec.id] = std::move(results);
    const auto map_results = runtime->map_results.find(operation.spec.id);
    const std::string element_type = task_it->second.activity_result_type.empty()
        ? "any" : task_it->second.activity_result_type;
    if (map_results == runtime->map_results.end() ||
        !copy_map_results_as_operation_result(runtime->workflow, map_results->second, element_type,
                                              &runtime->operation_results[operation.spec.id])) {
        return false;
    }
    return true;
}

bool start_map_scope(VjWorkflowRuntime* runtime, const Operation& operation) {
    if (runtime == nullptr || runtime->callbacks.enumerate_for_each == nullptr ||
        runtime->callbacks.execute_task_with_result == nullptr ||
        !runtime->map_scopes.empty()) return false;
    const VjWorkflowChildBlock* body = child_for_role(operation, VJ_WORKFLOW_CHILD_BODY);
    if (body == nullptr) return false;
    const auto block_it = runtime->blocks.find(body->block_id);
    if (block_it == runtime->blocks.end() || block_it->second.operations.size() != 1) return false;
    const auto task_it = runtime->operations.find(block_it->second.operations.front());
    if (task_it == runtime->operations.end() ||
        task_it->second.spec.kind != VJ_WORKFLOW_OPERATION_TASK) return false;
    uint64_t item_count = 0;
    if (!runtime->callbacks.enumerate_for_each(runtime->callbacks.context, &operation.spec, &item_count) ||
        item_count > SIZE_MAX) return false;
    const uint64_t worker_limit = operation.spec.numeric_value == 0
        ? (runtime->callbacks.max_worker_count == 0 ? 1 : runtime->callbacks.max_worker_count)
        : (runtime->callbacks.max_worker_count == 0
               ? operation.spec.numeric_value
               : std::min(operation.spec.numeric_value, runtime->callbacks.max_worker_count));
    if (worker_limit == 0) return false;
    runtime->map_scopes.push_back(MapScope{operation.spec.id, body->block_id,
                                           task_it->second.spec.id, item_count, 0,
                                           worker_limit,
                                           std::vector<MapResultValue>(static_cast<size_t>(item_count)),
                                           {}});
    return true;
}

bool advance_map_scope(VjWorkflowRuntime* runtime) {
    if (runtime == nullptr || runtime->map_scopes.size() != 1) return false;
    MapScope& scope = runtime->map_scopes.front();
    const auto task_it = runtime->operations.find(scope.task_operation_id);
    if (task_it == runtime->operations.end()) return false;
    if (scope.next_item_index < scope.item_count) {
        const uint64_t begin = scope.next_item_index;
        const uint64_t count = std::min(scope.worker_limit, scope.item_count - begin);
        std::vector<std::thread> workers;
        std::vector<unsigned char> succeeded(static_cast<size_t>(count), 0);
        workers.reserve(static_cast<size_t>(count));
        for (uint64_t offset = 0; offset < count; ++offset) {
            workers.emplace_back([runtime, &task = task_it->second, &scope, &succeeded,
                                  begin, offset]() {
                VjWorkflowArgumentSpec result{};
                const VjWorkflowExecutionContext context{begin + offset, true};
                if (runtime->callbacks.execute_task_with_result(
                        runtime->callbacks.context, &task.spec, &context, &result) &&
                    copy_map_result(runtime->workflow, result,
                                    &scope.results[static_cast<size_t>(begin + offset)],
                                    &task.activity_result_type)) {
                    succeeded[static_cast<size_t>(offset)] = 1;
                }
            });
        }
        for (std::thread& worker : workers) worker.join();
        for (uint64_t offset = 0; offset < count; ++offset) {
            if (succeeded[static_cast<size_t>(offset)] == 0) continue;
            CompensationEntry entry{};
            if (!map_item_compensation(runtime, task_it->second, begin + offset, &entry)) {
                move_map_compensations_to_runtime(runtime, &scope.item_compensations);
                return false;
            }
            if (entry.block_id != VJ_WORKFLOW_INVALID_ID) scope.item_compensations.push_back(entry);
        }
        if (std::any_of(succeeded.begin(), succeeded.end(),
                        [](unsigned char value) { return value == 0; })) {
            move_map_compensations_to_runtime(runtime, &scope.item_compensations);
            return false;
        }
        scope.next_item_index += count;
    }
    bool checkpoint = false;
    {
        std::lock_guard<std::mutex> const lock(runtime->map_checkpoint_mutex);
        checkpoint = runtime->map_checkpoint_requested;
        if (checkpoint) {
            runtime->map_checkpoint_ready = true;
            runtime->status.store(VJ_WORKFLOW_RUNTIME_SUSPENDED);
        }
    }
    if (checkpoint) {
        runtime->map_checkpoint_cv.notify_all();
        return true;
    }
    if (scope.next_item_index < scope.item_count) return true;
    move_map_compensations_to_runtime(runtime, &scope.item_compensations);
    {
        std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
        runtime->map_results[scope.operation_id] = std::move(scope.results);
        const auto map_results = runtime->map_results.find(scope.operation_id);
        const auto operation = runtime->operations.find(scope.operation_id);
        const std::string element_type = task_it->second.activity_result_type.empty()
            ? "any" : task_it->second.activity_result_type;
        if (map_results == runtime->map_results.end() || operation == runtime->operations.end() ||
            !copy_map_results_as_operation_result(
                runtime->workflow,
                map_results->second,
                element_type,
                &runtime->operation_results[scope.operation_id])) {
            return false;
        }
    }
    const auto frame_it = std::find_if(runtime->frames.rbegin(), runtime->frames.rend(),
                                       [](const Frame& frame) {
                                           return frame.block_id != VJ_WORKFLOW_INVALID_ID;
                                       });
    if (frame_it == runtime->frames.rend()) return false;
    Frame& frame = runtime->frames[static_cast<size_t>(
        std::distance(frame_it, runtime->frames.rend()) - 1)];
    const auto block_it = runtime->blocks.find(frame.block_id);
    if (block_it == runtime->blocks.end() || frame.next_operation_index >= block_it->second.operations.size() ||
        block_it->second.operations[frame.next_operation_index] != scope.operation_id) return false;
    ++frame.next_operation_index;
    runtime->map_scopes.clear();
    return true;
}

bool execute_evaluate_immediate(VjWorkflowRuntime* runtime, const Operation& operation,
                                const VjWorkflowExecutionContext& execution_context) {
    if (runtime->callbacks.execute_task_with_result == nullptr) return false;
    VjWorkflowArgumentSpec result{};
    MapResultValue stored;
    if (!runtime->callbacks.execute_task_with_result(
            runtime->callbacks.context, &operation.spec, &execution_context, &result) ||
        !copy_map_result(runtime->workflow, result, &stored)) {
        return false;
    }
    std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
    runtime->operation_results[operation.spec.id] = std::move(stored);
    return true;
}

bool execute_reduce_immediate(VjWorkflowRuntime* runtime, const Operation& operation) {
    if (runtime->callbacks.execute_reducer == nullptr || operation.spec.binding == nullptr ||
        operation.reduce_reducer_binding.empty() || operation.reduce_result_binding.empty()) {
        return false;
    }
    VjWorkflowOperationId source_map_id = VJ_WORKFLOW_INVALID_ID;
    for (const auto& [operation_id, candidate] : runtime->operations) {
        if (candidate.spec.kind == VJ_WORKFLOW_OPERATION_MAP &&
            candidate.map_result_binding.size() == operation.spec.binding_length &&
            std::memcmp(candidate.map_result_binding.data(), operation.spec.binding,
                        operation.spec.binding_length) == 0) {
            if (source_map_id != VJ_WORKFLOW_INVALID_ID) return false;
            source_map_id = operation_id;
        }
    }
    if (source_map_id == VJ_WORKFLOW_INVALID_ID) return false;
    std::vector<MapResultValue> values;
    {
        std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
        const auto source = runtime->map_results.find(source_map_id);
        if (source == runtime->map_results.end()) return false;
        values.reserve(source->second.size());
        for (const MapResultValue& value : source->second) {
            VjWorkflowArgumentSpec copied = value.value;
            if (copied.kind == VJ_WORKFLOW_ARGUMENT_STRING) {
                copied.string_value = value.string_value.c_str();
                copied.string_length = value.string_value.size();
            }
            if (copied.kind == VJ_WORKFLOW_ARGUMENT_JSON) {
                copied.string_value = value.string_value.c_str();
                copied.string_length = value.string_value.size();
            }
            MapResultValue stored{};
            if (!copy_map_result(runtime->workflow, copied, &stored)) return false;
            values.push_back(std::move(stored));
        }
    }
    if (values.empty()) return false;
    const VjWorkflowReduceSpec spec{operation.reduce_reducer_binding.c_str(),
                                    operation.reduce_reducer_binding.size(),
                                    operation.reduce_result_binding.c_str(),
                                    operation.reduce_result_binding.size()};
    MapResultValue stored = std::move(values.front());
    for (size_t index = 1; index < values.size(); ++index) {
        VjWorkflowArgumentSpec arguments[2] = {stored.value, values[index].value};
        if (arguments[0].kind == VJ_WORKFLOW_ARGUMENT_STRING) {
            arguments[0].string_value = stored.string_value.c_str();
            arguments[0].string_length = stored.string_value.size();
        }
        if (arguments[1].kind == VJ_WORKFLOW_ARGUMENT_STRING) {
            arguments[1].string_value = values[index].string_value.c_str();
            arguments[1].string_length = values[index].string_value.size();
        }
        if (arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON) {
            arguments[0].string_value = stored.string_value.c_str();
            arguments[0].string_length = stored.string_value.size();
        }
        if (arguments[1].kind == VJ_WORKFLOW_ARGUMENT_JSON) {
            arguments[1].string_value = values[index].string_value.c_str();
            arguments[1].string_length = values[index].string_value.size();
        }
        VjWorkflowArgumentSpec result{};
        if (!runtime->callbacks.execute_reducer(runtime->callbacks.context, &operation.spec, &spec,
                                                arguments, 2, &result)) {
            return false;
        }
        MapResultValue reduced;
        const std::string* declared_type = stored.type_name.empty() ? nullptr : &stored.type_name;
        if (!copy_map_result(runtime->workflow, result, &reduced, declared_type)) return false;
        stored = std::move(reduced);
    }
    std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
    MapResultValue operation_result;
    if (!copy_stored_map_result(stored, &operation_result)) return false;
    runtime->reduce_results[operation.spec.id] = std::move(stored);
    snapshot_value_rebind(&runtime->reduce_results[operation.spec.id]);
    runtime->operation_results[operation.spec.id] = std::move(operation_result);
    snapshot_value_rebind(&runtime->operation_results[operation.spec.id]);
    return true;
}

bool execute_block_immediate(VjWorkflowRuntime* runtime, VjWorkflowBlockId block_id,
                             const VjWorkflowExecutionContext& execution_context,
                             MapResultValue* out_result);

bool execute_operation_immediate(VjWorkflowRuntime* runtime, const Operation& operation,
                                 const VjWorkflowExecutionContext& execution_context) {
    switch (operation.spec.kind) {
        case VJ_WORKFLOW_OPERATION_TASK: {
            if (operation.has_activity_spec && operation.activity_result_type != "void" &&
                runtime->callbacks.execute_task_with_result != nullptr) {
                VjWorkflowArgumentSpec result{};
                if (!runtime->callbacks.execute_task_with_result(
                        runtime->callbacks.context, &operation.spec, &execution_context, &result)) {
                    return false;
                }
                MapResultValue stored;
                if (!copy_map_result(runtime->workflow, result, &stored,
                                     &operation.activity_result_type)) {
                    return false;
                }
                {
                    std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
                    runtime->operation_results[operation.spec.id] = std::move(stored);
                    snapshot_value_rebind(&runtime->operation_results[operation.spec.id]);
                }
                return register_task_compensation(runtime, operation, execution_context);
            }
            return runtime->callbacks.execute_task != nullptr &&
                   runtime->callbacks.execute_task(runtime->callbacks.context, &operation.spec,
                                                   &execution_context) &&
                   register_task_compensation(runtime, operation, execution_context);
        }
        case VJ_WORKFLOW_OPERATION_EVALUATE:
            return execute_evaluate_immediate(runtime, operation, execution_context);
        case VJ_WORKFLOW_OPERATION_IF: {
            if (runtime->callbacks.evaluate_condition == nullptr) {
                return false;
            }
            bool result = false;
            if (!runtime->callbacks.evaluate_condition(runtime->callbacks.context, &operation.spec,
                                                       &execution_context, &result)) {
                return false;
            }
            const VjWorkflowChildBlock* selected = child_for_role(
                operation, result ? VJ_WORKFLOW_CHILD_THEN : VJ_WORKFLOW_CHILD_ELSE);
            return selected != nullptr &&
                   execute_block_immediate(runtime, selected->block_id, execution_context);
        }
        case VJ_WORKFLOW_OPERATION_CHOOSE: {
            const VjWorkflowChoiceArm* selected = select_choice_arm(runtime, operation, execution_context);
            return selected != nullptr &&
                   execute_block_immediate(runtime, selected->block_id, execution_context) &&
                   capture_choice_result(runtime, operation, *selected);
        }
        case VJ_WORKFLOW_OPERATION_RETRY: {
            const VjWorkflowChildBlock* body = child_for_role(operation, VJ_WORKFLOW_CHILD_BODY);
            if (body == nullptr || operation.spec.numeric_value == 0 ||
                block_requires_child_suspension(runtime, body->block_id)) return false;
            for (uint64_t attempt = 1; attempt <= operation.spec.numeric_value; ++attempt) {
                if (execute_block_immediate(runtime, body->block_id, execution_context)) return true;
                if (attempt == operation.spec.numeric_value ||
                    !retry_predicate_allows(runtime, operation, execution_context) ||
                    (runtime->callbacks.schedule_retry != nullptr &&
                     !runtime->callbacks.schedule_retry(runtime->callbacks.context, &operation.spec,
                                                        &execution_context, attempt))) {
                    return false;
                }
            }
            return false;
        }
        case VJ_WORKFLOW_OPERATION_PARALLEL:
            return execute_parallel_immediate(runtime, operation, execution_context);
        case VJ_WORKFLOW_OPERATION_JOIN:
            return operation.spec.numeric_value == VJ_WORKFLOW_JOIN_MODE_ANY
                ? execute_join_any_immediate(runtime, operation, execution_context)
                : execute_parallel_immediate(runtime, operation, execution_context);
        case VJ_WORKFLOW_OPERATION_RACE:
            return execute_race_immediate(runtime, operation, execution_context);
        case VJ_WORKFLOW_OPERATION_FOR_EACH:
            return execute_for_each_immediate(runtime, operation);
        case VJ_WORKFLOW_OPERATION_MAP:
            return execute_map_immediate(runtime, operation);
        case VJ_WORKFLOW_OPERATION_REDUCE:
            return execute_reduce_immediate(runtime, operation);
        case VJ_WORKFLOW_OPERATION_OUTPUT:
            return runtime->callbacks.emit_output != nullptr &&
                   runtime->callbacks.emit_output(runtime->callbacks.context, &operation.spec,
                                                   &execution_context);
        case VJ_WORKFLOW_OPERATION_PUBLISH:
            return runtime->callbacks.emit_publish != nullptr &&
                   runtime->callbacks.emit_publish(runtime->callbacks.context, &operation.spec,
                                                   &execution_context);
        case VJ_WORKFLOW_OPERATION_ARTIFACT:
            return runtime->callbacks.emit_artifact != nullptr &&
                   runtime->callbacks.emit_artifact(runtime->callbacks.context, &operation.spec,
                                                   &execution_context);
        case VJ_WORKFLOW_OPERATION_TRY: {
            const VjWorkflowChildBlock* body = child_for_role(operation, VJ_WORKFLOW_CHILD_BODY);
            const VjWorkflowChildBlock* finally_block =
                child_for_role(operation, VJ_WORKFLOW_CHILD_FINALLY);
            if (body == nullptr) {
                return false;
            }
            bool handled = execute_block_immediate(runtime, body->block_id, execution_context);
            if (!handled) {
                const VjWorkflowChildBlock* catch_block = select_try_catch(
                    runtime, operation, execution_context);
                if (catch_block != nullptr) {
                    handled = execute_block_immediate(runtime, catch_block->block_id, execution_context);
                }
            }
            if (finally_block != nullptr &&
                !execute_block_immediate(runtime, finally_block->block_id, execution_context)) {
                return false;
            }
            return handled;
        }
        case VJ_WORKFLOW_OPERATION_ONCE: {
            const VjWorkflowChildBlock* body = child_for_role(operation, VJ_WORKFLOW_CHILD_BODY);
            if (body == nullptr || block_requires_child_suspension(runtime, body->block_id) ||
                runtime->callbacks.claim_idempotency == nullptr) {
                return false;
            }
            const VjWorkflowRuntimeIdempotencyClaimResult claim =
                runtime->callbacks.claim_idempotency(runtime->callbacks.context, &operation.spec,
                                                      &execution_context);
            if (claim == VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_DUPLICATE) {
                // A durable claim without a committed result is an in-flight
                // external effect. Never execute the body again implicitly;
                // the host must provide an explicit recovery/result policy.
                if (runtime->callbacks.load_idempotency_result == nullptr) return false;
                VjWorkflowRuntimeIdempotencyResultOutcome outcome{};
                VjWorkflowArgumentSpec replayed_result{};
                if (!runtime->callbacks.load_idempotency_result(
                        runtime->callbacks.context, &operation.spec, &execution_context, &outcome,
                        &replayed_result)) {
                    return false;
                }
                if (outcome != VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_RESULT_SUCCEEDED) return false;
                if (replayed_result.kind != VJ_WORKFLOW_ARGUMENT_NULL) {
                    MapResultValue stored;
                    if (!copy_map_result(runtime->workflow, replayed_result, &stored)) return false;
                    std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
                    runtime->operation_results[operation.spec.id] = std::move(stored);
                }
                return true;
            }
            if (claim != VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_CLAIMED) return false;
            MapResultValue body_result;
            const bool succeeded = execute_block_immediate(
                runtime, body->block_id, execution_context, &body_result);
            if (runtime->callbacks.record_idempotency_result != nullptr &&
                !runtime->callbacks.record_idempotency_result(
                    runtime->callbacks.context, &operation.spec, &execution_context,
                    succeeded ? VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_RESULT_SUCCEEDED
                              : VJ_WORKFLOW_RUNTIME_IDEMPOTENCY_RESULT_FAILED,
                    body_result.value.kind == VJ_WORKFLOW_ARGUMENT_NULL ? nullptr : &body_result.value)) {
                return false;
            }
            if (succeeded && body_result.value.kind != VJ_WORKFLOW_ARGUMENT_NULL) {
                std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
                runtime->operation_results[operation.spec.id] = std::move(body_result);
            }
            return succeeded;
        }
        default:
            return false;
    }
}

bool execute_block_immediate(VjWorkflowRuntime* runtime, VjWorkflowBlockId block_id,
                             const VjWorkflowExecutionContext& execution_context,
                             MapResultValue* out_result) {
    const auto block_it = runtime->blocks.find(block_id);
    if (block_it == runtime->blocks.end()) {
        return false;
    }
    if (out_result != nullptr) {
        *out_result = MapResultValue{};
        out_result->value.kind = VJ_WORKFLOW_ARGUMENT_NULL;
    }
    for (const VjWorkflowOperationId operation_id : block_it->second.operations) {
        const auto operation_it = runtime->operations.find(operation_id);
        if (operation_it == runtime->operations.end() ||
            !execute_operation_immediate(runtime, operation_it->second, execution_context)) {
            return false;
        }
        if (out_result != nullptr) {
            std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
            const auto result_it = runtime->operation_results.find(operation_id);
            if (result_it != runtime->operation_results.end() &&
                !copy_stored_map_result(result_it->second, out_result)) {
                return false;
            }
        }
    }
    return true;
}

bool execute_block_immediate(VjWorkflowRuntime* runtime, VjWorkflowBlockId block_id,
                             const VjWorkflowExecutionContext& execution_context) {
    return execute_block_immediate(runtime, block_id, execution_context, nullptr);
}

void fail_workflow(VjWorkflowRuntime* runtime);
void cancel_execution(VjWorkflowRuntime* runtime);
bool advance_frames(VjWorkflowRuntime* runtime);

void fail_workflow(VjWorkflowRuntime* runtime) {
    if (runtime->running_compensations) {
        runtime->status.store(VJ_WORKFLOW_RUNTIME_FAILED);
        return;
    }
    runtime->running_compensations = true;
    for (auto it = runtime->compensations.rbegin(); it != runtime->compensations.rend(); ++it) {
        if (execute_block_immediate(runtime, it->block_id, it->execution_context) &&
            it->operation_id != VJ_WORKFLOW_INVALID_ID) {
            emit_audit_transition(runtime, VJ_WORKFLOW_RUNTIME_TRANSITION_COMPENSATION_EXECUTED,
                                  it->operation_id);
        }
    }
    runtime->compensations.clear();
    runtime->running_compensations = false;
    runtime->status.store(VJ_WORKFLOW_RUNTIME_FAILED);
}

void cancel_pending_suspension(VjWorkflowRuntime* runtime) {
    for (const PendingSuspension& pending : runtime->pending_suspensions) {
        const auto operation_it = runtime->operations.find(pending.suspension.operation_id);
        const VjWorkflowOperationKind operation_kind = operation_it == runtime->operations.end()
            ? VJ_WORKFLOW_OPERATION_INVALID : operation_it->second.spec.kind;
        if (operation_kind == VJ_WORKFLOW_OPERATION_DELAY ||
            operation_kind == VJ_WORKFLOW_OPERATION_TIMER) {
            if (runtime->callbacks.cancel_timer != nullptr) {
                runtime->callbacks.cancel_timer(runtime->callbacks.context,
                                                pending.suspension.operation_id);
            }
        } else if (pending.suspension.kind == VJ_WORKFLOW_SUSPENSION_WAIT &&
                   runtime->callbacks.cancel_wait != nullptr) {
            runtime->callbacks.cancel_wait(runtime->callbacks.context, pending.suspension.operation_id);
        } else if (pending.suspension.kind == VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT &&
                   runtime->callbacks.cancel_event != nullptr) {
            runtime->callbacks.cancel_event(runtime->callbacks.context, pending.suspension.operation_id);
        }
    }
    runtime->pending_suspensions.clear();
}

void cancel_active_timeouts(VjWorkflowRuntime* runtime) {
    if (runtime->callbacks.cancel_timeout != nullptr) {
        for (size_t index = runtime->timeout_scopes.size(); index > 0; --index) {
            runtime->callbacks.cancel_timeout(runtime->callbacks.context,
                                              runtime->timeout_scopes[index - 1].operation_id);
        }
    }
    runtime->timeout_scopes.clear();
}

void cancel_execution(VjWorkflowRuntime* runtime) {
    cancel_pending_suspension(runtime);
    cancel_active_timeouts(runtime);
    runtime->parallel_scopes.clear();
    runtime->for_each_scopes.clear();
    runtime->try_scopes.clear();
    runtime->retry_scopes.clear();
    runtime->compensations.clear();
    runtime->frames.clear();
    runtime->status.store(VJ_WORKFLOW_RUNTIME_CANCELLED);
}

bool child_has_pending(const VjWorkflowRuntime* runtime, SuspensionOwner owner,
                       VjWorkflowOperationId scope_operation_id, size_t child_index) {
    return std::any_of(runtime->pending_suspensions.begin(), runtime->pending_suspensions.end(),
                       [owner, scope_operation_id, child_index](const PendingSuspension& pending) {
                           return pending.owner == owner &&
                                  pending.parallel_operation_id == scope_operation_id &&
                                  pending.child_index == child_index;
                       });
}

ParallelChild* retry_owner_child(VjWorkflowRuntime* runtime, const RetryScope& scope) {
    if (runtime == nullptr) return nullptr;
    if (scope.owner == SuspensionOwner::PARALLEL) {
        const auto it = std::find_if(
            runtime->parallel_scopes.begin(), runtime->parallel_scopes.end(),
            [&scope](const ParallelScope& candidate) {
                return candidate.operation_id == scope.owner_operation_id;
            });
        if (it == runtime->parallel_scopes.end() ||
            scope.owner_child_index >= it->children.size()) return nullptr;
        return &it->children[scope.owner_child_index];
    }
    if (scope.owner == SuspensionOwner::FOR_EACH) {
        const auto it = std::find_if(
            runtime->for_each_scopes.begin(), runtime->for_each_scopes.end(),
            [&scope](const ForEachScope& candidate) {
                return candidate.operation_id == scope.owner_operation_id;
            });
        if (it == runtime->for_each_scopes.end() ||
            scope.owner_child_index >= it->children.size()) return nullptr;
        return &it->children[scope.owner_child_index];
    }
    if (scope.owner == SuspensionOwner::RETRY) {
        const auto it = std::find_if(
            runtime->retry_scopes.begin(), runtime->retry_scopes.end(),
            [&scope](const RetryScope& candidate) {
                return candidate.operation_id == scope.owner_operation_id;
            });
        if (it == runtime->retry_scopes.end() || it->children.size() != 1) return nullptr;
        return &it->children.front();
    }
    return nullptr;
}

const ParallelChild* retry_owner_child(const VjWorkflowRuntime* runtime, const RetryScope& scope) {
    if (runtime == nullptr) return nullptr;
    if (scope.owner == SuspensionOwner::PARALLEL) {
        const auto it = std::find_if(
            runtime->parallel_scopes.begin(), runtime->parallel_scopes.end(),
            [&scope](const ParallelScope& candidate) {
                return candidate.operation_id == scope.owner_operation_id;
            });
        if (it == runtime->parallel_scopes.end() ||
            scope.owner_child_index >= it->children.size()) return nullptr;
        return &it->children[scope.owner_child_index];
    }
    if (scope.owner == SuspensionOwner::FOR_EACH) {
        const auto it = std::find_if(
            runtime->for_each_scopes.begin(), runtime->for_each_scopes.end(),
            [&scope](const ForEachScope& candidate) {
                return candidate.operation_id == scope.owner_operation_id;
            });
        if (it == runtime->for_each_scopes.end() ||
            scope.owner_child_index >= it->children.size()) return nullptr;
        return &it->children[scope.owner_child_index];
    }
    if (scope.owner == SuspensionOwner::RETRY) {
        const auto it = std::find_if(
            runtime->retry_scopes.begin(), runtime->retry_scopes.end(),
            [&scope](const RetryScope& candidate) {
                return candidate.operation_id == scope.owner_operation_id;
            });
        if (it == runtime->retry_scopes.end() || it->children.size() != 1) return nullptr;
        return &it->children.front();
    }
    return nullptr;
}

Frame* retry_parent_frame(VjWorkflowRuntime* runtime, const RetryScope& scope) {
    if (scope.owner == SuspensionOwner::ROOT) {
        return scope.parent_frame_depth < runtime->frames.size()
            ? &runtime->frames[scope.parent_frame_depth] : nullptr;
    }
    ParallelChild* parent = retry_owner_child(runtime, scope);
    return parent != nullptr && scope.parent_frame_depth < parent->frames.size()
        ? &parent->frames[scope.parent_frame_depth] : nullptr;
}

const Frame* retry_parent_frame(const VjWorkflowRuntime* runtime, const RetryScope& scope) {
    if (scope.owner == SuspensionOwner::ROOT) {
        return scope.parent_frame_depth < runtime->frames.size()
            ? &runtime->frames[scope.parent_frame_depth] : nullptr;
    }
    const ParallelChild* parent = retry_owner_child(runtime, scope);
    return parent != nullptr && scope.parent_frame_depth < parent->frames.size()
        ? &parent->frames[scope.parent_frame_depth] : nullptr;
}

bool workflow_binding_is(const VjWorkflowOperationSpec& operation,
                         const char* binding, size_t binding_length) {
    return operation.binding != nullptr && operation.binding_length == binding_length &&
           std::memcmp(operation.binding, binding, binding_length) == 0;
}

bool cancel_parent_parallel_scope(VjWorkflowRuntime* runtime,
                                  SuspensionOwner owner,
                                  VjWorkflowOperationId scope_operation_id) {
    if (runtime == nullptr || owner != SuspensionOwner::PARALLEL ||
        scope_operation_id == VJ_WORKFLOW_INVALID_ID || runtime->parallel_scopes.empty() ||
        runtime->parallel_scopes.back().operation_id != scope_operation_id) {
        return false;
    }

    ParallelScope& scope = runtime->parallel_scopes.back();
    for (size_t child_index = 0; child_index < scope.children.size(); ++child_index) {
        if (scope.terminal) {
            scope.children[child_index].state = child_index == scope.terminal_child_index
                ? (scope.terminal_success ? 1 : 2) : 3;
            scope.cancellation_requested[child_index] = child_index == scope.terminal_child_index ? 0 : 1;
        } else {
            scope.children[child_index].state = 3;
            scope.cancellation_requested[child_index] = 1;
        }
        for (auto pending_it = runtime->pending_suspensions.begin();
             pending_it != runtime->pending_suspensions.end();) {
            if (pending_it->owner != SuspensionOwner::PARALLEL ||
                pending_it->parallel_operation_id != scope_operation_id ||
                pending_it->child_index != child_index) {
                ++pending_it;
                continue;
            }
            const PendingSuspension pending = *pending_it;
            const auto operation_it = runtime->operations.find(pending.suspension.operation_id);
            const VjWorkflowOperationKind operation_kind = operation_it == runtime->operations.end()
                ? VJ_WORKFLOW_OPERATION_INVALID : operation_it->second.spec.kind;
            if ((operation_kind == VJ_WORKFLOW_OPERATION_DELAY ||
                 operation_kind == VJ_WORKFLOW_OPERATION_TIMER) &&
                runtime->callbacks.cancel_timer != nullptr) {
                runtime->callbacks.cancel_timer(runtime->callbacks.context,
                                                 pending.suspension.operation_id);
            } else if (pending.suspension.kind == VJ_WORKFLOW_SUSPENSION_WAIT &&
                runtime->callbacks.cancel_wait != nullptr) {
                runtime->callbacks.cancel_wait(runtime->callbacks.context,
                                                pending.suspension.operation_id);
            } else if (pending.suspension.kind == VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT &&
                       runtime->callbacks.cancel_event != nullptr) {
                runtime->callbacks.cancel_event(runtime->callbacks.context,
                                                pending.suspension.operation_id);
            }
            pending_it = runtime->pending_suspensions.erase(pending_it);
        }
        for (size_t timeout_index = runtime->timeout_scopes.size(); timeout_index > 0;
             --timeout_index) {
            const TimeoutScope& timeout = runtime->timeout_scopes[timeout_index - 1];
            if (timeout.owner != SuspensionOwner::PARALLEL ||
                timeout.owner_operation_id != scope_operation_id ||
                timeout.child_index != child_index) {
                continue;
            }
            if (runtime->callbacks.cancel_timeout != nullptr) {
                runtime->callbacks.cancel_timeout(runtime->callbacks.context,
                                                  timeout.operation_id);
            }
            runtime->timeout_scopes.erase(runtime->timeout_scopes.begin() +
                                          static_cast<ptrdiff_t>(timeout_index - 1));
        }
        scope.children[child_index].frames.clear();
    }

    runtime->try_scopes.erase(
        std::remove_if(runtime->try_scopes.begin(), runtime->try_scopes.end(),
                       [scope_operation_id](const TryScope& try_scope) {
                           return try_scope.owner == SuspensionOwner::PARALLEL &&
                                  try_scope.owner_operation_id == scope_operation_id;
                       }),
        runtime->try_scopes.end());
    runtime->retry_scopes.erase(
        std::remove_if(runtime->retry_scopes.begin(), runtime->retry_scopes.end(),
                       [scope_operation_id](const RetryScope& retry_scope) {
                           return retry_scope.owner == SuspensionOwner::PARALLEL &&
                                  retry_scope.owner_operation_id == scope_operation_id;
                       }),
        runtime->retry_scopes.end());
    runtime->parent_scope_cancelled_operation = scope_operation_id;
    return true;
}

template <typename RouteTryFailure>
bool advance_child_operation(VjWorkflowRuntime* runtime, ParallelChild& child, Frame& frame,
                             const Operation& operation, SuspensionOwner owner,
                             VjWorkflowOperationId scope_operation_id, size_t child_index,
                             RouteTryFailure& route_try_failure) {
    if (operation.spec.kind == VJ_WORKFLOW_OPERATION_CANCEL) {
        if (runtime == nullptr || runtime->callbacks.request_cancel == nullptr ||
            !runtime->callbacks.request_cancel(runtime->callbacks.context, &operation.spec,
                                               &frame.execution_context)) {
            return false;
        }
        if (workflow_binding_is(operation.spec, "parent", 6)) {
            return cancel_parent_parallel_scope(runtime, owner, scope_operation_id);
        }
        if (!workflow_binding_is(operation.spec, "workflow", 8)) return false;
        cancel_execution(runtime);
        return true;
    }
    if (operation.spec.kind == VJ_WORKFLOW_OPERATION_TASK) {
        if (operation.has_activity_spec && operation.activity_result_type != "void") {
            if (runtime->callbacks.execute_task_with_result == nullptr) {
                return route_try_failure(&operation);
            }
            VjWorkflowArgumentSpec result{};
            MapResultValue stored;
            if (!runtime->callbacks.execute_task_with_result(
                    runtime->callbacks.context, &operation.spec,
                    &frame.execution_context, &result) ||
                !copy_map_result(runtime->workflow, result, &stored,
                                 &operation.activity_result_type)) {
                return route_try_failure(&operation);
            }
            {
                std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
                runtime->operation_results[operation.spec.id] = std::move(stored);
                snapshot_value_rebind(&runtime->operation_results[operation.spec.id]);
            }
        } else if (runtime->callbacks.execute_task == nullptr ||
                   !runtime->callbacks.execute_task(runtime->callbacks.context, &operation.spec,
                                                     &frame.execution_context)) {
            return route_try_failure(&operation);
        }
        if (!register_task_compensation(runtime, operation, frame.execution_context)) return false;
        ++frame.next_operation_index;
        return true;
    }
    if (operation.spec.kind == VJ_WORKFLOW_OPERATION_IF) {
        if (runtime->callbacks.evaluate_condition == nullptr) return false;
        bool result = false;
        if (!runtime->callbacks.evaluate_condition(runtime->callbacks.context, &operation.spec,
                                                   &frame.execution_context, &result)) return false;
        const VjWorkflowChildBlock* selected = child_for_role(
            operation, result ? VJ_WORKFLOW_CHILD_THEN : VJ_WORKFLOW_CHILD_ELSE);
        if (selected == nullptr) return false;
        const VjWorkflowExecutionContext child_context = frame.execution_context;
        ++frame.next_operation_index;
        child.frames.push_back(Frame{selected->block_id, 0, child_context});
        return true;
    }
    if (operation.spec.kind == VJ_WORKFLOW_OPERATION_CHOOSE) {
        const VjWorkflowChoiceArm* selected = select_choice_arm(runtime, operation, frame.execution_context);
        if (selected == nullptr) return false;
        const VjWorkflowExecutionContext child_context = frame.execution_context;
        ++frame.next_operation_index;
        child.frames.push_back(Frame{selected->block_id, 0, child_context});
        return true;
    }
    if (operation.spec.kind == VJ_WORKFLOW_OPERATION_TRY) {
        const VjWorkflowChildBlock* body = child_for_role(operation, VJ_WORKFLOW_CHILD_BODY);
        const VjWorkflowChildBlock* catch_block = child_for_role(operation, VJ_WORKFLOW_CHILD_CATCH);
        const VjWorkflowChildBlock* finally_block = child_for_role(operation, VJ_WORKFLOW_CHILD_FINALLY);
        if (body == nullptr) return false;
        const size_t parent_frame_depth = child.frames.size() - 1;
        const VjWorkflowExecutionContext context = frame.execution_context;
        ++frame.next_operation_index;
        runtime->try_scopes.push_back(TryScope{owner, scope_operation_id, child_index,
            parent_frame_depth, parent_frame_depth + 1,
            catch_block == nullptr ? VJ_WORKFLOW_INVALID_ID : catch_block->block_id,
            finally_block == nullptr ? VJ_WORKFLOW_INVALID_ID : finally_block->block_id,
            TryPhase::BODY, false});
        child.frames.push_back(Frame{body->block_id, 0, context});
        return true;
    }
    if (operation.spec.kind == VJ_WORKFLOW_OPERATION_TIMEOUT) {
        const VjWorkflowChildBlock* body = child_for_role(operation, VJ_WORKFLOW_CHILD_BODY);
        const VjWorkflowChildBlock* timeout = child_for_role(operation, VJ_WORKFLOW_CHILD_TIMEOUT);
        if (body == nullptr || timeout == nullptr || runtime->callbacks.register_timeout == nullptr ||
            runtime->callbacks.cancel_timeout == nullptr ||
            !runtime->callbacks.register_timeout(runtime->callbacks.context, &operation.spec,
                                                 &frame.execution_context)) return false;
        const size_t parent_frame_depth = child.frames.size() - 1;
        const VjWorkflowExecutionContext body_context = frame.execution_context;
        ++frame.next_operation_index;
        runtime->timeout_scopes.push_back(TimeoutScope{
            owner, scope_operation_id, child_index, operation.spec.id, parent_frame_depth,
            parent_frame_depth + 1, timeout->block_id});
        child.frames.push_back(Frame{body->block_id, 0, body_context});
        return true;
    }
    if (operation.spec.kind == VJ_WORKFLOW_OPERATION_RETRY) {
        const VjWorkflowChildBlock* body = child_for_role(operation, VJ_WORKFLOW_CHILD_BODY);
        if (body == nullptr || operation.spec.numeric_value == 0) return false;
        if (!block_requires_child_suspension(runtime, body->block_id)) {
            bool succeeded = false;
            for (uint64_t attempt = 1; attempt <= operation.spec.numeric_value; ++attempt) {
                if (execute_block_immediate(runtime, body->block_id, frame.execution_context)) {
                    succeeded = true;
                    break;
                }
                if (attempt == operation.spec.numeric_value ||
                    !retry_predicate_allows(runtime, operation, frame.execution_context) ||
                    (runtime->callbacks.schedule_retry != nullptr &&
                     !runtime->callbacks.schedule_retry(runtime->callbacks.context, &operation.spec,
                                                        &frame.execution_context, attempt))) {
                    return false;
                }
            }
            if (!succeeded) return false;
            ++frame.next_operation_index;
            return true;
        }
        if (!block_supports_parallel_suspension(runtime, body->block_id)) return false;
        runtime->retry_scopes.push_back(RetryScope{
            owner, scope_operation_id, child_index, runtime->parallel_scopes.size(),
            runtime->for_each_scopes.size(), operation.spec.id, body->block_id,
            child.frames.size() - 1, 1, operation.spec.numeric_value,
            {ParallelChild{{Frame{body->block_id, 0, frame.execution_context}}}}});
        return true;
    }
    if (operation.spec.kind == VJ_WORKFLOW_OPERATION_PARALLEL ||
        operation.spec.kind == VJ_WORKFLOW_OPERATION_JOIN) {
        if (operation.children.empty()) return false;
        for (const VjWorkflowChildBlock& child_block : operation.children) {
            if (!block_supports_parallel_suspension(runtime, child_block.block_id)) return false;
        }
        ParallelScope nested_scope{operation.spec.id, {}};
        nested_scope.join_mode = operation.spec.kind == VJ_WORKFLOW_OPERATION_JOIN
            ? static_cast<VjWorkflowJoinMode>(operation.spec.numeric_value)
            : VJ_WORKFLOW_JOIN_MODE_NONE;
        nested_scope.children.reserve(operation.children.size());
        for (const VjWorkflowChildBlock& child_block : operation.children) {
            nested_scope.children.push_back(
                ParallelChild{{Frame{child_block.block_id, 0, frame.execution_context}}});
        }
        nested_scope.cancellation_requested.resize(nested_scope.children.size());
        nested_scope.late_terminal.resize(nested_scope.children.size());
        ++frame.next_operation_index;
        runtime->parallel_scopes.push_back(std::move(nested_scope));
        return true;
    }
    if (operation.spec.kind == VJ_WORKFLOW_OPERATION_FOR_EACH) {
        const VjWorkflowChildBlock* body = child_for_role(operation, VJ_WORKFLOW_CHILD_BODY);
        if (body == nullptr || !block_supports_parallel_suspension(runtime, body->block_id) ||
            runtime->callbacks.enumerate_for_each == nullptr) return false;
        uint64_t item_count = 0;
        if (!runtime->callbacks.enumerate_for_each(runtime->callbacks.context, &operation.spec,
                                                   &item_count)) return false;
        ForEachScope nested_scope{operation.spec.id, body->block_id, item_count, 0, {}};
        const uint64_t slot_count = std::min(operation.spec.numeric_value, item_count);
        if (slot_count == 0) return false;
        nested_scope.children.resize(static_cast<size_t>(slot_count));
        ++frame.next_operation_index;
        runtime->for_each_scopes.push_back(std::move(nested_scope));
        return true;
    }
    if (operation.spec.kind != VJ_WORKFLOW_OPERATION_WAIT &&
        operation.spec.kind != VJ_WORKFLOW_OPERATION_AWAIT_EVENT &&
        operation.spec.kind != VJ_WORKFLOW_OPERATION_DELAY &&
        operation.spec.kind != VJ_WORKFLOW_OPERATION_TIMER) return false;
    const bool is_timer = operation.spec.kind == VJ_WORKFLOW_OPERATION_DELAY ||
                          operation.spec.kind == VJ_WORKFLOW_OPERATION_TIMER;
    const bool is_event = operation.spec.kind == VJ_WORKFLOW_OPERATION_AWAIT_EVENT;
    const uint64_t suspension_id = runtime->next_suspension_id++;
    if (is_timer) {
        if (runtime->callbacks.register_timer == nullptr ||
            !runtime->callbacks.register_timer(runtime->callbacks.context, &operation.spec,
                                               &frame.execution_context, suspension_id)) return false;
    } else if (is_event && runtime->callbacks.register_event_with_suspension != nullptr) {
        if (!runtime->callbacks.register_event_with_suspension(
                runtime->callbacks.context, &operation.spec, &frame.execution_context,
                suspension_id)) return false;
    } else {
        const VjWorkflowSuspensionRegistrar* registrar =
            operation.spec.kind == VJ_WORKFLOW_OPERATION_WAIT
                ? runtime->callbacks.register_wait : runtime->callbacks.register_event;
        if (registrar == nullptr ||
            !registrar(runtime->callbacks.context, &operation.spec, &frame.execution_context)) return false;
    }
    runtime->pending_suspensions.push_back(PendingSuspension{
        VjWorkflowPendingSuspension{
            operation.spec.kind == VJ_WORKFLOW_OPERATION_WAIT
                ? VJ_WORKFLOW_SUSPENSION_WAIT
                : operation.spec.kind == VJ_WORKFLOW_OPERATION_AWAIT_EVENT
                    ? VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT
                    : VJ_WORKFLOW_SUSPENSION_WAIT,
                operation.spec.id, suspension_id},
        owner, scope_operation_id, child_index});
    return true;
}

bool advance_child(VjWorkflowRuntime* runtime, std::vector<ParallelChild>* children,
                   SuspensionOwner owner, VjWorkflowOperationId scope_operation_id,
                   size_t child_index) {
    ParallelChild& child = (*children)[child_index];
    const auto matching_try = [&runtime, owner, scope_operation_id, child_index](size_t frame_depth) {
        return std::find_if(runtime->try_scopes.rbegin(), runtime->try_scopes.rend(),
                            [owner, scope_operation_id, child_index, frame_depth](const TryScope& scope) {
                                return scope.owner == owner &&
                                    scope.owner_operation_id == scope_operation_id &&
                                    scope.child_index == child_index &&
                                    frame_depth > scope.parent_frame_depth;
                            });
    };
    const auto route_try_failure = [&child, &runtime, &matching_try](const Operation* failed_operation) {
        const auto reverse_it = matching_try(child.frames.size() - 1);
        if (reverse_it == runtime->try_scopes.rend() || reverse_it->phase == TryPhase::FINALLY) return false;
        const size_t scope_index = static_cast<size_t>(runtime->try_scopes.rend() - reverse_it - 1);
        TryScope& scope = runtime->try_scopes[scope_index];
        const VjWorkflowExecutionContext context = child.frames[scope.parent_frame_depth].execution_context;
        child.frames.resize(scope.parent_frame_depth + 1);
        const auto operation_it = runtime->operations.find(scope.owner_operation_id);
        const VjWorkflowChildBlock* selected_catch = nullptr;
        if (operation_it != runtime->operations.end()) {
            selected_catch = select_try_catch(
                runtime, operation_it->second,
                context, failed_operation);
        }
        scope.catch_block_id = selected_catch == nullptr
            ? VJ_WORKFLOW_INVALID_ID : selected_catch->block_id;
        scope.propagate_failure = scope.phase == TryPhase::CATCH ||
            scope.catch_block_id == VJ_WORKFLOW_INVALID_ID;
        if (scope.phase == TryPhase::BODY && scope.catch_block_id != VJ_WORKFLOW_INVALID_ID) {
            scope.phase = TryPhase::CATCH;
            scope.active_frame_depth = child.frames.size();
            child.frames.push_back(Frame{scope.catch_block_id, 0, context});
            return true;
        }
        if (scope.finally_block_id != VJ_WORKFLOW_INVALID_ID) {
            scope.phase = TryPhase::FINALLY;
            scope.active_frame_depth = child.frames.size();
            child.frames.push_back(Frame{scope.finally_block_id, 0, context});
            return true;
        }
        runtime->try_scopes.erase(runtime->try_scopes.begin() + static_cast<ptrdiff_t>(scope_index));
        return false;
    };
    while (!child.frames.empty()) {
        Frame& frame = child.frames.back();
        const auto block_it = runtime->blocks.find(frame.block_id);
        if (block_it == runtime->blocks.end()) {
            return false;
        }
        if (frame.next_operation_index == block_it->second.operations.size()) {
            const size_t completed_frame_depth = child.frames.size() - 1;
            const auto reverse_try = matching_try(completed_frame_depth);
            if (reverse_try != runtime->try_scopes.rend() &&
                reverse_try->active_frame_depth == completed_frame_depth) {
                const size_t scope_index = static_cast<size_t>(runtime->try_scopes.rend() - reverse_try - 1);
                TryScope& scope = runtime->try_scopes[scope_index];
                const VjWorkflowExecutionContext context = frame.execution_context;
                child.frames.pop_back();
                if (scope.phase == TryPhase::FINALLY) {
                    const bool propagate_failure = scope.propagate_failure;
                    runtime->try_scopes.erase(runtime->try_scopes.begin() + static_cast<ptrdiff_t>(scope_index));
                    if (propagate_failure) return false;
                    continue;
                }
                if (scope.finally_block_id != VJ_WORKFLOW_INVALID_ID) {
                    scope.phase = TryPhase::FINALLY;
                    scope.active_frame_depth = child.frames.size();
                    child.frames.push_back(Frame{scope.finally_block_id, 0, context});
                    continue;
                }
                runtime->try_scopes.erase(runtime->try_scopes.begin() + static_cast<ptrdiff_t>(scope_index));
                continue;
            }
            child.frames.pop_back();
            for (size_t index = runtime->timeout_scopes.size(); index > 0; --index) {
                const TimeoutScope& scope = runtime->timeout_scopes[index - 1];
                if (scope.owner == owner && scope.owner_operation_id == scope_operation_id &&
                    scope.child_index == child_index && scope.body_frame_depth == completed_frame_depth) {
                    if (runtime->callbacks.cancel_timeout != nullptr) {
                        runtime->callbacks.cancel_timeout(runtime->callbacks.context, scope.operation_id);
                    }
                    runtime->timeout_scopes.erase(runtime->timeout_scopes.begin() +
                                                  static_cast<ptrdiff_t>(index - 1));
                    break;
                }
            }
            continue;
        }
        const VjWorkflowOperationId operation_id = block_it->second.operations[frame.next_operation_index];
        const auto operation_it = runtime->operations.find(operation_id);
        if (operation_it == runtime->operations.end()) {
            return false;
        }
        const Operation& operation = operation_it->second;
        if (!advance_child_operation(runtime, child, frame, operation, owner,
                                     scope_operation_id, child_index, route_try_failure)) {
            return false;
        }
        if (runtime->status.load() == VJ_WORKFLOW_RUNTIME_CANCELLED ||
            runtime->parent_scope_cancelled_operation == scope_operation_id) {
            return true;
        }
        if (operation.spec.kind == VJ_WORKFLOW_OPERATION_PARALLEL ||
            operation.spec.kind == VJ_WORKFLOW_OPERATION_JOIN ||
            operation.spec.kind == VJ_WORKFLOW_OPERATION_FOR_EACH ||
            operation.spec.kind == VJ_WORKFLOW_OPERATION_RETRY ||
            operation.spec.kind == VJ_WORKFLOW_OPERATION_WAIT ||
            operation.spec.kind == VJ_WORKFLOW_OPERATION_AWAIT_EVENT) {
            return true;
        }
        continue;
    }
    return true;
}

bool advance_parallel_scope(VjWorkflowRuntime* runtime) {
    const size_t scope_depth = runtime->parallel_scopes.size();
    const size_t for_each_depth = runtime->for_each_scopes.size();
    const size_t retry_depth = runtime->retry_scopes.size();
    const size_t scope_index = scope_depth - 1;
    for (size_t child_index = 0;
         child_index < runtime->parallel_scopes[scope_index].children.size(); ++child_index) {
        ParallelScope& scope = runtime->parallel_scopes[scope_index];
        if (scope.children[child_index].frames.empty() ||
            child_has_pending(runtime, SuspensionOwner::PARALLEL, scope.operation_id, child_index)) {
            continue;
        }
        const bool child_succeeded = advance_child(
            runtime, &scope.children, SuspensionOwner::PARALLEL,
            scope.operation_id, child_index);
        scope.children[child_index].state = !child_succeeded ? 2 :
            (scope.children[child_index].frames.empty() ? 1 : 0);
        if (scope.join_mode == VJ_WORKFLOW_JOIN_MODE_ANY &&
            (!child_succeeded || scope.children[child_index].frames.empty())) {
            scope.terminal = true;
            scope.terminal_success = child_succeeded;
            scope.terminal_child_index = child_index;
            const auto operation_it = runtime->operations.find(scope.operation_id);
            if (operation_it == runtime->operations.end() ||
                runtime->callbacks.request_join_child_cancel == nullptr) {
                return false;
            }
            const VjWorkflowExecutionContext cancellation_context{};
            for (size_t loser_index = 0; loser_index < scope.children.size(); ++loser_index) {
                if (loser_index == child_index) continue;
                scope.cancellation_requested[loser_index] = 1;
                if (!runtime->callbacks.request_join_child_cancel(
                        runtime->callbacks.context, &operation_it->second.spec,
                        static_cast<uint32_t>(loser_index), &cancellation_context)) {
                    return false;
                }
            }
            cancel_parent_parallel_scope(runtime, SuspensionOwner::PARALLEL,
                                         scope.operation_id);
            return child_succeeded;
        }
        if (!child_succeeded) {
            return false;
        }
    }
    if (!runtime->pending_suspensions.empty()) {
        runtime->status.store(VJ_WORKFLOW_RUNTIME_SUSPENDED);
        return true;
    }
    if (runtime->retry_scopes.size() > retry_depth) {
        return true;
    }
    // A parallel child may have started a nested foreach scope. The child
    // frame remains live while the nested collection owns its progress; let
    // advance_retry_scope() drive that collection before judging the parent
    // parallel scope complete.
    if (runtime->parallel_scopes.size() > scope_depth ||
        runtime->for_each_scopes.size() > for_each_depth) {
        return true;
    }
    ParallelScope& scope = runtime->parallel_scopes[scope_index];
    if (runtime->parent_scope_cancelled_operation == scope.operation_id) {
        runtime->parent_scope_cancelled_operation = VJ_WORKFLOW_INVALID_ID;
        runtime->parallel_scopes.pop_back();
        return true;
    }
    for (const ParallelChild& child : scope.children) {
        if (!child.frames.empty()) {
            return false;
        }
    }
    runtime->parallel_scopes.pop_back();
    return true;
}

bool start_for_each_child(ForEachScope* scope, size_t child_index) {
    if (scope->next_item_index >= scope->item_count) {
        return false;
    }
    scope->children[child_index].frames.push_back(
        Frame{scope->body_block_id, 0, VjWorkflowExecutionContext{scope->next_item_index, true}});
    ++scope->next_item_index;
    return true;
}

bool advance_for_each_scope(VjWorkflowRuntime* runtime) {
    const size_t scope_depth = runtime->for_each_scopes.size();
    const size_t parallel_depth = runtime->parallel_scopes.size();
    const size_t retry_depth = runtime->retry_scopes.size();
    const size_t scope_index = scope_depth - 1;
    for (size_t child_index = 0;
         child_index < runtime->for_each_scopes[scope_index].children.size(); ++child_index) {
        ForEachScope& scope = runtime->for_each_scopes[scope_index];
        while (!child_has_pending(runtime, SuspensionOwner::FOR_EACH, scope.operation_id, child_index)) {
            if (scope.children[child_index].frames.empty() &&
                !start_for_each_child(&scope, child_index)) {
                break;
            }
            if (!advance_child(runtime, &scope.children, SuspensionOwner::FOR_EACH,
                               scope.operation_id, child_index)) {
                return false;
            }
            if (runtime->for_each_scopes.size() > scope_depth ||
                runtime->parallel_scopes.size() > parallel_depth) {
                break;
            }
            if (!scope.children[child_index].frames.empty()) {
                break;
            }
        }
    }
    if (!runtime->pending_suspensions.empty()) {
        runtime->status.store(VJ_WORKFLOW_RUNTIME_SUSPENDED);
        return true;
    }
    if (runtime->retry_scopes.size() > retry_depth) {
        return true;
    }
    if (runtime->for_each_scopes.size() > scope_depth ||
        runtime->parallel_scopes.size() > parallel_depth) {
        return true;
    }
    ForEachScope& scope = runtime->for_each_scopes[scope_index];
    if (scope.next_item_index != scope.item_count) {
        return false;
    }
    for (const ParallelChild& child : scope.children) {
        if (!child.frames.empty()) {
            return false;
        }
    }
    runtime->for_each_scopes.pop_back();
    return true;
}

enum class RootOperationResult : std::uint8_t {
    FAILED,
    CONTINUE,
    COMPLETE,
};

bool retry_predicate_allows(VjWorkflowRuntime* runtime, const Operation& operation,
                            const VjWorkflowExecutionContext& execution_context) {
    if (operation.spec.binding_length == 0) return true;
    if (runtime == nullptr || runtime->callbacks.evaluate_condition == nullptr) return false;
    bool result = false;
    return runtime->callbacks.evaluate_condition(runtime->callbacks.context, &operation.spec,
                                                 &execution_context, &result) && result;
}

RootOperationResult advance_root_retry(VjWorkflowRuntime* runtime, const Operation& operation,
                                       Frame& frame) {
    const VjWorkflowChildBlock* body = child_for_role(operation, VJ_WORKFLOW_CHILD_BODY);
    if (body == nullptr || operation.spec.numeric_value == 0) return RootOperationResult::FAILED;
    if (runtime->callbacks.durable_retry) {
        if (block_requires_child_suspension(runtime, body->block_id)) {
            if (!block_supports_parallel_suspension(runtime, body->block_id)) {
                return RootOperationResult::FAILED;
            }
            RetryScope scope{SuspensionOwner::ROOT, VJ_WORKFLOW_INVALID_ID, 0,
                             runtime->parallel_scopes.size(), runtime->for_each_scopes.size(),
                             operation.spec.id, body->block_id, runtime->frames.size() - 1, 1,
                             operation.spec.numeric_value,
                             {ParallelChild{{Frame{body->block_id, 0, frame.execution_context}}}}};
            runtime->retry_scopes.push_back(std::move(scope));
            return RootOperationResult::CONTINUE;
        }
        if (execute_block_immediate(runtime, body->block_id, frame.execution_context)) {
            ++frame.next_operation_index;
            return RootOperationResult::CONTINUE;
        }
        if (operation.spec.numeric_value == 1 ||
            !retry_predicate_allows(runtime, operation, frame.execution_context) ||
            runtime->callbacks.schedule_retry == nullptr ||
            !runtime->callbacks.schedule_retry(runtime->callbacks.context, &operation.spec,
                                               &frame.execution_context, 1)) {
            return RootOperationResult::FAILED;
        }
        runtime->retry_scopes.push_back(RetryScope{
            SuspensionOwner::ROOT, VJ_WORKFLOW_INVALID_ID, 0,
            runtime->parallel_scopes.size(), runtime->for_each_scopes.size(),
            operation.spec.id, body->block_id, runtime->frames.size() - 1, 1,
            operation.spec.numeric_value, {}});
        runtime->status.store(VJ_WORKFLOW_RUNTIME_SUSPENDED);
        return RootOperationResult::COMPLETE;
    }
    bool succeeded = false;
    for (uint64_t attempt = 1; attempt <= operation.spec.numeric_value; ++attempt) {
        if (execute_block_immediate(runtime, body->block_id, frame.execution_context)) {
            succeeded = true;
            break;
        }
        if (attempt == operation.spec.numeric_value ||
            !retry_predicate_allows(runtime, operation, frame.execution_context) ||
            (runtime->callbacks.schedule_retry != nullptr &&
             !runtime->callbacks.schedule_retry(runtime->callbacks.context, &operation.spec,
                                                &frame.execution_context, attempt))) {
            return RootOperationResult::FAILED;
        }
    }
    if (!succeeded) return RootOperationResult::FAILED;
    ++frame.next_operation_index;
    return RootOperationResult::CONTINUE;
}

RootOperationResult advance_root_collection(VjWorkflowRuntime* runtime, const Operation& operation,
                                            Frame& frame) {
    if (operation.spec.kind == VJ_WORKFLOW_OPERATION_RACE) {
        if (!execute_operation_immediate(runtime, operation, frame.execution_context)) {
            return RootOperationResult::FAILED;
        }
        ++frame.next_operation_index;
        return RootOperationResult::CONTINUE;
    }
    if (operation.spec.kind == VJ_WORKFLOW_OPERATION_PARALLEL ||
        operation.spec.kind == VJ_WORKFLOW_OPERATION_JOIN) {
        bool requires_suspension = false;
        for (const VjWorkflowChildBlock& child : operation.children) {
            if (block_requires_child_suspension(runtime, child.block_id)) requires_suspension = true;
        }
        if (!requires_suspension) {
            if (!execute_operation_immediate(runtime, operation, frame.execution_context)) {
                return RootOperationResult::FAILED;
            }
            ++frame.next_operation_index;
            return RootOperationResult::CONTINUE;
        }
        for (const VjWorkflowChildBlock& child : operation.children) {
            if (!block_supports_parallel_suspension(runtime, child.block_id)) {
                return RootOperationResult::FAILED;
            }
        }
        ParallelScope scope{operation.spec.id, {}};
        scope.join_mode = operation.spec.kind == VJ_WORKFLOW_OPERATION_JOIN
            ? static_cast<VjWorkflowJoinMode>(operation.spec.numeric_value)
            : VJ_WORKFLOW_JOIN_MODE_NONE;
        scope.children.reserve(operation.children.size());
        for (const VjWorkflowChildBlock& child : operation.children) {
            scope.children.push_back(ParallelChild{{Frame{child.block_id, 0, frame.execution_context}}});
        }
        scope.cancellation_requested.resize(scope.children.size());
        scope.late_terminal.resize(scope.children.size());
        ++frame.next_operation_index;
        runtime->parallel_scopes.push_back(std::move(scope));
        return RootOperationResult::CONTINUE;
    }
    if (operation.spec.kind == VJ_WORKFLOW_OPERATION_MAP) {
        if (!start_map_scope(runtime, operation)) return RootOperationResult::FAILED;
        return RootOperationResult::CONTINUE;
    }
    const VjWorkflowChildBlock* body = child_for_role(operation, VJ_WORKFLOW_CHILD_BODY);
    if (body == nullptr) return RootOperationResult::FAILED;
    if (!block_requires_child_suspension(runtime, body->block_id)) {
        if (!execute_operation_immediate(runtime, operation, frame.execution_context)) {
            return RootOperationResult::FAILED;
        }
        ++frame.next_operation_index;
        return RootOperationResult::CONTINUE;
    }
    if (!block_supports_parallel_suspension(runtime, body->block_id) ||
        runtime->callbacks.enumerate_for_each == nullptr) {
        return RootOperationResult::FAILED;
    }
    uint64_t item_count = 0;
    if (!runtime->callbacks.enumerate_for_each(runtime->callbacks.context, &operation.spec, &item_count)) {
        return RootOperationResult::FAILED;
    }
    ForEachScope scope{operation.spec.id, body->block_id, item_count, 0, {}};
    const uint64_t slot_count = std::min(operation.spec.numeric_value, item_count);
    scope.children.resize(static_cast<size_t>(slot_count));
    ++frame.next_operation_index;
    runtime->for_each_scopes.push_back(std::move(scope));
    return RootOperationResult::CONTINUE;
}

RootOperationResult advance_root_basic(VjWorkflowRuntime* runtime, const Operation& operation,
                                       Frame& frame) {
    switch (operation.spec.kind) {
        case VJ_WORKFLOW_OPERATION_TASK:
            if (operation.has_activity_spec && operation.activity_result_type != "void" &&
                runtime->callbacks.execute_task_with_result != nullptr) {
                VjWorkflowArgumentSpec result{};
                MapResultValue stored;
                if (!runtime->callbacks.execute_task_with_result(
                        runtime->callbacks.context, &operation.spec,
                        &frame.execution_context, &result) ||
                    !copy_map_result(runtime->workflow, result, &stored,
                                     &operation.activity_result_type)) {
                    return RootOperationResult::FAILED;
                }
                std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
                runtime->operation_results[operation.spec.id] = std::move(stored);
                snapshot_value_rebind(&runtime->operation_results[operation.spec.id]);
            } else if (runtime->callbacks.execute_task == nullptr ||
                       !runtime->callbacks.execute_task(runtime->callbacks.context,
                                                        &operation.spec,
                                                        &frame.execution_context)) {
                return RootOperationResult::FAILED;
            }
            if (!register_task_compensation(runtime, operation, frame.execution_context)) {
                return RootOperationResult::FAILED;
            }
            ++frame.next_operation_index;
            return RootOperationResult::CONTINUE;
        case VJ_WORKFLOW_OPERATION_EVALUATE:
            if (!execute_evaluate_immediate(runtime, operation,
                                            frame.execution_context)) {
                return RootOperationResult::FAILED;
            }
            ++frame.next_operation_index;
            return RootOperationResult::CONTINUE;
        case VJ_WORKFLOW_OPERATION_ONCE:
            if (!execute_operation_immediate(runtime, operation, frame.execution_context)) {
                return RootOperationResult::FAILED;
            }
            ++frame.next_operation_index;
            return RootOperationResult::CONTINUE;
        case VJ_WORKFLOW_OPERATION_IF: {
            if (runtime->callbacks.evaluate_condition == nullptr) return RootOperationResult::FAILED;
            bool result = false;
            if (!runtime->callbacks.evaluate_condition(runtime->callbacks.context, &operation.spec,
                                                       &frame.execution_context, &result)) {
                return RootOperationResult::FAILED;
            }
            const VjWorkflowChildBlock* selected = child_for_role(
                operation, result ? VJ_WORKFLOW_CHILD_THEN : VJ_WORKFLOW_CHILD_ELSE);
            if (selected == nullptr) return RootOperationResult::FAILED;
            ++frame.next_operation_index;
            runtime->frames.push_back(Frame{selected->block_id, 0, frame.execution_context});
            return RootOperationResult::CONTINUE;
        }
        case VJ_WORKFLOW_OPERATION_CHOOSE: {
            const VjWorkflowChoiceArm* selected =
                select_choice_arm(runtime, operation, frame.execution_context);
            if (selected == nullptr) return RootOperationResult::FAILED;
            ++frame.next_operation_index;
            runtime->frames.push_back(Frame{selected->block_id, 0, frame.execution_context});
            return RootOperationResult::CONTINUE;
        }
        case VJ_WORKFLOW_OPERATION_WAIT:
        case VJ_WORKFLOW_OPERATION_AWAIT_EVENT:
        case VJ_WORKFLOW_OPERATION_DELAY:
        case VJ_WORKFLOW_OPERATION_TIMER: {
            const bool is_timer = operation.spec.kind == VJ_WORKFLOW_OPERATION_DELAY ||
                                  operation.spec.kind == VJ_WORKFLOW_OPERATION_TIMER;
            const bool is_event = operation.spec.kind == VJ_WORKFLOW_OPERATION_AWAIT_EVENT;
            const uint64_t suspension_id = runtime->next_suspension_id++;
            if (is_timer) {
                if (runtime->callbacks.register_timer == nullptr ||
                    !runtime->callbacks.register_timer(runtime->callbacks.context, &operation.spec,
                                                       &frame.execution_context, suspension_id)) {
                    return RootOperationResult::FAILED;
                }
            } else if (is_event && runtime->callbacks.register_event_with_suspension != nullptr) {
                if (!runtime->callbacks.register_event_with_suspension(
                        runtime->callbacks.context, &operation.spec, &frame.execution_context,
                        suspension_id)) {
                    return RootOperationResult::FAILED;
                }
            } else {
                const VjWorkflowSuspensionRegistrar* registrar =
                    operation.spec.kind == VJ_WORKFLOW_OPERATION_WAIT
                        ? runtime->callbacks.register_wait : runtime->callbacks.register_event;
                if (registrar == nullptr ||
                    !registrar(runtime->callbacks.context, &operation.spec, &frame.execution_context)) {
                    return RootOperationResult::FAILED;
                }
            }
            runtime->pending_suspensions.push_back(PendingSuspension{
                VjWorkflowPendingSuspension{
                    operation.spec.kind == VJ_WORKFLOW_OPERATION_WAIT
                        ? VJ_WORKFLOW_SUSPENSION_WAIT
                        : operation.spec.kind == VJ_WORKFLOW_OPERATION_AWAIT_EVENT
                            ? VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT
                            : VJ_WORKFLOW_SUSPENSION_WAIT,
                            operation.spec.id, suspension_id},
                SuspensionOwner::ROOT, VJ_WORKFLOW_INVALID_ID, 0});
            runtime->status.store(VJ_WORKFLOW_RUNTIME_SUSPENDED);
            return RootOperationResult::COMPLETE;
        }
        case VJ_WORKFLOW_OPERATION_TIMEOUT: {
            const VjWorkflowChildBlock* body = child_for_role(operation, VJ_WORKFLOW_CHILD_BODY);
            const VjWorkflowChildBlock* timeout = child_for_role(operation, VJ_WORKFLOW_CHILD_TIMEOUT);
            if (body == nullptr || timeout == nullptr || runtime->callbacks.register_timeout == nullptr ||
                runtime->callbacks.cancel_timeout == nullptr ||
                !runtime->callbacks.register_timeout(runtime->callbacks.context, &operation.spec,
                                                     &frame.execution_context)) {
                return RootOperationResult::FAILED;
            }
            const size_t parent_frame_depth = runtime->frames.size() - 1;
            ++frame.next_operation_index;
            runtime->timeout_scopes.push_back(TimeoutScope{
                SuspensionOwner::ROOT, VJ_WORKFLOW_INVALID_ID, 0, operation.spec.id,
                parent_frame_depth, parent_frame_depth + 1, timeout->block_id});
            runtime->frames.push_back(Frame{body->block_id, 0, frame.execution_context});
            return RootOperationResult::CONTINUE;
        }
        case VJ_WORKFLOW_OPERATION_TRY:
        {
            const VjWorkflowChildBlock* body = child_for_role(operation, VJ_WORKFLOW_CHILD_BODY);
            const VjWorkflowChildBlock* catch_block =
                child_for_role(operation, VJ_WORKFLOW_CHILD_CATCH);
            const VjWorkflowChildBlock* finally_block =
                child_for_role(operation, VJ_WORKFLOW_CHILD_FINALLY);
            if (body == nullptr) return RootOperationResult::FAILED;
            if (!block_requires_child_suspension(runtime, body->block_id)) {
                if (!execute_operation_immediate(runtime, operation, frame.execution_context)) {
                    return RootOperationResult::FAILED;
                }
                ++frame.next_operation_index;
                return RootOperationResult::CONTINUE;
            }
            const size_t parent_frame_depth = runtime->frames.size() - 1;
            ++frame.next_operation_index;
            runtime->try_scopes.push_back(TryScope{
                SuspensionOwner::ROOT, operation.spec.id, 0, parent_frame_depth,
                parent_frame_depth + 1,
                catch_block == nullptr ? VJ_WORKFLOW_INVALID_ID : catch_block->block_id,
                finally_block == nullptr ? VJ_WORKFLOW_INVALID_ID : finally_block->block_id,
                TryPhase::BODY, false});
            runtime->frames.push_back(Frame{body->block_id, 0, frame.execution_context});
            return RootOperationResult::CONTINUE;
        }
        case VJ_WORKFLOW_OPERATION_REDUCE:
            if (!execute_reduce_immediate(runtime, operation)) return RootOperationResult::FAILED;
            ++frame.next_operation_index;
            return RootOperationResult::CONTINUE;
        case VJ_WORKFLOW_OPERATION_OUTPUT:
            if (runtime->callbacks.emit_output == nullptr ||
                !runtime->callbacks.emit_output(runtime->callbacks.context, &operation.spec,
                                                &frame.execution_context)) {
                return RootOperationResult::FAILED;
            }
            ++frame.next_operation_index;
            return RootOperationResult::CONTINUE;
        case VJ_WORKFLOW_OPERATION_PUBLISH:
            if (runtime->callbacks.emit_publish == nullptr ||
                !runtime->callbacks.emit_publish(runtime->callbacks.context, &operation.spec,
                                                 &frame.execution_context)) {
                return RootOperationResult::FAILED;
            }
            ++frame.next_operation_index;
            return RootOperationResult::CONTINUE;
        case VJ_WORKFLOW_OPERATION_ARTIFACT:
            if (runtime->callbacks.emit_artifact == nullptr ||
                !runtime->callbacks.emit_artifact(runtime->callbacks.context, &operation.spec,
                                                  &frame.execution_context)) {
                return RootOperationResult::FAILED;
            }
            ++frame.next_operation_index;
            return RootOperationResult::CONTINUE;
        case VJ_WORKFLOW_OPERATION_CANCEL:
            if (runtime->callbacks.request_cancel == nullptr ||
                !runtime->callbacks.request_cancel(runtime->callbacks.context, &operation.spec,
                                                   &frame.execution_context)) {
                return RootOperationResult::FAILED;
            }
            cancel_execution(runtime);
            return RootOperationResult::COMPLETE;
        default:
            return RootOperationResult::FAILED;
    }
}

bool advance_retry_scope(VjWorkflowRuntime* runtime) {
    if (runtime == nullptr || runtime->retry_scopes.empty()) return false;
    if (runtime->retry_scopes.back().children.size() != 1) return false;
    const RetryScope& active_scope = runtime->retry_scopes.back();
    if (runtime->parallel_scopes.size() > active_scope.parallel_scope_depth) {
        if (!advance_parallel_scope(runtime)) return false;
        if (runtime->status.load() == VJ_WORKFLOW_RUNTIME_SUSPENDED) return true;
    }
    if (runtime->for_each_scopes.size() > active_scope.for_each_scope_depth) {
        if (!advance_for_each_scope(runtime)) return false;
        if (runtime->status.load() == VJ_WORKFLOW_RUNTIME_SUSPENDED) return true;
    }
    const VjWorkflowOperationId retry_operation_id = runtime->retry_scopes.back().operation_id;
    if (child_has_pending(runtime, SuspensionOwner::RETRY, retry_operation_id, 0)) {
        runtime->status.store(VJ_WORKFLOW_RUNTIME_SUSPENDED);
        return true;
    }
    if (!runtime->retry_scopes.back().children.front().frames.empty() &&
        !advance_child(runtime, &runtime->retry_scopes.back().children, SuspensionOwner::RETRY,
                       retry_operation_id, 0)) {
        RetryScope& scope = runtime->retry_scopes.back();
        const auto operation_it = runtime->operations.find(scope.operation_id);
        Frame* parent = retry_parent_frame(runtime, scope);
        if (scope.attempt >= scope.max_attempts || operation_it == runtime->operations.end() ||
            parent == nullptr ||
            !retry_predicate_allows(runtime, operation_it->second, parent->execution_context) ||
            runtime->callbacks.schedule_retry == nullptr) return false;
        if (!runtime->callbacks.schedule_retry(runtime->callbacks.context, &operation_it->second.spec,
                                               &parent->execution_context,
                                               scope.attempt)) return false;
        runtime->status.store(VJ_WORKFLOW_RUNTIME_SUSPENDED);
        return true;
    }
    if (!runtime->pending_suspensions.empty()) {
        runtime->status.store(VJ_WORKFLOW_RUNTIME_SUSPENDED);
        return true;
    }
    if (runtime->parallel_scopes.size() > active_scope.parallel_scope_depth ||
        runtime->for_each_scopes.size() > active_scope.for_each_scope_depth) {
        return true;
    }
    RetryScope& scope = runtime->retry_scopes.back();
    if (!scope.children.front().frames.empty()) return false;
    Frame* parent = retry_parent_frame(runtime, scope);
    if (parent == nullptr) return false;
    const auto block_it = runtime->blocks.find(parent->block_id);
    if (block_it == runtime->blocks.end() || parent->next_operation_index >= block_it->second.operations.size() ||
        block_it->second.operations[parent->next_operation_index] != scope.operation_id) return false;
    ++parent->next_operation_index;
    runtime->retry_scopes.pop_back();
    return true;
}

bool advance_frames(VjWorkflowRuntime* runtime) {
    const auto route_root_try_failure = [runtime](const Operation* failed_operation) {
        if (runtime == nullptr || runtime->frames.empty()) return false;
        const size_t frame_depth = runtime->frames.size() - 1;
        const auto reverse_try = std::find_if(
            runtime->try_scopes.rbegin(), runtime->try_scopes.rend(),
            [frame_depth](const TryScope& scope) {
                return scope.owner == SuspensionOwner::ROOT &&
                    scope.phase != TryPhase::FINALLY &&
                    frame_depth >= scope.active_frame_depth &&
                    frame_depth > scope.parent_frame_depth;
            });
        if (reverse_try == runtime->try_scopes.rend()) return false;
        const size_t scope_index = static_cast<size_t>(
            runtime->try_scopes.rend() - reverse_try - 1);
        TryScope& scope = runtime->try_scopes[scope_index];
        const VjWorkflowExecutionContext context =
            runtime->frames[scope.parent_frame_depth].execution_context;
        runtime->frames.resize(scope.parent_frame_depth + 1);
        const auto operation_it = runtime->operations.find(scope.owner_operation_id);
        const VjWorkflowChildBlock* selected_catch = nullptr;
        if (operation_it != runtime->operations.end()) {
            selected_catch = select_try_catch(
                runtime, operation_it->second, context, failed_operation);
        }
        scope.catch_block_id = selected_catch == nullptr
            ? VJ_WORKFLOW_INVALID_ID : selected_catch->block_id;
        scope.propagate_failure = scope.phase == TryPhase::CATCH ||
            scope.catch_block_id == VJ_WORKFLOW_INVALID_ID;
        if (scope.phase == TryPhase::BODY && scope.catch_block_id != VJ_WORKFLOW_INVALID_ID) {
            scope.phase = TryPhase::CATCH;
            scope.active_frame_depth = runtime->frames.size();
            runtime->frames.push_back(Frame{scope.catch_block_id, 0, context});
            return true;
        }
        if (scope.finally_block_id != VJ_WORKFLOW_INVALID_ID) {
            scope.phase = TryPhase::FINALLY;
            scope.active_frame_depth = runtime->frames.size();
            runtime->frames.push_back(Frame{scope.finally_block_id, 0, context});
            return true;
        }
        runtime->try_scopes.erase(runtime->try_scopes.begin() +
                                  static_cast<ptrdiff_t>(scope_index));
        return false;
    };
    while (!runtime->frames.empty()) {
        if (!runtime->map_scopes.empty()) {
            if (!advance_map_scope(runtime)) return false;
            if (runtime->status.load() == VJ_WORKFLOW_RUNTIME_SUSPENDED) return true;
            continue;
        }
        if (!runtime->retry_scopes.empty()) {
            if (!advance_retry_scope(runtime)) return false;
            if (runtime->status.load() == VJ_WORKFLOW_RUNTIME_SUSPENDED) return true;
            continue;
        }
        if (!runtime->parallel_scopes.empty()) {
            if (!advance_parallel_scope(runtime)) return false;
            if (runtime->status.load() == VJ_WORKFLOW_RUNTIME_SUSPENDED) return true;
            continue;
        }
        if (!runtime->for_each_scopes.empty()) {
            if (!advance_for_each_scope(runtime)) {
                return false;
            }
            if (runtime->status.load() == VJ_WORKFLOW_RUNTIME_SUSPENDED) {
                return true;
            }
            continue;
        }
        Frame& frame = runtime->frames.back();
        const auto block_it = runtime->blocks.find(frame.block_id);
        if (block_it == runtime->blocks.end()) {
            return false;
        }
        if (frame.next_operation_index == block_it->second.operations.size()) {
            const size_t completed_frame_depth = runtime->frames.size() - 1;
            const auto reverse_try = std::find_if(
                runtime->try_scopes.rbegin(), runtime->try_scopes.rend(),
                [completed_frame_depth](const TryScope& scope) {
                    return scope.owner == SuspensionOwner::ROOT &&
                           scope.active_frame_depth == completed_frame_depth;
                });
            if (reverse_try != runtime->try_scopes.rend()) {
                const size_t scope_index = static_cast<size_t>(
                    runtime->try_scopes.rend() - reverse_try - 1);
                TryScope& scope = runtime->try_scopes[scope_index];
                const VjWorkflowExecutionContext context = frame.execution_context;
                runtime->frames.pop_back();
                if (scope.phase != TryPhase::FINALLY &&
                    scope.finally_block_id != VJ_WORKFLOW_INVALID_ID) {
                    scope.phase = TryPhase::FINALLY;
                    scope.active_frame_depth = runtime->frames.size();
                    runtime->frames.push_back(Frame{scope.finally_block_id, 0, context});
                    continue;
                }
                runtime->try_scopes.erase(runtime->try_scopes.begin() +
                                          static_cast<ptrdiff_t>(scope_index));
                continue;
            }
            if (completed_frame_depth > 0) {
                Frame& parent = runtime->frames[completed_frame_depth - 1];
                const auto parent_block = runtime->blocks.find(parent.block_id);
                if (parent_block != runtime->blocks.end() && parent.next_operation_index > 0 &&
                    parent.next_operation_index <= parent_block->second.operations.size()) {
                    const VjWorkflowOperationId parent_operation_id =
                        parent_block->second.operations[parent.next_operation_index - 1];
                    const auto parent_operation = runtime->operations.find(parent_operation_id);
                    if (parent_operation != runtime->operations.end() &&
                        parent_operation->second.spec.kind == VJ_WORKFLOW_OPERATION_CHOOSE) {
                        for (const VjWorkflowChoiceArm& arm : parent_operation->second.choice_arms) {
                            if (arm.block_id == frame.block_id &&
                                !capture_choice_result(runtime, parent_operation->second, arm)) {
                                return false;
                            }
                        }
                    }
                }
            }
            runtime->frames.pop_back();
            if (!runtime->timeout_scopes.empty() &&
                runtime->timeout_scopes.back().owner == SuspensionOwner::ROOT &&
                runtime->timeout_scopes.back().body_frame_depth == completed_frame_depth) {
                const VjWorkflowOperationId timeout_id = runtime->timeout_scopes.back().operation_id;
                runtime->timeout_scopes.pop_back();
                if (runtime->callbacks.cancel_timeout != nullptr) {
                    runtime->callbacks.cancel_timeout(runtime->callbacks.context, timeout_id);
                }
            }
            continue;
        }
        const VjWorkflowOperationId operation_id = block_it->second.operations[frame.next_operation_index];
        const auto operation_it = runtime->operations.find(operation_id);
        if (operation_it == runtime->operations.end()) {
            return false;
        }
        const Operation& operation = operation_it->second;
        switch (operation.spec.kind) {
            case VJ_WORKFLOW_OPERATION_TASK:
            case VJ_WORKFLOW_OPERATION_IF:
            case VJ_WORKFLOW_OPERATION_CHOOSE:
            case VJ_WORKFLOW_OPERATION_WAIT:
            case VJ_WORKFLOW_OPERATION_AWAIT_EVENT:
            case VJ_WORKFLOW_OPERATION_DELAY:
            case VJ_WORKFLOW_OPERATION_TIMER:
            case VJ_WORKFLOW_OPERATION_TIMEOUT:
            case VJ_WORKFLOW_OPERATION_TRY:
            case VJ_WORKFLOW_OPERATION_CANCEL:
            case VJ_WORKFLOW_OPERATION_REDUCE:
            case VJ_WORKFLOW_OPERATION_OUTPUT:
            case VJ_WORKFLOW_OPERATION_PUBLISH:
            case VJ_WORKFLOW_OPERATION_ARTIFACT:
            case VJ_WORKFLOW_OPERATION_EVALUATE:
            case VJ_WORKFLOW_OPERATION_ONCE: {
                const RootOperationResult result = advance_root_basic(runtime, operation, frame);
                if (result == RootOperationResult::FAILED &&
                    !route_root_try_failure(&operation)) return false;
                if (result == RootOperationResult::COMPLETE) return true;
                break;
            }
            case VJ_WORKFLOW_OPERATION_RETRY: {
                const RootOperationResult result = advance_root_retry(runtime, operation, frame);
                if (result == RootOperationResult::FAILED &&
                    !route_root_try_failure(&operation)) return false;
                if (result == RootOperationResult::COMPLETE) return true;
                break;
            }
            case VJ_WORKFLOW_OPERATION_PARALLEL:
            case VJ_WORKFLOW_OPERATION_JOIN:
            case VJ_WORKFLOW_OPERATION_RACE:
            case VJ_WORKFLOW_OPERATION_FOR_EACH:
            case VJ_WORKFLOW_OPERATION_MAP: {
                const RootOperationResult result = advance_root_collection(runtime, operation, frame);
                if (result == RootOperationResult::FAILED &&
                    !route_root_try_failure(&operation)) return false;
                break;
            }
            default:
                return false;
        }
    }
    if (runtime->status.load() == VJ_WORKFLOW_RUNTIME_RUNNING) {
        runtime->status.store(VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    }
    return true;
}

} // namespace

template <typename ReadU64, typename ReadFrame>
static bool read_for_each_children(ReadU64& read_u64, ReadFrame& read_frame,
                                   std::vector<ParallelChild>& children) {
    for (ParallelChild& child : children) {
        uint64_t count = 0;
        if (!read_u64(&count) || count > SIZE_MAX) return false;
        child.frames.resize(static_cast<size_t>(count));
        for (Frame& frame : child.frames) {
            if (!read_frame(&frame)) return false;
        }
    }
    return true;
}

template <typename ReadU64>
static bool read_retry_pending_suspensions(ReadU64& read_u64,
                                           std::vector<PendingSuspension>& pending_suspensions,
                                           uint64_t operation, uint32_t version) {
    for (PendingSuspension& pending : pending_suspensions) {
        uint64_t kind = 0;
        uint64_t owner = static_cast<uint64_t>(SuspensionOwner::RETRY);
        uint64_t owner_operation = 0;
        uint64_t child_index = 0;
        if (!read_u64(&kind) || !read_u64(&pending.suspension.operation_id) ||
            !read_u64(&pending.suspension.suspension_id) ||
            (version >= 9 && !read_u64(&owner)) || !read_u64(&owner_operation) ||
            !read_u64(&child_index) || owner > static_cast<uint64_t>(SuspensionOwner::RETRY) ||
            pending.suspension.operation_id == VJ_WORKFLOW_INVALID_ID ||
            pending.suspension.suspension_id == 0 ||
            (kind != VJ_WORKFLOW_SUSPENSION_WAIT && kind != VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT)) {
            return false;
        }
        const SuspensionOwner pending_owner = static_cast<SuspensionOwner>(owner);
        if ((pending_owner == SuspensionOwner::RETRY &&
             (owner_operation != operation || child_index != 0)) ||
            (pending_owner == SuspensionOwner::PARALLEL &&
             owner_operation == VJ_WORKFLOW_INVALID_ID)) {
            return false;
        }
        pending.suspension.kind = static_cast<VjWorkflowSuspensionKind>(kind);
        pending.owner = pending_owner;
        pending.parallel_operation_id = static_cast<VjWorkflowOperationId>(owner_operation);
        pending.child_index = static_cast<size_t>(child_index);
    }
    return true;
}

template <typename ReadU64>
static bool read_retry_try_scopes(ReadU64& read_u64, std::vector<TryScope>& try_scopes,
                                  uint64_t operation, size_t child_frame_count) {
    for (TryScope& try_scope : try_scopes) {
        uint64_t owner = 0;
        uint64_t owner_operation = 0;
        uint64_t child_index = 0;
        uint64_t parent_depth = 0;
        uint64_t active_depth = 0;
        uint64_t catch_block = 0;
        uint64_t finally_block = 0;
        uint64_t phase = 0;
        uint64_t propagate_failure = 0;
        if (!read_u64(&owner) || !read_u64(&owner_operation) || !read_u64(&child_index) ||
            !read_u64(&parent_depth) || !read_u64(&active_depth) || !read_u64(&catch_block) ||
            !read_u64(&finally_block) || !read_u64(&phase) || !read_u64(&propagate_failure) ||
            owner != static_cast<uint64_t>(SuspensionOwner::RETRY) || owner_operation != operation ||
            child_index != 0 || parent_depth > SIZE_MAX || active_depth > SIZE_MAX ||
            phase > static_cast<uint64_t>(TryPhase::FINALLY) || propagate_failure > 1 ||
            (catch_block == VJ_WORKFLOW_INVALID_ID && finally_block == VJ_WORKFLOW_INVALID_ID) ||
            parent_depth >= child_frame_count || active_depth >= child_frame_count ||
            active_depth <= parent_depth) {
            return false;
        }
        try_scope = TryScope{SuspensionOwner::RETRY, static_cast<VjWorkflowOperationId>(owner_operation), 0,
            static_cast<size_t>(parent_depth), static_cast<size_t>(active_depth),
            static_cast<VjWorkflowBlockId>(catch_block), static_cast<VjWorkflowBlockId>(finally_block),
            static_cast<TryPhase>(phase), propagate_failure != 0};
    }
    return true;
}

template <typename ReadU64>
static bool read_retry_timeout_scopes(ReadU64& read_u64,
                                      std::vector<TimeoutScope>& timeout_scopes,
                                      uint64_t operation, size_t child_frame_count) {
    for (TimeoutScope& timeout_scope : timeout_scopes) {
        uint64_t owner = 0;
        uint64_t owner_operation = 0;
        uint64_t child_index = 0;
        uint64_t operation_id = 0;
        uint64_t parent_depth = 0;
        uint64_t body_depth = 0;
        uint64_t timeout_block = 0;
        if (!read_u64(&owner) || !read_u64(&owner_operation) || !read_u64(&child_index) ||
            !read_u64(&operation_id) || !read_u64(&parent_depth) || !read_u64(&body_depth) ||
            !read_u64(&timeout_block) || owner != static_cast<uint64_t>(SuspensionOwner::RETRY) ||
            owner_operation != operation || child_index != 0 || operation_id == VJ_WORKFLOW_INVALID_ID ||
            timeout_block == VJ_WORKFLOW_INVALID_ID || parent_depth > SIZE_MAX ||
            body_depth > SIZE_MAX || parent_depth >= child_frame_count ||
            body_depth >= child_frame_count || body_depth <= parent_depth) {
            return false;
        }
        timeout_scope = TimeoutScope{SuspensionOwner::RETRY,
            static_cast<VjWorkflowOperationId>(owner_operation), 0,
            static_cast<VjWorkflowOperationId>(operation_id), static_cast<size_t>(parent_depth),
            static_cast<size_t>(body_depth), static_cast<VjWorkflowBlockId>(timeout_block)};
    }
    return true;
}

template <typename ReadU64, typename ReadFrame>
static bool read_retry_parallel_scopes(ReadU64& read_u64, ReadFrame& read_frame,
                                       std::vector<ParallelScope>& scopes) {
    for (ParallelScope& scope : scopes) {
        uint64_t operation = 0;
        uint64_t child_count = 0;
        if (!read_u64(&operation) || !read_u64(&child_count) ||
            operation == VJ_WORKFLOW_INVALID_ID || child_count == 0 || child_count > SIZE_MAX) {
            return false;
        }
        scope.operation_id = static_cast<VjWorkflowOperationId>(operation);
        scope.children.resize(static_cast<size_t>(child_count));
        for (ParallelChild& child : scope.children) {
            uint64_t frame_count = 0;
            if (!read_u64(&frame_count) || frame_count > SIZE_MAX) return false;
            child.frames.resize(static_cast<size_t>(frame_count));
            for (Frame& frame : child.frames) {
                if (!read_frame(&frame)) return false;
            }
        }
    }
    return true;
}

template <typename ReadU64, typename ReadFrame>
static bool read_retry_for_each_scopes(ReadU64& read_u64, ReadFrame& read_frame,
                                       std::vector<ForEachScope>& scopes) {
    for (ForEachScope& scope : scopes) {
        uint64_t operation = 0;
        uint64_t body = 0;
        uint64_t item_count = 0;
        uint64_t next_item = 0;
        uint64_t child_count = 0;
        if (!read_u64(&operation) || !read_u64(&body) || !read_u64(&item_count) ||
            !read_u64(&next_item) || !read_u64(&child_count) ||
            operation == VJ_WORKFLOW_INVALID_ID || body == VJ_WORKFLOW_INVALID_ID ||
            next_item > item_count || child_count == 0 || child_count > SIZE_MAX) {
            return false;
        }
        scope = ForEachScope{static_cast<VjWorkflowOperationId>(operation),
            static_cast<VjWorkflowBlockId>(body), item_count, next_item, {}};
        scope.children.resize(static_cast<size_t>(child_count));
        for (ParallelChild& child : scope.children) {
            uint64_t frame_count = 0;
            if (!read_u64(&frame_count) || frame_count > SIZE_MAX) return false;
            child.frames.resize(static_cast<size_t>(frame_count));
            for (Frame& frame : child.frames) {
                if (!read_frame(&frame)) return false;
            }
        }
    }
    return true;
}

VjWorkflowRuntime* vj_workflow_runtime_create(const VjWorkflowIr* workflow,
                                              const VjWorkflowRuntimeCallbacks* callbacks) {
    if (workflow == nullptr || callbacks == nullptr ||
        vj_workflow_ir_validate(workflow).error != VJ_WORKFLOW_IR_OK) {
        return nullptr;
    }
    VjWorkflowRuntime* runtime = new (std::nothrow) VjWorkflowRuntime();
    if (runtime == nullptr) {
        return nullptr;
    }
    runtime->callbacks = *callbacks;
    runtime->workflow = workflow;
    runtime->root_block = vj_workflow_ir_root_block(workflow);
    std::unordered_set<VjWorkflowBlockId> copied;
    if (!copy_block(workflow, runtime->root_block, runtime, &copied)) {
        delete runtime;
        return nullptr;
    }
    return runtime;
}

void vj_workflow_runtime_destroy(VjWorkflowRuntime* runtime) {
    delete runtime;
}

VjWorkflowRuntimeStatus vj_workflow_runtime_run(VjWorkflowRuntime* runtime) {
    if (runtime == nullptr || runtime->status.load() != VJ_WORKFLOW_RUNTIME_CREATED) {
        return VJ_WORKFLOW_RUNTIME_FAILED;
    }
    runtime->status.store(VJ_WORKFLOW_RUNTIME_RUNNING);
    if (runtime->frames.empty()) {
        const VjWorkflowExecutionContext root_context{0, false};
        runtime->frames.push_back(Frame{runtime->root_block, 0, root_context});
    }
    if (!advance_frames(runtime)) {
        fail_workflow(runtime);
    }
    return runtime->status.load();
}

VjWorkflowRuntimeStatus vj_workflow_runtime_status(const VjWorkflowRuntime* runtime) {
    return runtime == nullptr ? VJ_WORKFLOW_RUNTIME_FAILED : runtime->status.load();
}

bool vj_workflow_runtime_selected_choice(const VjWorkflowRuntime* runtime,
                                         VjWorkflowOperationId operation_id,
                                         uint32_t* out_arm_index) {
    if (runtime == nullptr || out_arm_index == nullptr) return false;
    std::lock_guard<std::mutex> const lock(runtime->selected_choices_mutex);
    const auto selected = runtime->selected_choices.find(operation_id);
    if (selected == runtime->selected_choices.end()) return false;
    *out_arm_index = selected->second;
    return true;
}

bool vj_workflow_runtime_selected_race(const VjWorkflowRuntime* runtime,
                                       VjWorkflowOperationId operation_id,
                                       uint32_t* out_child_index) {
    if (runtime == nullptr || out_child_index == nullptr) return false;
    std::lock_guard<std::mutex> const lock(runtime->selected_races_mutex);
    const auto selected = runtime->selected_races.find(operation_id);
    if (selected == runtime->selected_races.end()) return false;
    *out_child_index = selected->second;
    return true;
}

size_t vj_workflow_runtime_map_result_count(const VjWorkflowRuntime* runtime,
                                            VjWorkflowOperationId operation_id) {
    if (runtime == nullptr) return 0;
    std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
    const auto found = runtime->map_results.find(operation_id);
    return found == runtime->map_results.end() ? 0 : found->second.size();
}

bool vj_workflow_runtime_map_result_at(const VjWorkflowRuntime* runtime,
                                       VjWorkflowOperationId operation_id, size_t index,
                                       VjWorkflowArgumentSpec* out_result) {
    if (runtime == nullptr || out_result == nullptr) return false;
    std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
    const auto found = runtime->map_results.find(operation_id);
    if (found == runtime->map_results.end() || index >= found->second.size()) return false;
    *out_result = found->second[index].value;
    if (out_result->kind == VJ_WORKFLOW_ARGUMENT_STRING) {
        out_result->string_value = found->second[index].string_value.c_str();
        out_result->string_length = found->second[index].string_value.size();
    }
    if (out_result->kind == VJ_WORKFLOW_ARGUMENT_JSON) {
        out_result->string_value = found->second[index].string_value.c_str();
        out_result->string_length = found->second[index].string_value.size();
    }
    return true;
}

bool vj_workflow_runtime_reduce_result(const VjWorkflowRuntime* runtime,
                                       VjWorkflowOperationId operation_id,
                                       VjWorkflowArgumentSpec* out_result) {
    if (runtime == nullptr || out_result == nullptr) return false;
    std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
    const auto found = runtime->reduce_results.find(operation_id);
    if (found == runtime->reduce_results.end()) return false;
    *out_result = found->second.value;
    if (out_result->kind == VJ_WORKFLOW_ARGUMENT_STRING) {
        out_result->string_value = found->second.string_value.c_str();
        out_result->string_length = found->second.string_value.size();
    }
    if (out_result->kind == VJ_WORKFLOW_ARGUMENT_JSON) {
        out_result->string_value = found->second.string_value.c_str();
        out_result->string_length = found->second.string_value.size();
    }
    return true;
}

bool vj_workflow_runtime_operation_result(const VjWorkflowRuntime* runtime,
                                          VjWorkflowOperationId operation_id,
                                          VjWorkflowArgumentSpec* out_result) {
    if (runtime == nullptr || out_result == nullptr) return false;
    std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
    const auto found = runtime->operation_results.find(operation_id);
    if (found == runtime->operation_results.end()) return false;
    *out_result = found->second.value;
    if (out_result->kind == VJ_WORKFLOW_ARGUMENT_STRING ||
        out_result->kind == VJ_WORKFLOW_ARGUMENT_JSON) {
        out_result->string_value = found->second.string_value.c_str();
        out_result->string_length = found->second.string_value.size();
    }
    return true;
}

bool vj_workflow_runtime_failed_race(const VjWorkflowRuntime* runtime,
                                     VjWorkflowOperationId operation_id,
                                     uint32_t* out_child_index) {
    if (runtime == nullptr || out_child_index == nullptr) return false;
    std::lock_guard<std::mutex> const lock(runtime->failed_races_mutex);
    const auto failed = runtime->failed_races.find(operation_id);
    if (failed == runtime->failed_races.end()) return false;
    *out_child_index = failed->second;
    return true;
}

bool vj_workflow_runtime_pending_suspension(const VjWorkflowRuntime* runtime,
                                            VjWorkflowPendingSuspension* suspension) {
    if (runtime == nullptr || suspension == nullptr ||
        runtime->status.load() != VJ_WORKFLOW_RUNTIME_SUSPENDED ||
        runtime->pending_suspensions.size() != 1) {
        return false;
    }
    *suspension = runtime->pending_suspensions.front().suspension;
    return true;
}

size_t vj_workflow_runtime_pending_suspension_count(const VjWorkflowRuntime* runtime) {
    return runtime == nullptr ? 0 : runtime->pending_suspensions.size();
}

bool vj_workflow_runtime_pending_suspension_at(const VjWorkflowRuntime* runtime, size_t index,
                                                VjWorkflowPendingSuspension* suspension) {
    if (runtime == nullptr || suspension == nullptr ||
        runtime->status.load() != VJ_WORKFLOW_RUNTIME_SUSPENDED ||
        index >= runtime->pending_suspensions.size()) {
        return false;
    }
    *suspension = runtime->pending_suspensions[index].suspension;
    return true;
}

bool vj_workflow_runtime_resume_suspension(VjWorkflowRuntime* runtime, uint64_t suspension_id) {
    if (runtime == nullptr || runtime->status.load() != VJ_WORKFLOW_RUNTIME_SUSPENDED) {
        return false;
    }
    const auto pending_it = std::find_if(runtime->pending_suspensions.begin(),
                                         runtime->pending_suspensions.end(),
                                         [suspension_id](const PendingSuspension& pending) {
                                             return pending.suspension.suspension_id == suspension_id;
                                         });
    if (pending_it == runtime->pending_suspensions.end()) {
        return false;
    }
    const PendingSuspension pending = *pending_it;
    const VjWorkflowOperationId operation_id = pending.suspension.operation_id;
    if (pending.owner == SuspensionOwner::ROOT) {
        if (runtime->frames.empty()) {
            return false;
        }
        Frame& frame = runtime->frames.back();
        const auto block_it = runtime->blocks.find(frame.block_id);
        if (block_it == runtime->blocks.end() ||
            frame.next_operation_index >= block_it->second.operations.size() ||
            block_it->second.operations[frame.next_operation_index] != operation_id) {
            return false;
        }
        ++frame.next_operation_index;
    } else {
        std::vector<ParallelChild>* children = nullptr;
        if (pending.owner == SuspensionOwner::PARALLEL) {
            const auto scope_it = std::find_if(runtime->parallel_scopes.begin(), runtime->parallel_scopes.end(),
                                               [&pending](const ParallelScope& scope) {
                                                   return scope.operation_id == pending.parallel_operation_id;
                                               });
            if (scope_it != runtime->parallel_scopes.end()) {
                children = &scope_it->children;
            }
        } else if (pending.owner != SuspensionOwner::RETRY) {
            const auto scope_it = std::find_if(runtime->for_each_scopes.begin(), runtime->for_each_scopes.end(),
                                               [&pending](const ForEachScope& scope) {
                                                   return scope.operation_id == pending.parallel_operation_id;
                                               });
            if (scope_it != runtime->for_each_scopes.end()) {
                children = &scope_it->children;
            }
        } else {
            const auto scope_it = std::find_if(runtime->retry_scopes.begin(), runtime->retry_scopes.end(),
                                               [&pending](const RetryScope& scope) {
                                                   return scope.operation_id == pending.parallel_operation_id;
                                               });
            if (scope_it == runtime->retry_scopes.end() || scope_it->children.size() != 1 ||
                scope_it->children.front().frames.empty()) return false;
            Frame& frame = scope_it->children.front().frames.back();
            const auto block_it = runtime->blocks.find(frame.block_id);
            if (block_it == runtime->blocks.end() || frame.next_operation_index >= block_it->second.operations.size() ||
                block_it->second.operations[frame.next_operation_index] != operation_id) return false;
            ++frame.next_operation_index;
        }
        if (pending.owner != SuspensionOwner::RETRY) {
            if (children == nullptr || pending.child_index >= children->size() ||
                (*children)[pending.child_index].frames.empty()) {
                return false;
            }
            Frame& frame = (*children)[pending.child_index].frames.back();
            const auto block_it = runtime->blocks.find(frame.block_id);
            if (block_it == runtime->blocks.end() ||
                frame.next_operation_index >= block_it->second.operations.size() ||
                block_it->second.operations[frame.next_operation_index] != operation_id) {
                return false;
            }
            ++frame.next_operation_index;
        }
    }
    runtime->pending_suspensions.erase(pending_it);
    emit_audit_transition(runtime, VJ_WORKFLOW_RUNTIME_TRANSITION_SUSPENSION_DELIVERED,
                          operation_id);
    runtime->status.store(VJ_WORKFLOW_RUNTIME_RUNNING);
    if (!advance_frames(runtime)) {
        fail_workflow(runtime);
    }
    return true;
}

bool vj_workflow_runtime_resume_retry(VjWorkflowRuntime* runtime,
                                      VjWorkflowOperationId operation_id) {
    if (runtime == nullptr || runtime->status.load() != VJ_WORKFLOW_RUNTIME_SUSPENDED) return false;
    const auto scope_it = std::find_if(runtime->retry_scopes.begin(), runtime->retry_scopes.end(),
                                       [operation_id](const RetryScope& scope) {
                                           return scope.operation_id == operation_id;
                                       });
    if (scope_it == runtime->retry_scopes.end() || scope_it->children.size() > 1 ||
        (scope_it->children.size() == 1 &&
         child_has_pending(runtime, SuspensionOwner::RETRY, operation_id, 0))) {
        return false;
    }
    RetryScope& scope = *scope_it;
    Frame* parent = retry_parent_frame(runtime, scope);
    if (parent == nullptr) return false;
    Frame& frame = *parent;
    const auto block_it = runtime->blocks.find(frame.block_id);
    const auto operation_it = runtime->operations.find(scope.operation_id);
    if (block_it == runtime->blocks.end() || operation_it == runtime->operations.end() ||
        frame.next_operation_index >= block_it->second.operations.size() ||
        block_it->second.operations[frame.next_operation_index] != scope.operation_id ||
        scope.attempt >= scope.max_attempts) {
        return false;
    }
    ++scope.attempt;
    if (scope.children.size() == 1 && !scope.children.front().frames.empty()) {
        scope.children.front().frames.clear();
        scope.children.front().frames.push_back(Frame{scope.body_block_id, 0, frame.execution_context});
        runtime->status.store(VJ_WORKFLOW_RUNTIME_RUNNING);
        if (!advance_frames(runtime)) fail_workflow(runtime);
        return true;
    }
    if (execute_block_immediate(runtime, scope.body_block_id, frame.execution_context)) {
        ++frame.next_operation_index;
        runtime->retry_scopes.erase(scope_it);
        runtime->status.store(VJ_WORKFLOW_RUNTIME_RUNNING);
        if (!advance_frames(runtime)) fail_workflow(runtime);
        return true;
    }
    if (scope.attempt >= scope.max_attempts ||
        !retry_predicate_allows(runtime, operation_it->second, frame.execution_context) ||
        runtime->callbacks.schedule_retry == nullptr ||
        !runtime->callbacks.schedule_retry(runtime->callbacks.context, &operation_it->second.spec,
                                           &frame.execution_context, scope.attempt)) {
        runtime->retry_scopes.erase(scope_it);
        fail_workflow(runtime);
        return true;
    }
    return true;
}

VjWorkflowRetrySnapshot* vj_workflow_runtime_snapshot_retry(const VjWorkflowRuntime* runtime) {
    if (runtime == nullptr || runtime->status.load() != VJ_WORKFLOW_RUNTIME_SUSPENDED ||
        runtime->retry_scopes.size() != 1 ||
        runtime->frames.empty()) return nullptr;
    const RetryScope& scope = runtime->retry_scopes.front();
    if (scope.operation_id == VJ_WORKFLOW_INVALID_ID || scope.body_block_id == VJ_WORKFLOW_INVALID_ID ||
        scope.attempt == 0 || scope.attempt >= scope.max_attempts || scope.children.size() > 1) return nullptr;
    const Frame* parent = retry_parent_frame(runtime, scope);
    if (parent == nullptr ||
        (scope.owner == SuspensionOwner::ROOT &&
         !runtime->for_each_scopes.empty()) ||
        (scope.owner == SuspensionOwner::PARALLEL &&
         (runtime->parallel_scopes.size() != 1 || scope.parallel_scope_depth != 1 ||
          scope.for_each_scope_depth != runtime->for_each_scopes.size())) ||
        (scope.owner == SuspensionOwner::FOR_EACH &&
         (runtime->for_each_scopes.size() != 1 || scope.for_each_scope_depth != 1 ||
          scope.parallel_scope_depth != runtime->parallel_scopes.size())) ||
        (scope.owner != SuspensionOwner::ROOT && scope.owner != SuspensionOwner::PARALLEL &&
         scope.owner != SuspensionOwner::FOR_EACH)) {
        return nullptr;
    }
    const auto operation_it = runtime->operations.find(scope.operation_id);
    const auto parent_block_it = runtime->blocks.find(parent->block_id);
    if (operation_it == runtime->operations.end() || parent_block_it == runtime->blocks.end() ||
        parent->next_operation_index >= parent_block_it->second.operations.size() ||
        parent_block_it->second.operations[parent->next_operation_index] != scope.operation_id) {
        return nullptr;
    }
    for (const ParallelScope& parallel_scope : runtime->parallel_scopes) {
        if (parallel_scope.operation_id == VJ_WORKFLOW_INVALID_ID || parallel_scope.children.empty()) {
            return nullptr;
        }
        for (const ParallelChild& child : parallel_scope.children) {
            for (const Frame& frame : child.frames) {
                const auto block_it = runtime->blocks.find(frame.block_id);
                if (block_it == runtime->blocks.end() ||
                    frame.next_operation_index > block_it->second.operations.size()) return nullptr;
            }
        }
    }
    for (const ForEachScope& for_each_scope : runtime->for_each_scopes) {
        if (for_each_scope.operation_id == VJ_WORKFLOW_INVALID_ID ||
            for_each_scope.body_block_id == VJ_WORKFLOW_INVALID_ID ||
            for_each_scope.children.empty() ||
            for_each_scope.next_item_index > for_each_scope.item_count) return nullptr;
        for (const ParallelChild& child : for_each_scope.children) {
            for (const Frame& frame : child.frames) {
                const auto block_it = runtime->blocks.find(frame.block_id);
                if (block_it == runtime->blocks.end() ||
                    frame.next_operation_index > block_it->second.operations.size()) return nullptr;
            }
        }
    }
    if (scope.children.empty() && !runtime->pending_suspensions.empty()) return nullptr;
    if (scope.children.size() == 1) {
        if (scope.children.front().frames.empty() || runtime->pending_suspensions.empty()) return nullptr;
        for (const PendingSuspension& pending : runtime->pending_suspensions) {
            if (pending.suspension.kind != VJ_WORKFLOW_SUSPENSION_WAIT &&
                pending.suspension.kind != VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT) return nullptr;
            if (pending.owner == SuspensionOwner::RETRY) {
                if (pending.parallel_operation_id != scope.operation_id || pending.child_index != 0) {
                    return nullptr;
                }
                continue;
            }
            if (pending.owner != SuspensionOwner::PARALLEL || scope.owner != SuspensionOwner::ROOT) {
                return nullptr;
            }
            const auto parallel_it = std::find_if(
                runtime->parallel_scopes.begin(), runtime->parallel_scopes.end(),
                [&pending](const ParallelScope& parallel_scope) {
                    return parallel_scope.operation_id == pending.parallel_operation_id &&
                           pending.child_index < parallel_scope.children.size();
                });
            if (parallel_it == runtime->parallel_scopes.end()) return nullptr;
            bool owned_by_retry = false;
            for (const Frame& frame : scope.children.front().frames) {
                const auto block_it = runtime->blocks.find(frame.block_id);
                if (block_it == runtime->blocks.end()) return nullptr;
                if (std::find(block_it->second.operations.begin(), block_it->second.operations.end(),
                              parallel_it->operation_id) != block_it->second.operations.end()) {
                    owned_by_retry = true;
                    break;
                }
            }
            if (!owned_by_retry) return nullptr;
        }
    }
    for (const TryScope& try_scope : runtime->try_scopes) {
        if (scope.children.size() != 1 || try_scope.owner != SuspensionOwner::RETRY ||
            try_scope.owner_operation_id != scope.operation_id || try_scope.child_index != 0 ||
            try_scope.parent_frame_depth >= scope.children.front().frames.size() ||
            try_scope.active_frame_depth >= scope.children.front().frames.size() ||
            try_scope.active_frame_depth <= try_scope.parent_frame_depth ||
            (try_scope.phase != TryPhase::BODY && try_scope.phase != TryPhase::CATCH &&
             try_scope.phase != TryPhase::FINALLY) ||
            (try_scope.catch_block_id == VJ_WORKFLOW_INVALID_ID &&
             try_scope.finally_block_id == VJ_WORKFLOW_INVALID_ID)) return nullptr;
    }
    for (const TimeoutScope& timeout_scope : runtime->timeout_scopes) {
        if (scope.children.size() != 1 || timeout_scope.owner != SuspensionOwner::RETRY ||
            timeout_scope.owner_operation_id != scope.operation_id || timeout_scope.child_index != 0 ||
            timeout_scope.operation_id == VJ_WORKFLOW_INVALID_ID ||
            timeout_scope.timeout_block_id == VJ_WORKFLOW_INVALID_ID ||
            timeout_scope.parent_frame_depth >= scope.children.front().frames.size() ||
            timeout_scope.body_frame_depth >= scope.children.front().frames.size() ||
            timeout_scope.body_frame_depth <= timeout_scope.parent_frame_depth) return nullptr;
    }
    for (const CompensationEntry& entry : runtime->compensations) {
        if (entry.block_id == VJ_WORKFLOW_INVALID_ID ||
            entry.operation_id == VJ_WORKFLOW_INVALID_ID ||
            !runtime->blocks.contains(entry.block_id) ||
            block_requires_child_suspension(runtime, entry.block_id)) return nullptr;
    }
    std::unordered_map<VjWorkflowOperationId, MapResultValue> operation_results;
    {
        std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
        for (const auto& [operation_id, value] : runtime->operation_results) {
            MapResultValue copied;
            if (operation_id == VJ_WORKFLOW_INVALID_ID || !snapshot_value_copy(value, &copied) ||
                !operation_results.emplace(operation_id, std::move(copied)).second) {
                return nullptr;
            }
            snapshot_value_rebind(&operation_results.at(operation_id));
        }
    }
    return new (std::nothrow) VjWorkflowRetrySnapshot{
        runtime->frames, scope, runtime->parallel_scopes, runtime->for_each_scopes,
        runtime->try_scopes, runtime->timeout_scopes, runtime->pending_suspensions,
        runtime->compensations, std::move(operation_results), runtime->next_suspension_id};
}

void vj_workflow_retry_snapshot_destroy(VjWorkflowRetrySnapshot* snapshot) { delete snapshot; }

VjWorkflowRuntime* vj_workflow_runtime_restore_retry(
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks,
    const VjWorkflowRetrySnapshot* snapshot) {
    if (snapshot == nullptr || snapshot->root_frames.empty() ||
        snapshot->retry_scope.attempt == 0 || snapshot->next_suspension_id == 0 ||
        snapshot->retry_scope.attempt >= snapshot->retry_scope.max_attempts) return nullptr;
    if (snapshot->retry_scope.owner == SuspensionOwner::ROOT) {
        if (!snapshot->for_each_scopes.empty() ||
            snapshot->retry_scope.parallel_scope_depth > snapshot->parallel_scopes.size() ||
            snapshot->retry_scope.parent_frame_depth >= snapshot->root_frames.size()) return nullptr;
    } else if (snapshot->retry_scope.owner == SuspensionOwner::PARALLEL) {
        if (snapshot->parallel_scopes.size() != 1 ||
            snapshot->retry_scope.parallel_scope_depth != 1 ||
            snapshot->retry_scope.for_each_scope_depth != snapshot->for_each_scopes.size()) return nullptr;
        const ParallelScope& parallel_scope = snapshot->parallel_scopes.front();
        if (parallel_scope.operation_id != snapshot->retry_scope.owner_operation_id ||
            snapshot->retry_scope.owner_child_index >= parallel_scope.children.size() ||
            snapshot->retry_scope.parent_frame_depth >=
                parallel_scope.children[snapshot->retry_scope.owner_child_index].frames.size()) {
            return nullptr;
        }
    } else if (snapshot->retry_scope.owner == SuspensionOwner::FOR_EACH) {
        if (snapshot->for_each_scopes.size() != 1 ||
            snapshot->retry_scope.for_each_scope_depth != 1 ||
            snapshot->retry_scope.parallel_scope_depth != snapshot->parallel_scopes.size()) return nullptr;
        const ForEachScope& for_each_scope = snapshot->for_each_scopes.front();
        if (for_each_scope.operation_id != snapshot->retry_scope.owner_operation_id ||
            snapshot->retry_scope.owner_child_index >= for_each_scope.children.size() ||
            snapshot->retry_scope.parent_frame_depth >=
                for_each_scope.children[snapshot->retry_scope.owner_child_index].frames.size()) {
            return nullptr;
        }
    } else {
        return nullptr;
    }
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, callbacks);
    if (runtime == nullptr) return nullptr;
    runtime->frames = snapshot->root_frames;
    for (const ParallelScope& parallel_scope : snapshot->parallel_scopes) {
        const auto operation_it = runtime->operations.find(parallel_scope.operation_id);
        if (operation_it == runtime->operations.end() ||
            (operation_it->second.spec.kind != VJ_WORKFLOW_OPERATION_PARALLEL &&
             operation_it->second.spec.kind != VJ_WORKFLOW_OPERATION_JOIN) ||
            parallel_scope.children.empty()) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
        for (const ParallelChild& child : parallel_scope.children) {
            for (const Frame& frame : child.frames) {
                const auto block_it = runtime->blocks.find(frame.block_id);
                if (block_it == runtime->blocks.end() ||
                    frame.next_operation_index > block_it->second.operations.size()) {
                    vj_workflow_runtime_destroy(runtime);
                    return nullptr;
                }
            }
        }
    }
    runtime->parallel_scopes = snapshot->parallel_scopes;
    for (const ForEachScope& for_each_scope : snapshot->for_each_scopes) {
        const auto operation_it = runtime->operations.find(for_each_scope.operation_id);
        if (operation_it == runtime->operations.end() ||
            operation_it->second.spec.kind != VJ_WORKFLOW_OPERATION_FOR_EACH ||
            for_each_scope.body_block_id == VJ_WORKFLOW_INVALID_ID ||
            for_each_scope.children.empty() ||
            for_each_scope.next_item_index > for_each_scope.item_count) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
        for (const ParallelChild& child : for_each_scope.children) {
            for (const Frame& frame : child.frames) {
                const auto block_it = runtime->blocks.find(frame.block_id);
                if (block_it == runtime->blocks.end() ||
                    frame.next_operation_index > block_it->second.operations.size()) {
                    vj_workflow_runtime_destroy(runtime);
                    return nullptr;
                }
            }
        }
    }
    runtime->for_each_scopes = snapshot->for_each_scopes;
    runtime->retry_scopes.push_back(snapshot->retry_scope);
    runtime->try_scopes = snapshot->try_scopes;
    runtime->timeout_scopes = snapshot->timeout_scopes;
    runtime->pending_suspensions = snapshot->pending_suspensions;
    for (const CompensationEntry& entry : snapshot->compensations) {
        if (entry.block_id == VJ_WORKFLOW_INVALID_ID ||
            entry.operation_id == VJ_WORKFLOW_INVALID_ID ||
            !runtime->blocks.contains(entry.block_id) ||
            block_requires_child_suspension(runtime, entry.block_id)) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
    }
    runtime->compensations = snapshot->compensations;
    {
        std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
        for (const auto& [operation_id, value] : snapshot->operation_results) {
            if (operation_id == VJ_WORKFLOW_INVALID_ID ||
                !runtime->operations.contains(operation_id)) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
            MapResultValue copied;
            if (!snapshot_value_copy(value, &copied) ||
                !runtime->operation_results.emplace(operation_id, std::move(copied)).second) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
            snapshot_value_rebind(&runtime->operation_results.at(operation_id));
        }
    }
    runtime->next_suspension_id = snapshot->next_suspension_id;
    runtime->status.store(VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowRetrySnapshot* verification = vj_workflow_runtime_snapshot_retry(runtime);
    if (verification == nullptr) { vj_workflow_runtime_destroy(runtime); return nullptr; }
    vj_workflow_retry_snapshot_destroy(verification);
    return runtime;
}

size_t vj_workflow_retry_snapshot_serialized_size(const VjWorkflowRetrySnapshot* snapshot) {
    if (snapshot == nullptr || snapshot->root_frames.empty()) return 0;
    const size_t header = sizeof(uint32_t) + (21 * sizeof(uint64_t));
    const size_t frame_size = 4 * sizeof(uint64_t);
    const size_t parallel_scope_header = 2 * sizeof(uint64_t);
    const size_t for_each_scope_header = 5 * sizeof(uint64_t);
    size_t size = header;
    if (snapshot->root_frames.size() > (SIZE_MAX - size) / frame_size) return 0;
    size += snapshot->root_frames.size() * frame_size;
    const size_t child_frame_count = snapshot->retry_scope.children.empty() ? 0 :
        snapshot->retry_scope.children.front().frames.size();
    if (child_frame_count > (SIZE_MAX - size) / frame_size) return 0;
    size += child_frame_count * frame_size;
    const size_t pending_size = 6 * sizeof(uint64_t);
    if (snapshot->pending_suspensions.size() > (SIZE_MAX - size) / pending_size) return 0;
    size += snapshot->pending_suspensions.size() * pending_size;
    const size_t try_scope_size = 9 * sizeof(uint64_t);
    if (snapshot->try_scopes.size() > (SIZE_MAX - size) / try_scope_size) return 0;
    size += snapshot->try_scopes.size() * try_scope_size;
    const size_t timeout_scope_size = 7 * sizeof(uint64_t);
    if (snapshot->timeout_scopes.size() > (SIZE_MAX - size) / timeout_scope_size) return 0;
    size += snapshot->timeout_scopes.size() * timeout_scope_size;
    const size_t compensation_size = 4 * sizeof(uint64_t);
    if (snapshot->compensations.size() > (SIZE_MAX - size) / compensation_size) return 0;
    size += snapshot->compensations.size() * compensation_size;
    size_t result_size = 0;
    for (const auto& [operation_id, value] : snapshot->operation_results) {
        (void)operation_id;
        const size_t value_size = snapshot_value_size(value);
        if (value_size == 0 || result_size > SIZE_MAX - sizeof(uint64_t) - value_size) return 0;
        result_size += sizeof(uint64_t) + value_size;
    }
    for (const ParallelScope& scope : snapshot->parallel_scopes) {
        if (size > SIZE_MAX - parallel_scope_header) return 0;
        size += parallel_scope_header;
        for (const ParallelChild& child : scope.children) {
            if (child.frames.size() > (SIZE_MAX - size - sizeof(uint64_t)) / frame_size) return 0;
            size += sizeof(uint64_t) + child.frames.size() * frame_size;
        }
    }
    for (const ForEachScope& scope : snapshot->for_each_scopes) {
        if (size > SIZE_MAX - for_each_scope_header) return 0;
        size += for_each_scope_header;
        for (const ParallelChild& child : scope.children) {
            if (child.frames.size() > (SIZE_MAX - size - sizeof(uint64_t)) / frame_size) return 0;
            size += sizeof(uint64_t) + child.frames.size() * frame_size;
        }
    }
    if (size > SIZE_MAX - result_size) return 0;
    size += result_size;
    return size;
}

bool vj_workflow_retry_snapshot_serialize(const VjWorkflowRetrySnapshot* snapshot,
                                          uint8_t* out_data, size_t out_size) {
    const size_t size = vj_workflow_retry_snapshot_serialized_size(snapshot);
    if (size == 0 || out_data == nullptr || out_size != size) return false;
    uint8_t* cursor = out_data;
    const auto u32 = [&cursor](uint32_t value) { std::memcpy(cursor, &value, sizeof(value)); cursor += sizeof(value); };
    const auto u64 = [&cursor](uint64_t value) { std::memcpy(cursor, &value, sizeof(value)); cursor += sizeof(value); };
    u32(10); u64(snapshot->retry_scope.operation_id); u64(snapshot->retry_scope.body_block_id);
    u64(snapshot->retry_scope.parent_frame_depth); u64(snapshot->retry_scope.attempt);
    u64(snapshot->retry_scope.max_attempts); u64(snapshot->root_frames.size());
    u64(snapshot->next_suspension_id); u64(snapshot->retry_scope.children.size());
    const size_t child_frame_count = snapshot->retry_scope.children.empty() ? 0 :
        snapshot->retry_scope.children.front().frames.size();
    u64(child_frame_count); u64(snapshot->pending_suspensions.size()); u64(snapshot->try_scopes.size());
    u64(snapshot->timeout_scopes.size()); u64(snapshot->compensations.size());
    u64(static_cast<uint64_t>(snapshot->retry_scope.owner));
    u64(snapshot->retry_scope.owner_operation_id);
    u64(snapshot->retry_scope.owner_child_index);
    u64(snapshot->retry_scope.parallel_scope_depth);
    u64(snapshot->retry_scope.for_each_scope_depth);
    u64(snapshot->parallel_scopes.size());
    u64(snapshot->for_each_scopes.size());
    u64(snapshot->operation_results.size());
    for (const Frame& frame : snapshot->root_frames) {
        u64(frame.block_id); u64(frame.next_operation_index); u64(frame.execution_context.iteration_index);
        u64(frame.execution_context.has_iteration ? 1 : 0);
    }
    if (!snapshot->retry_scope.children.empty()) {
        for (const Frame& frame : snapshot->retry_scope.children.front().frames) {
            u64(frame.block_id); u64(frame.next_operation_index); u64(frame.execution_context.iteration_index);
            u64(frame.execution_context.has_iteration ? 1 : 0);
        }
    }
    for (const PendingSuspension& pending : snapshot->pending_suspensions) {
        u64(static_cast<uint64_t>(pending.suspension.kind)); u64(pending.suspension.operation_id);
        u64(pending.suspension.suspension_id); u64(static_cast<uint64_t>(pending.owner));
        u64(pending.parallel_operation_id); u64(pending.child_index);
    }
    for (const TryScope& try_scope : snapshot->try_scopes) {
        u64(static_cast<uint64_t>(try_scope.owner)); u64(try_scope.owner_operation_id);
        u64(try_scope.child_index); u64(try_scope.parent_frame_depth); u64(try_scope.active_frame_depth);
        u64(try_scope.catch_block_id); u64(try_scope.finally_block_id);
        u64(static_cast<uint64_t>(try_scope.phase)); u64(try_scope.propagate_failure ? 1 : 0);
    }
    for (const TimeoutScope& timeout_scope : snapshot->timeout_scopes) {
        u64(static_cast<uint64_t>(timeout_scope.owner)); u64(timeout_scope.owner_operation_id);
        u64(timeout_scope.child_index); u64(timeout_scope.operation_id);
        u64(timeout_scope.parent_frame_depth); u64(timeout_scope.body_frame_depth);
        u64(timeout_scope.timeout_block_id);
    }
    for (const CompensationEntry& entry : snapshot->compensations) {
        u64(entry.block_id); u64(entry.execution_context.iteration_index);
        u64(entry.execution_context.has_iteration ? 1 : 0); u64(entry.operation_id);
    }
    for (const ParallelScope& scope : snapshot->parallel_scopes) {
        u64(scope.operation_id);
        u64(scope.children.size());
        for (const ParallelChild& child : scope.children) {
            u64(child.frames.size());
            for (const Frame& frame : child.frames) {
                u64(frame.block_id); u64(frame.next_operation_index);
                u64(frame.execution_context.iteration_index);
                u64(frame.execution_context.has_iteration ? 1 : 0);
            }
        }
    }
    for (const ForEachScope& scope : snapshot->for_each_scopes) {
        u64(scope.operation_id); u64(scope.body_block_id); u64(scope.item_count);
        u64(scope.next_item_index); u64(scope.children.size());
        for (const ParallelChild& child : scope.children) {
            u64(child.frames.size());
            for (const Frame& frame : child.frames) {
                u64(frame.block_id); u64(frame.next_operation_index);
                u64(frame.execution_context.iteration_index);
                u64(frame.execution_context.has_iteration ? 1 : 0);
            }
        }
    }
    std::vector<VjWorkflowOperationId> operation_ids;
    operation_ids.reserve(snapshot->operation_results.size());
    for (const auto& [operation_id, value] : snapshot->operation_results) {
        (void)value;
        operation_ids.push_back(operation_id);
    }
    std::sort(operation_ids.begin(), operation_ids.end());
    for (const VjWorkflowOperationId operation_id : operation_ids) {
        u64(operation_id);
        snapshot_write_value(&cursor, snapshot->operation_results.at(operation_id));
    }
    return cursor == out_data + out_size;
}

VjWorkflowRetrySnapshot* vj_workflow_retry_snapshot_deserialize(const uint8_t* data, size_t size) {
    if (data == nullptr || size < sizeof(uint32_t) + (6 * sizeof(uint64_t))) {
        return nullptr;
    }
    const uint8_t* cursor = data;
    const uint8_t* const end = data + size;
    const auto read32 = [&cursor, end](uint32_t* value) { if (static_cast<size_t>(end - cursor) < sizeof(*value)) return false; std::memcpy(value, cursor, sizeof(*value)); cursor += sizeof(*value); return true; };
    const auto read64 = [&cursor, end](uint64_t* value) { if (static_cast<size_t>(end - cursor) < sizeof(*value)) return false; std::memcpy(value, cursor, sizeof(*value)); cursor += sizeof(*value); return true; };
    uint32_t version = 0;
    uint64_t operation = 0;
    uint64_t body = 0;
    uint64_t parent = 0;
    uint64_t attempt = 0;
    uint64_t maximum = 0;
    uint64_t root_frame_count = 0;
    uint64_t next_suspension_id = 1;
    uint64_t child_count = 0;
    uint64_t child_frame_count = 0;
    uint64_t pending_count = 0;
    uint64_t try_scope_count = 0;
    uint64_t timeout_scope_count = 0;
    uint64_t compensation_count = 0;
    uint64_t owner = static_cast<uint64_t>(SuspensionOwner::ROOT);
    uint64_t owner_operation = VJ_WORKFLOW_INVALID_ID;
    uint64_t owner_child = 0;
    uint64_t parallel_depth = 0;
    uint64_t for_each_depth = 0;
    uint64_t parallel_scope_count = 0;
    uint64_t for_each_scope_count = 0;
    uint64_t result_count = 0;
    if (!read32(&version) || (version != 1 && version != 3 && version != 4 && version != 5 && version != 6 && version != 7 && version != 8 && version != 9 && version != 10) || !read64(&operation) || !read64(&body) ||
        !read64(&parent) || !read64(&attempt) || !read64(&maximum) || !read64(&root_frame_count) ||
        (version >= 3 && (!read64(&next_suspension_id) || !read64(&child_count) ||
                          !read64(&child_frame_count) || !read64(&pending_count))) ||
        (version >= 4 && !read64(&try_scope_count)) ||
        (version >= 5 && !read64(&timeout_scope_count)) ||
        (version >= 6 && version < 7 && !read64(&compensation_count)) ||
        (version >= 7 && (!read64(&compensation_count) || !read64(&owner) ||
                          !read64(&owner_operation) || !read64(&owner_child) ||
                          !read64(&parallel_depth) || !read64(&for_each_depth) ||
                          !read64(&parallel_scope_count))) ||
        ((version == 8 || version == 9 || version == 10) && !read64(&for_each_scope_count)) ||
        (version >= 10 && !read64(&result_count)) ||
        operation == VJ_WORKFLOW_INVALID_ID || body == VJ_WORKFLOW_INVALID_ID || attempt == 0 ||
        attempt >= maximum || parent > SIZE_MAX || root_frame_count == 0 || root_frame_count > SIZE_MAX ||
        next_suspension_id == 0 || child_count > 1 || child_frame_count > SIZE_MAX || pending_count > SIZE_MAX ||
        try_scope_count > SIZE_MAX || timeout_scope_count > SIZE_MAX || compensation_count > SIZE_MAX ||
        owner > static_cast<uint64_t>(SuspensionOwner::RETRY) ||
        (version == 7 && owner != static_cast<uint64_t>(SuspensionOwner::ROOT) &&
         owner_operation == VJ_WORKFLOW_INVALID_ID) ||
        owner_child > SIZE_MAX || parallel_depth > SIZE_MAX || for_each_depth > SIZE_MAX ||
        parallel_scope_count > SIZE_MAX ||
        for_each_scope_count > SIZE_MAX || result_count > SIZE_MAX ||
        (child_count == 0 && (child_frame_count != 0 || pending_count != 0)) ||
        (child_count == 1 && (child_frame_count == 0 || pending_count == 0))) return nullptr;
    auto* snapshot = new (std::nothrow) VjWorkflowRetrySnapshot{};
    if (snapshot == nullptr) return nullptr;
    snapshot->retry_scope = RetryScope{static_cast<SuspensionOwner>(owner),
        static_cast<VjWorkflowOperationId>(owner_operation), static_cast<size_t>(owner_child),
        static_cast<size_t>(parallel_depth), static_cast<size_t>(for_each_depth),
        static_cast<VjWorkflowOperationId>(operation), static_cast<VjWorkflowBlockId>(body),
        static_cast<size_t>(parent), attempt, maximum, {}};
    snapshot->next_suspension_id = next_suspension_id;
    snapshot->root_frames.resize(static_cast<size_t>(root_frame_count));
    const auto read_frame = [&read64](Frame* frame) {
        uint64_t index = 0;
        uint64_t has_iteration = 0;
        return read64(&frame->block_id) && read64(&index) && read64(&frame->execution_context.iteration_index) &&
            read64(&has_iteration) && index <= SIZE_MAX && has_iteration <= 1 &&
            ((frame->next_operation_index = static_cast<size_t>(index)),
             (frame->execution_context.has_iteration = has_iteration != 0), true);
    };
    for (Frame& frame : snapshot->root_frames) {
        if (!read_frame(&frame)) { delete snapshot; return nullptr; }
    }
    if (child_count == 1) {
        snapshot->retry_scope.children.resize(1);
        std::vector<Frame>& child_frames = snapshot->retry_scope.children.front().frames;
        child_frames.resize(static_cast<size_t>(child_frame_count));
        for (Frame& frame : child_frames) {
            if (!read_frame(&frame)) { delete snapshot; return nullptr; }
        }
    }
    snapshot->pending_suspensions.resize(static_cast<size_t>(pending_count));
    if (!read_retry_pending_suspensions(read64, snapshot->pending_suspensions, operation, version)) {
        delete snapshot;
        return nullptr;
    }
    snapshot->try_scopes.resize(static_cast<size_t>(try_scope_count));
    const size_t child_frame_count_value = snapshot->retry_scope.children.empty() ? 0 :
        snapshot->retry_scope.children.front().frames.size();
    if (!read_retry_try_scopes(read64, snapshot->try_scopes, operation, child_frame_count_value)) {
        delete snapshot;
        return nullptr;
    }
    snapshot->timeout_scopes.resize(static_cast<size_t>(timeout_scope_count));
    for (TimeoutScope& timeout_scope : snapshot->timeout_scopes) {
        uint64_t owner = 0;
        uint64_t owner_operation = 0;
        uint64_t child_index = 0;
        uint64_t operation_id = 0;
        uint64_t parent_depth = 0;
        uint64_t body_depth = 0;
        uint64_t timeout_block = 0;
        if (!read64(&owner) || !read64(&owner_operation) || !read64(&child_index) ||
            !read64(&operation_id) || !read64(&parent_depth) || !read64(&body_depth) ||
            !read64(&timeout_block) || owner != static_cast<uint64_t>(SuspensionOwner::RETRY) ||
            owner_operation != operation || child_index != 0 || operation_id == VJ_WORKFLOW_INVALID_ID ||
            timeout_block == VJ_WORKFLOW_INVALID_ID || parent_depth > SIZE_MAX || body_depth > SIZE_MAX ||
            snapshot->retry_scope.children.size() != 1 ||
            parent_depth >= snapshot->retry_scope.children.front().frames.size() ||
            body_depth >= snapshot->retry_scope.children.front().frames.size() || body_depth <= parent_depth) {
            delete snapshot; return nullptr;
        }
        timeout_scope = TimeoutScope{SuspensionOwner::RETRY,
            static_cast<VjWorkflowOperationId>(owner_operation), 0,
            static_cast<VjWorkflowOperationId>(operation_id), static_cast<size_t>(parent_depth),
            static_cast<size_t>(body_depth), static_cast<VjWorkflowBlockId>(timeout_block)};
    }
    snapshot->compensations.resize(static_cast<size_t>(compensation_count));
    for (CompensationEntry& entry : snapshot->compensations) {
        uint64_t block_id = 0;
        uint64_t iteration = 0;
        uint64_t has_iteration = 0;
        uint64_t operation_id = 0;
        if (!read64(&block_id) || !read64(&iteration) || !read64(&has_iteration) ||
            !read64(&operation_id) || block_id == VJ_WORKFLOW_INVALID_ID ||
            has_iteration > 1 || operation_id == VJ_WORKFLOW_INVALID_ID) {
            delete snapshot; return nullptr;
        }
        entry = CompensationEntry{static_cast<VjWorkflowBlockId>(block_id),
            VjWorkflowExecutionContext{iteration, has_iteration != 0},
            static_cast<VjWorkflowOperationId>(operation_id)};
    }
    if (version == 7) {
        snapshot->parallel_scopes.resize(static_cast<size_t>(parallel_scope_count));
        const auto read_nested_frame = [&read64](Frame* frame) {
            uint64_t index = 0;
            uint64_t has_iteration = 0;
            if (!read64(&frame->block_id) || !read64(&index) ||
                !read64(&frame->execution_context.iteration_index) || !read64(&has_iteration) ||
                frame->block_id == VJ_WORKFLOW_INVALID_ID || index > SIZE_MAX || has_iteration > 1) {
                return false;
            }
            frame->next_operation_index = static_cast<size_t>(index);
            frame->execution_context.has_iteration = has_iteration != 0;
            return true;
        };
        if (!read_retry_parallel_scopes(read64, read_nested_frame, snapshot->parallel_scopes)) {
            delete snapshot;
            return nullptr;
        }
    }
    if (version == 8 || version == 9 || version == 10) {
        snapshot->parallel_scopes.resize(static_cast<size_t>(parallel_scope_count));
        const auto read_nested_frame = [&read64](Frame* frame) {
            uint64_t index = 0;
            uint64_t has_iteration = 0;
            if (!read64(&frame->block_id) || !read64(&index) ||
                !read64(&frame->execution_context.iteration_index) || !read64(&has_iteration) ||
                frame->block_id == VJ_WORKFLOW_INVALID_ID || index > SIZE_MAX || has_iteration > 1) {
                return false;
            }
            frame->next_operation_index = static_cast<size_t>(index);
            frame->execution_context.has_iteration = has_iteration != 0;
            return true;
        };
        if (!read_retry_parallel_scopes(read64, read_nested_frame, snapshot->parallel_scopes)) {
            delete snapshot;
            return nullptr;
        }
        snapshot->for_each_scopes.resize(static_cast<size_t>(for_each_scope_count));
        if (!read_retry_for_each_scopes(read64, read_nested_frame, snapshot->for_each_scopes)) {
            delete snapshot;
            return nullptr;
        }
    }
    if (version >= 10) {
        for (uint64_t index = 0; index < result_count; ++index) {
            uint64_t operation_id = 0;
            MapResultValue value;
            if (!read64(&operation_id) || operation_id == VJ_WORKFLOW_INVALID_ID ||
                !snapshot_read_value(&cursor, end, &value) ||
                !snapshot->operation_results.emplace(
                    static_cast<VjWorkflowOperationId>(operation_id), std::move(value)).second) {
                delete snapshot;
                return nullptr;
            }
            snapshot_value_rebind(&snapshot->operation_results.at(
                static_cast<VjWorkflowOperationId>(operation_id)));
        }
    }
    bool invalid_parent = snapshot->retry_scope.owner == SuspensionOwner::ROOT &&
        snapshot->retry_scope.parent_frame_depth >= snapshot->root_frames.size();
    if (snapshot->retry_scope.owner == SuspensionOwner::PARALLEL) {
        invalid_parent = snapshot->parallel_scopes.size() != 1 ||
            snapshot->retry_scope.parallel_scope_depth != 1 ||
            snapshot->retry_scope.for_each_scope_depth != snapshot->for_each_scopes.size() ||
            snapshot->retry_scope.owner_operation_id != snapshot->parallel_scopes.front().operation_id ||
            snapshot->retry_scope.owner_child_index >= snapshot->parallel_scopes.front().children.size() ||
            snapshot->retry_scope.parent_frame_depth >=
              snapshot->parallel_scopes.front().children[snapshot->retry_scope.owner_child_index].frames.size();
    }
    if (snapshot->retry_scope.owner == SuspensionOwner::FOR_EACH) {
        invalid_parent = snapshot->for_each_scopes.size() != 1 ||
            snapshot->retry_scope.for_each_scope_depth != 1 ||
            snapshot->retry_scope.parallel_scope_depth != snapshot->parallel_scopes.size() ||
            snapshot->retry_scope.owner_operation_id != snapshot->for_each_scopes.front().operation_id ||
            snapshot->retry_scope.owner_child_index >= snapshot->for_each_scopes.front().children.size() ||
            snapshot->retry_scope.parent_frame_depth >=
                snapshot->for_each_scopes.front().children[snapshot->retry_scope.owner_child_index].frames.size();
    }
    if ((!snapshot->try_scopes.empty() &&
         (snapshot->retry_scope.children.size() != 1 || snapshot->retry_scope.children.front().frames.empty())) ||
        cursor != end || invalid_parent ||
        (snapshot->retry_scope.owner != SuspensionOwner::ROOT &&
         snapshot->retry_scope.owner != SuspensionOwner::PARALLEL &&
         snapshot->retry_scope.owner != SuspensionOwner::FOR_EACH)) {
        delete snapshot; return nullptr;
    }
    return snapshot;
}

bool vj_workflow_retry_snapshot_state(
    const VjWorkflowRetrySnapshot* snapshot, VjWorkflowRetrySnapshotState* out_state) {
    if (snapshot == nullptr || out_state == nullptr) return false;
    *out_state = VjWorkflowRetrySnapshotState{snapshot->retry_scope.operation_id,
        snapshot->retry_scope.attempt, snapshot->retry_scope.max_attempts};
    return true;
}

bool vj_workflow_runtime_resume(VjWorkflowRuntime* runtime, VjWorkflowOperationId operation_id) {
    if (runtime == nullptr || runtime->status.load() != VJ_WORKFLOW_RUNTIME_SUSPENDED) {
        return false;
    }
    uint64_t suspension_id = 0;
    for (const PendingSuspension& pending : runtime->pending_suspensions) {
        if (pending.suspension.operation_id != operation_id) {
            continue;
        }
        if (suspension_id != 0) {
            return false;
        }
        suspension_id = pending.suspension.suspension_id;
    }
    return suspension_id != 0 && vj_workflow_runtime_resume_suspension(runtime, suspension_id);
}

bool vj_workflow_runtime_expire_timeout(VjWorkflowRuntime* runtime,
                                        VjWorkflowOperationId operation_id) {
    if (runtime == nullptr || runtime->status.load() != VJ_WORKFLOW_RUNTIME_SUSPENDED) {
        return false;
    }
    size_t scope_index = runtime->timeout_scopes.size();
    for (size_t index = runtime->timeout_scopes.size(); index > 0; --index) {
        if (runtime->timeout_scopes[index - 1].operation_id == operation_id) {
            scope_index = index - 1;
            break;
        }
    }
    if (scope_index == runtime->timeout_scopes.size()) {
        return false;
    }
    const TimeoutScope scope = runtime->timeout_scopes[scope_index];
    if (scope.owner != SuspensionOwner::ROOT) {
        std::vector<ParallelChild>* children = nullptr;
        if (scope.owner == SuspensionOwner::PARALLEL) {
            const auto parallel_it = std::find_if(runtime->parallel_scopes.begin(), runtime->parallel_scopes.end(),
                                                  [&scope](const ParallelScope& candidate) {
                                                      return candidate.operation_id == scope.owner_operation_id;
                                                  });
            if (parallel_it != runtime->parallel_scopes.end()) children = &parallel_it->children;
        } else if (scope.owner == SuspensionOwner::FOR_EACH) {
            const auto for_each_it = std::find_if(runtime->for_each_scopes.begin(), runtime->for_each_scopes.end(),
                                                  [&scope](const ForEachScope& candidate) {
                                                      return candidate.operation_id == scope.owner_operation_id;
                                                  });
            if (for_each_it != runtime->for_each_scopes.end()) children = &for_each_it->children;
        } else if (scope.owner == SuspensionOwner::RETRY) {
            const auto retry_it = std::find_if(runtime->retry_scopes.begin(), runtime->retry_scopes.end(),
                                               [&scope](const RetryScope& candidate) {
                                                   return candidate.operation_id == scope.owner_operation_id;
                                               });
            if (retry_it != runtime->retry_scopes.end()) children = &retry_it->children;
        }
        if (children == nullptr || scope.child_index >= children->size() ||
            (*children)[scope.child_index].frames.size() <= scope.parent_frame_depth) {
            return false;
        }
        auto& pending = runtime->pending_suspensions;
        for (auto it = pending.begin(); it != pending.end();) {
            if (it->owner != scope.owner || it->parallel_operation_id != scope.owner_operation_id ||
                it->child_index != scope.child_index) {
                ++it;
                continue;
            }
            const auto operation_it = runtime->operations.find(it->suspension.operation_id);
            const VjWorkflowOperationKind operation_kind = operation_it == runtime->operations.end()
                ? VJ_WORKFLOW_OPERATION_INVALID : operation_it->second.spec.kind;
            if ((operation_kind == VJ_WORKFLOW_OPERATION_DELAY ||
                 operation_kind == VJ_WORKFLOW_OPERATION_TIMER) &&
                runtime->callbacks.cancel_timer != nullptr) {
                runtime->callbacks.cancel_timer(runtime->callbacks.context,
                                                it->suspension.operation_id);
            } else if (it->suspension.kind == VJ_WORKFLOW_SUSPENSION_WAIT && runtime->callbacks.cancel_wait != nullptr) {
                runtime->callbacks.cancel_wait(runtime->callbacks.context, it->suspension.operation_id);
            } else if (it->suspension.kind == VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT &&
                       runtime->callbacks.cancel_event != nullptr) {
                runtime->callbacks.cancel_event(runtime->callbacks.context, it->suspension.operation_id);
            }
            it = pending.erase(it);
        }
        ParallelChild& child = (*children)[scope.child_index];
        const VjWorkflowExecutionContext context = child.frames[scope.parent_frame_depth].execution_context;
        runtime->timeout_scopes.erase(runtime->timeout_scopes.begin() +
                                      static_cast<ptrdiff_t>(scope_index));
        child.frames.resize(scope.parent_frame_depth + 1);
        child.frames.push_back(Frame{scope.timeout_block_id, 0, context});
        runtime->status.store(VJ_WORKFLOW_RUNTIME_RUNNING);
        if (!advance_frames(runtime)) fail_workflow(runtime);
        return true;
    }
    if (runtime->frames.size() <= scope.parent_frame_depth) {
        return false;
    }
    cancel_pending_suspension(runtime);
    for (size_t index = runtime->timeout_scopes.size(); index > scope_index + 1; --index) {
        if (runtime->callbacks.cancel_timeout != nullptr) {
            runtime->callbacks.cancel_timeout(runtime->callbacks.context,
                                              runtime->timeout_scopes[index - 1].operation_id);
        }
    }
    runtime->timeout_scopes.erase(runtime->timeout_scopes.begin() + static_cast<ptrdiff_t>(scope_index),
                                  runtime->timeout_scopes.end());
    runtime->frames.resize(scope.parent_frame_depth + 1);
    runtime->frames.push_back(Frame{scope.timeout_block_id, 0, runtime->frames.back().execution_context});
    runtime->status.store(VJ_WORKFLOW_RUNTIME_RUNNING);
    if (!advance_frames(runtime)) {
        fail_workflow(runtime);
    }
    return true;
}

bool vj_workflow_runtime_cancel(VjWorkflowRuntime* runtime) {
    if (runtime == nullptr ||
        (runtime->status.load() != VJ_WORKFLOW_RUNTIME_RUNNING &&
         runtime->status.load() != VJ_WORKFLOW_RUNTIME_SUSPENDED)) {
        return false;
    }
    cancel_execution(runtime);
    return true;
}

bool vj_workflow_runtime_snapshot_root_suspension(
    const VjWorkflowRuntime* runtime, VjWorkflowRuntimeSnapshot* out_snapshot) {
    if (runtime == nullptr || out_snapshot == nullptr ||
        runtime->status.load() != VJ_WORKFLOW_RUNTIME_SUSPENDED ||
        runtime->frames.size() != 1 || runtime->pending_suspensions.size() != 1 ||
        !runtime->timeout_scopes.empty() || !runtime->parallel_scopes.empty() ||
        !runtime->for_each_scopes.empty() ||
        !runtime->selected_choices.empty() || !runtime->selected_races.empty()) {
        return false;
    }
    const PendingSuspension& pending = runtime->pending_suspensions.front();
    const Frame& frame = runtime->frames.front();
    const auto block_it = runtime->blocks.find(frame.block_id);
    if (pending.owner != SuspensionOwner::ROOT || block_it == runtime->blocks.end() ||
        (pending.suspension.kind != VJ_WORKFLOW_SUSPENSION_WAIT &&
         pending.suspension.kind != VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT) ||
        frame.next_operation_index >= block_it->second.operations.size() ||
        block_it->second.operations[frame.next_operation_index] != pending.suspension.operation_id) {
        return false;
    }
    *out_snapshot = VjWorkflowRuntimeSnapshot{
        VJ_WORKFLOW_RUNTIME_SNAPSHOT_ABI_VERSION, frame.block_id,
        static_cast<uint64_t>(frame.next_operation_index), frame.execution_context, pending.suspension};
    return true;
}

VjWorkflowRuntime* vj_workflow_runtime_restore_root_suspension(
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks,
    const VjWorkflowRuntimeSnapshot* snapshot) {
    if (snapshot == nullptr || snapshot->abi_version != VJ_WORKFLOW_RUNTIME_SNAPSHOT_ABI_VERSION ||
        snapshot->pending_suspension.suspension_id == 0 ||
        snapshot->pending_suspension.operation_id == VJ_WORKFLOW_INVALID_ID ||
        (snapshot->pending_suspension.kind != VJ_WORKFLOW_SUSPENSION_WAIT &&
         snapshot->pending_suspension.kind != VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT)) {
        return nullptr;
    }
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, callbacks);
    if (runtime == nullptr) {
        return nullptr;
    }
    const auto block_it = runtime->blocks.find(snapshot->block_id);
    if (block_it == runtime->blocks.end() ||
        snapshot->next_operation_index >= block_it->second.operations.size() ||
        block_it->second.operations[snapshot->next_operation_index] !=
            snapshot->pending_suspension.operation_id) {
        vj_workflow_runtime_destroy(runtime);
        return nullptr;
    }
    runtime->frames.push_back(Frame{snapshot->block_id,
                                    static_cast<size_t>(snapshot->next_operation_index),
                                    snapshot->execution_context});
    runtime->pending_suspensions.push_back(PendingSuspension{
        snapshot->pending_suspension, SuspensionOwner::ROOT, VJ_WORKFLOW_INVALID_ID, 0});
    runtime->next_suspension_id = snapshot->pending_suspension.suspension_id + 1;
    runtime->status.store(VJ_WORKFLOW_RUNTIME_SUSPENDED);
    return runtime;
}

VjWorkflowTrySnapshot* vj_workflow_runtime_snapshot_try_suspension(
    const VjWorkflowRuntime* runtime) {
    if (runtime == nullptr || runtime->status.load() != VJ_WORKFLOW_RUNTIME_SUSPENDED ||
        runtime->frames.empty() || runtime->pending_suspensions.empty() ||
        runtime->try_scopes.empty() || !runtime->timeout_scopes.empty() ||
        !runtime->parallel_scopes.empty() || !runtime->for_each_scopes.empty() ||
        !runtime->retry_scopes.empty() || !runtime->map_scopes.empty() ||
        !runtime->selected_choices.empty() ||
        !runtime->selected_races.empty()) {
        return nullptr;
    }
    auto* snapshot = new (std::nothrow) VjWorkflowTrySnapshot{};
    if (snapshot == nullptr) return nullptr;
    snapshot->frames = runtime->frames;
    for (const Frame& frame : snapshot->frames) {
        const auto block_it = runtime->blocks.find(frame.block_id);
        if (frame.block_id == VJ_WORKFLOW_INVALID_ID || block_it == runtime->blocks.end() ||
            frame.next_operation_index > block_it->second.operations.size()) {
            delete snapshot;
            return nullptr;
        }
    }
    for (const TryScope& scope : runtime->try_scopes) {
        if (scope.owner != SuspensionOwner::ROOT ||
            scope.owner_operation_id == VJ_WORKFLOW_INVALID_ID ||
            scope.parent_frame_depth >= snapshot->frames.size() ||
            scope.active_frame_depth >= snapshot->frames.size() ||
            scope.active_frame_depth <= scope.parent_frame_depth ||
            (scope.phase != TryPhase::BODY && scope.phase != TryPhase::CATCH &&
             scope.phase != TryPhase::FINALLY) ||
            (scope.catch_block_id == VJ_WORKFLOW_INVALID_ID &&
             scope.finally_block_id == VJ_WORKFLOW_INVALID_ID)) {
            delete snapshot;
            return nullptr;
        }
        snapshot->try_scopes.push_back(scope);
    }
    snapshot->pending_suspensions.reserve(runtime->pending_suspensions.size());
    for (const PendingSuspension& pending : runtime->pending_suspensions) {
        if (pending.owner != SuspensionOwner::ROOT ||
            pending.suspension.operation_id == VJ_WORKFLOW_INVALID_ID ||
            pending.suspension.suspension_id == 0 ||
            (pending.suspension.kind != VJ_WORKFLOW_SUSPENSION_WAIT &&
             pending.suspension.kind != VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT)) {
            delete snapshot;
            return nullptr;
        }
        snapshot->pending_suspensions.push_back(pending.suspension);
    }
    snapshot->next_suspension_id = runtime->next_suspension_id;
    if (snapshot->next_suspension_id == 0) {
        delete snapshot;
        return nullptr;
    }
    return snapshot;
}

void vj_workflow_try_snapshot_destroy(VjWorkflowTrySnapshot* snapshot) {
    delete snapshot;
}

VjWorkflowRuntime* vj_workflow_runtime_restore_try_suspension(
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks,
    const VjWorkflowTrySnapshot* snapshot) {
    if (workflow == nullptr || snapshot == nullptr || snapshot->frames.empty() ||
        snapshot->try_scopes.empty() || snapshot->pending_suspensions.empty() ||
        snapshot->next_suspension_id == 0) return nullptr;
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, callbacks);
    if (runtime == nullptr) return nullptr;
    for (const Frame& frame : snapshot->frames) {
        const auto block_it = runtime->blocks.find(frame.block_id);
        if (frame.block_id == VJ_WORKFLOW_INVALID_ID || block_it == runtime->blocks.end() ||
            frame.next_operation_index > block_it->second.operations.size()) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
    }
    runtime->frames = snapshot->frames;
    for (const TryScope& scope : snapshot->try_scopes) {
        const auto operation_it = runtime->operations.find(scope.owner_operation_id);
        if (scope.owner != SuspensionOwner::ROOT ||
            operation_it == runtime->operations.end() ||
            operation_it->second.spec.kind != VJ_WORKFLOW_OPERATION_TRY ||
            scope.parent_frame_depth >= runtime->frames.size() ||
            scope.active_frame_depth >= runtime->frames.size() ||
            scope.active_frame_depth <= scope.parent_frame_depth ||
            (scope.phase != TryPhase::BODY && scope.phase != TryPhase::CATCH &&
             scope.phase != TryPhase::FINALLY) ||
            (scope.catch_block_id == VJ_WORKFLOW_INVALID_ID &&
             scope.finally_block_id == VJ_WORKFLOW_INVALID_ID) ||
            (scope.catch_block_id != VJ_WORKFLOW_INVALID_ID &&
             !runtime->blocks.contains(scope.catch_block_id)) ||
            (scope.finally_block_id != VJ_WORKFLOW_INVALID_ID &&
             !runtime->blocks.contains(scope.finally_block_id))) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
        runtime->try_scopes.push_back(scope);
    }
    uint64_t max_suspension_id = 0;
    for (const VjWorkflowPendingSuspension& pending : snapshot->pending_suspensions) {
        if (pending.operation_id == VJ_WORKFLOW_INVALID_ID || pending.suspension_id == 0 ||
            (pending.kind != VJ_WORKFLOW_SUSPENSION_WAIT &&
             pending.kind != VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT)) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
        bool operation_is_pending = false;
        for (const Frame& frame : runtime->frames) {
            const auto block_it = runtime->blocks.find(frame.block_id);
            if (block_it != runtime->blocks.end() &&
                frame.next_operation_index < block_it->second.operations.size() &&
                block_it->second.operations[frame.next_operation_index] == pending.operation_id) {
                operation_is_pending = true;
                break;
            }
        }
        if (!operation_is_pending) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
        max_suspension_id = std::max(max_suspension_id, pending.suspension_id);
        runtime->pending_suspensions.push_back(
            PendingSuspension{pending, SuspensionOwner::ROOT, VJ_WORKFLOW_INVALID_ID, 0});
    }
    if (snapshot->next_suspension_id <= max_suspension_id) {
        vj_workflow_runtime_destroy(runtime);
        return nullptr;
    }
    runtime->next_suspension_id = snapshot->next_suspension_id;
    runtime->status.store(VJ_WORKFLOW_RUNTIME_SUSPENDED);
    return runtime;
}

size_t vj_workflow_try_snapshot_serialized_size(const VjWorkflowTrySnapshot* snapshot) {
    if (snapshot == nullptr || snapshot->frames.empty() || snapshot->try_scopes.empty() ||
        snapshot->pending_suspensions.empty() || snapshot->next_suspension_id == 0) return 0;
    constexpr size_t header_words = 7;
    constexpr size_t frame_words = 4;
    constexpr size_t try_words = 9;
    constexpr size_t pending_words = 3;
    size_t words = header_words;
    const auto add_words = [&words](size_t count, size_t multiplier) {
        if (count > (SIZE_MAX / sizeof(uint64_t) - words) / multiplier) return false;
        words += count * multiplier;
        return true;
    };
    if (!add_words(snapshot->frames.size(), frame_words) ||
        !add_words(snapshot->try_scopes.size(), try_words) ||
        !add_words(snapshot->pending_suspensions.size(), pending_words)) return 0;
    return words * sizeof(uint64_t);
}

bool vj_workflow_try_snapshot_serialize(const VjWorkflowTrySnapshot* snapshot,
                                        uint8_t* out_data, size_t out_size) {
    const size_t expected = vj_workflow_try_snapshot_serialized_size(snapshot);
    if (expected == 0 || out_data == nullptr || out_size != expected) return false;
    uint8_t* cursor = out_data;
    const auto u64 = [&cursor](uint64_t value) {
        std::memcpy(cursor, &value, sizeof(value));
        cursor += sizeof(value);
    };
    u64(1); u64(VJ_WORKFLOW_TRY_SNAPSHOT_ABI_VERSION);
    u64(snapshot->frames.size()); u64(snapshot->try_scopes.size());
    u64(snapshot->pending_suspensions.size()); u64(snapshot->next_suspension_id);
    u64(0);
    for (const Frame& frame : snapshot->frames) {
        u64(frame.block_id); u64(frame.next_operation_index);
        u64(frame.execution_context.iteration_index);
        u64(frame.execution_context.has_iteration ? 1 : 0);
    }
    for (const TryScope& scope : snapshot->try_scopes) {
        u64(static_cast<uint64_t>(scope.owner)); u64(scope.owner_operation_id);
        u64(scope.child_index); u64(scope.parent_frame_depth); u64(scope.active_frame_depth);
        u64(scope.catch_block_id); u64(scope.finally_block_id);
        u64(static_cast<uint64_t>(scope.phase)); u64(scope.propagate_failure ? 1 : 0);
    }
    for (const VjWorkflowPendingSuspension& pending : snapshot->pending_suspensions) {
        u64(static_cast<uint64_t>(pending.kind)); u64(pending.operation_id);
        u64(pending.suspension_id);
    }
    return cursor == out_data + out_size;
}

VjWorkflowTrySnapshot* vj_workflow_try_snapshot_deserialize(const uint8_t* data, size_t size) {
    if (data == nullptr || size < 7 * sizeof(uint64_t) || size % sizeof(uint64_t) != 0) return nullptr;
    const uint8_t* cursor = data;
    const uint8_t* end = data + size;
    const auto read = [&cursor, end](uint64_t* value) {
        if (static_cast<size_t>(end - cursor) < sizeof(*value)) return false;
        std::memcpy(value, cursor, sizeof(*value)); cursor += sizeof(*value); return true;
    };
    uint64_t version = 0, abi = 0, frame_count = 0, try_count = 0,
             pending_count = 0, next_id = 0, reserved = 0;
    if (!read(&version) || !read(&abi) || !read(&frame_count) || !read(&try_count) ||
        !read(&pending_count) || !read(&next_id) || !read(&reserved) ||
        version != 1 || abi != VJ_WORKFLOW_TRY_SNAPSHOT_ABI_VERSION || reserved != 0 ||
        frame_count == 0 || try_count == 0 || pending_count == 0 || next_id == 0 ||
        frame_count > 4096 || try_count > 4096 || pending_count > 4096) return nullptr;
    auto* snapshot = new (std::nothrow) VjWorkflowTrySnapshot{};
    if (snapshot == nullptr) return nullptr;
    snapshot->frames.resize(static_cast<size_t>(frame_count));
    snapshot->try_scopes.resize(static_cast<size_t>(try_count));
    snapshot->pending_suspensions.resize(static_cast<size_t>(pending_count));
    snapshot->next_suspension_id = next_id;
    for (Frame& frame : snapshot->frames) {
        uint64_t block = 0, index = 0, iteration = 0, has_iteration = 0;
        if (!read(&block) || !read(&index) || !read(&iteration) || !read(&has_iteration) ||
            block == VJ_WORKFLOW_INVALID_ID || has_iteration > 1) { delete snapshot; return nullptr; }
        frame = Frame{static_cast<VjWorkflowBlockId>(block), static_cast<size_t>(index),
                      VjWorkflowExecutionContext{iteration, has_iteration != 0}};
    }
    for (TryScope& scope : snapshot->try_scopes) {
        uint64_t owner = 0, operation = 0, child = 0, parent = 0, active = 0,
                 catch_block = 0, finally_block = 0, phase = 0, propagate = 0;
        if (!read(&owner) || !read(&operation) || !read(&child) || !read(&parent) ||
            !read(&active) || !read(&catch_block) || !read(&finally_block) || !read(&phase) ||
            !read(&propagate) || owner != static_cast<uint64_t>(SuspensionOwner::ROOT) ||
            operation == VJ_WORKFLOW_INVALID_ID || child > SIZE_MAX || parent > SIZE_MAX ||
            active > SIZE_MAX || phase > static_cast<uint64_t>(TryPhase::FINALLY) ||
            propagate > 1) { delete snapshot; return nullptr; }
        scope = TryScope{SuspensionOwner::ROOT, static_cast<VjWorkflowOperationId>(operation),
                         static_cast<size_t>(child), static_cast<size_t>(parent),
                         static_cast<size_t>(active), static_cast<VjWorkflowBlockId>(catch_block),
                         static_cast<VjWorkflowBlockId>(finally_block), static_cast<TryPhase>(phase),
                         propagate != 0};
    }
    for (VjWorkflowPendingSuspension& pending : snapshot->pending_suspensions) {
        uint64_t kind = 0, operation = 0, suspension = 0;
        if (!read(&kind) || !read(&operation) || !read(&suspension) ||
            (kind != VJ_WORKFLOW_SUSPENSION_WAIT && kind != VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT) ||
            operation == VJ_WORKFLOW_INVALID_ID || suspension == 0) {
            delete snapshot; return nullptr;
        }
        pending = VjWorkflowPendingSuspension{static_cast<VjWorkflowSuspensionKind>(kind),
                                              static_cast<VjWorkflowOperationId>(operation), suspension};
    }
    if (cursor != end) { delete snapshot; return nullptr; }
    return snapshot;
}

VjWorkflowChoiceSnapshot* vj_workflow_runtime_snapshot_choice_suspension(
    const VjWorkflowRuntime* runtime) {
    if (runtime == nullptr || runtime->status.load() != VJ_WORKFLOW_RUNTIME_SUSPENDED ||
        runtime->frames.empty() || runtime->pending_suspensions.empty()) {
        return nullptr;
    }
    auto* snapshot = new (std::nothrow) VjWorkflowChoiceSnapshot{};
    if (snapshot == nullptr) return nullptr;
    snapshot->frames = runtime->frames;
    const RetryScope* retry_scope = runtime->retry_scopes.empty()
        ? nullptr : &runtime->retry_scopes.back();
    const auto retry_scope_for = [runtime](VjWorkflowOperationId operation_id) -> const RetryScope* {
        const auto it = std::find_if(runtime->retry_scopes.begin(), runtime->retry_scopes.end(),
            [operation_id](const RetryScope& scope) { return scope.operation_id == operation_id; });
        return it == runtime->retry_scopes.end() ? nullptr : &*it;
    };
    for (const TryScope& try_scope : runtime->try_scopes) {
        if (try_scope.owner == SuspensionOwner::ROOT) {
            if (try_scope.parent_frame_depth >= runtime->frames.size() ||
                try_scope.active_frame_depth >= runtime->frames.size() ||
                try_scope.active_frame_depth <= try_scope.parent_frame_depth ||
                (try_scope.phase != TryPhase::BODY && try_scope.phase != TryPhase::CATCH &&
                 try_scope.phase != TryPhase::FINALLY) ||
                 (try_scope.catch_block_id == VJ_WORKFLOW_INVALID_ID &&
                 try_scope.finally_block_id == VJ_WORKFLOW_INVALID_ID)) {
                delete snapshot;
                return nullptr;
            }
            snapshot->try_scopes.push_back(try_scope);
            continue;
        }
        const RetryScope* owner_scope = retry_scope_for(try_scope.owner_operation_id);
        if (owner_scope == nullptr || try_scope.owner != SuspensionOwner::RETRY ||
            try_scope.child_index != owner_scope->owner_child_index ||
            owner_scope->children.size() != 1 || owner_scope->children.front().frames.empty() ||
            try_scope.parent_frame_depth >= owner_scope->children.front().frames.size() ||
            try_scope.active_frame_depth >= owner_scope->children.front().frames.size() ||
            try_scope.active_frame_depth <= try_scope.parent_frame_depth ||
            (try_scope.phase != TryPhase::BODY && try_scope.phase != TryPhase::CATCH &&
             try_scope.phase != TryPhase::FINALLY) ||
             (try_scope.catch_block_id == VJ_WORKFLOW_INVALID_ID &&
             try_scope.finally_block_id == VJ_WORKFLOW_INVALID_ID)) {
            delete snapshot;
            return nullptr;
        }
        snapshot->retry_try_scopes.push_back(try_scope);
    }
    for (const TimeoutScope& timeout_scope : runtime->timeout_scopes) {
        if (timeout_scope.owner == SuspensionOwner::ROOT) {
            if (timeout_scope.operation_id == VJ_WORKFLOW_INVALID_ID ||
                timeout_scope.timeout_block_id == VJ_WORKFLOW_INVALID_ID ||
                timeout_scope.parent_frame_depth >= runtime->frames.size() ||
                timeout_scope.body_frame_depth >= runtime->frames.size() ||
                timeout_scope.body_frame_depth <= timeout_scope.parent_frame_depth) {
                delete snapshot;
                return nullptr;
            }
            snapshot->timeout_scopes.push_back(timeout_scope);
            continue;
        }
        const RetryScope* owner_scope = retry_scope_for(timeout_scope.owner_operation_id);
        if (owner_scope == nullptr || timeout_scope.owner != SuspensionOwner::RETRY ||
            timeout_scope.child_index != owner_scope->owner_child_index || timeout_scope.operation_id == VJ_WORKFLOW_INVALID_ID ||
            timeout_scope.timeout_block_id == VJ_WORKFLOW_INVALID_ID ||
            owner_scope->children.size() != 1 || owner_scope->children.front().frames.empty() ||
            timeout_scope.parent_frame_depth >= owner_scope->children.front().frames.size() ||
            timeout_scope.body_frame_depth >= owner_scope->children.front().frames.size() ||
            timeout_scope.body_frame_depth <= timeout_scope.parent_frame_depth) {
            delete snapshot;
            return nullptr;
        }
        snapshot->retry_timeout_scopes.push_back(timeout_scope);
    }
    if (!runtime->retry_scopes.empty()) {
        for (const RetryScope& retry_scope : runtime->retry_scopes) {
            if (retry_scope.operation_id == VJ_WORKFLOW_INVALID_ID ||
                retry_scope.body_block_id == VJ_WORKFLOW_INVALID_ID ||
                retry_scope.attempt == 0 || retry_scope.attempt >= retry_scope.max_attempts ||
                retry_scope.children.size() != 1 ||
                (retry_scope.children.front().frames.empty() && runtime->parallel_scopes.empty() &&
                 runtime->for_each_scopes.empty()) ||
                runtime->pending_suspensions.empty()) {
                delete snapshot;
                return nullptr;
            }
            snapshot->retry_scopes.push_back(retry_scope);
        }
        if (snapshot->retry_scopes.empty()) {
            delete snapshot;
            return nullptr;
        }
        snapshot->has_retry_scope = true;
        snapshot->retry_scope = snapshot->retry_scopes.front();
    }
    if (retry_scope == nullptr && (!runtime->parallel_scopes.empty() ||
                                   !runtime->for_each_scopes.empty())) {
        delete snapshot;
        return nullptr;
    }
    for (const ParallelScope& nested_scope : runtime->parallel_scopes) {
        if (retry_scope == nullptr || nested_scope.operation_id == VJ_WORKFLOW_INVALID_ID ||
            nested_scope.children.empty()) {
            delete snapshot;
            return nullptr;
        }
        for (const ParallelChild& child : nested_scope.children) {
            for (const Frame& frame : child.frames) {
                const auto block_it = runtime->blocks.find(frame.block_id);
                if (block_it == runtime->blocks.end() ||
                    frame.next_operation_index > block_it->second.operations.size()) {
                    delete snapshot;
                    return nullptr;
                }
            }
        }
        snapshot->retry_parallel_scopes.push_back(nested_scope);
    }
    for (const ForEachScope& nested_scope : runtime->for_each_scopes) {
        if (retry_scope == nullptr || nested_scope.operation_id == VJ_WORKFLOW_INVALID_ID ||
            nested_scope.body_block_id == VJ_WORKFLOW_INVALID_ID || nested_scope.children.empty() ||
            nested_scope.next_item_index > nested_scope.item_count) {
            delete snapshot;
            return nullptr;
        }
        for (const ParallelChild& child : nested_scope.children) {
            for (const Frame& frame : child.frames) {
                const auto block_it = runtime->blocks.find(frame.block_id);
                if (block_it == runtime->blocks.end() ||
                    frame.next_operation_index > block_it->second.operations.size()) {
                    delete snapshot;
                    return nullptr;
                }
            }
        }
        snapshot->retry_for_each_scopes.push_back(nested_scope);
    }
    snapshot->next_suspension_id = runtime->next_suspension_id;
    snapshot->pending_suspensions.reserve(runtime->pending_suspensions.size());
    for (const PendingSuspension& pending : runtime->pending_suspensions) {
        const bool retry_pending = snapshot->has_retry_scope && pending.owner == SuspensionOwner::RETRY &&
            retry_scope_for(pending.parallel_operation_id) != nullptr;
        const bool parallel_pending = pending.owner == SuspensionOwner::PARALLEL &&
            std::any_of(snapshot->retry_parallel_scopes.begin(),
                        snapshot->retry_parallel_scopes.end(),
                        [&pending](const ParallelScope& scope) {
                            return pending.parallel_operation_id == scope.operation_id &&
                                   pending.child_index < scope.children.size();
                        });
        const bool for_each_pending = pending.owner == SuspensionOwner::FOR_EACH &&
            std::any_of(snapshot->retry_for_each_scopes.begin(),
                        snapshot->retry_for_each_scopes.end(),
                        [&pending](const ForEachScope& scope) {
                            return pending.parallel_operation_id == scope.operation_id &&
                                   pending.child_index < scope.children.size();
                        });
        if ((pending.suspension.kind != VJ_WORKFLOW_SUSPENSION_WAIT &&
             pending.suspension.kind != VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT) ||
             (pending.owner != SuspensionOwner::ROOT && !retry_pending && !parallel_pending &&
             !for_each_pending)) {
            delete snapshot;
            return nullptr;
        }
        snapshot->pending_suspensions.push_back(pending.suspension);
        snapshot->pending_records.push_back(pending);
    }
    {
        std::lock_guard<std::mutex> const lock(runtime->selected_races_mutex);
        if (!runtime->selected_races.empty()) {
            delete snapshot;
            return nullptr;
        }
    }
    {
        std::lock_guard<std::mutex> const lock(runtime->selected_choices_mutex);
        if (runtime->selected_choices.empty()) {
            delete snapshot;
            return nullptr;
        }
        snapshot->selected_choices = runtime->selected_choices;
    }
    {
        std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
        for (const auto& [operation_id, value] : runtime->operation_results) {
            MapResultValue copied;
            if (!snapshot_value_copy(value, &copied) ||
                !snapshot->operation_results.emplace(operation_id, std::move(copied)).second) {
                delete snapshot;
                return nullptr;
            }
            snapshot_value_rebind(&snapshot->operation_results.at(operation_id));
        }
    }
    return snapshot;
}

void vj_workflow_choice_snapshot_destroy(VjWorkflowChoiceSnapshot* snapshot) {
    delete snapshot;
}

VjWorkflowRuntime* vj_workflow_runtime_restore_choice_suspension(
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks,
    const VjWorkflowChoiceSnapshot* snapshot) {
    if (workflow == nullptr || snapshot == nullptr || snapshot->frames.empty() ||
        snapshot->pending_suspensions.empty() || snapshot->next_suspension_id == 0 ||
        snapshot->selected_choices.empty()) {
        return nullptr;
    }
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, callbacks);
    if (runtime == nullptr) return nullptr;
    for (const Frame& frame : snapshot->frames) {
        const auto block_it = runtime->blocks.find(frame.block_id);
        if (frame.block_id == VJ_WORKFLOW_INVALID_ID || block_it == runtime->blocks.end() ||
            frame.next_operation_index > block_it->second.operations.size()) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
    }
    for (const VjWorkflowPendingSuspension& pending : snapshot->pending_suspensions) {
        if (pending.suspension_id == 0 || pending.operation_id == VJ_WORKFLOW_INVALID_ID ||
            (pending.kind != VJ_WORKFLOW_SUSPENSION_WAIT &&
             pending.kind != VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT)) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
    }
    for (const auto& [operation_id, arm_index] : snapshot->selected_choices) {
        const auto operation_it = runtime->operations.find(operation_id);
        if (operation_it == runtime->operations.end() ||
            operation_it->second.spec.kind != VJ_WORKFLOW_OPERATION_CHOOSE ||
            std::none_of(operation_it->second.choice_arms.begin(),
                         operation_it->second.choice_arms.end(),
                         [arm_index](const VjWorkflowChoiceArm& arm) {
                             return arm.arm_index == arm_index;
                         })) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
    }
    if (snapshot->has_retry_scope) {
        const RetryScope& retry_scope = snapshot->retry_scope;
        const auto operation_it = runtime->operations.find(retry_scope.operation_id);
        if (operation_it == runtime->operations.end() ||
            operation_it->second.spec.kind != VJ_WORKFLOW_OPERATION_RETRY ||
            retry_scope.body_block_id == VJ_WORKFLOW_INVALID_ID ||
            retry_scope.parent_frame_depth >= snapshot->frames.size() ||
            retry_scope.attempt == 0 || retry_scope.attempt >= retry_scope.max_attempts ||
            retry_scope.children.size() != 1 ||
            (retry_scope.children.front().frames.empty() &&
             snapshot->retry_parallel_scopes.empty() && snapshot->retry_for_each_scopes.empty())) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
        for (const Frame& frame : retry_scope.children.front().frames) {
            const auto block_it = runtime->blocks.find(frame.block_id);
            if (frame.block_id == VJ_WORKFLOW_INVALID_ID || block_it == runtime->blocks.end() ||
                frame.next_operation_index > block_it->second.operations.size()) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
        }
        for (const TryScope& try_scope : snapshot->retry_try_scopes) {
            if (try_scope.owner != SuspensionOwner::RETRY ||
                try_scope.owner_operation_id != retry_scope.operation_id || try_scope.child_index != 0 ||
                try_scope.parent_frame_depth >= retry_scope.children.front().frames.size() ||
                try_scope.active_frame_depth >= retry_scope.children.front().frames.size() ||
                try_scope.active_frame_depth <= try_scope.parent_frame_depth ||
                (try_scope.phase != TryPhase::BODY && try_scope.phase != TryPhase::CATCH &&
                 try_scope.phase != TryPhase::FINALLY) ||
                (try_scope.catch_block_id == VJ_WORKFLOW_INVALID_ID &&
                 try_scope.finally_block_id == VJ_WORKFLOW_INVALID_ID)) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
        }
        for (const TimeoutScope& timeout_scope : snapshot->retry_timeout_scopes) {
            const auto timeout_it = runtime->operations.find(timeout_scope.operation_id);
            if (timeout_scope.owner != SuspensionOwner::RETRY ||
                timeout_scope.owner_operation_id != retry_scope.operation_id ||
                timeout_scope.child_index != 0 || timeout_it == runtime->operations.end() ||
                timeout_it->second.spec.kind != VJ_WORKFLOW_OPERATION_TIMEOUT ||
                timeout_scope.timeout_block_id == VJ_WORKFLOW_INVALID_ID ||
                runtime->blocks.find(timeout_scope.timeout_block_id) == runtime->blocks.end() ||
                timeout_scope.parent_frame_depth >= retry_scope.children.front().frames.size() ||
                timeout_scope.body_frame_depth >= retry_scope.children.front().frames.size() ||
                timeout_scope.body_frame_depth <= timeout_scope.parent_frame_depth) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
        }
        for (const ParallelScope& nested_scope : snapshot->retry_parallel_scopes) {
            const auto nested_it = runtime->operations.find(nested_scope.operation_id);
            if (nested_it == runtime->operations.end() ||
                (nested_it->second.spec.kind != VJ_WORKFLOW_OPERATION_PARALLEL &&
                 nested_it->second.spec.kind != VJ_WORKFLOW_OPERATION_JOIN) ||
                nested_scope.children.empty()) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
            for (const ParallelChild& child : nested_scope.children) {
                for (const Frame& frame : child.frames) {
                    const auto block_it = runtime->blocks.find(frame.block_id);
                    if (block_it == runtime->blocks.end() ||
                        frame.next_operation_index > block_it->second.operations.size()) {
                        vj_workflow_runtime_destroy(runtime);
                        return nullptr;
                    }
                }
            }
        }
        for (const ForEachScope& nested_scope : snapshot->retry_for_each_scopes) {
            const auto nested_it = runtime->operations.find(nested_scope.operation_id);
            if (nested_it == runtime->operations.end() ||
                nested_it->second.spec.kind != VJ_WORKFLOW_OPERATION_FOR_EACH ||
                nested_scope.body_block_id == VJ_WORKFLOW_INVALID_ID ||
                nested_scope.children.empty() || nested_scope.next_item_index > nested_scope.item_count) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
            for (const ParallelChild& child : nested_scope.children) {
                for (const Frame& frame : child.frames) {
                    const auto block_it = runtime->blocks.find(frame.block_id);
                    if (block_it == runtime->blocks.end() ||
                        frame.next_operation_index > block_it->second.operations.size()) {
                        vj_workflow_runtime_destroy(runtime);
                        return nullptr;
                    }
                }
            }
        }
        if (snapshot->pending_records.empty() ||
            std::any_of(snapshot->pending_records.begin(), snapshot->pending_records.end(),
                        [&retry_scope, snapshot](const PendingSuspension& pending) {
                            const bool retry_pending = pending.owner == SuspensionOwner::RETRY &&
                                pending.parallel_operation_id == retry_scope.operation_id &&
                                pending.child_index == 0;
                            const bool parallel_pending = pending.owner == SuspensionOwner::PARALLEL &&
                                std::any_of(snapshot->retry_parallel_scopes.begin(),
                                            snapshot->retry_parallel_scopes.end(),
                                            [&pending](const ParallelScope& scope) {
                                                return pending.parallel_operation_id == scope.operation_id &&
                                                       pending.child_index < scope.children.size();
                                            });
                            const bool for_each_pending = pending.owner == SuspensionOwner::FOR_EACH &&
                                std::any_of(snapshot->retry_for_each_scopes.begin(),
                                            snapshot->retry_for_each_scopes.end(),
                                            [&pending](const ForEachScope& scope) {
                                                return pending.parallel_operation_id == scope.operation_id &&
                                                       pending.child_index < scope.children.size();
                                            });
                            return !retry_pending && !parallel_pending && !for_each_pending;
                        })) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
    }
    runtime->frames = snapshot->frames;
    for (const TryScope& try_scope : snapshot->try_scopes) {
        if (try_scope.owner != SuspensionOwner::ROOT ||
            try_scope.parent_frame_depth >= runtime->frames.size() ||
            try_scope.active_frame_depth >= runtime->frames.size() ||
            try_scope.active_frame_depth <= try_scope.parent_frame_depth ||
            (try_scope.phase != TryPhase::BODY && try_scope.phase != TryPhase::CATCH &&
             try_scope.phase != TryPhase::FINALLY) ||
            (try_scope.catch_block_id == VJ_WORKFLOW_INVALID_ID &&
             try_scope.finally_block_id == VJ_WORKFLOW_INVALID_ID)) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
        runtime->try_scopes.push_back(try_scope);
    }
    for (const TimeoutScope& timeout_scope : snapshot->timeout_scopes) {
        const auto operation_it = runtime->operations.find(timeout_scope.operation_id);
        if (timeout_scope.owner != SuspensionOwner::ROOT || operation_it == runtime->operations.end() ||
            operation_it->second.spec.kind != VJ_WORKFLOW_OPERATION_TIMEOUT ||
            timeout_scope.timeout_block_id == VJ_WORKFLOW_INVALID_ID ||
            runtime->blocks.find(timeout_scope.timeout_block_id) == runtime->blocks.end() ||
            timeout_scope.parent_frame_depth >= runtime->frames.size() ||
            timeout_scope.body_frame_depth >= runtime->frames.size() ||
            timeout_scope.body_frame_depth <= timeout_scope.parent_frame_depth) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
        runtime->timeout_scopes.push_back(timeout_scope);
    }
    if (snapshot->has_retry_scope) {
        runtime->parallel_scopes.insert(runtime->parallel_scopes.end(),
                                        snapshot->retry_parallel_scopes.begin(),
                                        snapshot->retry_parallel_scopes.end());
        runtime->for_each_scopes.insert(runtime->for_each_scopes.end(),
                                        snapshot->retry_for_each_scopes.begin(),
                                        snapshot->retry_for_each_scopes.end());
        runtime->try_scopes.insert(runtime->try_scopes.end(), snapshot->retry_try_scopes.begin(),
                                   snapshot->retry_try_scopes.end());
        runtime->timeout_scopes.insert(runtime->timeout_scopes.end(),
                                       snapshot->retry_timeout_scopes.begin(),
                                       snapshot->retry_timeout_scopes.end());
        if (!snapshot->retry_scopes.empty()) {
            runtime->retry_scopes.insert(runtime->retry_scopes.end(), snapshot->retry_scopes.begin(),
                                         snapshot->retry_scopes.end());
        } else {
            runtime->retry_scopes.push_back(snapshot->retry_scope);
        }
    }
    runtime->next_suspension_id = snapshot->next_suspension_id;
    runtime->pending_suspensions.reserve(snapshot->pending_suspensions.size());
    if (snapshot->has_retry_scope) {
        runtime->pending_suspensions = snapshot->pending_records;
    } else {
        for (const VjWorkflowPendingSuspension& pending : snapshot->pending_suspensions) {
            runtime->pending_suspensions.push_back(
                PendingSuspension{pending, SuspensionOwner::ROOT, VJ_WORKFLOW_INVALID_ID, 0});
        }
    }
    {
        std::lock_guard<std::mutex> const lock(runtime->selected_choices_mutex);
        runtime->selected_choices = snapshot->selected_choices;
    }
    {
        std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
        for (const auto& [operation_id, value] : snapshot->operation_results) {
            MapResultValue copied;
            if (!snapshot_value_copy(value, &copied) ||
                !runtime->operation_results.emplace(operation_id, std::move(copied)).second) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
            snapshot_value_rebind(&runtime->operation_results.at(operation_id));
        }
    }
    runtime->status.store(VJ_WORKFLOW_RUNTIME_SUSPENDED);
    return runtime;
}

size_t vj_workflow_choice_snapshot_serialized_size(
    const VjWorkflowChoiceSnapshot* snapshot) {
    if (snapshot == nullptr || snapshot->frames.empty() ||
        snapshot->pending_suspensions.empty() || snapshot->selected_choices.empty()) {
        return 0;
    }
    constexpr size_t header_words = 13;
    constexpr size_t frame_words = 4;
    constexpr size_t try_scope_words = 9;
    constexpr size_t timeout_scope_words = 7;
    constexpr size_t retry_words = 7;
    constexpr size_t pending_words = 6;
    constexpr size_t choice_words = 2;
    constexpr size_t parallel_scope_header_words = 2;
    constexpr size_t for_each_scope_header_words = 5;
    if (snapshot->frames.size() > (SIZE_MAX / sizeof(uint64_t) - header_words) / frame_words ||
        snapshot->timeout_scopes.size() > SIZE_MAX / sizeof(uint64_t) / timeout_scope_words ||
        snapshot->retry_try_scopes.size() > SIZE_MAX / sizeof(uint64_t) / try_scope_words ||
        snapshot->retry_timeout_scopes.size() > SIZE_MAX / sizeof(uint64_t) / timeout_scope_words ||
        snapshot->retry_parallel_scopes.size() > SIZE_MAX / sizeof(uint64_t) / parallel_scope_header_words ||
        snapshot->retry_for_each_scopes.size() > SIZE_MAX / sizeof(uint64_t) / for_each_scope_header_words ||
        (snapshot->has_retry_scope && snapshot->retry_scope.children.size() != 1) ||
        (snapshot->has_retry_scope && !snapshot->retry_scope.children.empty() &&
         snapshot->retry_scope.children.front().frames.size() >
             SIZE_MAX / sizeof(uint64_t) / frame_words) ||
        snapshot->pending_suspensions.size() > SIZE_MAX / sizeof(uint64_t) / pending_words ||
        snapshot->selected_choices.size() > SIZE_MAX / sizeof(uint64_t) / choice_words) {
        return 0;
    }
    size_t result_size = 0;
    for (const auto& [operation_id, value] : snapshot->operation_results) {
        (void)operation_id;
        const size_t value_size = snapshot_value_size(value);
        if (value_size == 0 || result_size > SIZE_MAX - sizeof(uint64_t) - value_size) return 0;
        result_size += sizeof(uint64_t) + value_size;
    }
    size_t words = header_words + snapshot->frames.size() * frame_words +
        snapshot->try_scopes.size() * try_scope_words +
        snapshot->timeout_scopes.size() * timeout_scope_words +
        snapshot->retry_try_scopes.size() * try_scope_words +
        snapshot->retry_timeout_scopes.size() * timeout_scope_words +
        (snapshot->has_retry_scope
             ? retry_words + snapshot->retry_scope.children.front().frames.size() * frame_words
             : 0) +
        snapshot->pending_suspensions.size() * pending_words +
        snapshot->selected_choices.size() * choice_words;
    if (snapshot->has_retry_scope && snapshot->retry_scopes.size() > 1) {
        words += 2;
        for (size_t index = 1; index < snapshot->retry_scopes.size(); ++index) {
            const RetryScope& scope = snapshot->retry_scopes[index];
            if (scope.children.size() != 1 || scope.children.front().frames.size() >
                (SIZE_MAX - words - kRetryScopeExtensionWords) / frame_words) return 0;
            words += kRetryScopeExtensionWords + scope.children.front().frames.size() * frame_words;
        }
    }
    for (const ParallelScope& scope : snapshot->retry_parallel_scopes) {
        if (scope.children.size() > (SIZE_MAX - words) / parallel_scope_header_words) return 0;
        words += parallel_scope_header_words;
        for (const ParallelChild& child : scope.children) {
            if (child.frames.size() > (SIZE_MAX - words - 1) / frame_words) return 0;
            words += 1 + child.frames.size() * frame_words;
        }
    }
    for (const ForEachScope& scope : snapshot->retry_for_each_scopes) {
        if (scope.children.size() > (SIZE_MAX - words) / for_each_scope_header_words) return 0;
        words += for_each_scope_header_words;
        for (const ParallelChild& child : scope.children) {
            if (child.frames.size() > (SIZE_MAX - words - 1) / frame_words) return 0;
            words += 1 + child.frames.size() * frame_words;
        }
    }
    const size_t base = words > SIZE_MAX / sizeof(uint64_t) ? 0 : words * sizeof(uint64_t);
    return base == 0 || result_size > SIZE_MAX - base ? 0 : base + result_size;
}

bool vj_workflow_choice_snapshot_serialize(
    const VjWorkflowChoiceSnapshot* snapshot, uint8_t* out_data, size_t out_size) {
    const size_t expected = vj_workflow_choice_snapshot_serialized_size(snapshot);
    if (expected == 0 || out_data == nullptr || out_size != expected) return false;
    uint8_t* cursor = out_data;
    const auto write64 = [&cursor](uint64_t value) {
        std::memcpy(cursor, &value, sizeof(value));
        cursor += sizeof(value);
    };
    write64(VJ_WORKFLOW_CHOICE_SNAPSHOT_ABI_VERSION);
    write64(snapshot->frames.size());
    write64(snapshot->pending_suspensions.size());
    write64(snapshot->selected_choices.size());
    write64(snapshot->next_suspension_id);
    write64(snapshot->operation_results.size());
    write64(snapshot->try_scopes.size());
    write64(snapshot->timeout_scopes.size());
    write64(snapshot->has_retry_scope ? 1 : 0);
    write64(snapshot->retry_try_scopes.size());
    write64(snapshot->retry_timeout_scopes.size());
    write64(snapshot->retry_parallel_scopes.size());
    write64(snapshot->retry_for_each_scopes.size());
    for (const Frame& frame : snapshot->frames) {
        write64(frame.block_id);
        write64(frame.next_operation_index);
        write64(frame.execution_context.iteration_index);
        write64(frame.execution_context.has_iteration ? 1 : 0);
    }
    for (const TryScope& try_scope : snapshot->try_scopes) {
        write64(static_cast<uint64_t>(try_scope.owner));
        write64(try_scope.owner_operation_id);
        write64(try_scope.child_index);
        write64(try_scope.parent_frame_depth);
        write64(try_scope.active_frame_depth);
        write64(try_scope.catch_block_id);
        write64(try_scope.finally_block_id);
        write64(static_cast<uint64_t>(try_scope.phase));
        write64(try_scope.propagate_failure ? 1 : 0);
    }
    for (const TimeoutScope& timeout_scope : snapshot->timeout_scopes) {
        write64(static_cast<uint64_t>(timeout_scope.owner));
        write64(timeout_scope.owner_operation_id);
        write64(timeout_scope.child_index);
        write64(timeout_scope.operation_id);
        write64(timeout_scope.parent_frame_depth);
        write64(timeout_scope.body_frame_depth);
        write64(timeout_scope.timeout_block_id);
    }
    if (snapshot->has_retry_scope) {
        write64(snapshot->retry_scope.operation_id);
        write64(snapshot->retry_scope.body_block_id);
        write64(snapshot->retry_scope.parent_frame_depth);
        write64(snapshot->retry_scope.attempt);
        write64(snapshot->retry_scope.max_attempts);
        write64(snapshot->retry_scope.children.size());
        write64(snapshot->retry_scope.children.front().frames.size());
        for (const Frame& frame : snapshot->retry_scope.children.front().frames) {
            write64(frame.block_id);
            write64(frame.next_operation_index);
            write64(frame.execution_context.iteration_index);
            write64(frame.execution_context.has_iteration ? 1 : 0);
        }
        if (snapshot->retry_scopes.size() > 1) {
            write64(kRetryScopeExtensionMagic);
            write64(snapshot->retry_scopes.size() - 1);
            for (size_t index = 1; index < snapshot->retry_scopes.size(); ++index) {
                const RetryScope& scope = snapshot->retry_scopes[index];
                write64(static_cast<uint64_t>(scope.owner));
                write64(scope.owner_operation_id);
                write64(scope.owner_child_index);
                write64(scope.parallel_scope_depth);
                write64(scope.for_each_scope_depth);
                write64(scope.operation_id);
                write64(scope.body_block_id);
                write64(scope.parent_frame_depth);
                write64(scope.attempt);
                write64(scope.max_attempts);
                write64(scope.children.size());
                write64(scope.children.front().frames.size());
                for (const Frame& frame : scope.children.front().frames) {
                    write64(frame.block_id);
                    write64(frame.next_operation_index);
                    write64(frame.execution_context.iteration_index);
                    write64(frame.execution_context.has_iteration ? 1 : 0);
                }
            }
        }
    }
    for (const TryScope& try_scope : snapshot->retry_try_scopes) {
        write64(static_cast<uint64_t>(try_scope.owner));
        write64(try_scope.owner_operation_id);
        write64(try_scope.child_index);
        write64(try_scope.parent_frame_depth);
        write64(try_scope.active_frame_depth);
        write64(try_scope.catch_block_id);
        write64(try_scope.finally_block_id);
        write64(static_cast<uint64_t>(try_scope.phase));
        write64(try_scope.propagate_failure ? 1 : 0);
    }
    for (const TimeoutScope& timeout_scope : snapshot->retry_timeout_scopes) {
        write64(static_cast<uint64_t>(timeout_scope.owner));
        write64(timeout_scope.owner_operation_id);
        write64(timeout_scope.child_index);
        write64(timeout_scope.operation_id);
        write64(timeout_scope.parent_frame_depth);
        write64(timeout_scope.body_frame_depth);
        write64(timeout_scope.timeout_block_id);
    }
    for (const ParallelScope& scope : snapshot->retry_parallel_scopes) {
        write64(scope.operation_id);
        write64(scope.children.size());
        for (const ParallelChild& child : scope.children) {
            write64(child.frames.size());
            for (const Frame& frame : child.frames) {
                write64(frame.block_id);
                write64(frame.next_operation_index);
                write64(frame.execution_context.iteration_index);
                write64(frame.execution_context.has_iteration ? 1 : 0);
            }
        }
    }
    for (const ForEachScope& scope : snapshot->retry_for_each_scopes) {
        write64(scope.operation_id);
        write64(scope.body_block_id);
        write64(scope.item_count);
        write64(scope.next_item_index);
        write64(scope.children.size());
        for (const ParallelChild& child : scope.children) {
            write64(child.frames.size());
            for (const Frame& frame : child.frames) {
                write64(frame.block_id);
                write64(frame.next_operation_index);
                write64(frame.execution_context.iteration_index);
                write64(frame.execution_context.has_iteration ? 1 : 0);
            }
        }
    }
    for (const PendingSuspension& pending : snapshot->pending_records) {
        write64(static_cast<uint64_t>(pending.suspension.kind));
        write64(pending.suspension.operation_id);
        write64(pending.suspension.suspension_id);
        write64(static_cast<uint64_t>(pending.owner));
        write64(pending.parallel_operation_id);
        write64(pending.child_index);
    }
    std::vector<VjWorkflowOperationId> operation_ids;
    operation_ids.reserve(snapshot->selected_choices.size());
    for (const auto& [operation_id, arm_index] : snapshot->selected_choices) {
        (void)arm_index;
        operation_ids.push_back(operation_id);
    }
    std::sort(operation_ids.begin(), operation_ids.end());
    for (const VjWorkflowOperationId operation_id : operation_ids) {
        write64(operation_id);
        write64(snapshot->selected_choices.at(operation_id));
    }
    operation_ids.clear();
    operation_ids.reserve(snapshot->operation_results.size());
    for (const auto& [operation_id, value] : snapshot->operation_results) {
        (void)value;
        operation_ids.push_back(operation_id);
    }
    std::sort(operation_ids.begin(), operation_ids.end());
    for (const VjWorkflowOperationId operation_id : operation_ids) {
        write64(operation_id);
        snapshot_write_value(&cursor, snapshot->operation_results.at(operation_id));
    }
    return cursor == out_data + out_size;
}

VjWorkflowChoiceSnapshot* vj_workflow_choice_snapshot_deserialize(
    const uint8_t* data, size_t size) {
    if (data == nullptr || size < 6 * sizeof(uint64_t)) return nullptr;
    const uint8_t* cursor = data;
    const uint8_t* const end = data + size;
    const auto read64 = [&cursor, end](uint64_t* value) {
        if (static_cast<size_t>(end - cursor) < sizeof(*value)) return false;
        std::memcpy(value, cursor, sizeof(*value));
        cursor += sizeof(*value);
        return true;
    };
    uint64_t abi = 0, frame_count = 0, pending_count = 0, choice_count = 0, next_id = 0,
             result_count = 0;
    if (!read64(&abi) ||
        (abi != 2 && abi != 3 && abi != 4 && abi != 5 && abi != 6 && abi != VJ_WORKFLOW_CHOICE_SNAPSHOT_ABI_VERSION) ||
        !read64(&frame_count) || !read64(&pending_count) || !read64(&choice_count) ||
        !read64(&next_id) || !read64(&result_count) || frame_count == 0 || pending_count == 0 ||
        choice_count == 0 ||
        next_id == 0 || frame_count > SIZE_MAX || pending_count > SIZE_MAX ||
        choice_count > SIZE_MAX || result_count > SIZE_MAX) return nullptr;
    uint64_t try_scope_count = 0;
    if (abi >= 3 && (!read64(&try_scope_count) || try_scope_count > SIZE_MAX)) return nullptr;
    uint64_t timeout_scope_count = 0;
    if (abi >= 4 && (!read64(&timeout_scope_count) || timeout_scope_count > SIZE_MAX)) return nullptr;
    uint64_t retry_scope_count = 0;
    if (abi >= 5 && (!read64(&retry_scope_count) || retry_scope_count > 1)) return nullptr;
    uint64_t retry_try_scope_count = 0;
    uint64_t retry_timeout_scope_count = 0;
    if (abi >= 6 &&
        (!read64(&retry_try_scope_count) || !read64(&retry_timeout_scope_count) ||
         retry_try_scope_count > SIZE_MAX || retry_timeout_scope_count > SIZE_MAX ||
         (retry_scope_count == 0 && (retry_try_scope_count != 0 || retry_timeout_scope_count != 0)))) {
        return nullptr;
    }
    uint64_t retry_parallel_scope_count = 0;
    uint64_t retry_for_each_scope_count = 0;
    if (abi >= 7 &&
        (!read64(&retry_parallel_scope_count) || !read64(&retry_for_each_scope_count) ||
         retry_parallel_scope_count > SIZE_MAX || retry_for_each_scope_count > SIZE_MAX ||
         ((retry_scope_count == 0) && (retry_parallel_scope_count != 0 || retry_for_each_scope_count != 0)))) {
        return nullptr;
    }
    auto* snapshot = new (std::nothrow) VjWorkflowChoiceSnapshot{};
    if (snapshot == nullptr) return nullptr;
    snapshot->next_suspension_id = next_id;
    snapshot->frames.resize(static_cast<size_t>(frame_count));
    for (Frame& frame : snapshot->frames) {
        uint64_t block = 0, index = 0, iteration = 0, has_iteration = 0;
        if (!read64(&block) || !read64(&index) || !read64(&iteration) ||
            !read64(&has_iteration) || block == VJ_WORKFLOW_INVALID_ID || has_iteration > 1) {
            delete snapshot;
            return nullptr;
        }
        frame = Frame{static_cast<VjWorkflowBlockId>(block), static_cast<size_t>(index),
                       VjWorkflowExecutionContext{iteration, has_iteration != 0}};
    }
    const auto read_nested_frame = [&read64](Frame* frame) {
        uint64_t index = 0;
        uint64_t has_iteration = 0;
        if (!read64(&frame->block_id) || !read64(&index) ||
            !read64(&frame->execution_context.iteration_index) || !read64(&has_iteration) ||
            index > SIZE_MAX || has_iteration > 1 || frame->block_id == VJ_WORKFLOW_INVALID_ID) {
            return false;
        }
        frame->next_operation_index = static_cast<size_t>(index);
        frame->execution_context.has_iteration = has_iteration != 0;
        return true;
    };
    snapshot->try_scopes.resize(static_cast<size_t>(try_scope_count));
    for (TryScope& try_scope : snapshot->try_scopes) {
        uint64_t owner = 0, owner_operation = 0, child_index = 0,
                 parent_depth = 0, active_depth = 0, catch_block = 0,
                 finally_block = 0, phase = 0, propagate = 0;
        if (!read64(&owner) || !read64(&owner_operation) || !read64(&child_index) ||
            !read64(&parent_depth) || !read64(&active_depth) || !read64(&catch_block) ||
            !read64(&finally_block) || !read64(&phase) || !read64(&propagate) ||
            owner != static_cast<uint64_t>(SuspensionOwner::ROOT) || parent_depth > SIZE_MAX ||
            active_depth > SIZE_MAX || phase > static_cast<uint64_t>(TryPhase::FINALLY) ||
            propagate > 1 || (catch_block == VJ_WORKFLOW_INVALID_ID &&
                              finally_block == VJ_WORKFLOW_INVALID_ID) ||
            static_cast<size_t>(parent_depth) >= snapshot->frames.size() ||
            static_cast<size_t>(active_depth) >= snapshot->frames.size() ||
            static_cast<size_t>(active_depth) <= static_cast<size_t>(parent_depth)) {
            delete snapshot;
            return nullptr;
        }
        try_scope = TryScope{SuspensionOwner::ROOT,
            static_cast<VjWorkflowOperationId>(owner_operation),
            static_cast<size_t>(child_index), static_cast<size_t>(parent_depth),
            static_cast<size_t>(active_depth), static_cast<VjWorkflowBlockId>(catch_block),
            static_cast<VjWorkflowBlockId>(finally_block), static_cast<TryPhase>(phase),
            propagate != 0};
    }
    snapshot->timeout_scopes.resize(static_cast<size_t>(timeout_scope_count));
    for (TimeoutScope& timeout_scope : snapshot->timeout_scopes) {
        uint64_t owner = 0, owner_operation = 0, child_index = 0, operation = 0,
                 parent_depth = 0, body_depth = 0, timeout_block = 0;
        if (!read64(&owner) || !read64(&owner_operation) || !read64(&child_index) ||
            !read64(&operation) || !read64(&parent_depth) || !read64(&body_depth) ||
            !read64(&timeout_block) || owner != static_cast<uint64_t>(SuspensionOwner::ROOT) ||
            operation == VJ_WORKFLOW_INVALID_ID || timeout_block == VJ_WORKFLOW_INVALID_ID ||
            parent_depth > SIZE_MAX || body_depth > SIZE_MAX ||
            static_cast<size_t>(body_depth) <= static_cast<size_t>(parent_depth) ||
            static_cast<size_t>(body_depth) >= snapshot->frames.size() ||
            static_cast<size_t>(parent_depth) >= snapshot->frames.size()) {
            delete snapshot;
            return nullptr;
        }
        timeout_scope = TimeoutScope{SuspensionOwner::ROOT,
            static_cast<VjWorkflowOperationId>(owner_operation), static_cast<size_t>(child_index),
            static_cast<VjWorkflowOperationId>(operation), static_cast<size_t>(parent_depth),
            static_cast<size_t>(body_depth), static_cast<VjWorkflowBlockId>(timeout_block)};
    }
    if (abi >= 5 && retry_scope_count == 1) {
        uint64_t operation = 0, body = 0, parent = 0, attempt = 0, maximum = 0,
                 child_count = 0, child_frame_count = 0;
        if (!read64(&operation) || !read64(&body) || !read64(&parent) || !read64(&attempt) ||
            !read64(&maximum) || !read64(&child_count) || !read64(&child_frame_count) ||
            operation == VJ_WORKFLOW_INVALID_ID || body == VJ_WORKFLOW_INVALID_ID ||
            parent > SIZE_MAX || attempt == 0 || attempt >= maximum || child_count != 1 ||
            (child_frame_count == 0 && retry_parallel_scope_count == 0 &&
             retry_for_each_scope_count == 0) || child_frame_count > SIZE_MAX) {
            delete snapshot;
            return nullptr;
        }
        snapshot->has_retry_scope = true;
        snapshot->retry_scope = RetryScope{SuspensionOwner::ROOT, VJ_WORKFLOW_INVALID_ID, 0, 0, 0,
            static_cast<VjWorkflowOperationId>(operation), static_cast<VjWorkflowBlockId>(body),
            static_cast<size_t>(parent), attempt, maximum, {ParallelChild{{}}}};
        snapshot->retry_scope.children.front().frames.resize(static_cast<size_t>(child_frame_count));
        for (Frame& frame : snapshot->retry_scope.children.front().frames) {
            uint64_t block = 0, index = 0, iteration = 0, has_iteration = 0;
            if (!read64(&block) || !read64(&index) || !read64(&iteration) ||
                !read64(&has_iteration) || block == VJ_WORKFLOW_INVALID_ID || index > SIZE_MAX ||
                has_iteration > 1) {
                delete snapshot;
                return nullptr;
            }
            frame = Frame{static_cast<VjWorkflowBlockId>(block), static_cast<size_t>(index),
                          VjWorkflowExecutionContext{iteration, has_iteration != 0}};
        }
        snapshot->retry_scopes.push_back(snapshot->retry_scope);
        if (abi >= 8 && static_cast<size_t>(end - cursor) >= sizeof(uint64_t)) {
            uint64_t marker = 0;
            std::memcpy(&marker, cursor, sizeof(marker));
            if (marker == kRetryScopeExtensionMagic) {
                uint64_t nested_count = 0;
                if (!read64(&marker) || !read64(&nested_count) || nested_count == 0 || nested_count > 1024) {
                    delete snapshot;
                    return nullptr;
                }
                for (uint64_t nested = 0; nested < nested_count; ++nested) {
                    uint64_t owner = 0, owner_operation = 0, owner_child = 0,
                             parallel_depth = 0, for_each_depth = 0, nested_operation = 0,
                             nested_body = 0, parent = 0, attempt = 0, maximum = 0,
                             child_count = 0, child_frame_count = 0;
                    if (!read64(&owner) || !read64(&owner_operation) || !read64(&owner_child) ||
                        !read64(&parallel_depth) || !read64(&for_each_depth) || !read64(&nested_operation) ||
                        !read64(&nested_body) || !read64(&parent) || !read64(&attempt) || !read64(&maximum) ||
                        !read64(&child_count) || !read64(&child_frame_count) ||
                        owner > static_cast<uint64_t>(SuspensionOwner::RETRY) || owner_operation == VJ_WORKFLOW_INVALID_ID ||
                        nested_operation == VJ_WORKFLOW_INVALID_ID || nested_body == VJ_WORKFLOW_INVALID_ID ||
                        owner_child > SIZE_MAX || parallel_depth > SIZE_MAX || for_each_depth > SIZE_MAX ||
                        parent > SIZE_MAX || attempt == 0 || attempt >= maximum || child_count != 1 ||
                        child_frame_count > SIZE_MAX) {
                        delete snapshot;
                        return nullptr;
                    }
                    RetryScope scope{static_cast<SuspensionOwner>(owner),
                        static_cast<VjWorkflowOperationId>(owner_operation), static_cast<size_t>(owner_child),
                        static_cast<size_t>(parallel_depth), static_cast<size_t>(for_each_depth),
                        static_cast<VjWorkflowOperationId>(nested_operation), static_cast<VjWorkflowBlockId>(nested_body),
                        static_cast<size_t>(parent), attempt, maximum, {ParallelChild{{}}}};
                    scope.children.front().frames.resize(static_cast<size_t>(child_frame_count));
                    for (Frame& frame : scope.children.front().frames) {
                        uint64_t block = 0, index = 0, iteration = 0, has_iteration = 0;
                        if (!read64(&block) || !read64(&index) || !read64(&iteration) || !read64(&has_iteration) ||
                            block == VJ_WORKFLOW_INVALID_ID || index > SIZE_MAX || has_iteration > 1) {
                            delete snapshot;
                            return nullptr;
                        }
                        frame = Frame{static_cast<VjWorkflowBlockId>(block), static_cast<size_t>(index),
                                      VjWorkflowExecutionContext{iteration, has_iteration != 0}};
                    }
                    snapshot->retry_scopes.push_back(std::move(scope));
                }
            }
        }
        if (abi >= 6) {
            snapshot->retry_try_scopes.resize(static_cast<size_t>(retry_try_scope_count));
            snapshot->retry_timeout_scopes.resize(static_cast<size_t>(retry_timeout_scope_count));
            const size_t child_frame_count_value =
                snapshot->retry_scope.children.front().frames.size();
            if (!read_retry_try_scopes(read64, snapshot->retry_try_scopes, operation,
                                       child_frame_count_value) ||
                !read_retry_timeout_scopes(read64, snapshot->retry_timeout_scopes, operation,
                                           child_frame_count_value)) {
                delete snapshot;
                return nullptr;
            }
        }
        if (abi >= 7) {
            snapshot->retry_parallel_scopes.resize(static_cast<size_t>(retry_parallel_scope_count));
            snapshot->retry_for_each_scopes.resize(static_cast<size_t>(retry_for_each_scope_count));
            if (!read_retry_parallel_scopes(read64, read_nested_frame,
                                            snapshot->retry_parallel_scopes) ||
                !read_retry_for_each_scopes(read64, read_nested_frame,
                                            snapshot->retry_for_each_scopes)) {
                delete snapshot;
                return nullptr;
            }
        }
    }
    snapshot->pending_suspensions.resize(static_cast<size_t>(pending_count));
    snapshot->pending_records.reserve(static_cast<size_t>(pending_count));
    for (VjWorkflowPendingSuspension& pending : snapshot->pending_suspensions) {
        uint64_t kind = 0, operation = 0, suspension = 0;
        if (!read64(&kind) || !read64(&operation) || !read64(&suspension) ||
            operation == VJ_WORKFLOW_INVALID_ID || suspension == 0 ||
            (kind != VJ_WORKFLOW_SUSPENSION_WAIT && kind != VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT)) {
            delete snapshot;
            return nullptr;
        }
        pending = VjWorkflowPendingSuspension{
            static_cast<VjWorkflowSuspensionKind>(kind),
            static_cast<VjWorkflowOperationId>(operation), suspension};
        if (abi >= 5) {
            uint64_t owner = 0, owner_operation = 0, child_index = 0;
            if (!read64(&owner) || !read64(&owner_operation) || !read64(&child_index) ||
                owner > static_cast<uint64_t>(SuspensionOwner::RETRY) || child_index > SIZE_MAX) {
                delete snapshot;
                return nullptr;
            }
            snapshot->pending_records.push_back(PendingSuspension{
                pending, static_cast<SuspensionOwner>(owner),
                static_cast<VjWorkflowOperationId>(owner_operation),
                static_cast<size_t>(child_index)});
        } else {
            snapshot->pending_records.push_back(
                PendingSuspension{pending, SuspensionOwner::ROOT, VJ_WORKFLOW_INVALID_ID, 0});
        }
    }
    for (uint64_t index = 0; index < choice_count; ++index) {
        uint64_t operation = 0, arm = 0;
        if (!read64(&operation) || !read64(&arm) || operation == VJ_WORKFLOW_INVALID_ID ||
            arm > UINT32_MAX || !snapshot->selected_choices.emplace(
                static_cast<VjWorkflowOperationId>(operation), static_cast<uint32_t>(arm)).second) {
            delete snapshot;
            return nullptr;
        }
    }
    for (uint64_t index = 0; index < result_count; ++index) {
        uint64_t operation = 0;
        MapResultValue value;
        if (!read64(&operation) || operation == VJ_WORKFLOW_INVALID_ID ||
            !snapshot_read_value(&cursor, end, &value) ||
            !snapshot->operation_results.emplace(
                static_cast<VjWorkflowOperationId>(operation), std::move(value)).second) {
            delete snapshot;
            return nullptr;
        }
        snapshot_value_rebind(&snapshot->operation_results.at(
            static_cast<VjWorkflowOperationId>(operation)));
    }
    if (snapshot->has_retry_scope) {
        if (snapshot->pending_records.empty() ||
            std::any_of(snapshot->pending_records.begin(), snapshot->pending_records.end(),
                        [&snapshot](const PendingSuspension& pending) {
                            const bool retry_pending = pending.owner == SuspensionOwner::RETRY &&
                                std::any_of(snapshot->retry_scopes.begin(), snapshot->retry_scopes.end(),
                                    [&pending](const RetryScope& scope) {
                                        return pending.parallel_operation_id == scope.operation_id &&
                                               pending.child_index == scope.owner_child_index;
                                    });
                            const bool parallel_pending = !snapshot->retry_parallel_scopes.empty() &&
                                pending.owner == SuspensionOwner::PARALLEL &&
                                std::any_of(snapshot->retry_parallel_scopes.begin(),
                                            snapshot->retry_parallel_scopes.end(),
                                            [&pending](const ParallelScope& scope) {
                                                return pending.parallel_operation_id == scope.operation_id &&
                                                       pending.child_index < scope.children.size();
                                            });
                            const bool for_each_pending = pending.owner == SuspensionOwner::FOR_EACH &&
                                std::any_of(snapshot->retry_for_each_scopes.begin(),
                                            snapshot->retry_for_each_scopes.end(),
                                            [&pending](const ForEachScope& scope) {
                                                return pending.parallel_operation_id == scope.operation_id &&
                                                       pending.child_index < scope.children.size();
                                            });
                            return !retry_pending && !parallel_pending && !for_each_pending;
                        })) {
            delete snapshot;
            return nullptr;
        }
    } else if (abi >= 5 &&
               std::any_of(snapshot->pending_records.begin(), snapshot->pending_records.end(),
                           [](const PendingSuspension& pending) {
                               return pending.owner != SuspensionOwner::ROOT;
                           })) {
        delete snapshot;
        return nullptr;
    }
    if (cursor != end) {
        delete snapshot;
        return nullptr;
    }
    return snapshot;
}

VjWorkflowRaceSnapshot* vj_workflow_runtime_snapshot_race_suspension(
    const VjWorkflowRuntime* runtime) {
    if (runtime != nullptr && (runtime->status.load() != VJ_WORKFLOW_RUNTIME_SUSPENDED ||
                               runtime->frames.empty() || runtime->pending_suspensions.empty())) {
    }
    if (runtime == nullptr || runtime->status.load() != VJ_WORKFLOW_RUNTIME_SUSPENDED ||
        runtime->frames.empty() || runtime->pending_suspensions.empty()) return nullptr;
    auto* snapshot = new (std::nothrow) VjWorkflowRaceSnapshot{};
    if (snapshot == nullptr) return nullptr;
    snapshot->frames = runtime->frames;
    const RetryScope* retry_scope = runtime->retry_scopes.empty()
        ? nullptr : &runtime->retry_scopes.back();
    const auto retry_scope_for = [runtime](VjWorkflowOperationId operation_id) -> const RetryScope* {
        const auto it = std::find_if(runtime->retry_scopes.begin(), runtime->retry_scopes.end(),
            [operation_id](const RetryScope& scope) { return scope.operation_id == operation_id; });
        return it == runtime->retry_scopes.end() ? nullptr : &*it;
    };
    for (const TryScope& try_scope : runtime->try_scopes) {
        if (try_scope.owner == SuspensionOwner::ROOT) {
            if (try_scope.parent_frame_depth >= runtime->frames.size() ||
                try_scope.active_frame_depth >= runtime->frames.size() ||
                try_scope.active_frame_depth <= try_scope.parent_frame_depth ||
                (try_scope.phase != TryPhase::BODY && try_scope.phase != TryPhase::CATCH &&
                 try_scope.phase != TryPhase::FINALLY) ||
                 (try_scope.catch_block_id == VJ_WORKFLOW_INVALID_ID &&
                 try_scope.finally_block_id == VJ_WORKFLOW_INVALID_ID)) {
                delete snapshot;
                return nullptr;
            }
            snapshot->try_scopes.push_back(try_scope);
            continue;
        }
        const RetryScope* owner_scope = retry_scope_for(try_scope.owner_operation_id);
        if (owner_scope == nullptr || try_scope.owner != SuspensionOwner::RETRY ||
            try_scope.child_index != owner_scope->owner_child_index ||
            owner_scope->children.size() != 1 || owner_scope->children.front().frames.empty() ||
            try_scope.parent_frame_depth >= owner_scope->children.front().frames.size() ||
            try_scope.active_frame_depth >= owner_scope->children.front().frames.size() ||
            try_scope.active_frame_depth <= try_scope.parent_frame_depth ||
            (try_scope.phase != TryPhase::BODY && try_scope.phase != TryPhase::CATCH &&
             try_scope.phase != TryPhase::FINALLY) ||
             (try_scope.catch_block_id == VJ_WORKFLOW_INVALID_ID &&
             try_scope.finally_block_id == VJ_WORKFLOW_INVALID_ID)) {
            delete snapshot;
            return nullptr;
        }
        snapshot->retry_try_scopes.push_back(try_scope);
    }
    for (const TimeoutScope& timeout_scope : runtime->timeout_scopes) {
        if (timeout_scope.owner == SuspensionOwner::ROOT) {
            if (timeout_scope.operation_id == VJ_WORKFLOW_INVALID_ID ||
                timeout_scope.timeout_block_id == VJ_WORKFLOW_INVALID_ID ||
                timeout_scope.parent_frame_depth >= runtime->frames.size() ||
                timeout_scope.body_frame_depth >= runtime->frames.size() ||
                timeout_scope.body_frame_depth <= timeout_scope.parent_frame_depth) {
                delete snapshot;
                return nullptr;
            }
            snapshot->timeout_scopes.push_back(timeout_scope);
            continue;
        }
        const RetryScope* owner_scope = retry_scope_for(timeout_scope.owner_operation_id);
        if (owner_scope == nullptr || timeout_scope.owner != SuspensionOwner::RETRY ||
            timeout_scope.child_index != owner_scope->owner_child_index || timeout_scope.operation_id == VJ_WORKFLOW_INVALID_ID ||
            timeout_scope.timeout_block_id == VJ_WORKFLOW_INVALID_ID ||
            owner_scope->children.size() != 1 || owner_scope->children.front().frames.empty() ||
            timeout_scope.parent_frame_depth >= owner_scope->children.front().frames.size() ||
            timeout_scope.body_frame_depth >= owner_scope->children.front().frames.size() ||
            timeout_scope.body_frame_depth <= timeout_scope.parent_frame_depth) {
            delete snapshot;
            return nullptr;
        }
        snapshot->retry_timeout_scopes.push_back(timeout_scope);
    }
    if (!runtime->retry_scopes.empty()) {
        for (const RetryScope& retry_scope : runtime->retry_scopes) {
            if (retry_scope.operation_id == VJ_WORKFLOW_INVALID_ID ||
                retry_scope.body_block_id == VJ_WORKFLOW_INVALID_ID ||
                retry_scope.attempt == 0 || retry_scope.attempt >= retry_scope.max_attempts ||
                retry_scope.children.size() != 1 ||
                (retry_scope.children.front().frames.empty() && runtime->parallel_scopes.empty() &&
                 runtime->for_each_scopes.empty()) ||
                runtime->pending_suspensions.empty()) {
                delete snapshot;
                return nullptr;
            }
            snapshot->retry_scopes.push_back(retry_scope);
        }
        if (snapshot->retry_scopes.empty()) {
            delete snapshot;
            return nullptr;
        }
        snapshot->has_retry_scope = true;
        snapshot->retry_scope = snapshot->retry_scopes.front();
    }
    if (retry_scope == nullptr && (!runtime->parallel_scopes.empty() ||
                                   !runtime->for_each_scopes.empty())) {
        delete snapshot;
        return nullptr;
    }
    for (const ParallelScope& nested_scope : runtime->parallel_scopes) {
        if (retry_scope == nullptr || nested_scope.operation_id == VJ_WORKFLOW_INVALID_ID ||
            nested_scope.children.empty()) {
            delete snapshot;
            return nullptr;
        }
        for (const ParallelChild& child : nested_scope.children) {
            for (const Frame& frame : child.frames) {
                const auto block_it = runtime->blocks.find(frame.block_id);
                if (block_it == runtime->blocks.end() ||
                    frame.next_operation_index > block_it->second.operations.size()) {
                    delete snapshot;
                    return nullptr;
                }
            }
        }
        snapshot->retry_parallel_scopes.push_back(nested_scope);
    }
    for (const ForEachScope& nested_scope : runtime->for_each_scopes) {
        if (retry_scope == nullptr || nested_scope.operation_id == VJ_WORKFLOW_INVALID_ID ||
            nested_scope.body_block_id == VJ_WORKFLOW_INVALID_ID || nested_scope.children.empty() ||
            nested_scope.next_item_index > nested_scope.item_count) {
            delete snapshot;
            return nullptr;
        }
        for (const ParallelChild& child : nested_scope.children) {
            for (const Frame& frame : child.frames) {
                const auto block_it = runtime->blocks.find(frame.block_id);
                if (block_it == runtime->blocks.end() ||
                    frame.next_operation_index > block_it->second.operations.size()) {
                    delete snapshot;
                    return nullptr;
                }
            }
        }
        snapshot->retry_for_each_scopes.push_back(nested_scope);
    }
    snapshot->next_suspension_id = runtime->next_suspension_id;
    for (const PendingSuspension& pending : runtime->pending_suspensions) {
        const bool retry_pending = snapshot->has_retry_scope && pending.owner == SuspensionOwner::RETRY &&
            retry_scope_for(pending.parallel_operation_id) != nullptr;
        const bool parallel_pending = pending.owner == SuspensionOwner::PARALLEL &&
            std::any_of(snapshot->retry_parallel_scopes.begin(),
                        snapshot->retry_parallel_scopes.end(),
                        [&pending](const ParallelScope& scope) {
                            return pending.parallel_operation_id == scope.operation_id &&
                                   pending.child_index < scope.children.size();
                        });
        const bool for_each_pending = pending.owner == SuspensionOwner::FOR_EACH &&
            std::any_of(snapshot->retry_for_each_scopes.begin(),
                        snapshot->retry_for_each_scopes.end(),
                        [&pending](const ForEachScope& scope) {
                            return pending.parallel_operation_id == scope.operation_id &&
                                   pending.child_index < scope.children.size();
                        });
        if ((pending.suspension.kind != VJ_WORKFLOW_SUSPENSION_WAIT &&
             pending.suspension.kind != VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT) ||
             (pending.owner != SuspensionOwner::ROOT && !retry_pending && !parallel_pending &&
             !for_each_pending)) {
            delete snapshot;
            return nullptr;
        }
        snapshot->pending_suspensions.push_back(pending.suspension);
        snapshot->pending_records.push_back(pending);
    }
    {
        std::lock_guard<std::mutex> const lock(runtime->selected_choices_mutex);
        if (!runtime->selected_choices.empty()) {
            delete snapshot;
            return nullptr;
        }
    }
    {
        std::lock_guard<std::mutex> const lock(runtime->selected_races_mutex);
        if (runtime->selected_races.empty()) {
            delete snapshot;
            return nullptr;
        }
        snapshot->selected_races = runtime->selected_races;
    }
    {
        std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
        for (const auto& [operation_id, value] : runtime->operation_results) {
            MapResultValue copied;
            if (!snapshot_value_copy(value, &copied) ||
                !snapshot->operation_results.emplace(operation_id, std::move(copied)).second) {
                delete snapshot;
                return nullptr;
            }
            snapshot_value_rebind(&snapshot->operation_results.at(operation_id));
        }
    }
    return snapshot;
}

void vj_workflow_race_snapshot_destroy(VjWorkflowRaceSnapshot* snapshot) {
    delete snapshot;
}

VjWorkflowRuntime* vj_workflow_runtime_restore_race_suspension(
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks,
    const VjWorkflowRaceSnapshot* snapshot) {
    if (workflow == nullptr || snapshot == nullptr || snapshot->frames.empty() ||
        snapshot->pending_suspensions.empty() || snapshot->next_suspension_id == 0 ||
        snapshot->selected_races.empty()) return nullptr;
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, callbacks);
    if (runtime == nullptr) return nullptr;
    for (const Frame& frame : snapshot->frames) {
        const auto block_it = runtime->blocks.find(frame.block_id);
        if (frame.block_id == VJ_WORKFLOW_INVALID_ID || block_it == runtime->blocks.end() ||
            frame.next_operation_index > block_it->second.operations.size()) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
    }
    for (const VjWorkflowPendingSuspension& pending : snapshot->pending_suspensions) {
        if (pending.suspension_id == 0 || pending.operation_id == VJ_WORKFLOW_INVALID_ID ||
            (pending.kind != VJ_WORKFLOW_SUSPENSION_WAIT &&
             pending.kind != VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT)) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
    }
    for (const auto& [operation_id, child_index] : snapshot->selected_races) {
        const auto operation_it = runtime->operations.find(operation_id);
        if (operation_it == runtime->operations.end() ||
            operation_it->second.spec.kind != VJ_WORKFLOW_OPERATION_RACE ||
            child_index >= operation_it->second.children.size()) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
    }
    if (snapshot->has_retry_scope) {
        const RetryScope& retry_scope = snapshot->retry_scope;
        const auto operation_it = runtime->operations.find(retry_scope.operation_id);
        if (operation_it == runtime->operations.end() ||
            operation_it->second.spec.kind != VJ_WORKFLOW_OPERATION_RETRY ||
            retry_scope.body_block_id == VJ_WORKFLOW_INVALID_ID ||
            retry_scope.parent_frame_depth >= snapshot->frames.size() ||
            retry_scope.attempt == 0 || retry_scope.attempt >= retry_scope.max_attempts ||
            retry_scope.children.size() != 1 ||
            (retry_scope.children.front().frames.empty() &&
             snapshot->retry_parallel_scopes.empty() && snapshot->retry_for_each_scopes.empty())) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
        for (const Frame& frame : retry_scope.children.front().frames) {
            const auto block_it = runtime->blocks.find(frame.block_id);
            if (frame.block_id == VJ_WORKFLOW_INVALID_ID || block_it == runtime->blocks.end() ||
                frame.next_operation_index > block_it->second.operations.size()) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
        }
        for (const TryScope& try_scope : snapshot->retry_try_scopes) {
            if (try_scope.owner != SuspensionOwner::RETRY ||
                try_scope.owner_operation_id != retry_scope.operation_id || try_scope.child_index != 0 ||
                try_scope.parent_frame_depth >= retry_scope.children.front().frames.size() ||
                try_scope.active_frame_depth >= retry_scope.children.front().frames.size() ||
                try_scope.active_frame_depth <= try_scope.parent_frame_depth ||
                (try_scope.phase != TryPhase::BODY && try_scope.phase != TryPhase::CATCH &&
                 try_scope.phase != TryPhase::FINALLY) ||
                (try_scope.catch_block_id == VJ_WORKFLOW_INVALID_ID &&
                 try_scope.finally_block_id == VJ_WORKFLOW_INVALID_ID)) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
        }
        for (const TimeoutScope& timeout_scope : snapshot->retry_timeout_scopes) {
            const auto timeout_it = runtime->operations.find(timeout_scope.operation_id);
            if (timeout_scope.owner != SuspensionOwner::RETRY ||
                timeout_scope.owner_operation_id != retry_scope.operation_id ||
                timeout_scope.child_index != 0 || timeout_it == runtime->operations.end() ||
                timeout_it->second.spec.kind != VJ_WORKFLOW_OPERATION_TIMEOUT ||
                timeout_scope.timeout_block_id == VJ_WORKFLOW_INVALID_ID ||
                runtime->blocks.find(timeout_scope.timeout_block_id) == runtime->blocks.end() ||
                timeout_scope.parent_frame_depth >= retry_scope.children.front().frames.size() ||
                timeout_scope.body_frame_depth >= retry_scope.children.front().frames.size() ||
                timeout_scope.body_frame_depth <= timeout_scope.parent_frame_depth) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
        }
        for (const ParallelScope& nested_scope : snapshot->retry_parallel_scopes) {
            const auto nested_it = runtime->operations.find(nested_scope.operation_id);
            if (nested_it == runtime->operations.end() ||
                (nested_it->second.spec.kind != VJ_WORKFLOW_OPERATION_PARALLEL &&
                 nested_it->second.spec.kind != VJ_WORKFLOW_OPERATION_JOIN) ||
                nested_scope.children.empty()) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
            for (const ParallelChild& child : nested_scope.children) {
                for (const Frame& frame : child.frames) {
                    const auto block_it = runtime->blocks.find(frame.block_id);
                    if (block_it == runtime->blocks.end() ||
                        frame.next_operation_index > block_it->second.operations.size()) {
                        vj_workflow_runtime_destroy(runtime);
                        return nullptr;
                    }
                }
            }
        }
        for (const ForEachScope& nested_scope : snapshot->retry_for_each_scopes) {
            const auto nested_it = runtime->operations.find(nested_scope.operation_id);
            if (nested_it == runtime->operations.end() ||
                nested_it->second.spec.kind != VJ_WORKFLOW_OPERATION_FOR_EACH ||
                nested_scope.body_block_id == VJ_WORKFLOW_INVALID_ID ||
                nested_scope.children.empty() || nested_scope.next_item_index > nested_scope.item_count) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
            for (const ParallelChild& child : nested_scope.children) {
                for (const Frame& frame : child.frames) {
                    const auto block_it = runtime->blocks.find(frame.block_id);
                    if (block_it == runtime->blocks.end() ||
                        frame.next_operation_index > block_it->second.operations.size()) {
                        vj_workflow_runtime_destroy(runtime);
                        return nullptr;
                    }
                }
            }
        }
        if (snapshot->pending_records.empty() ||
            std::any_of(snapshot->pending_records.begin(), snapshot->pending_records.end(),
                        [&retry_scope, snapshot](const PendingSuspension& pending) {
                            const bool retry_pending = pending.owner == SuspensionOwner::RETRY &&
                                pending.parallel_operation_id == retry_scope.operation_id &&
                                pending.child_index == 0;
                            const bool parallel_pending = pending.owner == SuspensionOwner::PARALLEL &&
                                std::any_of(snapshot->retry_parallel_scopes.begin(),
                                            snapshot->retry_parallel_scopes.end(),
                                            [&pending](const ParallelScope& scope) {
                                                return pending.parallel_operation_id == scope.operation_id &&
                                                       pending.child_index < scope.children.size();
                                            });
                            const bool for_each_pending = pending.owner == SuspensionOwner::FOR_EACH &&
                                std::any_of(snapshot->retry_for_each_scopes.begin(),
                                            snapshot->retry_for_each_scopes.end(),
                                            [&pending](const ForEachScope& scope) {
                                                return pending.parallel_operation_id == scope.operation_id &&
                                                       pending.child_index < scope.children.size();
                                            });
                            return !retry_pending && !parallel_pending && !for_each_pending;
                        })) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
    }
    runtime->frames = snapshot->frames;
    for (const TryScope& try_scope : snapshot->try_scopes) {
        if (try_scope.owner != SuspensionOwner::ROOT ||
            try_scope.parent_frame_depth >= runtime->frames.size() ||
            try_scope.active_frame_depth >= runtime->frames.size() ||
            try_scope.active_frame_depth <= try_scope.parent_frame_depth ||
            (try_scope.phase != TryPhase::BODY && try_scope.phase != TryPhase::CATCH &&
             try_scope.phase != TryPhase::FINALLY) ||
            (try_scope.catch_block_id == VJ_WORKFLOW_INVALID_ID &&
             try_scope.finally_block_id == VJ_WORKFLOW_INVALID_ID)) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
        runtime->try_scopes.push_back(try_scope);
    }
    for (const TimeoutScope& timeout_scope : snapshot->timeout_scopes) {
        const auto operation_it = runtime->operations.find(timeout_scope.operation_id);
        if (timeout_scope.owner != SuspensionOwner::ROOT || operation_it == runtime->operations.end() ||
            operation_it->second.spec.kind != VJ_WORKFLOW_OPERATION_TIMEOUT ||
            timeout_scope.timeout_block_id == VJ_WORKFLOW_INVALID_ID ||
            runtime->blocks.find(timeout_scope.timeout_block_id) == runtime->blocks.end() ||
            timeout_scope.parent_frame_depth >= runtime->frames.size() ||
            timeout_scope.body_frame_depth >= runtime->frames.size() ||
            timeout_scope.body_frame_depth <= timeout_scope.parent_frame_depth) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
        runtime->timeout_scopes.push_back(timeout_scope);
    }
    if (snapshot->has_retry_scope) {
        runtime->parallel_scopes.insert(runtime->parallel_scopes.end(),
                                        snapshot->retry_parallel_scopes.begin(),
                                        snapshot->retry_parallel_scopes.end());
        runtime->for_each_scopes.insert(runtime->for_each_scopes.end(),
                                        snapshot->retry_for_each_scopes.begin(),
                                        snapshot->retry_for_each_scopes.end());
        runtime->try_scopes.insert(runtime->try_scopes.end(), snapshot->retry_try_scopes.begin(),
                                   snapshot->retry_try_scopes.end());
        runtime->timeout_scopes.insert(runtime->timeout_scopes.end(),
                                       snapshot->retry_timeout_scopes.begin(),
                                       snapshot->retry_timeout_scopes.end());
        if (!snapshot->retry_scopes.empty()) {
            runtime->retry_scopes.insert(runtime->retry_scopes.end(), snapshot->retry_scopes.begin(),
                                         snapshot->retry_scopes.end());
        } else {
            runtime->retry_scopes.push_back(snapshot->retry_scope);
        }
    }
    runtime->next_suspension_id = snapshot->next_suspension_id;
    runtime->pending_suspensions.reserve(snapshot->pending_suspensions.size());
    if (snapshot->has_retry_scope) {
        runtime->pending_suspensions = snapshot->pending_records;
    } else {
        for (const VjWorkflowPendingSuspension& pending : snapshot->pending_suspensions) {
            runtime->pending_suspensions.push_back(
                PendingSuspension{pending, SuspensionOwner::ROOT, VJ_WORKFLOW_INVALID_ID, 0});
        }
    }
    {
        std::lock_guard<std::mutex> const lock(runtime->selected_races_mutex);
        runtime->selected_races = snapshot->selected_races;
    }
    {
        std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
        for (const auto& [operation_id, value] : snapshot->operation_results) {
            MapResultValue copied;
            if (!snapshot_value_copy(value, &copied) ||
                !runtime->operation_results.emplace(operation_id, std::move(copied)).second) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
            snapshot_value_rebind(&runtime->operation_results.at(operation_id));
        }
    }
    runtime->status.store(VJ_WORKFLOW_RUNTIME_SUSPENDED);
    return runtime;
}

size_t vj_workflow_race_snapshot_serialized_size(
    const VjWorkflowRaceSnapshot* snapshot) {
    if (snapshot == nullptr || snapshot->frames.empty() ||
        snapshot->pending_suspensions.empty() || snapshot->selected_races.empty()) return 0;
    constexpr size_t header_words = 13;
    constexpr size_t frame_words = 4;
    constexpr size_t try_scope_words = 9;
    constexpr size_t timeout_scope_words = 7;
    constexpr size_t retry_words = 7;
    constexpr size_t pending_words = 6;
    constexpr size_t race_words = 2;
    constexpr size_t parallel_scope_header_words = 2;
    constexpr size_t for_each_scope_header_words = 5;
    if (snapshot->frames.size() > (SIZE_MAX / sizeof(uint64_t) - header_words) / frame_words ||
        snapshot->timeout_scopes.size() > SIZE_MAX / sizeof(uint64_t) / timeout_scope_words ||
        snapshot->retry_try_scopes.size() > SIZE_MAX / sizeof(uint64_t) / try_scope_words ||
        snapshot->retry_timeout_scopes.size() > SIZE_MAX / sizeof(uint64_t) / timeout_scope_words ||
        snapshot->retry_parallel_scopes.size() > SIZE_MAX / sizeof(uint64_t) / parallel_scope_header_words ||
        snapshot->retry_for_each_scopes.size() > SIZE_MAX / sizeof(uint64_t) / for_each_scope_header_words ||
        (snapshot->has_retry_scope && snapshot->retry_scope.children.size() != 1) ||
        (snapshot->has_retry_scope && !snapshot->retry_scope.children.empty() &&
         snapshot->retry_scope.children.front().frames.size() >
             SIZE_MAX / sizeof(uint64_t) / frame_words) ||
        snapshot->try_scopes.size() > SIZE_MAX / sizeof(uint64_t) / try_scope_words ||
        snapshot->pending_suspensions.size() > SIZE_MAX / sizeof(uint64_t) / pending_words ||
        snapshot->selected_races.size() > SIZE_MAX / sizeof(uint64_t) / race_words) return 0;
    size_t result_size = 0;
    for (const auto& [operation_id, value] : snapshot->operation_results) {
        (void)operation_id;
        const size_t value_size = snapshot_value_size(value);
        if (value_size == 0 || result_size > SIZE_MAX - sizeof(uint64_t) - value_size) return 0;
        result_size += sizeof(uint64_t) + value_size;
    }
    size_t words = header_words + snapshot->frames.size() * frame_words +
        snapshot->try_scopes.size() * try_scope_words +
        snapshot->timeout_scopes.size() * timeout_scope_words +
        snapshot->retry_try_scopes.size() * try_scope_words +
        snapshot->retry_timeout_scopes.size() * timeout_scope_words +
        (snapshot->has_retry_scope
             ? retry_words + snapshot->retry_scope.children.front().frames.size() * frame_words
             : 0) +
        snapshot->pending_suspensions.size() * pending_words +
        snapshot->selected_races.size() * race_words;
    if (snapshot->has_retry_scope && snapshot->retry_scopes.size() > 1) {
        words += 2;
        for (size_t index = 1; index < snapshot->retry_scopes.size(); ++index) {
            const RetryScope& scope = snapshot->retry_scopes[index];
            if (scope.children.size() != 1 || scope.children.front().frames.size() >
                (SIZE_MAX - words - kRetryScopeExtensionWords) / frame_words) return 0;
            words += kRetryScopeExtensionWords + scope.children.front().frames.size() * frame_words;
        }
    }
    for (const ParallelScope& scope : snapshot->retry_parallel_scopes) {
        if (scope.children.size() > (SIZE_MAX - words) / parallel_scope_header_words) return 0;
        words += parallel_scope_header_words;
        for (const ParallelChild& child : scope.children) {
            if (child.frames.size() > (SIZE_MAX - words - 1) / frame_words) return 0;
            words += 1 + child.frames.size() * frame_words;
        }
    }
    for (const ForEachScope& scope : snapshot->retry_for_each_scopes) {
        if (scope.children.size() > (SIZE_MAX - words) / for_each_scope_header_words) return 0;
        words += for_each_scope_header_words;
        for (const ParallelChild& child : scope.children) {
            if (child.frames.size() > (SIZE_MAX - words - 1) / frame_words) return 0;
            words += 1 + child.frames.size() * frame_words;
        }
    }
    const size_t base = words > SIZE_MAX / sizeof(uint64_t) ? 0 : words * sizeof(uint64_t);
    return base == 0 || result_size > SIZE_MAX - base ? 0 : base + result_size;
}

bool vj_workflow_race_snapshot_serialize(
    const VjWorkflowRaceSnapshot* snapshot, uint8_t* out_data, size_t out_size) {
    const size_t expected = vj_workflow_race_snapshot_serialized_size(snapshot);
    if (expected == 0 || out_data == nullptr || out_size != expected) return false;
    uint8_t* cursor = out_data;
    const auto write64 = [&cursor](uint64_t value) {
        std::memcpy(cursor, &value, sizeof(value));
        cursor += sizeof(value);
    };
    write64(static_cast<uint64_t>(VjWorkflowRaceSnapshotVersion::Current));
    write64(snapshot->frames.size());
    write64(snapshot->pending_suspensions.size());
    write64(snapshot->selected_races.size());
    write64(snapshot->next_suspension_id);
    write64(snapshot->operation_results.size());
    write64(snapshot->try_scopes.size());
    write64(snapshot->timeout_scopes.size());
    write64(snapshot->has_retry_scope ? 1 : 0);
    write64(snapshot->retry_try_scopes.size());
    write64(snapshot->retry_timeout_scopes.size());
    write64(snapshot->retry_parallel_scopes.size());
    write64(snapshot->retry_for_each_scopes.size());
    for (const Frame& frame : snapshot->frames) {
        write64(frame.block_id);
        write64(frame.next_operation_index);
        write64(frame.execution_context.iteration_index);
        write64(frame.execution_context.has_iteration ? 1 : 0);
    }
    for (const TryScope& try_scope : snapshot->try_scopes) {
        write64(static_cast<uint64_t>(try_scope.owner));
        write64(try_scope.owner_operation_id);
        write64(try_scope.child_index);
        write64(try_scope.parent_frame_depth);
        write64(try_scope.active_frame_depth);
        write64(try_scope.catch_block_id);
        write64(try_scope.finally_block_id);
        write64(static_cast<uint64_t>(try_scope.phase));
        write64(try_scope.propagate_failure ? 1 : 0);
    }
    for (const TimeoutScope& timeout_scope : snapshot->timeout_scopes) {
        write64(static_cast<uint64_t>(timeout_scope.owner));
        write64(timeout_scope.owner_operation_id);
        write64(timeout_scope.child_index);
        write64(timeout_scope.operation_id);
        write64(timeout_scope.parent_frame_depth);
        write64(timeout_scope.body_frame_depth);
        write64(timeout_scope.timeout_block_id);
    }
    if (snapshot->has_retry_scope) {
        write64(snapshot->retry_scope.operation_id);
        write64(snapshot->retry_scope.body_block_id);
        write64(snapshot->retry_scope.parent_frame_depth);
        write64(snapshot->retry_scope.attempt);
        write64(snapshot->retry_scope.max_attempts);
        write64(snapshot->retry_scope.children.size());
        write64(snapshot->retry_scope.children.front().frames.size());
        for (const Frame& frame : snapshot->retry_scope.children.front().frames) {
            write64(frame.block_id);
            write64(frame.next_operation_index);
            write64(frame.execution_context.iteration_index);
            write64(frame.execution_context.has_iteration ? 1 : 0);
        }
        if (snapshot->retry_scopes.size() > 1) {
            write64(kRetryScopeExtensionMagic);
            write64(snapshot->retry_scopes.size() - 1);
            for (size_t index = 1; index < snapshot->retry_scopes.size(); ++index) {
                const RetryScope& scope = snapshot->retry_scopes[index];
                write64(static_cast<uint64_t>(scope.owner));
                write64(scope.owner_operation_id);
                write64(scope.owner_child_index);
                write64(scope.parallel_scope_depth);
                write64(scope.for_each_scope_depth);
                write64(scope.operation_id);
                write64(scope.body_block_id);
                write64(scope.parent_frame_depth);
                write64(scope.attempt);
                write64(scope.max_attempts);
                write64(scope.children.size());
                write64(scope.children.front().frames.size());
                for (const Frame& frame : scope.children.front().frames) {
                    write64(frame.block_id);
                    write64(frame.next_operation_index);
                    write64(frame.execution_context.iteration_index);
                    write64(frame.execution_context.has_iteration ? 1 : 0);
                }
            }
        }
    }
    for (const TryScope& try_scope : snapshot->retry_try_scopes) {
        write64(static_cast<uint64_t>(try_scope.owner));
        write64(try_scope.owner_operation_id);
        write64(try_scope.child_index);
        write64(try_scope.parent_frame_depth);
        write64(try_scope.active_frame_depth);
        write64(try_scope.catch_block_id);
        write64(try_scope.finally_block_id);
        write64(static_cast<uint64_t>(try_scope.phase));
        write64(try_scope.propagate_failure ? 1 : 0);
    }
    for (const TimeoutScope& timeout_scope : snapshot->retry_timeout_scopes) {
        write64(static_cast<uint64_t>(timeout_scope.owner));
        write64(timeout_scope.owner_operation_id);
        write64(timeout_scope.child_index);
        write64(timeout_scope.operation_id);
        write64(timeout_scope.parent_frame_depth);
        write64(timeout_scope.body_frame_depth);
        write64(timeout_scope.timeout_block_id);
    }
    for (const ParallelScope& scope : snapshot->retry_parallel_scopes) {
        write64(scope.operation_id);
        write64(scope.children.size());
        for (const ParallelChild& child : scope.children) {
            write64(child.frames.size());
            for (const Frame& frame : child.frames) {
                write64(frame.block_id);
                write64(frame.next_operation_index);
                write64(frame.execution_context.iteration_index);
                write64(frame.execution_context.has_iteration ? 1 : 0);
            }
        }
    }
    for (const ForEachScope& scope : snapshot->retry_for_each_scopes) {
        write64(scope.operation_id);
        write64(scope.body_block_id);
        write64(scope.item_count);
        write64(scope.next_item_index);
        write64(scope.children.size());
        for (const ParallelChild& child : scope.children) {
            write64(child.frames.size());
            for (const Frame& frame : child.frames) {
                write64(frame.block_id);
                write64(frame.next_operation_index);
                write64(frame.execution_context.iteration_index);
                write64(frame.execution_context.has_iteration ? 1 : 0);
            }
        }
    }
    for (const PendingSuspension& pending : snapshot->pending_records) {
        write64(static_cast<uint64_t>(pending.suspension.kind));
        write64(pending.suspension.operation_id);
        write64(pending.suspension.suspension_id);
        write64(static_cast<uint64_t>(pending.owner));
        write64(pending.parallel_operation_id);
        write64(pending.child_index);
    }
    std::vector<VjWorkflowOperationId> operation_ids;
    operation_ids.reserve(snapshot->selected_races.size());
    for (const auto& [operation_id, child_index] : snapshot->selected_races) {
        (void)child_index;
        operation_ids.push_back(operation_id);
    }
    std::sort(operation_ids.begin(), operation_ids.end());
    for (const VjWorkflowOperationId operation_id : operation_ids) {
        write64(operation_id);
        write64(snapshot->selected_races.at(operation_id));
    }
    operation_ids.clear();
    operation_ids.reserve(snapshot->operation_results.size());
    for (const auto& [operation_id, value] : snapshot->operation_results) {
        (void)value;
        operation_ids.push_back(operation_id);
    }
    std::sort(operation_ids.begin(), operation_ids.end());
    for (const VjWorkflowOperationId operation_id : operation_ids) {
        write64(operation_id);
        snapshot_write_value(&cursor, snapshot->operation_results.at(operation_id));
    }
    return cursor == out_data + out_size;
}

VjWorkflowRaceSnapshot* vj_workflow_race_snapshot_deserialize(
    const uint8_t* data, size_t size) {
    if (data == nullptr || size < 6 * sizeof(uint64_t)) return nullptr;
    const uint8_t* cursor = data;
    const uint8_t* const end = data + size;
    const auto read64 = [&cursor, end](uint64_t* value) {
        if (static_cast<size_t>(end - cursor) < sizeof(*value)) return false;
        std::memcpy(value, cursor, sizeof(*value));
        cursor += sizeof(*value);
        return true;
    };
    uint64_t abi = 0, frame_count = 0, pending_count = 0, race_count = 0, next_id = 0,
             result_count = 0;
    if (!read64(&abi)) return nullptr;
    const auto version = static_cast<VjWorkflowRaceSnapshotVersion>(abi);
    if (!vj_workflow_race_snapshot_version_supported(version) ||
        !read64(&frame_count) || !read64(&pending_count) || !read64(&race_count) ||
        !read64(&next_id) || !read64(&result_count) || frame_count == 0 || pending_count == 0 ||
        race_count == 0 ||
        next_id == 0 || frame_count > SIZE_MAX || pending_count > SIZE_MAX ||
        race_count > SIZE_MAX || result_count > SIZE_MAX) return nullptr;
    uint64_t try_scope_count = 0;
    if (vj_workflow_race_snapshot_version_at_least(
            version, VjWorkflowRaceSnapshotVersion::TryScopesV3) &&
        (!read64(&try_scope_count) || try_scope_count > SIZE_MAX)) return nullptr;
    uint64_t timeout_scope_count = 0;
    if (vj_workflow_race_snapshot_version_at_least(
            version, VjWorkflowRaceSnapshotVersion::TimeoutScopesV4) &&
        (!read64(&timeout_scope_count) || timeout_scope_count > SIZE_MAX)) return nullptr;
    uint64_t retry_scope_count = 0;
    if (vj_workflow_race_snapshot_version_at_least(
            version, VjWorkflowRaceSnapshotVersion::RetryScopeV5) &&
        (!read64(&retry_scope_count) || retry_scope_count > 1)) return nullptr;
    uint64_t retry_try_scope_count = 0;
    uint64_t retry_timeout_scope_count = 0;
    if (vj_workflow_race_snapshot_version_at_least(
            version, VjWorkflowRaceSnapshotVersion::RetryNestedScopesV6) &&
        (!read64(&retry_try_scope_count) || !read64(&retry_timeout_scope_count) ||
         retry_try_scope_count > SIZE_MAX || retry_timeout_scope_count > SIZE_MAX ||
         (retry_scope_count == 0 && (retry_try_scope_count != 0 || retry_timeout_scope_count != 0)))) {
        return nullptr;
    }
    uint64_t retry_parallel_scope_count = 0;
    uint64_t retry_for_each_scope_count = 0;
    if (vj_workflow_race_snapshot_version_at_least(
            version, VjWorkflowRaceSnapshotVersion::RetryParallelScopesV7) &&
        (!read64(&retry_parallel_scope_count) || !read64(&retry_for_each_scope_count) ||
         retry_parallel_scope_count > SIZE_MAX || retry_for_each_scope_count > SIZE_MAX ||
         ((retry_scope_count == 0) && (retry_parallel_scope_count != 0 || retry_for_each_scope_count != 0)))) {
        return nullptr;
    }
    auto* snapshot = new (std::nothrow) VjWorkflowRaceSnapshot{};
    if (snapshot == nullptr) return nullptr;
    snapshot->next_suspension_id = next_id;
    snapshot->frames.resize(static_cast<size_t>(frame_count));
    for (Frame& frame : snapshot->frames) {
        uint64_t block = 0, index = 0, iteration = 0, has_iteration = 0;
        if (!read64(&block) || !read64(&index) || !read64(&iteration) ||
            !read64(&has_iteration) || block == VJ_WORKFLOW_INVALID_ID || has_iteration > 1) {
            delete snapshot;
            return nullptr;
        }
        frame = Frame{static_cast<VjWorkflowBlockId>(block), static_cast<size_t>(index),
                       VjWorkflowExecutionContext{iteration, has_iteration != 0}};
    }
    const auto read_nested_frame = [&read64](Frame* frame) {
        uint64_t index = 0;
        uint64_t has_iteration = 0;
        if (!read64(&frame->block_id) || !read64(&index) ||
            !read64(&frame->execution_context.iteration_index) || !read64(&has_iteration) ||
            index > SIZE_MAX || has_iteration > 1 || frame->block_id == VJ_WORKFLOW_INVALID_ID) {
            return false;
        }
        frame->next_operation_index = static_cast<size_t>(index);
        frame->execution_context.has_iteration = has_iteration != 0;
        return true;
    };
    snapshot->try_scopes.resize(static_cast<size_t>(try_scope_count));
    for (TryScope& try_scope : snapshot->try_scopes) {
        uint64_t owner = 0, owner_operation = 0, child_index = 0,
                 parent_depth = 0, active_depth = 0, catch_block = 0,
                 finally_block = 0, phase = 0, propagate = 0;
        if (!read64(&owner) || !read64(&owner_operation) || !read64(&child_index) ||
            !read64(&parent_depth) || !read64(&active_depth) || !read64(&catch_block) ||
            !read64(&finally_block) || !read64(&phase) || !read64(&propagate) ||
            owner != static_cast<uint64_t>(SuspensionOwner::ROOT) || parent_depth > SIZE_MAX ||
            active_depth > SIZE_MAX || phase > static_cast<uint64_t>(TryPhase::FINALLY) ||
            propagate > 1 || (catch_block == VJ_WORKFLOW_INVALID_ID &&
                              finally_block == VJ_WORKFLOW_INVALID_ID) ||
            static_cast<size_t>(parent_depth) >= snapshot->frames.size() ||
            static_cast<size_t>(active_depth) >= snapshot->frames.size() ||
            static_cast<size_t>(active_depth) <= static_cast<size_t>(parent_depth)) {
            delete snapshot;
            return nullptr;
        }
        try_scope = TryScope{SuspensionOwner::ROOT,
            static_cast<VjWorkflowOperationId>(owner_operation),
            static_cast<size_t>(child_index), static_cast<size_t>(parent_depth),
            static_cast<size_t>(active_depth), static_cast<VjWorkflowBlockId>(catch_block),
            static_cast<VjWorkflowBlockId>(finally_block), static_cast<TryPhase>(phase),
            propagate != 0};
    }
    snapshot->timeout_scopes.resize(static_cast<size_t>(timeout_scope_count));
    for (TimeoutScope& timeout_scope : snapshot->timeout_scopes) {
        uint64_t owner = 0, owner_operation = 0, child_index = 0, operation = 0,
                 parent_depth = 0, body_depth = 0, timeout_block = 0;
        if (!read64(&owner) || !read64(&owner_operation) || !read64(&child_index) ||
            !read64(&operation) || !read64(&parent_depth) || !read64(&body_depth) ||
            !read64(&timeout_block) || owner != static_cast<uint64_t>(SuspensionOwner::ROOT) ||
            operation == VJ_WORKFLOW_INVALID_ID || timeout_block == VJ_WORKFLOW_INVALID_ID ||
            parent_depth > SIZE_MAX || body_depth > SIZE_MAX ||
            static_cast<size_t>(body_depth) <= static_cast<size_t>(parent_depth) ||
            static_cast<size_t>(body_depth) >= snapshot->frames.size() ||
            static_cast<size_t>(parent_depth) >= snapshot->frames.size()) {
            delete snapshot;
            return nullptr;
        }
        timeout_scope = TimeoutScope{SuspensionOwner::ROOT,
            static_cast<VjWorkflowOperationId>(owner_operation), static_cast<size_t>(child_index),
            static_cast<VjWorkflowOperationId>(operation), static_cast<size_t>(parent_depth),
            static_cast<size_t>(body_depth), static_cast<VjWorkflowBlockId>(timeout_block)};
    }
    if (vj_workflow_race_snapshot_version_at_least(
            version, VjWorkflowRaceSnapshotVersion::RetryScopeV5) && retry_scope_count == 1) {
        uint64_t operation = 0, body = 0, parent = 0, attempt = 0, maximum = 0,
                 child_count = 0, child_frame_count = 0;
        if (!read64(&operation) || !read64(&body) || !read64(&parent) || !read64(&attempt) ||
            !read64(&maximum) || !read64(&child_count) || !read64(&child_frame_count) ||
            operation == VJ_WORKFLOW_INVALID_ID || body == VJ_WORKFLOW_INVALID_ID ||
            parent > SIZE_MAX || attempt == 0 || attempt >= maximum || child_count != 1 ||
            (child_frame_count == 0 && retry_parallel_scope_count == 0 &&
             retry_for_each_scope_count == 0) || child_frame_count > SIZE_MAX) {
            delete snapshot;
            return nullptr;
        }
        snapshot->has_retry_scope = true;
        snapshot->retry_scope = RetryScope{SuspensionOwner::ROOT, VJ_WORKFLOW_INVALID_ID, 0, 0, 0,
            static_cast<VjWorkflowOperationId>(operation), static_cast<VjWorkflowBlockId>(body),
            static_cast<size_t>(parent), attempt, maximum, {ParallelChild{{}}}};
        snapshot->retry_scope.children.front().frames.resize(static_cast<size_t>(child_frame_count));
        for (Frame& frame : snapshot->retry_scope.children.front().frames) {
            uint64_t block = 0, index = 0, iteration = 0, has_iteration = 0;
            if (!read64(&block) || !read64(&index) || !read64(&iteration) ||
                !read64(&has_iteration) || block == VJ_WORKFLOW_INVALID_ID || index > SIZE_MAX ||
                has_iteration > 1) {
                delete snapshot;
                return nullptr;
            }
            frame = Frame{static_cast<VjWorkflowBlockId>(block), static_cast<size_t>(index),
                          VjWorkflowExecutionContext{iteration, has_iteration != 0}};
        }
        snapshot->retry_scopes.push_back(snapshot->retry_scope);
        if (vj_workflow_race_snapshot_version_at_least(
                version, VjWorkflowRaceSnapshotVersion::Current) &&
            static_cast<size_t>(end - cursor) >= sizeof(uint64_t)) {
            uint64_t marker = 0;
            std::memcpy(&marker, cursor, sizeof(marker));
            if (marker == kRetryScopeExtensionMagic) {
                uint64_t nested_count = 0;
                if (!read64(&marker) || !read64(&nested_count) || nested_count == 0 || nested_count > 1024) {
                    delete snapshot;
                    return nullptr;
                }
                for (uint64_t nested = 0; nested < nested_count; ++nested) {
                    uint64_t owner = 0, owner_operation = 0, owner_child = 0,
                             parallel_depth = 0, for_each_depth = 0, nested_operation = 0,
                             nested_body = 0, parent = 0, attempt = 0, maximum = 0,
                             child_count = 0, child_frame_count = 0;
                    if (!read64(&owner) || !read64(&owner_operation) || !read64(&owner_child) ||
                        !read64(&parallel_depth) || !read64(&for_each_depth) || !read64(&nested_operation) ||
                        !read64(&nested_body) || !read64(&parent) || !read64(&attempt) || !read64(&maximum) ||
                        !read64(&child_count) || !read64(&child_frame_count) ||
                        owner > static_cast<uint64_t>(SuspensionOwner::RETRY) || owner_operation == VJ_WORKFLOW_INVALID_ID ||
                        nested_operation == VJ_WORKFLOW_INVALID_ID || nested_body == VJ_WORKFLOW_INVALID_ID ||
                        owner_child > SIZE_MAX || parallel_depth > SIZE_MAX || for_each_depth > SIZE_MAX ||
                        parent > SIZE_MAX || attempt == 0 || attempt >= maximum || child_count != 1 ||
                        child_frame_count > SIZE_MAX) {
                        delete snapshot;
                        return nullptr;
                    }
                    RetryScope scope{static_cast<SuspensionOwner>(owner),
                        static_cast<VjWorkflowOperationId>(owner_operation), static_cast<size_t>(owner_child),
                        static_cast<size_t>(parallel_depth), static_cast<size_t>(for_each_depth),
                        static_cast<VjWorkflowOperationId>(nested_operation), static_cast<VjWorkflowBlockId>(nested_body),
                        static_cast<size_t>(parent), attempt, maximum, {ParallelChild{{}}}};
                    scope.children.front().frames.resize(static_cast<size_t>(child_frame_count));
                    for (Frame& frame : scope.children.front().frames) {
                        uint64_t block = 0, index = 0, iteration = 0, has_iteration = 0;
                        if (!read64(&block) || !read64(&index) || !read64(&iteration) || !read64(&has_iteration) ||
                            block == VJ_WORKFLOW_INVALID_ID || index > SIZE_MAX || has_iteration > 1) {
                            delete snapshot;
                            return nullptr;
                        }
                        frame = Frame{static_cast<VjWorkflowBlockId>(block), static_cast<size_t>(index),
                                      VjWorkflowExecutionContext{iteration, has_iteration != 0}};
                    }
                    snapshot->retry_scopes.push_back(std::move(scope));
                }
            }
        }
        if (vj_workflow_race_snapshot_version_at_least(
                version, VjWorkflowRaceSnapshotVersion::RetryNestedScopesV6)) {
            snapshot->retry_try_scopes.resize(static_cast<size_t>(retry_try_scope_count));
            snapshot->retry_timeout_scopes.resize(static_cast<size_t>(retry_timeout_scope_count));
            const size_t child_frame_count_value =
                snapshot->retry_scope.children.front().frames.size();
            if (!read_retry_try_scopes(read64, snapshot->retry_try_scopes, operation,
                                       child_frame_count_value) ||
                !read_retry_timeout_scopes(read64, snapshot->retry_timeout_scopes, operation,
                                           child_frame_count_value)) {
                delete snapshot;
                return nullptr;
            }
        }
        if (vj_workflow_race_snapshot_version_at_least(
                version, VjWorkflowRaceSnapshotVersion::RetryParallelScopesV7)) {
            snapshot->retry_parallel_scopes.resize(static_cast<size_t>(retry_parallel_scope_count));
            snapshot->retry_for_each_scopes.resize(static_cast<size_t>(retry_for_each_scope_count));
            if (!read_retry_parallel_scopes(read64, read_nested_frame,
                                            snapshot->retry_parallel_scopes) ||
                !read_retry_for_each_scopes(read64, read_nested_frame,
                                            snapshot->retry_for_each_scopes)) {
                delete snapshot;
                return nullptr;
            }
        }
    }
    snapshot->pending_suspensions.resize(static_cast<size_t>(pending_count));
    snapshot->pending_records.reserve(static_cast<size_t>(pending_count));
    for (VjWorkflowPendingSuspension& pending : snapshot->pending_suspensions) {
        uint64_t kind = 0, operation = 0, suspension = 0;
        if (!read64(&kind) || !read64(&operation) || !read64(&suspension) ||
            operation == VJ_WORKFLOW_INVALID_ID || suspension == 0 ||
            (kind != VJ_WORKFLOW_SUSPENSION_WAIT && kind != VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT)) {
            delete snapshot;
            return nullptr;
        }
        pending = VjWorkflowPendingSuspension{
            static_cast<VjWorkflowSuspensionKind>(kind),
            static_cast<VjWorkflowOperationId>(operation), suspension};
        if (vj_workflow_race_snapshot_version_at_least(
                version, VjWorkflowRaceSnapshotVersion::RetryScopeV5)) {
            uint64_t owner = 0, owner_operation = 0, child_index = 0;
            if (!read64(&owner) || !read64(&owner_operation) || !read64(&child_index) ||
                owner > static_cast<uint64_t>(SuspensionOwner::RETRY) || child_index > SIZE_MAX) {
                delete snapshot;
                return nullptr;
            }
            snapshot->pending_records.push_back(PendingSuspension{
                pending, static_cast<SuspensionOwner>(owner),
                static_cast<VjWorkflowOperationId>(owner_operation),
                static_cast<size_t>(child_index)});
        } else {
            snapshot->pending_records.push_back(
                PendingSuspension{pending, SuspensionOwner::ROOT, VJ_WORKFLOW_INVALID_ID, 0});
        }
    }
    for (uint64_t index = 0; index < race_count; ++index) {
        uint64_t operation = 0, child = 0;
        if (!read64(&operation) || !read64(&child) || operation == VJ_WORKFLOW_INVALID_ID ||
            child > UINT32_MAX || !snapshot->selected_races.emplace(
                static_cast<VjWorkflowOperationId>(operation), static_cast<uint32_t>(child)).second) {
            delete snapshot;
            return nullptr;
        }
    }
    for (uint64_t index = 0; index < result_count; ++index) {
        uint64_t operation = 0;
        MapResultValue value;
        if (!read64(&operation) || operation == VJ_WORKFLOW_INVALID_ID ||
            !snapshot_read_value(&cursor, end, &value) ||
            !snapshot->operation_results.emplace(
                static_cast<VjWorkflowOperationId>(operation), std::move(value)).second) {
            delete snapshot;
            return nullptr;
        }
        snapshot_value_rebind(&snapshot->operation_results.at(
            static_cast<VjWorkflowOperationId>(operation)));
    }
    if (snapshot->has_retry_scope) {
        if (snapshot->pending_records.empty() ||
            std::any_of(snapshot->pending_records.begin(), snapshot->pending_records.end(),
                        [&snapshot](const PendingSuspension& pending) {
                            const bool retry_pending = pending.owner == SuspensionOwner::RETRY &&
                                std::any_of(snapshot->retry_scopes.begin(), snapshot->retry_scopes.end(),
                                    [&pending](const RetryScope& scope) {
                                        return pending.parallel_operation_id == scope.operation_id &&
                                               pending.child_index == scope.owner_child_index;
                                    });
                            const bool parallel_pending = !snapshot->retry_parallel_scopes.empty() &&
                                pending.owner == SuspensionOwner::PARALLEL &&
                                std::any_of(snapshot->retry_parallel_scopes.begin(),
                                            snapshot->retry_parallel_scopes.end(),
                                            [&pending](const ParallelScope& scope) {
                                                return pending.parallel_operation_id == scope.operation_id &&
                                                       pending.child_index < scope.children.size();
                                            });
                            const bool for_each_pending = pending.owner == SuspensionOwner::FOR_EACH &&
                                std::any_of(snapshot->retry_for_each_scopes.begin(),
                                            snapshot->retry_for_each_scopes.end(),
                                            [&pending](const ForEachScope& scope) {
                                                return pending.parallel_operation_id == scope.operation_id &&
                                                       pending.child_index < scope.children.size();
                                            });
                            return !retry_pending && !parallel_pending && !for_each_pending;
                        })) {
            delete snapshot;
            return nullptr;
        }
    } else if (abi >= 5 &&
               std::any_of(snapshot->pending_records.begin(), snapshot->pending_records.end(),
                           [](const PendingSuspension& pending) {
                               return pending.owner != SuspensionOwner::ROOT;
                           })) {
        delete snapshot;
        return nullptr;
    }
    if (cursor != end) {
        delete snapshot;
        return nullptr;
    }
    return snapshot;
}

bool vj_workflow_runtime_request_map_checkpoint(VjWorkflowRuntime* runtime) {
    if (runtime == nullptr || runtime->status.load() != VJ_WORKFLOW_RUNTIME_RUNNING ||
        runtime->map_scopes.size() != 1) return false;
    std::lock_guard<std::mutex> const lock(runtime->map_checkpoint_mutex);
    runtime->map_checkpoint_requested = true;
    return true;
}

VjWorkflowMapReduceSnapshot* vj_workflow_runtime_snapshot_map_reduce_suspension(
    const VjWorkflowRuntime* runtime) {
    if (runtime == nullptr) return nullptr;
    auto* snapshot = new (std::nothrow) VjWorkflowMapReduceSnapshot{};
    if (snapshot == nullptr) {
        delete snapshot;
        return nullptr;
    }
    if (runtime->status.load() == VJ_WORKFLOW_RUNTIME_RUNNING && runtime->map_scopes.size() == 1) {
        std::unique_lock<std::mutex> lock(runtime->map_checkpoint_mutex);
        runtime->map_checkpoint_requested = true;
        runtime->map_checkpoint_cv.wait(lock, [runtime]() {
            return runtime->map_checkpoint_ready ||
                   runtime->status.load() != VJ_WORKFLOW_RUNTIME_RUNNING ||
                   runtime->map_scopes.empty();
        });
        if (!runtime->map_checkpoint_ready || runtime->map_scopes.size() != 1 ||
            runtime->frames.size() != 1) {
            delete snapshot;
            return nullptr;
        }
        const MapScope& scope = runtime->map_scopes.front();
        const Frame& frame = runtime->frames.front();
        snapshot->active_map = true;
        snapshot->active_map_operation_id = scope.operation_id;
        snapshot->active_map_body_block_id = scope.body_block_id;
        snapshot->active_map_task_operation_id = scope.task_operation_id;
        snapshot->active_map_item_count = scope.item_count;
        snapshot->active_map_next_item_index = scope.next_item_index;
        snapshot->active_map_worker_limit = scope.worker_limit;
        snapshot->root_snapshot = VjWorkflowRuntimeSnapshot{
            VJ_WORKFLOW_RUNTIME_SNAPSHOT_ABI_VERSION, frame.block_id,
            static_cast<uint64_t>(frame.next_operation_index), frame.execution_context,
            VjWorkflowPendingSuspension{}};
        snapshot->active_map_results.reserve(static_cast<size_t>(scope.next_item_index));
        for (uint64_t index = 0; index < scope.next_item_index; ++index) {
            const MapResultValue& value = scope.results[static_cast<size_t>(index)];
            MapResultValue copied;
            if (!snapshot_value_copy(value, &copied)) {
                delete snapshot;
                return nullptr;
            }
            snapshot->active_map_results.push_back(std::move(copied));
            snapshot_value_rebind(&snapshot->active_map_results.back());
        }
        snapshot->active_map_compensations = scope.item_compensations;
        lock.unlock();
    } else if (runtime->status.load() == VJ_WORKFLOW_RUNTIME_SUSPENDED &&
               runtime->map_scopes.size() == 1 && runtime->map_checkpoint_ready) {
        const MapScope& scope = runtime->map_scopes.front();
        const Frame& frame = runtime->frames.front();
        snapshot->active_map = true;
        snapshot->active_map_operation_id = scope.operation_id;
        snapshot->active_map_body_block_id = scope.body_block_id;
        snapshot->active_map_task_operation_id = scope.task_operation_id;
        snapshot->active_map_item_count = scope.item_count;
        snapshot->active_map_next_item_index = scope.next_item_index;
        snapshot->active_map_worker_limit = scope.worker_limit;
        snapshot->root_snapshot = VjWorkflowRuntimeSnapshot{
            VJ_WORKFLOW_RUNTIME_SNAPSHOT_ABI_VERSION, frame.block_id,
            static_cast<uint64_t>(frame.next_operation_index), frame.execution_context,
            VjWorkflowPendingSuspension{}};
        snapshot->active_map_results.reserve(static_cast<size_t>(scope.next_item_index));
        for (uint64_t index = 0; index < scope.next_item_index; ++index) {
            MapResultValue copied;
            if (!snapshot_value_copy(scope.results[static_cast<size_t>(index)], &copied)) {
                delete snapshot;
                return nullptr;
            }
            snapshot->active_map_results.push_back(std::move(copied));
            snapshot_value_rebind(&snapshot->active_map_results.back());
        }
        snapshot->active_map_compensations = scope.item_compensations;
    } else if (!vj_workflow_runtime_snapshot_root_suspension(runtime, &snapshot->root_snapshot)) {
        delete snapshot;
        return nullptr;
    }
    std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
    if (!snapshot->active_map && runtime->map_results.empty() && runtime->reduce_results.empty() &&
        runtime->operation_results.empty()) {
        delete snapshot;
        return nullptr;
    }
    for (const auto& [operation_id, values] : runtime->map_results) {
        auto& destination = snapshot->map_results[operation_id];
        destination.reserve(values.size());
        for (const MapResultValue& value : values) {
            MapResultValue copied;
            if (!snapshot_value_copy(value, &copied)) {
                delete snapshot;
                return nullptr;
            }
            destination.push_back(std::move(copied));
            snapshot_value_rebind(&destination.back());
        }
    }
    for (const auto& [operation_id, value] : runtime->reduce_results) {
        MapResultValue copied;
        if (!snapshot_value_copy(value, &copied)) {
            delete snapshot;
            return nullptr;
        }
        auto [it, inserted] = snapshot->reduce_results.emplace(operation_id, std::move(copied));
        if (!inserted) { delete snapshot; return nullptr; }
        snapshot_value_rebind(&it->second);
    }
    for (const auto& [operation_id, value] : runtime->operation_results) {
        MapResultValue copied;
        if (!snapshot_value_copy(value, &copied)) {
            delete snapshot;
            return nullptr;
        }
        auto [it, inserted] = snapshot->operation_results.emplace(operation_id, std::move(copied));
        if (!inserted) { delete snapshot; return nullptr; }
        snapshot_value_rebind(&it->second);
    }
    return snapshot;
}

void vj_workflow_map_reduce_snapshot_destroy(VjWorkflowMapReduceSnapshot* snapshot) {
    delete snapshot;
}

VjWorkflowRuntime* vj_workflow_runtime_restore_map_reduce_suspension(
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks,
    const VjWorkflowMapReduceSnapshot* snapshot) {
    if (snapshot == nullptr) return nullptr;
    if (snapshot->active_map) {
        VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, callbacks);
        if (runtime == nullptr || snapshot->root_snapshot.block_id == VJ_WORKFLOW_INVALID_ID ||
            snapshot->active_map_operation_id == VJ_WORKFLOW_INVALID_ID ||
            snapshot->active_map_body_block_id == VJ_WORKFLOW_INVALID_ID ||
            snapshot->active_map_task_operation_id == VJ_WORKFLOW_INVALID_ID ||
            snapshot->active_map_next_item_index > snapshot->active_map_item_count ||
            snapshot->active_map_worker_limit == 0 ||
            snapshot->active_map_results.size() != snapshot->active_map_next_item_index ||
            !snapshot_values_match_map_type(runtime, snapshot->active_map_operation_id,
                                             snapshot->active_map_results)) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
        const auto block_it = runtime->blocks.find(snapshot->root_snapshot.block_id);
        if (block_it == runtime->blocks.end() ||
            snapshot->root_snapshot.next_operation_index >= block_it->second.operations.size() ||
            block_it->second.operations[snapshot->root_snapshot.next_operation_index] !=
                snapshot->active_map_operation_id) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
        runtime->frames.push_back(Frame{snapshot->root_snapshot.block_id,
                                        static_cast<size_t>(snapshot->root_snapshot.next_operation_index),
                                        snapshot->root_snapshot.execution_context});
        runtime->map_scopes.push_back(MapScope{
            snapshot->active_map_operation_id, snapshot->active_map_body_block_id,
            snapshot->active_map_task_operation_id, snapshot->active_map_item_count,
            snapshot->active_map_next_item_index, snapshot->active_map_worker_limit,
            std::vector<MapResultValue>(static_cast<size_t>(snapshot->active_map_item_count)),
            snapshot->active_map_compensations});
        auto& results = runtime->map_scopes.front().results;
        for (size_t index = 0; index < snapshot->active_map_results.size(); ++index) {
            if (!snapshot_value_copy(snapshot->active_map_results[index], &results[index])) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
            snapshot_value_rebind(&results[index]);
        }
        for (const CompensationEntry& entry : runtime->map_scopes.front().item_compensations) {
            if (entry.block_id == VJ_WORKFLOW_INVALID_ID ||
                !runtime->blocks.contains(entry.block_id) ||
                block_requires_child_suspension(runtime, entry.block_id)) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
        }
        runtime->status.store(VJ_WORKFLOW_RUNTIME_CREATED);
        return runtime;
    }
    VjWorkflowRuntime* runtime = vj_workflow_runtime_restore_root_suspension(
        workflow, callbacks, &snapshot->root_snapshot);
    if (runtime == nullptr) return nullptr;
    {
        std::lock_guard<std::mutex> const lock(runtime->map_results_mutex);
        for (const auto& [operation_id, values] : snapshot->map_results) {
            if (!snapshot_values_match_map_type(runtime, operation_id, values)) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
            auto& destination = runtime->map_results[operation_id];
            destination.reserve(values.size());
            for (const MapResultValue& value : values) {
                MapResultValue copied;
                if (!snapshot_value_copy(value, &copied)) {
                    vj_workflow_runtime_destroy(runtime);
                    return nullptr;
                }
                destination.push_back(std::move(copied));
                snapshot_value_rebind(&destination.back());
            }
        }
        for (const auto& [operation_id, value] : snapshot->reduce_results) {
            const VjWorkflowOperationId source_map = reduce_source_map(runtime, operation_id);
            if (source_map == VJ_WORKFLOW_INVALID_ID) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
            std::vector<MapResultValue> single_value{value};
            if (!snapshot_values_match_map_type(runtime, source_map, single_value)) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
            MapResultValue copied;
            if (!snapshot_value_copy(value, &copied)) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
            auto [it, inserted] = runtime->reduce_results.emplace(operation_id, std::move(copied));
            if (!inserted) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
            snapshot_value_rebind(&it->second);
        }
        for (const auto& [operation_id, value] : snapshot->operation_results) {
            MapResultValue copied;
            if (!snapshot_value_copy(value, &copied)) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
            auto [it, inserted] = runtime->operation_results.emplace(operation_id, std::move(copied));
            if (!inserted) {
                vj_workflow_runtime_destroy(runtime);
                return nullptr;
            }
            snapshot_value_rebind(&it->second);
        }
    }
    return runtime;
}

size_t vj_workflow_map_reduce_snapshot_serialized_size(
    const VjWorkflowMapReduceSnapshot* snapshot) {
    if (snapshot == nullptr) return 0;
    const size_t header = sizeof(uint32_t) + (15 * sizeof(uint64_t));
    const size_t map_size = snapshot_vector_map_size(snapshot->map_results);
    const size_t reduce_size = snapshot_single_map_size(snapshot->reduce_results);
    const size_t operation_size = snapshot_single_map_size(snapshot->operation_results);
    size_t active_size = snapshot->active_map ? sizeof(uint64_t) : 0;
    if (snapshot->active_map) {
        for (const MapResultValue& value : snapshot->active_map_results) {
            const size_t value_size = snapshot_value_size(value);
            if (value_size == 0 || active_size > SIZE_MAX - value_size) return 0;
            active_size += value_size;
        }
        const size_t entry_size = 4 * sizeof(uint64_t);
        if (snapshot->active_map_compensations.size() >
            (SIZE_MAX - active_size - sizeof(uint64_t)) / entry_size) return 0;
        active_size += sizeof(uint64_t) + snapshot->active_map_compensations.size() * entry_size;
    }
    if (!snapshot->active_map && (map_size == 0 || reduce_size == 0 || operation_size == 0)) return 0;
    if (header > SIZE_MAX - map_size || header + map_size > SIZE_MAX - reduce_size ||
        header + map_size + reduce_size > SIZE_MAX - operation_size) return 0;
    const size_t base = header + map_size + reduce_size + operation_size;
    return active_size > SIZE_MAX - base ? 0 : base + active_size;
}

bool vj_workflow_map_reduce_snapshot_serialize(
    const VjWorkflowMapReduceSnapshot* snapshot, uint8_t* out_data, size_t out_size) {
    const size_t expected = vj_workflow_map_reduce_snapshot_serialized_size(snapshot);
    if (expected == 0 || out_data == nullptr || out_size != expected) return false;
    uint8_t* cursor = out_data;
    const auto write64 = [&cursor](uint64_t value) {
        std::memcpy(cursor, &value, sizeof(value));
        cursor += sizeof(value);
    };
    write64(snapshot->active_map ? 1 : 0);
    write64(VJ_WORKFLOW_MAP_REDUCE_SNAPSHOT_ABI_VERSION);
    std::memcpy(cursor, &snapshot->root_snapshot.abi_version, sizeof(uint32_t));
    cursor += sizeof(uint32_t);
    write64(snapshot->root_snapshot.block_id);
    write64(snapshot->root_snapshot.next_operation_index);
    write64(snapshot->root_snapshot.execution_context.iteration_index);
    write64(snapshot->root_snapshot.execution_context.has_iteration ? 1 : 0);
    write64(static_cast<uint64_t>(snapshot->root_snapshot.pending_suspension.kind));
    write64(snapshot->root_snapshot.pending_suspension.operation_id);
    write64(snapshot->root_snapshot.pending_suspension.suspension_id);
    write64(snapshot->active_map_operation_id);
    write64(snapshot->active_map_body_block_id);
    write64(snapshot->active_map_task_operation_id);
    write64(snapshot->active_map_item_count);
    write64(snapshot->active_map_next_item_index);
    write64(snapshot->active_map_worker_limit);
    const auto write_vector_map = [&cursor, &write64](
        const std::unordered_map<VjWorkflowOperationId, std::vector<MapResultValue>>& values) {
        std::vector<VjWorkflowOperationId> ids;
        ids.reserve(values.size());
        for (const auto& [operation_id, entries] : values) {
            (void)entries;
            ids.push_back(operation_id);
        }
        std::sort(ids.begin(), ids.end());
        write64(ids.size());
        for (const VjWorkflowOperationId operation_id : ids) {
            const auto& entries = values.at(operation_id);
            write64(operation_id);
            write64(entries.size());
            for (const MapResultValue& value : entries) snapshot_write_value(&cursor, value);
        }
    };
    const auto write_single_map = [&cursor, &write64](
        const std::unordered_map<VjWorkflowOperationId, MapResultValue>& values) {
        std::vector<VjWorkflowOperationId> ids;
        ids.reserve(values.size());
        for (const auto& [operation_id, value] : values) {
            (void)value;
            ids.push_back(operation_id);
        }
        std::sort(ids.begin(), ids.end());
        write64(ids.size());
        for (const VjWorkflowOperationId operation_id : ids) {
            write64(operation_id);
            snapshot_write_value(&cursor, values.at(operation_id));
        }
    };
    if (snapshot->active_map) {
        write64(snapshot->active_map_results.size());
        for (const MapResultValue& value : snapshot->active_map_results) {
            snapshot_write_value(&cursor, value);
        }
        write64(snapshot->active_map_compensations.size());
        for (const CompensationEntry& entry : snapshot->active_map_compensations) {
            write64(entry.block_id);
            write64(entry.execution_context.iteration_index);
            write64(entry.execution_context.has_iteration ? 1 : 0);
            write64(entry.operation_id);
        }
    }
    write_vector_map(snapshot->map_results);
    write_single_map(snapshot->reduce_results);
    write_single_map(snapshot->operation_results);
    return cursor == out_data + out_size;
}

VjWorkflowMapReduceSnapshot* vj_workflow_map_reduce_snapshot_deserialize(
    const uint8_t* data, size_t size) {
    if (data == nullptr || size < sizeof(uint32_t) + (15 * sizeof(uint64_t))) return nullptr;
    const uint8_t* cursor = data;
    const uint8_t* const end = data + size;
    const auto read64 = [&cursor, end](uint64_t* value) {
        if (static_cast<size_t>(end - cursor) < sizeof(*value)) return false;
        std::memcpy(value, cursor, sizeof(*value));
        cursor += sizeof(*value);
        return true;
    };
    uint32_t abi_version = 0;
    uint64_t active_map = 0, snapshot_abi_version = 0;
    if (!read64(&active_map) || active_map > 1 ||
        !read64(&snapshot_abi_version) ||
        snapshot_abi_version != VJ_WORKFLOW_MAP_REDUCE_SNAPSHOT_ABI_VERSION) return nullptr;
    if (static_cast<size_t>(end - cursor) < sizeof(abi_version)) return nullptr;
    std::memcpy(&abi_version, cursor, sizeof(abi_version));
    cursor += sizeof(abi_version);
    uint64_t block = 0, index = 0, iteration = 0, has_iteration = 0;
    uint64_t kind = 0, operation = 0, suspension = 0;
    uint64_t active_operation = 0, active_body = 0, active_task = 0;
    uint64_t active_item_count = 0, active_next = 0, active_worker = 0;
    if (!read64(&block) || !read64(&index) || !read64(&iteration) || !read64(&has_iteration) ||
        !read64(&kind) || !read64(&operation) || !read64(&suspension) ||
        !read64(&active_operation) || !read64(&active_body) || !read64(&active_task) ||
        !read64(&active_item_count) || !read64(&active_next) || !read64(&active_worker) ||
        abi_version != VJ_WORKFLOW_RUNTIME_SNAPSHOT_ABI_VERSION || has_iteration > 1 ||
        index > SIZE_MAX || (active_map == 0 && (operation == VJ_WORKFLOW_INVALID_ID ||
        suspension == 0 || (kind != VJ_WORKFLOW_SUSPENSION_WAIT &&
                            kind != VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT))) ||
        (active_map != 0 && (active_operation == VJ_WORKFLOW_INVALID_ID ||
                             active_body == VJ_WORKFLOW_INVALID_ID ||
                             active_task == VJ_WORKFLOW_INVALID_ID || active_worker == 0 ||
                             active_next > active_item_count))) return nullptr;
    auto* snapshot = new (std::nothrow) VjWorkflowMapReduceSnapshot{};
    if (snapshot == nullptr) return nullptr;
    snapshot->root_snapshot = VjWorkflowRuntimeSnapshot{
        abi_version, static_cast<VjWorkflowBlockId>(block), index,
        VjWorkflowExecutionContext{iteration, has_iteration != 0},
        VjWorkflowPendingSuspension{static_cast<VjWorkflowSuspensionKind>(kind),
                                    static_cast<VjWorkflowOperationId>(operation), suspension}};
    snapshot->active_map = active_map != 0;
    snapshot->active_map_operation_id = static_cast<VjWorkflowOperationId>(active_operation);
    snapshot->active_map_body_block_id = static_cast<VjWorkflowBlockId>(active_body);
    snapshot->active_map_task_operation_id = static_cast<VjWorkflowOperationId>(active_task);
    snapshot->active_map_item_count = active_item_count;
    snapshot->active_map_next_item_index = active_next;
    snapshot->active_map_worker_limit = active_worker;
    const auto read_count = [&read64](uint64_t* count) {
        return read64(count) && *count <= SIZE_MAX;
    };
    if (snapshot->active_map) {
        uint64_t active_count = 0;
        if (!read_count(&active_count) || active_count != active_next || active_count > SIZE_MAX) {
            delete snapshot; return nullptr;
        }
        snapshot->active_map_results.resize(static_cast<size_t>(active_count));
        for (MapResultValue& value : snapshot->active_map_results) {
            if (!snapshot_read_value(&cursor, end, &value)) { delete snapshot; return nullptr; }
        }
        uint64_t compensation_count = 0;
        if (!read_count(&compensation_count)) { delete snapshot; return nullptr; }
        snapshot->active_map_compensations.resize(static_cast<size_t>(compensation_count));
        for (CompensationEntry& entry : snapshot->active_map_compensations) {
            uint64_t block_id = 0;
            uint64_t iteration = 0;
            uint64_t has_iteration = 0;
            uint64_t operation_id = 0;
            if (!read64(&block_id) || !read64(&iteration) || !read64(&has_iteration) ||
                !read64(&operation_id) || block_id == VJ_WORKFLOW_INVALID_ID ||
                has_iteration > 1 || operation_id == VJ_WORKFLOW_INVALID_ID) {
                delete snapshot;
                return nullptr;
            }
            entry = CompensationEntry{static_cast<VjWorkflowBlockId>(block_id),
                                      VjWorkflowExecutionContext{iteration, has_iteration != 0},
                                      static_cast<VjWorkflowOperationId>(operation_id)};
        }
    }
    uint64_t map_count = 0;
    if (!read_count(&map_count)) { delete snapshot; return nullptr; }
    for (uint64_t map_index = 0; map_index < map_count; ++map_index) {
        uint64_t operation_id = 0, value_count = 0;
        if (!read64(&operation_id) || !read_count(&value_count) ||
            operation_id == VJ_WORKFLOW_INVALID_ID) { delete snapshot; return nullptr; }
        auto& values = snapshot->map_results[static_cast<VjWorkflowOperationId>(operation_id)];
        values.resize(static_cast<size_t>(value_count));
        for (MapResultValue& value : values) {
            if (!snapshot_read_value(&cursor, end, &value)) { delete snapshot; return nullptr; }
        }
    }
    const auto read_single_map = [&read64, &cursor, end](
        std::unordered_map<VjWorkflowOperationId, MapResultValue>* destination) {
        uint64_t count = 0;
        if (!read64(&count) || count > SIZE_MAX) return false;
        for (uint64_t index = 0; index < count; ++index) {
            uint64_t operation_id = 0;
            MapResultValue value;
            if (!read64(&operation_id) || operation_id == VJ_WORKFLOW_INVALID_ID ||
                !snapshot_read_value(&cursor, end, &value)) return false;
            auto [it, inserted] = destination->emplace(
                static_cast<VjWorkflowOperationId>(operation_id), std::move(value));
            if (!inserted) return false;
            snapshot_value_rebind(&it->second);
        }
        return true;
    };
    if (!read_single_map(&snapshot->reduce_results) ||
        !read_single_map(&snapshot->operation_results) || cursor != end) {
        delete snapshot;
        return nullptr;
    }
    return snapshot;
}

VjWorkflowCompensationSnapshot* vj_workflow_runtime_snapshot_compensation(
    const VjWorkflowRuntime* runtime) {
    if (runtime == nullptr || runtime->compensations.empty() || runtime->running_compensations) return nullptr;
    VjWorkflowRuntimeSnapshot root_snapshot{};
    if (!vj_workflow_runtime_snapshot_root_suspension(runtime, &root_snapshot)) return nullptr;
    for (const CompensationEntry& entry : runtime->compensations) {
        if (entry.block_id == VJ_WORKFLOW_INVALID_ID) return nullptr;
    }
    return new (std::nothrow) VjWorkflowCompensationSnapshot{root_snapshot, runtime->compensations};
}

void vj_workflow_compensation_snapshot_destroy(VjWorkflowCompensationSnapshot* snapshot) {
    delete snapshot;
}

VjWorkflowRuntime* vj_workflow_runtime_restore_compensation(
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks,
    const VjWorkflowCompensationSnapshot* snapshot) {
    if (snapshot == nullptr || snapshot->compensations.empty()) return nullptr;
    VjWorkflowRuntime* runtime = vj_workflow_runtime_restore_root_suspension(
        workflow, callbacks, &snapshot->root_snapshot);
    if (runtime == nullptr) return nullptr;
    for (const CompensationEntry& entry : snapshot->compensations) {
        if (entry.block_id == VJ_WORKFLOW_INVALID_ID || !runtime->blocks.contains(entry.block_id) ||
            block_requires_child_suspension(runtime, entry.block_id)) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
    }
    runtime->compensations = snapshot->compensations;
    return runtime;
}

size_t vj_workflow_compensation_snapshot_serialized_size(
    const VjWorkflowCompensationSnapshot* snapshot) {
    if (snapshot == nullptr || snapshot->compensations.empty()) return 0;
    const size_t header_size = (2 * sizeof(uint32_t)) + (8 * sizeof(uint64_t));
    const size_t entry_size = 4 * sizeof(uint64_t);
    if (snapshot->compensations.size() > (SIZE_MAX - header_size) / entry_size) return 0;
    return header_size + (snapshot->compensations.size() * entry_size);
}

bool vj_workflow_compensation_snapshot_serialize(
    const VjWorkflowCompensationSnapshot* snapshot, uint8_t* out_data, size_t out_size) {
    const size_t size = vj_workflow_compensation_snapshot_serialized_size(snapshot);
    if (size == 0 || out_data == nullptr || out_size != size) return false;
    uint8_t* cursor = out_data;
    const auto u32 = [&cursor](uint32_t value) { std::memcpy(cursor, &value, sizeof(value)); cursor += sizeof(value); };
    const auto u64 = [&cursor](uint64_t value) { std::memcpy(cursor, &value, sizeof(value)); cursor += sizeof(value); };
    const VjWorkflowRuntimeSnapshot& root = snapshot->root_snapshot;
    u32(2); u32(root.abi_version); u64(root.block_id); u64(root.next_operation_index);
    u64(root.execution_context.iteration_index); u64(root.execution_context.has_iteration ? 1 : 0);
    u64(static_cast<uint64_t>(root.pending_suspension.kind));
    u64(root.pending_suspension.operation_id); u64(root.pending_suspension.suspension_id);
    u64(snapshot->compensations.size());
    for (const CompensationEntry& entry : snapshot->compensations) {
        u64(entry.block_id); u64(entry.execution_context.iteration_index);
        u64(entry.execution_context.has_iteration ? 1 : 0); u64(entry.operation_id);
    }
    return cursor == out_data + out_size;
}

VjWorkflowCompensationSnapshot* vj_workflow_compensation_snapshot_deserialize(
    const uint8_t* data, size_t size) {
    const size_t header_size = (2 * sizeof(uint32_t)) + (8 * sizeof(uint64_t));
    if (data == nullptr || size < header_size) return nullptr;
    const uint8_t* cursor = data;
    const uint8_t* const end = data + size;
    const auto read32 = [&cursor, end](uint32_t* value) { if (static_cast<size_t>(end - cursor) < sizeof(*value)) return false; std::memcpy(value, cursor, sizeof(*value)); cursor += sizeof(*value); return true; };
    const auto read64 = [&cursor, end](uint64_t* value) { if (static_cast<size_t>(end - cursor) < sizeof(*value)) return false; std::memcpy(value, cursor, sizeof(*value)); cursor += sizeof(*value); return true; };
    uint32_t version = 0;
    uint32_t abi_version = 0;
    uint64_t block = 0;
    uint64_t index = 0;
    uint64_t iteration = 0;
    uint64_t has_iteration = 0;
    uint64_t kind = 0;
    uint64_t operation = 0;
    uint64_t suspension = 0;
    uint64_t count = 0;
    if (!read32(&version) || !read32(&abi_version) || (version != 1 && version != 2) ||
        !read64(&block) || !read64(&index) || !read64(&iteration) || !read64(&has_iteration) ||
        !read64(&kind) || !read64(&operation) || !read64(&suspension) || !read64(&count) ||
        abi_version != VJ_WORKFLOW_RUNTIME_SNAPSHOT_ABI_VERSION || block == VJ_WORKFLOW_INVALID_ID ||
        index > SIZE_MAX || has_iteration > 1 || operation == VJ_WORKFLOW_INVALID_ID || suspension == 0 ||
        (kind != VJ_WORKFLOW_SUSPENSION_WAIT && kind != VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT) ||
        count == 0 || count > SIZE_MAX) return nullptr;
    const size_t entry_size = (version == 1 ? 3 : 4) * sizeof(uint64_t);
    if (count > static_cast<uint64_t>(static_cast<size_t>(end - cursor) / entry_size)) return nullptr;
    auto* snapshot = new (std::nothrow) VjWorkflowCompensationSnapshot{
        VjWorkflowRuntimeSnapshot{abi_version, static_cast<VjWorkflowBlockId>(block), index,
            VjWorkflowExecutionContext{iteration, has_iteration != 0},
            VjWorkflowPendingSuspension{static_cast<VjWorkflowSuspensionKind>(kind),
                static_cast<VjWorkflowOperationId>(operation), suspension}}, {}};
    if (snapshot == nullptr) return nullptr;
    snapshot->compensations.resize(static_cast<size_t>(count));
    for (CompensationEntry& entry : snapshot->compensations) {
        uint64_t entry_block = 0;
        uint64_t entry_iteration = 0;
        uint64_t entry_has_iteration = 0;
        uint64_t entry_operation = VJ_WORKFLOW_INVALID_ID;
        if (!read64(&entry_block) || !read64(&entry_iteration) || !read64(&entry_has_iteration) ||
            (version == 2 && !read64(&entry_operation)) ||
            entry_block == VJ_WORKFLOW_INVALID_ID || entry_has_iteration > 1) {
            delete snapshot; return nullptr;
        }
        entry = CompensationEntry{static_cast<VjWorkflowBlockId>(entry_block),
            VjWorkflowExecutionContext{entry_iteration, entry_has_iteration != 0},
            static_cast<VjWorkflowOperationId>(entry_operation)};
    }
    if (cursor != end) { delete snapshot; return nullptr; }
    return snapshot;
}

VjWorkflowParallelSnapshot* vj_workflow_runtime_snapshot_parallel_suspension(
    const VjWorkflowRuntime* runtime) {
    if (runtime == nullptr || runtime->status.load() != VJ_WORKFLOW_RUNTIME_SUSPENDED ||
        runtime->parallel_scopes.size() != 1 || !runtime->for_each_scopes.empty() ||
        runtime->frames.empty() || runtime->pending_suspensions.empty()) {
        return nullptr;
    }
    const ParallelScope& scope = runtime->parallel_scopes.front();
    const auto operation_it = runtime->operations.find(scope.operation_id);
    if (operation_it == runtime->operations.end()) return nullptr;
    const VjWorkflowJoinMode expected_join_mode =
        operation_it->second.spec.kind == VJ_WORKFLOW_OPERATION_JOIN
            ? static_cast<VjWorkflowJoinMode>(operation_it->second.spec.numeric_value)
            : VJ_WORKFLOW_JOIN_MODE_NONE;
    if (scope.join_mode != expected_join_mode) return nullptr;
    for (const Frame& frame : runtime->frames) {
        const auto block_it = runtime->blocks.find(frame.block_id);
        if (block_it == runtime->blocks.end() || frame.next_operation_index > block_it->second.operations.size()) {
            return nullptr;
        }
    }
    for (size_t child_index = 0; child_index < scope.children.size(); ++child_index) {
        for (const Frame& frame : scope.children[child_index].frames) {
            const auto block_it = runtime->blocks.find(frame.block_id);
            if (block_it == runtime->blocks.end() || frame.next_operation_index > block_it->second.operations.size()) {
                return nullptr;
            }
        }
    }
    for (const PendingSuspension& pending : runtime->pending_suspensions) {
        if (pending.owner != SuspensionOwner::PARALLEL ||
            pending.parallel_operation_id != scope.operation_id ||
            pending.child_index >= scope.children.size() ||
            (pending.suspension.kind != VJ_WORKFLOW_SUSPENSION_WAIT &&
             pending.suspension.kind != VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT)) {
            return nullptr;
        }
        const ParallelChild& child = scope.children[pending.child_index];
        if (child.frames.empty()) {
            return nullptr;
        }
        const Frame& frame = child.frames.back();
        const auto block_it = runtime->blocks.find(frame.block_id);
        if (block_it == runtime->blocks.end() || frame.next_operation_index >= block_it->second.operations.size() ||
            block_it->second.operations[frame.next_operation_index] != pending.suspension.operation_id) {
            return nullptr;
        }
    }
    for (const TimeoutScope& timeout : runtime->timeout_scopes) {
        if (timeout.owner != SuspensionOwner::PARALLEL ||
            timeout.owner_operation_id != scope.operation_id ||
            timeout.child_index >= scope.children.size() ||
            timeout.operation_id == VJ_WORKFLOW_INVALID_ID ||
            timeout.timeout_block_id == VJ_WORKFLOW_INVALID_ID ||
            timeout.body_frame_depth < timeout.parent_frame_depth ||
            scope.children[timeout.child_index].frames.size() <= timeout.body_frame_depth) {
            return nullptr;
        }
    }
    for (const CompensationEntry& entry : runtime->compensations) {
        if (entry.block_id == VJ_WORKFLOW_INVALID_ID ||
            entry.operation_id == VJ_WORKFLOW_INVALID_ID ||
            !runtime->blocks.contains(entry.block_id) ||
            block_requires_child_suspension(runtime, entry.block_id)) {
            return nullptr;
        }
    }
    auto* snapshot = new (std::nothrow) VjWorkflowParallelSnapshot{
        runtime->frames, scope, runtime->timeout_scopes, runtime->pending_suspensions,
        runtime->compensations, runtime->next_suspension_id};
    return snapshot;
}

void vj_workflow_parallel_snapshot_destroy(VjWorkflowParallelSnapshot* snapshot) {
    delete snapshot;
}

bool vj_workflow_parallel_snapshot_operation_id(
    const VjWorkflowParallelSnapshot* snapshot, VjWorkflowOperationId* out_operation_id) {
    if (snapshot == nullptr || out_operation_id == nullptr ||
        snapshot->parallel_scope.operation_id == VJ_WORKFLOW_INVALID_ID) return false;
    *out_operation_id = snapshot->parallel_scope.operation_id;
    return true;
}

bool vj_workflow_parallel_snapshot_join_mode(
    const VjWorkflowParallelSnapshot* snapshot, VjWorkflowJoinMode* out_join_mode) {
    if (snapshot == nullptr || out_join_mode == nullptr) return false;
    *out_join_mode = snapshot->parallel_scope.join_mode;
    return true;
}

bool vj_workflow_parallel_snapshot_terminal_state(
    const VjWorkflowParallelSnapshot* snapshot, bool* out_terminal,
    bool* out_success, uint32_t* out_child_index) {
    if (snapshot == nullptr || out_terminal == nullptr || out_success == nullptr ||
        out_child_index == nullptr || snapshot->parallel_scope.terminal_child_index > UINT32_MAX) {
        return false;
    }
    *out_terminal = snapshot->parallel_scope.terminal;
    *out_success = snapshot->parallel_scope.terminal_success;
    *out_child_index = static_cast<uint32_t>(snapshot->parallel_scope.terminal_child_index);
    return true;
}

VjWorkflowRuntime* vj_workflow_runtime_restore_parallel_suspension(
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks,
    const VjWorkflowParallelSnapshot* snapshot) {
    if (snapshot == nullptr || snapshot->root_frames.empty() || snapshot->pending_suspensions.empty() ||
        snapshot->parallel_scope.children.empty() || snapshot->next_suspension_id == 0) {
        return nullptr;
    }
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, callbacks);
    if (runtime == nullptr) {
        return nullptr;
    }
    runtime->frames = snapshot->root_frames;
    const auto operation_it = runtime->operations.find(snapshot->parallel_scope.operation_id);
    if (operation_it == runtime->operations.end()) {
        vj_workflow_runtime_destroy(runtime);
        return nullptr;
    }
    const VjWorkflowJoinMode expected_join_mode =
        operation_it->second.spec.kind == VJ_WORKFLOW_OPERATION_JOIN
            ? static_cast<VjWorkflowJoinMode>(operation_it->second.spec.numeric_value)
            : VJ_WORKFLOW_JOIN_MODE_NONE;
    if (snapshot->parallel_scope.join_mode != expected_join_mode) {
        vj_workflow_runtime_destroy(runtime);
        return nullptr;
    }
    runtime->parallel_scopes.push_back(snapshot->parallel_scope);
    runtime->timeout_scopes = snapshot->timeout_scopes;
    runtime->pending_suspensions = snapshot->pending_suspensions;
    for (const CompensationEntry& entry : snapshot->compensations) {
        if (entry.block_id == VJ_WORKFLOW_INVALID_ID ||
            entry.operation_id == VJ_WORKFLOW_INVALID_ID ||
            !runtime->blocks.contains(entry.block_id) ||
            block_requires_child_suspension(runtime, entry.block_id)) {
            vj_workflow_runtime_destroy(runtime);
            return nullptr;
        }
    }
    runtime->compensations = snapshot->compensations;
    runtime->next_suspension_id = snapshot->next_suspension_id;
    runtime->status.store(VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowParallelSnapshot* verification = vj_workflow_runtime_snapshot_parallel_suspension(runtime);
    if (verification == nullptr) {
        vj_workflow_runtime_destroy(runtime);
        return nullptr;
    }
    vj_workflow_parallel_snapshot_destroy(verification);
    return runtime;
}

size_t vj_workflow_parallel_snapshot_serialized_size(
    const VjWorkflowParallelSnapshot* snapshot) {
    if (snapshot == nullptr || snapshot->root_frames.empty() ||
        snapshot->parallel_scope.children.empty() || snapshot->pending_suspensions.empty()) {
        return 0;
    }
    size_t size = sizeof(uint32_t) + (7 * sizeof(uint64_t));
    if (size > SIZE_MAX - (4 * sizeof(uint64_t)) -
        snapshot->parallel_scope.children.size() * (3 * sizeof(uint64_t))) return 0;
    size += 4 * sizeof(uint64_t) + snapshot->parallel_scope.children.size() * (3 * sizeof(uint64_t));
    const auto frame_size = 4 * sizeof(uint64_t);
    if (snapshot->root_frames.size() > (SIZE_MAX - size) / frame_size) return 0;
    size += snapshot->root_frames.size() * frame_size;
    for (const ParallelChild& child : snapshot->parallel_scope.children) {
        if (child.frames.size() > (SIZE_MAX - size - sizeof(uint64_t)) / frame_size) return 0;
        size += sizeof(uint64_t) + (child.frames.size() * frame_size);
    }
    const auto pending_size = 5 * sizeof(uint64_t);
    if (snapshot->pending_suspensions.size() > (SIZE_MAX - size) / pending_size) return 0;
    size += snapshot->pending_suspensions.size() * pending_size;
    const auto timeout_size = 5 * sizeof(uint64_t);
    if (snapshot->timeout_scopes.size() > (SIZE_MAX - size) / timeout_size) return 0;
    size += snapshot->timeout_scopes.size() * timeout_size;
    const auto compensation_size = 4 * sizeof(uint64_t);
    if (snapshot->compensations.size() > (SIZE_MAX - size) / compensation_size) return 0;
    return size + (snapshot->compensations.size() * compensation_size);
}

bool vj_workflow_parallel_snapshot_serialize(
    const VjWorkflowParallelSnapshot* snapshot, uint8_t* out_data, size_t out_size) {
    const size_t required_size = vj_workflow_parallel_snapshot_serialized_size(snapshot);
    if (required_size == 0 || out_data == nullptr || out_size != required_size) return false;
    uint8_t* cursor = out_data;
    const auto append_u32 = [&cursor](uint32_t value) {
        std::memcpy(cursor, &value, sizeof(value));
        cursor += sizeof(value);
    };
    const auto append_u64 = [&cursor](uint64_t value) {
        std::memcpy(cursor, &value, sizeof(value));
        cursor += sizeof(value);
    };
    append_u32(VJ_WORKFLOW_PARALLEL_SNAPSHOT_ABI_VERSION);
    append_u64(snapshot->next_suspension_id);
    append_u64(snapshot->parallel_scope.operation_id);
    append_u64(snapshot->root_frames.size());
    append_u64(snapshot->parallel_scope.children.size());
    append_u64(snapshot->pending_suspensions.size());
    append_u64(snapshot->timeout_scopes.size());
    append_u64(snapshot->compensations.size());
    append_u64(static_cast<uint64_t>(snapshot->parallel_scope.join_mode));
    append_u64(snapshot->parallel_scope.terminal ? 1 : 0);
    append_u64(snapshot->parallel_scope.terminal_success ? 1 : 0);
    append_u64(snapshot->parallel_scope.terminal_child_index);
    const auto append_frame = [&append_u64](const Frame& frame) {
        append_u64(frame.block_id);
        append_u64(frame.next_operation_index);
        append_u64(frame.execution_context.iteration_index);
        append_u64(frame.execution_context.has_iteration ? 1 : 0);
    };
    for (const Frame& frame : snapshot->root_frames) append_frame(frame);
    for (const ParallelChild& child : snapshot->parallel_scope.children) {
        append_u64(child.frames.size());
        append_u64(child.state);
        const size_t child_index = &child - snapshot->parallel_scope.children.data();
        append_u64(child_index < snapshot->parallel_scope.cancellation_requested.size()
                       ? snapshot->parallel_scope.cancellation_requested[child_index] : 0);
        append_u64(child_index < snapshot->parallel_scope.late_terminal.size()
                       ? snapshot->parallel_scope.late_terminal[child_index] : 0);
        for (const Frame& frame : child.frames) append_frame(frame);
    }
    for (const PendingSuspension& pending : snapshot->pending_suspensions) {
        append_u64(static_cast<uint64_t>(pending.suspension.kind));
        append_u64(pending.suspension.operation_id);
        append_u64(pending.suspension.suspension_id);
        append_u64(pending.parallel_operation_id);
        append_u64(pending.child_index);
    }
    for (const TimeoutScope& timeout : snapshot->timeout_scopes) {
        append_u64(timeout.operation_id);
        append_u64(timeout.child_index);
        append_u64(timeout.parent_frame_depth);
        append_u64(timeout.body_frame_depth);
        append_u64(timeout.timeout_block_id);
    }
    for (const CompensationEntry& entry : snapshot->compensations) {
        append_u64(entry.block_id);
        append_u64(entry.execution_context.iteration_index);
        append_u64(entry.execution_context.has_iteration ? 1 : 0);
        append_u64(entry.operation_id);
    }
    return cursor == out_data + out_size;
}

VjWorkflowParallelSnapshot* vj_workflow_parallel_snapshot_deserialize(
    const uint8_t* data, size_t size) {
    if (data == nullptr || size < sizeof(uint32_t) + (5 * sizeof(uint64_t))) {
        return nullptr;
    }
    const uint8_t* cursor = data;
    const uint8_t* const end = data + size;
    const auto read_u32 = [&cursor, end](uint32_t* value) {
        if (static_cast<size_t>(end - cursor) < sizeof(*value)) return false;
        std::memcpy(value, cursor, sizeof(*value));
        cursor += sizeof(*value);
        return true;
    };
    const auto read_u64 = [&cursor, end](uint64_t* value) {
        if (static_cast<size_t>(end - cursor) < sizeof(*value)) return false;
        std::memcpy(value, cursor, sizeof(*value));
        cursor += sizeof(*value);
        return true;
    };
    uint32_t version = 0;
    uint64_t next_suspension_id = 0;
    uint64_t operation_id = 0;
    uint64_t root_count = 0;
    uint64_t child_count = 0;
    uint64_t pending_count = 0;
    uint64_t timeout_count = 0;
    uint64_t compensation_count = 0;
    uint64_t join_mode = VJ_WORKFLOW_JOIN_MODE_NONE;
    uint64_t terminal = 0;
    uint64_t terminal_success = 0;
    uint64_t terminal_child_index = 0;
    if (!read_u32(&version) || (version != 1 && version != 2 && version != 3 && version != 4) ||
        !read_u64(&next_suspension_id) ||
        !read_u64(&operation_id) || !read_u64(&root_count) || !read_u64(&child_count) ||
        !read_u64(&pending_count) || (version >= 2 && !read_u64(&timeout_count)) ||
        (version >= 3 && !read_u64(&compensation_count)) ||
        (version >= 4 && (!read_u64(&join_mode) || !read_u64(&terminal) ||
                          !read_u64(&terminal_success) || !read_u64(&terminal_child_index))) ||
        next_suspension_id == 0 || operation_id == VJ_WORKFLOW_INVALID_ID ||
        root_count == 0 || child_count == 0 || pending_count == 0 ||
        root_count > SIZE_MAX || child_count > SIZE_MAX || pending_count > SIZE_MAX ||
        timeout_count > SIZE_MAX || compensation_count > SIZE_MAX) {
        return nullptr;
    }
    if (join_mode > VJ_WORKFLOW_JOIN_MODE_ANY || terminal > 1 || terminal_success > 1 ||
        join_mode == VJ_WORKFLOW_JOIN_MODE_NONE && terminal != 0 ||
        terminal && terminal_child_index >= child_count || terminal_child_index > SIZE_MAX) {
        return nullptr;
    }
    const auto read_frame = [&read_u64](Frame* frame) {
        uint64_t next_operation_index = 0;
        uint64_t has_iteration = 0;
        return read_u64(&frame->block_id) && read_u64(&next_operation_index) &&
               read_u64(&frame->execution_context.iteration_index) && read_u64(&has_iteration) &&
               (frame->next_operation_index = static_cast<size_t>(next_operation_index),
                has_iteration <= 1 && next_operation_index <= SIZE_MAX
                    ? (frame->execution_context.has_iteration = has_iteration != 0, true)
                    : false);
    };
    auto* snapshot = new (std::nothrow) VjWorkflowParallelSnapshot{};
    if (snapshot == nullptr) return nullptr;
    snapshot->next_suspension_id = next_suspension_id;
    snapshot->parallel_scope.operation_id = operation_id;
    snapshot->parallel_scope.join_mode = static_cast<VjWorkflowJoinMode>(join_mode);
    snapshot->parallel_scope.terminal = terminal != 0;
    snapshot->parallel_scope.terminal_success = terminal_success != 0;
    snapshot->parallel_scope.terminal_child_index = static_cast<size_t>(terminal_child_index);
    snapshot->root_frames.resize(static_cast<size_t>(root_count));
    for (Frame& frame : snapshot->root_frames) {
        if (!read_frame(&frame)) {
            delete snapshot;
            return nullptr;
        }
    }
    snapshot->parallel_scope.children.resize(static_cast<size_t>(child_count));
    for (ParallelChild& child : snapshot->parallel_scope.children) {
        uint64_t frame_count = 0;
        uint64_t child_state = 0;
        uint64_t cancellation_requested = 0;
        uint64_t late_terminal = 0;
        if (!read_u64(&frame_count) || (version >= 4 && !read_u64(&child_state)) ||
            (version >= 4 && (!read_u64(&cancellation_requested) || !read_u64(&late_terminal))) ||
            frame_count > SIZE_MAX || child_state > 3 || cancellation_requested > 1 || late_terminal > 1) {
            delete snapshot;
            return nullptr;
        }
        child.state = static_cast<uint8_t>(child_state);
        snapshot->parallel_scope.cancellation_requested.push_back(
            static_cast<uint8_t>(cancellation_requested));
        snapshot->parallel_scope.late_terminal.push_back(static_cast<uint8_t>(late_terminal));
        child.frames.resize(static_cast<size_t>(frame_count));
        for (Frame& frame : child.frames) {
            if (!read_frame(&frame)) {
                delete snapshot;
                return nullptr;
            }
        }
    }
    snapshot->pending_suspensions.resize(static_cast<size_t>(pending_count));
    for (PendingSuspension& pending : snapshot->pending_suspensions) {
        uint64_t kind = 0;
        uint64_t child_index = 0;
        if (!read_u64(&kind) || !read_u64(&pending.suspension.operation_id) ||
            !read_u64(&pending.suspension.suspension_id) || !read_u64(&pending.parallel_operation_id) ||
            !read_u64(&child_index) || child_index > SIZE_MAX ||
            (kind != VJ_WORKFLOW_SUSPENSION_WAIT && kind != VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT)) {
            delete snapshot;
            return nullptr;
        }
        pending.suspension.kind = static_cast<VjWorkflowSuspensionKind>(kind);
        pending.owner = SuspensionOwner::PARALLEL;
        pending.child_index = static_cast<size_t>(child_index);
    }
    snapshot->timeout_scopes.resize(static_cast<size_t>(timeout_count));
    for (TimeoutScope& timeout : snapshot->timeout_scopes) {
        uint64_t child_index = 0;
        uint64_t parent_frame_depth = 0;
        uint64_t body_frame_depth = 0;
        if (!read_u64(&timeout.operation_id) || !read_u64(&child_index) ||
            !read_u64(&parent_frame_depth) || !read_u64(&body_frame_depth) ||
            !read_u64(&timeout.timeout_block_id) || child_index > SIZE_MAX ||
            parent_frame_depth > SIZE_MAX || body_frame_depth > SIZE_MAX ||
            timeout.operation_id == VJ_WORKFLOW_INVALID_ID ||
            timeout.timeout_block_id == VJ_WORKFLOW_INVALID_ID ||
            body_frame_depth < parent_frame_depth) {
            delete snapshot;
            return nullptr;
        }
        timeout.owner = SuspensionOwner::PARALLEL;
        timeout.owner_operation_id = operation_id;
        timeout.child_index = static_cast<size_t>(child_index);
        timeout.parent_frame_depth = static_cast<size_t>(parent_frame_depth);
        timeout.body_frame_depth = static_cast<size_t>(body_frame_depth);
    }
    snapshot->compensations.resize(static_cast<size_t>(compensation_count));
    for (CompensationEntry& entry : snapshot->compensations) {
        uint64_t has_iteration = 0;
        if (!read_u64(&entry.block_id) ||
            !read_u64(&entry.execution_context.iteration_index) ||
            !read_u64(&has_iteration) || !read_u64(&entry.operation_id) ||
            has_iteration > 1 || entry.block_id == VJ_WORKFLOW_INVALID_ID ||
            entry.operation_id == VJ_WORKFLOW_INVALID_ID) {
            delete snapshot;
            return nullptr;
        }
        entry.execution_context.has_iteration = has_iteration != 0;
    }
    if (cursor != end) {
        delete snapshot;
        return nullptr;
    }
    return snapshot;
}

VjWorkflowForEachSnapshot* vj_workflow_runtime_snapshot_for_each_suspension(
    const VjWorkflowRuntime* runtime) {
    if (runtime == nullptr || runtime->status.load() != VJ_WORKFLOW_RUNTIME_SUSPENDED ||
        runtime->for_each_scopes.size() != 1 || !runtime->parallel_scopes.empty() ||
        runtime->frames.empty() || runtime->pending_suspensions.empty()) return nullptr;
    const ForEachScope& scope = runtime->for_each_scopes.front();
    if (scope.body_block_id == VJ_WORKFLOW_INVALID_ID || scope.next_item_index > scope.item_count ||
        scope.children.empty()) return nullptr;
    for (const PendingSuspension& pending : runtime->pending_suspensions) {
        if (pending.owner != SuspensionOwner::FOR_EACH ||
            pending.parallel_operation_id != scope.operation_id || pending.child_index >= scope.children.size() ||
            (pending.suspension.kind != VJ_WORKFLOW_SUSPENSION_WAIT &&
             pending.suspension.kind != VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT) ||
            scope.children[pending.child_index].frames.empty()) return nullptr;
    }
    for (const TimeoutScope& timeout : runtime->timeout_scopes) {
        if (timeout.owner != SuspensionOwner::FOR_EACH ||
            timeout.owner_operation_id != scope.operation_id ||
            timeout.child_index >= scope.children.size() ||
            timeout.operation_id == VJ_WORKFLOW_INVALID_ID ||
            timeout.timeout_block_id == VJ_WORKFLOW_INVALID_ID ||
            timeout.body_frame_depth < timeout.parent_frame_depth ||
            scope.children[timeout.child_index].frames.size() <= timeout.body_frame_depth) return nullptr;
    }
    auto* snapshot = new (std::nothrow) VjWorkflowForEachSnapshot{
        runtime->frames, scope, runtime->timeout_scopes, runtime->pending_suspensions,
        runtime->next_suspension_id};
    return snapshot;
}

void vj_workflow_for_each_snapshot_destroy(VjWorkflowForEachSnapshot* snapshot) {
    delete snapshot;
}

bool vj_workflow_for_each_snapshot_operation_id(
    const VjWorkflowForEachSnapshot* snapshot, VjWorkflowOperationId* out_operation_id) {
    if (snapshot == nullptr || out_operation_id == nullptr ||
        snapshot->for_each_scope.operation_id == VJ_WORKFLOW_INVALID_ID) return false;
    *out_operation_id = snapshot->for_each_scope.operation_id;
    return true;
}

VjWorkflowRuntime* vj_workflow_runtime_restore_for_each_suspension(
    const VjWorkflowIr* workflow, const VjWorkflowRuntimeCallbacks* callbacks,
    const VjWorkflowForEachSnapshot* snapshot) {
    if (snapshot == nullptr || snapshot->root_frames.empty() || snapshot->pending_suspensions.empty() ||
        snapshot->for_each_scope.children.empty() || snapshot->next_suspension_id == 0) return nullptr;
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, callbacks);
    if (runtime == nullptr) return nullptr;
    runtime->frames = snapshot->root_frames;
    runtime->for_each_scopes.push_back(snapshot->for_each_scope);
    runtime->timeout_scopes = snapshot->timeout_scopes;
    runtime->pending_suspensions = snapshot->pending_suspensions;
    runtime->next_suspension_id = snapshot->next_suspension_id;
    runtime->status.store(VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowForEachSnapshot* verification = vj_workflow_runtime_snapshot_for_each_suspension(runtime);
    if (verification == nullptr) {
        vj_workflow_runtime_destroy(runtime);
        return nullptr;
    }
    vj_workflow_for_each_snapshot_destroy(verification);
    return runtime;
}

size_t vj_workflow_for_each_snapshot_serialized_size(const VjWorkflowForEachSnapshot* snapshot) {
    if (snapshot == nullptr || snapshot->root_frames.empty() || snapshot->for_each_scope.children.empty() ||
        snapshot->pending_suspensions.empty()) return 0;
    const size_t frame_size = 4 * sizeof(uint64_t);
    const size_t pending_size = 5 * sizeof(uint64_t);
    size_t size = sizeof(uint32_t) + (9 * sizeof(uint64_t));
    if (snapshot->root_frames.size() > (SIZE_MAX - size) / frame_size) return 0;
    size += snapshot->root_frames.size() * frame_size;
    for (const ParallelChild& child : snapshot->for_each_scope.children) {
        if (child.frames.size() > (SIZE_MAX - size - sizeof(uint64_t)) / frame_size) return 0;
        size += sizeof(uint64_t) + (child.frames.size() * frame_size);
    }
    if (snapshot->pending_suspensions.size() > (SIZE_MAX - size) / pending_size) return 0;
    size += snapshot->pending_suspensions.size() * pending_size;
    const size_t timeout_size = 5 * sizeof(uint64_t);
    if (snapshot->timeout_scopes.size() > (SIZE_MAX - size) / timeout_size) return 0;
    return size + (snapshot->timeout_scopes.size() * timeout_size);
}

bool vj_workflow_for_each_snapshot_serialize(const VjWorkflowForEachSnapshot* snapshot,
                                              uint8_t* out_data, size_t out_size) {
    const size_t required_size = vj_workflow_for_each_snapshot_serialized_size(snapshot);
    if (required_size == 0 || out_data == nullptr || out_size != required_size) return false;
    uint8_t* cursor = out_data;
    const auto append_u32 = [&cursor](uint32_t value) { std::memcpy(cursor, &value, sizeof(value)); cursor += sizeof(value); };
    const auto append_u64 = [&cursor](uint64_t value) { std::memcpy(cursor, &value, sizeof(value)); cursor += sizeof(value); };
    append_u32(2);
    append_u64(snapshot->next_suspension_id);
    append_u64(snapshot->for_each_scope.operation_id);
    append_u64(snapshot->for_each_scope.body_block_id);
    append_u64(snapshot->for_each_scope.item_count);
    append_u64(snapshot->for_each_scope.next_item_index);
    append_u64(snapshot->root_frames.size());
    append_u64(snapshot->for_each_scope.children.size());
    append_u64(snapshot->pending_suspensions.size());
    append_u64(snapshot->timeout_scopes.size());
    const auto append_frame = [&append_u64](const Frame& frame) {
        append_u64(frame.block_id); append_u64(frame.next_operation_index);
        append_u64(frame.execution_context.iteration_index);
        append_u64(frame.execution_context.has_iteration ? 1 : 0);
    };
    for (const Frame& frame : snapshot->root_frames) append_frame(frame);
    for (const ParallelChild& child : snapshot->for_each_scope.children) {
        append_u64(child.frames.size());
        for (const Frame& frame : child.frames) append_frame(frame);
    }
    for (const PendingSuspension& pending : snapshot->pending_suspensions) {
        append_u64(static_cast<uint64_t>(pending.suspension.kind));
        append_u64(pending.suspension.operation_id); append_u64(pending.suspension.suspension_id);
        append_u64(pending.parallel_operation_id); append_u64(pending.child_index);
    }
    for (const TimeoutScope& timeout : snapshot->timeout_scopes) {
        append_u64(timeout.operation_id); append_u64(timeout.child_index);
        append_u64(timeout.parent_frame_depth); append_u64(timeout.body_frame_depth);
        append_u64(timeout.timeout_block_id);
    }
    return cursor == out_data + out_size;
}

VjWorkflowForEachSnapshot* vj_workflow_for_each_snapshot_deserialize(const uint8_t* data, size_t size) {
    if (data == nullptr || size < sizeof(uint32_t) + (8 * sizeof(uint64_t))) {
        return nullptr;
    }
    const uint8_t* cursor = data;
    const uint8_t* const end = data + size;
    const auto read_u32 = [&cursor, end](uint32_t* value) {
        if (static_cast<size_t>(end - cursor) < sizeof(*value)) return false;
        std::memcpy(value, cursor, sizeof(*value)); cursor += sizeof(*value); return true;
    };
    const auto read_u64 = [&cursor, end](uint64_t* value) {
        if (static_cast<size_t>(end - cursor) < sizeof(*value)) return false;
        std::memcpy(value, cursor, sizeof(*value)); cursor += sizeof(*value); return true;
    };
    uint32_t version = 0;
    uint64_t next_id = 0;
    uint64_t operation_id = 0;
    uint64_t body_block_id = 0;
    uint64_t item_count = 0;
    uint64_t next_item_index = 0;
    uint64_t root_count = 0;
    uint64_t child_count = 0;
    uint64_t pending_count = 0;
    uint64_t timeout_count = 0;
    if (!read_u32(&version) || (version != 1 && version != 2) ||
        !read_u64(&next_id) || !read_u64(&operation_id) ||
        !read_u64(&body_block_id) || !read_u64(&item_count) || !read_u64(&next_item_index) ||
        !read_u64(&root_count) || !read_u64(&child_count) || !read_u64(&pending_count) ||
        (version == 2 && !read_u64(&timeout_count)) ||
        next_id == 0 || operation_id == VJ_WORKFLOW_INVALID_ID || body_block_id == VJ_WORKFLOW_INVALID_ID ||
        next_item_index > item_count || root_count == 0 || child_count == 0 || pending_count == 0 ||
        root_count > SIZE_MAX || child_count > SIZE_MAX || pending_count > SIZE_MAX ||
        timeout_count > SIZE_MAX) return nullptr;
    const auto read_frame = [&read_u64](Frame* frame) {
        uint64_t index = 0;
        uint64_t has_iteration = 0;
        if (!read_u64(&frame->block_id) || !read_u64(&index) ||
            !read_u64(&frame->execution_context.iteration_index) || !read_u64(&has_iteration) ||
            index > SIZE_MAX || has_iteration > 1) {
            return false;
        }
        frame->next_operation_index = static_cast<size_t>(index);
        frame->execution_context.has_iteration = has_iteration != 0;
        return true;
    };
    auto* snapshot = new (std::nothrow) VjWorkflowForEachSnapshot{};
    if (snapshot == nullptr) return nullptr;
    snapshot->next_suspension_id = next_id;
    snapshot->for_each_scope = ForEachScope{operation_id, body_block_id, item_count, next_item_index, {}};
    snapshot->root_frames.resize(static_cast<size_t>(root_count));
    for (Frame& frame : snapshot->root_frames) if (!read_frame(&frame)) { delete snapshot; return nullptr; }
    snapshot->for_each_scope.children.resize(static_cast<size_t>(child_count));
    if (!read_for_each_children(read_u64, read_frame, snapshot->for_each_scope.children)) {
        delete snapshot;
        return nullptr;
    }
    snapshot->pending_suspensions.resize(static_cast<size_t>(pending_count));
    for (PendingSuspension& pending : snapshot->pending_suspensions) {
        uint64_t kind = 0;
        uint64_t child_index = 0;
        if (!read_u64(&kind) || !read_u64(&pending.suspension.operation_id) ||
            !read_u64(&pending.suspension.suspension_id) || !read_u64(&pending.parallel_operation_id) ||
            !read_u64(&child_index) || child_index > SIZE_MAX ||
            (kind != VJ_WORKFLOW_SUSPENSION_WAIT && kind != VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT)) {
            delete snapshot; return nullptr;
        }
        pending.suspension.kind = static_cast<VjWorkflowSuspensionKind>(kind);
        pending.owner = SuspensionOwner::FOR_EACH;
        pending.child_index = static_cast<size_t>(child_index);
    }
    snapshot->timeout_scopes.resize(static_cast<size_t>(timeout_count));
    for (TimeoutScope& timeout : snapshot->timeout_scopes) {
        uint64_t child_index = 0;
        uint64_t parent_depth = 0;
        uint64_t body_depth = 0;
        if (!read_u64(&timeout.operation_id) || !read_u64(&child_index) ||
            !read_u64(&parent_depth) || !read_u64(&body_depth) || !read_u64(&timeout.timeout_block_id) ||
            child_index > SIZE_MAX || parent_depth > SIZE_MAX || body_depth > SIZE_MAX ||
            timeout.operation_id == VJ_WORKFLOW_INVALID_ID ||
            timeout.timeout_block_id == VJ_WORKFLOW_INVALID_ID || body_depth < parent_depth) {
            delete snapshot;
            return nullptr;
        }
        timeout.owner = SuspensionOwner::FOR_EACH;
        timeout.owner_operation_id = operation_id;
        timeout.child_index = static_cast<size_t>(child_index);
        timeout.parent_frame_depth = static_cast<size_t>(parent_depth);
        timeout.body_frame_depth = static_cast<size_t>(body_depth);
    }
    if (cursor != end) { delete snapshot; return nullptr; }
    return snapshot;
}
