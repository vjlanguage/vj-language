#pragma once
#include "vj/thread_identity.hpp"
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <thread>
#include <vector>
namespace vj::engine::cpp {
class ComponentJobFrames;
// Stable segmented word storage used by ComponentJobFrames. Semantic roots
// and execution cursors remain owned by that frame layer.
class ComponentJobStorage final {
    friend class ComponentJobFrames;
public:
    class Handle final {
        friend class ComponentJobStorage;
        std::uint64_t owner_,generation_;
        std::size_t slot_;
        Handle(std::uint64_t owner,std::uint64_t generation,std::size_t slot)
            :owner_(owner),generation_(generation),slot_(slot){}
    public:
        Handle(const Handle&)=default;
        Handle& operator=(const Handle&)=default;
    };
private:
    struct Segment { std::unique_ptr<std::uint64_t[]> data;std::size_t capacity;bool reusable=false; };
    struct Record { std::uint64_t generation;std::size_t segment,offset,words; };
    inline static std::atomic<std::uint64_t> identities_{1};
    static std::uint64_t identity(){
        auto value=identities_.load(std::memory_order_relaxed);
        for(;;){if(value==UINT64_MAX)throw std::overflow_error("job identity exhausted");
            if(identities_.compare_exchange_weak(value,value+1,std::memory_order_relaxed))return value;}
    }
    const std::thread::id thread_=current_thread_id();
    const std::uint64_t identity_=identity();
    const std::size_t limit_,segment_words_,frame_limit_;
    std::vector<Segment> segments_;
    std::vector<Record> records_;
    // Segment capacity changes only when a segment is published. Keep the
    // ownership total beside that mutation instead of rescanning the arena
    // at every native scheduler boundary.
    std::size_t retained_words_=0;
    std::uint64_t generation_=0;
    std::size_t borrow_depth_=0;
    void on_thread()const{if(thread_!=current_thread_id())throw std::logic_error("job storage requires owner thread");}
    void reserve_record(){
        if(records_.size()==records_.capacity()){
            const auto capacity=records_.capacity();
            const auto next=capacity?capacity+std::min(capacity,frame_limit_-capacity):std::min(std::size_t{8},frame_limit_);
            records_.reserve(next);
        }
    }
    class Borrow final {
        ComponentJobStorage& owner_;
    public:
        explicit Borrow(ComponentJobStorage& owner):owner_(owner){
            owner.on_thread();++owner_.borrow_depth_;
        }
        Borrow(const Borrow&)=delete;
        Borrow& operator=(const Borrow&)=delete;
        ~Borrow(){if(owner_.thread_!=current_thread_id() || !owner_.borrow_depth_)std::terminate();--owner_.borrow_depth_;}
    };
    std::span<std::uint64_t> words(const Record& record) noexcept{
        return {segments_[record.segment].data.get()+record.offset,record.words};
    }
    bool matches(const Handle& handle)const noexcept{
        return handle.owner_==identity_ && handle.slot_<records_.size() && records_[handle.slot_].generation==handle.generation_;
    }
public:
    ComponentJobStorage(std::size_t word_limit,std::size_t segment_words,std::size_t frame_limit=65536)
        :limit_(word_limit),segment_words_(segment_words),frame_limit_(frame_limit){
        if(!limit_ || !segment_words_ || !frame_limit_ || limit_>std::numeric_limits<std::size_t>::max()/sizeof(std::uint64_t))
            throw std::invalid_argument("job storage requires bounded nonzero dimensions");
    }
    ComponentJobStorage(const ComponentJobStorage&)=delete;
    ComponentJobStorage& operator=(const ComponentJobStorage&)=delete;
    ~ComponentJobStorage(){if(thread_!=current_thread_id() || borrow_depth_)std::terminate();}
    bool contains(const Handle& handle)const{on_thread();return matches(handle);}
    std::size_t depth()const{on_thread();return records_.size();}
    // Capacity is an ownership fact, not a performance hint.  A reusable
    // job may be empty while its segmented arena still retains the peak
    // request size it has ever seen.  Scheduler caches use these bounded
    // measurements to scavenge oversized arenas, following the same rule as
    // mature runtimes that discard oversized goroutine or backing stores.
    std::size_t retained_words()const{
        on_thread();
        return retained_words_;
    }
    std::size_t retained_record_capacity()const{on_thread();return records_.capacity();}
    // Reserve one stable segment for synchronous native nested calls. The
    // segment is allocated while no borrow is active; subsequent push/pop
    // operations can mutate metadata without moving any live value words.
    bool prepare_nested_segment(std::size_t required_words=0){
        on_thread();
        if (borrow_depth_) return false;
        // Frame records grow with the actual nesting depth. Reserving the
        // configured hard limit here multiplied a 65K-entry metadata vector
        // by every reusable job, even when the ordinary product path used one
        // or two frames. reserve_record() grows this vector only when a push
        // genuinely needs another record.
        const auto required=std::max(segment_words_,required_words);
        std::size_t next_segment=0;
        if(!records_.empty()){
            const auto& top=records_.back();
            const auto remaining=segments_[top.segment].capacity-(top.offset+top.words);
            if(remaining>=required)return true;
            next_segment=top.segment+1;
        }
        if(next_segment<segments_.size() && segments_[next_segment].capacity>=required) {
            segments_[next_segment].reusable=true;
            return true;
        }
        // Only the prefix through the active top can contain live frames.
        // Replace an undersized spare at the exact next depth; appending after
        // it makes the prepared segment unreachable by the next push.
        std::size_t retained_prefix=0;
        for(std::size_t i=0;i<next_segment;++i)retained_prefix+=segments_[i].capacity;
        if(retained_prefix>=limit_) return true;
        const auto capacity=std::min(required,limit_-retained_prefix);
        if(!capacity)return true;
        // Allocate and reserve before retiring the spare suffix so an
        // allocation failure leaves all live and retained storage unchanged.
        // The frame owner initializes semantic regions when it pushes a frame.
        auto data=std::make_unique_for_overwrite<std::uint64_t[]>(capacity);
        if(segments_.capacity()<next_segment+1)segments_.reserve(next_segment+1);
        segments_.resize(next_segment);
        segments_.push_back({std::move(data),capacity,true});
        retained_words_=retained_prefix+capacity;
        return true;
    }
    // Admission check for a synchronous native handoff while a caller's
    // words are borrowed. It never allocates or mutates storage; callers use
    // it to choose a scheduler handoff before attempting metadata growth.
    bool can_push_without_growth(std::size_t words) const {
        on_thread();
        if (words>limit_ || records_.size()==frame_limit_ ||
            records_.size()==records_.capacity() || segments_.empty()) return false;
        const auto& top=records_.back();
        auto segment=top.segment;
        auto offset=top.offset+top.words;
        if (words<=segments_[segment].capacity-offset) return true;
        ++segment; offset=0;
        return segment<segments_.size() && words<=segments_[segment].capacity;
    }
private:
    std::optional<Handle> push_with_freshness(std::size_t words){
        on_thread();if(words>limit_ || records_.size()==frame_limit_ || generation_==UINT64_MAX)return {};
        std::size_t segment=0,offset=0;
        if(!records_.empty()){const auto& top=records_.back();segment=top.segment;offset=top.offset+top.words;
            if(words>segments_[segment].capacity-offset){++segment;offset=0;}}
        if(segment>=segments_.size() || words>segments_[segment].capacity-offset){
            if (borrow_depth_) return {};
            std::size_t retained=0;for(std::size_t i=0;i<segment;++i)retained+=segments_[i].capacity;
            if(words>limit_-retained)return {};
            const auto capacity=std::max(std::size_t{1},std::max(words,std::min(segment_words_,limit_-retained)));
            if(capacity>limit_-retained)return {};
            // Stage allocation and metadata growth before publishing any record.
            // The frame owner initializes its semantic regions at publication;
            // do not zero an entire retained segment whose capacity may be
            // much larger than this frame.
            auto data=std::make_unique_for_overwrite<std::uint64_t[]>(capacity);
            reserve_record();if(segment==segments_.capacity())segments_.reserve(segment?segment+std::min(segment,limit_-segment):std::size_t{1});
            segments_.resize(segment);segments_.push_back({std::move(data),capacity});offset=0;
            retained_words_=retained+capacity;
        }else if (records_.size()==records_.capacity()) {
            if (borrow_depth_) return {};
            reserve_record();
        }
        const auto next=generation_+1;records_.push_back({next,segment,offset,words});generation_=next;
        return Handle(identity_,next,records_.size()-1);
    }
public:
    std::optional<Handle> push(std::size_t words){
        return push_with_freshness(words);
    }
    // Native code may hold a read borrow of the caller's words while it
    // discovers an allocating child call.  Allocate that child in a new
    // owned segment without moving any existing word buffer.  This is an
    // exceptional growth path, never the reusable segment prepared for every
    // job, and therefore does not recreate the old retained-arena reservation.
private:
    std::optional<Handle> push_overflow_with_freshness(std::size_t words){
        on_thread();
        if(words>limit_ || records_.size()==frame_limit_ || generation_==UINT64_MAX)return {};
        reserve_record();
        // Overflow frames are the allocation fallback while caller words are
        // borrowed. Keep one reusable segment at this nesting depth so
        // repeated calls with the same frame shape do not allocate on every
        // activation. Segments after the active top are spare and may be
        // replaced atomically after staging allocation; no live frame refers
        // to that suffix, and the caller's borrowed word buffer never moves.
        const auto segment=records_.empty()?std::size_t{0}:records_.back().segment+1;
        if(segment>segments_.size())return {};
        if(segment<segments_.size() && segments_[segment].capacity>=words){
            segments_[segment].reusable=true;
            const auto next=generation_+1;
            records_.push_back({next,segment,0,words});generation_=next;
            return Handle(identity_,next,records_.size()-1);
        }
        std::size_t retained_prefix=0;
        for(std::size_t index=0;index<segment && index<segments_.size();++index)
            retained_prefix+=segments_[index].capacity;
        if(retained_prefix>limit_ || words>limit_-retained_prefix)return {};
        const auto capacity=std::max(std::size_t{1},words);
        if(capacity>limit_-retained_prefix)return {};
        auto data=std::make_unique_for_overwrite<std::uint64_t[]>(capacity);
        if(segments_.capacity()<segment+1)segments_.reserve(segment+1);
        segments_.resize(segment);
        segments_.push_back({std::move(data),capacity,true});
        retained_words_=retained_prefix+capacity;
        const auto next=generation_+1;
        records_.push_back({next,segment,0,words});
        generation_=next;
        return Handle(identity_,next,records_.size()-1);
    }
public:
    std::optional<Handle> push_overflow(std::size_t words){
        return push_overflow_with_freshness(words);
    }
    bool pop(const Handle& handle){
        on_thread();if(borrow_depth_ || !matches(handle) || handle.slot_+1!=records_.size())return false;
        records_.pop_back();
        return true;
    }
    // The frame owner may retire the deepest record from inside an admitted
    // synchronous word borrow (a native call completes while its caller's
    // words are still borrowed).  The callback must not retain or revisit the
    // handle after this returns; the backing segment remains owned by the
    // storage and the borrow itself still controls its lifetime.
    bool pop_admitted(const Handle& handle){
        on_thread();if(!matches(handle) || handle.slot_+1!=records_.size())return false;
        const auto segment=records_.back().segment;
        const auto offset=records_.back().offset;
        const auto words=records_.back().words;
        records_.pop_back();
        // Backing segments remain owned by this bounded job arena and are
        // reused by the next activation at the same nesting depth. Scheduler
        // job retention limits decide whether the now-idle arena is cached or
        // destroyed; live borrowed spans always refer to unchanged segments.
        // Ordinary one-off segments keep their prior release behavior.
        if(!segments_[segment].reusable && segment+1==segments_.size() && offset==0 &&
            (records_.empty() || records_.back().segment!=segment) && words==segments_.back().capacity){
            retained_words_-=segments_.back().capacity;
            segments_.pop_back();
        }
        return true;
    }
    // The callback must not retain the span, suspend, collect or switch jobs.
    template<class F> void with_words(const Handle& handle,F&& use){
        on_thread();if(!matches(handle))throw std::logic_error("job word borrow requires a live handle");
        Borrow borrow(*this);use(words(records_[handle.slot_]));
    }
private:
    // Hot execution paths validate the handle once at their owning boundary
    // and keep the storage borrow active only for the synchronous callback.
    // Avoid repeating the same generation/owner lookup inside that callback;
    // the admitted caller must not retain the span or suspend.
    template<class F> void with_words_admitted(const Handle& handle,F&& use){
        on_thread();Borrow borrow(*this);use(words(records_[handle.slot_]));
    }
public:
    // One borrow authenticates both sides; equal handles deliberately alias.
    template<class F> void with_pair_words(const Handle& first,const Handle& second,F&& use){
        on_thread();if(!matches(first)||!matches(second))throw std::logic_error("job transfer requires two live handles");
        Borrow borrow(*this);use(words(records_[first.slot_]),words(records_[second.slot_]));
    }
private:
    // The owning frame boundary has already validated both handles and keeps
    // the storage borrow synchronous. Reuse that proof on authenticated calls
    // without repeating the generation/owner lookup; callers must not retain
    // either span, suspend, collect, or mutate the record stack.
    template<class F> void with_pair_words_admitted(const Handle& first,const Handle& second,F&& use){
        on_thread();Borrow borrow(*this);use(words(records_[first.slot_]),words(records_[second.slot_]));
    }
public:
    // Enumerate storage only. Typed owners select initialized values and roots.
    template<class F> bool visit_words(F&& visit){
        Borrow borrow(*this);
        for(std::size_t i=0;i<records_.size();++i){
            const auto& record=records_[i];
            if(!visit(Handle(identity_,record.generation,i),std::span<const std::uint64_t>(words(record))))return false;
        }
        return true;
    }
};
} // namespace vj::engine::cpp
