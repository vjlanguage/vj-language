#include "doctest/doctest.h"
#include "vj/checked_program_literals.hpp"

#include <cstdio>
#include <memory>
#include <utility>

using namespace vj::engine::cpp;

static VjCppScalarCfgInstruction literal(std::int64_t id) {
    VjCppScalarCfgInstruction instruction{};
    instruction.opcode = VJ_CPP_OPCODE_STRING_CONSTANT;
    instruction.result_type = VJ_CPP_SCALAR_STRING;
    instruction.immediate = id;
    return instruction;
}

TEST_CASE("checked program literal bindings preserve value ownership") {
    CheckedProgramLiterals pool;
    std::string error;
    const std::string bytes("a\0\xc3\xa9", 4);
    REQUIRE((pool.append(bytes, error) == 0));
    REQUIRE((pool.append("", error) == 1));
    REQUIRE((pool.append(bytes, error) == 2));
    std::vector<CheckedFunctionTables> functions(3);
    functions[0].instructions = {literal(0), literal(1), literal(2)};
    VjCppScalarCfgInstruction number{};
    number.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
    number.result_type = VJ_CPP_SCALAR_INT;
    number.immediate = 123;
    functions[1].instructions = {number};

    ValueStore first, second;
    auto bound = BoundProgramLiterals::bind(pool, functions, first, error);
    auto other = BoundProgramLiterals::bind(pool, functions, second, error);
    REQUIRE((bound && other));
    REQUIRE((bound->roots().size() == 3 && other->roots().size() == 3));
    REQUIRE((bound->instructions(0).size() == 3));
    REQUIRE((bound->instructions(1).empty() && bound->instructions(2).empty()));
    for (std::size_t i = 0; i < 3; ++i) {
        const auto expected = i == 1 ? std::string_view{} : std::string_view(bytes);
        REQUIRE((first.string_view(bound->roots()[i], error) == expected));
        REQUIRE((second.string_view(other->roots()[i], error) == expected));
        REQUIRE((bound->roots()[i].auxiliary != other->roots()[i].auxiliary));
        REQUIRE((std::bit_cast<std::uint64_t>(bound->instructions(0)[i].immediate)
            == bound->roots()[i].payload));
        REQUIRE((functions[0].instructions[i].immediate == static_cast<std::int64_t>(i)));
        REQUIRE((!second.string_view(bound->roots()[i], error)));
    }
    REQUIRE((functions[1].instructions[0].immediate == 123));
    auto moved = std::move(*bound);
    REQUIRE((first.prepare_collection(error)));
    REQUIRE((first.collect(moved.roots(), error)));
    REQUIRE((first.string_view(moved.roots()[0], error) == std::string_view(bytes)));
    REQUIRE((std::bit_cast<std::uint64_t>(moved.instructions(0)[0].immediate)
        == moved.roots()[0].payload));

    for (const auto bad : {-1LL, 3LL, 0x100000000LL}) {
        auto invalid = functions;
        invalid[0].instructions.back() = literal(bad);
        const auto allocations = first.allocation_count();
        REQUIRE((!BoundProgramLiterals::bind(pool, invalid, first, error)));
        REQUIRE((!error.empty() && first.allocation_count() == allocations));
    }
    auto wrong_type = functions;
    wrong_type[0].instructions[0].result_type = VJ_CPP_SCALAR_INT;
    const auto allocations = first.allocation_count();
    REQUIRE((!BoundProgramLiterals::bind(pool, wrong_type, first, error)));
    REQUIRE((first.allocation_count() == allocations));
    CheckedProgramLiterals empty;
    std::vector<CheckedFunctionTables> no_functions;
    auto no_literals = BoundProgramLiterals::bind(empty, no_functions, first, error);
    REQUIRE((no_literals && no_literals->roots().empty()));

    auto candidate_memory = std::make_shared<ComponentCandidateMemory>(4096);
    CheckedProgramLiterals candidate{candidate_memory};
    const std::string long_literal(128, 'x');
    REQUIRE((candidate.append(long_literal, error) == 0));
    const auto candidate_literal_bytes = candidate_memory->reserved_bytes();
    REQUIRE((candidate_memory->reserved_bytes() > sizeof(CheckedProgramLiterals::String)));
    REQUIRE((candidate.strings().front().get_allocator().memory() == candidate_memory));
    auto cloned_memory = std::make_shared<ComponentCandidateMemory>(4096);
    auto clone = candidate.clone_into(cloned_memory);
    REQUIRE((std::string_view{clone.strings().front()} == long_literal));
    REQUIRE((clone.strings().front().get_allocator().memory() == cloned_memory));
    REQUIRE((cloned_memory->reserved_bytes() > 0));
    const auto candidate_clone_bytes = cloned_memory->reserved_bytes();
    auto retained_prefix = clone.prefix(1);
    REQUIRE((retained_prefix.strings().front().get_allocator().memory() == cloned_memory));
    REQUIRE((std::string_view{retained_prefix.strings().front()} == long_literal));
    auto assignment_memory = std::make_shared<ComponentCandidateMemory>(4096);
    CheckedProgramLiterals assigned{assignment_memory};
    REQUIRE((assigned.append("old", error) == 0));
    assigned = candidate;
    REQUIRE((std::string_view{assigned.strings().front()} == long_literal));
    REQUIRE((assigned.strings().front().get_allocator().memory() == assignment_memory));
    std::printf("candidate_literal_pool_bytes=%zu\n", candidate_literal_bytes);
    std::printf("candidate_literal_clone_bytes=%zu\n", candidate_clone_bytes);
    std::printf("candidate_literal_prefix_peak_bytes=%zu\n", cloned_memory->peak_reserved_bytes());
    auto too_small = std::make_shared<ComponentCandidateMemory>(0);
    bool candidate_limited = false;
    try { (void)candidate.clone_into(too_small); }
    catch (const ComponentCandidateMemory::LimitExceeded&) { candidate_limited = true; }
    REQUIRE((candidate_limited && too_small->reserved_bytes() == 0));

}
