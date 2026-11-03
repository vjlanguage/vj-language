#include "vj/component_job_frames.hpp"
#include "vj/component_collection.hpp"
#include <cassert>
#include <cstdlib>
#include <new>
using namespace vj::engine::cpp;
static bool allocation_disabled=false;
void* operator new(std::size_t n){if(allocation_disabled)throw std::bad_alloc{};if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc{};}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void* p)noexcept{std::free(p);}
void operator delete[](void* p)noexcept{std::free(p);}
void operator delete(void* p,std::size_t)noexcept{std::free(p);}
void operator delete[](void* p,std::size_t)noexcept{std::free(p);}
static CheckedTypeNode node(IRTypeKind kind,std::vector<unsigned> children={}){CheckedTypeNode n;n.kind=kind;n.children.assign(children.begin(), children.end());return n;}
static std::shared_ptr<const CheckedComponentProgram> program(bool loop=false){
    std::string error;auto record=node(IR_TYPE_STRUCT,{8,0});record.field_names={"number","text"};auto graph=CheckedTypeGraph::admit_owned({node(IR_TYPE_STRING),node(IR_TYPE_VOID),node(IR_TYPE_TASK,{0}),node(IR_TYPE_TASK,{1}),node(IR_TYPE_FUNCTION,{1}),node(IR_TYPE_FUNCTION,{2,2}),node(IR_TYPE_FUNCTION,{3,3}),record,node(IR_TYPE_I64),node(IR_TYPE_TASK,{7}),node(IR_TYPE_FUNCTION,{9,9})},{4,5,6,10},error);assert(graph);
    const auto stringWord=*graph->identity(0),voidWord=*graph->identity(1),recordWord=*graph->identity(7);
    CheckedProgramTables t;t.function_signatures_={*graph->identity(4),*graph->identity(5),*graph->identity(6),*graph->identity(10)};t.function_results_={voidWord,stringWord,voidWord,recordWord};t.checked_types_=std::move(*graph);t.function_names_={"entry","awaitString","awaitVoid","awaitRecord"};t.functions_.resize(4);
    t.functions_[0].descriptor.result_type=VJ_CPP_SCALAR_VOID;t.functions_[0].blocks={{.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID}}};
    for(unsigned f=1;f<=3;++f){auto& b=t.functions_[f];const bool nothing=f==2;const auto scalar=nothing?VJ_CPP_SCALAR_VOID:f==3?VJ_CPP_SCALAR_HANDLE:VJ_CPP_SCALAR_STRING;
        b.descriptor.value_count=nothing?1:2;b.descriptor.local_count=1;b.descriptor.result_type=scalar;b.descriptor.asynchronous=1;b.parameters={{0,VJ_CPP_SCALAR_TASK,0}};
        b.instructions={{.opcode=VJ_CPP_OPCODE_RESUME_VALUE,.result=nothing?UINT32_MAX:1u,.result_type=scalar}};
        b.blocks={{.terminator={.kind=VJ_CPP_TERMINATOR_SUSPEND,.value=0,.first_block=1,.result_type=scalar,.result_type_index=nothing?voidWord:f==3?recordWord:stringWord}},
            {.id=1,.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=nothing?UINT32_MAX:1u,.result_type=scalar}}};
    }
    if(loop)t.functions_[1].blocks[1].terminator={.kind=VJ_CPP_TERMINATOR_BRANCH,.first_block=0};
    auto source=CheckedSourceProgram::publish_tables(std::move(t),error);assert(source);auto p=CheckedComponentProgram::freeze(source,4096,error);assert(p);return p;
}
struct Context {
    std::shared_ptr<ComponentHeap> heap;std::shared_ptr<ComponentTaskStore> tasks;
    static bool validate(void* raw,const CheckedValueLayouts& shapes,unsigned shape,VjValue value,std::string& error){auto& c=*static_cast<Context*>(raw);if(c.heap->shapes().get()!=&shapes)return false;return shapes.graph().nodes()[shape].kind==IR_TYPE_TASK?c.tasks->validate(shape,value,error):c.heap->validate(shape,value,error);}
};
static void run(unsigned outcome,bool nothing,bool multiword=false,bool repeat=false,bool produce=false,bool result_oom=false){
    auto p=program(repeat);std::string error;auto tasks=ComponentTaskStore::create(p->shapes(),16,error);assert(tasks);auto heap=std::make_shared<ComponentHeap>(p->shapes(),16,4096);
    auto context=std::make_shared<Context>(Context{heap,tasks});auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{heap->arena_id(),tasks->arena_id(),context,Context::validate});assert(heap->bind_references(refs,error) && tasks->bind_references(refs,error));auto roots=std::make_shared<ConstructionRoots>(refs);
    const auto word=[&](unsigned shape){return *p->shapes()->graph().identity(shape);};auto publication=tasks->pending(word(multiword?9:nothing?3:2),error);assert(publication);
    ComponentReadyQueue queue;ComponentJobFrames job(p->shapes(),refs,4096,128);const unsigned function=multiword?3:nothing?2:1;auto frame=job.push(p->functions()[function].executable->frame,error);assert(frame);const std::uint64_t parameter[]{publication->task.payload};assert(job.publish(*frame,0,parameter,error));
#ifdef VJ_TEST_JOB_BASELINE
    auto code=ComponentBaselineCode::compile(p,error);assert(code);assert(job.bind_execution(*frame,p,function,error,code));
#else
    assert(job.bind_execution(*frame,p,function,error));
#endif
    assert(job.bind_tasks(tasks,error));assert(!job.bind_tasks(tasks,error));
    VjValue producedTask{};
    if(produce){auto output=tasks->pending(word(multiword?9:nothing?3:2),error);assert(output);producedTask=output->task;
        assert(!output->resolver->belongs_to(*tasks,publication->task));
        assert(job.bind_producer(*frame,std::move(*output),roots,error));assert(!job.bind_producer(*frame,std::move(*output),roots,error));assert(!job.complete_producer(*frame,error));
    }
assert(!job.issue_await(*frame,queue,error));auto boundary=job.advance(*frame,32,error);assert(boundary && boundary->action==ComponentJobFrames::Action::Await);
    auto notification=job.issue_await(*frame,queue,error,{17,3,91});assert(notification);
    assert(notification->route().domain==17 && notification->route().slot==3 && notification->route().generation==91);
    assert(!job.issue_await(*frame,queue,error));assert(!queue.pop(error));assert(!job.complete_await(*frame,notification,error));
    if(outcome==3){assert(job.cancel_await(*frame,error));assert(!job.cancel_await(*frame,error));assert(job.pop(*frame,error));}
    std::optional<VjValue> text;
    if(outcome==1)assert(publication->resolver->reject("controlled rejection",error));
    else if(outcome==2)assert(publication->resolver->cancel(error));
    else{auto result=ValueConstruction::create(p->shapes(),roots,word(multiword?7:nothing?1:0),error);assert(result);
        if(nothing)assert(result->write({},std::span<const std::uint64_t>{},error));
        else{text=heap->make_string(word(0),"awaited result",error);assert(text);if(multiword){const std::uint64_t words[]{42,text->payload};assert(result->write({},words,error));}else{const std::uint64_t words[]{text->payload};assert(result->write({},words,error));}}
        assert(publication->resolver->fulfill(*result,error));
    }
    if(outcome==3){if(produce)assert(tasks->state(producedTask,error)==ComponentTaskStore::State::Cancelled);assert(!queue.pop(error));assert(!job.complete_await(*frame,notification,error));return;}
    auto ready=queue.pop(error);assert(ready.get()==notification.get());auto globals=roots->root_source();auto all=job.root_source(&globals);
    {ComponentJobFrames::CollectionLease lease(job);auto frozen=ConstructionRoots::freeze(roots,error);assert(frozen && ComponentCollector::collect(*heap,tasks.get(),&all,error));}
    if(outcome){assert(!job.complete_await(*frame,ready,error));assert(error==(outcome==1?"controlled rejection":"awaited Task was cancelled"));std::string diagnostic=error;assert(!job.advance(*frame,32,error));
        if(produce){allocation_disabled=true;assert(job.reject_failed_producer(*frame,std::move(diagnostic),error));allocation_disabled=false;
            assert(tasks->state(producedTask,error)==ComponentTaskStore::State::Rejected && tasks->failure_kind(producedTask,error)==ComponentTaskStore::FailureKind::Execution);
            assert(tasks->diagnostic(producedTask,error)==(outcome==1?"controlled rejection":"awaited Task was cancelled"));}
        assert(job.pop(*frame,error));return;}
    allocation_disabled=true;const bool completed=job.complete_await(*frame,ready,error);allocation_disabled=false;assert(completed);assert(!job.complete_await(*frame,ready,error));
    {ComponentJobFrames::CollectionLease lease(job);auto frozen=ConstructionRoots::freeze(roots,error);assert(frozen && ComponentCollector::collect(*heap,tasks.get(),&all,error));}
    if(repeat){
        assert(tasks->state(publication->task,error)==ComponentTaskStore::State::Fulfilled);
        boundary=job.advance(*frame,32,error);assert(boundary && boundary->action==ComponentJobFrames::Action::Await);
        auto second=job.issue_await(*frame,queue,error);assert(second && second.get()!=ready.get());assert(!job.complete_await(*frame,ready,error));
        auto next=queue.pop(error);assert(next.get()==second.get());assert(job.complete_await(*frame,next,error));assert(!job.complete_await(*frame,next,error));
        boundary=job.advance(*frame,32,error);assert(boundary && boundary->action==ComponentJobFrames::Action::Await);
        assert(job.issue_await(*frame,queue,error));assert(job.cancel_await(*frame,error));assert(job.pop(*frame,error));return;
    }
    assert(!tasks->state(publication->task,error));
    boundary=job.advance(*frame,32,error);assert(boundary && boundary->action==ComponentJobFrames::Action::Return && boundary->result.has_value()==!nothing);
    {ComponentJobFrames::CollectionLease lease(job);auto frozen=ConstructionRoots::freeze(roots,error);assert(frozen && ComponentCollector::collect(*heap,tasks.get(),&all,error));}
    if(produce)assert(tasks->state(producedTask,error)==ComponentTaskStore::State::Pending);
    if(text)assert(job.with_value(*frame,*boundary->result,[&](auto words){return heap->string({VJ_VALUE_HEAP_HANDLE,heap->arena_id(),words[multiword?1:0]},error)=="awaited result" && (!multiword || words[0]==42);},error));
    if(result_oom){assert(produce);allocation_disabled=true;bool threw=false;try{(void)job.complete_producer(*frame,error);}catch(const std::bad_alloc&){threw=true;}
        assert(threw && job.reject_failed_producer_out_of_memory(*frame,error));
        assert(tasks->state(producedTask,error)==ComponentTaskStore::State::Rejected && tasks->failure_kind(producedTask,error)==ComponentTaskStore::FailureKind::OutOfMemory);allocation_disabled=false;
        assert(job.pop(*frame,error));const RootSource consumer{&globals,&producedTask,[](const void* raw,RootSink sink,void* context,std::string& detail){return sink(context,std::span(static_cast<const VjValue*>(raw),1),detail);}};
        auto frozen=ConstructionRoots::freeze(roots,error);assert(frozen && ComponentCollector::collect(*heap,tasks.get(),&consumer,error));frozen.reset();
        assert(tasks->state(producedTask,error)==ComponentTaskStore::State::Rejected);if(text)assert(!heap->string(*text,error));return;
    }
    if(produce){assert(job.complete_producer(*frame,error));assert(!job.complete_producer(*frame,error));
        {ComponentJobFrames::CollectionLease lease(job);auto frozen=ConstructionRoots::freeze(roots,error);assert(frozen && ComponentCollector::collect(*heap,tasks.get(),&all,error));}
        assert(tasks->state(producedTask,error)==ComponentTaskStore::State::Fulfilled);
    }
    assert(job.pop(*frame,error));
    if(produce){const RootSource consumer{&globals,&producedTask,[](const void* context,RootSink sink,void* sink_context,std::string& detail){return sink(sink_context,std::span(static_cast<const VjValue*>(context),1),detail);}};
        auto frozen=ConstructionRoots::freeze(roots,error);assert(frozen && ComponentCollector::collect(*heap,tasks.get(),&consumer,error));frozen.reset();
        assert(tasks->state(producedTask,error)==ComponentTaskStore::State::Fulfilled);
        assert(tasks->borrow_result(producedTask,[&](auto words,std::string& detail){if(nothing)return words.empty();return heap->string({VJ_VALUE_HEAP_HANDLE,heap->arena_id(),words[multiword?1:0]},detail)=="awaited result" && (!multiword || words[0]==42);},error));
    }
}
int main(){for(bool nothing:{false,true})for(unsigned outcome=0;outcome<4;++outcome)run(outcome,nothing);for(unsigned outcome=0;outcome<4;++outcome)run(outcome,false,true);run(0,false,false,true);for(bool nothing:{false,true})for(unsigned outcome=0;outcome<4;++outcome)run(outcome,nothing,false,false,true);for(unsigned outcome=0;outcome<4;++outcome)run(outcome,false,true,false,true);run(0,false,false,false,true,true);run(0,true,false,false,true,true);run(0,false,true,false,true,true);}
