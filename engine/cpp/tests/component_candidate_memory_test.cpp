#include "vj/component_candidate_memory.hpp"
#include <cassert>
#include <cstdint>
#include <memory_resource>
#include <thread>
#include <unordered_map>
#include <vector>

using vj::engine::cpp::ComponentCandidateMemory;

class FailingResource final : public std::pmr::memory_resource {
    void* do_allocate(std::size_t, std::size_t) override { throw std::bad_alloc{}; }
    void do_deallocate(void*, std::size_t, std::size_t) override { assert(false); }
    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override { return this==&other; }
};

int main() {
    ComponentCandidateMemory memory(64);
    void* p=memory.allocate(32,64);
    assert(reinterpret_cast<std::uintptr_t>(p)%64==0 && memory.reserved_bytes()==32);
    bool limited=false;
    try { (void)memory.allocate(33); } catch (const ComponentCandidateMemory::LimitExceeded&) { limited=true; }
    assert(limited && memory.reserved_bytes()==32);
    memory.deallocate(p,32,64);
    assert(memory.reserved_bytes()==0 && memory.peak_reserved_bytes()==32);

    ComponentCandidateMemory index_memory(4096);
    {
        std::pmr::unordered_multimap<int,int> index{&index_memory};
        index.emplace(3,4);
        assert(index.find(3)!=index.end() && index_memory.reserved_bytes()>0);
    }
    assert(index_memory.reserved_bytes()==0);

    // Independent proof owners must compete for one aggregate budget.
    ComponentCandidateMemory shared(64);
    {
        std::pmr::polymorphic_allocator<std::uint64_t> first{&shared}, second{&shared};
        auto* first_block=first.allocate(4);
        auto* second_block=second.allocate(4);
        assert(shared.reserved_bytes()==64);
        bool aggregate_limited=false;
        try { (void)first.allocate(1); }
        catch (const ComponentCandidateMemory::LimitExceeded&) { aggregate_limited=true; }
        assert(aggregate_limited && shared.reserved_bytes()==64);
        first.deallocate(first_block,4);
        second.deallocate(second_block,4);
    }
    assert(shared.reserved_bytes()==0);

    FailingResource failing;
    ComponentCandidateMemory rollback(64,&failing);
    bool upstream_failed=false;
    try { (void)rollback.allocate(16); } catch (const ComponentCandidateMemory::LimitExceeded&) { assert(false); }
    catch (const std::bad_alloc&) { upstream_failed=true; }
    assert(upstream_failed && rollback.reserved_bytes()==0 && rollback.peak_reserved_bytes()==16);

    ComponentCandidateMemory concurrent(256);
    std::vector<std::thread> threads;
    for(unsigned i=0;i<8;++i)threads.emplace_back([&] {
        for(unsigned n=0;n<1000;++n) {
            void* value=concurrent.allocate(16);
            concurrent.deallocate(value,16);
        }
    });
    for(auto& thread:threads)thread.join();
    assert(concurrent.reserved_bytes()==0 && concurrent.peak_reserved_bytes()<=256);
}
