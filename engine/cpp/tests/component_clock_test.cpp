#include "vj/component_product_session.hpp"
#include <cassert>
#include <iostream>
static thread_local int fail_after=-1;
void* operator new(std::size_t size){if(fail_after>=0 && fail_after--==0){fail_after=-1;throw std::bad_alloc{};}if(auto* p=std::malloc(size?size:1))return p;throw std::bad_alloc{};}
void operator delete(void* p) noexcept{std::free(p);}
void operator delete(void* p,std::size_t) noexcept{std::free(p);}
using namespace vj::engine::cpp;
static CheckedTypeNode node(IRTypeKind kind,std::vector<unsigned> children={}){CheckedTypeNode n;n.kind=kind;n.children.assign(children.begin(), children.end());return n;}
static CheckedTypeGraph graph(){std::string error;auto g=CheckedTypeGraph::admit_owned({node(IR_TYPE_VOID),node(IR_TYPE_I64),node(IR_TYPE_TASK,{0}),node(IR_TYPE_FUNCTION,{1}),node(IR_TYPE_FUNCTION,{2,1}),node(IR_TYPE_TASK,{1}),node(IR_TYPE_FUNCTION,{5})},{3,4,6},error);assert(g);return std::move(*g);}
struct Domain {
    std::shared_ptr<ComponentHeap> heap;
    std::shared_ptr<ComponentTaskStore> tasks;
    static bool validate(void* p,const CheckedValueLayouts& shapes,unsigned shape,VjValue value,std::string& error){auto& d=*static_cast<Domain*>(p);return shapes.graph().nodes()[shape].kind==IR_TYPE_TASK?d.tasks->validate(shape,value,error):d.heap->validate(shape,value,error);}
};
struct Fixture {
    std::string error;
    std::shared_ptr<const CheckedValueLayouts> shapes;
    std::shared_ptr<Domain> domain;
    std::shared_ptr<const ComponentReferenceOwner> refs;
    std::shared_ptr<ConstructionRoots> roots;
    Fixture(){auto s=CheckedValueLayouts::build(graph(),4096,error);assert(s);shapes=std::make_shared<const CheckedValueLayouts>(std::move(*s));domain=std::make_shared<Domain>(Domain{std::make_shared<ComponentHeap>(shapes,32,4096),ComponentTaskStore::create(shapes,32,error)});refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{domain->heap->arena_id(),domain->tasks->arena_id(),domain,Domain::validate});assert(domain->heap->bind_references(refs,error) && domain->tasks->bind_references(refs,error));roots=std::make_shared<ConstructionRoots>(refs);}
    auto timer(unsigned limit=2){return ComponentTimerService::create(shapes,refs,roots,domain->tasks,3,limit,error);}
    auto output(){return ValueConstruction::create(shapes,roots,3,error);}
    VjValue task(ValueConstruction& output){VjValue value{VJ_VALUE_TASK_HANDLE,domain->tasks->arena_id(),0};assert(output.borrow([&](auto words,auto&){value.payload=words[0];return true;},error));return value;}
};
static std::shared_ptr<const CheckedComponentProgram> program(std::int64_t delay,bool indirect=false,bool read=false){
    std::string error;auto g=graph();CheckedProgramTables t;t.checked_types_=g;t.functions_.resize(1);t.function_names_={"clockEntry"};
    t.function_signatures_={*g.identity(read?3:6)};t.function_results_={*g.identity(1)};
    auto& b=t.functions_[0];b.descriptor.value_count=read?3u:(indirect?4u:3u);b.descriptor.result_type=VJ_CPP_SCALAR_INT;b.descriptor.asynchronous=!read;
    if(read){
        unsigned i=0;for(auto identity:{VJCompilerHostIdentity::ClockUnixSeconds,VJCompilerHostIdentity::ClockUnixMilliseconds,VJCompilerHostIdentity::ClockMonotonicMilliseconds}){
            t.host_signatures_.emplace(static_cast<unsigned>(identity),3);
            b.instructions.push_back({.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=i++,.result_type=VJ_CPP_SCALAR_INT,.host_module_index=vj_clock_host_module,.host_function_ordinal=static_cast<unsigned>(identity),.host_result_type_index=static_cast<unsigned>(VJCompilerHostType::Int)});
        }
        b.blocks={{.instruction_count=3,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=2,.result_type=VJ_CPP_SCALAR_INT}}};b.descriptor.value_count=3;
    }else{
        const unsigned task=indirect?2u:1u,result=indirect?3u:2u;
        t.host_signatures_.emplace(static_cast<unsigned>(VJCompilerHostIdentity::ClockSleep),4);
        b.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=delay}};
        if(indirect)b.instructions.push_back({.opcode=VJ_CPP_OPCODE_HOST_FUNCTION_ID,.result=1,.result_type=VJ_CPP_SCALAR_FUNCTION,.host_module_index=vj_clock_host_module,.host_function_ordinal=static_cast<unsigned>(VJCompilerHostIdentity::ClockSleep)});
        b.instructions.push_back({.opcode=indirect?VJ_CPP_OPCODE_CALL_INDIRECT:VJ_CPP_OPCODE_CALL_HOST,.result=task,.result_type=VJ_CPP_SCALAR_TASK,.left=indirect?1u:0u,.host_module_index=indirect?0u:vj_clock_host_module,.host_function_ordinal=indirect?0u:static_cast<unsigned>(VJCompilerHostIdentity::ClockSleep),.host_result_type_index=static_cast<unsigned>(VJCompilerHostType::VoidTask),.call_argument_count=1});b.call_arguments={{0}};
        const auto count=static_cast<unsigned>(b.instructions.size());b.instructions.push_back({.opcode=VJ_CPP_OPCODE_RESUME_VALUE,.result=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID});b.instructions.push_back({.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=result,.result_type=VJ_CPP_SCALAR_INT,.immediate=42});
        b.blocks={{.instruction_count=count,.terminator={.kind=VJ_CPP_TERMINATOR_SUSPEND,.value=task,.first_block=1,.result_type=VJ_CPP_SCALAR_VOID,.result_type_index=*g.identity(0)}},{.id=1,.first_instruction=count,.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=result,.result_type=VJ_CPP_SCALAR_INT}}};
    }
    auto source=CheckedSourceProgram::publish_tables(std::move(t),error);if(!source)std::cerr<<error<<'\n';assert(source);auto code=CheckedComponentProgram::freeze(source,4096,error);assert(code);return code;
}
int main(){
    using Clock=ComponentTimerService::Clock;
    {
        Fixture f;auto timer=f.timer();assert(timer);auto later=f.output(),early=f.output();assert(timer->publish(30,*later,f.error) && timer->publish(0,*early,f.error));auto a=f.task(*later),b=f.task(*early);later.reset();early.reset();
        auto extra=f.output();assert(!timer->publish(0,*extra,f.error));
        {auto lease=ConstructionRoots::freeze(f.roots,f.error);assert(lease);auto roots=lease->root_source();assert(ComponentCollector::collect(*f.domain->heap,f.domain->tasks.get(),&roots,f.error));}
        assert(timer->drain(f.error));assert(f.domain->tasks->state(b,f.error)==ComponentTaskStore::State::Fulfilled);
        if(timer->pending())std::this_thread::sleep_until(*timer->deadline());assert(timer->drain(f.error));assert(f.domain->tasks->state(a,f.error)==ComponentTaskStore::State::Fulfilled);
        assert(f.domain->tasks->borrow_result(a,[](auto words,auto&){return words.empty();},f.error));
        auto pending=f.output();assert(timer->publish(100000,*pending,f.error));auto cancelled=f.task(*pending);assert(timer->close(f.error));assert(f.domain->tasks->state(cancelled,f.error)==ComponentTaskStore::State::Cancelled);
        assert(!timer->publish(0,*extra,f.error));
    }
    for(int budget=0;budget<16;++budget){Fixture f;auto timer=f.timer();auto output=f.output();assert(timer && output);fail_after=budget;try{(void)timer->publish(0,*output,f.error);if(timer->pending())(void)timer->drain(f.error);}catch(const std::bad_alloc&){}fail_after=-1;assert(timer->close(f.error));}
    for(auto delay:{std::int64_t{-1},INT64_MAX}){Fixture f;auto timer=f.timer();auto output=f.output();assert(timer && output && !timer->publish(delay,*output,f.error) && !timer->pending());}

    {
        std::string error;auto owner=ComponentProductSession::create(program(2,true),32,4096,error);assert(owner);
        auto first=owner->execute(error);assert(first && first->words(error)[0]==42);
        for(unsigned i=0;i<4;++i)assert(owner->submit(0,error));assert(owner->close(error));
    }
    std::cout<<"typed clock reads, deadlines, Task roots, cancellation and loop waits passed\n";
}
