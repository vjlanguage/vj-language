#pragma once
#include "vj/component_service_task.hpp"
#include <algorithm>
#include <chrono>
#include <optional>

namespace vj::engine::cpp {
class ComponentTimerService final {
public:
    using Clock=std::chrono::steady_clock;
private:
    struct Entry {Clock::time_point deadline;std::uint64_t sequence;std::unique_ptr<ComponentServiceTask> lease;};
    struct Later {bool operator()(const Entry& a,const Entry& b) const noexcept{return a.deadline>b.deadline || (a.deadline==b.deadline && a.sequence>b.sequence);}};
    std::shared_ptr<const CheckedValueLayouts> shapes_;
    std::shared_ptr<ConstructionRoots> roots_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::shared_ptr<ComponentTaskStore> tasks_;
    std::shared_ptr<ComponentServiceTask::Counter> counter_=std::make_shared<ComponentServiceTask::Counter>();
    std::vector<Entry> heap_;
    unsigned task_word_,limit_;
    std::uint64_t sequence_=0,cancellation_epoch_=0;
    bool closed_=false;
    const std::thread::id thread_=std::this_thread::get_id();
    ComponentTimerService(std::shared_ptr<const CheckedValueLayouts> shapes,std::shared_ptr<ConstructionRoots> roots,
        std::shared_ptr<ComponentTaskStore> tasks,std::shared_ptr<const ComponentReferenceOwner> references,unsigned task,unsigned limit)
        :shapes_(std::move(shapes)),roots_(std::move(roots)),references_(std::move(references)),tasks_(std::move(tasks)),task_word_(task),limit_(limit){}
    bool owner(std::string& error) const {error.clear();if(thread_!=std::this_thread::get_id()){error="timer service requires its execution thread";return false;}return true;}
public:
    ComponentTimerService(const ComponentTimerService&)=delete;
    ~ComponentTimerService(){if(thread_!=std::this_thread::get_id())std::terminate();heap_.clear();}
    static std::unique_ptr<ComponentTimerService> create(std::shared_ptr<const CheckedValueLayouts> shapes,
        std::shared_ptr<const ComponentReferenceOwner> references,std::shared_ptr<ConstructionRoots> roots,
        std::shared_ptr<ComponentTaskStore> tasks,unsigned task,unsigned limit,std::string& error){
        error.clear();if(!shapes || !references || !roots || !tasks || !limit || !task || task>shapes->graph().nodes().size() ||
            !roots->belongs_to(*references) || !tasks->belongs_to(*shapes,*references)){
            error="timer binding requires its exact shape/reference/root/Task owners";return {};
        }
        const auto& node=shapes->graph().nodes()[task-1];
        if(node.kind!=IR_TYPE_TASK || node.children.size()!=1 || shapes->graph().nodes()[node.children[0]].kind!=IR_TYPE_VOID){
            error="timer binding requires Task<void>";return {};
        }
        return std::unique_ptr<ComponentTimerService>(new ComponentTimerService(shapes,std::move(roots),std::move(tasks),std::move(references),task,limit));
    }
    std::optional<bool> admission_available(std::string& error) const {
        if(!owner(error))return {};
        return !closed_ && heap_.size()<limit_;
    }
    bool publish(std::int64_t milliseconds,ValueConstruction& output,std::string& error){
        if(!owner(error))return false;
        if(closed_ || milliseconds<0 || heap_.size()>=limit_ || sequence_==UINT64_MAX || !output.belongs_to(*shapes_,*references_,task_word_,*roots_)){
            error="timer requires an open bounded owner, nonnegative delay and private Task output";return false;
        }
        const auto max_delay=std::chrono::duration_cast<std::chrono::milliseconds>(Clock::duration::max()).count();
        if(milliseconds>max_delay){error="timer delay exceeds monotonic clock range";return false;}
        const auto delta=std::chrono::duration_cast<Clock::duration>(std::chrono::milliseconds(milliseconds));const auto now=Clock::now();
        if(now>Clock::time_point::max()-delta){error="timer deadline exceeds monotonic clock range";return false;}
        if(heap_.size()==heap_.capacity())heap_.reserve(std::min<std::size_t>(limit_,std::max<std::size_t>(8,heap_.capacity()*2)));
        auto lease=ComponentServiceTask::create_bound(shapes_,references_,roots_,tasks_,task_word_,counter_,error);
        if(!lease)return false;
        const std::uint64_t words[]{lease->task().payload};if(!output.write({},words,error))return false;
        heap_.push_back({now+delta,++sequence_,std::move(lease)});std::push_heap(heap_.begin(),heap_.end(),Later{});return true;
    }
    bool drain(std::string& error){
        if(!owner(error))return false;
        if(cancellation_epoch_!=tasks_->cancellation_epoch()){
            bool valid=true;
            std::erase_if(heap_,[&](const auto& entry){
                if(!valid)return false;
                const auto requested=entry.lease->cancellation_requested(error);
                if(!requested){valid=false;return false;}return *requested;
            });
            std::make_heap(heap_.begin(),heap_.end(),Later{});
            if(!valid)return false;
            cancellation_epoch_=tasks_->cancellation_epoch();
        }
        const auto now=Clock::now();
        while(!heap_.empty() && heap_.front().deadline<=now){
            if(!heap_.front().lease->fulfill(error))return false;
            std::pop_heap(heap_.begin(),heap_.end(),Later{});heap_.pop_back();
        }return true;
    }
    std::optional<Clock::time_point> deadline() const noexcept {if(thread_!=std::this_thread::get_id())std::terminate();return heap_.empty()?std::nullopt:std::optional(heap_.front().deadline);}
    bool pending() const noexcept{return deadline().has_value();}
    bool close(std::string& error){if(!owner(error))return false;closed_=true;heap_.clear();return true;}
};
}
