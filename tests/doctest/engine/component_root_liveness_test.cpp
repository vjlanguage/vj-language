#include "vj/component_root_liveness.hpp"
#include "doctest/doctest.h"
#include <iostream>
#include <algorithm>
using namespace vj::engine::cpp;
TEST_CASE("Component root liveness accounts for control flow and candidate memory") {
    std::string error;CheckedFunctionTables body;body.descriptor.value_count=4;body.descriptor.local_count=1;
    body.instructions={
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT},
        {.opcode=VJ_CPP_OPCODE_STORE_LOCAL,.result=UINT32_MAX,.result_type=VJ_CPP_SCALAR_INT,.left=0},
        {.opcode=VJ_CPP_OPCODE_PHI,.result=1,.result_type=VJ_CPP_SCALAR_INT,.phi_input_count=2},
        {.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=2,.result_type=VJ_CPP_SCALAR_INT,.call_argument_count=1},
        {.opcode=VJ_CPP_OPCODE_LOAD_LOCAL,.result=3,.result_type=VJ_CPP_SCALAR_INT}};
    body.call_arguments={{1}};body.phi_inputs={{0,0},{1,2}};
    body.blocks={
        {.id=2,.first_instruction=5,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=3,.result_type=VJ_CPP_SCALAR_INT}},
        {.id=0,.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_BRANCH,.first_block=1}},
        {.id=1,.first_instruction=2,.instruction_count=3,.terminator={.kind=VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,.value=2,.first_block=1,.second_block=2}}};
    auto roots=ComponentRootLiveness::build(body,{},error);REQUIRE_UNARY(roots);
    auto candidate_memory=std::make_shared<ComponentCandidateMemory>(4U*1024U*1024U);
    auto budgeted_roots=ComponentRootLiveness::build(body,{},error,candidate_memory);
    REQUIRE_UNARY(budgeted_roots && candidate_memory->reserved_bytes()>0);
    budgeted_roots.reset();REQUIRE_UNARY(candidate_memory->reserved_bytes()==0);
    auto limited_memory=std::make_shared<ComponentCandidateMemory>(1);
    bool candidate_limit_rejected=false;
    try{(void)ComponentRootLiveness::build(body,{},error,limited_memory);}
    catch(const ComponentCandidateMemory::LimitExceeded&){candidate_limit_rejected=true;}
    REQUIRE_UNARY(candidate_limit_rejected && limited_memory->reserved_bytes()==0);
    REQUIRE_UNARY(!roots->blocks[1].before[0][0] && !roots->blocks[1].before[0][4]);
    REQUIRE_UNARY(roots->blocks[1].before[1][0] && !roots->blocks[1].before[1][4]);
    const auto& loop=roots->blocks[2];REQUIRE_UNARY(loop.incoming.at(0).roots[0] && !loop.incoming.at(0).roots[1]);
    REQUIRE_UNARY(loop.incoming.at(1).roots[2] && !loop.incoming.at(1).roots[1]);
    REQUIRE_UNARY(loop.before[1][1] && loop.before[1][4]);
    REQUIRE_UNARY(roots->blocks[0].before[0][3] && !roots->blocks[0].before[0][4]);
    CheckedFunctionTables capture;capture.descriptor.value_count=1;capture.descriptor.local_count=2;
    capture.instructions={{.opcode=VJ_CPP_OPCODE_MAKE_CLOSURE,.result=0,.result_type=VJ_CPP_SCALAR_FUNCTION,.reserved2=1}};
    capture.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_FUNCTION}}};
    const VjCppScalarCfgCapture captures[]{{.source_local_slot=1}};
    auto escaped=ComponentRootLiveness::build(capture,captures,error);REQUIRE_UNARY(escaped);
    REQUIRE_UNARY(escaped->blocks[0].before[0][2] && !escaped->blocks[0].before[0][1]);
    REQUIRE_UNARY(escaped->blocks[0].before[1][0] && !escaped->blocks[0].before[1][2]);
    CheckedFunctionTables swap;swap.descriptor.value_count=5;
    swap.instructions={{.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.result=2,.result_type=VJ_CPP_SCALAR_STRING},
        {.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.result=3,.result_type=VJ_CPP_SCALAR_STRING},
        {.opcode=VJ_CPP_OPCODE_PHI,.result=0,.result_type=VJ_CPP_SCALAR_STRING,.phi_input_count=2},
        {.opcode=VJ_CPP_OPCODE_PHI,.result=1,.result_type=VJ_CPP_SCALAR_STRING,.first_phi_input=2,.phi_input_count=2},
        {.opcode=VJ_CPP_OPCODE_BOOL_CONSTANT,.result=4,.result_type=VJ_CPP_SCALAR_BOOL}};
    swap.phi_inputs={{0,2},{1,1},{0,3},{1,0}};
    swap.blocks={{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_BRANCH,.first_block=1}},
        {.id=1,.first_instruction=2,.instruction_count=3,.terminator={.kind=VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,.value=4,.first_block=1,.second_block=2}},
        {.id=2,.first_instruction=5,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_STRING}}};
    auto swapped=ComponentRootLiveness::build(swap,{},error);REQUIRE_UNARY(swapped);
    const auto& simultaneous=swapped->blocks[1].incoming.at(1).roots;REQUIRE_UNARY(simultaneous[0]&&simultaneous[1]);
    auto permuted = swap;
    std::reverse(permuted.blocks.begin(), permuted.blocks.end());
    auto permuted_roots = ComponentRootLiveness::build(permuted, {}, error);
    REQUIRE_UNARY(permuted_roots);
    for (std::size_t index = 0; index < swap.blocks.size(); ++index) {
        const auto id = swap.blocks[index].id;
        const auto found = std::find_if(permuted.blocks.begin(), permuted.blocks.end(),
            [&](const auto& block) { return block.id == id; });
        REQUIRE_UNARY(found != permuted.blocks.end());
        const auto position = static_cast<std::size_t>(found - permuted.blocks.begin());
        const auto& expected = swapped->blocks[index];
        const auto& actual = permuted_roots->blocks[position];
        REQUIRE_UNARY(actual.before.size() == expected.before.size());
        for (std::size_t point = 0; point < actual.before.size(); ++point)
            REQUIRE_UNARY(actual.before[point] == expected.before[point]);
        REQUIRE_UNARY(actual.incoming.size() == expected.incoming.size());
        for (const auto& edge : expected.incoming) {
            const auto equivalent = std::find_if(actual.incoming.begin(), actual.incoming.end(),
                [&](const auto& other) { return other.predecessor == edge.predecessor; });
            REQUIRE_UNARY(equivalent != actual.incoming.end() && equivalent->roots == edge.roots);
        }
    }
    auto parallel = swap;
    parallel.blocks[1].terminator.second_block = 1;
    auto parallel_roots = ComponentRootLiveness::build(parallel, {}, error);
    REQUIRE_UNARY(parallel_roots && parallel_roots->blocks[1].incoming.size() == 2);
    const auto self_edge = std::find_if(parallel_roots->blocks[1].incoming.begin(),
        parallel_roots->blocks[1].incoming.end(), [](const auto& edge) { return edge.predecessor == 1; });
    REQUIRE_UNARY(self_edge != parallel_roots->blocks[1].incoming.end() && self_edge->roots[0] && self_edge->roots[1]);
    auto invalid = swap;
    invalid.blocks[1].id = 0;
    REQUIRE_UNARY(!ComponentRootLiveness::build(invalid, {}, error));
    invalid = swap; invalid.blocks[1].id = 99;
    REQUIRE_UNARY(!ComponentRootLiveness::build(invalid, {}, error));
    invalid = swap; invalid.blocks[0].terminator.first_block = UINT32_MAX;
    REQUIRE_UNARY(!ComponentRootLiveness::build(invalid, {}, error));
    invalid = swap; invalid.descriptor.entry_block = 99;
    REQUIRE_UNARY(!ComponentRootLiveness::build(invalid, {}, error));
    capture.instructions[0].opcode=UINT32_MAX;REQUIRE_UNARY(!ComponentRootLiveness::build(capture,captures,error));
    std::cout<<"Loop phi edges, local kills, call operands, capture roots and unknown opcode gates passed\n";
}
