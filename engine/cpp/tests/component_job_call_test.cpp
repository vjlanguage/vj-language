#include "vj/component_job_frames.hpp"
#include <cassert>
#include <bit>
#include <cstdlib>
#include <new>
#include "vj/value_store.hpp"
using namespace vj::engine::cpp;
thread_local int allocation_budget=-1;
void* operator new(std::size_t bytes){if(allocation_budget==0)throw std::bad_alloc{};if(allocation_budget>0)--allocation_budget;if(auto* p=std::malloc(bytes?bytes:1))return p;throw std::bad_alloc{};}
void* operator new[](std::size_t bytes){return ::operator new(bytes);}
void operator delete(void* p)noexcept{std::free(p);}
void operator delete[](void* p)noexcept{std::free(p);}
void operator delete(void* p,std::size_t)noexcept{std::free(p);}
void operator delete[](void* p,std::size_t)noexcept{std::free(p);}
static CheckedTypeNode node(IRTypeKind kind,std::vector<std::uint32_t> children={}){CheckedTypeNode v;v.kind=kind;v.children.assign(children.begin(), children.end());return v;}
int main(){
    std::string error;auto graph=CheckedTypeGraph::admit_owned({node(IR_TYPE_I64),node(IR_TYPE_I1),node(IR_TYPE_VOID),node(IR_TYPE_FUNCTION,{0,0}),node(IR_TYPE_FUNCTION,{2,0}),node(IR_TYPE_STRUCT),node(IR_TYPE_FUNCTION,{5,5})},{3,4,6},error);assert(graph);
    auto value=CheckedValueLayouts::build(std::move(*graph),4096,error);assert(value);auto shapes=std::make_shared<const CheckedValueLayouts>(std::move(*value));
    const std::uint32_t types[]{*shapes->graph().identity(0),*shapes->graph().identity(0),*shapes->graph().identity(1),*shapes->graph().identity(5)};
    auto layout=ComponentFrameLayout::freeze(shapes,types,4096,error);assert(layout);
    auto context=std::make_shared<int>(0);auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{1,2,context,+[](void*,const CheckedValueLayouts&,std::uint32_t,VjValue,std::string&){return false;}});
    const std::uint32_t args[]{0};const ComponentParameter parameters[]{{0,0}};
    auto site=ComponentCallSite::freeze(layout,layout,*shapes->graph().identity(3),args,parameters,1,error);assert(site);
    ComponentJobFrames job(shapes,refs,1024,64);auto root=job.push(layout,error);assert(root);
    const std::uint64_t ten[]{10},old[]{99},yes[]{1};assert(job.publish(*root,0,ten,error)&&job.publish(*root,1,old,error));
    auto empty_root=job.push(layout,error);assert(empty_root);
    assert(job.publish(*empty_root,1,old,error));
    assert(!job.enter_call(*empty_root,site,error)&&job.depth()==2);
    assert(job.with_value(*empty_root,1,[](auto words){return words[0]==99;},error));
    assert(job.pop(*empty_root,error));
    ComponentJobFrames foreign(shapes,refs,1024,64);auto foreign_root=foreign.push(layout,error);assert(foreign_root);
    assert(!job.enter_call(*foreign_root,site,error)&&job.depth()==1);
    ComponentJobFrames exhausted(shapes,refs,layout->storage().total_words,64);auto exhausted_root=exhausted.push(layout,error);assert(exhausted_root);
    assert(exhausted.publish(*exhausted_root,0,ten,error)&&exhausted.publish(*exhausted_root,1,old,error));
    assert(!exhausted.enter_call(*exhausted_root,site,error)&&exhausted.depth()==1);
    assert(exhausted.with_value(*exhausted_root,1,[](auto words){return words[0]==99;},error));
    ComponentJobFrames allocating(shapes,refs,1024,layout->storage().total_words);auto allocating_root=allocating.push(layout,error);assert(allocating_root);
    assert(allocating.publish(*allocating_root,0,ten,error)&&allocating.publish(*allocating_root,1,old,error));
    allocation_budget=0;bool allocation_failed=false;try{(void)allocating.enter_call(*allocating_root,site,error);}catch(const std::bad_alloc&){allocation_failed=true;}
    allocation_budget=-1;assert(allocation_failed&&allocating.depth()==1);
    assert(allocating.with_value(*allocating_root,1,[](auto words){return words[0]==99;},error));
    allocation_budget=0;auto child=job.enter_call(*root,site,error);allocation_budget=-1;assert(child&&job.depth()==2);
    assert(!job.with_value(*root,1,[](auto){return true;},error));assert(!job.publish(*root,1,old,error));assert(!job.pop(*child,error));
    assert(job.with_value(*child,0,[](auto words){return words[0]==10;},error));
    assert(job.publish(*child,2,yes,error));assert(!job.finish_call(*child,2,error));
    allocation_budget=0;assert(job.finish_call(*child,0,error));allocation_budget=-1;
    assert(job.depth()==1&&!job.finish_call(*child,0,error));assert(job.with_value(*root,1,[](auto words){return words[0]==10;},error));
    auto next=job.enter_call(*root,site,error);assert(next);auto nested=job.enter_call(*next,site,error);assert(nested);
    assert(job.cancel_call(*next,error)&&job.depth()==1);assert(!job.publish(*root,0,ten,error));assert(!job.enter_call(*root,site,error));assert(job.pop(*root,error));
    root=job.push(layout,error);assert(root);assert(job.publish(*root,0,ten,error));
    auto void_site=ComponentCallSite::freeze(layout,layout,*shapes->graph().identity(4),args,parameters,{},error);assert(void_site);
    child=job.enter_call(*root,void_site,error);assert(child);assert(!job.finish_call(*child,0,error));assert(job.finish_call(*child,{},error));
    const std::uint32_t empty_args[]{3};const ComponentParameter empty_params[]{{0,3}};
    auto empty_site=ComponentCallSite::freeze(layout,layout,*shapes->graph().identity(6),empty_args,empty_params,3,error);assert(empty_site);
    assert(job.publish(*root,3,{},error));child=job.enter_call(*root,empty_site,error);assert(child);
    assert(!job.finish_call(*child,{},error));assert(job.finish_call(*child,3,error));assert(job.with_value(*root,3,[](auto words){return words.empty();},error));
    auto discarded=ComponentCallSite::freeze(layout,layout,*shapes->graph().identity(3),args,parameters,{},error);assert(discarded);
    child=job.enter_call(*root,discarded,error);assert(child);assert(!job.finish_call(*child,{},error));assert(!job.finish_call(*child,2,error));assert(!job.finish_call(*child,1,error));assert(job.finish_call(*child,0,error));
    assert(job.pop(*root,error));

    auto reference_graph=CheckedTypeGraph::admit_owned({node(IR_TYPE_STRING),node(IR_TYPE_FUNCTION,{0,0})},{1},error);assert(reference_graph);
    auto reference_value=CheckedValueLayouts::build(std::move(*reference_graph),4096,error);assert(reference_value);
    auto reference_shapes=std::make_shared<const CheckedValueLayouts>(std::move(*reference_value));
    const std::uint32_t reference_types[]{*reference_shapes->graph().identity(0)};
    auto reference_layout=ComponentFrameLayout::freeze(reference_shapes,reference_types,4096,error);assert(reference_layout);
    auto store=std::make_shared<ValueStore>();auto live=store->make_string("crossCall",error);assert(live);
    auto reference_owner=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{store->arena_id(),2,store,+[](void* context,const CheckedValueLayouts&,std::uint32_t,VjValue value,std::string& detail){return static_cast<ValueStore*>(context)->string_view(value,detail).has_value();}});
    auto reference_site=ComponentCallSite::freeze(reference_layout,reference_layout,*reference_shapes->graph().identity(1),args,parameters,0,error);assert(reference_site);
    ComponentJobFrames reference_job(reference_shapes,reference_owner,1024,64);auto reference_root=reference_job.push(reference_layout,error);assert(reference_root);
    const std::uint64_t payload[]{live->payload};assert(reference_job.publish(*reference_root,0,payload,error));
    auto reference_child=reference_job.enter_call(*reference_root,reference_site,error);assert(reference_child);
    auto roots=reference_job.root_source();
    auto collect=[&]{ComponentJobFrames::CollectionLease lease(reference_job);std::vector<VjValue> reachable;assert(store->trace_root_sources(&roots,reachable,error));assert(store->prepare_collection(error));assert(store->sweep_traced(reachable));};
    collect();assert(store->string_view(*live,error));assert(reference_job.finish_call(*reference_child,0,error));
    collect();assert(store->string_view(*live,error));assert(reference_job.pop(*reference_root,error));
    collect();assert(!store->string_view(*live,error));

    // A checked call with two managed strings and one scalar must preserve
    // every formal independently. This is the smallest regression for host
    // operations whose signature mixes reference and scalar arguments.
    auto mixed_graph=CheckedTypeGraph::admit_owned({node(IR_TYPE_STRING),node(IR_TYPE_I64),node(IR_TYPE_VOID),
        node(IR_TYPE_FUNCTION,{2,0,0,1})},{3},error);assert(mixed_graph);
    auto mixed_value=CheckedValueLayouts::build(std::move(*mixed_graph),4096,error);assert(mixed_value);
    auto mixed_shapes=std::make_shared<const CheckedValueLayouts>(std::move(*mixed_value));
    const std::uint32_t mixed_types[]{*mixed_shapes->graph().identity(0),*mixed_shapes->graph().identity(0),*mixed_shapes->graph().identity(1),
        *mixed_shapes->graph().identity(0),*mixed_shapes->graph().identity(0),*mixed_shapes->graph().identity(1)};
    auto mixed_layout=ComponentFrameLayout::freeze(mixed_shapes,mixed_types,4096,error);assert(mixed_layout);
    auto mixed_first=store->make_string("first",error),mixed_second=store->make_string("second",error);assert(mixed_first&&mixed_second);
    auto mixed_owner=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{store->arena_id(),2,store,+[](void* context,const CheckedValueLayouts&,std::uint32_t,VjValue value,std::string& detail){return static_cast<ValueStore*>(context)->string_view(value,detail).has_value();}});
    const std::uint32_t mixed_args[]{0,1,2};
    const ComponentParameter mixed_parameters[]{{0,3},{1,4},{2,5}};
    auto mixed_site=ComponentCallSite::freeze(mixed_layout,mixed_layout,*mixed_shapes->graph().identity(3),mixed_args,mixed_parameters,{},error);assert(mixed_site);
    ComponentJobFrames mixed_job(mixed_shapes,mixed_owner,1024,64);auto mixed_root=mixed_job.push(mixed_layout,error);assert(mixed_root);
    const std::uint64_t mixed_first_word[]{mixed_first->payload},mixed_second_word[]{mixed_second->payload},mixed_int[]{std::bit_cast<std::uint64_t>(std::int64_t{17})};
    assert(mixed_job.publish(*mixed_root,0,mixed_first_word,error)&&mixed_job.publish(*mixed_root,1,mixed_second_word,error)&&mixed_job.publish(*mixed_root,2,mixed_int,error));
    auto mixed_child=mixed_job.enter_call(*mixed_root,mixed_site,error);assert(mixed_child);
    assert(mixed_job.with_value(*mixed_child,3,[&](auto words){return words.size()==1&&words[0]==mixed_first->payload;},error));
    assert(mixed_job.with_value(*mixed_child,4,[&](auto words){return words.size()==1&&words[0]==mixed_second->payload;},error));
    assert(mixed_job.with_value(*mixed_child,5,[&](auto words){return words.size()==1&&words[0]==mixed_int[0];},error));
    assert(mixed_job.finish_call(*mixed_child,{},error));assert(mixed_job.pop(*mixed_root,error));
}
