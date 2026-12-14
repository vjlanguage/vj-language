#ifndef VJ_CHECKED_CFG_TYPE_TRANSFER_HPP
#define VJ_CHECKED_CFG_TYPE_TRANSFER_HPP

#include "vj/checked_program_tables.hpp"
#include "vj/checked_function_signature_admission.hpp"
#include "vj/component_execution_types.hpp"
#include "vj/compiler_host_contract.hpp"
#include "vj/checked_aggregate_layouts.hpp"
#include "vj/checked_cfg_layout_admission.hpp"
#include "vj/variant_runtime.hpp"
#include "vj/optional_runtime.hpp"
#include "vj/integer_runtime.hpp"
#include "vj/any_runtime.hpp"
#include "vj/interface_runtime.hpp"
#include "vj/object_runtime.hpp"
#include "vj/startup_trace_event.h"
#include <algorithm>
#include <chrono>
#include <functional>
#include <memory_resource>
#include <numeric>
#include <unordered_map>

namespace vj::engine::cpp {

using CheckedStorageTypeRow = std::vector<ScalarType, ComponentCandidateAllocator<ScalarType>>;
using CheckedStorageTypeRows = std::vector<CheckedStorageTypeRow,
    ComponentCandidateAllocator<CheckedStorageTypeRow>>;

struct CheckedTypeTransferResult {
    using Row = std::vector<uint32_t, ComponentCandidateAllocator<uint32_t>>;
    using Rows = std::vector<Row, ComponentCandidateAllocator<Row>>;
    std::shared_ptr<ComponentCandidateMemory> memory_owner;
    Rows values;
    Rows locals;
    std::size_t unresolved = 0;
    std::size_t reused_function_count = 0;

    explicit CheckedTypeTransferResult(std::shared_ptr<ComponentCandidateMemory> memory = {})
        : memory_owner(std::move(memory)),
          values(ComponentCandidateAllocator<Row>{memory_owner}),
          locals(ComponentCandidateAllocator<Row>{memory_owner}) {}
};

// Requires metadata, structural/scalar, capture, cross-body, layout and host-call admission.
// Exact transfer constraints only: unresolved aggregate/primitive components
// remain construction data, never an executable publication capability.
[[nodiscard]] inline std::optional<CheckedTypeTransferResult> admit_cfg_type_transfers(
    const CheckedProgramTables& tables, std::span<const Function> functions,
    const CheckedAggregateLayoutPlan& plan, std::string& error,
    VjCppStartupTraceEventFn trace = nullptr, void* trace_context = nullptr,
    std::pmr::memory_resource* scratch = std::pmr::get_default_resource(),
    std::shared_ptr<ComponentCandidateMemory> output_memory = {},
    const CheckedTypeTransferResult* reusable_types = nullptr,
    std::span<const std::uint8_t> rewritten_functions = {},
    std::span<const Function> prior_functions = {},
    const std::function<bool()>& cancelled = {}) {
    using Clock = std::chrono::steady_clock;
    const auto emit = [&](const char* phase, const auto started) noexcept {
        if (trace) trace(trace_context, phase, std::chrono::duration<double, std::milli>(
            Clock::now() - started).count());
    };
    auto phase_started = trace ? Clock::now() : Clock::time_point{};
    error.clear();
    const auto reject = [&](const char* message) -> std::optional<CheckedTypeTransferResult> {
        error = message; return std::nullopt;
    };
    const auto cancellation_requested = [&] {
        return cancelled && cancelled();
    };
    if (cancellation_requested()) return reject("optimized publication cancelled");
    const auto nodes = tables.checked_types_.nodes();
    std::pmr::vector<std::uint8_t> reused_functions(functions.size(), std::uint8_t{0}, scratch);
    std::size_t reused_function_count = 0;
    const bool reusable_shape = reusable_types && rewritten_functions.size() == functions.size() &&
        prior_functions.size() == functions.size() && tables.functions_.size() == functions.size() &&
        reusable_types->values.size() == functions.size() &&
        reusable_types->locals.size() == functions.size();
    if (reusable_shape && !functions.empty()) {
        std::pmr::vector<std::size_t> component_parent(functions.size(), scratch);
        std::pmr::vector<std::size_t> component_size(functions.size(), 1, scratch);
        std::iota(component_parent.begin(), component_parent.end(), 0);
        const auto component_root = [&](std::size_t at) {
            while (at != component_parent[at]) {
                component_parent[at] = component_parent[component_parent[at]];
                at = component_parent[at];
            }
            return at;
        };
        const auto join_components = [&](std::size_t left, std::size_t right) {
            left = component_root(left);
            right = component_root(right);
            if (left == right) return;
            if (component_size[left] < component_size[right]) std::swap(left, right);
            component_parent[right] = left;
            component_size[left] += component_size[right];
        };
        bool capture_graph_valid = true;
        std::pmr::vector<std::uint8_t> changed_capture_facts(functions.size(), 0, scratch);
        for (std::size_t function = 0; function < functions.size(); ++function) {
            if ((function & 63u) == 0 && cancellation_requested()) return reject("optimized publication cancelled");
            for (const auto& operation : tables.functions_[function].instructions) {
                if (operation.opcode != VJ_CPP_OPCODE_MAKE_CLOSURE || operation.reserved2 == 0) continue;
                if (operation.target_function >= functions.size() ||
                    operation.reserved > tables.captures_.size() ||
                    operation.reserved2 > tables.captures_.size() - operation.reserved) {
                    capture_graph_valid = false;
                    break;
                }
                join_components(function, operation.target_function);
                const auto& caller_locals = reusable_types->locals[function];
                const auto& target_locals = reusable_types->locals[operation.target_function];
                for (std::size_t i = operation.reserved; i < std::size_t(operation.reserved) + operation.reserved2; ++i) {
                    const auto& capture = tables.captures_[i];
                    if (i >= tables.capture_types_.size() ||
                        capture.source_local_slot >= caller_locals.size() ||
                        capture.target_local_slot >= target_locals.size() ||
                        caller_locals[capture.source_local_slot] != tables.capture_types_[i] ||
                        target_locals[capture.target_local_slot] != tables.capture_types_[i]) {
                        changed_capture_facts[function] = 1;
                        break;
                    }
                }
            }
            if (!capture_graph_valid) break;
        }
        if (capture_graph_valid) {
            // The current table already accounts for every unchanged caller.
            // Only a rewritten caller can contribute a removed prior edge.
            for (std::size_t function = 0; function < prior_functions.size(); ++function) {
                if ((function & 63u) == 0 && cancellation_requested()) return reject("optimized publication cancelled");
                if (!rewritten_functions[function]) continue;
                for (const auto& block : prior_functions[function].blocks) {
                    for (const auto& operation : block.instructions) {
                        if (operation.opcode != Opcode::MakeClosure || operation.captures.empty()) continue;
                        if (operation.target_function >= prior_functions.size()) {
                            capture_graph_valid = false;
                            break;
                        }
                        join_components(function, operation.target_function);
                    }
                    if (!capture_graph_valid) break;
                }
                if (!capture_graph_valid) break;
            }
        }
        if (capture_graph_valid) {
            std::pmr::vector<std::uint8_t> reusable_components(functions.size(), std::uint8_t{1}, scratch);
            for (std::size_t function = 0; function < functions.size(); ++function)
                if (rewritten_functions[function] || changed_capture_facts[function])
                    reusable_components[component_root(function)] = 0;

            const auto value_row_matches = [&](const auto& identities_row, const auto& storage_row) {
                if (identities_row.size() != storage_row.size()) return false;
                for (std::size_t index = 0; index < identities_row.size(); ++index) {
                    const auto identity = identities_row[index];
                    if (identity && (identity > nodes.size() ||
                        checked_type_storage(tables.checked_types_, identity - 1) !=
                            static_cast<std::uint32_t>(storage_row[index]))) return false;
                }
                return true;
            };
            const auto local_row_matches = [&](const auto& identities_row, const auto& storage_row) {
                if (identities_row.size() != storage_row.size()) return false;
                for (std::size_t index = 0; index < identities_row.size(); ++index) {
                    const auto identity = identities_row[index];
                    if (identity && (identity > nodes.size() ||
                        (storage_row[index] && checked_type_storage(tables.checked_types_, identity - 1) !=
                            static_cast<std::uint32_t>(*storage_row[index])))) return false;
                }
                return true;
            };
            for (std::size_t function = 0; function < functions.size(); ++function) {
                if ((function & 63u) == 0 && cancellation_requested()) return reject("optimized publication cancelled");
                const auto component = component_root(function);
                if (!reusable_components[component]) continue;
                const auto& prior_values = reusable_types->values[function];
                const auto& prior_locals = reusable_types->locals[function];
                if (!functions[function].body_materialized ||
                    prior_values.size() != functions[function].value_count ||
                    prior_locals.size() != functions[function].local_count ||
                    functions[function].value_types.size() != functions[function].value_count ||
                    functions[function].local_types.size() != functions[function].local_count ||
                    !value_row_matches(prior_values, functions[function].value_types) ||
                    !local_row_matches(prior_locals, functions[function].local_types))
                    reusable_components[component] = 0;
            }
            for (std::size_t function = 0; function < functions.size(); ++function) {
                if (!reusable_components[component_root(function)]) continue;
                reused_functions[function] = 1;
                ++reused_function_count;
            }
        }
    }
    emit("cpp.type-transfer.reuse", phase_started);
    phase_started = trace ? Clock::now() : Clock::time_point{};
    std::pmr::vector<std::size_t> offsets(functions.size() + 1, scratch);
    for (std::size_t i = 0; i < functions.size(); ++i) {
        if (functions[i].local_count > std::numeric_limits<std::size_t>::max() - std::size_t(functions[i].value_count))
            return reject("checked type transfer function state count overflows");
        const auto count = reused_functions[i] ? 0 :
            std::size_t(functions[i].value_count) + functions[i].local_count;
        if (count > std::numeric_limits<std::size_t>::max() - offsets[i])
            return reject("checked type transfer state count overflows");
        offsets[i + 1] = offsets[i] + count;
    }
    const auto count = offsets.back();
    std::pmr::vector<std::size_t> parent(count, scratch), sizes(count, 1, scratch);
    std::pmr::vector<uint32_t> identities(count, scratch);
    std::iota(parent.begin(), parent.end(), 0);
    emit("cpp.type-transfer.state", phase_started);
    if (cancellation_requested()) return reject("optimized publication cancelled");
    // The startup callback's numeric payload is elapsed milliseconds.  Do not
    // encode missing-anchor counts in it: doing so makes a diagnostic count
    // appear as compiler cost and corrupts phase attribution.  Counts remain
    // available through the checked tables and dedicated diagnostics.
    phase_started = trace ? Clock::now() : Clock::time_point{};
    const auto root = [&](std::size_t at) {
        if (at >= parent.size()) {
            error = "checked type transfer references an invalid state index " + std::to_string(at);
            return std::size_t{0};
        }
        while (at != parent[at]) {
            if (parent[at] >= parent.size()) {
                error = "checked type transfer contains an invalid parent state index";
                return std::size_t{0};
            }
            parent[at] = parent[parent[at]];
            at = parent[at];
        }
        return at;
    };
    const auto value = [&](std::size_t f, uint32_t v) {
        if (f >= functions.size() || v >= functions[f].value_count) {
            error = "checked type transfer references invalid SSA value " + std::to_string(v) +
                " in function " + std::to_string(f);
            return std::size_t{0};
        }
        return offsets[f] + v;
    };
    const auto local = [&](std::size_t f, uint32_t s) { return offsets[f] + functions[f].value_count + s; };
    struct PendingCall { std::size_t function; const Instruction* instruction; bool solved = false; };
    std::pmr::vector<PendingCall> pending{scratch};
    std::pmr::unordered_map<std::size_t, std::pmr::vector<std::size_t>> watchers{scratch};
    std::pmr::vector<std::size_t> ready{scratch};
    const auto awaken = [&](std::size_t at) {
        if (!identities[at]) return;
        const auto found = watchers.find(at);
        if (found == watchers.end()) return;
        ready.insert(ready.end(), found->second.begin(), found->second.end());
        watchers.erase(found);
    };
    const auto bind = [&](std::size_t at, uint32_t identity) {
        at = root(at);
        if (!identity) return true;
        if (identities[at] && identities[at] != identity) {
            if (tables.checked_types_.relocatable_equivalent(identities[at] - 1, identity - 1)) {
                identities[at] = std::min(identities[at], identity);
                awaken(at);
                return true;
            }
            const auto describe = [&](uint32_t value) {
                const auto node = value ? value - 1 : UINT32_MAX;
                if (node >= tables.checked_types_.nodes().size()) return std::to_string(value);
                const auto& shape = tables.checked_types_.nodes()[node];
                std::string result = std::to_string(value) + "(kind=" + std::to_string(shape.kind) +
                    ",name=" + std::string{shape.name.data(), shape.name.size()} + ",children=";
                for (const auto child : shape.children)
                    result += std::to_string(tables.checked_types_.identity(child).value_or(0)) + ",";
                return result + ")";
            };
            error = "checked type transfer has conflicting canonical identities: " +
                describe(identities[at]) + "/" + describe(identity);
            return false;
        }
        identities[at] = identity; awaken(at); return true;
    };
    const auto unify = [&](std::size_t left, std::size_t right) {
        left = root(left); right = root(right);
        if (left == right) return true;
        if (identities[left] && identities[right] && identities[left] != identities[right] &&
            !tables.checked_types_.relocatable_equivalent(identities[left] - 1, identities[right] - 1)) {
            error = "checked type transfer joins different nominal or callable identities"; return false;
        }
        if (sizes[left] < sizes[right]) std::swap(left, right);
        parent[right] = left; sizes[left] += sizes[right];
        if (!identities[left]) identities[left] = identities[right];
        if (const auto found = watchers.find(right); found != watchers.end()) {
            auto moved = std::move(found->second); watchers.erase(found);
            auto& destination = watchers[left];
            destination.insert(destination.end(), moved.begin(), moved.end());
        }
        awaken(left); return true;
    };
    const auto word = [&](uint32_t node) { return *tables.checked_types_.identity(node); };
    const auto call = [&](std::size_t f, const Instruction& op, uint32_t signature) {
        const auto& type = nodes[signature - 1];
        if (type.kind != IR_TYPE_FUNCTION || type.children.size() != op.call_arguments.size() + 1 ||
            (type.variadic && (type.children.size() < 2 || type.children.back() >= nodes.size() ||
                nodes[type.children.back()].kind != IR_TYPE_ANY))) {
            error = "checked call differs from its exact function signature"; return false;
        }
        if (checked_type_storage(tables.checked_types_, type.children[0]) != static_cast<uint32_t>(op.result_type)) {
            error = "checked call result storage differs from exact function signature"; return false;
        }
        for (std::size_t i = 0; i < op.call_arguments.size(); ++i)
            if (!bind(value(f, op.call_arguments[i]), word(type.children[i + 1]))) return false;
        return op.result_type == ScalarType::Void || bind(value(f, op.result), word(type.children[0]));
    };
    constexpr uint32_t ambiguous = UINT32_MAX;
    enum class PrimitiveKind { Boolean, Integer, Float, String };
    const auto primitive_kind = [](IRTypeKind kind) -> std::optional<PrimitiveKind> {
        switch (kind) {
        case IR_TYPE_I1: return PrimitiveKind::Boolean;
        case IR_TYPE_I8: case IR_TYPE_I16: case IR_TYPE_I32: case IR_TYPE_I64:
            return PrimitiveKind::Integer;
        case IR_TYPE_F32: case IR_TYPE_F64: return PrimitiveKind::Float;
        case IR_TYPE_STRING: return PrimitiveKind::String;
        default: return std::nullopt;
        }
    };
    std::pmr::unordered_map<PrimitiveKind, uint32_t> primitive_roots{scratch};
    for (uint32_t node = 0; node < nodes.size(); ++node) if (const auto kind = primitive_kind(nodes[node].kind)) {
        auto& candidate = primitive_roots[*kind];
        const auto identity = word(node);
        if (!candidate) candidate = identity;
        else if (candidate != identity) candidate = ambiguous;
    }
    struct PrimitiveConstraint { std::size_t state; PrimitiveKind kind; };
    std::pmr::vector<PrimitiveConstraint> primitives{scratch};
    const auto primitive = [&](std::size_t state, PrimitiveKind kind) { primitives.push_back({state, kind}); };
    std::pmr::vector<uint32_t> layout_roots(plan.descriptors().size(), scratch);
    for (uint32_t node = 0; node < nodes.size(); ++node) if (const auto layout = plan.layout(node)) {
        auto& identity = layout_roots[*layout - 1];
        const auto candidate = word(node);
        if (!identity) identity = candidate;
        else if (identity != candidate) identity = ambiguous;
    }
    std::pmr::vector<CfgIntegerConstants> constants{scratch};
    constants.reserve(functions.size());
    for (const auto& function : functions) constants.emplace_back(function, scratch);
    const auto optional_child = [&](uint32_t node) -> std::optional<uint32_t> {
        const auto& type = nodes[node];
        if (type.kind == IR_TYPE_NULLABLE) return type.children[0];
        if (type.kind == IR_TYPE_UNION && type.children.size() == 2) {
            if (nodes[type.children[0]].kind == IR_TYPE_NULL) return type.children[1];
            if (nodes[type.children[1]].kind == IR_TYPE_NULL) return type.children[0];
        }
        return std::nullopt;
    };
    const auto optional_encoding = [&](uint32_t node) -> std::optional<uint32_t> {
        switch (nodes[node].kind) {
        case IR_TYPE_I1: return 1;
        case IR_TYPE_I8: case IR_TYPE_I16: case IR_TYPE_I32: case IR_TYPE_I64: return 2;
        case IR_TYPE_F32: case IR_TYPE_F64: return 3;
        case IR_TYPE_STRING: return 4;
        case IR_TYPE_BYTES: return 5;
        case IR_TYPE_ANY: return 6;
        case IR_TYPE_STRUCT:
        case IR_TYPE_ARRAY: {
            const auto layout = plan.layout(node);
            if (layout && *layout <= UINT32_MAX - 6) return *layout + 6;
            return std::nullopt;
        }
        default: return std::nullopt;
        }
    };
    std::pmr::unordered_map<uint32_t, uint32_t> optional_roots{scratch};
    for (uint32_t node = 0; node < nodes.size(); ++node) if (nodes[node].kind == IR_TYPE_ANY) {
        auto& identity = optional_roots[6];
        const auto candidate = word(node);
        if (!identity) identity = candidate;
        else if (identity != candidate) identity = ambiguous;
    }
    for (uint32_t node = 0; node < nodes.size(); ++node) if (const auto child = optional_child(node)) {
        if (const auto encoding = optional_encoding(*child)) {
            auto& identity = optional_roots[*encoding];
            const auto candidate = word(node);
            if (!identity) identity = candidate;
            else if (identity != candidate) identity = ambiguous;
        }
    }
    const auto aggregate_state = [&](std::size_t f, const Instruction& op) {
        const bool construct = op.opcode == Opcode::CallHost
            ? (op.host_module_index == optional_runtime_module ? op.host_function_ordinal <= 2 ||
                op.host_function_ordinal == static_cast<uint32_t>(OptionalOperation::Undefined) :
                op.host_function_ordinal == static_cast<uint32_t>(VariantOperation::Construct)) : op.immediate == 1;
        return value(f, construct ? op.result : op.call_arguments[0]);
    };
    const auto optional = [&](std::size_t f, const Instruction& op, bool& solved) {
        const auto at = aggregate_state(f, op);
        auto identity = identities[root(at)];
        const auto operation = static_cast<OptionalOperation>(op.host_function_ordinal);
        if ((operation == OptionalOperation::None || operation == OptionalOperation::Undefined) &&
            op.host_result_type_index == 0) {
            if (identity && nodes[identity - 1].kind != IR_TYPE_NULL &&
                nodes[identity - 1].kind != IR_TYPE_ANY && !optional_child(identity - 1)) {
                error = "checked canonical absence has a nonnullable type"; return false;
            }
            solved = true; return true;
        }
        if (!identity) {
            const auto found = optional_roots.find(op.host_result_type_index);
            if (found == optional_roots.end() || found->second == ambiguous) { solved = false; return true; }
            identity = found->second;
            if (!bind(at, identity)) return false;
        }
        if (op.host_result_type_index == 6 && identity && identity - 1 < nodes.size() &&
            nodes[identity - 1].kind == IR_TYPE_ANY) {
            if (operation == OptionalOperation::Unwrap && !bind(value(f, op.result), identity)) return false;
            solved = true;
            return true;
        }
        const auto child = optional_child(identity - 1);
        if (!child || optional_encoding(*child) != op.host_result_type_index) {
            error = "checked optional exact child differs from helper inner contract"; return false;
        }
        if (operation == OptionalOperation::Wrap && !bind(value(f, op.call_arguments[0]), word(*child))) return false;
        if (operation == OptionalOperation::Unwrap && !bind(value(f, op.result), word(*child))) return false;
        solved = true; return true;
    };
    const auto aggregate = [&](std::size_t f, const Instruction& op, bool& solved) {
        const bool array = op.opcode == Opcode::ArrayPrimitive;
        const bool variant = op.opcode == Opcode::CallHost;
        const auto layout = variant ? op.host_result_type_index : op.local_slot;
        const auto at = aggregate_state(f, op);
        auto identity = identities[root(at)];
        if (!identity) {
            identity = layout_roots[layout - 1];
            if (identity == ambiguous) { solved = false; return true; }
            if (!bind(at, identity)) return false;
        }
        if (plan.layout(identity - 1) != layout) {
            const auto layout_identity = layout <= layout_roots.size() ? layout_roots[layout - 1] : 0;
            if (!layout_identity || layout_identity == ambiguous ||
                !tables.checked_types_.relocatable_equivalent(identity - 1, layout_identity - 1))
            { error = "checked aggregate receiver or result has a different exact layout"; return false; }
            identity = layout_identity;
            if (!bind(at, identity)) return false;
        }
        const auto& type = nodes[identity - 1];
        if (type.kind != (array ? IR_TYPE_ARRAY : IR_TYPE_STRUCT) || type.is_variant != variant) {
            error = "checked aggregate operation has a different exact type kind"; return false;
        }
        const auto anchor = [&](uint32_t v, uint32_t node) { return bind(value(f, v), word(node)); };
        if (variant) {
            const auto operation = static_cast<VariantOperation>(op.host_function_ordinal);
            if (operation == VariantOperation::Copy) {
                if (!bind(value(f, op.result), identity)) return false;
            } else if (operation != VariantOperation::Tag) {
                const bool construct = operation == VariantOperation::Construct;
                const auto tag = constants[f].get(op.call_arguments[construct ? 0 : 1]);
                if (!tag) { error = "checked variant tag has no integer constant"; return false; }
                const auto alternative = std::find(type.variant_tags.begin(), type.variant_tags.end(), *tag);
                if (alternative == type.variant_tags.end()) {
                    error = "checked variant tag is outside its exact type"; return false;
                }
                const auto child = type.children[static_cast<std::size_t>(alternative - type.variant_tags.begin())];
                if (construct && nodes[child].kind != IR_TYPE_VOID) {
                    if (!anchor(op.call_arguments[1], child)) return false;
                } else if (operation == VariantOperation::Payload && !anchor(op.result, child)) return false;
            }
        } else if (op.immediate == 1) {
            for (std::size_t i = 0; i < op.call_arguments.size(); ++i)
                if (!anchor(op.call_arguments[i], type.children[array ? 0 : i])) return false;
        } else if (op.immediate == 4) {
            if (!bind(value(f, op.result), identity)) return false;
        } else if (array && op.immediate == 8) {
            // ArrayExtend consumes a second array value, not an element or
            // integer index.  Both the receiver and the extension preserve
            // the exact array identity, and the produced array does too.
            if (!bind(value(f, op.call_arguments[1]), identity) ||
                !bind(value(f, op.result), identity)) return false;
        } else if (!(array && op.immediate == 5)) {
            std::size_t child_index = 0;
            if (!array) {
                const auto field = constants[f].get(op.call_arguments[1]);
                if (!field || *field < 0 || static_cast<std::uint64_t>(*field) >= type.children.size()) {
                    error = "checked record field has no valid integer constant index"; return false;
                }
                child_index = static_cast<std::size_t>(*field);
            }
            const auto child = type.children[child_index];
            const bool write = op.immediate == 3 || (array && op.immediate == 6);
            if (write) {
                if (!anchor(op.call_arguments[array && op.immediate == 6 ? 1 : 2], child) ||
                    !bind(value(f, op.result), identity)) return false;
            } else if (!anchor(op.result, child)) return false;
        }
        solved = true; return true;
    };
    std::pmr::unordered_map<uint32_t, uint32_t> task_roots{scratch};
    for (uint32_t node = 0; node < nodes.size(); ++node) if (nodes[node].kind == IR_TYPE_TASK) {
        auto& candidate = task_roots[word(nodes[node].children[0])];
        const auto identity = word(node);
        if (!candidate) candidate = identity;
        else if (candidate != identity) candidate = ambiguous;
    }
    uint32_t task_void_identity = 0;
    for (uint32_t node = 0; node < nodes.size(); ++node) if (nodes[node].kind == IR_TYPE_VOID) {
        const auto task = task_roots.find(word(node));
        if (task != task_roots.end() && task->second != ambiguous)
            task_void_identity = task->second;
        break;
    }
    struct AwaitConstraint { std::size_t state; uint32_t completion; };
    std::pmr::vector<AwaitConstraint> awaits{scratch};
    std::pmr::vector<std::size_t> task_reads{scratch};
    emit("cpp.type-transfer.constraint-setup", phase_started);
    phase_started = trace ? Clock::now() : Clock::time_point{};
    double setup_ms = 0.0, instruction_ms = 0.0, capture_ms = 0.0;
    for (std::size_t f = 0; f < functions.size(); ++f) {
        if ((f & 63u) == 0 && cancellation_requested()) return reject("optimized publication cancelled");
        if (reused_functions[f]) continue;
        auto stage_started = trace ? Clock::now() : Clock::time_point{};
        const auto& source = tables.functions_[f];
        for (std::size_t v = 0; v < source.value_type_roots.size(); ++v)
            if (!bind(value(f, static_cast<uint32_t>(v)), source.value_type_roots[v])) return std::nullopt;
        for (std::size_t s = 0; s < source.local_type_roots.size(); ++s)
            if (!bind(local(f, static_cast<uint32_t>(s)), source.local_type_roots[s])) return std::nullopt;
        const auto& signature = nodes[tables.function_signatures_[f] - 1];
        for (std::size_t i = 0; i < functions[f].parameters.size(); ++i) {
            const auto& p = functions[f].parameters[i];
            const auto identity = word(signature.children[i + 1]);
            if (!bind(local(f, p.local_slot), identity) ||
                (p.value != UINT32_MAX && !bind(value(f, p.value), identity))) return std::nullopt;
        }
        std::pmr::vector<uint32_t> resume_types(functions[f].blocks.size(), scratch);
        // Avoid vector<bool>'s fill-value overload: a memory_resource pointer
        // converts to bool more cheaply than it converts to polymorphic_allocator.
        std::pmr::vector<std::uint8_t> ordinary_incoming(functions[f].blocks.size(), scratch);
        std::pmr::vector<bool> cleanup_blocks(functions[f].blocks.size(), false, scratch);
        for (const auto& registration_block : functions[f].blocks) for (const auto& instruction : registration_block.instructions) {
            if (!registers_checked_cleanup(static_cast<std::uint32_t>(instruction.opcode)) || instruction.immediate < 0) continue;
            const auto body_block = static_cast<std::uint64_t>(instruction.immediate);
            if (body_block >= cleanup_blocks.size())
                return reject("checked cleanup region body block is outside type-transfer CFG");
            std::pmr::vector<uint32_t> pending_cleanup{scratch};
            pending_cleanup.push_back(static_cast<uint32_t>(body_block));
            while (!pending_cleanup.empty()) {
                const auto block_id = pending_cleanup.back();
                pending_cleanup.pop_back();
                if (cleanup_blocks[block_id]) continue;
                cleanup_blocks[block_id] = true;
                for (const auto& successor : functions[f].blocks[block_id].terminator.kind == TerminatorKind::Branch
                        ? std::array<std::uint32_t, 2>{functions[f].blocks[block_id].terminator.first_block, UINT32_MAX}
                        : functions[f].blocks[block_id].terminator.kind == TerminatorKind::ConditionalBranch
                            ? std::array<std::uint32_t, 2>{functions[f].blocks[block_id].terminator.first_block,
                                functions[f].blocks[block_id].terminator.second_block}
                            : std::array<std::uint32_t, 2>{UINT32_MAX, UINT32_MAX})
                    if (successor != UINT32_MAX && successor < cleanup_blocks.size()) pending_cleanup.push_back(successor);
            }
        }
        for (const auto& block : functions[f].blocks) {
            const auto& term = block.terminator;
            if (term.kind == TerminatorKind::Branch || term.kind == TerminatorKind::ConditionalBranch) {
                ordinary_incoming[term.first_block] = true;
                if (term.kind == TerminatorKind::ConditionalBranch) ordinary_incoming[term.second_block] = true;
            }
            if (term.kind != TerminatorKind::Suspend) continue;
            const auto completion = term.result_type_index;
            if (!functions[f].asynchronous || !completion || completion > nodes.size() ||
                tables.checked_types_.identity(completion - 1) != completion ||
                checked_type_storage(tables.checked_types_, completion - 1) != static_cast<uint32_t>(term.result_type))
                return reject("checked await completion identity or storage is invalid");
            auto& resume_type = resume_types[term.first_block];
            if (resume_type && resume_type != completion)
                return reject("checked suspensions disagree on exact resume completion type");
            resume_type = completion;
            const auto at = value(f, term.value);
            awaits.push_back({at, completion});
            if (const auto candidate = task_roots.find(completion); candidate != task_roots.end()) {
                if (candidate->second != ambiguous && !bind(at, candidate->second)) return std::nullopt;
            } else return reject("checked await completion has no owned Task type");
        }
        if (trace) setup_ms += std::chrono::duration<double, std::milli>(
            Clock::now() - stage_started).count();
        stage_started = trace ? Clock::now() : Clock::time_point{};
        for (const auto& block : functions[f].blocks) {
            const auto completion = resume_types[block.id];
            const auto resume_count = std::count_if(block.instructions.begin(), block.instructions.end(),
                [](const auto& op) { return op.opcode == Opcode::ResumeValue; });
            if (!completion && resume_count) return reject("checked resume value has no owning suspension");
            if (completion) {
                if (block.id == functions[f].entry_block)
                    return reject("checked resume block is also the function entry block");
                if (ordinary_incoming[block.id])
                    return reject("checked resume block also has an ordinary control-flow predecessor");
                if (resume_count != 1)
                    return reject("checked resume block must contain exactly one resume value");
                if (block.instructions.empty() || block.instructions.front().opcode != Opcode::ResumeValue)
                    return reject("checked resume value must be the first instruction in its resume block");
                const auto& resume = block.instructions.front();
                if (checked_type_storage(tables.checked_types_, completion - 1) != static_cast<uint32_t>(resume.result_type))
                    return reject("checked resume storage differs from exact completion");
                if (resume.result_type != ScalarType::Void && !bind(value(f, resume.result), completion)) return std::nullopt;
            }
            for (const auto& op : block.instructions) {
                switch (op.opcode) {
                case Opcode::BoolConstant:
                case Opcode::IntConstant:
                case Opcode::FloatConstant:
                case Opcode::StringConstant:
                    primitive(value(f, op.result), op.opcode == Opcode::BoolConstant ? PrimitiveKind::Boolean :
                        op.opcode == Opcode::IntConstant ? PrimitiveKind::Integer :
                        op.opcode == Opcode::FloatConstant ? PrimitiveKind::Float : PrimitiveKind::String);
                    break;
                case Opcode::AddInt:
                case Opcode::SubtractInt:
                case Opcode::MultiplyInt:
                    if (!unify(value(f, op.left), value(f, op.right)) ||
                        !unify(value(f, op.result), value(f, op.left))) return std::nullopt;
                    primitive(value(f, op.result), PrimitiveKind::Integer);
                    break;
                case Opcode::AddFloat:
                case Opcode::SubtractFloat:
                case Opcode::MultiplyFloat:
                case Opcode::DivideFloat:
                    if (!unify(value(f, op.left), value(f, op.right)) ||
                        !unify(value(f, op.result), value(f, op.left))) return std::nullopt;
                    primitive(value(f, op.result), PrimitiveKind::Float);
                    break;
                case Opcode::NegateInt:
                    if (!unify(value(f, op.result), value(f, op.left))) return std::nullopt;
                    primitive(value(f, op.result), PrimitiveKind::Integer);
                    break;
                case Opcode::NegateFloat:
                    if (!unify(value(f, op.result), value(f, op.left))) return std::nullopt;
                    primitive(value(f, op.result), PrimitiveKind::Float);
                    break;
                case Opcode::IntToFloat:
                    primitive(value(f, op.left), PrimitiveKind::Integer);
                    primitive(value(f, op.result), PrimitiveKind::Float);
                    break;
                case Opcode::LessThanInt:
                case Opcode::EqualInt:
                    if (!unify(value(f, op.left), value(f, op.right))) return std::nullopt;
                    primitive(value(f, op.left), PrimitiveKind::Integer);
                    primitive(value(f, op.result), PrimitiveKind::Boolean);
                    break;
                case Opcode::LessThanFloat:
                case Opcode::EqualFloat:
                    if (!unify(value(f, op.left), value(f, op.right))) return std::nullopt;
                    primitive(value(f, op.left), PrimitiveKind::Float);
                    primitive(value(f, op.result), PrimitiveKind::Boolean);
                    break;
                case Opcode::TaskClose:
                case Opcode::TaskIsReady:
                    task_reads.push_back(value(f, op.left));
                    primitive(value(f, op.result), PrimitiveKind::Boolean);
                    break;
                case Opcode::EventLoopNextTick:
                case Opcode::EventLoopExternalCallback:
                    primitive(value(f, op.result), PrimitiveKind::Boolean);
                    break;
                case Opcode::EventLoopNextTickAwait:
                    if (!task_void_identity)
                        return reject("checked nextTick Task<void> has no unique canonical shape");
                    if (!bind(value(f, op.result), task_void_identity)) return std::nullopt;
                    break;
                case Opcode::NotBool:
                    if (!unify(value(f, op.result), value(f, op.left))) return std::nullopt;
                    primitive(value(f, op.result), PrimitiveKind::Boolean);
                    break;
                case Opcode::EqualBool:
                    if (!unify(value(f, op.left), value(f, op.right)) ||
                        !unify(value(f, op.result), value(f, op.left))) return std::nullopt;
                    primitive(value(f, op.result), PrimitiveKind::Boolean);
                    break;
                case Opcode::LoadLocal:
                    if (!unify(value(f, op.result), local(f, op.local_slot))) return std::nullopt;
                    break;
                case Opcode::StoreLocal:
                    if (!unify(value(f, op.left), local(f, op.local_slot))) return std::nullopt;
                    break;
                case Opcode::Phi:
                    for (const auto& incoming : op.incoming)
                        if (!unify(value(f, op.result), value(f, incoming.value))) return std::nullopt;
                    break;
                case Opcode::LoadGlobal:
                case Opcode::StoreGlobal:
                    if (!bind(value(f, op.opcode == Opcode::LoadGlobal ? op.result : op.left),
                        tables.global_types_[op.local_slot])) return std::nullopt;
                    break;
                case Opcode::FunctionId:
                    if (op.immediate >= 0 &&
                        static_cast<std::uint64_t>(op.immediate) < tables.function_signatures_.size()) {
                        if (!bind(value(f, op.result),
                                tables.function_signatures_[static_cast<std::size_t>(op.immediate)]))
                            return std::nullopt;
                    } else if (op.immediate < static_cast<std::int64_t>(1u << 24)) {
                        error = "checked function identity has an invalid external symbol";
                        return std::nullopt;
                    } else if (op.result != UINT32_MAX && op.result_type != ScalarType::Void &&
                               (f >= tables.functions_.size() ||
                                op.result >= tables.functions_[f].value_type_roots.size() ||
                                !bind(value(f, op.result), tables.functions_[f].value_type_roots[op.result]))) {
                        error = "checked external function identity lacks its canonical value type";
                        return std::nullopt;
                    }
                    // External function identities are authenticated and
                    // typed by the package closure after local admission.
                    break;
                case Opcode::MakeClosure:
                    if (!bind(value(f, op.result), tables.function_signatures_[op.target_function])) return std::nullopt;
                    for (const auto& capture : op.captures)
                        if (!unify(local(f, capture.source_local_slot), local(op.target_function, capture.target_local_slot)))
                            return std::nullopt;
                    break;
                case Opcode::HostFunctionId: {
                    const auto signature_at = tables.host_signatures_.find(op.host_function_ordinal);
                    const auto* contract = vj_compiler_host_contract(static_cast<VJCompilerHostIdentity>(op.host_function_ordinal));
                    if (contract && contract->module == op.host_module_index && signature_at != tables.host_signatures_.end() &&
                        !bind(value(f, op.result), word(signature_at->second))) return std::nullopt;
                    break;
                }
                case Opcode::CallDirect:
                    if (op.target_function < tables.function_signatures_.size()) {
                        if (!call(f, op, tables.function_signatures_[op.target_function])) return std::nullopt;
                    } else if (op.target_function < (1u << 24)) {
                        error = "checked direct call has an invalid external symbol";
                        return std::nullopt;
                    } else if (op.result != UINT32_MAX && op.result_type != ScalarType::Void &&
                               (f >= tables.functions_.size() ||
                                op.result >= tables.functions_[f].value_type_roots.size() ||
                                !bind(value(f, op.result), tables.functions_[f].value_type_roots[op.result]))) {
                        error = "checked external call lacks its canonical result type";
                        return std::nullopt;
                    }
                    // External call result and argument constraints are
                    // checked against the target package certificate during
                    // closure relocation.
                    break;
                case Opcode::CallHost: {
                    if (op.host_module_index == object_runtime_module) {
                        const auto any = optional_roots[6];
                        const auto operation = static_cast<ObjectOperation>(op.host_function_ordinal);
                        if (operation == ObjectOperation::Equal && op.call_arguments.size() == 2 &&
                            functions[f].value_types[op.call_arguments[0]] == ScalarType::Function) {
                            primitive(value(f, op.result), PrimitiveKind::Boolean);
                            if (!unify(value(f, op.call_arguments[0]), value(f, op.call_arguments[1])))
                                return std::nullopt;
                            break;
                        }
                        if (!any || any == ambiguous ||
                            (operation != ObjectOperation::Equal && !bind(value(f, op.result), any))) {
                            error = "checked object helper lacks its canonical Any type";
                            return std::nullopt;
                        }
                        if (operation == ObjectOperation::Equal) primitive(value(f, op.result), PrimitiveKind::Boolean);
                        if (!op.call_arguments.empty() && !bind(value(f, op.call_arguments[0]), any))
                            return std::nullopt;
                        if (operation == ObjectOperation::Read || operation == ObjectOperation::Write)
                            primitive(value(f, op.call_arguments[1]), PrimitiveKind::String);
                        if (operation == ObjectOperation::Index || operation == ObjectOperation::IndexWrite)
                            primitive(value(f, op.call_arguments[1]), PrimitiveKind::Integer);
                        if ((operation == ObjectOperation::Write || operation == ObjectOperation::IndexWrite) &&
                            !bind(value(f, op.call_arguments[2]), any))
                            return std::nullopt;
                        if ((operation == ObjectOperation::Spread || operation == ObjectOperation::Equal) &&
                            !bind(value(f, op.call_arguments[1]), any))
                            return std::nullopt;
                        break;
                    }
                    if (op.host_module_index == any_runtime_module) {
                        if (op.host_function_ordinal == static_cast<uint32_t>(AnyOperation::Box)) {
                            if (!bind(value(f, op.call_arguments[0]), op.host_result_type_index)) return std::nullopt;
                        } else if (op.host_function_ordinal == static_cast<uint32_t>(AnyOperation::MatchesCallable)) {
                            primitive(value(f, op.result), PrimitiveKind::Boolean);
                        } else if (op.host_function_ordinal == static_cast<uint32_t>(AnyOperation::Display)) {
                            primitive(value(f, op.result), PrimitiveKind::String);
                        } else if (op.host_function_ordinal == static_cast<uint32_t>(AnyOperation::Unbox)) {
                            if (!bind(value(f, op.result), op.host_result_type_index)) return std::nullopt;
                        }
                        break;
                    }
                    if (op.host_module_index == interface_runtime_module) {
                        if (op.host_function_ordinal == static_cast<uint32_t>(InterfaceOperation::Box)) {
                            if (!bind(value(f, op.result), op.host_result_type_index)) return std::nullopt;
                        } else if (op.host_function_ordinal == static_cast<uint32_t>(InterfaceOperation::Method)) {
                            if (!bind(value(f, op.call_arguments[0]), op.host_result_type_index)) return std::nullopt;
                            const auto result_identity = identities[root(value(f, op.result))];
                            if (result_identity && nodes[result_identity - 1].kind != IR_TYPE_FUNCTION) {
                                error = "checked interface method result is not a function type";
                                return std::nullopt;
                            }
                        }
                        break;
                    }
                    if (op.host_module_index == integer_runtime_module) {
                        if (!unify(value(f, op.result), value(f, op.call_arguments[0])) ||
                            !unify(value(f, op.result), value(f, op.call_arguments[1]))) return std::nullopt;
                        primitive(value(f, op.result), floating_numeric_operation(
                            static_cast<IntegerOperation>(op.host_function_ordinal))
                            ? PrimitiveKind::Float : PrimitiveKind::Integer);
                        break;
                    }
                    if (op.host_module_index == optional_runtime_module) {
                        if (op.host_function_ordinal == static_cast<uint32_t>(OptionalOperation::HasValue))
                            primitive(value(f, op.result), PrimitiveKind::Boolean);
                        pending.push_back({f, &op}); break;
                    }
                    if (op.host_module_index == variant_runtime_module) {
                        if (op.host_function_ordinal == static_cast<uint32_t>(VariantOperation::Tag))
                            primitive(value(f, op.result), PrimitiveKind::Integer);
                        else if (op.host_function_ordinal == static_cast<uint32_t>(VariantOperation::Is))
                            primitive(value(f, op.result), PrimitiveKind::Boolean);
                        if (op.host_function_ordinal == static_cast<uint32_t>(VariantOperation::Copy) &&
                            !unify(value(f, op.result), value(f, op.call_arguments[0]))) return std::nullopt;
                        pending.push_back({f, &op}); break;
                    }
                    const auto signature_at = tables.host_signatures_.find(op.host_function_ordinal);
                    const auto* contract = vj_compiler_host_contract(static_cast<VJCompilerHostIdentity>(op.host_function_ordinal));
                    if (contract && contract->module == op.host_module_index && signature_at != tables.host_signatures_.end() && !call(f, op, word(signature_at->second)))
                        return std::nullopt;
                    break;
                }
                case Opcode::CallIndirect:
                    pending.push_back({f, &op});
                    break;
                case Opcode::RecordPrimitive:
                case Opcode::ArrayPrimitive:
                    if (op.opcode == Opcode::ArrayPrimitive) {
                        if (op.immediate == 5) primitive(value(f, op.result), PrimitiveKind::Integer);
                        else if (op.immediate == 2 || op.immediate == 3 || op.immediate == 7)
                            primitive(value(f, op.call_arguments[1]), PrimitiveKind::Integer);
                    }
                    if ((op.immediate == 3 || op.immediate == 4 ||
                        (op.opcode == Opcode::ArrayPrimitive && op.immediate == 6)) &&
                        !unify(value(f, op.result), value(f, op.call_arguments[0]))) return std::nullopt;
                    pending.push_back({f, &op});
                    break;
                default: break;
                }
            }
            if (block.terminator.kind == TerminatorKind::ConditionalBranch)
                primitive(value(f, block.terminator.value), PrimitiveKind::Boolean);
            const bool cleanup_return =
                block.terminator.kind == TerminatorKind::Return &&
                block.terminator.value == UINT32_MAX && block.terminator.result_type == ScalarType::Void;
            if ((block.terminator.kind == TerminatorKind::Return || block.terminator.kind == TerminatorKind::ReturnFromCleanup) &&
                !cleanup_return && functions[f].result_type != ScalarType::Void &&
                !bind(value(f, block.terminator.value), tables.function_results_[f])) return std::nullopt;
            if (block.terminator.kind == TerminatorKind::Failure &&
                (block.terminator.value >= functions[f].value_types.size() ||
                 functions[f].value_types[block.terminator.value] != block.terminator.result_type))
                return std::nullopt;
        }
        if (trace) instruction_ms += std::chrono::duration<double, std::milli>(
            Clock::now() - stage_started).count();
        stage_started = trace ? Clock::now() : Clock::time_point{};
        if (trace) capture_ms += std::chrono::duration<double, std::milli>(
            Clock::now() - stage_started).count();
    }
    // Reused capture components already have the exact local identities
    // required by these edges. Active components still bind both endpoints.
    phase_started = trace ? Clock::now() : Clock::time_point{};
    for (std::size_t function = 0; function < tables.functions_.size(); ++function) {
        if (reused_functions[function]) continue;
        for (const auto& operation : tables.functions_[function].instructions)
            if (operation.opcode == VJ_CPP_OPCODE_MAKE_CLOSURE)
                for (uint32_t capture_index = 0; capture_index < operation.reserved2; ++capture_index) {
                    const auto at = std::size_t(operation.reserved) + capture_index;
                    const auto& capture = tables.captures_[at];
                    if (!bind(local(function, capture.source_local_slot), tables.capture_types_[at]) ||
                        !bind(local(operation.target_function, capture.target_local_slot), tables.capture_types_[at]))
                        return std::nullopt;
                }
    }
    if (trace) capture_ms += std::chrono::duration<double, std::milli>(
        Clock::now() - phase_started).count();
    if (trace) {
        trace(trace_context, "cpp.type-transfer.function-setup", setup_ms);
        trace(trace_context, "cpp.type-transfer.instruction-constraints", instruction_ms);
        trace(trace_context, "cpp.type-transfer.capture-constraints", capture_ms);
    }
    emit("cpp.type-transfer.constraints", phase_started);
    if (cancellation_requested()) return reject("optimized publication cancelled");
    phase_started = trace ? Clock::now() : Clock::time_point{};
    // Collect all source anchors and equality relations before inferring unique
    // primitive candidates; context may select one of several integer widths.
    for (const auto& constraint : primitives) if (!identities[root(constraint.state)]) {
        const auto candidate = primitive_roots.find(constraint.kind);
        if (candidate != primitive_roots.end() && candidate->second != ambiguous &&
            !bind(constraint.state, candidate->second)) return std::nullopt;
    }
    for (std::size_t i = 0; i < pending.size(); ++i) ready.push_back(i);
    for (std::size_t next = 0; next < ready.size(); ++next) {
        if ((next & 255u) == 0 && cancellation_requested()) return reject("optimized publication cancelled");
        auto& p = pending[ready[next]];
        if (p.solved) continue;
        const auto& op = *p.instruction;
        const bool indirect = op.opcode == Opcode::CallIndirect;
        const auto at = root(indirect ? value(p.function, op.left) : aggregate_state(p.function, op));
        if (indirect) {
            if (identities[at]) {
                p.solved = true;
                if (!call(p.function, op, identities[at])) return std::nullopt;
            }
        } else if (op.opcode == Opcode::CallHost && op.host_module_index == optional_runtime_module) {
            if (!optional(p.function, op, p.solved)) return std::nullopt;
        } else if (!aggregate(p.function, op, p.solved)) return std::nullopt;
        if (!p.solved) watchers[at].push_back(ready[next]);
    }
    for (const auto& constraint : primitives) {
        const auto identity = identities[root(constraint.state)];
        if (identity && primitive_kind(nodes[identity - 1].kind) != constraint.kind)
            return reject("checked primitive instruction has an incompatible exact type kind");
    }
    for (const auto& awaited : awaits) {
        const auto identity = identities[root(awaited.state)];
        if (identity && (nodes[identity - 1].kind != IR_TYPE_TASK ||
            word(nodes[identity - 1].children[0]) != awaited.completion))
            return reject("checked awaited Task child differs from exact completion");
    }
    for (const auto state : task_reads) {
        const auto identity = identities[root(state)];
        if (!identity || nodes[identity - 1].kind != IR_TYPE_TASK)
            return reject("checked Task close requires an exact Task operand type");
    }
    emit("cpp.type-transfer.resolution", phase_started);
    if (cancellation_requested()) return reject("optimized publication cancelled");
    phase_started = trace ? Clock::now() : Clock::time_point{};
    CheckedTypeTransferResult result{std::move(output_memory)};
    result.reused_function_count = reused_function_count;
    result.values.reserve(functions.size());
    result.locals.reserve(functions.size());
    for (std::size_t function = 0; function < functions.size(); ++function) {
        result.values.emplace_back(ComponentCandidateAllocator<uint32_t>{result.memory_owner});
        result.locals.emplace_back(ComponentCandidateAllocator<uint32_t>{result.memory_owner});
    }
    for (std::size_t f = 0; f < functions.size(); ++f) {
        if (reused_functions[f]) {
            const auto& values = reusable_types->values[f];
            const auto& locals = reusable_types->locals[f];
            result.values[f].assign(values.begin(), values.end());
            result.locals[f].assign(locals.begin(), locals.end());
            result.unresolved += std::count(values.begin(), values.end(), 0);
            result.unresolved += std::count(locals.begin(), locals.end(), 0);
            continue;
        }
        auto check = [&](std::size_t at, std::optional<ScalarType> storage, CheckedTypeTransferResult::Row& output) {
            const auto identity = identities[root(at)]; output.push_back(identity);
            if (!identity) { ++result.unresolved; return true; }
            if (storage && checked_type_storage(tables.checked_types_, identity - 1) != static_cast<uint32_t>(*storage)) {
                error = "resolved checked type transfer disagrees with storage"; return false;
            }
            return true;
        };
        for (uint32_t v = 0; v < functions[f].value_count; ++v)
            if (!check(value(f, v), functions[f].value_types[v], result.values[f])) return std::nullopt;
        for (uint32_t s = 0; s < functions[f].local_count; ++s)
            if (!check(local(f, s), functions[f].local_types[s], result.locals[f])) return std::nullopt;
    }
    emit("cpp.type-transfer.materialize", phase_started);
    return result;
}

// Requires composed structural and exact transfer admission. Unused state holes
// are construction capacity; every execution-relevant value/slot needs a type.
[[nodiscard]] inline bool validate_cfg_type_completeness(std::span<const Function> functions,
    const CheckedTypeTransferResult& types, std::string& error) {
    error.clear();
    if (types.values.size() != functions.size() || types.locals.size() != functions.size()) {
        error = "checked type completeness function count mismatch"; return false;
    }
    for (std::size_t f = 0; f < functions.size(); ++f) {
        const auto& function = functions[f];
        if (types.values[f].size() != function.value_count || types.locals[f].size() != function.local_count) {
            error = "checked type completeness state count mismatch"; return false;
        }
        const auto required = [&](uint32_t index, bool local_slot) {
            const auto& identities = local_slot ? types.locals[f] : types.values[f];
            if (index < identities.size() && identities[index]) return true;
            error = "checked function " + std::to_string(f) + " lacks an exact type for " +
                (local_slot ? "local " : "SSA value ") + std::to_string(index);
            return false;
        };
        for (const auto& parameter : function.parameters)
            if (!required(parameter.local_slot, true) ||
                (parameter.value != UINT32_MAX && !required(parameter.value, false))) return false;
        for (const auto& capture : function.captures)
            if (!required(capture.local_slot, true)) return false;
        for (const auto& block : function.blocks) {
            for (const auto& op : block.instructions) {
                if (op.result != UINT32_MAX && op.result_type != ScalarType::Void &&
                    !required(op.result, false)) {
                    error += " (producer opcode " + std::to_string(static_cast<unsigned>(op.opcode)) +
                        ", host " + std::to_string(op.host_module_index) + ":" +
                        std::to_string(op.host_function_ordinal) + ")";
                    return false;
                }
                if ((op.opcode == Opcode::LoadLocal || op.opcode == Opcode::StoreLocal) &&
                    !required(op.local_slot, true)) return false;
                if (op.opcode == Opcode::MakeClosure)
                    for (const auto& capture : op.captures)
                        if (!required(capture.source_local_slot, true)) return false;
            }
            const auto& term = block.terminator;
            const bool cleanup_return = term.kind == TerminatorKind::Return &&
                term.value == UINT32_MAX && term.result_type == ScalarType::Void;
            if ((term.kind == TerminatorKind::ConditionalBranch || term.kind == TerminatorKind::Suspend ||
                (term.kind == TerminatorKind::Return && function.result_type != ScalarType::Void && !cleanup_return)) &&
                !required(term.value, false)) return false;
        }
    }
    return true;
}
} // namespace vj::engine::cpp
#endif
