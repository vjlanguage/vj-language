#include "vj/component_job_scheduler.hpp"
#include "vj/component_collection.hpp"
#include "vj/component_cost_profile.hpp"
#include "support/isolated_module_runner.hpp"
#include "doctest/doctest.h"
#include "isolated_doctest.hpp"
#include <cstdio>
#include <cstdlib>
#include <new>
#include <string_view>
using namespace vj::engine::cpp;
static bool allocation_disabled=false;
static std::uint64_t profile_clock(){return 0;}
void* operator new(std::size_t n){if(allocation_disabled)throw std::bad_alloc{};if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc{};}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void* p)noexcept{std::free(p);}
void operator delete[](void* p)noexcept{std::free(p);}
void operator delete(void* p,std::size_t)noexcept{std::free(p);}
void operator delete[](void* p,std::size_t)noexcept{std::free(p);}
static CheckedTypeNode node(IRTypeKind kind,std::vector<unsigned> children={}){CheckedTypeNode n;n.kind=kind;n.children.assign(children.begin(), children.end());return n;}
static std::shared_ptr<const CheckedComponentProgram> program(bool loop=false){
    std::string error;auto record=node(IR_TYPE_STRUCT,{8,0});record.field_names={"number","text"};auto graph=CheckedTypeGraph::admit_owned({node(IR_TYPE_STRING),node(IR_TYPE_VOID),node(IR_TYPE_TASK,{0}),node(IR_TYPE_TASK,{1}),node(IR_TYPE_FUNCTION,{1}),node(IR_TYPE_FUNCTION,{2,2}),node(IR_TYPE_FUNCTION,{3,3}),record,node(IR_TYPE_I64),node(IR_TYPE_TASK,{7}),node(IR_TYPE_FUNCTION,{9,9})},{4,5,6,10},error);REQUIRE_UNARY(graph);
    const auto stringWord=*graph->identity(0),voidWord=*graph->identity(1),recordWord=*graph->identity(7);
    CheckedProgramTables t;t.function_signatures_={*graph->identity(4),*graph->identity(5),*graph->identity(6),*graph->identity(10)};t.function_results_={voidWord,stringWord,voidWord,recordWord};t.checked_types_=std::move(*graph);t.function_names_={"entry","awaitString","awaitVoid","awaitRecord"};t.functions_.resize(7);
    t.functions_[0].descriptor.result_type=VJ_CPP_SCALAR_VOID;t.functions_[0].blocks={{.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID}}};
    for(unsigned f=1;f<=3;++f){auto& b=t.functions_[f];const bool nothing=f==2;const auto scalar=nothing?VJ_CPP_SCALAR_VOID:f==3?VJ_CPP_SCALAR_HANDLE:VJ_CPP_SCALAR_STRING;
        b.descriptor.value_count=nothing?1:2;b.descriptor.local_count=1;b.descriptor.result_type=scalar;b.descriptor.asynchronous=1;b.parameters={{0,VJ_CPP_SCALAR_TASK,0}};
        b.instructions={{.opcode=VJ_CPP_OPCODE_RESUME_VALUE,.result=nothing?UINT32_MAX:1u,.result_type=scalar}};
        b.blocks={{.terminator={.kind=VJ_CPP_TERMINATOR_SUSPEND,.value=0,.first_block=1,.result_type=scalar,.result_type_index=nothing?voidWord:f==3?recordWord:stringWord}},
            {.id=1,.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=nothing?UINT32_MAX:1u,.result_type=scalar}}};
    }
    for(unsigned f=1;f<=3;++f){
        const unsigned taskShape=f==2?3:f==3?9:2;
        t.function_signatures_.push_back(t.function_signatures_[f]);
        t.function_results_.push_back(*t.checked_types_.identity(taskShape));
        CheckedProgramTables::append_candidate_string(t.function_names_, "spawnAwait"+std::to_string(f));
        auto& caller=t.functions_[f+3];caller.descriptor.value_count=3;
        caller.descriptor.local_count=1;caller.descriptor.result_type=VJ_CPP_SCALAR_TASK;
        caller.parameters={{0,VJ_CPP_SCALAR_TASK,0}};
        caller.instructions={{.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=1,.result_type=VJ_CPP_SCALAR_FUNCTION,.immediate=f,.target_function=f},
            {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=2,.result_type=VJ_CPP_SCALAR_TASK,.left=1,.target_function=f,.call_argument_count=1}};
        caller.call_arguments={{0}};
        caller.blocks={{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=2,.result_type=VJ_CPP_SCALAR_TASK}}};
    }
    if(loop)t.functions_[1].blocks[1].terminator={.kind=VJ_CPP_TERMINATOR_BRANCH,.first_block=0};
    auto source=CheckedSourceProgram::publish_tables(std::move(t),error);REQUIRE_UNARY(source);auto p=CheckedComponentProgram::freeze(source,4096,error);REQUIRE_UNARY(p);;
    return p;
}
struct Context {
    std::shared_ptr<const CheckedComponentProgram> program;
    std::shared_ptr<ComponentHeap> heap;
    std::shared_ptr<ComponentTaskStore> tasks;
    static bool validate(void* raw,const CheckedValueLayouts& shapes,unsigned shape,VjValue value,std::string& error){
        auto& c=*static_cast<Context*>(raw);if(c.program->shapes().get()!=&shapes)return false;
        if(shapes.graph().nodes()[shape].kind==IR_TYPE_FUNCTION)
            return value.tag==VJ_VALUE_FUNCTION_ID && value.auxiliary==c.heap->arena_id() &&
                value.payload<c.program->functions().size() && c.program->functions()[value.payload].signature==*shapes.graph().identity(shape);
        return shapes.graph().nodes()[shape].kind==IR_TYPE_TASK?c.tasks->validate(shape,value,error):c.heap->validate(shape,value,error);
    }
};
// This fixture exercises actual async call admission followed by scheduler-owned
// suspension. Both execution engines use the same external Task producer.
static void run(unsigned kind,bool immediate,unsigned outcome=0,bool repeat=false,bool issue_oom=false,bool resume_oom=false,unsigned shutdown=0,
    ComponentCostProfile* cost_profile=nullptr,std::uint64_t request=0){
    auto p=program(repeat);std::string error;error.reserve(1024);
    if(cost_profile)cost_profile->bind(p->source()->function_names());
    REQUIRE_UNARY(p->ensure_function_plan(kind + 4u, error));
    auto heap=std::make_shared<ComponentHeap>(p->shapes(),64,4096);
    auto tasks=ComponentTaskStore::create(p->shapes(),64,error);REQUIRE_UNARY(tasks);
    auto context=std::make_shared<Context>(Context{p,heap,tasks});
    auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{heap->arena_id(),tasks->arena_id(),context,Context::validate});
    REQUIRE_UNARY(heap->bind_references(refs,error) && tasks->bind_references(refs,error));
    auto roots=std::make_shared<ConstructionRoots>(refs);
    const unsigned function=kind+1,taskShape=kind==1?3:kind==2?9:2,resultShape=kind==1?1:kind==2?7:0;
    const auto identity=[&](unsigned shape){return *p->shapes()->graph().identity(shape);};
    auto input=tasks->pending(identity(taskShape),error);REQUIRE_UNARY(input);
    auto scheduler_owner=std::make_unique<ComponentJobScheduler>(p,refs,roots,tasks,1,4096,128,
        std::shared_ptr<ComponentEnvironmentStore>{},std::shared_ptr<ConstructionRoots>{},
        std::shared_ptr<ComponentModuleState>{},nullptr,cost_profile);
    auto& scheduler=*scheduler_owner;
    auto admit=[&](){
        ComponentJobFrames parent(p->shapes(),refs,4096,128);auto caller=parent.push(p->functions()[function+3].executable->frame,error);REQUIRE_UNARY(caller);
        const std::uint64_t words[]{input->task.payload};REQUIRE_UNARY(parent.publish(*caller,0,words,error));
#ifdef VJ_TEST_JOB_BASELINE
        auto code=ComponentBaselineCode::compile(p,error);REQUIRE_UNARY(code);REQUIRE_UNARY(parent.bind_execution(*caller,p,function+3,error,code));
#else
        REQUIRE_UNARY(parent.bind_execution(*caller,p,function+3,error));
#endif
        REQUIRE_UNARY(parent.bind_tasks(tasks,error));auto boundary=parent.advance(*caller,32,error);REQUIRE_UNARY(boundary && boundary->action==ComponentJobFrames::Action::Effect);
        auto reservation=scheduler.reserve(error);REQUIRE_UNARY(reservation && scheduler.prepare(*reservation,parent,*caller,error));
        auto id=scheduler.commit(*reservation,parent,error);REQUIRE_UNARY(id);
        VjValue output{VJ_VALUE_TASK_HANDLE,tasks->arena_id(),0};REQUIRE_UNARY(parent.with_value(*caller,2,[&](auto result){output.payload=result[0];return true;},error));
        boundary=parent.advance(*caller,32,error);REQUIRE_UNARY(boundary && boundary->action==ComponentJobFrames::Action::Return);REQUIRE_UNARY(parent.pop(*caller,error));
        return std::pair(*id,output);
    };
    auto [id,output]=admit();
    if(request)scheduler.bind_http_request_diagnostic(id,request);
    if(shutdown==2){scheduler_owner.reset();REQUIRE_UNARY(tasks->state(output,error)==ComponentTaskStore::State::Cancelled);REQUIRE_UNARY(tasks->state(input->task,error)==ComponentTaskStore::State::Pending);return;}
    auto ready=scheduler.pop(error);REQUIRE_UNARY(ready);
    std::optional<VjValue> text;
    auto settle_input=[&](){
        if(outcome==1 || resume_oom){REQUIRE_UNARY(input->resolver->reject(std::string(512,'e'),error));return;}
        if(outcome==2){REQUIRE_UNARY(input->resolver->cancel(error));return;}
        auto result=ValueConstruction::create(p->shapes(),roots,identity(resultShape),error);REQUIRE_UNARY(result);
        if(kind==1)REQUIRE_UNARY(result->write({},std::span<const std::uint64_t>{},error));
        else{ text=heap->make_string(identity(0),"scheduler awaited result",error);REQUIRE_UNARY(text);
            if(kind==2){const std::uint64_t words[]{42,text->payload};REQUIRE_UNARY(result->write({},words,error));}
            else{const std::uint64_t words[]{text->payload};REQUIRE_UNARY(result->write({},words,error));}}
        REQUIRE_UNARY(input->resolver->fulfill(*result,error));
    };
    if(immediate)settle_input();
    if(issue_oom)allocation_disabled=true;
    auto step=scheduler.advance(*ready,32,error);allocation_disabled=false;
    if(issue_oom){REQUIRE_UNARY(step && !step->boundary && step->failure==ComponentTaskStore::FailureKind::OutOfMemory);
        REQUIRE_UNARY(tasks->state(output,error)==ComponentTaskStore::State::Rejected && tasks->failure_kind(output,error)==ComponentTaskStore::FailureKind::OutOfMemory);
        if(!immediate)settle_input();REQUIRE_UNARY(scheduler.pump_notifications(error)==0 && !scheduler.advance(id,32,error));return;}
    REQUIRE_UNARY(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Await);
    REQUIRE_UNARY(!scheduler.advance(id,32,error) && !scheduler.pop(error));
    auto globals=roots->root_source();auto scheduled=scheduler.root_source(&globals);
    {ComponentJobScheduler::CollectionLease frozen_jobs(scheduler);auto frozen=ConstructionRoots::freeze(roots,error);
        REQUIRE_UNARY(frozen && ComponentCollector::collect(*heap,tasks.get(),&scheduled,error));REQUIRE_UNARY(!scheduler.pump_notifications(error));}
    if(shutdown==1){scheduler_owner.reset();REQUIRE_UNARY(tasks->state(output,error)==ComponentTaskStore::State::Cancelled);if(!immediate)settle_input();REQUIRE_UNARY(tasks->state(input->task,error)==ComponentTaskStore::State::Fulfilled);return;}
    if(outcome==3){REQUIRE_UNARY(scheduler.cancel(id,error));if(!immediate)settle_input();REQUIRE_UNARY(scheduler.pump_notifications(error)==0);
        REQUIRE_UNARY(tasks->state(output,error)==ComponentTaskStore::State::Cancelled && !scheduler.advance(id,32,error));
        auto [replacement,replacement_output]=admit();auto next=scheduler.pop(error);REQUIRE_UNARY(next && !scheduler.advance(id,32,error));
        step=scheduler.advance(*next,32,error);REQUIRE_UNARY(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Await);
        REQUIRE_UNARY(scheduler.pump_notifications(error)==1);next=scheduler.pop(error);REQUIRE_UNARY(next);step=scheduler.advance(*next,32,error);
        REQUIRE_UNARY(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Return);
        REQUIRE_UNARY(scheduler.finish(*next,error)==ComponentTaskStore::FailureKind::None);
        REQUIRE_UNARY(tasks->state(replacement_output,error)==ComponentTaskStore::State::Fulfilled && !scheduler.advance(replacement,32,error));return;
    }
    if(!immediate)settle_input();
    allocation_disabled=true;auto count=scheduler.pump_notifications(error);allocation_disabled=false;
    REQUIRE_UNARY(count==1 && scheduler.pump_notifications(error)==0);
    if(outcome==4){allocation_disabled=true;
        const bool cancelled = scheduler.cancel(id,error);
        allocation_disabled=false;
        REQUIRE(cancelled);
        REQUIRE_UNARY(!scheduler.pop(error) && tasks->state(output,error)==ComponentTaskStore::State::Cancelled);
        REQUIRE_UNARY(tasks->state(input->task,error)==ComponentTaskStore::State::Fulfilled && !scheduler.advance(id,32,error));return;}
    ready=scheduler.pop(error);REQUIRE_UNARY(ready && !scheduler.pop(error));
    {ComponentJobScheduler::CollectionLease frozen_jobs(scheduler);auto frozen=ConstructionRoots::freeze(roots,error);REQUIRE_UNARY(frozen && ComponentCollector::collect(*heap,tasks.get(),&scheduled,error));}
    allocation_disabled=resume_oom || (!repeat && outcome==0);step=scheduler.advance(*ready,32,error);allocation_disabled=false;
    if(outcome==1 || outcome==2 || resume_oom){REQUIRE_UNARY(step && !step->boundary);
        // Diagnostic allocation failure remains distinguishable from ordinary
        // input rejection or cancellation.
        const auto failure=resume_oom?ComponentTaskStore::FailureKind::OutOfMemory:ComponentTaskStore::FailureKind::Execution;
        REQUIRE_UNARY(step->failure==failure && tasks->failure_kind(output,error)==failure && tasks->state(output,error)==ComponentTaskStore::State::Rejected);
        REQUIRE_UNARY(!scheduler.advance(id,32,error));return;
    }
    if(repeat){
        REQUIRE_UNARY(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Await);
        REQUIRE_UNARY(scheduler.pump_notifications(error)==1);ready=scheduler.pop(error);REQUIRE_UNARY(ready);
        step=scheduler.advance(*ready,32,error);REQUIRE_UNARY(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Await);
        REQUIRE_UNARY(scheduler.cancel(id,error) && scheduler.pump_notifications(error)==0);
        REQUIRE_UNARY(tasks->state(output,error)==ComponentTaskStore::State::Cancelled);return;
    }
    REQUIRE_UNARY(step && step->boundary && step->boundary->action==ComponentJobFrames::Action::Return);
    REQUIRE_UNARY(scheduler.finish(*ready,error)==ComponentTaskStore::FailureKind::None);
    REQUIRE_UNARY(tasks->state(output,error)==ComponentTaskStore::State::Fulfilled && !scheduler.advance(id,32,error));
    const RootSource consumer{&globals,&output,[](const void* raw,RootSink sink,void* opaque,std::string& detail){return sink(opaque,std::span(static_cast<const VjValue*>(raw),1),detail);}};
    {auto frozen=ConstructionRoots::freeze(roots,error);REQUIRE_UNARY(frozen && ComponentCollector::collect(*heap,tasks.get(),&consumer,error));}
    REQUIRE_UNARY(tasks->borrow_result(output,[&](auto words,std::string& detail){if(kind==1)return words.empty();
        return heap->string({VJ_VALUE_HEAP_HANDLE,heap->arena_id(),words[kind==2?1:0]},detail)=="scheduler awaited result" && (kind!=2 || words[0]==42);},error));
}
static void require_request_await_attribution(){
    auto* file=std::tmpfile();REQUIRE_UNARY(file);
    ComponentCostProfile profile(file,profile_clock);
    run(0,false,0,false,false,false,0,&profile,42);
    profile.close();
    REQUIRE_UNARY(std::fseek(file,0,SEEK_SET)==0);
    std::string output;char buffer[1024];
    while(const auto count=std::fread(buffer,1,sizeof(buffer),file))output.append(buffer,count);
    REQUIRE_UNARY(!std::ferror(file));
    const auto request=output.find("\"request\":42,");REQUIRE_UNARY(request!=std::string::npos);
    const auto suspended=output.find("\"schedulerAwaitSuspendedNs\":",request);
    REQUIRE_UNARY(suspended!=std::string::npos);
    unsigned long long elapsed=0,count=0;
    REQUIRE_UNARY(std::sscanf(output.c_str()+suspended,
        "\"schedulerAwaitSuspendedNs\":%llu,\"schedulerAwaitSuspensionCount\":%llu",
        &elapsed,&count)==2);
    REQUIRE_UNARY(count==1);
    REQUIRE_UNARY(std::fclose(file)==0);
}

TEST_CASE("kind_0_deferred_fulfill") {
    run(0, false);
}

TEST_CASE("kind_0_immediate_fulfill") {
    run(0, true);
}

TEST_CASE("kind_0_deferred_reject") {
    run(0, false, 1);
}

TEST_CASE("kind_0_deferred_cancel") {
    run(0, false, 2);
}

TEST_CASE("kind_0_deferred_cancel_replacement") {
    run(0, false, 3);
}

TEST_CASE("kind_0_immediate_cancel_replacement") {
    run(0, true, 3);
}

TEST_CASE("kind_0_deferred_cancel_after_notification") {
    run(0, false, 4);
}

TEST_CASE("kind_0_immediate_cancel_after_notification") {
    run(0, true, 4);
}

TEST_CASE("kind_0_deferred_issue_oom") {
    run(0, false, 0, false, true);
}

TEST_CASE("kind_0_immediate_issue_oom") {
    run(0, true, 0, false, true);
}

TEST_CASE("kind_0_deferred_resume_oom") {
    run(0, false, 0, false, false, true);
}

TEST_CASE("kind_0_deferred_shutdown") {
    run(0, false, 0, false, false, false, 1);
}

TEST_CASE("kind_0_immediate_shutdown") {
    run(0, true, 0, false, false, false, 1);
}

TEST_CASE("kind_0_shutdown_before_start") {
    run(0, false, 0, false, false, false, 2);
}

TEST_CASE("kind_1_deferred_fulfill") {
    run(1, false);
}

TEST_CASE("kind_1_immediate_fulfill") {
    run(1, true);
}

TEST_CASE("kind_1_deferred_reject") {
    run(1, false, 1);
}

TEST_CASE("kind_1_deferred_cancel") {
    run(1, false, 2);
}

TEST_CASE("kind_1_deferred_cancel_replacement") {
    run(1, false, 3);
}

TEST_CASE("kind_1_immediate_cancel_replacement") {
    run(1, true, 3);
}

TEST_CASE("kind_1_deferred_cancel_after_notification") {
    run(1, false, 4);
}

TEST_CASE("kind_1_immediate_cancel_after_notification") {
    run(1, true, 4);
}

TEST_CASE("kind_1_deferred_issue_oom") {
    run(1, false, 0, false, true);
}

TEST_CASE("kind_1_immediate_issue_oom") {
    run(1, true, 0, false, true);
}

TEST_CASE("kind_1_deferred_resume_oom") {
    run(1, false, 0, false, false, true);
}

TEST_CASE("kind_1_deferred_shutdown") {
    run(1, false, 0, false, false, false, 1);
}

TEST_CASE("kind_1_immediate_shutdown") {
    run(1, true, 0, false, false, false, 1);
}

TEST_CASE("kind_1_shutdown_before_start") {
    run(1, false, 0, false, false, false, 2);
}

TEST_CASE("kind_2_deferred_fulfill") {
    run(2, false);
}

TEST_CASE("kind_2_immediate_fulfill") {
    run(2, true);
}

TEST_CASE("kind_2_deferred_reject") {
    run(2, false, 1);
}

TEST_CASE("kind_2_deferred_cancel") {
    run(2, false, 2);
}

TEST_CASE("kind_2_deferred_cancel_replacement") {
    run(2, false, 3);
}

TEST_CASE("kind_2_immediate_cancel_replacement") {
    run(2, true, 3);
}

TEST_CASE("kind_2_deferred_cancel_after_notification") {
    run(2, false, 4);
}

TEST_CASE("kind_2_immediate_cancel_after_notification") {
    run(2, true, 4);
}

TEST_CASE("kind_2_deferred_issue_oom") {
    run(2, false, 0, false, true);
}

TEST_CASE("kind_2_immediate_issue_oom") {
    run(2, true, 0, false, true);
}

TEST_CASE("kind_2_deferred_resume_oom") {
    run(2, false, 0, false, false, true);
}

TEST_CASE("kind_2_deferred_shutdown") {
    run(2, false, 0, false, false, false, 1);
}

TEST_CASE("kind_2_immediate_shutdown") {
    run(2, true, 0, false, false, false, 1);
}

TEST_CASE("kind_2_shutdown_before_start") {
    run(2, false, 0, false, false, false, 2);
}

TEST_CASE("repeated_await_then_cancel") {
    run(0,true,0,true);
}

TEST_CASE("request_await_to_ready_attribution") {
    require_request_await_attribution();
}

int main(int argc, char** argv) {
    return vj::test::run_doctest_modules(argc, argv, "component scheduler await");
}
