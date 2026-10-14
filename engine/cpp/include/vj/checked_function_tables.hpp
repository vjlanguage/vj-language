#ifndef VJ_CHECKED_FUNCTION_TABLES_HPP
#define VJ_CHECKED_FUNCTION_TABLES_HPP

#include "vj/component_scalar_cfg_abi.h"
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
        result.parameter_count = static_cast<uint32_t>(parameters.size());
        result.block_count = static_cast<uint32_t>(blocks.size());
        result.instruction_count = static_cast<uint32_t>(instructions.size());
        result.phi_input_count = static_cast<uint32_t>(phi_inputs.size());
        result.call_argument_count = static_cast<uint32_t>(call_arguments.size());
        return result;
    }
};

} // namespace vj::engine::cpp
#endif
