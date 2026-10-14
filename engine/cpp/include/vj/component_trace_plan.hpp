#pragma once

#include "vj/checked_component_program.hpp"
#include <cstdint>
#include <memory>
#include <string>

namespace vj::engine::cpp {

// A trace plan is an immutable, proof-bounded hot-path fact. It covers one
// contiguous region inside one basic block; calls, allocation, reference
// results, and control-flow changes remain on the ordinary checked loop.
class ComponentTracePlan final {
    std::uint32_t function_;
    std::uint32_t block_id_;
    std::size_t block_index_;
    std::uint32_t first_instruction_;
    std::uint32_t instruction_count_;
    bool specialized_operations_;

    ComponentTracePlan(std::uint32_t function, std::uint32_t block_id,
        std::size_t block_index, std::uint32_t first_instruction,
        std::uint32_t instruction_count, bool specialized_operations)
        : function_(function), block_id_(block_id), block_index_(block_index),
          first_instruction_(first_instruction), instruction_count_(instruction_count),
          specialized_operations_(specialized_operations) {}

public:
    static std::shared_ptr<const ComponentTracePlan> build(
        const CheckedComponentProgram& program, std::uint32_t function,
        std::string& error) {
        error.clear();
        if (function >= program.functions().size()) { error = "trace function is outside the checked program"; return {}; }
        const auto body_owner = program.executable_body(function);
        if(!body_owner){error="trace function has no executable body";return {};}
        const auto& body = *body_owner;
        if (body.descriptor.asynchronous || body.blocks.empty()) {
            error = "trace requires a synchronous body with basic blocks"; return {};
        }
        // A trace executor may batch only operation plans whose admission
        // contract is complete and non-allocating, plus scalar opcodes whose
        // checked read/write semantics are fully local. Calls, host effects,
        // and reference-producing operations stay on the ordinary checked
        // loop because they can change scheduler, root, or continuation
        // state. Pick the longest safe region instead
        // of rejecting an entire mixed function because one neighboring
        // operation needs a managed boundary.
        const auto& descriptor = program.functions()[function];
        if (!descriptor.executable || !program.shapes()) {
            error = "trace function has no authenticated operation owner";
            return {};
        }
        const auto& function_plan = *descriptor.executable;
        if (function_plan.operations.size() != body.instructions.size()) {
            error = "trace operation table does not cover the checked body"; return {};
        }
        const auto scalar_value = [&](std::uint32_t value) {
            if (value == UINT32_MAX || value >= body.value_type_roots.size()) return false;
            const auto shape = body.value_type_roots[value];
            return shape < program.shapes()->layouts().size() &&
                !program.shapes()->layouts()[shape].contains_references;
        };
        const auto safe = [&](std::size_t instruction) {
            const auto opcode = body.instructions[instruction].opcode;
            const auto& operation = function_plan.operations[instruction];
            const auto result_shape = operation.result_shape();
            const auto scalar_opcode = [&] {
                switch (opcode) {
                case VJ_CPP_OPCODE_BOOL_CONSTANT:
                case VJ_CPP_OPCODE_INT_CONSTANT:
                case VJ_CPP_OPCODE_FLOAT_CONSTANT:
                case VJ_CPP_OPCODE_ADD_INT:
                case VJ_CPP_OPCODE_SUBTRACT_INT:
                case VJ_CPP_OPCODE_MULTIPLY_INT:
                case VJ_CPP_OPCODE_LESS_THAN_INT:
                case VJ_CPP_OPCODE_EQUAL_INT:
                case VJ_CPP_OPCODE_EQUAL_BOOL:
                case VJ_CPP_OPCODE_ADD_FLOAT:
                case VJ_CPP_OPCODE_SUBTRACT_FLOAT:
                case VJ_CPP_OPCODE_MULTIPLY_FLOAT:
                case VJ_CPP_OPCODE_DIVIDE_FLOAT:
                case VJ_CPP_OPCODE_LESS_THAN_FLOAT:
                case VJ_CPP_OPCODE_EQUAL_FLOAT:
                case VJ_CPP_OPCODE_NEGATE_INT:
                case VJ_CPP_OPCODE_NEGATE_FLOAT:
                case VJ_CPP_OPCODE_NOT_BOOL:
                case VJ_CPP_OPCODE_INT_TO_FLOAT:
                    return true;
                default:
                    return false;
                }
            }();
            if (scalar_opcode) {
                const auto& source = body.instructions[instruction];
                if (!scalar_value(source.result)) return false;
                if (opcode != VJ_CPP_OPCODE_BOOL_CONSTANT &&
                    opcode != VJ_CPP_OPCODE_INT_CONSTANT &&
                    opcode != VJ_CPP_OPCODE_FLOAT_CONSTANT &&
                    (!scalar_value(source.left) ||
                     ((opcode != VJ_CPP_OPCODE_NEGATE_INT &&
                       opcode != VJ_CPP_OPCODE_NEGATE_FLOAT &&
                       opcode != VJ_CPP_OPCODE_NOT_BOOL) &&
                      !scalar_value(source.right))))
                    return false;
                return true;
            }
            if (opcode == VJ_CPP_OPCODE_LOAD_LOCAL || opcode == VJ_CPP_OPCODE_STORE_LOCAL) {
                const auto& source = body.instructions[instruction];
                return source.local_slot < function_plan.shared_locals.size() &&
                    !function_plan.shared_locals[source.local_slot] &&
                    scalar_value(opcode == VJ_CPP_OPCODE_LOAD_LOCAL ? source.result : source.left);
            }
            return opcode != VJ_CPP_OPCODE_CALL_DIRECT &&
                opcode != VJ_CPP_OPCODE_CALL_HOST &&
                opcode != VJ_CPP_OPCODE_CALL_INDIRECT &&
                operation.nonallocating() &&
                operation.kind() != ComponentOperationPlan::Kind::Boundary &&
                result_shape < program.shapes()->layouts().size() &&
                !program.shapes()->layouts()[result_shape].contains_references;
        };
        std::size_t best_length = 0;
        std::uint32_t best_block_id = 0;
        std::size_t best_block_index = 0;
        std::uint32_t best_first_instruction = 0;
        for (std::size_t block_index = 0; block_index < body.blocks.size(); ++block_index) {
            const auto& block = body.blocks[block_index];
            std::size_t run_start = 0;
            std::size_t run_length = 0;
            for (std::size_t offset = 0; offset < block.instruction_count; ++offset) {
                const auto instruction = static_cast<std::size_t>(block.first_instruction) + offset;
                if (safe(instruction)) {
                    if (run_length == 0) run_start = instruction;
                    ++run_length;
                    if (run_length > best_length) {
                        best_length = run_length;
                        best_block_id = block.id;
                        best_block_index = block_index;
                        best_first_instruction = static_cast<std::uint32_t>(run_start);
                    }
                } else {
                    run_length = 0;
                }
            }
        }
        // A parameter-only body has no executable operations but is still a
        // valid proof-bounded trace owner. Keep this degenerate plan for the
        // tier contract; the runtime simply falls through to its terminator.
        if (body.instructions.empty() && best_length == 0 && body.blocks.size() == 1) {
            const auto& block = body.blocks.front();
            return std::shared_ptr<const ComponentTracePlan>(new ComponentTracePlan(
                function, block.id, 0, block.first_instruction, 0, true));
        }
        if (best_length < 2) {
            error = "trace requires a contiguous nonallocating region";
            return {};
        }
        return std::shared_ptr<const ComponentTracePlan>(new ComponentTracePlan(
            function, best_block_id, best_block_index, best_first_instruction,
            static_cast<std::uint32_t>(best_length), true));
    }

    std::uint32_t function() const noexcept { return function_; }
    std::uint32_t block_id() const noexcept { return block_id_; }
    std::size_t block_index() const noexcept { return block_index_; }
    std::uint32_t first_instruction() const noexcept { return first_instruction_; }
    std::uint32_t instruction_count() const noexcept { return instruction_count_; }
    bool specialized_operations() const noexcept { return specialized_operations_; }
};

} // namespace vj::engine::cpp
