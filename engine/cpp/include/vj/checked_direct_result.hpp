#pragma once

#include "vj/checked_function_tables.hpp"
#include <span>

namespace vj::engine::cpp {

struct DirectResult {
    unsigned call;
    unsigned resume_block;
    unsigned resume_instruction;
    unsigned destination;
    unsigned completion_type;
    bool operator==(const DirectResult&) const = default;
};

inline auto prove_checked_direct_results(unsigned value_count,
    std::span<const VjCppScalarCfgInstruction> instructions,
    std::span<const VjCppScalarCfgCallArgument> arguments,
    std::span<const VjCppScalarCfgPhiInput> phi_inputs,
    std::span<const VjCppScalarCfgBlock> blocks,
    const std::shared_ptr<ComponentCandidateMemory>& memory = {}) {
    CheckedFunctionTables::CandidateVector<DirectResult> eligible{
        ComponentCandidateAllocator<DirectResult>{memory}};
    if (std::none_of(blocks.begin(), blocks.end(), [&](const auto& block) {
        if (!block.instruction_count || block.terminator.kind != VJ_CPP_TERMINATOR_SUSPEND)
            return false;
        const auto& op = instructions[block.first_instruction + block.instruction_count - 1];
        return (op.opcode == VJ_CPP_OPCODE_CALL_DIRECT || op.opcode == VJ_CPP_OPCODE_CALL_INDIRECT) &&
            op.result == block.terminator.value;
    })) return eligible;
    CheckedFunctionTables::CandidateVector<std::uint8_t> uses(value_count, 0,
        ComponentCandidateAllocator<std::uint8_t>{memory});
    const auto use = [&](unsigned value) {
        if (value < uses.size() && uses[value] < 2) ++uses[value];
    };
    for (const auto& op : instructions) {
        switch (op.opcode) {
        case VJ_CPP_OPCODE_ADD_INT: case VJ_CPP_OPCODE_SUBTRACT_INT:
        case VJ_CPP_OPCODE_MULTIPLY_INT: case VJ_CPP_OPCODE_LESS_THAN_INT:
        case VJ_CPP_OPCODE_EQUAL_INT: case VJ_CPP_OPCODE_EQUAL_BOOL:
        case VJ_CPP_OPCODE_ADD_FLOAT: case VJ_CPP_OPCODE_SUBTRACT_FLOAT:
        case VJ_CPP_OPCODE_MULTIPLY_FLOAT: case VJ_CPP_OPCODE_DIVIDE_FLOAT:
        case VJ_CPP_OPCODE_LESS_THAN_FLOAT: case VJ_CPP_OPCODE_EQUAL_FLOAT:
            use(op.right);
            [[fallthrough]];
        case VJ_CPP_OPCODE_NEGATE_INT: case VJ_CPP_OPCODE_NEGATE_FLOAT:
        case VJ_CPP_OPCODE_NOT_BOOL: case VJ_CPP_OPCODE_INT_TO_FLOAT:
        case VJ_CPP_OPCODE_STORE_GLOBAL: case VJ_CPP_OPCODE_STORE_LOCAL:
        case VJ_CPP_OPCODE_TASK_CLOSE: case VJ_CPP_OPCODE_TASK_IS_READY:
        case VJ_CPP_OPCODE_EVENT_LOOP_NEXT_TICK:
        case VJ_CPP_OPCODE_EVENT_LOOP_NEXT_TICK_AWAIT:
        case VJ_CPP_OPCODE_EVENT_LOOP_EXTERNAL_CALLBACK:
            use(op.left);
            break;
        case VJ_CPP_OPCODE_CALL_DIRECT: case VJ_CPP_OPCODE_CALL_INDIRECT:
            use(op.left);
            [[fallthrough]];
        case VJ_CPP_OPCODE_CALL_HOST: case VJ_CPP_OPCODE_RECORD_PRIMITIVE:
        case VJ_CPP_OPCODE_ARRAY_PRIMITIVE:
            for (const auto& argument : arguments.subspan(op.first_call_argument, op.call_argument_count))
                use(argument.value);
            break;
        case VJ_CPP_OPCODE_LOAD_LOCAL: case VJ_CPP_OPCODE_LOAD_GLOBAL:
        case VJ_CPP_OPCODE_BOOL_CONSTANT: case VJ_CPP_OPCODE_INT_CONSTANT:
        case VJ_CPP_OPCODE_FLOAT_CONSTANT: case VJ_CPP_OPCODE_STRING_CONSTANT:
        case VJ_CPP_OPCODE_FUNCTION_ID: case VJ_CPP_OPCODE_HOST_FUNCTION_ID:
        case VJ_CPP_OPCODE_RESUME_VALUE: case VJ_CPP_OPCODE_PHI:
        case VJ_CPP_OPCODE_MAKE_CLOSURE: case VJ_CPP_OPCODE_REGISTER_CLEANUP:
        case VJ_CPP_OPCODE_REGISTER_SCOPE_CLEANUP:
            break;
        default:
            return eligible;
        }
    }
    for (const auto& input : phi_inputs) use(input.value);
    for (const auto& block : blocks)
        if (block.terminator.kind != VJ_CPP_TERMINATOR_BRANCH)
            use(block.terminator.value);
    CheckedFunctionTables::CandidateVector<const VjCppScalarCfgBlock*> by_id(
        blocks.size(), nullptr, ComponentCandidateAllocator<const VjCppScalarCfgBlock*>{memory});
    for (const auto& block : blocks) {
        if (block.id >= by_id.size() || by_id[block.id]) return eligible;
        by_id[block.id] = &block;
    }
    for (const auto& block : blocks) {
        const auto& term = block.terminator;
        if (term.kind != VJ_CPP_TERMINATOR_SUSPEND || !block.instruction_count ||
            term.value >= uses.size() || uses[term.value] != 1) continue;
        const auto instruction = block.first_instruction + block.instruction_count - 1;
        const auto& call = instructions[instruction];
        if ((call.opcode != VJ_CPP_OPCODE_CALL_DIRECT && call.opcode != VJ_CPP_OPCODE_CALL_INDIRECT) ||
            call.result != term.value ||
            call.result_type != VJ_CPP_SCALAR_TASK || !term.result_type_index) continue;
        if (term.first_block >= by_id.size()) continue;
        const auto* next = by_id[term.first_block];
        if (!next || !next->instruction_count) continue;
        const auto resume_instruction = next->first_instruction;
        const auto& resume = instructions[resume_instruction];
        if (resume.opcode != VJ_CPP_OPCODE_RESUME_VALUE || resume.result_type != term.result_type ||
            (resume.result_type == VJ_CPP_SCALAR_VOID ? resume.result != UINT32_MAX :
                resume.result >= value_count)) continue;
        eligible.push_back({instruction, term.first_block, resume_instruction,
            resume.result, term.result_type_index});
    }
    std::sort(eligible.begin(), eligible.end(), [](const auto& left, const auto& right) {
        return left.call < right.call;
    });
    return eligible;
}

} // namespace vj::engine::cpp
