#include "vj/component_root_liveness.hpp"
#include "support/require.hpp"
#include <iostream>
#include <algorithm>
using namespace vj::engine::cpp;
int main(){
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
    auto roots=ComponentRootLiveness::build(body,{},error);VJ_TEST_REQUIRE(roots);
    auto candidate_memory=std::make_shared<ComponentCandidateMemory>(4U*1024U*1024U);
    auto budgeted_roots=ComponentRootLiveness::build(body,{},error,candidate_memory);
    VJ_TEST_REQUIRE(budgeted_roots && candidate_memory->reserved_bytes()>0);
    budgeted_roots.reset();VJ_TEST_REQUIRE(candidate_memory->reserved_bytes()==0);
    auto limited_memory=std::make_shared<ComponentCandidateMemory>(1);
    bool candidate_limit_rejected=false;
    try{(void)ComponentRootLiveness::build(body,{},error,limited_memory);}
    catch(const ComponentCandidateMemory::LimitExceeded&){candidate_limit_rejected=true;}
    VJ_TEST_REQUIRE(candidate_limit_rejected && limited_memory->reserved_bytes()==0);
    VJ_TEST_REQUIRE(!roots->blocks[1].before[0][0] && !roots->blocks[1].before[0][4]);
    VJ_TEST_REQUIRE(roots->blocks[1].before[1][0] && !roots->blocks[1].before[1][4]);
    const auto& loop=roots->blocks[2];VJ_TEST_REQUIRE(loop.incoming.at(0).roots[0] && !loop.incoming.at(0).roots[1]);
    VJ_TEST_REQUIRE(loop.incoming.at(1).roots[2] && !loop.incoming.at(1).roots[1]);
    VJ_TEST_REQUIRE(loop.before[1][1] && loop.before[1][4]);
    VJ_TEST_REQUIRE(roots->blocks[0].before[0][3] && !roots->blocks[0].before[0][4]);
    CheckedFunctionTables capture;capture.descriptor.value_count=1;capture.descriptor.local_count=2;
    capture.instructions={{.opcode=VJ_CPP_OPCODE_MAKE_CLOSURE,.result=0,.result_type=VJ_CPP_SCALAR_FUNCTION,.reserved2=1}};
    capture.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_FUNCTION}}};
    const VjCppScalarCfgCapture captures[]{{.source_local_slot=1}};
    auto escaped=ComponentRootLiveness::build(capture,captures,error);VJ_TEST_REQUIRE(escaped);
    VJ_TEST_REQUIRE(escaped->blocks[0].before[0][2] && !escaped->blocks[0].before[0][1]);
    VJ_TEST_REQUIRE(escaped->blocks[0].before[1][0] && !escaped->blocks[0].before[1][2]);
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
    auto swapped=ComponentRootLiveness::build(swap,{},error);VJ_TEST_REQUIRE(swapped);
    const auto& simultaneous=swapped->blocks[1].incoming.at(1).roots;VJ_TEST_REQUIRE(simultaneous[0]&&simultaneous[1]);
    auto permuted = swap;
    std::reverse(permuted.blocks.begin(), permuted.blocks.end());
    auto permuted_roots = ComponentRootLiveness::build(permuted, {}, error);
    VJ_TEST_REQUIRE(permuted_roots);
    for (std::size_t index = 0; index < swap.blocks.size(); ++index) {
        const auto id = swap.blocks[index].id;
        const auto found = std::find_if(permuted.blocks.begin(), permuted.blocks.end(),
            [&](const auto& block) { return block.id == id; });
        VJ_TEST_REQUIRE(found != permuted.blocks.end());
        const auto position = static_cast<std::size_t>(found - permuted.blocks.begin());
        const auto& expected = swapped->blocks[index];
        const auto& actual = permuted_roots->blocks[position];
        VJ_TEST_REQUIRE(actual.before.size() == expected.before.size());
        for (std::size_t point = 0; point < actual.before.size(); ++point)
            VJ_TEST_REQUIRE(actual.before[point] == expected.before[point]);
        VJ_TEST_REQUIRE(actual.incoming.size() == expected.incoming.size());
        for (const auto& edge : expected.incoming) {
            const auto equivalent = std::find_if(actual.incoming.begin(), actual.incoming.end(),
                [&](const auto& other) { return other.predecessor == edge.predecessor; });
            VJ_TEST_REQUIRE(equivalent != actual.incoming.end() && equivalent->roots == edge.roots);
        }
    }
    auto parallel = swap;
    parallel.blocks[1].terminator.second_block = 1;
    auto parallel_roots = ComponentRootLiveness::build(parallel, {}, error);
    VJ_TEST_REQUIRE(parallel_roots && parallel_roots->blocks[1].incoming.size() == 2);
    const auto self_edge = std::find_if(parallel_roots->blocks[1].incoming.begin(),
        parallel_roots->blocks[1].incoming.end(), [](const auto& edge) { return edge.predecessor == 1; });
    VJ_TEST_REQUIRE(self_edge != parallel_roots->blocks[1].incoming.end() && self_edge->roots[0] && self_edge->roots[1]);
    auto invalid = swap;
    invalid.blocks[1].id = 0;
    VJ_TEST_REQUIRE(!ComponentRootLiveness::build(invalid, {}, error));
    invalid = swap; invalid.blocks[1].id = 99;
    VJ_TEST_REQUIRE(!ComponentRootLiveness::build(invalid, {}, error));
    invalid = swap; invalid.blocks[0].terminator.first_block = UINT32_MAX;
    VJ_TEST_REQUIRE(!ComponentRootLiveness::build(invalid, {}, error));
    invalid = swap; invalid.descriptor.entry_block = 99;
    VJ_TEST_REQUIRE(!ComponentRootLiveness::build(invalid, {}, error));
    capture.instructions[0].opcode=UINT32_MAX;VJ_TEST_REQUIRE(!ComponentRootLiveness::build(capture,captures,error));
    std::cout<<"Loop phi edges, local kills, call operands, capture roots and unknown opcode gates passed\n";
}
