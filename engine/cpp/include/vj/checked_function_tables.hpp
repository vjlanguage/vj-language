#ifndef VJ_CHECKED_FUNCTION_TABLES_HPP
#define VJ_CHECKED_FUNCTION_TABLES_HPP

#include "vj/component_scalar_cfg_abi.h"
#include <algorithm>
#include <vector>

namespace vj::engine::cpp {

// Compiler-owned numeric execution tables. Source objects and identity maps
// belong to the producer, never this owner. Producers validate ABI limits
// and semantic invariants before submitting the view to a backend.
struct CheckedFunctionTables {
    VjCppScalarCfgFunctionView descriptor{};
    std::vector<VjCppScalarCfgParameter> parameters;
    std::vector<VjCppScalarCfgBlock> blocks;
    std::vector<VjCppScalarCfgInstruction> instructions;
    std::vector<VjCppScalarCfgPhiInput> phi_inputs;
    std::vector<VjCppScalarCfgCallArgument> call_arguments;
    std::vector<VjCppScalarCfgCleanupRegion> cleanup_regions;
    mutable std::vector<VjCppScalarCfgCleanupRegion> derived_cleanup_regions;
    // Canonical graph words (representative + 1); zero is unresolved, not Any.
    // Construction anchors require instruction-flow validation before execution.
    std::vector<uint32_t> value_type_roots;
    std::vector<uint32_t> local_type_roots;

    // Views borrow this owner's storage and must be reacquired after mutation
    // or movement. Rebuild every pointer instead of retaining source views.
    [[nodiscard]] VjCppScalarCfgFunctionView view() const noexcept {
        auto result = descriptor;
        result.parameters = parameters.data();
        result.blocks = blocks.data();
        result.instructions = instructions.data();
        result.phi_inputs = phi_inputs.data();
        result.call_arguments = call_arguments.data();
        if (!cleanup_regions.empty()) {
            result.cleanup_regions = cleanup_regions.data();
        } else {
            std::size_t required = 0;
            for (const auto& block : blocks) {
                for (std::uint32_t offset = 0; offset < block.instruction_count; ++offset) {
                    const auto& instruction = instructions[block.first_instruction + offset];
                    if (instruction.opcode == VJ_CPP_OPCODE_REGISTER_CLEANUP)
                        required = std::max(required, static_cast<std::size_t>(instruction.reserved) + 1);
                }
            }
            derived_cleanup_regions.assign(required,
                VjCppScalarCfgCleanupRegion{UINT32_MAX, UINT32_MAX, UINT32_MAX});
            for (const auto& block : blocks) {
                for (std::uint32_t offset = 0; offset < block.instruction_count; ++offset) {
                    const auto& instruction = instructions[block.first_instruction + offset];
                    if (instruction.opcode != VJ_CPP_OPCODE_REGISTER_CLEANUP ||
                        instruction.reserved >= derived_cleanup_regions.size()) continue;
                    derived_cleanup_regions[instruction.reserved] = {
                        instruction.reserved, static_cast<std::uint32_t>(instruction.immediate), instruction.reserved2};
                }
            }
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
