#include "vj/component_job_scheduler.hpp"
#include "vj/component_collection.hpp"
#include <array>
#include "isolated_doctest.hpp"
#include "doctest/doctest.h"
#include <cstdlib>
#include <new>
#include <stdexcept>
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
    auto graph=CheckedTypeGraph::admit_owned({node(IR_TYPE_I64),node(IR_TYPE_TASK,{0}),node(IR_TYPE_FUNCTION,{1,0}),node(IR_TYPE_FUNCTION,{0}),node(IR_TYPE_FUNCTION,{1})},{2,3,4},error);REQUIRE_UNARY(graph);
    CheckedProgramTables t;t.function_signatures_={*graph->identity(3),*graph->identity(2),*graph->identity(2),*graph->identity(4)};
    t.function_results_={*graph->identity(0),*graph->identity(1),*graph->identity(0),*graph->identity(0)};t.checked_types_=std::move(*graph);
    const auto identity=VJCompilerHostIdentity::ClockUnixSeconds;
    const auto* contract=vj_compiler_host_contract(identity);REQUIRE_UNARY(contract);
    t.host_signatures_={{static_cast<unsigned>(identity),3}};
    t.function_names_={"entry","spawn","incrementTask","threeEffects"};t.functions_.resize(4);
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
    auto& two_effects=t.functions_[3];two_effects.descriptor.value_count=3;two_effects.descriptor.result_type=VJ_CPP_SCALAR_INT;
    two_effects.descriptor.asynchronous=1;
    two_effects.instructions={{.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=0,.result_type=VJ_CPP_SCALAR_INT,
        .host_module_index=contract->module,.host_function_ordinal=static_cast<unsigned>(identity),
        .host_result_type_index=static_cast<unsigned>(contract->result)},
        {.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=1,.result_type=VJ_CPP_SCALAR_INT,
        .host_module_index=contract->module,.host_function_ordinal=static_cast<unsigned>(identity),
        .host_result_type_index=static_cast<unsigned>(contract->result)},
        {.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=2,.result_type=VJ_CPP_SCALAR_INT,
        .host_module_index=contract->module,.host_function_ordinal=static_cast<unsigned>(identity),
        .host_result_type_index=static_cast<unsigned>(contract->result)}};
    two_effects.blocks={{.instruction_count=3,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=2,.result_type=VJ_CPP_SCALAR_INT}}};
    auto source=CheckedSourceProgram::publish_tables(std::move(t),error);if(!source){std::fprintf(stderr,"queue fixture program admission failed: %s\n",error.c_str());std::abort();}
    auto p=CheckedComponentProgram::freeze(source,4096,error);REQUIRE_UNARY(p);;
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
        error.reserve(1024);REQUIRE_UNARY(p->ensure_function_plan(1,error));REQUIRE_UNARY(p->ensure_function_plan(2,error));tasks=ComponentTaskStore::create(p->shapes(),64,error);REQUIRE_UNARY(tasks);
        auto context=std::make_shared<Context>(Context{p,heap,tasks});
        refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{heap->arena_id(),tasks->arena_id(),context,Context::validate});
        REQUIRE_UNARY(heap->bind_references(refs,error) && tasks->bind_references(refs,error));roots=std::make_shared<ConstructionRoots>(refs);
        environments=ComponentEnvironmentStore::create(p,64,error);REQUIRE_UNARY(environments);
        REQUIRE_UNARY(environments->bind(refs,roots,error));
        module=ComponentModuleState::create(p,refs,4096,error);REQUIRE_UNARY(module);
        scheduler=std::make_unique<ComponentJobScheduler>(p,refs,roots,tasks,capacity,4096,128,
            environments,roots,module,inline_host,cost_profile);
    }
    Job admit(std::uint64_t input){
        ComponentJobFrames parent(p->shapes(),refs,4096,128);auto caller=parent.push(p->functions()[1].executable->frame,error);REQUIRE_UNARY(caller);
        REQUIRE_UNARY(parent.publish(*caller,0,std::span(&input,1),error));
#ifdef VJ_TEST_JOB_BASELINE
        auto code=ComponentBaselineCode::compile(p,error);REQUIRE_UNARY(code);REQUIRE_UNARY(parent.bind_execution(*caller,p,1,error,code));
#else
        REQUIRE_UNARY(parent.bind_execution(*caller,p,1,error));
#endif
        REQUIRE_UNARY(parent.bind_tasks(tasks,error));auto boundary=parent.advance(*caller,32,error);REQUIRE_UNARY(boundary && boundary->action==ComponentJobFrames::Action::Effect);
        auto reservation=scheduler->reserve(error);REQUIRE_UNARY(reservation && scheduler->prepare(*reservation,parent,*caller,error));
        allocation_disabled=true;auto id=scheduler->commit(*reservation,parent,error);allocation_disabled=false;REQUIRE_UNARY(id);
        VjValue output{VJ_VALUE_TASK_HANDLE,tasks->arena_id(),0};REQUIRE_UNARY(parent.with_value(*caller,2,[&](auto words){output.payload=words[0];return true;},error));
        boundary=parent.advance(*caller,32,error);REQUIRE_UNARY(boundary && boundary->action==ComponentJobFrames::Action::Return);REQUIRE_UNARY(parent.pop(*caller,error));
        return {*id,output,input};
    }
    void collect(){
        auto globals=roots->root_source();auto scheduled=scheduler->root_source(&globals);
        ComponentJobScheduler::CollectionLease frozen_jobs(*scheduler);auto frozen=ConstructionRoots::freeze(roots,error);
        REQUIRE_UNARY(frozen && ComponentCollector::collect(*heap,tasks.get(),&scheduled,error));
    }
    void complete(const Job& expected){
        allocation_disabled=true;auto selected=scheduler->pop(error);REQUIRE_UNARY(selected);
        auto step=scheduler->advance(expected.id,32,error);allocation_disabled=false;
        REQUIRE_UNARY(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Return);
        REQUIRE_UNARY(scheduler->finish(expected.id,error)==ComponentTaskStore::FailureKind::None);
        REQUIRE_UNARY(tasks->borrow_result(expected.task,[&](auto words,std::string&){return words.size()==1 && words[0]==expected.input+3;},error));
    }
};
static std::uint64_t profile_clock(){return 1;}
static void rotation(){
    Fixture f(3);const std::array jobs{f.admit(10),f.admit(20),f.admit(30)};
    REQUIRE_UNARY(!f.scheduler->reserve(f.error));
    for(const auto& job:jobs){
        for(unsigned round=0;round<5;++round){
            f.collect();
            allocation_disabled=true;auto selected=f.scheduler->pop(f.error);
            REQUIRE_UNARY(selected && *selected==job.id);
            auto step=f.scheduler->advance(job.id,1,f.error);allocation_disabled=false;
            REQUIRE_UNARY(step && step->boundary && step->boundary->steps==1);
            if(round<4){REQUIRE_UNARY(step->boundary->action==ComponentJobFrames::Action::Yield);
                REQUIRE_UNARY(!f.scheduler->advance(job.id,1,f.error) && f.tasks->state(job.task,f.error)==ComponentTaskStore::State::Pending);}
            else{REQUIRE_UNARY(step->boundary->action==ComponentJobFrames::Action::Return);
                REQUIRE_UNARY(f.scheduler->finish(job.id,f.error)==ComponentTaskStore::FailureKind::None);
                REQUIRE_UNARY(f.tasks->borrow_result(job.task,[&](auto words,std::string&){return words.size()==1 && words[0]==job.input+3;},f.error));}
        }
    }
    REQUIRE_UNARY(!f.scheduler->pop(f.error));
}
static void remove_job(unsigned which){
    Fixture f(3);const std::array jobs{f.admit(10),f.admit(20),f.admit(30)};
    allocation_disabled=true;REQUIRE_UNARY(f.scheduler->cancel(jobs[which].id,f.error));allocation_disabled=false;
    REQUIRE_UNARY(f.tasks->state(jobs[which].task,f.error)==ComponentTaskStore::State::Cancelled);
    REQUIRE_UNARY(!f.scheduler->cancel(jobs[which].id,f.error));const auto replacement=f.admit(40);
    REQUIRE_UNARY(!f.scheduler->reserve(f.error) && !f.scheduler->advance(jobs[which].id,1,f.error));
    for(unsigned i=0;i<3;++i)if(i!=which)f.complete(jobs[i]);f.complete(replacement);
    REQUIRE_UNARY(!f.scheduler->pop(f.error));
}
static void single_and_shutdown(){
    Fixture f(1);auto old=f.admit(10);auto selected=f.scheduler->pop(f.error);REQUIRE_UNARY(selected);
    allocation_disabled=true;auto step=f.scheduler->advance(old.id,1,f.error);allocation_disabled=false;
    REQUIRE_UNARY(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Yield);
    allocation_disabled=true;REQUIRE_UNARY(f.scheduler->cancel(old.id,f.error));allocation_disabled=false;
    REQUIRE_UNARY(!f.scheduler->pop(f.error) && f.tasks->state(old.task,f.error)==ComponentTaskStore::State::Cancelled);
    const auto replacement=f.admit(20);REQUIRE_UNARY(!f.scheduler->advance(old.id,1,f.error));f.complete(replacement);
    auto queued=f.admit(30);f.scheduler.reset();REQUIRE_UNARY(f.tasks->state(queued.task,f.error)==ComponentTaskStore::State::Cancelled);
}
static void root_submission(){
    Fixture f(2);
    const std::uint64_t input=41;
    const std::span<const std::uint64_t> argument(&input,1);
    const std::array arguments{argument};
    auto submitted=f.scheduler->submit_root(2,arguments,f.error);
    REQUIRE_UNARY(submitted);
    allocation_disabled=true;
    auto selected=f.scheduler->pop(f.error);
    REQUIRE_UNARY(selected);
    auto step=f.scheduler->advance(submitted->id,32,f.error);
    allocation_disabled=false;
    REQUIRE_UNARY(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Return);
    REQUIRE_UNARY(f.scheduler->finish(submitted->id,f.error)==ComponentTaskStore::FailureKind::None);
    REQUIRE_UNARY(f.tasks->borrow_result(submitted->task,[&](auto words,std::string&){return words.size()==1 && words[0]==44;},f.error));

    Fixture callable_fixture(1);
    const auto signature=callable_fixture.p->functions()[2].signature;
    const VjValue callable{VJ_VALUE_FUNCTION_ID,callable_fixture.heap->arena_id(),2};
    const std::uint64_t callable_input=9;
    const std::span<const std::uint64_t> callable_argument(&callable_input,1);
    const std::array callable_arguments{callable_argument};
    auto callable_submission=callable_fixture.scheduler->submit_callable(callable,signature,callable_arguments,callable_fixture.error);
    REQUIRE_UNARY(callable_submission);
    REQUIRE_UNARY(callable_fixture.scheduler->pop(callable_fixture.error));
    auto callable_step=callable_fixture.scheduler->advance(callable_submission->id,32,callable_fixture.error);
    REQUIRE_UNARY(callable_step && callable_step->boundary && callable_step->boundary->action==ComponentJobFrames::Action::Return);
    REQUIRE_UNARY(callable_fixture.scheduler->finish(callable_submission->id,callable_fixture.error)==ComponentTaskStore::FailureKind::None);
    REQUIRE_UNARY(callable_fixture.tasks->borrow_result(callable_submission->task,[&](auto words,std::string&){return words.size()==1 && words[0]==12;},callable_fixture.error));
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
    auto submitted=f.scheduler->submit_synchronous_root(0,{},f.error);REQUIRE_UNARY(submitted && submitted->synchronous_result);
    REQUIRE_UNARY(f.scheduler->pop(f.error));
    auto step=f.scheduler->advance(submitted->id,32,f.error);
    REQUIRE_UNARY(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Effect);
    ComponentTaskStore::FailureKind failure=ComponentTaskStore::FailureKind::None;
    const bool completed=f.scheduler->complete_effect(submitted->id,
        [](const auto&,const auto&,auto&,std::string&)->bool{throw std::bad_alloc{};},f.error,&failure);
    REQUIRE_UNARY(!completed && failure==ComponentTaskStore::FailureKind::OutOfMemory);
    REQUIRE_UNARY(f.scheduler->reserve(f.error));
}
static void yield_to_host_rotates_running_job_without_losing_it(){
    Fixture f(2);const auto first=f.admit(10);const auto second=f.admit(20);
    auto selected=f.scheduler->pop(f.error);REQUIRE_UNARY(selected && *selected==first.id);
    allocation_disabled=true;
    const bool yielded=f.scheduler->yield_to_host(first.id,f.error);
    allocation_disabled=false;
    REQUIRE_UNARY(yielded);

    selected=f.scheduler->pop(f.error);REQUIRE_UNARY(selected && *selected==second.id);
    auto step=f.scheduler->advance(second.id,32,f.error);
    REQUIRE_UNARY(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Return);
    REQUIRE_UNARY(f.scheduler->finish(second.id,f.error)==ComponentTaskStore::FailureKind::None);
    REQUIRE_UNARY(f.tasks->borrow_result(second.task,[&](auto words,std::string&){return words.size()==1 && words[0]==second.input+3;},f.error));

    selected=f.scheduler->pop(f.error);REQUIRE_UNARY(selected && *selected==first.id);
    step=f.scheduler->advance(first.id,32,f.error);
    REQUIRE_UNARY(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Return);
    REQUIRE_UNARY(f.scheduler->finish(first.id,f.error)==ComponentTaskStore::FailureKind::None);
    REQUIRE_UNARY(f.tasks->borrow_result(first.task,[&](auto words,std::string&){return words.size()==1 && words[0]==first.input+3;},f.error));
    REQUIRE_UNARY(!f.scheduler->pop(f.error));
}
static void external_effect_ticket_parks_and_resumes_exact_continuation(){
    Fixture f(3);
    REQUIRE_UNARY(!f.scheduler->has_parked_effects());
    const std::span<const std::span<const std::uint64_t>> no_arguments{};
    const auto original=f.scheduler->submit_root(3,no_arguments,f.error);
    if(!original)std::fprintf(stderr,"external effect root submission failed: %s\n",f.error.c_str());
    REQUIRE_UNARY(original);
    auto selected=f.scheduler->pop(f.error);REQUIRE_UNARY(selected && *selected==original->id);
    constexpr std::uint64_t ticket=0xabc;
    ComponentJobScheduler::EffectHandler effects=[&](ComponentJobScheduler::Id id,
        const ComponentJobFrames::Boundary& boundary,std::string& detail,bool&,bool&){
        return f.scheduler->park_effect_in_turn(id,boundary,ticket,detail);
    };
    auto parked=f.scheduler->advance_with_effect(original->id,32,effects,f.error);
    REQUIRE_UNARY(parked && parked->external_effect_parked && parked->external_effect_ticket==ticket);
    REQUIRE_UNARY(parked->boundary && parked->boundary->action==ComponentJobFrames::Action::Effect);
    REQUIRE_UNARY(f.scheduler->has_parked_effects());
    REQUIRE_UNARY(f.scheduler->parked_effect_matches(original->id,ticket));
    REQUIRE_UNARY(!f.scheduler->parked_effect_matches(original->id,ticket+1));
    REQUIRE_UNARY(!f.scheduler->parked_effect_matches(ComponentJobScheduler::Id{},ticket));

    // A nested VJ root can run while the exact outer effect remains parked.
    const auto nested=f.scheduler->submit_synchronous_root(0,no_arguments,f.error);REQUIRE_UNARY(nested);
    selected=f.scheduler->pop(f.error);REQUIRE_UNARY(selected && *selected==nested->id);
    auto nested_step=f.scheduler->advance(nested->id,32,f.error);
    REQUIRE_UNARY(nested_step && nested_step->boundary && nested_step->boundary->action==ComponentJobFrames::Action::Effect);
    constexpr std::uint64_t nested_ticket=0xdef;
    REQUIRE_UNARY(f.scheduler->park_effect_in_turn(nested->id,*nested_step->boundary,nested_ticket,f.error));
    REQUIRE_UNARY(f.scheduler->parked_effect_matches(original->id,ticket));
    REQUIRE_UNARY(f.scheduler->parked_effect_matches(nested->id,nested_ticket));
    REQUIRE_UNARY(!f.scheduler->parked_effect_matches(original->id,nested_ticket));
    REQUIRE_UNARY(!f.scheduler->parked_effect_matches(nested->id,ticket));
    REQUIRE_UNARY(f.scheduler->resume_parked_effect(nested->id,nested_ticket,
        [&](const auto& instruction,const auto&,auto& access,std::string& detail){
            const std::array<std::uint64_t,1> words{7};
            return access.publish(instruction.result,words,detail);
        },f.error));
    selected=f.scheduler->pop(f.error);REQUIRE_UNARY(selected && *selected==nested->id);
    nested_step=f.scheduler->advance(nested->id,32,f.error);
    REQUIRE_UNARY(nested_step && nested_step->boundary && nested_step->boundary->action==ComponentJobFrames::Action::Return);
    REQUIRE_UNARY(f.scheduler->finish(nested->id,f.error)==ComponentTaskStore::FailureKind::None);
    REQUIRE_UNARY(nested->synchronous_result && nested->synchronous_result->size()==1 && (*nested->synchronous_result)[0]==7);

    REQUIRE_UNARY(!f.scheduler->resume_parked_effect(original->id,ticket+1,
        [&](const auto&,const auto&,auto&,std::string&){return true;},f.error));
    const std::array<std::uint64_t,1> result{42};
    REQUIRE_UNARY(f.scheduler->resume_parked_effect(original->id,ticket,
        [&](const auto& instruction,const auto&,auto& access,std::string& detail){
            return access.publish(instruction.result,result,detail);
        },f.error));
    REQUIRE_UNARY(!f.scheduler->has_parked_effects());
    REQUIRE_UNARY(!f.scheduler->resume_parked_effect(original->id,ticket,
        [&](const auto&,const auto&,auto&,std::string&){return true;},f.error));
    selected=f.scheduler->pop(f.error);REQUIRE_UNARY(selected && *selected==original->id);
    auto resumed=f.scheduler->advance(original->id,32,f.error);
    REQUIRE_UNARY(resumed && resumed->boundary && resumed->boundary->action==ComponentJobFrames::Action::Effect);
    REQUIRE_UNARY(!f.scheduler->park_effect_in_turn(original->id,*resumed->boundary,ticket,f.error));
    REQUIRE_UNARY(f.scheduler->park_effect_in_turn(original->id,*resumed->boundary,ticket+1,f.error));
    REQUIRE_UNARY(f.scheduler->has_parked_effects());
    REQUIRE_UNARY(f.scheduler->resume_parked_effect(original->id,ticket+1,
        [&](const auto& instruction,const auto&,auto& access,std::string& detail){
            return access.publish(instruction.result,result,detail);
        },f.error));
    REQUIRE_UNARY(!f.scheduler->has_parked_effects());
    selected=f.scheduler->pop(f.error);REQUIRE_UNARY(selected && *selected==original->id);
    resumed=f.scheduler->advance(original->id,32,f.error);
    REQUIRE_UNARY(resumed && resumed->boundary && resumed->boundary->action==ComponentJobFrames::Action::Effect);
    REQUIRE_UNARY(!f.scheduler->park_effect_in_turn(original->id,*resumed->boundary,ticket,f.error));
    REQUIRE_UNARY(f.scheduler->park_effect_in_turn(original->id,*resumed->boundary,ticket+2,f.error));
    REQUIRE_UNARY(f.scheduler->has_parked_effects());
    const std::array<std::uint64_t,1> final_result{99};
    REQUIRE_UNARY(f.scheduler->resume_parked_effect(original->id,ticket+2,
        [&](const auto& instruction,const auto&,auto& access,std::string& detail){
            return access.publish(instruction.result,final_result,detail);
        },f.error));
    REQUIRE_UNARY(!f.scheduler->has_parked_effects());
    selected=f.scheduler->pop(f.error);REQUIRE_UNARY(selected && *selected==original->id);
    resumed=f.scheduler->advance(original->id,32,f.error);
    REQUIRE_UNARY(resumed && resumed->boundary && resumed->boundary->action==ComponentJobFrames::Action::Return);
    REQUIRE_UNARY(f.scheduler->finish(original->id,f.error)==ComponentTaskStore::FailureKind::None);
    REQUIRE_UNARY(f.tasks->borrow_result(original->task,[&](auto words,std::string&){return words.size()==1 && words[0]==99;},f.error));
    REQUIRE_UNARY(!f.scheduler->pop(f.error));
}
static void throwing_external_effect_completion_rejects_task_and_retires_slot(){
    Fixture f(1);
    const std::span<const std::span<const std::uint64_t>> no_arguments{};
    const auto submission=f.scheduler->submit_root(3,no_arguments,f.error);REQUIRE_UNARY(submission);
    auto selected=f.scheduler->pop(f.error);REQUIRE_UNARY(selected && *selected==submission->id);
    constexpr std::uint64_t ticket=0xdef;
    ComponentJobScheduler::EffectHandler effects=[&](ComponentJobScheduler::Id id,
        const ComponentJobFrames::Boundary& boundary,std::string& detail,bool&,bool&){
        return f.scheduler->park_effect_in_turn(id,boundary,ticket,detail);
    };
    auto parked=f.scheduler->advance_with_effect(submission->id,32,effects,f.error);
    REQUIRE_UNARY(parked && parked->external_effect_parked && parked->external_effect_ticket==ticket);
    REQUIRE_UNARY(!f.scheduler->resume_parked_effect(submission->id,ticket,
        [&](const auto&,const auto&,auto&,std::string&)->bool{throw std::runtime_error("host effect callback failed");},f.error));
    REQUIRE_UNARY(f.tasks->state(submission->task,f.error)==ComponentTaskStore::State::Rejected);
    REQUIRE_UNARY(!f.scheduler->resume_parked_effect(submission->id,ticket,
        [&](const auto&,const auto&,auto&,std::string&){return true;},f.error));
    REQUIRE_UNARY(!f.scheduler->pop(f.error));
    const auto replacement=f.scheduler->submit_root(3,no_arguments,f.error);REQUIRE_UNARY(replacement);
    REQUIRE_UNARY(f.scheduler->cancel(replacement->id,f.error));
}
static void parked_external_effect_can_be_cancelled_and_released(){
    Fixture f(1);
    const std::span<const std::span<const std::uint64_t>> no_arguments{};
    const auto submission=f.scheduler->submit_root(3,no_arguments,f.error);REQUIRE_UNARY(submission);
    auto selected=f.scheduler->pop(f.error);REQUIRE_UNARY(selected && *selected==submission->id);
    constexpr std::uint64_t ticket=0xfed;
    ComponentJobScheduler::EffectHandler effects=[&](ComponentJobScheduler::Id id,
        const ComponentJobFrames::Boundary& boundary,std::string& detail,bool&,bool&){
        return f.scheduler->park_effect_in_turn(id,boundary,ticket,detail);
    };
    auto parked=f.scheduler->advance_with_effect(submission->id,32,effects,f.error);
    REQUIRE_UNARY(parked && parked->external_effect_parked && parked->external_effect_ticket==ticket);
    REQUIRE_UNARY(f.scheduler->cancel(submission->id,f.error));
    REQUIRE_UNARY(f.tasks->state(submission->task,f.error)==ComponentTaskStore::State::Cancelled);
    REQUIRE_UNARY(!f.scheduler->resume_parked_effect(submission->id,ticket,
        [&](const auto&,const auto&,auto&,std::string&){return true;},f.error));
    REQUIRE_UNARY(!f.scheduler->pop(f.error));
    const auto replacement=f.scheduler->submit_root(3,no_arguments,f.error);REQUIRE_UNARY(replacement);
    REQUIRE_UNARY(f.scheduler->cancel(replacement->id,f.error));
}
static void request_slot_ready_queue_intervals(){
    using Profile=ComponentCostProfile;
    auto* file=std::tmpfile();REQUIRE_UNARY(file!=nullptr);
    {
        Profile profile(file,profile_clock);
        {
            Fixture f(3,nullptr,&profile);
            profile.bind(f.p->source()->function_names());
            const auto first=f.admit(10),second=f.admit(20),removed=f.admit(30);
            auto& ledger=profile.request_tier_ledger();
            constexpr std::uint64_t first_request=71,second_request=72,removed_request=73;
            REQUIRE_UNARY(f.scheduler->bind_http_request_diagnostic(first.id,first_request));
            REQUIRE_UNARY(f.scheduler->bind_http_request_diagnostic(second.id,second_request));
            REQUIRE_UNARY(f.scheduler->bind_http_request_diagnostic(removed.id,removed_request));
            REQUIRE_UNARY(f.scheduler->cancel(removed.id,f.error));

            auto selected=f.scheduler->pop(f.error);REQUIRE_UNARY(selected && *selected==first.id);
            auto step=f.scheduler->advance(first.id,1,f.error);
            REQUIRE_UNARY(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Yield);
            selected=f.scheduler->pop(f.error);REQUIRE_UNARY(selected && *selected==first.id);
            step=f.scheduler->advance(first.id,32,f.error);
            REQUIRE_UNARY(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Return);
            REQUIRE_UNARY(f.scheduler->finish(first.id,f.error)==ComponentTaskStore::FailureKind::None);
            selected=f.scheduler->pop(f.error);REQUIRE_UNARY(selected && *selected==second.id);
            step=f.scheduler->advance(second.id,32,f.error);
            REQUIRE_UNARY(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Return);
            REQUIRE_UNARY(f.scheduler->finish(second.id,f.error)==ComponentTaskStore::FailureKind::None);

            REQUIRE_UNARY(!ledger.scheduler_ready_queue_incomplete());
            REQUIRE_UNARY(ledger.scheduler_ready_queue_size()==4);
            unsigned first_dequeues=0,second_dequeues=0,removed_count=0;
            for(std::size_t index=0;index<ledger.scheduler_ready_queue_size();++index){
                const auto& event=ledger.scheduler_ready_queue_entry(index);
                REQUIRE_UNARY(event.enqueued_at_ns>0 && event.unlinked_at_ns>=event.enqueued_at_ns &&
                    event.enqueue_depth>0 && event.unlink_depth>0);
                if(event.request_identity.request==first_request){
                    REQUIRE_UNARY(event.scheduler_slot==event.request_identity.slot &&
                        event.scheduler_generation==event.request_identity.generation && event.dequeued);
                    ++first_dequeues;
                }else if(event.request_identity.request==second_request){
                    REQUIRE_UNARY(event.scheduler_slot==event.request_identity.slot &&
                        event.scheduler_generation==event.request_identity.generation && event.dequeued);
                    ++second_dequeues;
                }else if(event.request_identity.request==removed_request){
                    REQUIRE_UNARY(event.scheduler_slot==event.request_identity.slot &&
                        event.scheduler_generation==event.request_identity.generation && !event.dequeued);
                    ++removed_count;
                }else{
                    REQUIRE_UNARY(false);
                }
            }
            REQUIRE_UNARY(first_dequeues==2 && second_dequeues==1 && removed_count==1);
        }
        profile.close();
    }
    REQUIRE_UNARY(std::fseek(file,0,SEEK_SET)==0);
    std::string output;char buffer[1024];
    while(auto count=std::fread(buffer,1,sizeof(buffer),file))output.append(buffer,count);
    REQUIRE_UNARY(output.find("\"schema\":\"vj.scheduler-ready-queue/v1\",\"incomplete\":false,\"capacity\":2048,\"droppedEvents\":0")!=std::string::npos);
    REQUIRE_UNARY(output.find("\"request\":71,\"requestOwner\":")!=std::string::npos);
    REQUIRE_UNARY(output.find("\"request\":72,\"requestOwner\":")!=std::string::npos);
    REQUIRE_UNARY(output.find("\"request\":73,\"requestOwner\":")!=std::string::npos);
    REQUIRE_UNARY(std::fclose(file)==0);
}
static void remove_first(){remove_job(0);}
static void remove_middle(){remove_job(1);}
static void remove_last(){remove_job(2);}

TEST_CASE("rotation") {
    rotation();
}

TEST_CASE("remove_first") {
    remove_first();
}

TEST_CASE("remove_middle") {
    remove_middle();
}

TEST_CASE("remove_last") {
    remove_last();
}

TEST_CASE("single_and_shutdown") {
    single_and_shutdown();
}

TEST_CASE("root_submission") {
    root_submission();
}

TEST_CASE("synchronous_root_oom_releases_unwindable_slot") {
    synchronous_root_oom_releases_unwindable_slot();
}

TEST_CASE("yield_to_host_rotates_running_job_without_losing_it") {
    yield_to_host_rotates_running_job_without_losing_it();
}
TEST_CASE("external_effect_ticket_parks_and_resumes_exact_continuation") {
    external_effect_ticket_parks_and_resumes_exact_continuation();
}
TEST_CASE("throwing_external_effect_completion_rejects_task_and_retires_slot") {
    throwing_external_effect_completion_rejects_task_and_retires_slot();
}
TEST_CASE("parked_external_effect_can_be_cancelled_and_released") {
    parked_external_effect_can_be_cancelled_and_released();
}

TEST_CASE("request_slot_ready_queue_intervals") {
    request_slot_ready_queue_intervals();
}

int main(int argc, char** argv) {
    return vj::test::run_doctest_modules(argc, argv, "component scheduler queue");
}
