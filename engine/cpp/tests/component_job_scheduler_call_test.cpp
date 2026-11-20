#include "vj/component_job_scheduler.hpp"
#include "vj/component_collection.hpp"
#include "support/require.hpp"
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
static std::shared_ptr<const CheckedComponentProgram> program(bool nothing,unsigned depth,bool fault_body=false) {
    std::string error;
    auto graph = CheckedTypeGraph::admit_owned({node(IR_TYPE_STRUCT, {1, 2}), node(IR_TYPE_I64), node(IR_TYPE_STRING),
        node(IR_TYPE_TASK, {0}), node(IR_TYPE_FUNCTION, {3, 0}), node(IR_TYPE_FUNCTION, {1}),
        node(IR_TYPE_FUNCTION, {1, 0}), node(IR_TYPE_VOID), node(IR_TYPE_TASK, {7}),
        node(IR_TYPE_FUNCTION, {8, 11}), node(IR_TYPE_FUNCTION, {1, 11}), node(IR_TYPE_STRUCT), node(IR_TYPE_FUNCTION,{0,0}), node(IR_TYPE_FUNCTION,{7,11})}, {4,5,6,9,10,12,13}, error); VJ_TEST_REQUIRE(graph);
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
    auto& voidBody = tables.functions_[4]; voidBody.descriptor.value_count = 1; voidBody.descriptor.local_count = 1;
    voidBody.descriptor.result_type = VJ_CPP_SCALAR_VOID; voidBody.descriptor.asynchronous = 1;
    voidBody.parameters = {{0,VJ_CPP_SCALAR_HANDLE,0}}; voidBody.blocks = {{.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID}}};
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
    VJ_TEST_REQUIRE(depth>0);tables.functions_.resize(6+depth);
    const auto decorate=[&](auto& body,unsigned target,bool terminal){
        body.descriptor.value_count=terminal && !fault_body?1u:!terminal && nothing?2u:3u;body.descriptor.local_count=1;
        body.descriptor.result_type=nothing?VJ_CPP_SCALAR_VOID:VJ_CPP_SCALAR_HANDLE;
        body.parameters={{0,VJ_CPP_SCALAR_HANDLE,0}};
        if(terminal && !fault_body){body.instructions.clear();body.call_arguments.clear();}
        else{
            const auto scalar=terminal?VJ_CPP_SCALAR_INT:nothing?VJ_CPP_SCALAR_VOID:VJ_CPP_SCALAR_HANDLE;
            body.instructions={{.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=1,.result_type=VJ_CPP_SCALAR_FUNCTION,.immediate=target,.target_function=target},
                {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.result=(!terminal && nothing)?UINT32_MAX:2u,.result_type=scalar,.left=1,.target_function=target,.call_argument_count=terminal?0u:1u}};
            body.call_arguments.clear();if(!terminal)body.call_arguments={{0}};
        }
        body.blocks={{.instruction_count=static_cast<unsigned>(body.instructions.size()),.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
            .value=nothing?UINT32_MAX:terminal?0u:2u,.result_type=nothing?VJ_CPP_SCALAR_VOID:VJ_CPP_SCALAR_HANDLE}}};
    };
    decorate(tables.functions_[nothing?4:2],6,false);
    for(unsigned d=0;d<depth;++d){
        tables.function_signatures_.push_back(*tables.checked_types_.identity(nothing?13:12));
        tables.function_results_.push_back(*tables.checked_types_.identity(nothing?7:0));
        CheckedProgramTables::append_candidate_string(tables.function_names_, "nested"+std::to_string(d));
        decorate(tables.functions_[6+d],d+1==depth?0:7+d,d+1==depth);
    }
    auto source = CheckedSourceProgram::publish_tables(std::move(tables), error);
    if (!source) std::cerr << error << '\n'; VJ_TEST_REQUIRE(source);
    auto result = CheckedComponentProgram::freeze(source, 4096, error);
    if (!result) std::cerr << error << '\n'; VJ_TEST_REQUIRE(result); return result;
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
static void run(bool nothing,unsigned depth,std::uint64_t quantum,bool exhausted=false,bool call_oom=false,int fault=0){
    auto p=program(nothing,depth,fault!=0);std::string error;error.reserve(1024);
    VJ_TEST_REQUIRE(p->ensure_function_plan(nothing ? 4u : 2u, error));
    VJ_TEST_REQUIRE(p->ensure_function_plan(nothing ? 3u : 1u, error));
    ComponentCodePolicy codePolicy{p,[](const void* raw,VjValue value,std::string& detail){
        const auto& program=*static_cast<const CheckedComponentProgram*>(raw);
        if(value.tag!=VJ_VALUE_FUNCTION_ID || value.payload>=program.functions().size()){
            detail="code root differs from its immutable admitted program";return false;
        }
        return true;
    }};
    auto heap=std::make_shared<ComponentHeap>(p->shapes(),128,4096,ComponentNativePolicy{},std::move(codePolicy));
    auto tasks=ComponentTaskStore::create(p->shapes(),128,error);VJ_TEST_REQUIRE(tasks);
    auto context=std::make_shared<Context>(Context{p,heap,tasks});
    auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{heap->arena_id(),tasks->arena_id(),context,Context::validate});
    VJ_TEST_REQUIRE(heap->bind_references(refs,error) && tasks->bind_references(refs,error));
    auto roots=std::make_shared<ConstructionRoots>(refs);
    const auto rootWords=p->functions()[nothing?4:2].executable->frame->storage().total_words;
    ComponentJobScheduler scheduler(p,refs,roots,tasks,1,exhausted?rootWords:4096,call_oom?rootWords:128);
    ComponentJobFrames parent(p->shapes(),refs,4096,128);const unsigned function=nothing?3:1;
    auto caller=parent.push(p->functions()[function].executable->frame,error);VJ_TEST_REQUIRE(caller);
    std::optional<VjValue> text;
    if(nothing)VJ_TEST_REQUIRE(parent.publish(*caller,0,{},error));
    else{ text=heap->make_string(*p->shapes()->graph().identity(2),"nested argument",error);VJ_TEST_REQUIRE(text);
        const std::uint64_t words[]{42,text->payload};VJ_TEST_REQUIRE(parent.publish(*caller,0,words,error));}
#ifdef VJ_TEST_JOB_BASELINE
    auto code=ComponentBaselineCode::compile(p,error);VJ_TEST_REQUIRE(code);VJ_TEST_REQUIRE(parent.bind_execution(*caller,p,function,error,code));
#else
    VJ_TEST_REQUIRE(parent.bind_execution(*caller,p,function,error));
#endif
    VJ_TEST_REQUIRE(parent.bind_tasks(tasks,error));auto boundary=parent.advance(*caller,32,error);VJ_TEST_REQUIRE(boundary && boundary->action==ComponentJobFrames::Action::Effect);
    auto reservation=scheduler.reserve(error);VJ_TEST_REQUIRE(reservation && scheduler.prepare(*reservation,parent,*caller,error));
    auto id=scheduler.commit(*reservation,parent,error);VJ_TEST_REQUIRE(id);auto ready=scheduler.pop(error);VJ_TEST_REQUIRE(ready);
    VjValue output{VJ_VALUE_TASK_HANDLE,tasks->arena_id(),0};VJ_TEST_REQUIRE(parent.with_value(*caller,2,[&](auto words){output.payload=words[0];return true;},error));
    boundary=parent.advance(*caller,32,error);VJ_TEST_REQUIRE(boundary && boundary->action==ComponentJobFrames::Action::Return);VJ_TEST_REQUIRE(parent.pop(*caller,error));
    auto globals=roots->root_source();auto scheduled=scheduler.root_source(&globals);
    context->function_fault=fault;unsigned yields=0;bool returned=false;
    for(unsigned attempt=0;attempt<512;++attempt){
        {ComponentJobScheduler::CollectionLease frozen_jobs(scheduler);auto frozen=ConstructionRoots::freeze(roots,error);const bool collected=frozen && ComponentCollector::collect(*heap,tasks.get(),&scheduled,error);if(!collected)std::cerr<<"collection failed: "<<error<<" depth="<<depth<<" attempt="<<attempt<<" quantum="<<quantum<<"\n";VJ_TEST_REQUIRE(collected);}
        if(call_oom && attempt==0)allocation_budget=0;
        auto step=scheduler.advance(*ready,quantum,error);allocation_budget=-1;VJ_TEST_REQUIRE(step);
        if(!step->boundary){
            const auto task_kind=tasks->failure_kind(output,error);VJ_TEST_REQUIRE(exhausted || call_oom || fault);
            VJ_TEST_REQUIRE(step->failure!=ComponentTaskStore::FailureKind::None && task_kind && *task_kind==step->failure);
            VJ_TEST_REQUIRE(tasks->state(output,error)==ComponentTaskStore::State::Rejected && !scheduler.advance(*id,quantum,error));return;
        }
        VJ_TEST_REQUIRE(step->failure==ComponentTaskStore::FailureKind::None && step->boundary->steps<=quantum);
        VJ_TEST_REQUIRE(tasks->state(output,error)==ComponentTaskStore::State::Pending);
        if(text)VJ_TEST_REQUIRE(heap->string(*text,error)=="nested argument");
        if(step->boundary->action==ComponentJobFrames::Action::Return){returned=true;break;}
        VJ_TEST_REQUIRE(step->boundary->action==ComponentJobFrames::Action::Yield);++yields;
        VJ_TEST_REQUIRE(!scheduler.advance(*ready,quantum,error));ready=scheduler.pop(error);VJ_TEST_REQUIRE(ready);
    }
    VJ_TEST_REQUIRE(returned && !exhausted && !call_oom && !fault);if(quantum==1)VJ_TEST_REQUIRE(yields>=depth);
    VJ_TEST_REQUIRE(scheduler.finish(*ready,error)==ComponentTaskStore::FailureKind::None && !scheduler.advance(*id,quantum,error));
    const RootSource consumer{&globals,&output,[](const void* raw,RootSink sink,void* opaque,std::string& detail){return sink(opaque,std::span(static_cast<const VjValue*>(raw),1),detail);}};
    {auto frozen=ConstructionRoots::freeze(roots,error);VJ_TEST_REQUIRE(frozen && ComponentCollector::collect(*heap,tasks.get(),&consumer,error));}
    VJ_TEST_REQUIRE(tasks->borrow_result(output,[&](auto words,std::string& detail){if(nothing)return words.empty();
        return words[0]==42 && heap->string({VJ_VALUE_HEAP_HANDLE,heap->arena_id(),words[1]},detail)=="nested argument";},error));
}
int main(){for(bool nothing:{false,true}){
    run(nothing,1,1);run(nothing,3,1);run(nothing,3,128);run(nothing,24,1);run(nothing,3,32,true);
    run(nothing,3,32,false,true);run(nothing,3,128,false,false,1);run(nothing,3,128,false,false,2);run(nothing,3,128,false,false,3);run(nothing,3,128,false,false,4);
}}
