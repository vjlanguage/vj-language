#include "vj/checked_program_literals.hpp"

#include <cassert>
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

int main() {
    CheckedProgramLiterals pool;
    std::string error;
    const std::string bytes("a\0\xc3\xa9", 4);
    assert(pool.append(bytes, error) == 0);
    assert(pool.append("", error) == 1);
    assert(pool.append(bytes, error) == 2);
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
    assert(bound && other);
    assert(bound->roots().size() == 3 && other->roots().size() == 3);
    assert(bound->instructions(0).size() == 3);
    assert(bound->instructions(1).empty() && bound->instructions(2).empty());
    for (std::size_t i = 0; i < 3; ++i) {
        const auto expected = i == 1 ? std::string_view{} : std::string_view(bytes);
        assert(first.string_view(bound->roots()[i], error) == expected);
        assert(second.string_view(other->roots()[i], error) == expected);
        assert(bound->roots()[i].auxiliary != other->roots()[i].auxiliary);
        assert(std::bit_cast<std::uint64_t>(bound->instructions(0)[i].immediate)
            == bound->roots()[i].payload);
        assert(functions[0].instructions[i].immediate == static_cast<std::int64_t>(i));
        assert(!second.string_view(bound->roots()[i], error));
    }
    assert(functions[1].instructions[0].immediate == 123);
    auto moved = std::move(*bound);
    assert(first.prepare_collection(error));
    assert(first.collect(moved.roots(), error));
    assert(first.string_view(moved.roots()[0], error) == std::string_view(bytes));
    assert(std::bit_cast<std::uint64_t>(moved.instructions(0)[0].immediate)
        == moved.roots()[0].payload);

    for (const auto bad : {-1LL, 3LL, 0x100000000LL}) {
        auto invalid = functions;
        invalid[0].instructions.back() = literal(bad);
        const auto allocations = first.allocation_count();
        assert(!BoundProgramLiterals::bind(pool, invalid, first, error));
        assert(!error.empty() && first.allocation_count() == allocations);
    }
    auto wrong_type = functions;
    wrong_type[0].instructions[0].result_type = VJ_CPP_SCALAR_INT;
    const auto allocations = first.allocation_count();
    assert(!BoundProgramLiterals::bind(pool, wrong_type, first, error));
    assert(first.allocation_count() == allocations);
    CheckedProgramLiterals empty;
    std::vector<CheckedFunctionTables> no_functions;
    auto no_literals = BoundProgramLiterals::bind(empty, no_functions, first, error);
    assert(no_literals && no_literals->roots().empty());

    auto candidate_memory = std::make_shared<ComponentCandidateMemory>(4096);
    CheckedProgramLiterals candidate{candidate_memory};
    const std::string long_literal(128, 'x');
    assert(candidate.append(long_literal, error) == 0);
    const auto candidate_literal_bytes = candidate_memory->reserved_bytes();
    assert(candidate_memory->reserved_bytes() > sizeof(CheckedProgramLiterals::String));
    assert(candidate.strings().front().get_allocator().memory() == candidate_memory);
    auto cloned_memory = std::make_shared<ComponentCandidateMemory>(4096);
    auto clone = candidate.clone_into(cloned_memory);
    assert(std::string_view{clone.strings().front()} == long_literal);
    assert(clone.strings().front().get_allocator().memory() == cloned_memory);
    assert(cloned_memory->reserved_bytes() > 0);
    const auto candidate_clone_bytes = cloned_memory->reserved_bytes();
    auto retained_prefix = clone.prefix(1);
    assert(retained_prefix.strings().front().get_allocator().memory() == cloned_memory);
    assert(std::string_view{retained_prefix.strings().front()} == long_literal);
    auto assignment_memory = std::make_shared<ComponentCandidateMemory>(4096);
    CheckedProgramLiterals assigned{assignment_memory};
    assert(assigned.append("old", error) == 0);
    assigned = candidate;
    assert(std::string_view{assigned.strings().front()} == long_literal);
    assert(assigned.strings().front().get_allocator().memory() == assignment_memory);
    std::printf("candidate_literal_pool_bytes=%zu\n", candidate_literal_bytes);
    std::printf("candidate_literal_clone_bytes=%zu\n", candidate_clone_bytes);
    std::printf("candidate_literal_prefix_peak_bytes=%zu\n", cloned_memory->peak_reserved_bytes());
    auto too_small = std::make_shared<ComponentCandidateMemory>(0);
    bool candidate_limited = false;
    try { (void)candidate.clone_into(too_small); }
    catch (const ComponentCandidateMemory::LimitExceeded&) { candidate_limited = true; }
    assert(candidate_limited && too_small->reserved_bytes() == 0);

    std::puts("checked program literal ownership passed");
}
