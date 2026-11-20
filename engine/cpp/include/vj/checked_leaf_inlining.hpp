#ifndef VJ_CHECKED_LEAF_INLINING_HPP
#define VJ_CHECKED_LEAF_INLINING_HPP

#include "vj/checked_function_tables.hpp"
#include <algorithm>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory_resource>
#include <optional>
#include <span>
#include <vector>

namespace vj::engine::cpp {

// A bounded, proof-oriented inliner. It clones a synchronous one-block body
// into an authenticated caller before frame and operation-plan construction.
// Calls, branches, mutable locals, captures, and suspension remain explicit
// activation boundaries. Host and aggregate operations are allowed because
// they are re-admitted against the caller's frame after the rewrite; a Task
// result is refused so asynchronous work cannot be hidden in a fused body.
struct CheckedLeafInlinePlan {
    std::pmr::vector<std::int32_t> value_parameters;
    std::pmr::vector<std::int32_t> local_parameters;
    std::size_t terminal_instruction = 0;
};

inline std::optional<CheckedLeafInlinePlan> checked_leaf_inline_plan(
    const CheckedFunctionTables& function,
    std::pmr::memory_resource* scratch = std::pmr::new_delete_resource()) {
    constexpr std::size_t kMaximumInlineInstructions = 32;
    if (function.descriptor.asynchronous || function.blocks.size() != 1 ||
        function.blocks.front().terminator.kind != VJ_CPP_TERMINATOR_RETURN ||
        function.blocks.front().terminator.value == UINT32_MAX || function.instructions.empty() ||
        function.instructions.size() > kMaximumInlineInstructions ||
        function.descriptor.value_count != function.value_type_roots.size()) return std::nullopt;
    const auto& block = function.blocks.front();
    const auto end = static_cast<std::size_t>(block.first_instruction) + block.instruction_count;
    if (end != function.instructions.size() || block.first_instruction >= end ||
        block.terminator.value >= function.descriptor.value_count)
        return std::nullopt;
    std::pmr::vector<std::int32_t> value_parameters(function.descriptor.value_count, -1, scratch);
    std::pmr::vector<std::int32_t> local_parameters(function.descriptor.local_count, -1, scratch);
    for (std::size_t index = 0; index < function.parameters.size(); ++index) {
        const auto& parameter = function.parameters[index];
        if (parameter.local_slot >= local_parameters.size() ||
            local_parameters[parameter.local_slot] != -1) return std::nullopt;
        local_parameters[parameter.local_slot] = static_cast<std::int32_t>(index);
        if (parameter.value != UINT32_MAX) {
            if (parameter.value >= value_parameters.size() || value_parameters[parameter.value] != -1)
                return std::nullopt;
            value_parameters[parameter.value] = static_cast<std::int32_t>(index);
        }
        switch (parameter.scalar_type) {
            case VJ_CPP_SCALAR_BOOL: case VJ_CPP_SCALAR_INT: case VJ_CPP_SCALAR_FLOAT:
            case VJ_CPP_SCALAR_STRING: case VJ_CPP_SCALAR_HANDLE: break;
            default: return std::nullopt;
        }
    }
    const auto& last = function.instructions[end - 1];
    if (last.result != block.terminator.value || last.result == UINT32_MAX ||
        last.result_type == VJ_CPP_SCALAR_TASK ||
        last.result_type != function.descriptor.result_type) return std::nullopt;
    for (std::size_t index = 0; index < function.instructions.size(); ++index) {
        const auto& instruction = function.instructions[index];
        switch (instruction.opcode) {
            case VJ_CPP_OPCODE_LOAD_LOCAL:
                if (instruction.local_slot >= local_parameters.size() ||
                    local_parameters[instruction.local_slot] == -1 || instruction.result == UINT32_MAX ||
                    instruction.result >= value_parameters.size())
                    return std::nullopt;
                break;
            case VJ_CPP_OPCODE_BOOL_CONSTANT: case VJ_CPP_OPCODE_INT_CONSTANT:
            case VJ_CPP_OPCODE_FLOAT_CONSTANT: case VJ_CPP_OPCODE_STRING_CONSTANT:
            case VJ_CPP_OPCODE_ADD_INT: case VJ_CPP_OPCODE_SUBTRACT_INT:
            case VJ_CPP_OPCODE_MULTIPLY_INT: case VJ_CPP_OPCODE_LESS_THAN_INT:
            case VJ_CPP_OPCODE_EQUAL_INT: case VJ_CPP_OPCODE_EQUAL_BOOL:
            case VJ_CPP_OPCODE_NEGATE_INT: case VJ_CPP_OPCODE_NOT_BOOL:
            case VJ_CPP_OPCODE_ADD_FLOAT: case VJ_CPP_OPCODE_SUBTRACT_FLOAT:
            case VJ_CPP_OPCODE_MULTIPLY_FLOAT: case VJ_CPP_OPCODE_DIVIDE_FLOAT:
            case VJ_CPP_OPCODE_NEGATE_FLOAT: case VJ_CPP_OPCODE_LESS_THAN_FLOAT:
            case VJ_CPP_OPCODE_EQUAL_FLOAT: case VJ_CPP_OPCODE_INT_TO_FLOAT: case VJ_CPP_OPCODE_CALL_HOST:
            case VJ_CPP_OPCODE_RECORD_PRIMITIVE: case VJ_CPP_OPCODE_ARRAY_PRIMITIVE:
                if (instruction.result == UINT32_MAX || instruction.result >= value_parameters.size())
                    return std::nullopt;
                if (instruction.result_type == VJ_CPP_SCALAR_TASK) return std::nullopt;
                if (instruction.opcode == VJ_CPP_OPCODE_STRING_CONSTANT &&
                    instruction.result_type != VJ_CPP_SCALAR_STRING) return std::nullopt;
                break;
            // These operations either introduce a new control/ownership
            // boundary or mutate state outside the fused value graph.
            case VJ_CPP_OPCODE_STORE_LOCAL: case VJ_CPP_OPCODE_PHI:
            case VJ_CPP_OPCODE_FUNCTION_ID: case VJ_CPP_OPCODE_HOST_FUNCTION_ID:
            case VJ_CPP_OPCODE_CALL_DIRECT: case VJ_CPP_OPCODE_CALL_INDIRECT:
            case VJ_CPP_OPCODE_LOAD_GLOBAL: case VJ_CPP_OPCODE_STORE_GLOBAL:
            case VJ_CPP_OPCODE_RESUME_VALUE: case VJ_CPP_OPCODE_MAKE_CLOSURE:
                return std::nullopt;
            default: return std::nullopt;
        }
        if (index == end - 1 && instruction.opcode == VJ_CPP_OPCODE_LOAD_LOCAL) return std::nullopt;
    }
    return CheckedLeafInlinePlan{std::move(value_parameters), std::move(local_parameters), end - 1};
}

inline bool checked_leaf_inline_call(
    CheckedFunctionTables& caller, std::size_t call_index,
    const CheckedFunctionTables& callee, const CheckedLeafInlinePlan& plan,
    std::pmr::memory_resource* scratch = std::pmr::new_delete_resource()) {
    if (call_index >= caller.instructions.size()) return false;
    const auto call = caller.instructions[call_index];
    if (call.opcode != VJ_CPP_OPCODE_CALL_DIRECT || call.result == UINT32_MAX ||
        call.first_call_argument > caller.call_arguments.size() ||
        call.call_argument_count > caller.call_arguments.size() - call.first_call_argument ||
        call.call_argument_count != callee.parameters.size() ||
        plan.terminal_instruction >= callee.instructions.size() ||
        call.result_type != callee.instructions[plan.terminal_instruction].result_type) return false;
    for (std::size_t argument = 0; argument < call.call_argument_count; ++argument)
        if (caller.call_arguments[call.first_call_argument + argument].value >= caller.descriptor.value_count)
            return false;
    std::pmr::vector<std::uint32_t> values(callee.descriptor.value_count, UINT32_MAX, scratch);
    std::pmr::vector<VjCppScalarCfgCallArgument> appended_arguments{scratch};
    std::pmr::vector<std::uint32_t> cloned_roots{scratch};
    std::pmr::vector<VjCppScalarCfgInstruction> cloned{scratch};
    cloned.reserve(callee.instructions.size());
    cloned_roots.reserve(callee.instructions.size());
    if (caller.descriptor.value_count > std::numeric_limits<std::uint32_t>::max() - 32u) return false;
    std::uint32_t next_value = caller.descriptor.value_count;
    for (std::size_t index = 0; index < callee.instructions.size(); ++index) {
        const auto& source = callee.instructions[index];
        if (source.opcode == VJ_CPP_OPCODE_LOAD_LOCAL) {
            const auto parameter = plan.local_parameters[source.local_slot];
            if (parameter < 0 || static_cast<std::uint32_t>(parameter) >= call.call_argument_count) return false;
            values[source.result] = caller.call_arguments[call.first_call_argument + parameter].value;
            continue;
        }
        auto operand = [&](std::uint32_t value) -> std::optional<std::uint32_t> {
            if (value >= values.size()) return std::nullopt;
            if (values[value] != UINT32_MAX) return values[value];
            const auto parameter = plan.value_parameters[value];
            if (parameter < 0 || static_cast<std::uint32_t>(parameter) >= call.call_argument_count) return std::nullopt;
            return caller.call_arguments[call.first_call_argument + parameter].value;
        };
        auto copy = source;
        if (source.opcode == VJ_CPP_OPCODE_ADD_INT || source.opcode == VJ_CPP_OPCODE_SUBTRACT_INT ||
            source.opcode == VJ_CPP_OPCODE_MULTIPLY_INT || source.opcode == VJ_CPP_OPCODE_LESS_THAN_INT ||
            source.opcode == VJ_CPP_OPCODE_EQUAL_INT || source.opcode == VJ_CPP_OPCODE_EQUAL_BOOL ||
            source.opcode == VJ_CPP_OPCODE_ADD_FLOAT || source.opcode == VJ_CPP_OPCODE_SUBTRACT_FLOAT ||
            source.opcode == VJ_CPP_OPCODE_MULTIPLY_FLOAT || source.opcode == VJ_CPP_OPCODE_DIVIDE_FLOAT ||
            source.opcode == VJ_CPP_OPCODE_LESS_THAN_FLOAT || source.opcode == VJ_CPP_OPCODE_EQUAL_FLOAT) {
            const auto left = operand(source.left); const auto right = operand(source.right);
            if (!left || !right) return false;
            copy.left = *left; copy.right = *right;
        } else if (source.opcode == VJ_CPP_OPCODE_NEGATE_INT || source.opcode == VJ_CPP_OPCODE_NEGATE_FLOAT ||
                   source.opcode == VJ_CPP_OPCODE_NOT_BOOL || source.opcode == VJ_CPP_OPCODE_INT_TO_FLOAT) {
            const auto left = operand(source.left); if (!left) return false; copy.left = *left;
        }
        if (source.opcode == VJ_CPP_OPCODE_CALL_HOST ||
            source.opcode == VJ_CPP_OPCODE_RECORD_PRIMITIVE ||
            source.opcode == VJ_CPP_OPCODE_ARRAY_PRIMITIVE) {
            const auto begin = static_cast<std::size_t>(source.first_call_argument);
            const auto count = static_cast<std::size_t>(source.call_argument_count);
            if (begin > callee.call_arguments.size() || count > callee.call_arguments.size() - begin)
                return false;
            if (caller.call_arguments.size() > std::numeric_limits<std::uint32_t>::max() - appended_arguments.size())
                return false;
            copy.first_call_argument = static_cast<std::uint32_t>(caller.call_arguments.size() + appended_arguments.size());
            copy.call_argument_count = static_cast<std::uint32_t>(count);
            for (std::size_t argument = begin; argument < begin + count; ++argument) {
                const auto mapped = operand(callee.call_arguments[argument].value);
                if (!mapped) return false;
                auto value = callee.call_arguments[argument];
                value.value = *mapped;
                appended_arguments.push_back(value);
            }
        }
        if (index == plan.terminal_instruction) copy.result = call.result;
        else {
            if (next_value == UINT32_MAX || next_value >= caller.descriptor.value_count + 32u) return false;
            copy.result = next_value++;
            if (source.result >= callee.value_type_roots.size()) return false;
            cloned_roots.push_back(callee.value_type_roots[source.result]);
        }
        values[source.result] = copy.result;
        cloned.push_back(copy);
    }
    if (cloned.empty()) return false;
    std::size_t block_index = SIZE_MAX;
    for (std::size_t index = 0; index < caller.blocks.size(); ++index) {
        const auto first = caller.blocks[index].first_instruction;
        const auto end = static_cast<std::size_t>(first) + caller.blocks[index].instruction_count;
        if (call_index >= first && call_index < end) { block_index = index; break; }
    }
    if (block_index == SIZE_MAX) return false;
    if (caller.call_arguments.size() > std::numeric_limits<std::uint32_t>::max() - appended_arguments.size())
        return false;
    if (caller.instructions.size() > std::numeric_limits<std::uint32_t>::max() - cloned.size() + 1)
        return false;
    const auto delta = static_cast<std::int64_t>(cloned.size()) - 1;
    for (std::size_t index = 0; index < caller.blocks.size(); ++index) {
        if (index == block_index) {
            const auto count = static_cast<std::int64_t>(caller.blocks[index].instruction_count) + delta;
            if (count < 0 || count > std::numeric_limits<std::uint32_t>::max()) return false;
        } else if (caller.blocks[index].first_instruction > call_index) {
            const auto first = static_cast<std::int64_t>(caller.blocks[index].first_instruction) + delta;
            if (first < 0 || first > std::numeric_limits<std::uint32_t>::max()) return false;
        }
    }
    caller.call_arguments.insert(caller.call_arguments.end(), appended_arguments.begin(), appended_arguments.end());
    caller.instructions.insert(caller.instructions.begin() + static_cast<std::ptrdiff_t>(call_index), cloned.begin(), cloned.end());
    caller.instructions.erase(caller.instructions.begin() + static_cast<std::ptrdiff_t>(call_index + cloned.size()));
    for (std::size_t index = 0; index < caller.blocks.size(); ++index) {
        if (index == block_index) {
            const auto count = static_cast<std::int64_t>(caller.blocks[index].instruction_count) + delta;
            caller.blocks[index].instruction_count = static_cast<std::uint32_t>(count);
        } else if (caller.blocks[index].first_instruction > call_index) {
            const auto first = static_cast<std::int64_t>(caller.blocks[index].first_instruction) + delta;
            caller.blocks[index].first_instruction = static_cast<std::uint32_t>(first);
        }
    }
    caller.descriptor.value_count = next_value;
    caller.value_type_roots.insert(caller.value_type_roots.end(), cloned_roots.begin(), cloned_roots.end());
    return true;
}

inline std::size_t fold_checked_leaf_inlines(std::span<CheckedFunctionTables> functions,
    std::size_t* rewrite_count = nullptr, const std::function<bool()>& cancelled = {},
    std::pmr::memory_resource* scratch = std::pmr::new_delete_resource(),
    std::span<std::uint8_t> rewritten_callers = {}) {
    constexpr std::size_t kMaximumCallerInstructions = 4096;
    std::size_t changed = 0;
    for (std::size_t caller_index = 0; caller_index < functions.size(); ++caller_index) {
        if (cancelled && cancelled()) return changed;
        auto& caller = functions[caller_index];
        for (std::size_t index = 0; index < caller.instructions.size(); ++index) {
            const auto& call = caller.instructions[index];
            if (call.opcode != VJ_CPP_OPCODE_CALL_DIRECT || call.target_function >= functions.size() ||
                call.target_function == caller_index) continue;
            std::size_t call_block = SIZE_MAX;
            for (std::size_t block_index = 0; block_index < caller.blocks.size(); ++block_index) {
                const auto first = caller.blocks[block_index].first_instruction;
                const auto end = static_cast<std::size_t>(first) + caller.blocks[block_index].instruction_count;
                if (index >= first && index < end) { call_block = block_index; break; }
            }
            if (call_block == SIZE_MAX) continue;
            // CALL_DIRECT is already an admitted static edge.  Older code
            // required a preceding FUNCTION_ID value as a second proof.  That
            // made the native tier fall back for ordinary statically resolved
            // calls whose function value was never materialized.  The checked
            // direct-site catalog is the authoritative proof here; indirect
            // calls never enter this pass.
            const auto target_function = call.target_function;
            const auto plan = checked_leaf_inline_plan(functions[target_function], scratch);
            if (!plan) continue;
            if (caller.instructions.size() + functions[target_function].instructions.size() > kMaximumCallerInstructions)
                continue;
            const auto caller_instruction_count = caller.instructions.size();
            if (checked_leaf_inline_call(caller, index, functions[target_function], *plan, scratch)) {
                ++changed;
                if (caller_index < rewritten_callers.size()) rewritten_callers[caller_index] = 1;
                const auto inserted_instruction_count = caller.instructions.size() - caller_instruction_count + 1;
                index += inserted_instruction_count - 1;
            }
        }
    }
    if (rewrite_count) *rewrite_count = changed;
    return changed;
}

} // namespace vj::engine::cpp
#endif
