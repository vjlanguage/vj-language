#include "vj/component_job_scheduler.hpp"
#include "vj/component_collection.hpp"
#include "doctest/doctest.h"
#include <cstdlib>
#include <iostream>
#include <new>
#include <future>
using namespace vj::engine::cpp;
static int allocation_budget=-1;
void* operator new(std::size_t n){if(allocation_budget==0){allocation_budget=-1;throw std::bad_alloc{};}if(allocation_budget>0)--allocation_budget;if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc{};}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void* p)noexcept{std::free(p);}
void operator delete[](void* p)noexcept{std::free(p);}
void operator delete(void* p,std::size_t)noexcept{std::free(p);}
void operator delete[](void* p,std::size_t)noexcept{std::free(p);}
static CheckedTypeNode node(IRTypeKind kind, std::vector<std::uint32_t> children = {}) {
    CheckedTypeNode result; result.kind = kind; result.children.assign(children.begin(), children.end());
    if (kind == IR_TYPE_STRUCT) for (std::size_t i = 0; i < result.children.size(); ++i)
        result.field_names.emplace_back("field" + std::to_string(i));
    return result;
}
static std::shared_ptr<const CheckedComponentProgram> program(bool fault_body=false) {
    std::string error;
    auto graph = CheckedTypeGraph::admit_owned({node(IR_TYPE_STRUCT, {1, 2}), node(IR_TYPE_I64), node(IR_TYPE_STRING),
        node(IR_TYPE_TASK, {0}), node(IR_TYPE_FUNCTION, {3, 0}), node(IR_TYPE_FUNCTION, {1}),
        node(IR_TYPE_FUNCTION, {1, 0}), node(IR_TYPE_VOID), node(IR_TYPE_TASK, {7}),
        node(IR_TYPE_FUNCTION, {8, 11}), node(IR_TYPE_FUNCTION, {1, 11}), node(IR_TYPE_STRUCT)}, {4,5,6,9,10}, error); REQUIRE_UNARY(graph);
    CheckedProgramTables tables;
    tables.function_signatures_ = {*graph->identity(5), *graph->identity(6), *graph->identity(4), *graph->identity(10), *graph->identity(9)};
    tables.function_results_ = {*graph->identity(1), *graph->identity(1), *graph->identity(0), *graph->identity(1), *graph->identity(7)};
    tables.checked_types_ = std::move(*graph);
    tables.function_names_ = {"entry", "spawnRecord", "recordTask", "spawnVoid", "voidTask", "awaitSpawnedRecord"}; tables.functions_.resize(6);
    auto& entry = tables.functions_[0]; entry.descriptor.value_count = 1; entry.descriptor.result_type = VJ_CPP_SCALAR_INT;
    entry.instructions = {{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=7}};
    entry.blocks = {{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_INT}}};
    for (auto caller : {1u, 3u}) {
        auto& body = tables.functions_[caller]; body.descriptor.value_count = 4; body.descriptor.local_count = 1;
        body.descriptor.result_type = VJ_CPP_SCALAR_INT; body.parameters = {{0,VJ_CPP_SCALAR_HANDLE,0}};
        body.instructions = {{.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=1,.result_type=VJ_CPP_SCALAR_FUNCTION,.immediate=caller+1,.target_function=caller+1},
            {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=2,.result_type=VJ_CPP_SCALAR_TASK,.left=1,.target_function=caller+1,.call_argument_count=1},
            {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=3,.result_type=VJ_CPP_SCALAR_INT,.immediate=7}};
        body.call_arguments = {{0}}; body.blocks = {{.instruction_count=3,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=3,.result_type=VJ_CPP_SCALAR_INT}}};
    }
    auto& record = tables.functions_[2]; record.descriptor.value_count = 1; record.descriptor.local_count = 1;
    record.descriptor.result_type = VJ_CPP_SCALAR_HANDLE; record.descriptor.asynchronous = 1;
    record.parameters = {{0,VJ_CPP_SCALAR_HANDLE,0}}; record.blocks = {{.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_HANDLE}}};
    auto& nothing = tables.functions_[4]; nothing.descriptor.value_count = 1; nothing.descriptor.local_count = 1;
    nothing.descriptor.result_type = VJ_CPP_SCALAR_VOID; nothing.descriptor.asynchronous = 1;
    nothing.parameters = {{0,VJ_CPP_SCALAR_HANDLE,0}}; nothing.blocks = {{.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID}}};
    if(fault_body)for(auto index:{2u,4u}){auto& body=tables.functions_[index];body.descriptor.value_count=3;
        body.instructions={{.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=1,.result_type=VJ_CPP_SCALAR_FUNCTION,.immediate=0,.target_function=0},
            {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=2,.result_type=VJ_CPP_SCALAR_INT,.left=1,.target_function=0}};body.blocks[0].instruction_count=2;}
    tables.function_signatures_.push_back(*tables.checked_types_.identity(4));
    tables.function_results_.push_back(*tables.checked_types_.identity(0));
    auto& awaited = tables.functions_[5]; awaited.descriptor.value_count = 4; awaited.descriptor.local_count = 1;
    awaited.descriptor.result_type = VJ_CPP_SCALAR_HANDLE; awaited.descriptor.asynchronous = 1;
    awaited.parameters = {{0,VJ_CPP_SCALAR_HANDLE,0}};
    awaited.instructions = {{.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=1,.result_type=VJ_CPP_SCALAR_FUNCTION,.immediate=2,.target_function=2},
        {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=2,.result_type=VJ_CPP_SCALAR_TASK,.left=1,.target_function=2,.call_argument_count=1},
        {.opcode=VJ_CPP_OPCODE_RESUME_VALUE,.result=3,.result_type=VJ_CPP_SCALAR_HANDLE}};
    awaited.call_arguments = {{0}};
    awaited.blocks = {{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_SUSPEND,.value=2,.first_block=1,
        .result_type=VJ_CPP_SCALAR_HANDLE,.result_type_index=*tables.checked_types_.identity(0)}},
        {.id=1,.first_instruction=2,.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=3,.result_type=VJ_CPP_SCALAR_HANDLE}}};
    auto source = CheckedSourceProgram::publish_tables(std::move(tables), error);
    if (!source) std::cerr << error << '\n'; REQUIRE_UNARY(source);
    auto result = CheckedComponentProgram::freeze(source, 4096, error);
    if (!result) std::cerr << error << '\n'; REQUIRE_UNARY(result); return result;
}
struct Context {
    std::shared_ptr<const CheckedComponentProgram> program;
    std::shared_ptr<ComponentHeap> heap;
    std::shared_ptr<ComponentTaskStore> tasks;
    int function_fault=0;
    std::optional<std::runtime_error> diagnostic_exception{};
    static bool validate(void* opaque, const CheckedValueLayouts& shapes, std::uint32_t shape, VjValue value, std::string& error) {
        const auto& context = *static_cast<Context*>(opaque);
        if (context.program->shapes().get() != &shapes) { error = "foreign shape owner"; return false; }
        if (shapes.graph().nodes()[shape].kind == IR_TYPE_FUNCTION){
            if(context.function_fault==1){error="function authority rejected";return false;}
            if(context.function_fault==2)throw std::bad_alloc{};
            if(context.function_fault==3)throw std::runtime_error("function authority exception");
            if(context.function_fault==4)throw 1;
            if(context.function_fault==5)throw *context.diagnostic_exception;
        }
        if (shapes.graph().nodes()[shape].kind == IR_TYPE_FUNCTION)
            return value.tag == VJ_VALUE_FUNCTION_ID && value.auxiliary == context.heap->arena_id() &&
                value.payload < context.program->functions().size() &&
                context.program->functions()[value.payload].signature == *shapes.graph().identity(shape);
        return shapes.graph().nodes()[shape].kind == IR_TYPE_TASK
            ? context.tasks->validate(shape, value, error) : context.heap->validate(shape, value, error);
    }
};
static void run(bool nothing,bool schedule=false,bool cancel_child=false,bool result_oom=false,int advance_fault=0){
    auto p=program(advance_fault!=0);std::string error;auto heap=std::make_shared<ComponentHeap>(p->shapes(),128,4096);auto tasks=ComponentTaskStore::create(p->shapes(),128,error);REQUIRE_UNARY(tasks);
    auto context=std::make_shared<Context>(Context{p,heap,tasks});auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{heap->arena_id(),tasks->arena_id(),context,Context::validate});
    REQUIRE_UNARY(heap->bind_references(refs,error) && tasks->bind_references(refs,error));auto roots=std::make_shared<ConstructionRoots>(refs);
    ComponentJobFrames parent(p->shapes(),refs,4096,128);const unsigned function=nothing?3:1;
    const auto function_plan=p->function_plan(function,error);REQUIRE_UNARY(function_plan && function_plan->frame);
    auto frame=parent.push(function_plan->frame,error);REQUIRE_UNARY(frame);
    std::optional<VjValue> text;
    if(nothing)REQUIRE_UNARY(parent.publish(*frame,0,{},error));
    else{ text=heap->make_string(*p->shapes()->graph().identity(2),"detached argument",error);REQUIRE_UNARY(text);const std::uint64_t words[]{42,text->payload};REQUIRE_UNARY(parent.publish(*frame,0,words,error));}
#ifdef VJ_TEST_JOB_BASELINE
    auto code=ComponentBaselineCode::compile(p,error);REQUIRE_UNARY(code);REQUIRE_UNARY(parent.bind_execution(*frame,p,function,error,code));
#else
    REQUIRE_UNARY(parent.bind_execution(*frame,p,function,error));
#endif
    REQUIRE_UNARY(parent.bind_tasks(tasks,error));REQUIRE_UNARY(!parent.prepare_async_child(*frame,roots,4096,128,error));
    auto boundary=parent.advance(*frame,32,error);REQUIRE_UNARY(boundary && boundary->action==ComponentJobFrames::Action::Effect);
    REQUIRE_UNARY(!parent.prepare_async_child(*frame,roots,1,1,error));
    REQUIRE_UNARY(!parent.with_value(*frame,2,[](auto){return true;},error));
    for(int budget=0;budget<24;++budget){
        allocation_budget=budget;std::unique_ptr<ComponentJobFrames::AsyncPreparation> prepared;
        try{prepared=parent.prepare_async_child(*frame,roots,4096,128,error);}catch(const std::bad_alloc&){}
        allocation_budget=-1;
        if(prepared){auto task=prepared->task();REQUIRE_UNARY(tasks->state(task,error)==ComponentTaskStore::State::Pending);prepared.reset();REQUIRE_UNARY(tasks->state(task,error)==ComponentTaskStore::State::Cancelled);}
        REQUIRE_UNARY(parent.depth()==1 && !parent.with_value(*frame,2,[](auto){return true;},error));
        REQUIRE_UNARY(!parent.advance(*frame,32,error)); // The pending Effect must be completed before advancing.
    }
    auto foreign_refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{heap->arena_id(),tasks->arena_id(),context,Context::validate});
    auto foreign_roots=std::make_shared<ConstructionRoots>(foreign_refs);REQUIRE_UNARY(!parent.prepare_async_child(*frame,foreign_roots,4096,128,error));
    {auto frozen=ConstructionRoots::freeze(roots,error);REQUIRE_UNARY(frozen && !parent.prepare_async_child(*frame,roots,4096,128,error));}
    {ComponentJobFrames::CollectionLease frozen(parent);REQUIRE_UNARY(!parent.prepare_async_child(*frame,roots,4096,128,error));}
    if(schedule){
        ComponentJobScheduler scheduler(p,refs,roots,tasks,2,4096,128),foreign_scheduler(p,refs,roots,tasks,1,4096,128);
        auto reservation=scheduler.reserve(error),duplicate=scheduler.reserve(error),foreign=foreign_scheduler.reserve(error);REQUIRE_UNARY(reservation && duplicate && foreign && !scheduler.reserve(error));
        std::unique_ptr<ComponentJobFrames> foreign_parent;std::promise<void> published,release;
        auto released=release.get_future();std::thread owner_thread([&]{foreign_parent=std::make_unique<ComponentJobFrames>(p->shapes(),refs,4096,128);published.set_value();released.wait();foreign_parent.reset();});
        published.get_future().wait();REQUIRE_UNARY(!scheduler.prepare(*reservation,*foreign_parent,*frame,error));release.set_value();owner_thread.join();
        REQUIRE_UNARY(!ComponentJobScheduler::enumerate(nullptr,nullptr,nullptr,error));
        REQUIRE_UNARY(!scheduler.prepare(*foreign,parent,*frame,error));
        REQUIRE_UNARY(scheduler.prepare(*reservation,parent,*frame,error) && scheduler.prepare(*duplicate,parent,*frame,error));
        REQUIRE_UNARY(!scheduler.prepare(*reservation,parent,*frame,error));REQUIRE_UNARY(!scheduler.pop(error));
        auto global_roots=roots->root_source();auto scheduled_roots=scheduler.root_source(&global_roots);
        std::vector<VjValue> unleased;REQUIRE_UNARY(!materialize_root_sources(&scheduled_roots,unleased,error));
        {ComponentJobScheduler::CollectionLease frozen_jobs(scheduler);auto frozen=ConstructionRoots::freeze(roots,error);
            REQUIRE_UNARY(frozen && ComponentCollector::collect(*heap,tasks.get(),&scheduled_roots,error));REQUIRE_UNARY(!scheduler.reserve(error));REQUIRE_UNARY(!scheduler.commit(*reservation,parent,error));}
        allocation_budget=0;auto id=scheduler.commit(*reservation,parent,error);allocation_budget=-1;REQUIRE_UNARY(id);
        REQUIRE_UNARY(!scheduler.commit(*reservation,parent,error));REQUIRE_UNARY(!scheduler.commit(*duplicate,parent,error));duplicate.reset();
        VjValue task{VJ_VALUE_TASK_HANDLE,tasks->arena_id(),0};REQUIRE_UNARY(parent.with_value(*frame,2,[&](auto words){task.payload=words[0];return true;},error));
        REQUIRE_UNARY(tasks->state(task,error)==ComponentTaskStore::State::Pending);
        auto available=scheduler.reserve(error);REQUIRE_UNARY(available);available.reset();
        auto ready=scheduler.pop(error);REQUIRE_UNARY(ready && !scheduler.pop(error));
        auto returned=parent.advance(*frame,32,error);REQUIRE_UNARY(returned && returned->action==ComponentJobFrames::Action::Return);REQUIRE_UNARY(parent.pop(*frame,error));
        {ComponentJobScheduler::CollectionLease frozen_jobs(scheduler);auto frozen=ConstructionRoots::freeze(roots,error);REQUIRE_UNARY(frozen && ComponentCollector::collect(*heap,tasks.get(),&scheduled_roots,error));}
        REQUIRE_UNARY(tasks->state(task,error)==ComponentTaskStore::State::Pending);if(text)REQUIRE_UNARY(heap->string(*text,error)=="detached argument");
        if(cancel_child){REQUIRE_UNARY(scheduler.cancel(*ready,error) && !scheduler.cancel(*id,error) && !scheduler.advance(*id,32,error));
            REQUIRE_UNARY(tasks->state(task,error)==ComponentTaskStore::State::Cancelled);
            {auto frozen=ConstructionRoots::freeze(roots,error);REQUIRE_UNARY(frozen && ComponentCollector::collect(*heap,tasks.get(),&global_roots,error));}
            REQUIRE_UNARY(!tasks->state(task,error));if(text)REQUIRE_UNARY(!heap->string(*text,error));return;}
        REQUIRE_UNARY(!scheduler.finish(*ready,error)); // Return must execute before settlement.
        REQUIRE_UNARY(tasks->state(task,error)==ComponentTaskStore::State::Pending);
        REQUIRE_UNARY(!scheduler.advance(*ready,0,error));REQUIRE_UNARY(tasks->state(task,error)==ComponentTaskStore::State::Pending);
        ComponentReadyQueue observer;auto observed=observer.token(error);REQUIRE_UNARY(observed && tasks->watch(task,observed,error));
        if(advance_fault==5)context->diagnostic_exception.emplace(std::string(512,'e'));
        context->function_fault=advance_fault;if(advance_fault==2 || advance_fault==5)allocation_budget=0;
        auto result=scheduler.advance(*ready,32,error);allocation_budget=-1;context->function_fault=0;
        if(advance_fault){const auto kind=(advance_fault==2 || advance_fault==5)?ComponentTaskStore::FailureKind::OutOfMemory:ComponentTaskStore::FailureKind::Execution;
            REQUIRE_UNARY(result && !result->boundary && result->failure==kind && tasks->state(task,error)==ComponentTaskStore::State::Rejected && tasks->failure_kind(task,error)==kind);
            auto event=observer.pop(error);REQUIRE_UNARY(event.get()==observed.get());REQUIRE_UNARY(!scheduler.advance(*id,32,error));
            if(advance_fault==3)REQUIRE_UNARY(tasks->diagnostic(task,error)=="function authority exception");
            if(advance_fault==4)REQUIRE_UNARY(tasks->diagnostic(task,error)=="unclassified execution failure");
            const RootSource consumer{&global_roots,&task,[](const void* raw,RootSink sink,void* opaque,std::string& detail){return sink(opaque,std::span(static_cast<const VjValue*>(raw),1),detail);}};
            {auto frozen=ConstructionRoots::freeze(roots,error);REQUIRE_UNARY(frozen && ComponentCollector::collect(*heap,tasks.get(),&consumer,error));}
            if(text)REQUIRE_UNARY(!heap->string(*text,error));return;
        }
        REQUIRE_UNARY(result && result->boundary && result->boundary->action==ComponentJobFrames::Action::Return && result->failure==ComponentTaskStore::FailureKind::None);
        if(result_oom){allocation_budget=0;auto completion=scheduler.finish(*ready,error);allocation_budget=-1;
            REQUIRE_UNARY(completion==ComponentTaskStore::FailureKind::OutOfMemory);
            REQUIRE_UNARY(tasks->state(task,error)==ComponentTaskStore::State::Rejected && tasks->failure_kind(task,error)==ComponentTaskStore::FailureKind::OutOfMemory);
            auto event=observer.pop(error);REQUIRE_UNARY(event.get()==observed.get());REQUIRE_UNARY(!scheduler.advance(*id,32,error));return;}
        REQUIRE_UNARY(scheduler.finish(*ready,error)==ComponentTaskStore::FailureKind::None && !scheduler.finish(*id,error) && !scheduler.advance(*id,32,error));
        REQUIRE_UNARY(tasks->state(task,error)==ComponentTaskStore::State::Fulfilled);
        const RootSource consumer{&global_roots,&task,[](const void* context,RootSink sink,void* opaque,std::string& detail){return sink(opaque,std::span(static_cast<const VjValue*>(context),1),detail);}};
        {auto frozen=ConstructionRoots::freeze(roots,error);REQUIRE_UNARY(frozen && ComponentCollector::collect(*heap,tasks.get(),&consumer,error));}
        REQUIRE_UNARY(tasks->borrow_result(task,[&](auto words,std::string& detail){return nothing?words.empty():words.size()==2 && words[0]==42 && heap->string({VJ_VALUE_HEAP_HANDLE,heap->arena_id(),words[1]},detail)=="detached argument";},error));
        std::optional<ComponentJobScheduler::Reservation> outliving;
        {ComponentJobScheduler temporary(p,refs,roots,tasks,1,4096,128);auto held=temporary.reserve(error);REQUIRE_UNARY(held);outliving.emplace(std::move(*held));}
        outliving.reset(); // Shutdown safely invalidates retained reservations.
        auto recycled=scheduler.reserve(error);REQUIRE_UNARY(recycled);REQUIRE_UNARY(!scheduler.advance(*id,32,error));
        bool rejected=false;std::thread wrong_thread([&]{std::string detail;rejected=!scheduler.reserve(detail);});wrong_thread.join();REQUIRE_UNARY(rejected);
        foreign.reset();recycled.reset();
        REQUIRE_UNARY(scheduler.shutdown(error));
        REQUIRE_UNARY(foreign_scheduler.shutdown(error));
        return;
    }
    auto prepared=parent.prepare_async_child(*frame,roots,4096,128,error);REQUIRE_UNARY(prepared);const auto task=prepared->task();
    REQUIRE_UNARY(tasks->state(task,error)==ComponentTaskStore::State::Pending && !parent.with_value(*frame,2,[](auto){return true;},error));
    auto global_roots=roots->root_source();auto child_roots=prepared->root_source(&global_roots);
    {auto frozen_child=prepared->freeze();auto frozen=ConstructionRoots::freeze(roots,error);REQUIRE_UNARY(frozen && ComponentCollector::collect(*heap,tasks.get(),&child_roots,error));}
    REQUIRE_UNARY(tasks->state(task,error)==ComponentTaskStore::State::Pending);
    if(text)REQUIRE_UNARY(heap->string(*text,error)=="detached argument");
    // Parent destruction cannot invalidate the independently owned preparation.
    REQUIRE_UNARY(parent.pop(*frame,error));REQUIRE_UNARY(!parent.prepare_async_child(*frame,roots,4096,128,error));
    {auto frozen_child=prepared->freeze();auto frozen=ConstructionRoots::freeze(roots,error);REQUIRE_UNARY(frozen && ComponentCollector::collect(*heap,tasks.get(),&child_roots,error));}
    if(text)REQUIRE_UNARY(heap->string(*text,error)=="detached argument");
    prepared.reset();REQUIRE_UNARY(tasks->state(task,error)==ComponentTaskStore::State::Cancelled);
    {auto frozen=ConstructionRoots::freeze(roots,error);REQUIRE_UNARY(frozen && ComponentCollector::collect(*heap,tasks.get(),&global_roots,error));}
    REQUIRE_UNARY(!tasks->state(task,error));if(text)REQUIRE_UNARY(!heap->string(*text,error));
}

TEST_CASE("Detached record preparation survives parent destruction") {
    run(false);
}

TEST_CASE("Detached void preparation survives parent destruction") {
    run(true);
}

TEST_CASE("Scheduled record tasks preserve captured values") {
    run(false, true);
}

TEST_CASE("Scheduled void tasks settle without result words") {
    run(true, true);
}

TEST_CASE("Scheduled record tasks release captured values after cancellation") {
    run(false, true, true);
}

TEST_CASE("Scheduled void tasks retire after cancellation") {
    run(true, true, true);
}

TEST_CASE("Record task settlement reports allocation failure") {
    run(false, true, false, true);
}

TEST_CASE("Void task settlement reports allocation failure") {
    run(true, true, false, true);
}

TEST_CASE("The scheduler rejects tasks when advancing fails") {
    for (int fault = 1; fault <= 5; ++fault) {
        run(false, true, false, false, fault);
        run(true, true, false, false, fault);
    }
}
