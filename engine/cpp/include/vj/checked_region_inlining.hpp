#ifndef VJ_CHECKED_REGION_INLINING_HPP
#define VJ_CHECKED_REGION_INLINING_HPP

#include "vj/checked_function_tables.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory_resource>
#include <optional>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace vj::engine::cpp {

// A bounded, acyclic CFG region that can be copied into a caller before frame
// and operation-plan construction. This is deliberately separate from the
// one-block leaf inliner: the region keeps control flow, but still refuses all
// ownership and scheduling boundaries.
struct CheckedRegionInlinePlan {
    std::pmr::vector<std::uint32_t> blocks;
    std::uint32_t return_block = UINT32_MAX;
    std::size_t return_instruction = 0;
};

enum class CheckedRegionInlineFailure : std::uint8_t {
    None,
    Precondition,
    Argument,
    Capacity,
    Parameter,
    Local,
    TypeRoot,
    Phi,
    Operand,
    CallArgument,
    NestedDirectIdentity,
    Result,
    TerminatorOperand,
    ReturnControl,
    CallerBlock,
    Count,
};

inline constexpr std::array<const char*, static_cast<std::size_t>(CheckedRegionInlineFailure::Count)>
    kCheckedRegionInlineFailureNames = {
        "none", "precondition", "argument", "capacity", "parameter", "local", "typeRoot",
        "phi", "operand", "callArgument", "nestedDirectIdentity", "result", "terminatorOperand",
        "returnControl", "callerBlock",
    };

struct CheckedRegionInlineStats {
    std::size_t functions = 0;
    std::size_t planned_functions = 0;
    std::size_t plan_rejected_async = 0;
    std::size_t plan_rejected_size = 0;
    std::size_t plan_rejected_opcode = 0;
    std::size_t plan_rejected_control = 0;
    std::size_t plan_rejected_multiple_return = 0;
    std::size_t plan_rejected_task = 0;
    std::array<std::size_t, 256> unsupported_opcode_counts{};
    std::size_t direct_calls = 0;
    std::size_t target_without_plan = 0;
    std::size_t async_target = 0;
    std::size_t cyclic_target = 0;
    std::size_t async_descendant = 0;
    std::size_t unauthenticated = 0;
    std::size_t growth_rejected = 0;
    std::size_t mapping_rejected = 0;
    std::array<std::size_t, static_cast<std::size_t>(CheckedRegionInlineFailure::Count)> mapping_failure_counts{};
    std::size_t rewrites = 0;
};

// Canonicalize a non-void synchronous body to one return block. This is a CFG
// normalization, not an optimization: each original return edge remains an
// explicit predecessor of a new phi, so diagnostics, failure edges, and value
// identity remain observable to later admission passes.
inline std::size_t normalize_checked_single_returns(std::span<CheckedFunctionTables> functions) {
    std::size_t changed = 0;
    for (auto& function : functions) {
        if (function.descriptor.asynchronous || function.descriptor.result_type == VJ_CPP_SCALAR_VOID ||
            function.blocks.empty() || function.descriptor.value_count == UINT32_MAX) continue;
        std::vector<std::size_t> returns;
        for (std::size_t index = 0; index < function.blocks.size(); ++index)
            if (function.blocks[index].terminator.kind == VJ_CPP_TERMINATOR_RETURN) returns.push_back(index);
        if (returns.size() <= 1) continue;
        const auto join_id = [&] {
            std::uint32_t id = 0;
            for (const auto& block : function.blocks) id = std::max(id, block.id + 1);
            return id;
        }();
        const auto phi_result = function.descriptor.value_count;
        if (function.value_type_roots.empty() || returns.front() >= function.blocks.size()) continue;
        std::vector<std::uint32_t> return_values;
        return_values.reserve(returns.size());
        for (const auto index : returns) {
            const auto& terminator = function.blocks[index].terminator;
            if (terminator.value == UINT32_MAX || terminator.value >= function.descriptor.value_count ||
                terminator.result_type != function.descriptor.result_type) {
                return_values.clear();
                break;
            }
            return_values.push_back(terminator.value);
        }
        if (return_values.size() != returns.size()) continue;
        const auto result_root = function.value_type_roots[return_values.front()];
        VjCppScalarCfgInstruction phi{};
        phi.opcode = VJ_CPP_OPCODE_PHI;
        phi.result = phi_result;
        phi.result_type = function.descriptor.result_type;
        phi.first_phi_input = static_cast<std::uint32_t>(function.phi_inputs.size());
        phi.phi_input_count = static_cast<std::uint32_t>(returns.size());
        for (std::size_t return_index = 0; return_index < returns.size(); ++return_index) {
            const auto index = returns[return_index];
            function.phi_inputs.push_back({function.blocks[index].id, return_values[return_index]});
            function.blocks[index].terminator.kind = VJ_CPP_TERMINATOR_BRANCH;
            function.blocks[index].terminator.first_block = join_id;
            function.blocks[index].terminator.value = UINT32_MAX;
        }
        if (function.phi_inputs.size() != phi.first_phi_input + returns.size()) std::terminate();
        phi.immediate = 0;
        const auto first_instruction = static_cast<std::uint32_t>(function.instructions.size());
        function.instructions.push_back(phi);
        VjCppScalarCfgBlock join{};
        join.id = join_id;
        join.first_instruction = first_instruction;
        join.instruction_count = 1;
        join.terminator.kind = VJ_CPP_TERMINATOR_RETURN;
        join.terminator.value = phi_result;
        join.terminator.result_type = function.descriptor.result_type;
        function.blocks.push_back(join);
        function.value_type_roots.push_back(result_root);
        ++function.descriptor.value_count;
        ++changed;
    }
    return changed;
}

inline bool checked_region_inline_opcode(std::uint32_t opcode) {
    switch (opcode) {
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
        case VJ_CPP_OPCODE_PHI: case VJ_CPP_OPCODE_LOAD_LOCAL: case VJ_CPP_OPCODE_STORE_LOCAL:
        case VJ_CPP_OPCODE_FUNCTION_ID: case VJ_CPP_OPCODE_CALL_DIRECT:
            return true;
        default: return false;
    }
}

inline std::optional<CheckedRegionInlinePlan> checked_region_inline_plan(
    const CheckedFunctionTables& function,
    std::span<const std::uint8_t> shared_locals = {},
    std::pmr::memory_resource* scratch = std::pmr::new_delete_resource()) {
    constexpr std::size_t kMaximumBlocks = 16;
    constexpr std::size_t kMaximumInstructions = 96;
    if (function.descriptor.asynchronous || function.blocks.empty() ||
        function.blocks.size() > kMaximumBlocks || function.instructions.empty() ||
        function.instructions.size() > kMaximumInstructions ||
        function.descriptor.value_count != function.value_type_roots.size()) return std::nullopt;

    std::pmr::unordered_map<std::uint32_t, std::size_t> by_id{scratch};
    for (std::size_t index = 0; index < function.blocks.size(); ++index) {
        const auto& block = function.blocks[index];
        if (!by_id.emplace(block.id, index).second) return std::nullopt;
        const auto end = static_cast<std::size_t>(block.first_instruction) + block.instruction_count;
        if (end > function.instructions.size()) return std::nullopt;
        for (std::size_t instruction = block.first_instruction; instruction < end; ++instruction)
            if (!checked_region_inline_opcode(function.instructions[instruction].opcode)) return std::nullopt;
    }
    if (!by_id.contains(function.descriptor.entry_block)) return std::nullopt;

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

    std::pmr::vector<std::uint32_t> order{scratch};
    std::pmr::unordered_set<std::uint32_t> visiting{scratch}, visited{scratch};
    std::optional<std::uint32_t> return_block;
    std::size_t return_instruction = 0;
    const auto visit = [&](auto&& self, std::uint32_t id) -> bool {
        if (visiting.contains(id)) return false;
        if (visited.contains(id)) return true;
        const auto found = by_id.find(id);
        if (found == by_id.end()) return false;
        visiting.insert(id);
        const auto& block = function.blocks[found->second];
        const auto end = static_cast<std::size_t>(block.first_instruction) + block.instruction_count;
        for (std::size_t instruction = block.first_instruction; instruction < end; ++instruction) {
            const auto& op = function.instructions[instruction];
            if ((op.opcode == VJ_CPP_OPCODE_LOAD_LOCAL || op.opcode == VJ_CPP_OPCODE_STORE_LOCAL) &&
                (op.local_slot >= function.descriptor.local_count ||
                 (op.local_slot < shared_locals.size() && shared_locals[op.local_slot])))
                return false;
            if (op.opcode == VJ_CPP_OPCODE_STORE_LOCAL) {
                if (std::any_of(function.parameters.begin(), function.parameters.end(),
                    [&](const auto& parameter) { return parameter.local_slot == op.local_slot; })) return false;
                if (op.left >= function.descriptor.value_count) return false;
            } else if (op.result == UINT32_MAX || op.result >= function.descriptor.value_count) return false;
            if (op.opcode == VJ_CPP_OPCODE_STRING_CONSTANT && op.result_type != VJ_CPP_SCALAR_STRING)
                return false;
            if (op.result_type == VJ_CPP_SCALAR_TASK) return false;
        }
        const auto& terminator = block.terminator;
        if (terminator.kind == VJ_CPP_TERMINATOR_RETURN) {
            if (return_block || terminator.value == UINT32_MAX || end == block.first_instruction ||
                terminator.value >= function.descriptor.value_count ||
                function.instructions[end - 1].result != terminator.value)
                return false;
            return_block = id;
            return_instruction = end - 1;
        } else if (terminator.kind == VJ_CPP_TERMINATOR_BRANCH) {
            if (!self(self, terminator.first_block)) return false;
        } else if (terminator.kind == VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH) {
            if (terminator.value >= function.descriptor.value_count ||
                !self(self, terminator.first_block) || !self(self, terminator.second_block)) return false;
        } else return false;
        visiting.erase(id); visited.insert(id); order.push_back(id); return true;
    };
    if (!visit(visit, function.descriptor.entry_block) || !return_block || order.size() > kMaximumBlocks)
        return std::nullopt;
    std::reverse(order.begin(), order.end());
    return CheckedRegionInlinePlan{std::move(order), *return_block, return_instruction};
}

inline bool checked_region_inline_call(
    CheckedFunctionTables& caller, std::size_t call_index,
    const CheckedFunctionTables& callee, const CheckedRegionInlinePlan& plan,
    CheckedRegionInlineFailure* failure = nullptr,
    std::pmr::memory_resource* scratch = std::pmr::new_delete_resource()) {
    if (failure) *failure = CheckedRegionInlineFailure::None;
    const auto reject = [&](CheckedRegionInlineFailure reason) {
        if (failure) *failure = reason;
        return false;
    };
    if (call_index >= caller.instructions.size()) return reject(CheckedRegionInlineFailure::Precondition);
    const auto call = caller.instructions[call_index];
    if (call.opcode != VJ_CPP_OPCODE_CALL_DIRECT || call.result == UINT32_MAX ||
        call.first_call_argument > caller.call_arguments.size() ||
        call.call_argument_count != callee.parameters.size() ||
        call.call_argument_count > caller.call_arguments.size() - call.first_call_argument ||
        plan.return_block == UINT32_MAX || plan.return_instruction >= callee.instructions.size() ||
        call.result_type != callee.instructions[plan.return_instruction].result_type)
        return reject(CheckedRegionInlineFailure::Precondition);
    for (std::size_t index = 0; index < call.call_argument_count; ++index)
        if (caller.call_arguments[call.first_call_argument + index].value >= caller.descriptor.value_count)
            return reject(CheckedRegionInlineFailure::Argument);

    std::pmr::unordered_map<std::uint32_t, std::size_t> callee_blocks{scratch};
    for (std::size_t index = 0; index < callee.blocks.size(); ++index)
        callee_blocks.emplace(callee.blocks[index].id, index);
    std::pmr::unordered_map<std::uint32_t, std::uint32_t> block_map{scratch};
    std::uint32_t next_block = 0;
    for (const auto& block : caller.blocks) next_block = std::max(next_block, block.id + 1);
    for (const auto id : plan.blocks) block_map.emplace(id, next_block++);

    std::pmr::vector<std::int32_t> parameters(callee.descriptor.value_count, -1, scratch);
    std::pmr::vector<std::int32_t> local_parameters(callee.descriptor.local_count, -1, scratch);
    for (std::size_t index = 0; index < callee.parameters.size(); ++index) {
        const auto& parameter = callee.parameters[index];
        if (parameter.local_slot >= local_parameters.size() ||
            local_parameters[parameter.local_slot] != -1)
            return reject(CheckedRegionInlineFailure::Parameter);
        local_parameters[parameter.local_slot] = static_cast<std::int32_t>(index);
        if (parameter.value != UINT32_MAX && parameter.value < parameters.size())
            parameters[parameter.value] = static_cast<std::int32_t>(index);
    }
    std::pmr::vector<std::uint32_t> values(callee.descriptor.value_count, UINT32_MAX, scratch);
    std::pmr::vector<VjCppScalarCfgInstruction> cloned{scratch};
    std::pmr::vector<VjCppScalarCfgPhiInput> cloned_phi{scratch};
    std::pmr::vector<VjCppScalarCfgCallArgument> appended_arguments{scratch};
    std::pmr::vector<std::uint32_t> cloned_roots{scratch};
    std::pmr::vector<std::uint32_t> appended_local_roots{scratch};
    std::pmr::vector<std::uint32_t> local_map(callee.descriptor.local_count, UINT32_MAX, scratch);
    std::uint32_t next_value = caller.descriptor.value_count;
    cloned.reserve(callee.instructions.size());
    auto operand = [&](std::uint32_t value) -> std::optional<std::uint32_t> {
        if (value >= values.size()) return std::nullopt;
        if (values[value] != UINT32_MAX) return values[value];
        const auto parameter = parameters[value];
        if (parameter < 0 || static_cast<std::size_t>(parameter) >= call.call_argument_count) return std::nullopt;
        return caller.call_arguments[call.first_call_argument + static_cast<std::size_t>(parameter)].value;
    };
    std::pmr::vector<VjCppScalarCfgBlock> region_blocks{scratch};
    const auto append_root = [&](std::uint32_t source, std::uint32_t result) {
        if (source >= callee.value_type_roots.size()) return false;
        cloned_roots.push_back(callee.value_type_roots[source]);
        (void)result;
        return true;
    };
    if (caller.descriptor.value_count > std::numeric_limits<std::uint32_t>::max() - 256u)
        return reject(CheckedRegionInlineFailure::Capacity);
    for (const auto id : plan.blocks) {
        const auto block = callee.blocks[callee_blocks.at(id)];
        VjCppScalarCfgBlock copy{}; copy.id = block_map.at(id);
        copy.first_instruction = static_cast<std::uint32_t>(caller.instructions.size() + cloned.size());
        const auto end = static_cast<std::size_t>(block.first_instruction) + block.instruction_count;
        for (std::size_t source_index = block.first_instruction; source_index < end; ++source_index) {
            const auto& source = callee.instructions[source_index];
            if (source.opcode == VJ_CPP_OPCODE_LOAD_LOCAL) {
                if (source.local_slot < local_parameters.size()) {
                    const auto parameter = local_parameters[source.local_slot];
                    if (parameter >= 0) {
                        if (static_cast<std::size_t>(parameter) >= call.call_argument_count)
                            return reject(CheckedRegionInlineFailure::Parameter);
                        values[source.result] = caller.call_arguments[
                            call.first_call_argument + static_cast<std::size_t>(parameter)].value;
                        continue;
                    }
                }
                if (source.local_slot >= callee.descriptor.local_count)
                    return reject(CheckedRegionInlineFailure::Local);
                if (local_map[source.local_slot] == UINT32_MAX) {
                    if (callee.local_type_roots.size() != callee.descriptor.local_count)
                        return reject(CheckedRegionInlineFailure::Local);
                    local_map[source.local_slot] = caller.descriptor.local_count + static_cast<std::uint32_t>(appended_local_roots.size());
                    appended_local_roots.push_back(callee.local_type_roots[source.local_slot]);
                }
                auto instruction = source;
                instruction.local_slot = local_map[source.local_slot];
                instruction.result = next_value++;
                if (!append_root(source.result, instruction.result))
                    return reject(CheckedRegionInlineFailure::TypeRoot);
                values[source.result] = instruction.result; cloned.push_back(instruction); continue;
            }
            auto instruction = source;
            auto map_operand = [&](std::uint32_t& value) {
                const auto mapped = operand(value); if (!mapped) return false; value = *mapped; return true;
            };
            switch (source.opcode) {
                case VJ_CPP_OPCODE_PHI:
                    instruction.first_phi_input = static_cast<std::uint32_t>(caller.phi_inputs.size() + cloned_phi.size());
                    instruction.phi_input_count = source.phi_input_count;
                    for (std::uint32_t input = 0; input < source.phi_input_count; ++input) {
                        if (source.first_phi_input + input >= callee.phi_inputs.size())
                            return reject(CheckedRegionInlineFailure::Phi);
                        auto phi = callee.phi_inputs[source.first_phi_input + input];
                        const auto mapped = operand(phi.value);
                        if (!mapped) return reject(CheckedRegionInlineFailure::Phi);
                        phi.value = *mapped; phi.predecessor = block_map.at(phi.predecessor); cloned_phi.push_back(phi);
                    }
                    break;
                case VJ_CPP_OPCODE_ADD_INT: case VJ_CPP_OPCODE_SUBTRACT_INT:
                case VJ_CPP_OPCODE_MULTIPLY_INT: case VJ_CPP_OPCODE_LESS_THAN_INT:
                case VJ_CPP_OPCODE_EQUAL_INT: case VJ_CPP_OPCODE_EQUAL_BOOL:
                case VJ_CPP_OPCODE_ADD_FLOAT: case VJ_CPP_OPCODE_SUBTRACT_FLOAT:
                case VJ_CPP_OPCODE_MULTIPLY_FLOAT: case VJ_CPP_OPCODE_DIVIDE_FLOAT:
                case VJ_CPP_OPCODE_LESS_THAN_FLOAT: case VJ_CPP_OPCODE_EQUAL_FLOAT:
                    if (!map_operand(instruction.left) || !map_operand(instruction.right))
                        return reject(CheckedRegionInlineFailure::Operand);
                    break;
                case VJ_CPP_OPCODE_NEGATE_INT: case VJ_CPP_OPCODE_NEGATE_FLOAT: case VJ_CPP_OPCODE_NOT_BOOL:
                case VJ_CPP_OPCODE_INT_TO_FLOAT:
                    if (!map_operand(instruction.left)) return reject(CheckedRegionInlineFailure::Operand);
                    break;
                case VJ_CPP_OPCODE_STORE_LOCAL:
                    if (source.local_slot >= callee.descriptor.local_count ||
                        callee.local_type_roots.size() != callee.descriptor.local_count)
                        return reject(CheckedRegionInlineFailure::Local);
                    if (local_map[source.local_slot] == UINT32_MAX) {
                        local_map[source.local_slot] = caller.descriptor.local_count + static_cast<std::uint32_t>(appended_local_roots.size());
                        appended_local_roots.push_back(callee.local_type_roots[source.local_slot]);
                    }
                    instruction.local_slot = local_map[source.local_slot];
                    if (!map_operand(instruction.left)) return reject(CheckedRegionInlineFailure::Operand);
                    break;
                case VJ_CPP_OPCODE_CALL_DIRECT: case VJ_CPP_OPCODE_CALL_HOST:
                case VJ_CPP_OPCODE_RECORD_PRIMITIVE: case VJ_CPP_OPCODE_ARRAY_PRIMITIVE: {
                    const auto begin = static_cast<std::size_t>(source.first_call_argument);
                    const auto count = static_cast<std::size_t>(source.call_argument_count);
                    if (begin > callee.call_arguments.size() || count > callee.call_arguments.size() - begin)
                        return reject(CheckedRegionInlineFailure::CallArgument);
                    if (caller.call_arguments.size() > std::numeric_limits<std::uint32_t>::max() - appended_arguments.size())
                        return reject(CheckedRegionInlineFailure::Capacity);
                    instruction.first_call_argument = static_cast<std::uint32_t>(caller.call_arguments.size() + appended_arguments.size());
                    instruction.call_argument_count = static_cast<std::uint32_t>(count);
                    for (std::size_t argument = begin; argument < begin + count; ++argument) {
                        auto item = callee.call_arguments[argument]; const auto mapped = operand(item.value);
                        if (!mapped) return reject(CheckedRegionInlineFailure::CallArgument);
                        item.value = *mapped; appended_arguments.push_back(item);
                    }
                    if (source.opcode == VJ_CPP_OPCODE_CALL_DIRECT && !map_operand(instruction.left))
                        return reject(CheckedRegionInlineFailure::NestedDirectIdentity);
                    break;
                }
                default: break;
            }
            if (source.opcode == VJ_CPP_OPCODE_STORE_LOCAL) {
                cloned.push_back(instruction); continue;
            }
            if (source_index == plan.return_instruction) instruction.result = call.result;
            else {
                if (source.result == UINT32_MAX || next_value == UINT32_MAX)
                    return reject(CheckedRegionInlineFailure::Result);
                instruction.result = next_value++;
                if (!append_root(source.result, instruction.result))
                    return reject(CheckedRegionInlineFailure::TypeRoot);
            }
            values[source.result] = instruction.result; cloned.push_back(instruction);
        }
        copy.instruction_count = static_cast<std::uint32_t>(cloned.size()) - (copy.first_instruction - caller.instructions.size());
        copy.terminator = block.terminator;
        if (copy.terminator.kind == VJ_CPP_TERMINATOR_BRANCH || copy.terminator.kind == VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH) {
            copy.terminator.first_block = block_map.at(block.terminator.first_block);
            if (copy.terminator.kind == VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH) {
                copy.terminator.second_block = block_map.at(block.terminator.second_block);
                const auto condition = operand(block.terminator.value);
                if (!condition) return reject(CheckedRegionInlineFailure::TerminatorOperand);
                copy.terminator.value = *condition;
            }
        } else if (copy.terminator.kind == VJ_CPP_TERMINATOR_RETURN) {
            if (id != plan.return_block) return reject(CheckedRegionInlineFailure::ReturnControl);
            copy.terminator.kind = VJ_CPP_TERMINATOR_BRANCH;
            copy.terminator.first_block = next_block;
            copy.terminator.value = UINT32_MAX;
        }
        region_blocks.push_back(copy);
    }

    std::size_t caller_block_index = SIZE_MAX;
    for (std::size_t index = 0; index < caller.blocks.size(); ++index) {
        const auto first = caller.blocks[index].first_instruction;
        const auto end = static_cast<std::size_t>(first) + caller.blocks[index].instruction_count;
        if (call_index >= first && call_index < end) { caller_block_index = index; break; }
    }
    if (caller_block_index == SIZE_MAX) return reject(CheckedRegionInlineFailure::CallerBlock);
    const auto original = caller.blocks[caller_block_index];
    const auto original_end = static_cast<std::size_t>(original.first_instruction) + original.instruction_count;
    std::pmr::vector<VjCppScalarCfgInstruction> prefix(caller.instructions.begin() + original.first_instruction,
        caller.instructions.begin() + static_cast<std::ptrdiff_t>(call_index), scratch);
    std::pmr::vector<VjCppScalarCfgInstruction> suffix(caller.instructions.begin() + static_cast<std::ptrdiff_t>(call_index + 1),
        caller.instructions.begin() + static_cast<std::ptrdiff_t>(original_end), scratch);
    const auto continuation = next_block;
    const bool returns_call_directly = suffix.empty() &&
        original.terminator.kind == VJ_CPP_TERMINATOR_RETURN &&
        original.terminator.value == call.result;
    VjCppScalarCfgBlock prefix_block = original; prefix_block.instruction_count = static_cast<std::uint32_t>(prefix.size());
    // The original terminator moves to the continuation. In particular, a
    // suspend's result type belongs there, not on the new branch.
    prefix_block.terminator = {};
    prefix_block.terminator.kind = VJ_CPP_TERMINATOR_BRANCH;
    prefix_block.terminator.value = UINT32_MAX;
    prefix_block.terminator.first_block = block_map.at(callee.descriptor.entry_block);
    VjCppScalarCfgBlock continuation_block = original; continuation_block.id = continuation;
    continuation_block.terminator = original.terminator;
    continuation_block.first_instruction = 0;
    continuation_block.instruction_count = static_cast<std::uint32_t>(suffix.size());
    for (auto& block : region_blocks)
        if (block.id == block_map.at(plan.return_block)) {
            if (returns_call_directly) block.terminator = original.terminator;
            else block.terminator.first_block = continuation;
        }

    decltype(caller.blocks) rebuilt{caller.blocks.get_allocator()};
    rebuilt.reserve(caller.blocks.size() + region_blocks.size() + 1);
    decltype(caller.instructions) instructions{caller.instructions.get_allocator()};
    instructions.reserve(caller.instructions.size() - 1 + cloned.size());
    for (std::size_t index = 0; index < caller.blocks.size(); ++index) {
        if (index == caller_block_index) {
            rebuilt.push_back(prefix_block);
            for (auto block : region_blocks) rebuilt.push_back(block);
            if (!returns_call_directly) rebuilt.push_back(continuation_block);
            instructions.insert(instructions.end(), prefix.begin(), prefix.end());
            instructions.insert(instructions.end(), cloned.begin(), cloned.end());
            if (!returns_call_directly)
                instructions.insert(instructions.end(), suffix.begin(), suffix.end());
        } else {
            rebuilt.push_back(caller.blocks[index]);
            const auto first = caller.blocks[index].first_instruction;
            const auto end = static_cast<std::size_t>(first) + caller.blocks[index].instruction_count;
            instructions.insert(instructions.end(), caller.instructions.begin() + first,
                caller.instructions.begin() + static_cast<std::ptrdiff_t>(end));
        }
    }
    std::size_t offset = 0;
    for (auto& block : rebuilt) {
        block.first_instruction = static_cast<std::uint32_t>(offset);
        offset += block.instruction_count;
    }
    // Eliminating a parameter LoadLocal is valid only when another cloned
    // instruction defines every retained SSA identity. In particular, a
    // callee that merely returns its parameter has no generic scalar copy
    // operation with which to define the caller's call-result slot. Reject
    // that rewrite transactionally and keep the original checked call.
    std::pmr::vector<std::uint8_t> defined(next_value, 0, scratch);
    for (const auto& parameter : caller.parameters)
        if (parameter.value != UINT32_MAX && parameter.value < defined.size())
            defined[parameter.value] = 1;
    for (const auto& instruction : instructions)
        if (instruction.result != UINT32_MAX && instruction.result < defined.size())
            defined[instruction.result] = 1;
    if (std::find(defined.begin(), defined.end(), 0) != defined.end())
        return reject(CheckedRegionInlineFailure::Result);
    caller.instructions = std::move(instructions);
    caller.blocks = std::move(rebuilt);
    // The continuation now owns every outgoing edge that previously belonged
    // to the split caller block. Existing successor PHIs must therefore name
    // the continuation as their predecessor; cloned callee PHIs use fresh
    // block identities and cannot alias the original caller block.
    if (!returns_call_directly)
        for (auto& phi : caller.phi_inputs)
            if (phi.predecessor == original.id) phi.predecessor = continuation;
    caller.call_arguments.insert(caller.call_arguments.end(), appended_arguments.begin(), appended_arguments.end());
    caller.phi_inputs.insert(caller.phi_inputs.end(), cloned_phi.begin(), cloned_phi.end());
    caller.descriptor.value_count = next_value;
    caller.value_type_roots.insert(caller.value_type_roots.end(), cloned_roots.begin(), cloned_roots.end());
    caller.local_type_roots.insert(caller.local_type_roots.end(), appended_local_roots.begin(), appended_local_roots.end());
    caller.descriptor.local_count += static_cast<std::uint32_t>(appended_local_roots.size());
    return true;
}

inline std::size_t fold_checked_region_inlines(std::span<CheckedFunctionTables> functions,
                                               CheckedRegionInlineStats* stats = nullptr,
                                               std::span<const std::span<const std::uint8_t>> shared_locals = {},
                                               const std::function<bool()>& cancelled = {},
                                               std::pmr::memory_resource* scratch = std::pmr::new_delete_resource(),
                                               std::span<std::uint8_t> rewritten_callers = {}) {
    constexpr std::size_t kMaximumCallerInstructions = 4096;
    constexpr std::size_t kMaximumRewriteRounds = 64;
    std::pmr::vector<std::optional<CheckedRegionInlinePlan>> plans{scratch};
    plans.reserve(functions.size());
    for (std::size_t index = 0; index < functions.size(); ++index) {
        if (cancelled && cancelled()) return 0;
        const auto shared = index < shared_locals.size()
            ? std::span<const std::uint8_t>(shared_locals[index])
            : std::span<const std::uint8_t>{};
        plans.push_back(checked_region_inline_plan(functions[index], shared, scratch));
    }
    if (stats) {
        *stats = {};
        stats->functions = functions.size();
        for (std::size_t index = 0; index < plans.size(); ++index) {
            if (plans[index]) { ++stats->planned_functions; continue; }
            const auto& function = functions[index];
            if (function.descriptor.asynchronous) { ++stats->plan_rejected_async; continue; }
            if (function.blocks.empty() || function.instructions.empty() ||
                function.blocks.size() > 16 || function.instructions.size() > 96 ||
                function.descriptor.value_count != function.value_type_roots.size()) {
                ++stats->plan_rejected_size; continue;
            }
            bool unsupported = false;
            for (const auto& block : function.blocks) {
                const auto end = static_cast<std::size_t>(block.first_instruction) + block.instruction_count;
                if (end > function.instructions.size()) { unsupported = true; break; }
                for (std::size_t instruction = block.first_instruction; instruction < end; ++instruction)
                    if (!checked_region_inline_opcode(function.instructions[instruction].opcode)) {
                        unsupported = true;
                        if (function.instructions[instruction].opcode < stats->unsupported_opcode_counts.size())
                            ++stats->unsupported_opcode_counts[function.instructions[instruction].opcode];
                        break;
                    }
                if (unsupported) break;
            }
            if (unsupported) { ++stats->plan_rejected_opcode; continue; }
            bool task_result = false;
            for (const auto& operation : function.instructions)
                if (operation.result_type == VJ_CPP_SCALAR_TASK) { task_result = true; break; }
            if (task_result) { ++stats->plan_rejected_task; continue; }
            std::size_t returns = 0;
            for (const auto& block : function.blocks)
                if (block.terminator.kind == VJ_CPP_TERMINATOR_RETURN) ++returns;
            if (returns > 1) ++stats->plan_rejected_multiple_return;
            else ++stats->plan_rejected_control;
        }
    }
    std::size_t changed = 0;
    const auto reaches = [&](auto&& self, std::size_t from, std::size_t wanted,
                             std::pmr::unordered_set<std::size_t>& visited) -> bool {
        if (from == wanted) return true;
        if (from >= functions.size() || !visited.insert(from).second) return false;
        for (const auto& instruction : functions[from].instructions) {
            if (instruction.opcode != VJ_CPP_OPCODE_CALL_DIRECT ||
                instruction.target_function >= functions.size()) continue;
            if (self(self, instruction.target_function, wanted, visited)) return true;
        }
        return false;
    };
    const auto reaches_async = [&](auto&& self, std::size_t from,
                                   std::pmr::unordered_set<std::size_t>& visited) -> bool {
        if (from >= functions.size() || !visited.insert(from).second) return false;
        for (const auto& instruction : functions[from].instructions) {
            if (instruction.opcode != VJ_CPP_OPCODE_CALL_DIRECT) continue;
            if (instruction.target_function >= functions.size() ||
                functions[instruction.target_function].descriptor.asynchronous) return true;
            if (self(self, instruction.target_function, visited)) return true;
        }
        return false;
    };
    for (std::size_t caller_index = 0; caller_index < functions.size(); ++caller_index) {
        auto& caller = functions[caller_index];
        for (std::size_t round = 0; round < kMaximumRewriteRounds; ++round) {
            if (cancelled && cancelled()) return changed;
            bool round_changed = false;
            for (std::size_t index = 0; index < caller.instructions.size(); ++index) {
                const auto& call = caller.instructions[index];
                if (stats && call.opcode == VJ_CPP_OPCODE_CALL_DIRECT) ++stats->direct_calls;
                if (call.opcode != VJ_CPP_OPCODE_CALL_DIRECT) continue;
                if (call.target_function >= plans.size() || call.target_function == caller_index) {
                    if (stats) ++stats->mapping_rejected;
                    continue;
                }
                if (!plans[call.target_function]) {
                    if (stats) ++stats->target_without_plan;
                    continue;
                }
                if (functions[call.target_function].descriptor.asynchronous) {
                    if (stats) ++stats->async_target;
                    continue;
                }
                std::pmr::unordered_set<std::size_t> visited{scratch};
                if (reaches(reaches, call.target_function, caller_index, visited)) {
                    if (stats) ++stats->cyclic_target;
                    continue;
                }
                visited.clear();
                if (reaches_async(reaches_async, call.target_function, visited)) {
                    if (stats) ++stats->async_descendant;
                    continue;
                }
            std::size_t block_index = SIZE_MAX;
            for (std::size_t candidate = 0; candidate < caller.blocks.size(); ++candidate) {
                const auto first = caller.blocks[candidate].first_instruction;
                const auto end = static_cast<std::size_t>(first) + caller.blocks[candidate].instruction_count;
                if (index >= first && index < end) { block_index = candidate; break; }
            }
                if (block_index == SIZE_MAX || call.left >= caller.descriptor.value_count) {
                    if (stats) ++stats->mapping_rejected;
                    continue;
                }
            const auto block_first = caller.blocks[block_index].first_instruction;
            bool authenticated = false;
            for (std::size_t prior = block_first; prior < index; ++prior) {
                const auto& identity = caller.instructions[prior];
                if (identity.opcode == VJ_CPP_OPCODE_FUNCTION_ID && identity.result == call.left &&
                    identity.target_function == call.target_function && identity.immediate == call.target_function) {
                    authenticated = true; break;
                }
            }
                if (!authenticated) {
                    if (stats) ++stats->unauthenticated;
                    continue;
                }
                if (caller.instructions.size() + functions[call.target_function].instructions.size() > kMaximumCallerInstructions) {
                    if (stats) ++stats->growth_rejected;
                    continue;
                }
                CheckedRegionInlineFailure failure = CheckedRegionInlineFailure::None;
                if (checked_region_inline_call(caller, index, functions[call.target_function],
                        *plans[call.target_function], &failure, scratch)) {
                    const auto shared = caller_index < shared_locals.size()
                        ? std::span<const std::uint8_t>(shared_locals[caller_index])
                        : std::span<const std::uint8_t>{};
                    // This function can itself be a later callee. Replace its
                    // plan transactionally after every successful rewrite so
                    // no later caller clones block or return indices from the
                    // pre-rewrite body.
                    plans[caller_index] = checked_region_inline_plan(caller, shared, scratch);
                    if (caller_index < rewritten_callers.size()) rewritten_callers[caller_index] = 1;
                    ++changed; if (stats) ++stats->rewrites; round_changed = true; break;
                }
                if (stats) {
                    ++stats->mapping_rejected;
                    ++stats->mapping_failure_counts[static_cast<std::size_t>(failure)];
                }
            }
            if (!round_changed) break;
        }
    }
    return changed;
}

} // namespace vj::engine::cpp
#endif
