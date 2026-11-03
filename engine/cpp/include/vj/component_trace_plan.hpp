#pragma once

#include "vj/checked_component_program.hpp"
#include "vj/component_string_contract.hpp"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace vj::engine::cpp {

// A trace plan is an immutable, proof-bounded hot-path fact. It covers one
// contiguous region inside one basic block. Managed calls, allocation,
// reference results, and control-flow changes remain on the ordinary checked
// loop; a nonallocating scalar host kernel may reuse the checked helper
// boundary when its operands and result are reference-free.
class ComponentTracePlan final {
public:
    struct Region final {
        std::uint32_t block_id;
        std::size_t block_index;
        std::uint32_t first_instruction;
        std::uint32_t instruction_count;
    };
private:
    std::shared_ptr<const CheckedComponentProgram> program_;
    std::shared_ptr<const CheckedComponentProgram::FunctionPlan> function_plan_;
    std::uint32_t function_;
    std::uint32_t block_id_;
    std::size_t block_index_;
    std::uint32_t first_instruction_;
    std::uint32_t instruction_count_;
    bool specialized_operations_;
    std::vector<Region> regions_;

    ComponentTracePlan(std::shared_ptr<const CheckedComponentProgram> program,
        std::shared_ptr<const CheckedComponentProgram::FunctionPlan> function_plan, std::uint32_t function, std::uint32_t block_id,
        std::size_t block_index, std::uint32_t first_instruction,
        std::uint32_t instruction_count, bool specialized_operations, std::vector<Region> regions)
        : program_(std::move(program)), function_plan_(std::move(function_plan)), function_(function), block_id_(block_id), block_index_(block_index),
          first_instruction_(first_instruction), instruction_count_(instruction_count),
          specialized_operations_(specialized_operations), regions_(std::move(regions)) {}

public:
    enum class BuildStatus : std::uint8_t { Unavailable, AsyncBody, NoBlocks, NoRegion, Ready };
    static constexpr const char* rejection_phase(BuildStatus status) noexcept {
        switch(status) {
        case BuildStatus::AsyncBody:return "cpp.component-tier.trace-rejected.async-body";
        case BuildStatus::NoBlocks:return "cpp.component-tier.trace-rejected.no-blocks";
        case BuildStatus::NoRegion:return "cpp.component-tier.trace-rejected.no-region";
        default:return "cpp.component-tier.trace-rejected.unavailable";
        }
    }
    static std::shared_ptr<const ComponentTracePlan> build(
        std::shared_ptr<const CheckedComponentProgram> program, std::uint32_t function,
        std::string& error, BuildStatus* status = nullptr) {
        if(status)*status=BuildStatus::Unavailable;
        error.clear();
        if (!program) { error="trace requires its checked owner"; return {}; }
        const auto function_plan_owner=program->function_plan(function,error);
        if (!function_plan_owner) return {};
        if (function >= program->functions().size()) { error = "trace function is outside the checked program"; return {}; }
        const auto body_owner = function_plan_owner->body_owner;
        if(!body_owner){error="trace function has no executable body";return {};}
        const auto& body = *body_owner;
        if (body.blocks.empty()) {
            if(status)*status=BuildStatus::NoBlocks;
            error = "trace requires a body with basic blocks"; return {};
        }
        // Async bodies are eligible for a trace region when the selected
        // region is scalar and nonallocating.  Suspension, cancellation,
        // host effects, and continuation state remain ordinary checked-loop
        // boundaries; the emitter already hands off at those operations.
        // Rejecting the whole async body would turn a safe local region into
        // an avoidable tier gap.
        // A trace executor may batch only operation plans whose admission
        // contract is complete and non-allocating, plus scalar opcodes whose
        // checked read/write semantics are fully local. Calls, host effects,
        // and reference-producing operations stay on the ordinary checked
        // loop because they can change scheduler, root, or continuation
        // state. Pick the longest safe region instead
        // of rejecting an entire mixed function because one neighboring
        // operation needs a managed boundary.
        if (!function_plan_owner->frame || !program->shapes()) {
            error = "trace function has no authenticated operation owner";
            return {};
        }
        const auto& function_plan = *function_plan_owner;
        if (function_plan.operations.size() != body.instructions.size()) {
            error = "trace operation table does not cover the checked body"; return {};
        }
        // The admitted frame has already converted canonical one-based type
        // words to zero-based shapes and retained holes as invalid ranges.
        const auto& value_ranges = function_plan.frame->ranges().values;
        const auto scalar_value = [&](std::uint32_t value) {
            if (value >= body.descriptor.value_count || value >= value_ranges.size()) return false;
            const auto shape = value_ranges[value].shape;
            return shape < program->shapes()->layouts().size() &&
                !program->shapes()->layouts()[shape].contains_references;
        };
        const auto string_value = [&](std::uint32_t value) {
            if (value >= body.descriptor.value_count || value >= value_ranges.size()) return false;
            const auto shape = value_ranges[value].shape;
            if (shape >= program->shapes()->layouts().size()) return false;
            const auto& layout = program->shapes()->layouts()[shape];
            // Language strings are rooted reference values, unlike native
            // resource handles. They are safe trace operands only when the
            // immutable checked graph proves the exact IR string shape.
            const auto& nodes = program->shapes()->graph().nodes();
            return shape < nodes.size() && nodes[shape].kind == IR_TYPE_STRING &&
                layout.kind == ValueLayoutKind::Reference && layout.contains_references &&
                layout.words == 1;
        };
        const auto safe = [&](std::size_t instruction) {
            const auto opcode = body.instructions[instruction].opcode;
            const auto& operation = function_plan.operations[instruction];
            // Variant and optional payload operations require an active
            // discriminator proof that the trace frame does not carry. They
            // are boundaries for this instruction only; neighboring scalar
            // regions remain eligible and return through the checked cursor.
            const auto kind = operation.kind();
            if (kind >= ComponentOperationPlan::Kind::VariantBuild &&
                kind <= ComponentOperationPlan::Kind::OptionalUnwrap)
                return false;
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
                case VJ_CPP_OPCODE_NEGATE_INT:
                case VJ_CPP_OPCODE_NOT_BOOL:
                case VJ_CPP_OPCODE_ADD_FLOAT:
                case VJ_CPP_OPCODE_SUBTRACT_FLOAT:
                case VJ_CPP_OPCODE_MULTIPLY_FLOAT:
                case VJ_CPP_OPCODE_DIVIDE_FLOAT:
                case VJ_CPP_OPCODE_LESS_THAN_FLOAT:
                case VJ_CPP_OPCODE_EQUAL_FLOAT:
                case VJ_CPP_OPCODE_NEGATE_FLOAT:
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
            // A scalar, nonallocating host kernel can use the same checked
            // helper boundary inside a trace. Its operands and result remain
            // in the admitted frame, so a rejected, suspended, or effectful
            // callback still returns through the native deoptimization exit.
            if (opcode == VJ_CPP_OPCODE_CALL_HOST && operation.nonallocating()) {
                const auto& source = body.instructions[instruction];
                if (source.result == UINT32_MAX || !scalar_value(source.result)) return false;
                for (const auto& operand : operation.operands())
                    if (!scalar_value(operand.value)) return false;
                return true;
            }
            // Pure string builtins are represented as CALL_HOST in the
            // checked body, but their operation plan is an authenticated
            // nonallocating string contract executed by the same native
            // helper used by baseline code.  Admit them into a trace only
            // when the contract proves no allocation or host effect; string
            // operands remain rooted references owned by the checked frame.
            if (opcode == VJ_CPP_OPCODE_CALL_HOST &&
                operation.kind() == ComponentOperationPlan::Kind::String &&
                operation.nonallocating() &&
                ComponentStringContract::trace_safe_nonallocating(operation.string_identity())) {
                const auto& source = body.instructions[instruction];
                if (!scalar_value(source.result)) return false;
                bool has_string_operand = false;
                for (const auto& operand : operation.operands()) {
                    if (string_value(operand.value)) {
                        has_string_operand = true;
                    } else if (!scalar_value(operand.value)) {
                        return false;
                    }
                }
                return has_string_operand;
            }
            return opcode != VJ_CPP_OPCODE_CALL_DIRECT &&
                opcode != VJ_CPP_OPCODE_CALL_HOST &&
                opcode != VJ_CPP_OPCODE_CALL_INDIRECT &&
                operation.nonallocating() &&
                operation.kind() != ComponentOperationPlan::Kind::Boundary &&
                result_shape < program->shapes()->layouts().size() &&
                !program->shapes()->layouts()[result_shape].contains_references;
        };
        std::size_t best_length = 0;
        std::uint32_t best_block_id = 0;
        std::size_t best_block_index = 0;
        std::uint32_t best_first_instruction = 0;
        std::vector<Region> regions;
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
                    if (run_length >= 1) regions.push_back({block.id, block_index,
                        static_cast<std::uint32_t>(run_start), static_cast<std::uint32_t>(run_length)});
                    run_length = 0;
                }
            }
            if (run_length >= 1) regions.push_back({block.id, block_index,
                static_cast<std::uint32_t>(run_start), static_cast<std::uint32_t>(run_length)});
        }
        if (best_length < 1) {
            if(status)*status=BuildStatus::NoRegion;
            error = "trace requires a nonallocating region";
            return {};
        }
        auto plan=std::shared_ptr<const ComponentTracePlan>(new ComponentTracePlan(
            program, function_plan_owner, function, best_block_id, best_block_index, best_first_instruction,
            static_cast<std::uint32_t>(best_length), true, std::move(regions)));
        if(status)*status=BuildStatus::Ready;
        return plan;
    }

    const auto& program() const noexcept { return program_; }
    const auto& function_plan() const noexcept { return function_plan_; }
    std::uint32_t function() const noexcept { return function_; }
    std::uint32_t block_id() const noexcept { return block_id_; }
    std::size_t block_index() const noexcept { return block_index_; }
    std::uint32_t first_instruction() const noexcept { return first_instruction_; }
    std::uint32_t instruction_count() const noexcept { return instruction_count_; }
    bool specialized_operations() const noexcept { return specialized_operations_; }
    const std::vector<Region>& regions() const noexcept { return regions_; }
    std::uint64_t total_instruction_count() const noexcept {
        std::uint64_t total = 0;
        for (const auto& region : regions_) total += region.instruction_count;
        return total;
    }
};

} // namespace vj::engine::cpp
