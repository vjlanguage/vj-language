#include "vj/component_job_frames.hpp"
#include "vj/value_store.hpp"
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
static CheckedTypeNode node(IRTypeKind kind,std::vector<std::uint32_t> children={}){CheckedTypeNode n;n.kind=kind;n.children=std::move(children);return n;}
int main(){
    std::string error;auto graph=CheckedTypeGraph::admit_owned({node(IR_TYPE_STRING),node(IR_TYPE_FUNCTION,{0,0})},{1},error);assert(graph);
    CheckedProgramTables tables;tables.function_signatures_={*graph->identity(1)};tables.function_results_={*graph->identity(0)};tables.checked_types_=std::move(*graph);tables.function_names_={"identity"};tables.functions_.resize(1);
    auto& body=tables.functions_[0];body.descriptor.value_count=1;body.descriptor.local_count=1;body.descriptor.result_type=VJ_CPP_SCALAR_STRING;body.parameters={{0,VJ_CPP_SCALAR_STRING,0}};
    body.blocks={{.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_STRING}}};
    tables.function_signatures_.push_back(tables.function_signatures_[0]);tables.function_results_.push_back(tables.function_results_[0]);tables.function_names_.push_back("caller");tables.functions_.resize(2);
    auto& caller=tables.functions_[1];caller.descriptor.value_count=3;caller.descriptor.local_count=1;caller.descriptor.result_type=VJ_CPP_SCALAR_STRING;caller.parameters={{0,VJ_CPP_SCALAR_STRING,0}};
    caller.instructions={{.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=1,.result_type=VJ_CPP_SCALAR_FUNCTION},
        {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=2,.result_type=VJ_CPP_SCALAR_STRING,.left=1,.call_argument_count=1}};
    caller.call_arguments={{0}};caller.blocks={{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=2,.result_type=VJ_CPP_SCALAR_STRING}}};
    auto source=CheckedSourceProgram::publish_tables(std::move(tables),error);assert(source);auto program=CheckedComponentProgram::freeze(source,4096,error);assert(program);
    assert(program->ensure_function_plan(0,error));
    assert(program->ensure_function_plan(1,error));
    auto store=std::make_shared<ValueStore>();auto live=store->make_string("live",error),dead=store->make_string("dead",error);assert(live&&dead);
    auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{store->arena_id(),2,store,+[](void* context,const CheckedValueLayouts&,std::uint32_t,VjValue v,std::string& e){return v.tag==VJ_VALUE_FUNCTION_ID || static_cast<ValueStore*>(context)->string_view(v,e).has_value();}});
    ComponentJobFrames job(program->shapes(),refs,4096,128);auto frame=job.push(program->functions()[0].executable->frame,error);assert(frame);
    const std::uint64_t live_words[]{live->payload};assert(job.publish(*frame,0,live_words,error));
#ifdef VJ_TEST_JOB_BASELINE
    auto code=ComponentBaselineCode::compile(program,error);assert(code);
    assert(job.bind_execution(*frame,program,0,error,code));
#else
    assert(job.bind_execution(*frame,program,0,error));
#endif

    auto roots=job.root_source();
    auto collect=[&]{
        ComponentJobFrames::CollectionLease lease(job);
        std::vector<VjValue> reachable;
        reachable.reserve(16);
        assert(store->trace_root_sources(&roots,reachable,error));
        assert(store->prepare_collection(error));
        assert(store->sweep_traced(reachable));
    };
    collect();assert(store->string_view(*live,error));assert(!store->string_view(*dead,error));
    auto step=job.advance(*frame,1,error);assert(step&&step->action==ComponentJobFrames::Action::Return);collect();assert(store->string_view(*live,error));
    assert(job.pop(*frame,error));collect();assert(!store->string_view(*live,error));
}
