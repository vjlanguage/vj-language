#include "vj/component_job_frames.hpp"
#include "vj/component_collection.hpp"
#include "support/component_environment_program.hpp"
#include <cassert>
#include <array>
#include <atomic>
#include <cstdlib>
#include <new>
#include <iostream>
using namespace vj::engine::cpp;
static std::atomic<bool> deny_allocation{false};
void* operator new(std::size_t size){if(deny_allocation)throw std::bad_alloc{};if(auto* p=std::malloc(size?size:1))return p;throw std::bad_alloc{};}
void* operator new[](std::size_t size){return ::operator new(size);}
void operator delete(void* p)noexcept{std::free(p);}
void operator delete[](void* p)noexcept{std::free(p);}
void operator delete(void* p,std::size_t)noexcept{std::free(p);}
void operator delete[](void* p,std::size_t)noexcept{std::free(p);}
struct Domain{
    std::shared_ptr<ComponentHeap> heap;
    std::shared_ptr<ComponentEnvironmentStore> env;
    static bool validate(void* raw,const CheckedValueLayouts& shapes,std::uint32_t shape,VjValue value,std::string& error){
        auto& d=*static_cast<Domain*>(raw);
        if(shapes.graph().nodes()[shape].kind==IR_TYPE_FUNCTION)return d.env->validate_callable(shape,value,error);
        return d.heap->validate(shape,value,error);
    }
};
int main(){
    auto p=test::component_environment_program();std::string error;error.reserve(1024);auto d=std::make_shared<Domain>();d->heap=std::make_shared<ComponentHeap>(p->shapes(),32,4096);
    auto tasks=ComponentTaskStore::create(p->shapes(),32,error);assert(tasks);
    auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{d->heap->arena_id(),tasks->arena_id(),d,Domain::validate});auto roots=std::make_shared<ConstructionRoots>(refs);
    d->env=ComponentEnvironmentStore::create(p,32,error);assert(d->env&&d->env->bind(refs,roots,error)&&d->heap->bind_references(refs,error)&&tasks->bind_references(refs,error));
    auto& env=*d->env;auto cell=env.cell(*p->shapes()->graph().identity(2),error);assert(cell);
    auto text=d->heap->make_string(*p->shapes()->graph().identity(1),"builder snapshot",error);assert(text);
    ComponentJobFrames job(p->shapes(),refs,4096,128);auto frame=job.push(p->functions()[0].executable->frame,error);assert(frame);const std::uint64_t initial[]{42,text->payload};assert(job.publish(*frame,2,initial,error));
    assert(job.with_canonical_value(*frame,2,[&](const auto& value){return env.assign(*cell,value,error);},error));
    auto foreign_refs=std::make_shared<const ComponentReferenceOwner>(*refs);
    ComponentJobFrames foreign_job(p->shapes(),foreign_refs,4096,128);
    auto foreign_frame=foreign_job.push(p->functions()[0].executable->frame,error);assert(foreign_frame);
    assert(foreign_job.publish(*foreign_frame,2,initial,error));
    assert(foreign_job.with_canonical_value(*foreign_frame,2,[&](const auto& value){
        return !env.build_closure(2,[&](auto& writer,auto& detail){return writer.copy(value,detail);},error);
    },error));
    assert(foreign_job.pop(*foreign_frame,error));
    std::optional<VjValue> copied;
    assert(job.with_canonical_value(*frame,2,[&](const auto& value){copied=env.build_closure(2,[&](auto& writer,auto& detail){return writer.copy(value,detail);},error);return bool(copied);},error));
    auto shared=env.build_closure(0,[&](auto& writer,auto& detail){return writer.share(*cell,detail);},error);assert(shared);
    assert(!env.build_closure(2,[](auto&,auto&){return true;},error));
    assert(job.with_canonical_value(*frame,2,[&](const auto& value){
        return !env.build_closure(0,[&](auto& writer,auto& detail){assert(!writer.copy(value,detail));assert(!writer.share(*cell,detail));return true;},error);
    },error));
    auto wrong=*cell;++wrong.auxiliary;
    assert(!env.build_closure(0,[&](auto& writer,auto& detail){assert(!writer.share(wrong,detail));assert(!writer.share(*cell,detail));return true;},error));
    assert(job.publish(*frame,0,std::array<std::uint64_t,1>{42},error));
    assert(job.with_canonical_value(*frame,0,[&](const auto& value){return !env.build_closure(2,[&](auto& writer,auto& detail){return writer.copy(value,detail);},error);},error));
    const std::uint64_t replacement[]{99,text->payload};assert(job.publish(*frame,2,replacement,error));
    assert(job.with_canonical_value(*frame,2,[&](const auto& value){return env.assign(*cell,value,error);},error));
    auto from_cell=env.build_closure(2,[&](auto& writer,auto& detail){
        assert(!env.cell(*p->shapes()->graph().identity(2),detail));return writer.copy_cell(*cell,detail);
    },error);assert(from_cell);
    assert(env.borrow_closure(*copied,[](const auto&,const auto& captures,auto&){return captures[0].words.size()==2&&captures[0].words[0]==42;},error));
    assert(env.borrow_closure(*from_cell,[](const auto&,const auto& captures,auto&){return captures[0].words.size()==2&&captures[0].words[0]==99;},error));
    auto uninitialized=env.cell(*p->shapes()->graph().identity(2),error);assert(uninitialized);
    assert(!env.build_closure(2,[&](auto& writer,auto& detail){return writer.copy_cell(*uninitialized,detail);},error));
    std::unique_ptr<ConstructionRoots::CollectionLease> frozen;
    assert(!env.build_closure(2,[&](auto& writer,auto& detail){assert(writer.copy_cell(*cell,detail));frozen=ConstructionRoots::freeze(roots,detail);assert(frozen);return true;},error));frozen.reset();
    bool producer_called=false,threw=false;deny_allocation=true;
    try{(void)env.build_closure(2,[&](auto&,auto&){producer_called=true;return true;},error);}catch(const std::bad_alloc&){threw=true;}
    deny_allocation=false;assert(threw&&!producer_called);
    threw=false;
    try{(void)env.build_closure(2,[&](auto& writer,auto& detail){assert(writer.copy_cell(*cell,detail));throw 17;return true;},error);}catch(int value){assert(value==17);threw=true;}
    assert(threw&&env.validate_cell(*cell,*p->shapes()->graph().identity(2),error));
    producer_called=false;threw=false;
    try{(void)env.build_closure(2,[&](auto& writer,auto& detail){assert(writer.copy_cell(*cell,detail));producer_called=true;deny_allocation=true;return true;},error);}catch(const std::bad_alloc&){threw=true;}
    deny_allocation=false;assert(threw&&producer_called);
    auto recovered=env.build_closure(2,[&](auto& writer,auto& detail){return writer.copy_cell(*cell,detail);},error);assert(recovered);
    const auto callable_shape=*p->shapes()->graph().identity(3)-1;
    assert(env.validate_callable(callable_shape,*copied,error));
    assert(job.pop(*frame,error));const VjValue live[]{*copied,*shared,*from_cell};const std::span<const VjValue> external(live);auto base=roots->root_source();RootSource source{&base,&external,enumerate_root_span};
    {auto lease=ConstructionRoots::freeze(roots,error);assert(lease&&ComponentCollector::collect(*d->heap,tasks.get(),&source,error,&env));}
    assert(d->heap->string(*text,error)=="builder snapshot"&&env.validate_cell(*cell,*p->shapes()->graph().identity(2),error));
    {auto lease=ConstructionRoots::freeze(roots,error);assert(lease&&ComponentCollector::collect(*d->heap,tasks.get(),&base,error,&env));}
    assert(!env.validate_callable(callable_shape,*copied,error)&&!env.validate_cell(*cell,*p->shapes()->graph().identity(2),error));
    std::cout<<"canonical closure builder snapshots, shared cells, atomic failures and GC passed\n";
}
