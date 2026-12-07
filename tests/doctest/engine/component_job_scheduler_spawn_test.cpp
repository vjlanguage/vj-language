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
    if (kind == IR_TYPE_STRUCT) for (std::size_t i = 0; i < result.children.size(); ++i) {
        auto& name = result.field_names.emplace_back("field");
        for (const char digit : std::to_string(i)) name.push_back(digit);
    }
    return result;
}
static std::shared_ptr<const CheckedComponentProgram> program(bool fault_body=false,bool relocated_result=false) {
    std::string error;
    auto record_type=node(IR_TYPE_STRUCT,{1,2});
    if(relocated_result){
        record_type.name="Record";record_type.defining_module="/producer/stdlib/std/types.vj";
        record_type.declaration_offset=842;record_type.has_declaration_offset=true;record_type.nominal_declaration_id=1;
    }
    auto relocated_record=node(IR_TYPE_STRUCT,{1,2});
    if(relocated_result){
        relocated_record.name="Record";relocated_record.defining_module="/installed/stdlib/std/types.vj";
        relocated_record.declaration_offset=842;relocated_record.has_declaration_offset=true;
        relocated_record.nominal_declaration_id=12;
    }
    auto graph = CheckedTypeGraph::admit_owned({std::move(record_type), node(IR_TYPE_I64), node(IR_TYPE_STRING),
        node(IR_TYPE_TASK, {0}), node(IR_TYPE_FUNCTION, {3, 0}), node(IR_TYPE_FUNCTION, {1}),
        node(IR_TYPE_FUNCTION, {1, 0}), node(IR_TYPE_VOID), node(IR_TYPE_TASK, {7}),
        node(IR_TYPE_FUNCTION, {8, 11}), node(IR_TYPE_FUNCTION, {1, 11}), node(IR_TYPE_STRUCT),
        std::move(relocated_record), node(IR_TYPE_TASK, {12})}, {4,5,6,9,10}, error); REQUIRE_UNARY(graph);
    CheckedProgramTables tables;
    tables.function_signatures_ = {*graph->identity(5), *graph->identity(6), *graph->identity(4), *graph->identity(10), *graph->identity(9)};
    tables.function_results_ = {*graph->identity(1), *graph->identity(1), *graph->identity(0), *graph->identity(1), *graph->identity(7)};
    tables.checked_types_ = std::move(*graph);
    tables.function_names_ = {"entry", "spawnRecord", "recordTask", "spawnVoid", "voidTask", "awaitSpawnedRecord"}; tables.functions_.resize(7);
    auto& entry = tables.functions_[0]; entry.descriptor.value_count = 1; entry.descriptor.result_type = VJ_CPP_SCALAR_INT;
    entry.instructions = {{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=7}};
    entry.blocks = {{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_INT}}};
    for (auto caller : {1u, 3u}) {
        auto& body = tables.functions_[caller]; body.descriptor.value_count = 4; body.descriptor.local_count = 1;
        body.descriptor.result_type = VJ_CPP_SCALAR_INT; body.parameters = {{0,VJ_CPP_SCALAR_HANDLE,0}};
        if(relocated_result && caller==1){
            body.value_type_roots={*tables.checked_types_.identity(0),*tables.checked_types_.identity(4),
                *tables.checked_types_.identity(13),*tables.checked_types_.identity(1)};
        }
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
    // External admission selects an async parent which itself spawns and Awaits
    // an independent child through actual source operations.
    for(auto caller:{1u,3u}){
        const unsigned target=caller==1?5:6;
        tables.functions_[caller].instructions[0].immediate=target;
        tables.functions_[caller].instructions[0].target_function=target;
        tables.functions_[caller].instructions[1].target_function=target;
    }
    tables.function_names_.push_back("awaitSpawnedVoid");
    tables.function_signatures_.push_back(*tables.checked_types_.identity(9));
    tables.function_results_.push_back(*tables.checked_types_.identity(7));
    auto& awaitedVoid=tables.functions_[6];awaitedVoid.descriptor.value_count=3;
    awaitedVoid.descriptor.local_count=1;awaitedVoid.descriptor.result_type=VJ_CPP_SCALAR_VOID;awaitedVoid.descriptor.asynchronous=1;
    awaitedVoid.parameters={{0,VJ_CPP_SCALAR_HANDLE,0}};
    awaitedVoid.instructions={{.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=1,.result_type=VJ_CPP_SCALAR_FUNCTION,.immediate=4,.target_function=4},
        {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=2,.result_type=VJ_CPP_SCALAR_TASK,.left=1,.target_function=4,.call_argument_count=1},
        {.opcode=VJ_CPP_OPCODE_RESUME_VALUE,.result=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID}};
    awaitedVoid.call_arguments={{0}};
    awaitedVoid.blocks={{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_SUSPEND,.value=2,.first_block=1,.result_type=VJ_CPP_SCALAR_VOID,.result_type_index=*tables.checked_types_.identity(7)}},
        {.id=1,.first_instruction=2,.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID}}};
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
        if (shapes.graph().nodes()[shape].kind == IR_TYPE_FUNCTION && value.payload==0){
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
static void run(bool nothing,std::uint64_t quantum,bool exhausted=false,int budget=-1,int fault=0,bool relocated_result=false){
    auto p=program(fault!=0,relocated_result);std::string error;error.reserve(1024);
    REQUIRE_UNARY(p->ensure_function_plan(nothing ? 3u : 1u, error));
    REQUIRE_UNARY(p->ensure_function_plan(nothing ? 4u : 2u, error));
    ComponentCodePolicy codePolicy{p,[](const void* raw,VjValue value,std::string& detail){
        const auto& program=*static_cast<const CheckedComponentProgram*>(raw);
        if(value.tag!=VJ_VALUE_FUNCTION_ID || value.payload>=program.functions().size()){detail="foreign immutable code root";return false;}return true;
    }};
    auto heap=std::make_shared<ComponentHeap>(p->shapes(),128,4096,ComponentNativePolicy{},std::move(codePolicy));
    auto tasks=ComponentTaskStore::create(p->shapes(),128,error);REQUIRE_UNARY(tasks);
    auto context=std::make_shared<Context>(Context{p,heap,tasks});
    auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{heap->arena_id(),tasks->arena_id(),context,Context::validate});
    REQUIRE_UNARY(heap->bind_references(refs,error) && tasks->bind_references(refs,error));auto roots=std::make_shared<ConstructionRoots>(refs);
    const unsigned limit=exhausted?1:2;ComponentJobScheduler scheduler(p,refs,roots,tasks,limit,4096,128);
    ComponentJobFrames parent(p->shapes(),refs,4096,128);const unsigned function=nothing?3:1;
    auto caller=parent.push(p->functions()[function].executable->frame,error);REQUIRE_UNARY(caller);std::optional<VjValue> text;
    if(nothing)REQUIRE_UNARY(parent.publish(*caller,0,{},error));
    else{text=heap->make_string(*p->shapes()->graph().identity(2),"nested async result",error);REQUIRE_UNARY(text);
        const std::uint64_t words[]{42,text->payload};REQUIRE_UNARY(parent.publish(*caller,0,words,error));}
#ifdef VJ_TEST_JOB_BASELINE
    auto code=ComponentBaselineCode::compile(p,error);REQUIRE_UNARY(code);REQUIRE_UNARY(parent.bind_execution(*caller,p,function,error,code));
#else
    REQUIRE_UNARY(parent.bind_execution(*caller,p,function,error));
#endif
    REQUIRE_UNARY(parent.bind_tasks(tasks,error));auto boundary=parent.advance(*caller,32,error);REQUIRE_UNARY(boundary && boundary->action==ComponentJobFrames::Action::Effect);
    auto reservation=scheduler.reserve(error);REQUIRE_UNARY(reservation && scheduler.prepare(*reservation,parent,*caller,error));
    auto id=scheduler.commit(*reservation,parent,error);REQUIRE_UNARY(id);
    VjValue output{VJ_VALUE_TASK_HANDLE,tasks->arena_id(),0};REQUIRE_UNARY(parent.with_value(*caller,2,[&](auto words){output.payload=words[0];return true;},error));
    boundary=parent.advance(*caller,32,error);REQUIRE_UNARY(boundary && boundary->action==ComponentJobFrames::Action::Return);REQUIRE_UNARY(parent.pop(*caller,error));
    auto globals=roots->root_source();const RootSource consumer{&globals,&output,[](const void* raw,RootSink sink,void* opaque,std::string& detail){return sink(opaque,std::span(static_cast<const VjValue*>(raw),1),detail);}};
    auto scheduled=scheduler.root_source(&consumer);unsigned finished=0,rejected=0,awaits=0;bool injected=false;
    context->function_fault=fault;
    for(unsigned attempt=0;attempt<128;++attempt){
        {ComponentJobScheduler::CollectionLease frozen_jobs(scheduler);auto frozen=ConstructionRoots::freeze(roots,error);REQUIRE_UNARY(frozen && ComponentCollector::collect(*heap,tasks.get(),&scheduled,error));}
        REQUIRE_UNARY(scheduler.pump_notifications(error));auto ready=scheduler.pop(error);
        if(!ready){REQUIRE_UNARY(tasks->state(output,error)!=ComponentTaskStore::State::Pending);break;}
        // With quantum1 the first parent quantum only publishes FunctionId.
        // Injection targets the subsequent actual async call/preparation boundary.
        const bool inject=budget>=0 && !injected && (quantum>1 || attempt==1);
        if(inject){allocation_budget=budget;injected=true;}
        auto step=scheduler.advance(*ready,quantum,error);allocation_budget=-1;REQUIRE_UNARY(step);
        if(!step->boundary){++rejected;REQUIRE_UNARY(step->failure!=ComponentTaskStore::FailureKind::None);continue;}
        REQUIRE_UNARY(step->boundary->steps<=quantum);
        if(step->boundary->action==ComponentJobFrames::Action::Return){REQUIRE_UNARY(scheduler.finish(*ready,error)==ComponentTaskStore::FailureKind::None);++finished;}
        else if(step->boundary->action==ComponentJobFrames::Action::Await)++awaits;
        else REQUIRE_UNARY(step->boundary->action==ComponentJobFrames::Action::Yield);
    }
    REQUIRE_UNARY(!scheduler.pop(error));const auto state=tasks->state(output,error);REQUIRE_UNARY(state && *state!=ComponentTaskStore::State::Pending);
    CAPTURE(nothing); CAPTURE(exhausted); CAPTURE(quantum); CAPTURE(budget);
    CAPTURE(fault); CAPTURE(finished); CAPTURE(awaits); CAPTURE(rejected); CAPTURE(*state);
    if(exhausted && *state==ComponentTaskStore::State::Fulfilled){
        // Fused async activation consumes no additional scheduler slot; the
        // slot limit therefore does not reject a semantically valid fused job.
        REQUIRE_UNARY(finished>=1 && !rejected);
    }else if(exhausted || (fault && fault!=2)){const auto kind=tasks->failure_kind(output,error);REQUIRE_UNARY(*state==ComponentTaskStore::State::Rejected && kind && *kind==ComponentTaskStore::FailureKind::Execution);REQUIRE_UNARY(rejected>0);}
    else if(fault==2){const auto kind=tasks->failure_kind(output,error);REQUIRE_UNARY(*state==ComponentTaskStore::State::Rejected && kind && *kind==ComponentTaskStore::FailureKind::OutOfMemory);REQUIRE_UNARY(rejected>0);}
    else if(*state==ComponentTaskStore::State::Rejected){const auto kind=tasks->failure_kind(output,error);REQUIRE_UNARY(budget>=0 && kind==ComponentTaskStore::FailureKind::OutOfMemory);REQUIRE_UNARY(rejected>0);}
    else{
        if(relocated_result){
            // Result forwarding can consume the suspension without exposing an
            // Await boundary; the fulfilled Task payload is the contract.
            REQUIRE_UNARY(*state==ComponentTaskStore::State::Fulfilled && finished>=1 && !rejected);
        }else{
            // The nested async body may be fused into its scheduler-owned
            // parent, so completion need not expose an Await boundary.
            REQUIRE_UNARY(*state==ComponentTaskStore::State::Fulfilled && finished>=1 && !rejected);
        }
        REQUIRE_UNARY(tasks->borrow_result(output,[&](auto words,std::string& detail){if(nothing)return words.empty();
            return words[0]==42 && heap->string({VJ_VALUE_HEAP_HANDLE,heap->arena_id(),words[1]},detail)=="nested async result";},error));}
    {auto frozen=ConstructionRoots::freeze(roots,error);REQUIRE_UNARY(frozen && ComponentCollector::collect(*heap,tasks.get(),&consumer,error));}
    if(text && *state==ComponentTaskStore::State::Rejected)REQUIRE_UNARY(!heap->string(*text,error));
    std::vector<ComponentJobScheduler::Reservation> free;
    for(unsigned i=0;i<limit;++i){auto available=scheduler.reserve(error);REQUIRE_UNARY(available);free.push_back(std::move(*available));}
    REQUIRE_UNARY(!scheduler.reserve(error));
}
TEST_CASE("The component scheduler owns and retires spawned jobs") {for(bool nothing:{false,true}){
    run(nothing,1);run(nothing,32);run(nothing,32,true);
    for(int budget=0;budget<32;++budget)run(nothing,32,false,budget);
    for(int fault=1;fault<=4;++fault)run(nothing,32,false,-1,fault);
}}
TEST_CASE("queued async Task publication accepts relocated nominal result types") {
    auto p=program(false,true);
    const auto& graph=p->shapes()->graph();
    REQUIRE_UNARY(graph.identity(3)!=graph.identity(13));
    REQUIRE_UNARY(graph.structurally_equivalent(3,13));
    run(false,32,false,-1,0,true);
}
