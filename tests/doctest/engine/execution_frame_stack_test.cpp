#include "doctest/doctest.h"
#include "vj/activation_storage.hpp"
#include "vj/execution_frame_stack.hpp"
#include <cstdint>
#include <memory_resource>
#include <new>
#include <span>
#include <vector>

using namespace vj::engine::cpp;
class Memory final : public std::pmr::memory_resource {
public:
    bool fail_next=false;
    std::size_t live_blocks=0;
private:
    void* do_allocate(std::size_t size,std::size_t alignment) override {
        if(fail_next) {fail_next=false;throw std::bad_alloc();}
        auto* result=std::pmr::new_delete_resource()->allocate(size,alignment);
        ++live_blocks;
        return result;
    }
    void do_deallocate(void* pointer,std::size_t size,std::size_t alignment) override {
        CHECK((live_blocks>0));--live_blocks;
        std::pmr::new_delete_resource()->deallocate(pointer,size,alignment);
    }
    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {return this==&other;}
};
struct Frame {
    static inline std::size_t live=0;
    std::uint64_t id;
    ActivationStorage storage;
    std::span<std::uint64_t> slots;
    bool owns=true;
    explicit Frame(std::uint64_t identity) : id(identity),
        storage(std::pmr::new_delete_resource(),4,2),slots(storage.slots()) {
        slots[0]=id;++live;
    }
    Frame(Frame&& other) noexcept : id(other.id),storage(std::move(other.storage)),
        slots(storage.slots()),owns(other.owns) {other.owns=false;}
    Frame(const Frame&)=delete;
    ~Frame() {if(owns) {CHECK((live));--live;}}
};

static void stable_and_independent() {
    Memory upstream;
    {
        std::pmr::unsynchronized_pool_resource backing(&upstream);
        {
            ExecutionFrameStack<Frame> first(backing),second(backing);
            std::vector<Frame*> accepted;
            for(std::uint64_t index=0;index<512;++index) {
                first.push_back(Frame(index));accepted.push_back(&first.back());
                for(std::size_t old=0;old<accepted.size();++old) {
                    REQUIRE((&first[old]==accepted[old]));
                    REQUIRE((first[old].slots[0]==old));
                }
            }
            second.push_back(Frame(1000));auto* second_root=&second.back();
            while(first.size()>1)first.pop_back();
            REQUIRE((first.back().id==0 && first.back().slots[0]==0));
            REQUIRE((&second.back()==second_root && second.back().slots[0]==1000));
            first.push_back(Frame(2000));
            REQUIRE((&first[0]==accepted[0] && &second.back()==second_root));
            REQUIRE((Frame::live==3));
        }
        REQUIRE((Frame::live==0));
    }
    REQUIRE((upstream.live_blocks==0));
}

static void failed_publication_preserves_prefix() {
    Memory memory;
    {
        ExecutionFrameStack<Frame> frames(memory);
        frames.push_back(Frame(7));auto* root=&frames.back();
        bool rejected=false;
        for(std::uint64_t index=0;index<128 && !rejected;++index) {
            Frame child(100+index);const auto before=frames.size();
            memory.fail_next=true;
            try {frames.push_back(std::move(child));}
            catch(const std::bad_alloc&) {rejected=true;REQUIRE((frames.size()==before));}
            memory.fail_next=false;
            REQUIRE((&frames[0]==root && root->id==7 && root->slots[0]==7));
        }
        REQUIRE((rejected));
    }
    REQUIRE((Frame::live==0 && memory.live_blocks==0));
}
static void replacement_commits_without_allocation() {
    Memory memory;
    {
        ExecutionFrameStack<Frame> frames(memory);
        frames.push_back(Frame(7));
        frames.push_back(Frame(8));
        auto* ancestor = &frames[0];
        auto* current = &frames.back();
        Frame replacement(9);
        memory.fail_next = true;
        frames.replace_back(std::move(replacement));
        REQUIRE((memory.fail_next));
        memory.fail_next = false;
        REQUIRE((frames.size() == 2 && Frame::live == 2));
        REQUIRE((&frames[0] == ancestor && ancestor->slots[0] == 7));
        REQUIRE((&frames.back() == current && current->slots[0] == 9));
    }
    REQUIRE((Frame::live == 0 && memory.live_blocks == 0));
}
TEST_CASE("execution frame stack keeps stable independent frames") { stable_and_independent(); }
TEST_CASE("failed frame publication preserves the existing prefix") { failed_publication_preserves_prefix(); }
TEST_CASE("frame replacement commits without allocation") { replacement_commits_without_allocation(); }
