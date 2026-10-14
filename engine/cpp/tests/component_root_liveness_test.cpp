#include "vj/component_root_liveness.hpp"
#include <cassert>
#include <iostream>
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
    auto roots=ComponentRootLiveness::build(body,{},error);assert(roots);
    assert(!roots->blocks[1].before[0][0] && !roots->blocks[1].before[0][4]);
    assert(roots->blocks[1].before[1][0] && !roots->blocks[1].before[1][4]);
    const auto& loop=roots->blocks[2];assert(loop.incoming.at(0)[0] && !loop.incoming.at(0)[1]);
    assert(loop.incoming.at(1)[2] && !loop.incoming.at(1)[1]);
    assert(loop.before[1][1] && loop.before[1][4]);
    assert(roots->blocks[0].before[0][3] && !roots->blocks[0].before[0][4]);
    CheckedFunctionTables capture;capture.descriptor.value_count=1;capture.descriptor.local_count=2;
    capture.instructions={{.opcode=VJ_CPP_OPCODE_MAKE_CLOSURE,.result=0,.result_type=VJ_CPP_SCALAR_FUNCTION,.reserved2=1}};
    capture.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_FUNCTION}}};
    const VjCppScalarCfgCapture captures[]{{.source_local_slot=1}};
    auto escaped=ComponentRootLiveness::build(capture,captures,error);assert(escaped);
    assert(escaped->blocks[0].before[0][2] && !escaped->blocks[0].before[0][1]);
    assert(escaped->blocks[0].before[1][0] && !escaped->blocks[0].before[1][2]);
    CheckedFunctionTables swap;swap.descriptor.value_count=5;
    swap.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=2,.result_type=VJ_CPP_SCALAR_INT},
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=3,.result_type=VJ_CPP_SCALAR_INT},
        {.opcode=VJ_CPP_OPCODE_PHI,.result=0,.result_type=VJ_CPP_SCALAR_INT,.phi_input_count=2},
        {.opcode=VJ_CPP_OPCODE_PHI,.result=1,.result_type=VJ_CPP_SCALAR_INT,.first_phi_input=2,.phi_input_count=2},
        {.opcode=VJ_CPP_OPCODE_BOOL_CONSTANT,.result=4,.result_type=VJ_CPP_SCALAR_BOOL}};
    swap.phi_inputs={{0,2},{1,1},{0,3},{1,0}};
    swap.blocks={{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_BRANCH,.first_block=1}},
        {.id=1,.first_instruction=2,.instruction_count=3,.terminator={.kind=VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,.value=4,.first_block=1,.second_block=2}},
        {.id=2,.first_instruction=5,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_INT}}};
    auto swapped=ComponentRootLiveness::build(swap,{},error);assert(swapped);
    const auto& simultaneous=swapped->blocks[1].incoming.at(1);assert(simultaneous[0]&&simultaneous[1]);
    capture.instructions[0].opcode=UINT32_MAX;assert(!ComponentRootLiveness::build(capture,captures,error));
    std::cout<<"Loop phi edges, local kills, call operands, capture roots and unknown opcode gates passed\n";
}
