#ifndef VJ_CHECKED_FUNCTION_TABLES_HPP
#define VJ_CHECKED_FUNCTION_TABLES_HPP

#include "vj/component_scalar_cfg_abi.h"
#include "vj/component_candidate_allocator.hpp"
#include <algorithm>
#include <cstdint>
#include <vector>

namespace vj::engine::cpp {

// Compiler-owned numeric execution tables. Source objects and identity maps
// belong to the producer, never this owner. Producers validate ABI limits
// and semantic invariants before submitting the view to a backend.
struct CheckedFunctionTables {
    template<class T> using CandidateVector = std::vector<T, ComponentCandidateAllocator<T>>;
    VjCppScalarCfgFunctionView descriptor{};
    CandidateVector<VjCppScalarCfgParameter> parameters;
    CandidateVector<VjCppScalarCfgBlock> blocks;
    CandidateVector<VjCppScalarCfgInstruction> instructions;
    CandidateVector<VjCppScalarCfgPhiInput> phi_inputs;
    CandidateVector<VjCppScalarCfgCallArgument> call_arguments;
    CandidateVector<VjCppScalarCfgCleanupRegion> cleanup_regions;
    mutable CandidateVector<VjCppScalarCfgCleanupRegion> derived_cleanup_regions;
    // Canonical graph words (representative + 1); zero is unresolved, not Any.
    // Construction anchors require instruction-flow validation before execution.
    CandidateVector<uint32_t> value_type_roots;
    CandidateVector<uint32_t> local_type_roots;

private:
    template<class CleanupVector>
    void build_derived_cleanup_regions(CleanupVector& output) const {
        std::size_t required = 0;
        for (const auto& block : blocks) {
            for (std::uint32_t offset = 0; offset < block.instruction_count; ++offset) {
                const auto& instruction = instructions[block.first_instruction + offset];
                if (instruction.opcode == VJ_CPP_OPCODE_REGISTER_CLEANUP)
                    required = std::max(required, static_cast<std::size_t>(instruction.reserved) + 1);
            }
        }
        output.assign(required,
            VjCppScalarCfgCleanupRegion{UINT32_MAX, UINT32_MAX, UINT32_MAX});
        for (const auto& block : blocks) {
            for (std::uint32_t offset = 0; offset < block.instruction_count; ++offset) {
                const auto& instruction = instructions[block.first_instruction + offset];
                if (instruction.opcode != VJ_CPP_OPCODE_REGISTER_CLEANUP ||
                    instruction.reserved >= output.size()) continue;
                output[instruction.reserved] = {
                    instruction.reserved, static_cast<std::uint32_t>(instruction.immediate), instruction.reserved2};
            }
        }
    }

public:

    CheckedFunctionTables() = default;
    explicit CheckedFunctionTables(std::shared_ptr<ComponentCandidateMemory> memory)
        : parameters(ComponentCandidateAllocator<VjCppScalarCfgParameter>{memory}),
          blocks(ComponentCandidateAllocator<VjCppScalarCfgBlock>{memory}),
          instructions(ComponentCandidateAllocator<VjCppScalarCfgInstruction>{memory}),
          phi_inputs(ComponentCandidateAllocator<VjCppScalarCfgPhiInput>{memory}),
          call_arguments(ComponentCandidateAllocator<VjCppScalarCfgCallArgument>{memory}),
          cleanup_regions(ComponentCandidateAllocator<VjCppScalarCfgCleanupRegion>{memory}),
          derived_cleanup_regions(ComponentCandidateAllocator<VjCppScalarCfgCleanupRegion>{memory}),
          value_type_roots(ComponentCandidateAllocator<uint32_t>{memory}),
          local_type_roots(ComponentCandidateAllocator<uint32_t>{std::move(memory)}) {}

    // Explicitly select the destination generation when copying rows. Ordinary
    // vector copy construction retains the source allocator instead.
    [[nodiscard]] CheckedFunctionTables clone_into(std::shared_ptr<ComponentCandidateMemory> memory) const {
        CheckedFunctionTables copy{std::move(memory)};
        copy.descriptor = descriptor;
        copy.parameters.assign(parameters.begin(), parameters.end());
        copy.blocks.assign(blocks.begin(), blocks.end());
        copy.instructions.assign(instructions.begin(), instructions.end());
        copy.phi_inputs.assign(phi_inputs.begin(), phi_inputs.end());
        copy.call_arguments.assign(call_arguments.begin(), call_arguments.end());
        if (cleanup_regions.empty())
            build_derived_cleanup_regions(copy.cleanup_regions);
        else
            copy.cleanup_regions.assign(cleanup_regions.begin(), cleanup_regions.end());
        copy.value_type_roots.assign(value_type_roots.begin(), value_type_roots.end());
        copy.local_type_roots.assign(local_type_roots.begin(), local_type_roots.end());
        return copy;
    }

    // Views borrow this owner's storage and must be reacquired after mutation
    // or movement. Rebuild every pointer instead of retaining source views.
    [[nodiscard]] VjCppScalarCfgFunctionView view() const {
        auto result = descriptor;
        result.parameters = parameters.data();
        result.blocks = blocks.data();
        result.instructions = instructions.data();
        result.phi_inputs = phi_inputs.data();
        result.call_arguments = call_arguments.data();
        if (!cleanup_regions.empty()) {
            result.cleanup_regions = cleanup_regions.data();
        } else {
            build_derived_cleanup_regions(derived_cleanup_regions);
            result.cleanup_regions = derived_cleanup_regions.data();
        }
        result.parameter_count = static_cast<uint32_t>(parameters.size());
        result.block_count = static_cast<uint32_t>(blocks.size());
        result.instruction_count = static_cast<uint32_t>(instructions.size());
        result.phi_input_count = static_cast<uint32_t>(phi_inputs.size());
        result.call_argument_count = static_cast<uint32_t>(call_arguments.size());
        result.cleanup_region_count = static_cast<uint32_t>(cleanup_regions.empty()
            ? derived_cleanup_regions.size() : cleanup_regions.size());
        return result;
    }
};

} // namespace vj::engine::cpp
#endif
