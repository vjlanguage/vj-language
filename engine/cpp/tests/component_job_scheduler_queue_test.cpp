#include "vj/component_job_scheduler.hpp"
#include "vj/component_job_runtime.hpp"
#include "vj/component_collection.hpp"
#include <array>
#include "support/require.hpp"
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
static std::shared_ptr<const CheckedComponentProgram> program(){
    std::string error;
    auto graph=CheckedTypeGraph::admit_owned({node(IR_TYPE_I64),node(IR_TYPE_TASK,{0}),node(IR_TYPE_FUNCTION,{1,0}),node(IR_TYPE_FUNCTION,{0})},{2,3},error);VJ_TEST_REQUIRE(graph);
    CheckedProgramTables t;t.function_signatures_={*graph->identity(3),*graph->identity(2),*graph->identity(2)};
    t.function_results_={*graph->identity(0),*graph->identity(1),*graph->identity(0)};t.checked_types_=std::move(*graph);
    t.function_names_={"entry","spawn","incrementTask"};t.functions_.resize(3);
    auto& entry=t.functions_[0];entry.descriptor.value_count=1;entry.descriptor.result_type=VJ_CPP_SCALAR_INT;
    entry.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=7}};
    entry.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_INT}}};
    auto& spawn=t.functions_[1];spawn.descriptor.value_count=3;spawn.descriptor.local_count=1;spawn.descriptor.result_type=VJ_CPP_SCALAR_TASK;
    spawn.parameters={{0,VJ_CPP_SCALAR_INT,0}};
    spawn.instructions={{.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=1,.result_type=VJ_CPP_SCALAR_FUNCTION,.immediate=2,.target_function=2},
        {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=2,.result_type=VJ_CPP_SCALAR_TASK,.left=1,.target_function=2,.call_argument_count=1}};
    spawn.call_arguments={{0}};spawn.blocks={{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=2,.result_type=VJ_CPP_SCALAR_TASK}}};
    auto& child=t.functions_[2];child.descriptor.value_count=5;child.descriptor.local_count=1;child.descriptor.result_type=VJ_CPP_SCALAR_INT;child.descriptor.asynchronous=1;
    child.parameters={{0,VJ_CPP_SCALAR_INT,0}};
    child.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=1,.result_type=VJ_CPP_SCALAR_INT,.immediate=1},
        {.opcode=VJ_CPP_OPCODE_ADD_INT,.result=2,.result_type=VJ_CPP_SCALAR_INT,.left=0,.right=1},
        {.opcode=VJ_CPP_OPCODE_ADD_INT,.result=3,.result_type=VJ_CPP_SCALAR_INT,.left=2,.right=1},
        {.opcode=VJ_CPP_OPCODE_ADD_INT,.result=4,.result_type=VJ_CPP_SCALAR_INT,.left=3,.right=1}};
    child.blocks={{.instruction_count=4,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=4,.result_type=VJ_CPP_SCALAR_INT}}};
    auto source=CheckedSourceProgram::publish_tables(std::move(t),error);VJ_TEST_REQUIRE(source);
    auto p=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(p);;
    return p;
}
struct Context {
    std::shared_ptr<const CheckedComponentProgram> program;
    std::shared_ptr<ComponentHeap> heap;
    std::shared_ptr<ComponentTaskStore> tasks;
    static bool validate(void* raw,const CheckedValueLayouts& shapes,unsigned shape,VjValue value,std::string& error){
        auto& c=*static_cast<Context*>(raw);if(c.program->shapes().get()!=&shapes)return false;
        if(shapes.graph().nodes()[shape].kind==IR_TYPE_FUNCTION)
            return value.tag==VJ_VALUE_FUNCTION_ID && value.auxiliary==c.heap->arena_id() && value.payload<c.program->functions().size() &&
                c.program->functions()[value.payload].signature==*shapes.graph().identity(shape);
        return shapes.graph().nodes()[shape].kind==IR_TYPE_TASK?c.tasks->validate(shape,value,error):c.heap->validate(shape,value,error);
    }
};
struct Fixture {
    struct Job {ComponentJobScheduler::Id id;VjValue task;std::uint64_t input;};
    std::string error;
    std::shared_ptr<const CheckedComponentProgram> p=program();
    std::shared_ptr<ComponentHeap> heap=std::make_shared<ComponentHeap>(p->shapes(),64,4096);
    std::shared_ptr<ComponentTaskStore> tasks;
    std::shared_ptr<const ComponentReferenceOwner> refs;
    std::shared_ptr<ConstructionRoots> roots;
    std::shared_ptr<ComponentEnvironmentStore> environments;
    std::shared_ptr<ComponentModuleState> module;
    std::unique_ptr<ComponentJobScheduler> scheduler;
    explicit Fixture(std::size_t capacity){
        error.reserve(1024);VJ_TEST_REQUIRE(p->ensure_function_plan(1,error));VJ_TEST_REQUIRE(p->ensure_function_plan(2,error));tasks=ComponentTaskStore::create(p->shapes(),64,error);VJ_TEST_REQUIRE(tasks);
        auto context=std::make_shared<Context>(Context{p,heap,tasks});
        refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{heap->arena_id(),tasks->arena_id(),context,Context::validate});
        VJ_TEST_REQUIRE(heap->bind_references(refs,error) && tasks->bind_references(refs,error));roots=std::make_shared<ConstructionRoots>(refs);
        environments=ComponentEnvironmentStore::create(p,64,error);VJ_TEST_REQUIRE(environments);
        VJ_TEST_REQUIRE(environments->bind(refs,roots,error));
        module=ComponentModuleState::create(p,refs,4096,error);VJ_TEST_REQUIRE(module);
        scheduler=std::make_unique<ComponentJobScheduler>(p,refs,roots,tasks,capacity,4096,128,
            environments,roots,module);
    }
    Job admit(std::uint64_t input){
        ComponentJobFrames parent(p->shapes(),refs,4096,128);auto caller=parent.push(p->functions()[1].executable->frame,error);VJ_TEST_REQUIRE(caller);
        VJ_TEST_REQUIRE(parent.publish(*caller,0,std::span(&input,1),error));
#ifdef VJ_TEST_JOB_BASELINE
        auto code=ComponentBaselineCode::compile(p,error);VJ_TEST_REQUIRE(code);VJ_TEST_REQUIRE(parent.bind_execution(*caller,p,1,error,code));
#else
        VJ_TEST_REQUIRE(parent.bind_execution(*caller,p,1,error));
#endif
        VJ_TEST_REQUIRE(parent.bind_tasks(tasks,error));auto boundary=parent.advance(*caller,32,error);VJ_TEST_REQUIRE(boundary && boundary->action==ComponentJobFrames::Action::Effect);
        auto reservation=scheduler->reserve(error);VJ_TEST_REQUIRE(reservation && scheduler->prepare(*reservation,parent,*caller,error));
        allocation_disabled=true;auto id=scheduler->commit(*reservation,parent,error);allocation_disabled=false;VJ_TEST_REQUIRE(id);
        VjValue output{VJ_VALUE_TASK_HANDLE,tasks->arena_id(),0};VJ_TEST_REQUIRE(parent.with_value(*caller,2,[&](auto words){output.payload=words[0];return true;},error));
        boundary=parent.advance(*caller,32,error);VJ_TEST_REQUIRE(boundary && boundary->action==ComponentJobFrames::Action::Return);VJ_TEST_REQUIRE(parent.pop(*caller,error));
        return {*id,output,input};
    }
    void collect(){
        auto globals=roots->root_source();auto scheduled=scheduler->root_source(&globals);
        ComponentJobScheduler::CollectionLease frozen_jobs(*scheduler);auto frozen=ConstructionRoots::freeze(roots,error);
        VJ_TEST_REQUIRE(frozen && ComponentCollector::collect(*heap,tasks.get(),&scheduled,error));
    }
    void complete(const Job& expected){
        allocation_disabled=true;auto selected=scheduler->pop(error);VJ_TEST_REQUIRE(selected);
        auto step=scheduler->advance(expected.id,32,error);allocation_disabled=false;
        VJ_TEST_REQUIRE(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Return);
        VJ_TEST_REQUIRE(scheduler->finish(expected.id,error)==ComponentTaskStore::FailureKind::None);
        VJ_TEST_REQUIRE(tasks->borrow_result(expected.task,[&](auto words,std::string&){return words.size()==1 && words[0]==expected.input+3;},error));
    }
};
static void rotation(){
    Fixture f(3);const std::array jobs{f.admit(10),f.admit(20),f.admit(30)};
    VJ_TEST_REQUIRE(!f.scheduler->reserve(f.error));
    for(unsigned round=0;round<5;++round){
        f.collect();
        for(const auto& job:jobs){
            allocation_disabled=true;auto selected=f.scheduler->pop(f.error);VJ_TEST_REQUIRE(selected);
            auto step=f.scheduler->advance(job.id,1,f.error);allocation_disabled=false;
            VJ_TEST_REQUIRE(step && step->boundary && step->boundary->steps==1);
            if(round<4){VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Yield);
                VJ_TEST_REQUIRE(!f.scheduler->advance(job.id,1,f.error) && f.tasks->state(job.task,f.error)==ComponentTaskStore::State::Pending);}
            else{VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Return);
                VJ_TEST_REQUIRE(f.scheduler->finish(job.id,f.error)==ComponentTaskStore::FailureKind::None);
                VJ_TEST_REQUIRE(f.tasks->borrow_result(job.task,[&](auto words,std::string&){return words.size()==1 && words[0]==job.input+3;},f.error));}
        }
    }
    VJ_TEST_REQUIRE(!f.scheduler->pop(f.error));
}
static void remove(unsigned which){
    Fixture f(3);const std::array jobs{f.admit(10),f.admit(20),f.admit(30)};
    allocation_disabled=true;VJ_TEST_REQUIRE(f.scheduler->cancel(jobs[which].id,f.error));allocation_disabled=false;
    VJ_TEST_REQUIRE(f.tasks->state(jobs[which].task,f.error)==ComponentTaskStore::State::Cancelled);
    VJ_TEST_REQUIRE(!f.scheduler->cancel(jobs[which].id,f.error));const auto replacement=f.admit(40);
    VJ_TEST_REQUIRE(!f.scheduler->reserve(f.error) && !f.scheduler->advance(jobs[which].id,1,f.error));
    for(unsigned i=0;i<3;++i)if(i!=which)f.complete(jobs[i]);f.complete(replacement);
    VJ_TEST_REQUIRE(!f.scheduler->pop(f.error));
}
static void single_and_shutdown(){
    Fixture f(1);auto old=f.admit(10);auto selected=f.scheduler->pop(f.error);VJ_TEST_REQUIRE(selected);
    allocation_disabled=true;auto step=f.scheduler->advance(old.id,1,f.error);allocation_disabled=false;
    VJ_TEST_REQUIRE(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Yield);
    allocation_disabled=true;VJ_TEST_REQUIRE(f.scheduler->cancel(old.id,f.error));allocation_disabled=false;
    VJ_TEST_REQUIRE(!f.scheduler->pop(f.error) && f.tasks->state(old.task,f.error)==ComponentTaskStore::State::Cancelled);
    const auto replacement=f.admit(20);VJ_TEST_REQUIRE(!f.scheduler->advance(old.id,1,f.error));f.complete(replacement);
    auto queued=f.admit(30);f.scheduler.reset();VJ_TEST_REQUIRE(f.tasks->state(queued.task,f.error)==ComponentTaskStore::State::Cancelled);
}
static void root_submission(){
    Fixture f(2);
    const std::uint64_t input=41;
    const std::span<const std::uint64_t> argument(&input,1);
    const std::array arguments{argument};
    auto submitted=f.scheduler->submit_root(2,arguments,f.error);
    VJ_TEST_REQUIRE(submitted);
    allocation_disabled=true;
    auto selected=f.scheduler->pop(f.error);
    VJ_TEST_REQUIRE(selected);
    auto step=f.scheduler->advance(submitted->id,32,f.error);
    allocation_disabled=false;
    VJ_TEST_REQUIRE(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Return);
    VJ_TEST_REQUIRE(f.scheduler->finish(submitted->id,f.error)==ComponentTaskStore::FailureKind::None);
    VJ_TEST_REQUIRE(f.tasks->borrow_result(submitted->task,[&](auto words,std::string&){return words.size()==1 && words[0]==44;},f.error));

    Fixture callable_fixture(1);
    const auto signature=callable_fixture.p->functions()[2].signature;
    const VjValue callable{VJ_VALUE_FUNCTION_ID,callable_fixture.heap->arena_id(),2};
    const std::uint64_t callable_input=9;
    const std::span<const std::uint64_t> callable_argument(&callable_input,1);
    const std::array callable_arguments{callable_argument};
    auto callable_submission=callable_fixture.scheduler->submit_callable(callable,signature,callable_arguments,callable_fixture.error);
    VJ_TEST_REQUIRE(callable_submission);
    VJ_TEST_REQUIRE(callable_fixture.scheduler->pop(callable_fixture.error));
    auto callable_step=callable_fixture.scheduler->advance(callable_submission->id,32,callable_fixture.error);
    VJ_TEST_REQUIRE(callable_step && callable_step->boundary && callable_step->boundary->action==ComponentJobFrames::Action::Return);
    VJ_TEST_REQUIRE(callable_fixture.scheduler->finish(callable_submission->id,callable_fixture.error)==ComponentTaskStore::FailureKind::None);
    VJ_TEST_REQUIRE(callable_fixture.tasks->borrow_result(callable_submission->task,[&](auto words,std::string&){return words.size()==1 && words[0]==12;},callable_fixture.error));
}
int main(){rotation();for(unsigned i=0;i<3;++i)remove(i);single_and_shutdown();root_submission();}
