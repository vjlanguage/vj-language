#include "vj/component_collection.hpp"
#include "vj/component_job_frames.hpp"
#include "vj/component_environment_store.hpp"
#include "support/require.hpp"
#include <iostream>
using namespace vj::engine::cpp;

static CheckedTypeNode type(IRTypeKind kind,std::vector<std::uint32_t> children={}){
    CheckedTypeNode n;n.kind=kind;n.children.assign(children.begin(), children.end());
    if(kind==IR_TYPE_STRUCT)n.field_names={"text"};
    return n;
}
static std::shared_ptr<const CheckedComponentProgram> task_capture_program(){
    std::string error;
    auto graph=CheckedTypeGraph::admit_owned({type(IR_TYPE_I64),type(IR_TYPE_STRING),type(IR_TYPE_STRUCT,{1}),
        type(IR_TYPE_TASK,{2}),type(IR_TYPE_FUNCTION,{0,3}),type(IR_TYPE_FUNCTION,{0})},{4,5},error);VJ_TEST_REQUIRE(graph);
    CheckedProgramTables t;t.checked_types_=std::move(*graph);
    const auto i64=*t.checked_types_.identity(0),task=*t.checked_types_.identity(3);
    t.function_signatures_={*t.checked_types_.identity(4),*t.checked_types_.identity(5)};
    t.function_results_={i64,i64};t.function_names_={"entry","taskCapture"};t.functions_.resize(2);
    t.captures_={{.source_local_slot=0,.target_local_slot=0,.scalar_type=VJ_CPP_SCALAR_TASK,.mode=VJ_CPP_CAPTURE_VALUE}};
    t.capture_types_={task};
    auto& entry=t.functions_[0];entry.descriptor.value_count=3;entry.descriptor.local_count=1;entry.descriptor.result_type=VJ_CPP_SCALAR_INT;
    entry.parameters={{0,VJ_CPP_SCALAR_TASK,0}};
    entry.instructions={{.opcode=VJ_CPP_OPCODE_MAKE_CLOSURE,.result=1,.result_type=VJ_CPP_SCALAR_FUNCTION,.target_function=1,.reserved2=1},
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=2,.result_type=VJ_CPP_SCALAR_INT,.immediate=7}};
    entry.blocks={{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=2,.result_type=VJ_CPP_SCALAR_INT}}};
    auto& body=t.functions_[1];body.descriptor.value_count=2;body.descriptor.local_count=1;body.descriptor.result_type=VJ_CPP_SCALAR_INT;
    body.instructions={{.opcode=VJ_CPP_OPCODE_LOAD_LOCAL,.result=0,.result_type=VJ_CPP_SCALAR_TASK,.local_slot=0},
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=1,.result_type=VJ_CPP_SCALAR_INT,.immediate=7}};
    body.blocks={{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=1,.result_type=VJ_CPP_SCALAR_INT}}};
    auto source=CheckedSourceProgram::publish_tables(std::move(t),error);if(!source)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(source);
    auto result=CheckedComponentProgram::freeze(source,4096,error);if(!result)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(result);
    VJ_TEST_REQUIRE(result->ensure_all_function_plans(error) && result->ensure_all_call_sites(error));
    return result;
}
struct Domain{
    std::shared_ptr<ComponentHeap> heap;std::shared_ptr<ComponentTaskStore> tasks;std::shared_ptr<ComponentEnvironmentStore> env;
    static bool validate(void* raw,const CheckedValueLayouts& shapes,std::uint32_t shape,VjValue value,std::string& error){
        auto& d=*static_cast<Domain*>(raw);const auto kind=shapes.graph().nodes()[shape].kind;
        if(kind==IR_TYPE_FUNCTION)return d.env->validate_callable(shape,value,error);
        if(kind==IR_TYPE_TASK)return d.tasks->validate(shape,value,error);
        return d.heap->validate(shape,value,error);
    }
};
int main(){
    auto p=task_capture_program();std::string error;error.reserve(1024);auto d=std::make_shared<Domain>();
    d->heap=std::make_shared<ComponentHeap>(p->shapes(),32,4096);d->tasks=ComponentTaskStore::create(p->shapes(),32,error);VJ_TEST_REQUIRE(d->tasks);
    auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{d->heap->arena_id(),d->tasks->arena_id(),d,Domain::validate});
    auto roots=std::make_shared<ConstructionRoots>(refs);d->env=ComponentEnvironmentStore::create(p,32,error);VJ_TEST_REQUIRE(d->env);
    VJ_TEST_REQUIRE(d->heap->bind_references(refs,error)&&d->tasks->bind_references(refs,error)&&d->env->bind(refs,roots,error));
    const auto record=*p->shapes()->graph().identity(2),task_word=*p->shapes()->graph().identity(3);const auto task_shape=3u;
    auto publication=d->tasks->pending(task_word,error);VJ_TEST_REQUIRE(publication);const auto task_value=publication->task;
    auto text=d->heap->make_string(*p->shapes()->graph().identity(1),"task capture",error);VJ_TEST_REQUIRE(text);
    auto result=ValueConstruction::create(p->shapes(),roots,record,error);VJ_TEST_REQUIRE(result);
    const std::uint64_t record_words[]{text->payload};VJ_TEST_REQUIRE(result->write({},record_words,error));
    VJ_TEST_REQUIRE(publication->resolver->fulfill(*result,error));
    VJ_TEST_REQUIRE(d->tasks->validate(task_shape,task_value,error));
    VJ_TEST_REQUIRE(d->tasks->borrow_result(task_value,[&](auto words,std::string& detail){
        return words.size()==1&&d->heap->string({VJ_VALUE_HEAP_HANDLE,d->heap->arena_id(),words[0]},detail)=="task capture";
    },error));
    ComponentJobFrames job(p->shapes(),refs,4096,128);auto frame=job.push(p->functions()[0].executable->frame,error);VJ_TEST_REQUIRE(frame);
    const auto local=p->functions()[0].local_base;const std::uint64_t task_words[]{task_value.payload};
    VJ_TEST_REQUIRE(job.publish(*frame,local,task_words,error));
    std::optional<VjValue> closure;
    VJ_TEST_REQUIRE(job.with_canonical_value(*frame,local,[&](const auto& value){
        closure=d->env->build_closure(0,[&](auto& writer,auto& detail){return writer.copy(value,detail);},error);return bool(closure);
    },error));
    VJ_TEST_REQUIRE(closure);VJ_TEST_REQUIRE(job.pop(*frame,error));
    VJ_TEST_REQUIRE(d->env->borrow_closure(*closure,[&](const auto&,const auto& captures,auto&){return captures.size()==1&&captures[0].words.size()==1&&captures[0].words[0]==task_value.payload;},error));
    auto base=roots->root_source();
    const VjValue live[]{*closure};const std::span<const VjValue> live_span(live);RootSource source{&base,&live_span,enumerate_root_span};
    {auto frozen=ConstructionRoots::freeze(roots,error);const bool collected=frozen&&ComponentCollector::collect(*d->heap,d->tasks.get(),&source,error,d->env.get());if(!collected)std::cerr<<"collection: "<<error<<'\n';VJ_TEST_REQUIRE(collected);}
    VJ_TEST_REQUIRE(d->heap->string(*text,error)=="task capture");
    VJ_TEST_REQUIRE(d->env->validate_callable(*p->shapes()->graph().identity(5)-1,*closure,error));
    {auto frozen=ConstructionRoots::freeze(roots,error);const bool collected=frozen&&ComponentCollector::collect(*d->heap,d->tasks.get(),&base,error,d->env.get());if(!collected)std::cerr<<"release collection: "<<error<<'\n';VJ_TEST_REQUIRE(collected);}
    VJ_TEST_REQUIRE(!d->heap->string(*text,error));VJ_TEST_REQUIRE(!d->tasks->state(task_value,error));
    VJ_TEST_REQUIRE(!d->env->validate_callable(*p->shapes()->graph().identity(5)-1,*closure,error));
    std::cout<<"Task closure capture retains fulfilled heap references and collects after release\n";
}
