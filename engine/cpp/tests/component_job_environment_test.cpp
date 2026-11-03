#include "vj/component_job_scheduler.hpp"
#include "vj/component_collection.hpp"
#include "support/require.hpp"
#include <atomic>
#include <cstdlib>
#include <new>
#include <iostream>
using namespace vj::engine::cpp;
static std::atomic<bool> deny_allocation{false};
static std::atomic<long> allocation_budget{-1};
static std::atomic<unsigned> allocation_count{0};
static std::atomic<bool> count_allocations{false};
void* operator new(std::size_t size){if(deny_allocation)throw std::bad_alloc{};if(count_allocations)++allocation_count;if(allocation_budget>=0&&allocation_budget.fetch_sub(1)==0)throw std::bad_alloc{};if(auto* p=std::malloc(size?size:1))return p;throw std::bad_alloc{};}
void* operator new[](std::size_t size){return ::operator new(size);}
void operator delete(void* p)noexcept{std::free(p);}
void operator delete[](void* p)noexcept{std::free(p);}
void operator delete(void* p,std::size_t)noexcept{std::free(p);}
void operator delete[](void* p,std::size_t)noexcept{std::free(p);}
static CheckedTypeNode node(IRTypeKind kind,std::vector<std::uint32_t> children={}){
    CheckedTypeNode n;n.kind=kind;n.children.assign(children.begin(), children.end());
    if(kind==IR_TYPE_STRUCT)n.field_names={"count"};return n;
}
static std::shared_ptr<const CheckedComponentProgram> program(bool creation_only=false,bool copied=false,bool two=false,bool invoke=false,bool asynchronous=false,bool scheduled=false){
    std::string error;auto graph=CheckedTypeGraph::admit_owned({node(IR_TYPE_I64),node(IR_TYPE_STRUCT,{0}),node(IR_TYPE_FUNCTION,{0,1,1}),node(IR_TYPE_FUNCTION,{0}),node(IR_TYPE_TASK,{0}),node(IR_TYPE_FUNCTION,{4}),node(IR_TYPE_FUNCTION,{4,1,1})},{2,3,5,6},error);VJ_TEST_REQUIRE(graph);
    CheckedProgramTables t;t.checked_types_=std::move(*graph);const auto word=[&](unsigned i){return *t.checked_types_.identity(i);};
    t.function_names_={"sharedEntry","capturedValue"};t.function_signatures_={word(2),word(3)};t.function_results_={word(0),word(0)};t.functions_.resize(2);
    t.captures_={{.source_local_slot=0,.target_local_slot=0,.scalar_type=VJ_CPP_SCALAR_HANDLE,.mode=VJ_CPP_CAPTURE_SHARED_CELL}};t.capture_types_={word(1)};
    auto& b=t.functions_[0];b.descriptor.value_count=6;b.descriptor.local_count=2;b.descriptor.result_type=VJ_CPP_SCALAR_INT;b.parameters={{0,VJ_CPP_SCALAR_HANDLE,0},{1,VJ_CPP_SCALAR_HANDLE,1}};
    b.instructions={{.opcode=VJ_CPP_OPCODE_LOAD_LOCAL,.result=2,.result_type=VJ_CPP_SCALAR_HANDLE,.local_slot=0},
        {.opcode=VJ_CPP_OPCODE_STORE_LOCAL,.result=UINT32_MAX,.result_type=VJ_CPP_SCALAR_HANDLE,.left=1,.local_slot=0},
        {.opcode=VJ_CPP_OPCODE_STORE_LOCAL,.result=UINT32_MAX,.result_type=VJ_CPP_SCALAR_HANDLE,.left=0,.local_slot=0},
        {.opcode=VJ_CPP_OPCODE_LOAD_LOCAL,.result=3,.result_type=VJ_CPP_SCALAR_HANDLE,.local_slot=0},
        {.opcode=VJ_CPP_OPCODE_MAKE_CLOSURE,.result=4,.result_type=VJ_CPP_SCALAR_FUNCTION,.target_function=1,.reserved2=1},
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=5,.result_type=VJ_CPP_SCALAR_INT,.immediate=42}};
    b.blocks={{.instruction_count=6,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=5,.result_type=VJ_CPP_SCALAR_INT}}};
    auto& c=t.functions_[1];c.descriptor.value_count=2;c.descriptor.local_count=1;c.descriptor.result_type=VJ_CPP_SCALAR_INT;
    c.instructions={{.opcode=VJ_CPP_OPCODE_LOAD_LOCAL,.result=0,.result_type=VJ_CPP_SCALAR_HANDLE,.local_slot=0},{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=1,.result_type=VJ_CPP_SCALAR_INT,.immediate=42}};
    c.blocks={{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=1,.result_type=VJ_CPP_SCALAR_INT}}};
    if(creation_only){
        t.captures_[0].mode=copied?VJ_CPP_CAPTURE_VALUE:VJ_CPP_CAPTURE_SHARED_CELL;
        if(two){auto second=t.captures_[0];second.source_local_slot=1;second.target_local_slot=1;t.captures_.push_back(second);t.capture_types_.push_back(word(1));c.descriptor.local_count=2;c.descriptor.value_count=3;
            c.instructions.push_back({.opcode=VJ_CPP_OPCODE_LOAD_LOCAL,.result=2,.result_type=VJ_CPP_SCALAR_HANDLE,.local_slot=1});c.blocks[0].instruction_count=3;}
        b.instructions={b.instructions[4],b.instructions[5]};b.instructions[0].reserved2=two?2:1;
        b.descriptor.value_count=4;b.instructions[0].result=2;b.instructions[1].result=3;b.blocks[0].terminator.value=3;
        b.blocks[0].instruction_count=2;
        if(invoke)b.instructions[1]={.opcode=VJ_CPP_OPCODE_CALL_INDIRECT,.result=3,.result_type=VJ_CPP_SCALAR_INT,.left=2};
    }
    if(asynchronous){
        t.function_signatures_[1]=word(5);c.descriptor.asynchronous=1;
        b.descriptor.value_count=5;b.instructions[1].result_type=VJ_CPP_SCALAR_TASK;
        b.instructions.push_back({.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=4,.result_type=VJ_CPP_SCALAR_INT,.immediate=7});
        b.blocks[0].instruction_count=3;b.blocks[0].terminator.value=4;
    }
    if(scheduled){
        t.function_signatures_[0]=word(6);b.descriptor.asynchronous=1;
        t.function_names_.push_back("scheduledEntry");t.function_signatures_.push_back(word(2));t.function_results_.push_back(word(0));t.functions_.resize(3);
        auto& host=t.functions_[2];host.descriptor.value_count=5;host.descriptor.local_count=2;host.descriptor.result_type=VJ_CPP_SCALAR_INT;
        host.parameters={{0,VJ_CPP_SCALAR_HANDLE,0},{1,VJ_CPP_SCALAR_HANDLE,1}};
        host.instructions={{.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=2,.result_type=VJ_CPP_SCALAR_FUNCTION,.immediate=0,.target_function=0},
            {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=3,.result_type=VJ_CPP_SCALAR_TASK,.left=2,.target_function=0,.call_argument_count=2},
            {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=4,.result_type=VJ_CPP_SCALAR_INT,.immediate=7}};
        host.call_arguments={{0},{1}};host.blocks={{.instruction_count=3,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=4,.result_type=VJ_CPP_SCALAR_INT}}};
    }
    auto source=CheckedSourceProgram::publish_tables(std::move(t),error);if(!source)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(source);
    auto result=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(result);return result;
}
struct Domain{
    std::shared_ptr<ComponentHeap> heap;
    std::shared_ptr<ComponentEnvironmentStore> environments;
    bool reject_callable=false;
    static bool validate(void* raw,const CheckedValueLayouts& shapes,std::uint32_t shape,VjValue value,std::string& error){
        auto& d=*static_cast<Domain*>(raw);
        if(shapes.graph().nodes()[shape].kind==IR_TYPE_FUNCTION){
            if(d.reject_callable){error="injected callable authority rejection";return false;}
            if(ComponentEnvironmentStore::is_closure(value.payload))return d.environments->validate_callable(shape,value,error);
            const auto& p=*d.environments->program();
            return value.tag==VJ_VALUE_FUNCTION_ID&&value.auxiliary==d.heap->arena_id()&&value.payload<p.functions().size()&&
                !p.functions()[value.payload].closure_code&&shapes.graph().identity(shape)==std::optional(p.functions()[value.payload].signature);
        }
        return d.heap->validate(shape,value,error);
    }
};
static void run(bool exhausted){
    auto p=program();std::string error;error.reserve(1024);VJ_TEST_REQUIRE(p->ensure_function_plan(0,error));auto d=std::make_shared<Domain>();d->heap=std::make_shared<ComponentHeap>(p->shapes(),32,4096);
    auto tasks=ComponentTaskStore::create(p->shapes(),32,error);VJ_TEST_REQUIRE(tasks);
    auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{d->heap->arena_id(),tasks->arena_id(),d,Domain::validate});
    auto roots=std::make_shared<ConstructionRoots>(refs);VJ_TEST_REQUIRE(d->heap->bind_references(refs,error)&&tasks->bind_references(refs,error));
    auto env=ComponentEnvironmentStore::create(p,exhausted?1:16,error);VJ_TEST_REQUIRE(env&&env->bind(refs,roots,error));
    d->environments=env;
    if(exhausted)VJ_TEST_REQUIRE(env->cell(*p->shapes()->graph().identity(0),error));
    ComponentJobFrames job(p->shapes(),refs,4096,128);auto frame=job.push(p->functions()[0].executable->frame,error);VJ_TEST_REQUIRE(frame);
    const std::uint64_t initial[]{42},replacement[]{99};const auto local=p->functions()[0].local_base;
    VJ_TEST_REQUIRE(job.publish(*frame,0,initial,error)&&job.publish(*frame,1,replacement,error)&&job.publish(*frame,local,initial,error)&&job.publish(*frame,local+1,replacement,error));VJ_TEST_REQUIRE(job.bind_execution(*frame,p,0,error));
    auto foreign=std::make_shared<ConstructionRoots>(refs);VJ_TEST_REQUIRE(!job.bind_environments(env,foreign,error));VJ_TEST_REQUIRE(job.bind_environments(env,roots,error));
    auto first=job.advance(*frame,10,error);VJ_TEST_REQUIRE(first&&first->action==ComponentJobFrames::Action::Effect&&first->instruction==0);
    if(exhausted){
        deny_allocation=true;VJ_TEST_REQUIRE(!job.complete_shared_local(*frame,error));deny_allocation=false;
        VJ_TEST_REQUIRE(job.with_value(*frame,local,[](auto words){return words.size()==1&&words[0]==42;},error));
        VJ_TEST_REQUIRE(!job.advance(*frame,10,error));VJ_TEST_REQUIRE(job.pop(*frame,error));return;
    }
    VJ_TEST_REQUIRE(job.complete_shared_local(*frame,error));
    VJ_TEST_REQUIRE(job.with_value(*frame,2,[](auto words){return words.size()==1&&words[0]==42;},error));
    auto source=job.root_source();std::vector<VjValue> before;VJ_TEST_REQUIRE(materialize_root_sources(&source,before,error)&&before.size()==1);
    for(unsigned i=1;i<4;++i){auto boundary=job.advance(*frame,10,error);VJ_TEST_REQUIRE(boundary&&boundary->instruction==i);
        deny_allocation=true;VJ_TEST_REQUIRE(job.complete_shared_local(*frame,error));
        VJ_TEST_REQUIRE(env->borrow_cell(before[0],[&](auto words,auto&){return words.size()==1&&words[0]==(i==1?99u:42u);},error));deny_allocation=false;
    }
    VJ_TEST_REQUIRE(job.with_value(*frame,3,[](auto words){return words.size()==1&&words[0]==42;},error));
    VJ_TEST_REQUIRE(!job.with_value(*frame,local,[](auto){return true;},error));
    std::vector<VjValue> after;VJ_TEST_REQUIRE(materialize_root_sources(&source,after,error)&&after.size()==1&&after[0].payload==before[0].payload);
    auto closure_boundary=job.advance(*frame,10,error);VJ_TEST_REQUIRE(closure_boundary&&closure_boundary->instruction==4);
    VJ_TEST_REQUIRE(job.complete_closure(*frame,error));
    VJ_TEST_REQUIRE(job.with_value(*frame,4,[&](auto words){
        VJ_TEST_REQUIRE(words.size()==1);const VjValue closure{VJ_VALUE_FUNCTION_ID,refs->value_arena,words[0]};
        return env->borrow_closure(closure,[&](const auto&,const auto& captures,auto&){return captures.size()==1&&captures[0].cell.payload==before[0].payload;},error);
    },error));
    {ComponentJobFrames::CollectionLease lease(job);auto frozen=ConstructionRoots::freeze(roots,error);VJ_TEST_REQUIRE(frozen&&ComponentCollector::collect(*d->heap,tasks.get(),&source,error,env.get()));}
    VJ_TEST_REQUIRE(env->validate_cell(after[0],*p->shapes()->graph().identity(1),error));VJ_TEST_REQUIRE(job.pop(*frame,error));
    auto base=roots->root_source();{auto frozen=ConstructionRoots::freeze(roots,error);VJ_TEST_REQUIRE(frozen&&ComponentCollector::collect(*d->heap,tasks.get(),&base,error,env.get()));}
    VJ_TEST_REQUIRE(!env->validate_cell(after[0],*p->shapes()->graph().identity(1),error));
}
static unsigned creation(bool copied,long fail_at=-1,bool* partial_failure=nullptr){
    auto p=program(true,copied,true);std::string error;error.reserve(1024);VJ_TEST_REQUIRE(p->ensure_function_plan(0,error));auto d=std::make_shared<Domain>();
    d->heap=std::make_shared<ComponentHeap>(p->shapes(),32,4096);auto tasks=ComponentTaskStore::create(p->shapes(),32,error);VJ_TEST_REQUIRE(tasks);
    auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{d->heap->arena_id(),tasks->arena_id(),d,Domain::validate});
    auto roots=std::make_shared<ConstructionRoots>(refs);VJ_TEST_REQUIRE(d->heap->bind_references(refs,error)&&tasks->bind_references(refs,error));
    auto env=ComponentEnvironmentStore::create(p,16,error);VJ_TEST_REQUIRE(env&&env->bind(refs,roots,error));d->environments=env;
    ComponentJobFrames job(p->shapes(),refs,4096,128);auto frame=job.push(p->functions()[0].executable->frame,error);VJ_TEST_REQUIRE(frame);
    const auto local=p->functions()[0].local_base;const std::uint64_t first[]{42},second[]{99};
    VJ_TEST_REQUIRE(job.publish(*frame,0,first,error)&&job.publish(*frame,1,second,error)&&job.publish(*frame,local,first,error)&&job.publish(*frame,local+1,second,error));
    VJ_TEST_REQUIRE(job.bind_execution(*frame,p,0,error)&&job.bind_environments(env,roots,error));
    auto boundary=job.advance(*frame,10,error);VJ_TEST_REQUIRE(boundary&&boundary->instruction==0&&boundary->action==ComponentJobFrames::Action::Effect);
    allocation_count=0;allocation_budget=fail_at;count_allocations=true;bool completed=false,threw=false;
    try{completed=job.complete_closure(*frame,error);}catch(const std::bad_alloc&){threw=true;}
    count_allocations=false;allocation_budget=-1;const auto count=allocation_count.load();
    if(fail_at>=0){VJ_TEST_REQUIRE(threw&&!completed);VJ_TEST_REQUIRE(!job.advance(*frame,10,error));VJ_TEST_REQUIRE(!job.with_value(*frame,2,[](auto){return true;},error));}
    else VJ_TEST_REQUIRE(completed&&!threw);
    std::optional<VjValue> closure;
    if(completed){VJ_TEST_REQUIRE(job.with_value(*frame,2,[&](auto words){closure=VjValue{VJ_VALUE_FUNCTION_ID,refs->value_arena,words[0]};return true;},error));
        VJ_TEST_REQUIRE(env->borrow_closure(*closure,[&](const auto&,const auto& captures,auto&){
            VJ_TEST_REQUIRE(captures.size()==2);for(unsigned i=0;i<2;++i){
                if(copied){VJ_TEST_REQUIRE(captures[i].words.size()==1&&captures[i].words[0]==(i?99u:42u));}
                else VJ_TEST_REQUIRE(captures[i].cell.payload);
            }return true;
        },error));
    }
    auto source=job.root_source();std::vector<VjValue> retained;VJ_TEST_REQUIRE(materialize_root_sources(&source,retained,error));
    std::vector<VjValue> cells;for(auto value:retained)if(value.tag==VJ_VALUE_HEAP_HANDLE&&value.auxiliary==env->cell_arena())cells.push_back(value);
    if(partial_failure&&threw&&!cells.empty()&&cells.size()<2)*partial_failure=true;
    for(unsigned i=0;i<2;++i){
        if(job.with_value(*frame,local+i,[&](auto words){return words.size()==1&&words[0]==(i?99u:42u);},error))continue;
        VJ_TEST_REQUIRE(!copied&&i<cells.size());VJ_TEST_REQUIRE(env->borrow_cell(cells[i],[&](auto words,auto&){return words.size()==1&&words[0]==(i?99u:42u);},error));
    }
    {ComponentJobFrames::CollectionLease lease(job);auto frozen=ConstructionRoots::freeze(roots,error);VJ_TEST_REQUIRE(frozen&&ComponentCollector::collect(*d->heap,tasks.get(),&source,error,env.get()));}
    for(auto cell:cells)VJ_TEST_REQUIRE(env->validate_cell(cell,*p->shapes()->graph().identity(1),error));
    VJ_TEST_REQUIRE(job.pop(*frame,error));auto base=roots->root_source();
    {auto frozen=ConstructionRoots::freeze(roots,error);VJ_TEST_REQUIRE(frozen&&ComponentCollector::collect(*d->heap,tasks.get(),&base,error,env.get()));}
    for(auto cell:cells)VJ_TEST_REQUIRE(!env->validate_cell(cell,*p->shapes()->graph().identity(1),error));
    if(closure)VJ_TEST_REQUIRE(!env->validate_callable(*p->shapes()->graph().identity(3)-1,*closure,error));
    return count;
}
static unsigned invocation(bool copied,long fail_at=-1){
    auto p=program(true,copied,true,true);std::string error;error.reserve(1024);VJ_TEST_REQUIRE(p->ensure_function_plan(0,error));VJ_TEST_REQUIRE(p->ensure_function_plan(1,error));
    auto d=std::make_shared<Domain>();d->heap=std::make_shared<ComponentHeap>(p->shapes(),32,4096);
    auto tasks=ComponentTaskStore::create(p->shapes(),32,error);VJ_TEST_REQUIRE(tasks);
    auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{d->heap->arena_id(),tasks->arena_id(),d,Domain::validate});auto roots=std::make_shared<ConstructionRoots>(refs);
    VJ_TEST_REQUIRE(d->heap->bind_references(refs,error)&&tasks->bind_references(refs,error));auto env=ComponentEnvironmentStore::create(p,16,error);VJ_TEST_REQUIRE(env&&env->bind(refs,roots,error));d->environments=env;
    ComponentJobFrames job(p->shapes(),refs,4096,1);auto frame=job.push(p->functions()[0].executable->frame,error);VJ_TEST_REQUIRE(frame);const auto local=p->functions()[0].local_base;
    const std::uint64_t first[]{42},second[]{99};VJ_TEST_REQUIRE(job.publish(*frame,0,first,error)&&job.publish(*frame,1,second,error)&&job.publish(*frame,local,first,error)&&job.publish(*frame,local+1,second,error));
    VJ_TEST_REQUIRE(job.bind_execution(*frame,p,0,error)&&job.bind_environments(env,roots,error));VJ_TEST_REQUIRE(job.advance(*frame,10,error)&&job.complete_closure(*frame,error));
    auto call=job.advance(*frame,10,error);VJ_TEST_REQUIRE(call&&call->action==ComponentJobFrames::Action::IndirectCall);
    d->reject_callable=true;VJ_TEST_REQUIRE(!job.enter_indirect_call(*frame,error)&&job.depth()==1);d->reject_callable=false;
    VJ_TEST_REQUIRE(!job.with_value(*frame,3,[](auto){return true;},error));
    allocation_count=0;allocation_budget=fail_at;count_allocations=true;std::optional<ComponentJobFrames::Handle> child;bool threw=false;
    try{child=job.enter_indirect_call(*frame,error);}catch(const std::bad_alloc&){threw=true;}
    count_allocations=false;allocation_budget=-1;const auto count=allocation_count.load();
    if(fail_at>=0){VJ_TEST_REQUIRE(threw&&!child&&job.depth()==1);VJ_TEST_REQUIRE(!job.with_value(*frame,3,[](auto){return true;},error));child=job.enter_indirect_call(*frame,error);}
    if(!child)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(child&&job.depth()==2);
    VJ_TEST_REQUIRE(!job.enter_indirect_call(*frame,error));
    auto source=job.root_source();{ComponentJobFrames::CollectionLease lease(job);auto frozen=ConstructionRoots::freeze(roots,error);VJ_TEST_REQUIRE(frozen&&ComponentCollector::collect(*d->heap,tasks.get(),&source,error,env.get()));}
    auto result=job.advance(*child,10,error);VJ_TEST_REQUIRE(result);
    if(!copied){VJ_TEST_REQUIRE(result->action==ComponentJobFrames::Action::Effect&&job.complete_shared_local(*child,error));
        result=job.advance(*child,10,error);VJ_TEST_REQUIRE(result&&result->action==ComponentJobFrames::Action::Effect&&job.complete_shared_local(*child,error));result=job.advance(*child,10,error);}
    VJ_TEST_REQUIRE(result&&result->action==ComponentJobFrames::Action::Return);
    VJ_TEST_REQUIRE(job.with_value(*child,0,[](auto words){return words.size()==1&&words[0]==42;},error));
    VJ_TEST_REQUIRE(job.with_value(*child,2,[](auto words){return words.size()==1&&words[0]==99;},error));
    VJ_TEST_REQUIRE(job.finish_call(*child,result->result,error)&&job.depth()==1);
    auto parent_return=job.advance(*frame,10,error);VJ_TEST_REQUIRE(parent_return&&parent_return->action==ComponentJobFrames::Action::Return);
    VJ_TEST_REQUIRE(job.with_value(*frame,3,[](auto words){return words.size()==1&&words[0]==42;},error));VJ_TEST_REQUIRE(job.pop(*frame,error));return count;
}
static unsigned async_invocation(bool copied,long fail_at=-1){
    auto p=program(true,copied,true,true,true);std::string error;error.reserve(1024);VJ_TEST_REQUIRE(p->ensure_function_plan(0,error));VJ_TEST_REQUIRE(p->ensure_function_plan(1,error));auto d=std::make_shared<Domain>();d->heap=std::make_shared<ComponentHeap>(p->shapes(),32,4096);
    auto tasks=ComponentTaskStore::create(p->shapes(),32,error);VJ_TEST_REQUIRE(tasks);auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{d->heap->arena_id(),tasks->arena_id(),d,Domain::validate});
    auto roots=std::make_shared<ConstructionRoots>(refs);VJ_TEST_REQUIRE(d->heap->bind_references(refs,error)&&tasks->bind_references(refs,error));auto env=ComponentEnvironmentStore::create(p,16,error);VJ_TEST_REQUIRE(env&&env->bind(refs,roots,error));d->environments=env;
    ComponentJobScheduler scheduler(p,refs,roots,tasks,2,4096,128);ComponentJobFrames parent(p->shapes(),refs,4096,128);auto frame=parent.push(p->functions()[0].executable->frame,error);VJ_TEST_REQUIRE(frame);const auto local=p->functions()[0].local_base;
    const std::uint64_t first[]{42},second[]{99};VJ_TEST_REQUIRE(parent.publish(*frame,0,first,error)&&parent.publish(*frame,1,second,error)&&parent.publish(*frame,local,first,error)&&parent.publish(*frame,local+1,second,error));
    VJ_TEST_REQUIRE(parent.bind_execution(*frame,p,0,error)&&parent.bind_tasks(tasks,error)&&parent.bind_environments(env,roots,error));
    VJ_TEST_REQUIRE(parent.advance(*frame,10,error)&&parent.complete_closure(*frame,error));auto boundary=parent.advance(*frame,10,error);VJ_TEST_REQUIRE(boundary&&boundary->action==ComponentJobFrames::Action::IndirectCall);
    VJ_TEST_REQUIRE(!parent.enter_indirect_call(*frame,error));
    auto reservation=scheduler.reserve(error);VJ_TEST_REQUIRE(reservation);
    allocation_count=0;allocation_budget=fail_at;count_allocations=true;bool prepared=false,threw=false;
    try{prepared=scheduler.prepare(*reservation,parent,*frame,error);}catch(const std::bad_alloc&){threw=true;}
    count_allocations=false;allocation_budget=-1;const auto preparation_allocations=allocation_count.load();
    if(fail_at>=0){
        VJ_TEST_REQUIRE(threw&&!prepared&&parent.depth()==1);
        VJ_TEST_REQUIRE(!parent.with_value(*frame,3,[](auto){return true;},error));
        VJ_TEST_REQUIRE(scheduler.prepare(*reservation,parent,*frame,error));
    }else VJ_TEST_REQUIRE(prepared&&!threw);
    VJ_TEST_REQUIRE(!scheduler.prepare(*reservation,parent,*frame,error));
    auto global=roots->root_source();auto parent_source=parent.root_source(&global);auto scheduled=scheduler.root_source(&parent_source);
    {ComponentJobFrames::CollectionLease frozen_parent(parent);ComponentJobScheduler::CollectionLease frozen_jobs(scheduler);auto frozen=ConstructionRoots::freeze(roots,error);VJ_TEST_REQUIRE(frozen&&ComponentCollector::collect(*d->heap,tasks.get(),&scheduled,error,env.get()));}
    deny_allocation=true;auto id=scheduler.commit(*reservation,parent,error);deny_allocation=false;VJ_TEST_REQUIRE(id);
    VjValue task{VJ_VALUE_TASK_HANDLE,tasks->arena_id(),0};VJ_TEST_REQUIRE(parent.with_value(*frame,3,[&](auto words){task.payload=words[0];return true;},error));
    VJ_TEST_REQUIRE(parent.advance(*frame,10,error)&&parent.pop(*frame,error));
    auto source=scheduler.root_source(&global);{ComponentJobScheduler::CollectionLease frozen_jobs(scheduler);auto frozen=ConstructionRoots::freeze(roots,error);VJ_TEST_REQUIRE(frozen&&ComponentCollector::collect(*d->heap,tasks.get(),&source,error,env.get()));}
    VJ_TEST_REQUIRE(scheduler.pop(error));auto step=scheduler.advance(*id,32,error);if(!step)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(step&&step->boundary&&step->boundary->action==ComponentJobFrames::Action::Return);
    VJ_TEST_REQUIRE(scheduler.finish(*id,error)==ComponentTaskStore::FailureKind::None);VJ_TEST_REQUIRE(tasks->borrow_result(task,[](auto words,auto&){return words.size()==1&&words[0]==42;},error));
    return static_cast<unsigned>(preparation_allocations);
}
static void scheduled_invocation(bool copied,bool asynchronous,bool cancel=false){
    auto p=program(true,copied,true,true,asynchronous,true);std::string error;VJ_TEST_REQUIRE(p->ensure_function_plan(0,error));VJ_TEST_REQUIRE(p->ensure_function_plan(1,error));VJ_TEST_REQUIRE(p->ensure_function_plan(2,error));auto d=std::make_shared<Domain>();d->heap=std::make_shared<ComponentHeap>(p->shapes(),32,4096);
    auto tasks=ComponentTaskStore::create(p->shapes(),32,error);VJ_TEST_REQUIRE(tasks);auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{d->heap->arena_id(),tasks->arena_id(),d,Domain::validate});
    auto roots=std::make_shared<ConstructionRoots>(refs);VJ_TEST_REQUIRE(d->heap->bind_references(refs,error)&&tasks->bind_references(refs,error));auto env=ComponentEnvironmentStore::create(p,16,error);VJ_TEST_REQUIRE(env&&env->bind(refs,roots,error));d->environments=env;
    ComponentJobScheduler scheduler(p,refs,roots,tasks,3,4096,1);ComponentJobFrames parent(p->shapes(),refs,4096,1);auto frame=parent.push(p->functions()[2].executable->frame,error);VJ_TEST_REQUIRE(frame);
    const std::uint64_t first[]{42},second[]{99};VJ_TEST_REQUIRE(parent.publish(*frame,0,first,error)&&parent.publish(*frame,1,second,error));
    VJ_TEST_REQUIRE(parent.bind_execution(*frame,p,2,error)&&parent.bind_tasks(tasks,error)&&parent.bind_environments(env,roots,error));VJ_TEST_REQUIRE(parent.advance(*frame,10,error));
    auto reservation=scheduler.reserve(error);VJ_TEST_REQUIRE(reservation&&scheduler.prepare(*reservation,parent,*frame,error));auto id=scheduler.commit(*reservation,parent,error);VJ_TEST_REQUIRE(id);
    VjValue task{VJ_VALUE_TASK_HANDLE,tasks->arena_id(),0};VJ_TEST_REQUIRE(parent.with_value(*frame,3,[&](auto words){task.payload=words[0];return true;},error));VJ_TEST_REQUIRE(parent.advance(*frame,10,error)&&parent.pop(*frame,error));
    if(cancel){
        VJ_TEST_REQUIRE(scheduler.cancel(*id,error));
        VJ_TEST_REQUIRE(tasks->state(task,error)==ComponentTaskStore::State::Cancelled);
        VJ_TEST_REQUIRE(!scheduler.pop(error));
        return;
    }
    auto global=roots->root_source();const std::span<const VjValue> live(&task,1);RootSource external{&global,&live,enumerate_root_span};unsigned finished=0,iterations=0;
    while(auto next=scheduler.pop(error)){
        VJ_TEST_REQUIRE(++iterations<64);auto step=scheduler.advance(*next,1,error);if(!step)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(step&&step->failure==ComponentTaskStore::FailureKind::None&&step->boundary);
        if(step->boundary->action==ComponentJobFrames::Action::Return){VJ_TEST_REQUIRE(scheduler.finish(*next,error)==ComponentTaskStore::FailureKind::None);++finished;}
        else VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Yield);
        auto source=scheduler.root_source(&external);{ComponentJobScheduler::CollectionLease frozen_jobs(scheduler);auto frozen=ConstructionRoots::freeze(roots,error);VJ_TEST_REQUIRE(frozen&&ComponentCollector::collect(*d->heap,tasks.get(),&source,error,env.get()));}
    }
    VJ_TEST_REQUIRE(error.empty()&&finished==(asynchronous?2u:1u));VJ_TEST_REQUIRE(tasks->borrow_result(task,[&](auto words,auto&){return words.size()==1&&words[0]==(asynchronous?7u:42u);},error));
}
int main(){
    for(bool copied:{false,true})for(bool asynchronous:{false,true})scheduled_invocation(copied,asynchronous);
    scheduled_invocation(false,true,true);scheduled_invocation(true,true,true);
    const auto shared_async_allocations=async_invocation(false),copied_async_allocations=async_invocation(true);
    VJ_TEST_REQUIRE(shared_async_allocations&&copied_async_allocations);
    for(unsigned i=0;i<shared_async_allocations;++i)async_invocation(false,i);
    for(unsigned i=0;i<copied_async_allocations;++i)async_invocation(true,i);
    const auto shared_entry_allocations=invocation(false),copied_entry_allocations=invocation(true);VJ_TEST_REQUIRE(shared_entry_allocations&&copied_entry_allocations);
    for(unsigned i=0;i<shared_entry_allocations;++i)invocation(false,i);
    for(unsigned i=0;i<copied_entry_allocations;++i)invocation(true,i);
    run(false);run(true);const auto shared_allocations=creation(false);const auto copied_allocations=creation(true);bool partial=false;
    VJ_TEST_REQUIRE(shared_allocations&&copied_allocations);
    for(unsigned i=0;i<shared_allocations;++i)creation(false,i,&partial);
    for(unsigned i=0;i<copied_allocations;++i)creation(true,i);
    VJ_TEST_REQUIRE(partial);std::cout<<"indirect entry failure rollback and retry at "<<shared_entry_allocations+copied_entry_allocations<<" allocation positions passed\n";std::cout<<"job closure first promotion, copied captures and all "<<shared_allocations+copied_allocations<<" allocation failure positions passed\n";
}
