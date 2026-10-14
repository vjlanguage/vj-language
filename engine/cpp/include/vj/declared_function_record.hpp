#pragma once
#include "vj/component_scalar_cfg_abi.h"
#include <memory>
#include <vector>

namespace vj::engine::cpp {
// Immutable owned ABI declaration. Shared record identity is catalogue authority;
// callers' transient addresses and content fingerprints are not runtime identity.
class DeclaredFunctionRecord final {
    std::vector<VjCppScalarCfgParameter> parameters_;
    std::vector<VjCppScalarCfgBlock> blocks_;
    std::vector<VjCppScalarCfgInstruction> instructions_;
    std::vector<VjCppScalarCfgPhiInput> phi_inputs_;
    std::vector<VjCppScalarCfgCallArgument> call_arguments_;
    explicit DeclaredFunctionRecord(const VjCppScalarCfgFunctionView& source) : view(source) {
        if (source.parameter_count) parameters_.assign(source.parameters, source.parameters + source.parameter_count);
        if (source.block_count) blocks_.assign(source.blocks, source.blocks + source.block_count);
        if (source.instruction_count) instructions_.assign(source.instructions, source.instructions + source.instruction_count);
        if (source.phi_input_count) phi_inputs_.assign(source.phi_inputs, source.phi_inputs + source.phi_input_count);
        if (source.call_argument_count) call_arguments_.assign(source.call_arguments, source.call_arguments + source.call_argument_count);
        view.parameters = parameters_.data(); view.blocks = blocks_.data();
        view.instructions = instructions_.data(); view.phi_inputs = phi_inputs_.data();
        view.call_arguments = call_arguments_.data();
    }
public:
    VjCppScalarCfgFunctionView view;
    DeclaredFunctionRecord(const DeclaredFunctionRecord&) = delete;
    DeclaredFunctionRecord& operator=(const DeclaredFunctionRecord&) = delete;
    static std::shared_ptr<const DeclaredFunctionRecord> copy(const VjCppScalarCfgFunctionView& source) {
        if ((source.parameter_count && !source.parameters) || (source.block_count && !source.blocks) ||
            (source.instruction_count && !source.instructions) || (source.phi_input_count && !source.phi_inputs) ||
            (source.call_argument_count && !source.call_arguments)) return {};
        return std::shared_ptr<const DeclaredFunctionRecord>(new DeclaredFunctionRecord(source));
    }
};
using DeclaredFunctionHandle = std::shared_ptr<const DeclaredFunctionRecord>;
}
