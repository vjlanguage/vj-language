#include "vj/component_job_storage.hpp"
#include <cassert>
#include <stdexcept>
#include <cstdlib>
#include <new>
#include <thread>
#include <type_traits>
using namespace vj::engine::cpp;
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

int main(){
    for(int budget=0;budget<3;++budget){
        ComponentJobStorage failing(64,8);allocation_budget=budget;bool failed=false;
        try{(void)failing.push(4);}catch(const std::bad_alloc&){failed=true;}
        allocation_budget=-1;assert(failed&&failing.depth()==0);
        auto valid=failing.push(4);assert(valid&&failing.pop(*valid));
    }

    ComponentJobStorage stack(64,8),foreign(64,8);
    bool thread_rejected=false;
    std::thread other([&]{try{(void)stack.push(1);}catch(const std::logic_error&){thread_rejected=true;}});other.join();assert(thread_rejected);
    auto first=stack.push(4);assert(first);assert(stack.retained_words()==8);assert(stack.retained_record_capacity()>=1);
    std::uint64_t* address=nullptr;
    stack.with_words(*first,[&](auto words){address=words.data();words[0]=42;});
    allocation_budget=0;bool growth_failed=false;
    try{(void)stack.push(12);}catch(const std::bad_alloc&){growth_failed=true;}
    allocation_budget=-1;assert(growth_failed&&stack.depth()==1);
    stack.with_words(*first,[&](auto words){assert(words.data()==address&&words[0]==42);});
    auto second=stack.push(12);assert(second);
    stack.with_words(*first,[&](auto words){assert(words.data()==address&&words[0]==42);});
    allocation_budget=0;
    stack.with_pair_words(*first,*second,[&](auto from,auto to){
        to[0]=from[0];assert(!stack.pop(*second)&&!stack.push(1));
    });
    allocation_budget=-1;
    stack.with_pair_words(*first,*first,[](auto a,auto b){assert(a.data()==b.data());});
    std::size_t visited=0;
    allocation_budget=0;
    assert(stack.visit_words([&](const auto&,auto words){
        static_assert(std::is_const_v<typename decltype(words)::element_type>);
        ++visited;assert(words[0]==42);assert(!stack.pop(*second)&&!stack.push(1));return true;
    }));
    allocation_budget=-1;assert(visited==2);
    visited=0;assert(!stack.visit_words([&](const auto&,auto){++visited;return false;}));assert(visited==1);
    auto foreign_frame=foreign.push(1);assert(foreign_frame);
    bool pair_rejected=false;try{stack.with_pair_words(*first,*foreign_frame,[](auto,auto){});}catch(const std::logic_error&){pair_rejected=true;}assert(pair_rejected);
    bool reentry_allowed=false;
    stack.visit_words([&](const auto&,auto){stack.with_words(*first,[&](auto){reentry_allowed=true;});return true;});assert(reentry_allowed);
    try{stack.with_pair_words(*first,*second,[](auto,auto){throw 1;});}catch(int){}
    try{stack.visit_words([](const auto&,auto)->bool{throw 1;});}catch(int){}
    assert(!stack.pop(*first));assert(!foreign.pop(*second));
    bool rejected=false;try{foreign.with_words(*first,[](auto){});}catch(const std::logic_error&){rejected=true;}assert(rejected);
    assert(stack.pop(*second));auto reused=stack.push(12);assert(reused);
    assert(!stack.pop(*second));assert(!stack.push(65));
    stack.with_words(*first,[&](auto words){assert(words[0]==42);assert(!stack.push(1));assert(!stack.pop(*reused));});
    assert(stack.pop(*reused));assert(stack.pop(*first));assert(stack.depth()==0);
    assert(stack.retained_words()>=20); // segmented capacity is retained while idle
    ComponentJobStorage nested(64,8);
    auto parent=nested.push(8);assert(parent);
    assert(nested.prepare_nested_segment(8));
    const auto nested_capacity=nested.retained_words();
    for(int i=0;i<128;++i){
        allocation_budget=0;
        assert(nested.prepare_nested_segment(8));
        nested.with_words(*parent,[&](auto){
            auto child=nested.push(8);assert(child);assert(nested.pop_admitted(*child));
        });
        allocation_budget=-1;
        assert(nested.retained_words()==nested_capacity);
    }
    assert(nested.pop(*parent));
    // An undersized spare segment must be replaced at the next stack depth,
    // not hidden behind a newly appended segment.
    ComponentJobStorage prepared(64,8);
    auto prepared_parent=prepared.push(8);assert(prepared_parent);
    auto spare=prepared.push(8);assert(spare && prepared.pop(*spare));
    allocation_budget=0;
    bool prepare_failed=false;
    try{(void)prepared.prepare_nested_segment(16);}catch(const std::bad_alloc&){prepare_failed=true;}
    allocation_budget=-1;
    assert(prepare_failed && prepared.depth()==1 && prepared.retained_words()==16);
    assert(prepared.prepare_nested_segment(16));
    assert(prepared.retained_words()==24);
    prepared.with_words(*prepared_parent,[&](auto words){
        words[0]=42;
        auto child=prepared.push(16);assert(child);
        assert(words[0]==42 && prepared.pop_admitted(*child));
    });
    assert(prepared.pop(*prepared_parent));
    // Replacing an undersized retained segment must discard its old capacity
    // from the ownership total before accounting for the replacement.
    ComponentJobStorage replacement(64,8);
    auto replacement_parent=replacement.push(8);assert(replacement_parent);
    auto replacement_child=replacement.push(12);assert(replacement_child);
    assert(replacement.pop(*replacement_child));
    allocation_budget=0;
    bool replacement_failed=false;
    try{(void)replacement.push(16);}catch(const std::bad_alloc&){replacement_failed=true;}
    allocation_budget=-1;
    assert(replacement_failed && replacement.depth()==1 && replacement.retained_words()==20);
    replacement_child=replacement.push(16);assert(replacement_child);
    assert(replacement.retained_words()==24);
    assert(replacement.pop(*replacement_child));
    assert(replacement.prepare_nested_segment(32));
    assert(replacement.retained_words()==40); // replace the inactive 16-word segment
    assert(replacement.pop(*replacement_parent));
    ComponentJobStorage multiple_replacement(96,8);
    auto root=multiple_replacement.push(8);assert(root);
    auto middle=multiple_replacement.push(12);assert(middle);
    auto leaf=multiple_replacement.push(20);assert(leaf);
    assert(multiple_replacement.pop(*leaf) && multiple_replacement.pop(*middle));
    middle=multiple_replacement.push(16);assert(middle);
    assert(multiple_replacement.retained_words()==24);
    assert(multiple_replacement.pop(*middle) && multiple_replacement.pop(*root));
    ComponentJobStorage overflow(64,8);
    auto overflow_parent=overflow.push(8);assert(overflow_parent);
    const auto overflow_capacity=overflow.retained_words();
    for(int i=0;i<128;++i){
        if(i>0)allocation_budget=0;
        overflow.with_words(*overflow_parent,[&](auto){
            auto child=overflow.push_overflow(8);assert(child);
            assert(overflow.retained_words()==overflow_capacity+8); // one retained overflow segment is reused
            assert(overflow.pop_admitted(*child));
        });
        allocation_budget=-1;
        assert(overflow.retained_words()==overflow_capacity+8);
    }
    allocation_budget=0;
    bool overflow_replacement_failed=false;
    try{
        overflow.with_words(*overflow_parent,[&](auto){(void)overflow.push_overflow(12);});
    }catch(const std::bad_alloc&){overflow_replacement_failed=true;}
    allocation_budget=-1;
    assert(overflow_replacement_failed && overflow.depth()==1 && overflow.retained_words()==overflow_capacity+8);
    overflow.with_words(*overflow_parent,[&](auto){
        auto larger=overflow.push_overflow(12);assert(larger);
        assert(overflow.retained_words()==overflow_capacity+12); // replace the unused smaller depth slot
        assert(overflow.pop_admitted(*larger));
    });
    assert(overflow.retained_words()==overflow_capacity+12);
    assert(overflow.pop(*overflow_parent));
    ComponentJobStorage zero_overflow(16,8);
    auto zero_parent=zero_overflow.push(0);assert(zero_parent);
    zero_overflow.with_words(*zero_parent,[&](auto){
        auto child=zero_overflow.push_overflow(8);assert(child);
        assert(zero_overflow.pop_admitted(*child));
    });
    assert(zero_overflow.retained_words()==16); // the empty parent and reusable child slot remain owned
    zero_overflow.with_words(*zero_parent,[](auto words){assert(words.empty());});
    assert(zero_overflow.pop(*zero_parent));
    auto zero=stack.push(0);assert(zero);stack.with_words(*zero,[](auto words){assert(words.empty());});assert(stack.pop(*zero));
    ComponentJobStorage bounded(8,8,2);auto z1=bounded.push(0),z2=bounded.push(0);assert(z1&&z2&&!bounded.push(0));
    bool threw=false;try{stack.with_words(*zero,[](auto){});}catch(const std::logic_error&){threw=true;}assert(threw);
    auto exceptionFrame=stack.push(1);assert(exceptionFrame);
    try{stack.with_words(*exceptionFrame,[](auto){throw 1;});}catch(int){}assert(stack.pop(*exceptionFrame));
    auto full=stack.push(64);assert(full);assert(!stack.push(1));assert(stack.pop(*full));
}
