#include "vj/component_job_scheduler.hpp"
#include "vj/component_collection.hpp"
#include <array>
#include "support/isolated_module_runner.hpp"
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
    const auto identity=VJCompilerHostIdentity::ClockUnixSeconds;
    const auto* contract=vj_compiler_host_contract(identity);VJ_TEST_REQUIRE(contract);
    t.host_signatures_={{static_cast<unsigned>(identity),3}};
    t.function_names_={"entry","spawn","incrementTask"};t.functions_.resize(3);
    auto& entry=t.functions_[0];entry.descriptor.value_count=1;entry.descriptor.result_type=VJ_CPP_SCALAR_INT;
    entry.instructions={{.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=0,.result_type=VJ_CPP_SCALAR_INT,
        .host_module_index=contract->module,.host_function_ordinal=static_cast<unsigned>(identity),
        .host_result_type_index=static_cast<unsigned>(contract->result)}};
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
    auto source=CheckedSourceProgram::publish_tables(std::move(t),error);if(!source){std::fprintf(stderr,"queue fixture program admission failed: %s\n",error.c_str());std::abort();}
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
    explicit Fixture(std::size_t capacity,ComponentInlineHost* inline_host=nullptr,ComponentCostProfile* cost_profile=nullptr){
        error.reserve(1024);VJ_TEST_REQUIRE(p->ensure_function_plan(1,error));VJ_TEST_REQUIRE(p->ensure_function_plan(2,error));tasks=ComponentTaskStore::create(p->shapes(),64,error);VJ_TEST_REQUIRE(tasks);
        auto context=std::make_shared<Context>(Context{p,heap,tasks});
        refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{heap->arena_id(),tasks->arena_id(),context,Context::validate});
        VJ_TEST_REQUIRE(heap->bind_references(refs,error) && tasks->bind_references(refs,error));roots=std::make_shared<ConstructionRoots>(refs);
        environments=ComponentEnvironmentStore::create(p,64,error);VJ_TEST_REQUIRE(environments);
        VJ_TEST_REQUIRE(environments->bind(refs,roots,error));
        module=ComponentModuleState::create(p,refs,4096,error);VJ_TEST_REQUIRE(module);
        scheduler=std::make_unique<ComponentJobScheduler>(p,refs,roots,tasks,capacity,4096,128,
            environments,roots,module,inline_host,cost_profile);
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
static std::uint64_t profile_clock(){return 1;}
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
static void remove_job(unsigned which){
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
static void synchronous_root_oom_releases_unwindable_slot(){
    struct UnsupportedHost final:ComponentInlineHost{
        ComponentInlineHostResult try_execute_inline(std::uint32_t,const VjCppScalarCfgInstruction&,
            const CheckedFunctionTables&,const ComponentOperationPlan&,
            const CheckedComponentProgram::FunctionPlan&,ComponentValueAccess&,std::string&)override{
            return ComponentInlineHostResult::Unsupported;
        }
    } host;
    Fixture f(1,&host);
    auto submitted=f.scheduler->submit_synchronous_root(0,{},f.error);VJ_TEST_REQUIRE(submitted && submitted->synchronous_result);
    VJ_TEST_REQUIRE(f.scheduler->pop(f.error));
    auto step=f.scheduler->advance(submitted->id,32,f.error);
    VJ_TEST_REQUIRE(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Effect);
    ComponentTaskStore::FailureKind failure=ComponentTaskStore::FailureKind::None;
    const bool completed=f.scheduler->complete_effect(submitted->id,
        [](const auto&,const auto&,auto&,std::string&)->bool{throw std::bad_alloc{};},f.error,&failure);
    VJ_TEST_REQUIRE(!completed && failure==ComponentTaskStore::FailureKind::OutOfMemory);
    VJ_TEST_REQUIRE(f.scheduler->reserve(f.error));
}
static void yield_to_host_rotates_running_job_without_losing_it(){
    Fixture f(2);const auto first=f.admit(10);const auto second=f.admit(20);
    auto selected=f.scheduler->pop(f.error);VJ_TEST_REQUIRE(selected && *selected==first.id);
    allocation_disabled=true;
    const bool yielded=f.scheduler->yield_to_host(first.id,f.error);
    allocation_disabled=false;
    VJ_TEST_REQUIRE(yielded);

    selected=f.scheduler->pop(f.error);VJ_TEST_REQUIRE(selected && *selected==second.id);
    auto step=f.scheduler->advance(second.id,32,f.error);
    VJ_TEST_REQUIRE(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Return);
    VJ_TEST_REQUIRE(f.scheduler->finish(second.id,f.error)==ComponentTaskStore::FailureKind::None);
    VJ_TEST_REQUIRE(f.tasks->borrow_result(second.task,[&](auto words,std::string&){return words.size()==1 && words[0]==second.input+3;},f.error));

    selected=f.scheduler->pop(f.error);VJ_TEST_REQUIRE(selected && *selected==first.id);
    step=f.scheduler->advance(first.id,32,f.error);
    VJ_TEST_REQUIRE(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Return);
    VJ_TEST_REQUIRE(f.scheduler->finish(first.id,f.error)==ComponentTaskStore::FailureKind::None);
    VJ_TEST_REQUIRE(f.tasks->borrow_result(first.task,[&](auto words,std::string&){return words.size()==1 && words[0]==first.input+3;},f.error));
    VJ_TEST_REQUIRE(!f.scheduler->pop(f.error));
}
static void request_slot_ready_queue_intervals(){
    using Profile=ComponentCostProfile;
    auto* file=std::tmpfile();VJ_TEST_REQUIRE(file!=nullptr);
    {
        Profile profile(file,profile_clock);
        profile.bind(std::vector<std::string>{"target"});
        {
            Fixture f(3,nullptr,&profile);
            const auto first=f.admit(10),second=f.admit(20),removed=f.admit(30);
            constexpr std::uint64_t first_request=71,second_request=72,removed_request=73;
            f.scheduler->bind_http_request_diagnostic(first.id,first_request);
            f.scheduler->bind_http_request_diagnostic(second.id,second_request);
            f.scheduler->bind_http_request_diagnostic(removed.id,removed_request);
            VJ_TEST_REQUIRE(f.scheduler->cancel(removed.id,f.error));

            auto selected=f.scheduler->pop(f.error);VJ_TEST_REQUIRE(selected && *selected==first.id);
            auto step=f.scheduler->advance(first.id,1,f.error);
            VJ_TEST_REQUIRE(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Yield);
            selected=f.scheduler->pop(f.error);VJ_TEST_REQUIRE(selected && *selected==second.id);
            step=f.scheduler->advance(second.id,32,f.error);
            VJ_TEST_REQUIRE(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Return);
            VJ_TEST_REQUIRE(f.scheduler->finish(second.id,f.error)==ComponentTaskStore::FailureKind::None);
            selected=f.scheduler->pop(f.error);VJ_TEST_REQUIRE(selected && *selected==first.id);
            step=f.scheduler->advance(first.id,32,f.error);
            VJ_TEST_REQUIRE(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Return);
            VJ_TEST_REQUIRE(f.scheduler->finish(first.id,f.error)==ComponentTaskStore::FailureKind::None);

            auto& ledger=profile.request_tier_ledger();
            VJ_TEST_REQUIRE(!ledger.scheduler_ready_queue_incomplete());
            VJ_TEST_REQUIRE(ledger.scheduler_ready_queue_size()==4);
            unsigned first_dequeues=0,second_dequeues=0,removed_count=0;
            for(std::size_t index=0;index<ledger.scheduler_ready_queue_size();++index){
                const auto& event=ledger.scheduler_ready_queue_entry(index);
                VJ_TEST_REQUIRE(event.enqueued_at_ns>0 && event.unlinked_at_ns>=event.enqueued_at_ns &&
                    event.enqueue_depth>0 && event.unlink_depth>0);
                if(event.request_identity.request==first_request){
                    VJ_TEST_REQUIRE(event.scheduler_slot==event.request_identity.slot &&
                        event.scheduler_generation==event.request_identity.generation && event.dequeued);
                    ++first_dequeues;
                }else if(event.request_identity.request==second_request){
                    VJ_TEST_REQUIRE(event.scheduler_slot==event.request_identity.slot &&
                        event.scheduler_generation==event.request_identity.generation && event.dequeued);
                    ++second_dequeues;
                }else if(event.request_identity.request==removed_request){
                    VJ_TEST_REQUIRE(event.scheduler_slot==event.request_identity.slot &&
                        event.scheduler_generation==event.request_identity.generation && !event.dequeued);
                    ++removed_count;
                }else{
                    VJ_TEST_REQUIRE(false);
                }
            }
            VJ_TEST_REQUIRE(first_dequeues==2 && second_dequeues==1 && removed_count==1);
        }
        profile.close();
    }
    VJ_TEST_REQUIRE(std::fseek(file,0,SEEK_SET)==0);
    std::string output;char buffer[1024];
    while(auto count=std::fread(buffer,1,sizeof(buffer),file))output.append(buffer,count);
    VJ_TEST_REQUIRE(output.find("\"schema\":\"vj.scheduler-ready-queue/v1\",\"incomplete\":false,\"capacity\":2048,\"droppedEvents\":0")!=std::string::npos);
    VJ_TEST_REQUIRE(output.find("\"request\":71,\"requestOwner\":")!=std::string::npos);
    VJ_TEST_REQUIRE(output.find("\"request\":72,\"requestOwner\":")!=std::string::npos);
    VJ_TEST_REQUIRE(output.find("\"request\":73,\"requestOwner\":")!=std::string::npos);
    VJ_TEST_REQUIRE(std::fclose(file)==0);
}
static void remove_first(){remove_job(0);}
static void remove_middle(){remove_job(1);}
static void remove_last(){remove_job(2);}
int main(int argc,char** argv){
    vj::test::IsolatedModuleRunner modules;
    const int configured=modules.configure(argc,argv,"component scheduler queue");
    if(configured!=0)return configured;
    modules.run("rotation",rotation);
    modules.run("remove_first",remove_first);
    modules.run("remove_middle",remove_middle);
    modules.run("remove_last",remove_last);
    modules.run("single_and_shutdown",single_and_shutdown);
    modules.run("root_submission",root_submission);
    modules.run("synchronous_root_oom_releases_unwindable_slot",synchronous_root_oom_releases_unwindable_slot);
    modules.run("yield_to_host_rotates_running_job_without_losing_it",yield_to_host_rotates_running_job_without_losing_it);
    modules.run("request_slot_ready_queue_intervals",request_slot_ready_queue_intervals);
    return modules.finish();
}
