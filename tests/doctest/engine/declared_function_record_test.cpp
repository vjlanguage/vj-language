#include "doctest/doctest.h"

#include "vj/declared_function_record.hpp"

#include <type_traits>

using namespace vj::engine::cpp;

TEST_CASE("declared function records own an immutable copy") {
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

    auto owner = DeclaredFunctionRecord::copy(source);
    REQUIRE(owner);
    auto independent = DeclaredFunctionRecord::copy(source);
    REQUIRE(independent);
    CHECK(independent != owner);
    auto shared = owner;
    owner.reset();
    REQUIRE(shared);

    parameter.value = 999;
    block.instruction_count = 999;
    instruction.immediate = 999;
    phi.value = 999;
    argument.value = 999;
    CHECK(shared->view.parameters[0].value == 1);
    CHECK(shared->view.blocks[0].instruction_count == 1);
    CHECK(shared->view.instructions[0].immediate == 77);
    CHECK(shared->view.phi_inputs[0].value == 2);
    CHECK(shared->view.call_arguments[0].value == 2);

    auto missing = source;
    missing.parameters = nullptr;
    CHECK_FALSE(DeclaredFunctionRecord::copy(missing));
    missing = source;
    missing.blocks = nullptr;
    CHECK_FALSE(DeclaredFunctionRecord::copy(missing));
    missing = source;
    missing.instructions = nullptr;
    CHECK_FALSE(DeclaredFunctionRecord::copy(missing));
    missing = source;
    missing.phi_inputs = nullptr;
    CHECK_FALSE(DeclaredFunctionRecord::copy(missing));
    missing = source;
    missing.call_arguments = nullptr;
    CHECK_FALSE(DeclaredFunctionRecord::copy(missing));
    source = {};
    CHECK(DeclaredFunctionRecord::copy(source));
}
