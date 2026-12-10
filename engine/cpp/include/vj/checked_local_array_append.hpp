#pragma once

#include "vj/array_runtime.hpp"
#include "vj/checked_function_tables.hpp"
#include "vj/checked_cfg_topology.hpp"

#include <span>

namespace vj::engine::cpp {

struct CheckedLocalArrayAppend {
    std::uint32_t instruction;
    std::uint32_t local;
};

// Derive from already admitted, canonical function tables and shared-local
// facts. The transport format carries no ownership assertion.
[[nodiscard]] inline auto prove_checked_local_array_appends(
    const CheckedFunctionTables& body, std::span<const std::uint8_t> shared_locals,
    std::span<const VjCppScalarCfgCapture> captures) {
    const auto memory = body.instructions.get_allocator().memory();
    CheckedFunctionTables::CandidateVector<CheckedLocalArrayAppend> result{
        ComponentCandidateAllocator<CheckedLocalArrayAppend>{memory}};
    if (shared_locals.size() != body.descriptor.local_count ||
        std::none_of(body.instructions.begin(), body.instructions.end(), [](const auto& op) {
            return op.opcode == VJ_CPP_OPCODE_ARRAY_PRIMITIVE &&
                op.immediate == static_cast<std::int64_t>(ArrayOperation::Append);
        })) return result;
    const auto entry = body.descriptor.entry_block;
    for (const auto& block : body.blocks) {
        const auto& term = block.terminator;
        if (((term.kind == VJ_CPP_TERMINATOR_BRANCH ||
              term.kind == VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH ||
              term.kind == VJ_CPP_TERMINATOR_SUSPEND) && term.first_block == entry) ||
            (term.kind == VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH && term.second_block == entry))
            return result;
    }

    struct Local { bool eligible = true; bool initialized = false; };
    struct Use { std::uint32_t instruction = UINT32_MAX; bool multiple = false; };
    struct Site { std::uint32_t local, block, instruction; };
    CheckedFunctionTables::CandidateVector<Site> writes{ComponentCandidateAllocator<Site>{memory}},
        escapes{ComponentCandidateAllocator<Site>{memory}};
    CheckedFunctionTables::CandidateVector<Local> locals(body.descriptor.local_count, Local{},
        ComponentCandidateAllocator<Local>{memory});
    CheckedFunctionTables::CandidateVector<Use> uses(body.descriptor.value_count, Use{},
        ComponentCandidateAllocator<Use>{memory});
    for (std::size_t slot = 0; slot < locals.size(); ++slot)
        locals[slot].eligible = !shared_locals[slot];
    for (const auto& parameter : body.parameters)
        locals[parameter.local_slot].eligible = false;

    const auto use = [&](std::uint32_t value, std::uint32_t instruction) {
        if (value >= uses.size()) return;
        auto& fact = uses[value];
        if (instruction == UINT32_MAX || fact.instruction != UINT32_MAX) fact.multiple = true;
        else fact.instruction = instruction;
    };
    for (std::uint32_t index = 0; index < body.instructions.size(); ++index) {
        const auto& op = body.instructions[index];
        switch (op.opcode) {
        case VJ_CPP_OPCODE_ADD_INT: case VJ_CPP_OPCODE_SUBTRACT_INT:
        case VJ_CPP_OPCODE_MULTIPLY_INT: case VJ_CPP_OPCODE_LESS_THAN_INT:
        case VJ_CPP_OPCODE_EQUAL_INT: case VJ_CPP_OPCODE_EQUAL_BOOL:
        case VJ_CPP_OPCODE_ADD_FLOAT: case VJ_CPP_OPCODE_SUBTRACT_FLOAT:
        case VJ_CPP_OPCODE_MULTIPLY_FLOAT: case VJ_CPP_OPCODE_DIVIDE_FLOAT:
        case VJ_CPP_OPCODE_LESS_THAN_FLOAT: case VJ_CPP_OPCODE_EQUAL_FLOAT:
            use(op.right, index);
            [[fallthrough]];
        case VJ_CPP_OPCODE_NEGATE_INT: case VJ_CPP_OPCODE_NEGATE_FLOAT:
        case VJ_CPP_OPCODE_NOT_BOOL: case VJ_CPP_OPCODE_INT_TO_FLOAT:
        case VJ_CPP_OPCODE_STORE_GLOBAL: case VJ_CPP_OPCODE_TASK_CLOSE:
        case VJ_CPP_OPCODE_TASK_IS_READY:
        case VJ_CPP_OPCODE_EVENT_LOOP_NEXT_TICK:
        case VJ_CPP_OPCODE_EVENT_LOOP_NEXT_TICK_AWAIT:
        case VJ_CPP_OPCODE_EVENT_LOOP_EXTERNAL_CALLBACK:
        case VJ_CPP_OPCODE_STORE_LOCAL:
            use(op.left, index);
            break;
        case VJ_CPP_OPCODE_CALL_DIRECT: case VJ_CPP_OPCODE_CALL_INDIRECT:
            use(op.left, index);
            [[fallthrough]];
        case VJ_CPP_OPCODE_CALL_HOST: case VJ_CPP_OPCODE_RECORD_PRIMITIVE:
        case VJ_CPP_OPCODE_ARRAY_PRIMITIVE:
            for (std::uint32_t argument = 0; argument < op.call_argument_count; ++argument)
                use(body.call_arguments[op.first_call_argument + argument].value, index);
            break;
        case VJ_CPP_OPCODE_MAKE_CLOSURE:
            for (std::uint32_t offset = 0; offset < op.reserved2; ++offset)
                locals[captures[op.reserved + offset].source_local_slot].eligible = false;
            break;
        case VJ_CPP_OPCODE_LOAD_LOCAL: case VJ_CPP_OPCODE_LOAD_GLOBAL:
        case VJ_CPP_OPCODE_BOOL_CONSTANT: case VJ_CPP_OPCODE_INT_CONSTANT:
        case VJ_CPP_OPCODE_FLOAT_CONSTANT: case VJ_CPP_OPCODE_STRING_CONSTANT:
        case VJ_CPP_OPCODE_FUNCTION_ID: case VJ_CPP_OPCODE_HOST_FUNCTION_ID:
        case VJ_CPP_OPCODE_RESUME_VALUE: case VJ_CPP_OPCODE_PHI:
            break;
        default:
            return result;
        }
    }
    for (const auto& input : body.phi_inputs) use(input.value, UINT32_MAX);
    for (const auto& block : body.blocks)
        if (block.terminator.kind != VJ_CPP_TERMINATOR_BRANCH)
            use(block.terminator.value, UINT32_MAX);

    const auto single_use = [&](std::uint32_t value, std::uint32_t index) {
        return value < uses.size() && !uses[value].multiple && uses[value].instruction == index;
    };
    const auto array_operation = [](const auto& op, ArrayOperation operation) {
        return op.opcode == VJ_CPP_OPCODE_ARRAY_PRIMITIVE &&
            op.immediate == static_cast<std::int64_t>(operation);
    };
    for (const auto& block : body.blocks) {
        const auto end = block.first_instruction + block.instruction_count;
        for (auto index = block.first_instruction; index < end; ++index) {
            const auto& op = body.instructions[index];
            if (op.opcode == VJ_CPP_OPCODE_LOAD_LOCAL) {
                auto& local = locals[op.local_slot];
                if (!local.eligible || op.result >= uses.size()) continue;
                const auto fact = uses[op.result];
                if (fact.multiple || fact.instruction <= index || fact.instruction >= end) {
                    escapes.push_back({op.local_slot, block.id, index});
                    continue;
                }
                const auto& consumer = body.instructions[fact.instruction];
                const bool receiver = consumer.call_argument_count &&
                    body.call_arguments[consumer.first_call_argument].value == op.result;
                const bool direct_use = receiver && fact.instruction == index + 1 &&
                    (array_operation(consumer, ArrayOperation::Length) ||
                     array_operation(consumer, ArrayOperation::Read) ||
                     array_operation(consumer, ArrayOperation::BorrowRead) ||
                     (array_operation(consumer, ArrayOperation::Append) &&
                      fact.instruction + 1 < end &&
                      body.instructions[fact.instruction + 1].opcode == VJ_CPP_OPCODE_STORE_LOCAL &&
                      body.instructions[fact.instruction + 1].local_slot == op.local_slot &&
                      body.instructions[fact.instruction + 1].left == consumer.result));
                if (!direct_use) escapes.push_back({op.local_slot, block.id, index});
            } else if (op.opcode == VJ_CPP_OPCODE_STORE_LOCAL) {
                auto& local = locals[op.local_slot];
                if (!local.eligible) continue;
                writes.push_back({op.local_slot, block.id, index});
                if (index == block.first_instruction) { local.eligible = false; continue; }
                const auto& producer = body.instructions[index - 1];
                if (producer.result != op.left || !single_use(op.left, index)) {
                    local.eligible = false;
                } else if (array_operation(producer, ArrayOperation::Construct) &&
                    producer.call_argument_count == 0 && block.id == body.descriptor.entry_block &&
                    !local.initialized) {
                    local.initialized = true;
                } else if (array_operation(producer, ArrayOperation::Append) &&
                    index - block.first_instruction >= 2) {
                    const auto& load = body.instructions[index - 2];
                    if (load.opcode != VJ_CPP_OPCODE_LOAD_LOCAL || load.local_slot != op.local_slot ||
                        producer.call_argument_count != 2 ||
                        body.call_arguments[producer.first_call_argument].value != load.result ||
                        !single_use(load.result, index - 1))
                        local.eligible = false;
                    else result.push_back({index - 1, op.local_slot});
                } else {
                    local.eligible = false;
                }
            }
        }
    }
    // An arbitrary load may publish the current array to another owner.
    // It is only safe after the last possible mutation of this local.
    if (!escapes.empty() && !result.empty()) {
        std::string error;
        auto topology = CheckedCfgTopology::build(std::span<const VjCppScalarCfgBlock>{body.blocks},
            body.descriptor.entry_block, error, memory);
        if (!topology) { result.clear(); return result; }
        const auto by_local = [](const Site& a, const Site& b) { return a.local < b.local; };
        std::sort(writes.begin(), writes.end(), by_local);
        std::sort(escapes.begin(), escapes.end(), by_local);
        using Indices = CheckedFunctionTables::CandidateVector<std::uint32_t>;
        Indices last_write(topology->size(), CheckedCfgTopology::absent,
            ComponentCandidateAllocator<std::uint32_t>{memory});
        Indices reaches_write(topology->size(), CheckedCfgTopology::absent,
            ComponentCandidateAllocator<std::uint32_t>{memory});
        Indices work{ComponentCandidateAllocator<std::uint32_t>{memory}};
        for (auto first = escapes.begin(); first != escapes.end();) {
            const auto local = first->local;
            const auto last = std::upper_bound(first, escapes.end(), *first, by_local);
            if (locals[local].eligible && locals[local].initialized) {
                const auto [begin, end] = std::equal_range(writes.begin(), writes.end(), *first, by_local);
                work.clear();
                for (auto write = begin; write != end; ++write) {
                    auto& previous = last_write[write->block];
                    previous = previous == CheckedCfgTopology::absent
                        ? write->instruction : std::max(write->instruction, previous);
                    if (reaches_write[write->block] != local) {
                        reaches_write[write->block] = local;
                        work.push_back(write->block);
                    }
                }
                for (std::size_t next = 0; next < work.size(); ++next)
                    for (auto predecessor : topology->predecessors(work[next]))
                        if (reaches_write[predecessor] != local) {
                            reaches_write[predecessor] = local;
                            work.push_back(predecessor);
                        }
                for (auto escape = first; escape != last; ++escape) {
                    const auto written = last_write[escape->block];
                    if ((written != CheckedCfgTopology::absent && written > escape->instruction) ||
                        std::any_of(topology->successors(escape->block).begin(),
                            topology->successors(escape->block).end(), [&](auto successor) {
                                return successor != CheckedCfgTopology::absent &&
                                    reaches_write[successor] == local;
                            })) {
                        locals[local].eligible = false;
                        break;
                    }
                }
                for (auto write = begin; write != end; ++write)
                    last_write[write->block] = CheckedCfgTopology::absent;
            }
            first = last;
        }
    }
    std::erase_if(result, [&](const auto& site) {
        const auto& local = locals[site.local];
        return !local.eligible || !local.initialized;
    });
    return result;
}

} // namespace vj::engine::cpp
