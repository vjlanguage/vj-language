#include "doctest/doctest.h"
#include "vj/cfg_safepoints.hpp"

#include <limits>
#include <optional>
#include <vector>

using namespace vj::engine::cpp;

TEST_CASE("CFG safepoints retain live values per call and predecessor edge") {
    Function function{};
    function.result_type = ScalarType::String;
    function.value_count = 3;
    CfgBlock entry{};
    entry.id = 0;
    // Both calls are void, but only the first must retain argument 1.
    Instruction first{};
    first.opcode = Opcode::CallHost;
    first.result = std::numeric_limits<std::uint32_t>::max();
    first.result_type = ScalarType::Void;
    first.left = 0;
    first.call_arguments = {1};
    Instruction second = first;
    second.call_arguments.clear();
    entry.instructions = {first, second};
    entry.terminator.kind = TerminatorKind::Return;
    entry.terminator.value = 0;
    function.blocks.push_back(std::move(entry));
    const std::vector<std::optional<ScalarType>> types{ScalarType::String, ScalarType::String, ScalarType::Function};
    auto roots = compute_safepoint_roots(function, types);
    REQUIRE(((roots.values.at(&function.blocks[0].instructions[0]) == std::vector<std::uint32_t>{0, 1})));
    REQUIRE(((roots.values.at(&function.blocks[0].instructions[1]) == std::vector<std::uint32_t>{0})));

    // A successor phi consumes a different string on each incoming edge.
    Function branch{};
    branch.result_type = ScalarType::String;
    branch.value_count = 4;
    CfgBlock left{}, right{}, merge{};
    left.id = 0;
    right.id = 1;
    merge.id = 2;
    Instruction branch_call = second;
    branch_call.left = 0;
    left.instructions = {branch_call};
    right.instructions = {branch_call};
    left.terminator.kind = right.terminator.kind = TerminatorKind::Branch;
    left.terminator.first_block = right.terminator.first_block = 2;
    Instruction phi{};
    phi.opcode = Opcode::Phi;
    phi.result = 2;
    phi.result_type = ScalarType::String;
    phi.incoming = {{0, 0}, {1, 1}};
    merge.instructions = {phi};
    merge.terminator.kind = TerminatorKind::Return;
    merge.terminator.value = 2;
    branch.blocks = {left, right, merge};
    const std::vector<std::optional<ScalarType>> branch_types{
        ScalarType::String, ScalarType::String, ScalarType::String, ScalarType::Function};
    roots = compute_safepoint_roots(branch, branch_types);
    REQUIRE(((roots.values.at(&branch.blocks[0].instructions[0]) == std::vector<std::uint32_t>{0})));
    REQUIRE(((roots.values.at(&branch.blocks[1].instructions[0]) == std::vector<std::uint32_t>{1})));
}
