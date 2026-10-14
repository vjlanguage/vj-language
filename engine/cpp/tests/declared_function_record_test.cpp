#include "vj/declared_function_record.hpp"
#include <cassert>
#include <type_traits>
using namespace vj::engine::cpp;
int main() {
    static_assert(!std::is_copy_constructible_v<DeclaredFunctionRecord>);
    VjCppScalarCfgParameter parameter{1, 1, 0};
    VjCppScalarCfgBlock block{.instruction_count = 1};
    VjCppScalarCfgInstruction instruction{.opcode = VJ_CPP_OPCODE_INT_CONSTANT,
        .result_type = VJ_CPP_SCALAR_INT, .immediate = 77};
    VjCppScalarCfgPhiInput phi{7, 2};
    VjCppScalarCfgCallArgument argument{2};
    VjCppScalarCfgFunctionView source{.value_count = 2, .parameters = &parameter,
        .parameter_count = 1, .blocks = &block, .block_count = 1,
        .instructions = &instruction, .instruction_count = 1,
        .phi_inputs = &phi, .phi_input_count = 1,
        .call_arguments = &argument, .call_argument_count = 1};
    auto owner = DeclaredFunctionRecord::copy(source); assert(owner);
    auto independent = DeclaredFunctionRecord::copy(source); assert(independent && independent != owner);
    auto shared = owner; owner.reset(); assert(shared);
    parameter.value = 999; block.instruction_count = 999; instruction.immediate = 999;
    phi.value = 999; argument.value = 999;
    assert(shared->view.parameters[0].value == 1);
    assert(shared->view.blocks[0].instruction_count == 1);
    assert(shared->view.instructions[0].immediate == 77);
    assert(shared->view.phi_inputs[0].value == 2);
    assert(shared->view.call_arguments[0].value == 2);
    auto missing = source; missing.parameters = nullptr; assert(!DeclaredFunctionRecord::copy(missing));
    missing = source; missing.blocks = nullptr; assert(!DeclaredFunctionRecord::copy(missing));
    missing = source; missing.instructions = nullptr; assert(!DeclaredFunctionRecord::copy(missing));
    missing = source; missing.phi_inputs = nullptr; assert(!DeclaredFunctionRecord::copy(missing));
    missing = source; missing.call_arguments = nullptr; assert(!DeclaredFunctionRecord::copy(missing));
    source = {}; assert(DeclaredFunctionRecord::copy(source));
}
