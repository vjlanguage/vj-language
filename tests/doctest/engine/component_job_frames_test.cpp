#ifdef NDEBUG
#undef NDEBUG
#endif
#include "vj/component_job_frames.hpp"
#include "doctest/doctest.h"
#include <array>
#include <thread>
#include <cstdlib>
#include <new>
#include "vj/value_store.hpp"
using namespace vj::engine::cpp;
struct References {
    ValueStore values;
    int validations=0;
    bool fail_validation=false;
    static bool validate(void* context,const CheckedValueLayouts& shapes,std::uint32_t shape,VjValue value,std::string& error){
        auto& owner=*static_cast<References*>(context);++owner.validations;
        if(owner.fail_validation)throw std::bad_alloc{};
        REQUIRE_UNARY(shapes.graph().nodes()[shape].kind==IR_TYPE_STRING);
        return owner.values.string_view(value,error).has_value();
    }
};
// Deterministic failure injection applies only to this standalone test binary.
thread_local int allocation_budget=-1;
void* operator new(std::size_t bytes){
    if(allocation_budget==0){allocation_budget=-1;throw std::bad_alloc{};}
    if(allocation_budget>0)--allocation_budget;
    if(auto* value=std::malloc(bytes?bytes:1))return value;throw std::bad_alloc{};
}
void* operator new[](std::size_t bytes){return ::operator new(bytes);}
void operator delete(void* pointer)noexcept{std::free(pointer);}
void operator delete[](void* pointer)noexcept{std::free(pointer);}
void operator delete(void* pointer,std::size_t)noexcept{std::free(pointer);}
void operator delete[](void* pointer,std::size_t)noexcept{std::free(pointer);}

TEST_CASE("Component frames preserve reuse, transfer and root ownership") {
    CheckedTypeNode record;record.kind=IR_TYPE_STRUCT;record.children={1,2};record.field_names={"number","text"};
    CheckedTypeNode number;number.kind=IR_TYPE_I64;CheckedTypeNode text;text.kind=IR_TYPE_STRING;
    CheckedTypeNode optional;optional.kind=IR_TYPE_NULLABLE;optional.children={2};
    CheckedTypeNode boolean;boolean.kind=IR_TYPE_I1;
    CheckedTypeNode empty;empty.kind=IR_TYPE_STRUCT;
    std::string error;auto graph=CheckedTypeGraph::admit_owned({record,number,text,optional,boolean,empty},{0,3,4,5},error);REQUIRE_UNARY(graph);
    auto layouts=CheckedValueLayouts::build(std::move(*graph),4096,error);REQUIRE_UNARY(layouts);
    auto shapes=std::make_shared<const CheckedValueLayouts>(std::move(*layouts));
    const std::uint32_t types[]{*shapes->graph().identity(0),*shapes->graph().identity(3),0,*shapes->graph().identity(4),*shapes->graph().identity(0),*shapes->graph().identity(5)};
    auto layout=ComponentFrameLayout::freeze(shapes,types,4096,error);REQUIRE_UNARY(layout);
    auto context=std::make_shared<References>();
    auto live=context->values.make_string("live",error);auto dead=context->values.make_string("dead",error);REQUIRE_UNARY(live&&dead);
    auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{context->values.arena_id(),19,context,References::validate});
    ComponentJobFrames job(shapes,refs,1024,32),other(shapes,refs,1024,32);
    for(int budget=0;budget<5;++budget){
        ComponentJobFrames failing(shapes,refs,1024,32);allocation_budget=budget;bool failed=false;
        try{(void)failing.push(layout,error);}catch(const std::bad_alloc&){failed=true;}
        allocation_budget=-1;REQUIRE_UNARY(failed&&failing.depth()==0);
        auto retry=failing.push(layout,error);REQUIRE_UNARY(retry&&failing.depth()==1);REQUIRE_UNARY(failing.pop(*retry,error)&&failing.depth()==0);
    }
    auto first=job.push(layout,error);REQUIRE_UNARY(first&&error.empty());
    // A fresh value-initialized segment must expose no initialized value or
    // managed root before the first publication.
    REQUIRE_UNARY(!job.with_value(*first,0,[](auto){return true;},error));error.clear();
    auto roots=job.root_source();std::vector<VjValue> found;
    REQUIRE_UNARY(materialize_root_sources(&roots,found,error)&&found.empty());
    const std::uint64_t payload[]{7,live->payload};REQUIRE_UNARY(job.publish(*first,0,payload,error));
    REQUIRE_UNARY(materialize_root_sources(&roots,found,error)&&found.size()==1&&found[0].payload==live->payload&&found[0].auxiliary==context->values.arena_id());
    {
        ComponentJobFrames::CollectionLease collection(job);
        std::vector<VjValue> reachable;REQUIRE_UNARY(context->values.trace_root_sources(&roots,reachable,error));
        REQUIRE_UNARY(!job.pop(*first,error)&&!job.publish(*first,0,payload,error)&&!job.push(layout,error));
        REQUIRE_UNARY(context->values.prepare_collection(error));REQUIRE_UNARY(context->values.sweep_traced(reachable));
    }
    REQUIRE_UNARY(context->values.string_view(*live,error)&&!context->values.string_view(*dead,error));
    const std::uint64_t absent[]{0,UINT64_MAX},present[]{1,live->payload},invalid_bool[]{2};
    const auto before=context->validations;REQUIRE_UNARY(job.publish(*first,1,absent,error));REQUIRE_UNARY(context->validations==before);
    found.clear();REQUIRE_UNARY(materialize_root_sources(&roots,found,error)&&found.size()==1);
    REQUIRE_UNARY(job.publish(*first,1,present,error));found.clear();REQUIRE_UNARY(materialize_root_sources(&roots,found,error)&&found.size()==2);
    REQUIRE_UNARY(job.publish(*first,1,absent,error));REQUIRE_UNARY(!job.publish(*first,2,{},error));REQUIRE_UNARY(!job.publish(*first,3,invalid_bool,error));
    context->fail_validation=true;bool validation_threw=false;
    try{(void)job.publish(*first,0,payload,error);}catch(const std::bad_alloc&){validation_threw=true;}
    context->fail_validation=false;REQUIRE_UNARY(validation_threw);
    auto failing_sink=+[](void*,std::span<const VjValue>,std::string& detail){detail="sink failure";return false;};
    REQUIRE_UNARY(!ComponentJobFrames::enumerate(&job,failing_sink,nullptr,error));
    auto throwing_sink=+[](void*,std::span<const VjValue>,std::string&)->bool{throw 1;};
    try{(void)ComponentJobFrames::enumerate(&job,throwing_sink,nullptr,error);REQUIRE_UNARY(false);}catch(int){}
    const std::uint64_t bad[]{8,UINT64_MAX};REQUIRE_UNARY(!job.publish(*first,0,bad,error));
    REQUIRE_UNARY(job.with_value(*first,0,[&](auto words){return words[0]==7&&words[1]==live->payload;},error));
    const std::uint64_t additional[]{9,live->payload};REQUIRE_UNARY(job.publish(*first,4,additional,error));
    const ComponentTransfer swap[]{{0,4},{4,0}};allocation_budget=0;
    const bool swapped = job.transfer(*first,*first,swap,error);
    allocation_budget=-1;
    REQUIRE(swapped);
    REQUIRE_UNARY(job.with_value(*first,0,[](auto words){return words[0]==9;},error));
    REQUIRE_UNARY(job.with_value(*first,4,[](auto words){return words[0]==7;},error));
    const ComponentTransfer duplicate[]{{0,4},{0,0}},mismatch[]{{0,1}};
    REQUIRE_UNARY(!job.transfer(*first,*first,duplicate,error)&&!job.transfer(*first,*first,mismatch,error));
    const ComponentTransfer zero[]{{5,5}};REQUIRE_UNARY(job.publish(*first,5,{},error));
    allocation_budget=0;
    const bool transferred_empty = job.transfer(*first,*first,zero,error);
    allocation_budget=-1;
    REQUIRE(transferred_empty);
    REQUIRE_UNARY(job.with_value(*first,5,[](auto words){return words.empty();},error));
    allocation_budget=0;bool growth_failed=false;try{(void)job.push(layout,error);}catch(const std::bad_alloc&){growth_failed=true;}
    allocation_budget=-1;REQUIRE_UNARY(growth_failed&&job.depth()==1);
    REQUIRE_UNARY(job.with_value(*first,0,[](auto words){return words[0]==9;},error));
    auto second=job.push(layout,error);REQUIRE_UNARY(second);
    allocation_budget=0;
    const bool transferred_to_second = job.transfer(*second,*first,zero,error);
    allocation_budget=-1;
    REQUIRE(transferred_to_second);
    REQUIRE_UNARY(job.with_value(*second,5,[](auto words){return words.empty();},error));
    // Detached job preparation copies canonical arguments without allocations.
    auto detached=other.push(layout,error);REQUIRE_UNARY(detached);
    const ComponentTransfer cross[]{{0,0},{4,4},{5,5}};
    allocation_budget=0;
    const bool transferred_to_detached = other.transfer_from(*detached,job,*first,cross,error);
    allocation_budget=-1;
    REQUIRE(transferred_to_detached);
    REQUIRE_UNARY(other.with_value(*detached,0,[](auto words){return words[0]==9;},error));
    REQUIRE_UNARY(other.with_value(*detached,4,[](auto words){return words[0]==7;},error));
    REQUIRE_UNARY(other.with_value(*detached,5,[](auto words){return words.empty();},error));
    // The detached destination alone keeps transferred managed values alive.
    auto detached_roots=other.root_source();
    {ComponentJobFrames::CollectionLease source_frozen(job),destination_frozen(other);
        std::vector<VjValue> reachable;REQUIRE_UNARY(context->values.trace_root_sources(&detached_roots,reachable,error));
        REQUIRE_UNARY(!reachable.empty());REQUIRE_UNARY(context->values.prepare_collection(error));REQUIRE_UNARY(context->values.sweep_traced(reachable));}
    REQUIRE_UNARY(context->values.string_view(*live,error));
    const ComponentTransfer partial_bad[]{{0,4},{3,3}};
    REQUIRE_UNARY(!other.transfer_from(*detached,job,*first,partial_bad,error));
    REQUIRE_UNARY(other.with_value(*detached,0,[](auto words){return words[0]==9;},error));
    REQUIRE_UNARY(!other.transfer_from(*detached,job,*first,duplicate,error));
    REQUIRE_UNARY(!other.transfer_from(*detached,job,*first,mismatch,error));
    auto foreign_refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{context->values.arena_id(),19,context,References::validate});
    ComponentJobFrames foreign(shapes,foreign_refs,1024,32);auto foreign_frame=foreign.push(layout,error);REQUIRE_UNARY(foreign_frame);
    REQUIRE_UNARY(!foreign.transfer_from(*foreign_frame,job,*first,cross,error));
    {ComponentJobFrames::CollectionLease frozen(job);REQUIRE_UNARY(!other.transfer_from(*detached,job,*first,cross,error));}
    {ComponentJobFrames::CollectionLease frozen(other);REQUIRE_UNARY(!other.transfer_from(*detached,job,*first,cross,error));}
    REQUIRE_UNARY(other.pop(*detached,error));REQUIRE_UNARY(!other.transfer_from(*detached,job,*first,cross,error));
    const ComponentTransfer copy[]{{0,0}},uninitialized[]{{3,3}};
    REQUIRE_UNARY(!job.transfer(*second,*first,uninitialized,error));REQUIRE_UNARY(job.transfer(*second,*first,copy,error));
    REQUIRE_UNARY(job.with_value(*second,0,[](auto words){return words[0]==9;},error));REQUIRE_UNARY(!job.pop(*first,error));REQUIRE_UNARY(!other.pop(*first,error));
    REQUIRE_UNARY(job.publish(*second,0,payload,error));
    REQUIRE_UNARY(job.pop(*second,error));auto reused=job.push(layout,error);REQUIRE_UNARY(reused);
    // Recycled words contained a managed reference in the previous frame.
    REQUIRE_UNARY(!job.with_value(*reused,0,[](auto){return true;},error));error.clear();
    REQUIRE_UNARY(!job.publish(*second,0,payload,error));
    found.clear();REQUIRE_UNARY(materialize_root_sources(&roots,found,error)&&found.size()==2);
    // The recycled frame's transfer marks may contain the prior activation's
    // marks. A failed duplicate transfer must not publish; a following valid
    // transfer must reset those marks and publish the expected value.
    REQUIRE_UNARY(!job.transfer(*reused,*first,duplicate,error));
    REQUIRE_UNARY(!job.with_value(*reused,0,[](auto){return true;},error));error.clear();
    REQUIRE_UNARY(job.transfer(*reused,*first,copy,error));
    REQUIRE_UNARY(job.with_value(*reused,0,[](auto words){return words[0]==9;},error));
    REQUIRE_UNARY(job.with_value(*first,0,[&](auto){std::vector<VjValue> nested;std::string nested_error;REQUIRE_UNARY(!materialize_root_sources(&roots,nested,nested_error));return true;},error));
    bool thread_rejected=false;std::thread thread([&]{thread_rejected=!job.pop(*reused,error);});thread.join();REQUIRE_UNARY(thread_rejected);
    REQUIRE_UNARY(job.pop(*reused,error)&&job.pop(*first,error));found.clear();REQUIRE_UNARY(materialize_root_sources(&roots,found,error)&&found.empty());
    {
        ComponentJobFrames::CollectionLease collection(job);std::vector<VjValue> reachable;
        REQUIRE_UNARY(context->values.trace_root_sources(&roots,reachable,error));REQUIRE_UNARY(context->values.prepare_collection(error));REQUIRE_UNARY(context->values.sweep_traced(reachable));
    }
    REQUIRE_UNARY(!context->values.string_view(*live,error));
}
