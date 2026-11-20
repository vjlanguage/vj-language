#include "vj/component_collection.hpp"
#include "support/component_environment_program.hpp"
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <new>

static long fail_after = -1;
void* operator new(std::size_t size) {
    if (fail_after == 0) throw std::bad_alloc();
    if (fail_after > 0) --fail_after;
    if (auto* value = std::malloc(size ? size : 1)) return value;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* value) noexcept { std::free(value); }
void operator delete[](void* value) noexcept { std::free(value); }
void operator delete(void* value, std::size_t) noexcept { std::free(value); }
void operator delete[](void* value, std::size_t) noexcept { std::free(value); }
using namespace vj::engine::cpp;
struct Domain {
    std::shared_ptr<ComponentHeap> heap;
    std::shared_ptr<ComponentTaskStore> tasks;
    std::shared_ptr<ComponentEnvironmentStore> environments;
    static bool validate(void* raw,const CheckedValueLayouts& shapes,std::uint32_t shape,VjValue value,std::string& error) {
        auto& d=*static_cast<Domain*>(raw);
        if(d.heap->shapes().get()!=&shapes){error="foreign shapes";return false;}
        const auto kind=shapes.graph().nodes()[shape].kind;
        if(kind==IR_TYPE_FUNCTION && ComponentEnvironmentStore::is_closure(value.payload))return d.environments->validate_callable(shape,value,error);
        return kind==IR_TYPE_TASK ? d.tasks->validate(shape,value,error):d.heap->validate(shape,value,error);
    }
};
struct Fixture {
    std::shared_ptr<const CheckedComponentProgram> code=test::component_environment_program();
    std::shared_ptr<Domain> domain;
    std::shared_ptr<const ComponentReferenceOwner> refs;
    std::shared_ptr<ConstructionRoots> roots;
    std::string error;
    explicit Fixture(std::uint32_t limit=64) {
        auto policy=ComponentCodePolicy{code,[](const void* raw,VjValue v,std::string&){
            const auto& p=*static_cast<const CheckedComponentProgram*>(raw);
            return v.payload<p.functions().size() && !p.functions()[v.payload].closure_code;
        }};
        domain=std::make_shared<Domain>(Domain{std::make_shared<ComponentHeap>(code->shapes(),64,4096,ComponentNativePolicy{},policy),
            ComponentTaskStore::create(code->shapes(),64,error),ComponentEnvironmentStore::create(code,limit,error)});
        refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{domain->heap->arena_id(),domain->tasks->arena_id(),domain,Domain::validate});
        roots=std::make_shared<ConstructionRoots>(refs);
        assert(domain->heap->bind_references(refs,error));assert(domain->tasks->bind_references(refs,error));
        assert(domain->environments->bind(refs,roots,error));
    }
    std::uint32_t word(unsigned id){return *code->shapes()->graph().identity(id);}
    std::unique_ptr<ValueConstruction> value(unsigned id,std::span<const std::uint64_t> words) {
        auto result=ValueConstruction::create(code->shapes(),roots,word(id),error);assert(result);
        assert(result->write({},words,error));return result;
    }
    std::unique_ptr<ValueConstruction> record(std::uint64_t number,std::string_view text,VjValue* retained=nullptr) {
        auto result=ValueConstruction::create(code->shapes(),roots,word(2),error);assert(result);
        auto str=domain->heap->make_string(word(1),text,error);assert(str);if(retained)*retained=*str;
        const std::uint64_t words[]{number,str->payload};assert(result->write({},words,error));return result;
    }
    VjValue closure(unsigned site,VjValue cell) {
        std::vector<ComponentEnvironmentStore::Capture> captures;captures.push_back({{},cell});
        auto c=domain->environments->closure(site,std::move(captures),error);assert(c);return *c;
    }
    bool collect(std::span<const VjValue> external={}) {
        auto lease=ConstructionRoots::freeze(roots,error);if(!lease)return false;
        const auto registered=lease->root_source();const RootSource source{&registered,&external,enumerate_root_span};
        return ComponentCollector::collect(*domain->heap,domain->tasks.get(),&source,error,domain->environments.get());
    }
};
int main() {
    Fixture f;
    assert(f.code->closure_sites().size()==3);
    assert(f.code->closure_sites()[0].captures[0].type_word==f.word(2));
    assert(f.code->functions()[0].site_indices->by_instruction[6]==0 &&
        f.code->functions()[0].site_indices->by_instruction[7]==1);
    auto& env=*f.domain->environments;
    const auto cell=*env.cell(f.word(2),f.error);
    assert(!env.borrow_cell(cell,[](auto,auto&){return true;},f.error));
    auto closure=f.closure(0,cell), second=f.closure(0,cell);
    VjValue old_text{},new_text{};
    auto old=f.record(10,"snapshot",&old_text);assert(env.set(cell,*old,f.error));
    auto snapshot=f.record(10,"snapshot",&old_text);
    std::vector<ComponentEnvironmentStore::Capture> captures;captures.push_back({snapshot->seal(f.error),{}});assert(captures[0].value);
    auto frozen=*env.closure(2,std::move(captures),f.error);
    auto current=f.record(20,"shared latest",&new_text);assert(env.set(cell,*current,f.error));
    const VjValue live[]{closure,second,frozen};assert(f.collect(live));
    assert(f.domain->heap->string(old_text,f.error)=="snapshot" && f.domain->heap->string(new_text,f.error)=="shared latest");
    assert(env.borrow_cell(cell,[&](auto words,auto&){return words.size()==2&&words[0]==20&&words[1]==new_text.payload;},f.error));
    assert(env.borrow_closure(second,[&](const auto& site,const auto& captures,auto&){
        assert(site.target==1&&captures[0].cell.payload==cell.payload);
        std::string detail;assert(!env.cell(f.word(2),detail));assert(!f.collect(live));return true;
    },f.error));
    assert(env.borrow_closure(frozen,[&](const auto&,const auto& captures,auto&){
        const auto words=captures[0].words;return words.size()==2&&words[0]==10;
    },f.error));
    auto wrong=f.value(0,std::vector<std::uint64_t>{99});assert(!env.set(cell,*wrong,f.error));assert(wrong->abort(f.error));
    auto other_roots=std::make_shared<ConstructionRoots>(f.refs);
    auto foreign=ValueConstruction::create(f.code->shapes(),other_roots,f.word(2),f.error);assert(foreign);
    const std::uint64_t foreign_words[]{30,new_text.payload};assert(foreign->write({},foreign_words,f.error));
    assert(!env.set(cell,*foreign,f.error));assert(foreign->abort(f.error));
    bool denied=false;std::thread worker([&]{std::string e;denied=!env.cell(f.word(2),e);});worker.join();assert(denied);
    // Joint Task and array edges retain environments without unconditional roots.
    const auto array=*f.domain->heap->make_array(f.word(5),1,std::vector<std::uint64_t>{closure.payload},f.error);
    auto pending=f.domain->tasks->pending(f.word(4),f.error);assert(pending);
    auto body=f.value(3,std::vector<std::uint64_t>{frozen.payload});assert(pending->resolver->fulfill(*body,f.error));
    const VjValue joint[]{array,pending->task};assert(f.collect(joint));assert(env.validate_callable(3,closure,f.error));
    assert(env.validate_callable(3,frozen,f.error));
    assert(f.word(6)==f.word(3) && env.validate_callable(6,frozen,f.error));
    assert(!env.validate_callable(2,frozen,f.error));
    // A cell-to-closure cycle is traced once and reclaimed when unrooted.
    const auto recursive=*env.cell(f.word(3),f.error);const auto cycle=f.closure(1,recursive);
    auto recursive_value=f.value(3,std::vector<std::uint64_t>{cycle.payload});assert(env.set(recursive,*recursive_value,f.error));
    const VjValue cycle_root[]{cycle};assert(f.collect(cycle_root));assert(env.validate_cell(recursive,f.word(3),f.error));
    assert(!env.validate_callable(3,closure,f.error));assert(!f.domain->heap->string(new_text,f.error));
    assert(f.collect());assert(!env.validate_callable(3,cycle,f.error));assert(!env.validate_cell(recursive,f.word(3),f.error));
    auto reused=*env.cell(f.word(3),f.error);assert(reused.payload!=recursive.payload);
    // Stale/foreign roots abort before any owner sweeps.
    const auto keep=*f.domain->heap->make_string(f.word(1),"preserved on failure",f.error);
    const VjValue invalid[]{cycle};assert(!f.collect(invalid));assert(f.domain->heap->string(keep,f.error));
    auto other=ComponentEnvironmentStore::create(f.code,64,f.error);assert(other->bind(f.refs,f.roots,f.error));
    const auto other_cell=*other->cell(f.word(2),f.error);std::vector<ComponentEnvironmentStore::Capture> foreign_capture;
    foreign_capture.push_back({{},other_cell});const auto foreign_closure=*other->closure(0,std::move(foreign_capture),f.error);
    assert(!env.validate_callable(3,foreign_closure,f.error));assert(!env.validate_cell(other_cell,f.word(2),f.error));
    for(long allocation=0;allocation<8;++allocation) {
        Fixture faults;auto& owner=*faults.domain->environments;
        const auto c=*owner.cell(faults.word(2),faults.error);auto a=faults.record(1,"old");assert(owner.set(c,*a,faults.error));
        auto replacement=faults.record(2,"replacement");fail_after=allocation;bool changed=false;
        try{changed=owner.set(c,*replacement,faults.error);}catch(const std::bad_alloc&){}fail_after=-1;
        assert(owner.borrow_cell(c,[&](auto words,auto&){return words[0]==(changed?2u:1u);},faults.error));
        if(!changed)assert(owner.set(c,*replacement,faults.error));
        const auto function=faults.closure(0,c);const auto garbage=*faults.domain->heap->make_string(faults.word(1),"unswept",faults.error);
        const VjValue root[]{function};fail_after=allocation;bool collected=false;
        try{collected=faults.collect(root);}catch(const std::bad_alloc&){}fail_after=-1;
        assert(owner.validate_callable(3,function,faults.error));assert(owner.validate_cell(c,faults.word(2),faults.error));
        if(!collected)assert(faults.domain->heap->string(garbage,faults.error));assert(faults.collect(root));
    }
    for(long allocation=0;allocation<10;++allocation) {
        Fixture faults;auto& owner=*faults.domain->environments;
        const auto c=*owner.cell(faults.word(2),faults.error);auto a=faults.record(42,"publication input");assert(owner.set(c,*a,faults.error));
        std::vector<ComponentEnvironmentStore::Capture> captures;captures.push_back({{},c});
        fail_after=allocation;std::optional<VjValue> published;
        try{published=owner.closure(0,std::move(captures),faults.error);}catch(const std::bad_alloc&){}fail_after=-1;
        const VjValue root[]{published?*published:c};assert(faults.collect(root));
        assert(owner.borrow_cell(c,[](auto words,auto&){return words.size()==2&&words[0]==42;},faults.error));
        if(!published)published=faults.closure(0,c);
        assert(owner.validate_callable(3,*published,faults.error));
        assert(faults.collect());assert(!owner.validate_callable(3,*published,faults.error));
    }
    {
        Fixture tiny(1);auto& owner=*tiny.domain->environments;
        const auto c=*owner.cell(tiny.word(2),tiny.error);const auto fn=tiny.closure(0,c);
        assert(!owner.cell(tiny.word(2),tiny.error));
        std::vector<ComponentEnvironmentStore::Capture> captures;captures.push_back({{},c});
        assert(!owner.closure(0,std::move(captures),tiny.error));
        const VjValue root[]{fn};assert(tiny.collect(root));assert(owner.validate_cell(c,tiny.word(2),tiny.error));
        assert(tiny.collect());const auto next=*owner.cell(tiny.word(2),tiny.error);
        const auto next_fn=tiny.closure(0,next);assert(next.payload!=c.payload && next_fn.payload!=fn.payload);
        assert(!owner.validate_cell(c,tiny.word(2),tiny.error));assert(!owner.validate_callable(3,fn,tiny.error));
    }
    std::weak_ptr<Domain> weak;std::shared_ptr<ComponentEnvironmentStore> survivor;
    {Fixture temporary;weak=temporary.domain;survivor=temporary.domain->environments;}
    assert(weak.expired());std::string detail;assert(!survivor->cell(f.word(2),detail));
    std::cout<<"frozen captures, full typed shared cells, snapshots, joint cycles and transactional failure gates passed\n";
}
