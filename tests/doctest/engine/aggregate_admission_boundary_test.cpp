#include "doctest/doctest.h"

#include "vj/aggregate_admission.hpp"
#include "vj/aggregate_borrow_admission.hpp"

#include <type_traits>

using namespace vj::engine::cpp;

namespace vj::engine::cpp {
class ValueStore;
}

template <typename T, typename = void>
struct Complete : std::false_type {};
template <typename T>
struct Complete<T, std::void_t<decltype(sizeof(T))>> : std::true_type {};

// Compiler admission must compile without importing a mutable heap owner.
static_assert(!Complete<ValueStore>::value);
static_assert(!Complete<ProgramStateLayout>::value);

TEST_CASE("aggregate admission validates primitive boundaries without a heap owner") {
    std::string error;
    const std::vector<ScalarType> types{ScalarType::Handle, ScalarType::Int,
        ScalarType::Bool, ScalarType::Task};
    const auto operand = [&](std::uint32_t value) -> std::optional<ScalarType> {
        return value < types.size() ? std::optional{types[value]} : std::nullopt;
    };
    Instruction operation{.opcode = Opcode::RecordPrimitive, .result = 4,
        .result_type = ScalarType::Bool, .local_slot = 1, .immediate = 2,
        .call_arguments = {0, 1}};
    CHECK(validate_aggregate_primitive(operation, operand, error));
    auto malformed = operation;
    malformed.local_slot = 0;
    CHECK(!validate_aggregate_primitive(malformed, operand, error));
    malformed = operation;
    malformed.call_arguments = {0};
    CHECK(!validate_aggregate_primitive(malformed, operand, error));
    malformed = operation;
    malformed.call_arguments = {0, 2};
    CHECK(!validate_aggregate_primitive(malformed, operand, error));
    malformed = operation;
    malformed.call_arguments = {0, 99};
    CHECK(!validate_aggregate_primitive(malformed, operand, error));
    malformed = operation;
    malformed.left = 1;
    CHECK(!validate_aggregate_primitive(malformed, operand, error));
    malformed = operation;
    malformed.incoming = {{0, 1}};
    CHECK(!validate_aggregate_primitive(malformed, operand, error));
    malformed = operation;
    malformed.opcode = Opcode::CallHost;
    CHECK(!validate_aggregate_primitive(malformed, operand, error));

    operation.opcode = Opcode::ArrayPrimitive;
    operation.immediate = 6;
    operation.result_type = ScalarType::Handle;
    operation.call_arguments = {0, 2};
    CHECK(validate_aggregate_primitive(operation, operand, error));
    malformed = operation;
    malformed.call_arguments = {0, 3};
    CHECK(!validate_aggregate_primitive(malformed, operand, error));
    operation.immediate = 5;
    operation.result_type = ScalarType::Int;
    operation.call_arguments = {0};
    CHECK(validate_aggregate_primitive(operation, operand, error));

    Function function{.value_count = 4, .entry_block = 7,
        .result_type = ScalarType::Bool,
        .parameters = {{0, ScalarType::Handle}, {2, ScalarType::Int}}};
    function.blocks.push_back(CfgBlock{.id = 7,
        .instructions = {
            Instruction{.opcode = Opcode::RecordPrimitive, .result = 1,
                .result_type = ScalarType::Handle, .local_slot = 1,
                .immediate = 5, .call_arguments = {0, 2}},
            Instruction{.opcode = Opcode::RecordPrimitive, .result = 3,
                .result_type = ScalarType::Bool, .local_slot = 1,
                .immediate = 2, .call_arguments = {1, 2}}},
        .terminator = {.kind = TerminatorKind::Return, .value = 3}});
    CHECK(validate_aggregate_borrows(function, error));
    function.result_type = ScalarType::Handle;
    function.blocks[0].terminator.value = 1;
    CHECK(!validate_aggregate_borrows(function, error));
}

TEST_CASE("aggregate borrow scopes reject escape and allow owned copies") {
    const auto validate = [](CfgBlock::CandidateVector<Instruction> instructions, Terminator terminator,
        bool split_block = false) {
        Function function{.value_count = 4, .entry_block = 0, .result_type = ScalarType::Bool};
        if (!split_block) {
            function.blocks.push_back(CfgBlock{.id = 0, .instructions = std::move(instructions),
                .terminator = terminator});
        } else {
            if (instructions.size() != 2) return false;
            function.blocks.push_back(CfgBlock{.id = 0,
                .instructions = {std::move(instructions[0])},
                .terminator = {.kind = TerminatorKind::Branch, .first_block = 1}});
            function.blocks.push_back(CfgBlock{.id = 1,
                .instructions = {std::move(instructions[1])}, .terminator = terminator});
        }
        std::string error;
        return validate_aggregate_borrows(function, error);
    };
    const auto borrow = [] {
        return Instruction{.opcode = Opcode::RecordPrimitive, .result = 1,
            .result_type = ScalarType::Handle, .local_slot = 1, .immediate = 5,
            .call_arguments = {0, 2}};
    };
    const auto read = [](std::uint32_t receiver, std::uint32_t result = 3) {
        return Instruction{.opcode = Opcode::RecordPrimitive, .result = result,
            .result_type = ScalarType::Bool, .local_slot = 1, .immediate = 2,
            .call_arguments = {receiver, 2}};
    };
    const auto return_bool = Terminator{.kind = TerminatorKind::Return, .value = 3};

    CHECK(validate({borrow(), read(1)}, return_bool));
    CHECK_FALSE(validate({borrow(), Instruction{.opcode = Opcode::CallDirect,
        .result = 3, .result_type = ScalarType::Bool, .left = 1}}, return_bool));
    CHECK_FALSE(validate({borrow(), Instruction{.opcode = Opcode::StoreLocal,
        .result = 3, .result_type = ScalarType::Handle, .left = 1}}, return_bool));
    CHECK_FALSE(validate({borrow(), Instruction{.opcode = Opcode::Phi,
        .result = 3, .result_type = ScalarType::Handle, .incoming = {{0, 1}}}}, return_bool));
    CHECK_FALSE(validate({borrow(), Instruction{.opcode = Opcode::CallDirect,
        .result = 3, .result_type = ScalarType::Bool, .left = 0}, read(1)}, return_bool));
    CHECK_FALSE(validate({read(1), borrow()}, return_bool));
    CHECK_FALSE(validate({borrow(), read(1)},
        Terminator{.kind = TerminatorKind::Return, .value = 1, .result_type = ScalarType::Handle}));
    CHECK_FALSE(validate({borrow(), read(1)},
        Terminator{.kind = TerminatorKind::ConditionalBranch, .value = 1}));
    CHECK_FALSE(validate({borrow(), read(1)},
        Terminator{.kind = TerminatorKind::Suspend, .value = 1}));
    CHECK_FALSE(validate({borrow(), read(1)}, return_bool, true));

    auto owned_copy = Instruction{.opcode = Opcode::RecordPrimitive, .result = 2,
        .result_type = ScalarType::Handle, .local_slot = 1, .immediate = 4,
        .call_arguments = {1}};
    CHECK(validate({borrow(), owned_copy,
        Instruction{.opcode = Opcode::CallDirect, .result = 0,
            .result_type = ScalarType::Bool, .left = 0}, read(2)}, return_bool));
    CHECK(validate({borrow(), Instruction{.opcode = Opcode::CallDirect,
        .result = 0, .result_type = ScalarType::Bool, .left = 0}}, return_bool));
}
