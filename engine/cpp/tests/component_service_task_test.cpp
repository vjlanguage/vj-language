#include "vj/component_service_task.hpp"
#include "vj/component_collection.hpp"
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <new>

static thread_local long fail_after=-1;
void* operator new(std::size_t size){
    if(fail_after==0){fail_after=-1;throw std::bad_alloc();}
    if(fail_after>0)--fail_after;
    if(auto* p=std::malloc(size?size:1))return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size){return ::operator new(size);}
void operator delete(void* p) noexcept{std::free(p);}
void operator delete[](void* p) noexcept{std::free(p);}
void operator delete(void* p,std::size_t) noexcept{std::free(p);}
void operator delete[](void* p,std::size_t) noexcept{std::free(p);}
using namespace vj::engine::cpp;
static CheckedTypeNode node(IRTypeKind kind,std::vector<std::uint32_t> children={}){
    CheckedTypeNode result;result.kind=kind;result.children.assign(children.begin(), children.end());return result;
}
struct Domain{
    std::shared_ptr<ComponentHeap> heap;
    std::shared_ptr<ComponentTaskStore> tasks;
    static bool validate(void* opaque,const CheckedValueLayouts& shapes,std::uint32_t shape,VjValue value,std::string& error){
        auto& d=*static_cast<Domain*>(opaque);
        if(d.heap->shapes().get()!=&shapes){error="foreign shapes";return false;}
        return shapes.graph().nodes()[shape].kind==IR_TYPE_TASK?d.tasks->validate(shape,value,error):d.heap->validate(shape,value,error);
    }
};
struct Fixture{
    std::string error;
    std::shared_ptr<const CheckedValueLayouts> shapes;
    std::shared_ptr<Domain> domain;
    std::shared_ptr<const ComponentReferenceOwner> refs;
    std::shared_ptr<ConstructionRoots> roots;
    Fixture(){
        auto graph=CheckedTypeGraph::admit_owned({node(IR_TYPE_STRING),node(IR_TYPE_I64),node(IR_TYPE_VOID),
            node(IR_TYPE_TASK,{0}),node(IR_TYPE_TASK,{1}),node(IR_TYPE_TASK,{2}),node(IR_TYPE_ARRAY,{0}),node(IR_TYPE_TASK,{6})},
            {3,4,5,7},error);assert(graph);
        auto layout=CheckedValueLayouts::build(std::move(*graph),4096,error);assert(layout);
        shapes=std::make_shared<const CheckedValueLayouts>(std::move(*layout));
        domain=std::make_shared<Domain>(Domain{std::make_shared<ComponentHeap>(shapes,16,4096),ComponentTaskStore::create(shapes,16,error)});
        refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{domain->heap->arena_id(),domain->tasks->arena_id(),domain,Domain::validate});
        assert(domain->heap->bind_references(refs,error) && domain->tasks->bind_references(refs,error));
        roots=std::make_shared<ConstructionRoots>(refs);
    }
    unsigned word(unsigned id){return *shapes->graph().identity(id);}
    std::unique_ptr<ComponentServiceTask> lease(unsigned id){
        auto p=ComponentServiceTask::create(shapes,refs,roots,domain->tasks,word(id),error);assert(p);return p;
    }
    std::unique_ptr<ValueConstruction> value(unsigned id){auto p=ValueConstruction::create(shapes,roots,word(id),error);assert(p);return p;}
    bool collect(std::span<const VjValue> external={}){
        auto lock=ConstructionRoots::freeze(roots,error);assert(lock);const auto registered=lock->root_source();
        const RootSource source{&registered,&external,enumerate_root_span};
        return ComponentCollector::collect(*domain->heap,domain->tasks.get(),&source,error);
    }
};
static void values_and_roots(){
    Fixture f;auto lease=f.lease(7);const auto task=lease->task();
    assert(f.collect());assert(f.domain->tasks->state(task,f.error)==ComponentTaskStore::State::Pending);
    auto text=f.domain->heap->make_string(f.word(0),"native result",f.error);assert(text);
    const std::uint64_t cells[]{text->payload};auto array=f.domain->heap->make_array(f.word(6),1,cells,f.error);assert(array);
    auto value=f.value(6);const std::uint64_t words[]{array->payload};assert(value->write({},words,f.error));
    assert(!lease->fulfill(f.error) && lease->pending());
    assert(lease->fulfill(*value,f.error));value.reset();assert(!lease->pending());
    assert(!lease->reject("duplicate",f.error) && !lease->fulfill(f.error));
    assert(f.collect());assert(f.domain->heap->string(*text,f.error)=="native result");
    assert(f.domain->tasks->borrow_result(task,[&](auto w,auto&){return w.size()==1 && w[0]==array->payload;},f.error));
    lease.reset();assert(f.collect());assert(!f.domain->heap->string(*text,f.error) && !f.domain->tasks->state(task,f.error));
    auto unit=f.lease(5);assert(unit->fulfill(f.error));
    auto integer=f.lease(4);auto scalar=f.value(1);const std::uint64_t number[]{UINT64_MAX};assert(scalar->write({},number,f.error));
    assert(integer->fulfill(*scalar,f.error));assert(f.domain->tasks->borrow_result(integer->task(),[](auto w,auto&){return w.size()==1 && w[0]==UINT64_MAX;},f.error));
    auto rejected=f.lease(3);assert(rejected->reject("native operation failed",f.error));assert(!rejected->pending());
    assert(f.domain->tasks->diagnostic(rejected->task(),f.error)=="native operation failed");
    auto abandoned=f.lease(3);const auto handle=abandoned->task();abandoned.reset();
    assert(f.domain->tasks->state(handle,f.error)==ComponentTaskStore::State::Cancelled);
    auto cancelled=f.lease(3);cancelled->cancel();cancelled->cancel();assert(!cancelled->pending());
}
static void authority(){
    Fixture f,other;auto lease=f.lease(4);auto unfinished=f.value(1);assert(!lease->fulfill(*unfinished,f.error));
    auto wrong=f.value(2);assert(!lease->fulfill(*wrong,f.error));
    auto foreign=other.value(1);const std::uint64_t n[]{19};assert(foreign->write({},n,other.error));assert(!lease->fulfill(*foreign,f.error));
    auto registry=std::make_shared<ConstructionRoots>(f.refs);auto displaced=ValueConstruction::create(f.shapes,registry,f.word(1),f.error);assert(displaced && displaced->write({},n,f.error));
    assert(!lease->fulfill(*displaced,f.error) && lease->pending());
    auto duplicate=std::make_shared<const ComponentReferenceOwner>(*f.refs);auto duplicate_roots=std::make_shared<ConstructionRoots>(duplicate);
    assert(!ComponentServiceTask::create(f.shapes,duplicate,duplicate_roots,f.domain->tasks,f.word(4),f.error));
    assert(!ComponentServiceTask::create(f.shapes,f.refs,other.roots,f.domain->tasks,f.word(4),f.error));
    assert(!ComponentServiceTask::create(f.shapes,f.refs,f.roots,other.domain->tasks,f.word(4),f.error));
    assert(!ComponentServiceTask::create(f.shapes,f.refs,f.roots,f.domain->tasks,0,f.error));
    assert(!ComponentServiceTask::create(f.shapes,f.refs,f.roots,f.domain->tasks,f.word(1),f.error));
    auto complete=f.value(1);assert(complete->write({},n,f.error));bool denied=false;
    const auto task_word=f.word(4);
    std::thread worker([&]{std::string error;denied=!lease->fulfill(*complete,error) && !lease->reject("foreign thread",error) &&
        !ComponentServiceTask::create(f.shapes,f.refs,f.roots,f.domain->tasks,task_word,error);});worker.join();assert(denied);
    {auto frozen=ConstructionRoots::freeze(f.roots,f.error);assert(frozen);assert(!lease->reject("during collection",f.error));}
    assert(lease->fulfill(*complete,f.error));
}
// The opaque reference context need not hold a strong Task-store reference.
static void independent_store_lifetime(){
    Fixture f;
    struct WeakDomain{
        std::shared_ptr<ComponentHeap> heap;
        std::weak_ptr<ComponentTaskStore> tasks;
        static bool validate(void* opaque,const CheckedValueLayouts& shapes,unsigned shape,VjValue value,std::string& error){
            auto& self=*static_cast<WeakDomain*>(opaque);
            if(shapes.graph().nodes()[shape].kind!=IR_TYPE_TASK)return self.heap->validate(shape,value,error);
            auto owner=self.tasks.lock();return owner && owner->validate(shape,value,error);
        }
    };
    for(bool finish:{false,true}){
        auto tasks=ComponentTaskStore::create(f.shapes,16,f.error);assert(tasks);
        auto heap=std::make_shared<ComponentHeap>(f.shapes,16,4096);
        auto context=std::make_shared<WeakDomain>(WeakDomain{heap,tasks});
        auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{heap->arena_id(),tasks->arena_id(),context,WeakDomain::validate});
        assert(heap->bind_references(refs,f.error) && tasks->bind_references(refs,f.error));
        auto roots=std::make_shared<ConstructionRoots>(refs);
        auto lease=ComponentServiceTask::create(f.shapes,refs,roots,tasks,f.word(4),f.error);assert(lease);
        std::weak_ptr<ComponentTaskStore> lifetime=tasks;
        tasks.reset();heap.reset();context.reset();refs.reset();
        assert(!lifetime.expired());
        if(finish){
            auto result=ValueConstruction::create(f.shapes,roots,f.word(1),f.error);assert(result);
            const std::uint64_t words[]{42};assert(result->write({},words,f.error) && lease->fulfill(*result,f.error));
        }
        lease.reset();assert(lifetime.expired());
    }
}
static void allocation_failures(){
    for(long budget=0;budget<24;++budget){
        Fixture f;std::unique_ptr<ComponentServiceTask> lease;fail_after=budget;
        try{lease=ComponentServiceTask::create(f.shapes,f.refs,f.roots,f.domain->tasks,f.word(3),f.error);}catch(const std::bad_alloc&){}
        fail_after=-1;lease.reset();assert(f.collect());
        for(unsigned i=0;i<32;++i){auto retry=f.lease(3);retry.reset();assert(f.collect());}
    }
    for(long budget=0;budget<12;++budget){
        Fixture f;auto lease=f.lease(3);auto text=f.domain->heap->make_string(f.word(0),"retained on failed seal",f.error);assert(text);
        auto body=f.value(0);const std::uint64_t words[]{text->payload};assert(body->write({},words,f.error));bool ok=false;fail_after=budget;
        try{ok=lease->fulfill(*body,f.error);}catch(const std::bad_alloc&){}fail_after=-1;
        if(!ok){assert(lease->pending() && f.collect() && f.domain->heap->string(*text,f.error));assert(lease->fulfill(*body,f.error));}
        assert(!lease->pending());assert(f.collect());assert(f.domain->heap->string(*text,f.error));
    }
    for(long budget=0;budget<4;++budget){
        Fixture f;auto lease=f.lease(4);bool ok=false;fail_after=budget;
        try{ok=lease->reject(std::string_view("a long diagnostic retained by native task completion beyond small string storage"),f.error);}catch(const std::bad_alloc&){}fail_after=-1;
        if(!ok){assert(lease->pending());assert(lease->reject("retry",f.error));}
        assert(!lease->pending());
    }
}
int main(){values_and_roots();authority();independent_store_lifetime();allocation_failures();std::cout<<"Typed external Task settlement, roots and failure gates passed\n";}
