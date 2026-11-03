#include "vj/component_job_frames.hpp"
#include <cassert>
#include <cstdlib>
#include <new>
using namespace vj::engine::cpp;
thread_local bool allocation_disabled=false;
void* operator new(std::size_t bytes){if(allocation_disabled)throw std::bad_alloc{};if(auto* p=std::malloc(bytes?bytes:1))return p;throw std::bad_alloc{};}
void* operator new[](std::size_t bytes){return ::operator new(bytes);}
void operator delete(void* p)noexcept{std::free(p);}
void operator delete[](void* p)noexcept{std::free(p);}
void operator delete(void* p,std::size_t)noexcept{std::free(p);}
void operator delete[](void* p,std::size_t)noexcept{std::free(p);}

static CheckedTypeNode node(IRTypeKind kind,std::vector<std::uint32_t> children={}){CheckedTypeNode n;n.kind=kind;n.children.assign(children.begin(), children.end());return n;}
int main(){
    std::string error;auto graph=CheckedTypeGraph::admit_owned({node(IR_TYPE_I64),node(IR_TYPE_FUNCTION,{0}),node(IR_TYPE_FUNCTION,{0,0}),node(IR_TYPE_I1)},{1,2,3},error);assert(graph);
    CheckedProgramTables tables;tables.function_signatures_={*graph->identity(1),*graph->identity(2),*graph->identity(1),*graph->identity(1)};tables.function_results_={*graph->identity(0),*graph->identity(0),*graph->identity(0),*graph->identity(0)};
    tables.checked_types_=std::move(*graph);tables.function_names_={"entry","identity","branch","loop"};tables.functions_.resize(4);
    auto& entry=tables.functions_[0];entry.descriptor.value_count=3;entry.descriptor.result_type=VJ_CPP_SCALAR_INT;
    entry.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=41},
      {.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=1,.result_type=VJ_CPP_SCALAR_FUNCTION,.immediate=1,.target_function=1},
      {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=2,.result_type=VJ_CPP_SCALAR_INT,.left=1,.target_function=1,.call_argument_count=1}};
    entry.call_arguments={{0}};entry.blocks={{.instruction_count=3,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=2,.result_type=VJ_CPP_SCALAR_INT}}};
    auto& child=tables.functions_[1];child.descriptor.value_count=1;child.descriptor.local_count=1;child.descriptor.result_type=VJ_CPP_SCALAR_INT;child.parameters={{0,VJ_CPP_SCALAR_INT,0}};
    child.blocks={{.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_INT}}};
    auto& branching=tables.functions_[2];branching.descriptor.value_count=4;branching.descriptor.result_type=VJ_CPP_SCALAR_INT;
    branching.instructions={{.opcode=VJ_CPP_OPCODE_BOOL_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_BOOL,.immediate=1},
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=1,.result_type=VJ_CPP_SCALAR_INT,.immediate=10},
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=2,.result_type=VJ_CPP_SCALAR_INT,.immediate=20},
        {.opcode=VJ_CPP_OPCODE_PHI,.result=3,.result_type=VJ_CPP_SCALAR_INT,.phi_input_count=2}};
    branching.phi_inputs={{1,1},{2,2}};
    branching.blocks={{.instruction_count=3,.terminator={.kind=VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,.value=0,.first_block=1,.second_block=2}},
        {.id=1,.first_instruction=3,.terminator={.kind=VJ_CPP_TERMINATOR_BRANCH,.first_block=3}},
        {.id=2,.first_instruction=3,.terminator={.kind=VJ_CPP_TERMINATOR_BRANCH,.first_block=3}},
        {.id=3,.first_instruction=3,.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=3,.result_type=VJ_CPP_SCALAR_INT}}};
    auto& loop=tables.functions_[3];loop.descriptor.value_count=10;loop.descriptor.result_type=VJ_CPP_SCALAR_INT;
    loop.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=10},
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=1,.result_type=VJ_CPP_SCALAR_INT,.immediate=20},
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=4,.result_type=VJ_CPP_SCALAR_INT},
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=5,.result_type=VJ_CPP_SCALAR_INT,.immediate=1},
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=6,.result_type=VJ_CPP_SCALAR_INT,.immediate=2},
        {.opcode=VJ_CPP_OPCODE_PHI,.result=2,.result_type=VJ_CPP_SCALAR_INT,.phi_input_count=2},
        {.opcode=VJ_CPP_OPCODE_PHI,.result=3,.result_type=VJ_CPP_SCALAR_INT,.first_phi_input=2,.phi_input_count=2},
        {.opcode=VJ_CPP_OPCODE_PHI,.result=7,.result_type=VJ_CPP_SCALAR_INT,.first_phi_input=4,.phi_input_count=2},
        {.opcode=VJ_CPP_OPCODE_ADD_INT,.result=8,.result_type=VJ_CPP_SCALAR_INT,.left=7,.right=5},
        {.opcode=VJ_CPP_OPCODE_LESS_THAN_INT,.result=9,.result_type=VJ_CPP_SCALAR_BOOL,.left=8,.right=6}};
    loop.phi_inputs={{0,0},{2,3},{0,1},{2,2},{0,4},{2,8}};
    loop.blocks={{.instruction_count=5,.terminator={.kind=VJ_CPP_TERMINATOR_BRANCH,.first_block=1}},
        {.id=1,.first_instruction=5,.instruction_count=5,.terminator={.kind=VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,.value=9,.first_block=2,.second_block=3}},
        {.id=2,.first_instruction=10,.terminator={.kind=VJ_CPP_TERMINATOR_BRANCH,.first_block=1}},
        {.id=3,.first_instruction=10,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=2,.result_type=VJ_CPP_SCALAR_INT}}};
    auto source=CheckedSourceProgram::publish_tables(std::move(tables),error);assert(source);auto program=CheckedComponentProgram::freeze(source,4096,error);assert(program);
    const auto& backedge=program->functions()[3].roots.blocks[1].incoming.at(2);assert(backedge[2]&&backedge[3]&&backedge[8]);
    auto context=std::make_shared<int>(0);auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{1,2,context,+[](void* context,const CheckedValueLayouts&,std::uint32_t,VjValue,std::string&){if(*static_cast<int*>(context)<0)throw 1;return true;}});
    ComponentJobFrames job(program->shapes(),refs,4096,128);auto root=job.push(program->functions()[0].executable->frame,error);assert(root);
    auto foreign_program=CheckedComponentProgram::freeze(source,4096,error);assert(foreign_program);assert(!job.bind_execution(*root,foreign_program,0,error));
#ifdef VJ_TEST_JOB_BASELINE
    auto code=ComponentBaselineCode::compile(program,error);assert(code);
    auto foreign_code=ComponentBaselineCode::compile(foreign_program,error);assert(foreign_code);
    assert(!job.bind_execution(*root,program,0,error,foreign_code));
    assert(job.bind_execution(*root,program,0,error,code));
#else
    assert(job.bind_execution(*root,program,0,error));
#endif
assert(!job.bind_execution(*root,program,0,error));
    auto site=program->direct_sites()[0].site;assert(!job.enter_call(*root,site,error));
    allocation_disabled=true;auto step=job.advance(*root,1,error);allocation_disabled=false;assert(step&&step->action==ComponentJobFrames::Action::Yield);assert(!job.publish(*root,0,std::array<std::uint64_t,1>{99},error));
    step=job.advance(*root,8,error);assert(step&&step->action==ComponentJobFrames::Action::ManagedCall);
    auto callee=job.enter_call(*root,site,error);assert(callee);assert(!job.finish_call(*callee,0,error));
    assert(!job.advance(*root,1,error));step=job.advance(*callee,8,error);assert(step&&step->action==ComponentJobFrames::Action::Return);
    assert(!job.publish(*callee,0,std::array<std::uint64_t,1>{99},error));assert(!job.finish_call(*callee,1,error));assert(job.finish_call(*callee,0,error));
    step=job.advance(*root,8,error);assert(step&&step->action==ComponentJobFrames::Action::Return);
    assert(job.with_value(*root,2,[](auto words){return words[0]==41;},error));assert(!job.advance(*root,1,error));assert(job.pop(*root,error));
    root=job.push(program->functions()[2].executable->frame,error);assert(root);
#ifdef VJ_TEST_JOB_BASELINE
    auto another_code=ComponentBaselineCode::compile(program,error);assert(another_code);
    assert(!job.bind_execution(*root,program,2,error,another_code));
#endif
    assert(job.bind_execution(*root,program,2,error));
    for(int i=0;i<8;++i){allocation_disabled=true;step=job.advance(*root,1,error);allocation_disabled=false;assert(step);if(step->action==ComponentJobFrames::Action::Return)break;assert(step->action==ComponentJobFrames::Action::Yield);}
    assert(step&&step->action==ComponentJobFrames::Action::Return);assert(job.with_value(*root,3,[](auto words){return words[0]==10;},error));assert(job.pop(*root,error));
    root=job.push(program->functions()[3].executable->frame,error);assert(root&&job.bind_execution(*root,program,3,error));
    for(int i=0;i<32;++i){{ComponentJobFrames::CollectionLease lease(job);}
        allocation_disabled=true;step=job.advance(*root,1,error);allocation_disabled=false;assert(step);if(step->action==ComponentJobFrames::Action::Return)break;}
    assert(step&&step->action==ComponentJobFrames::Action::Return);assert(job.with_value(*root,2,[](auto words){return words[0]==20;},error));assert(!job.with_value(*root,3,[](auto){return true;},error));assert(job.pop(*root,error));
    root=job.push(program->functions()[0].executable->frame,error);assert(root&&job.bind_execution(*root,program,0,error));
    assert(job.advance(*root,1,error));*context=-1;bool threw=false;try{(void)job.advance(*root,1,error);}catch(int){threw=true;}*context=0;
    assert(threw&&!job.advance(*root,1,error));assert(job.pop(*root,error));
    root=job.push(program->functions()[0].executable->frame,error);assert(root&&job.bind_execution(*root,program,0,error));step=job.advance(*root,8,error);assert(step&&step->action==ComponentJobFrames::Action::ManagedCall);
    callee=job.enter_call(*root,site,error);assert(callee&&job.cancel_call(*callee,error));assert(!job.advance(*root,1,error));assert(job.pop(*root,error));
    root=job.push(program->functions()[1].executable->frame,error);assert(root&&job.bind_execution(*root,program,1,error));
    assert(!job.advance(*root,1,error));assert(!job.advance(*root,1,error));assert(job.pop(*root,error));

}
