#pragma once
#include "vj/component_job_frames.hpp"
#include "vj/component_inline_host.hpp"
#include "vj/component_owned_value.hpp"
#include <chrono>
#include <cstdio>
#include <deque>
namespace vj::engine::cpp {
// Thread-owned execution slots. Reservation precedes preparation; commit contains
// no allocation or callback. Await notification and execution share slot ownership.
class ComponentJobScheduler final {
    friend class ComponentJobRuntime;
public:
    enum class QueueClass : std::uint8_t { HostJob, PromiseMicrotask, NextTick, CurrentStack };
    class Id final {
        friend class ComponentJobScheduler;
        std::uint32_t owner_=0;std::size_t slot_=0;std::uint64_t generation_=0;
        Id(std::uint32_t owner,std::size_t slot,std::uint64_t generation):owner_(owner),slot_(slot),generation_(generation){}
    public:
        Id()=default;
        bool operator==(const Id&) const = default;
        std::size_t slot() const noexcept{return slot_;}
    };
    struct Step {
        std::optional<ComponentJobFrames::Boundary> boundary;
        ComponentTaskStore::FailureKind failure=ComponentTaskStore::FailureKind::None;
        bool finished=false;
        std::shared_ptr<ComponentOwnedValue> uncaught_exception;
        bool uncaught_exception_handler_failure=false;
        bool external_effect_parked=false;
        std::uint64_t external_effect_ticket=0;
        bool synchronous_root_failure=false;
        bool fire_and_forget_callback=false;
    };
    using EffectHandler = std::function<bool(Id,const ComponentJobFrames::Boundary&,std::string&,bool&,bool&)>;
    // A scheduler-owned root is the public admission result for an external
    // producer (HTTP, timers, or another host).  The returned Task is rooted
    // by the job until finish/cancel; callers never receive an activation or
    // an execution-session callback token.
    struct RootSubmission {
        Id id;
        VjValue task{};
        std::shared_ptr<std::vector<std::uint64_t>> synchronous_result;
        ComponentTaskStore::Scope scope;
    };
    // Immutable admission for a repeatedly invoked product callable.
    struct CallablePlan {
        VjValue callable{};
        std::uint32_t signature=0;
        std::uint32_t function=UINT32_MAX;
        VjValue closure{};
        std::shared_ptr<const ComponentEnvironmentStore::PreparedClosure> prepared_closure;
        bool asynchronous=false;
    };
private:
    enum class Phase { Free, Reserved, Ready, Running, Waiting, ParkedEffect, Retired };
    // Request jobs and their native admission facts have one checked-program
    // owner. A future generation must never inherit another owner's pool.
    struct GenerationJobs final {
        static constexpr std::size_t reusable_job_limit=64;
        static constexpr std::size_t reusable_job_words_limit=16*1024;
        static constexpr std::size_t reusable_job_records_limit=256;
        static constexpr std::size_t reusable_pool_words_limit=512*1024;
        static constexpr std::size_t reusable_pool_records_limit=8*1024;
        std::shared_ptr<const CheckedComponentProgram> program;
        // Candidate jobs retain their generation-specific execution owners.
        // The original generation leaves these empty and continues to use
        // the ordinary owners supplied by its caller.
        std::shared_ptr<const CheckedOptimizedGeneration::ClosureMap> candidate_map;
        std::shared_ptr<const CheckedOptimizedGeneration::ModuleProof> candidate_module;
        std::shared_ptr<const ComponentExecutionTiers> candidate_tiers;
        std::shared_ptr<ComponentJobOperations> candidate_operations;
        std::shared_ptr<std::vector<std::uint8_t>> native_eligibility_cache;
        std::shared_ptr<ComponentJobFrames::NativeHandoffSites> native_operation_handoff_sites;
        std::vector<std::unique_ptr<ComponentJobFrames>> reusable_jobs;
        std::size_t reusable_words=0,reusable_records=0;
        GenerationJobs(std::shared_ptr<const CheckedComponentProgram> owner,std::size_t limit)
            :program(std::move(owner)),
             native_eligibility_cache(std::make_shared<std::vector<std::uint8_t>>(program->functions().size(),0)),
             native_operation_handoff_sites(std::make_shared<ComponentJobFrames::NativeHandoffSites>()) {
            reusable_jobs.reserve(std::min(limit,reusable_job_limit));
        }
    };
    struct Slot {
        std::uint64_t generation=1;Phase phase=Phase::Free;
        QueueClass queue_class=QueueClass::HostJob;
        bool fire_and_forget_callback=false;
        bool uncaught_exception_handler_root=false;
        bool external_completion_await=false;
        std::uint64_t external_effect_ticket=0;
        std::uint64_t highest_external_effect_ticket=0;
        std::uint32_t external_effect_function=UINT32_MAX;
        std::uint32_t external_effect_instruction=UINT32_MAX;
        std::unique_ptr<ComponentJobFrames::AsyncPreparation> preparation;
        std::unique_ptr<ComponentJobFrames> job;
        std::shared_ptr<GenerationJobs> job_generation;
        std::optional<ComponentJobFrames::Handle> root;
        std::shared_ptr<std::vector<std::uint64_t>> synchronous_result;
        std::uint32_t synchronous_shape=UINT32_MAX;
        std::shared_ptr<ComponentReadyQueue::Token> wait;
        std::size_t older=SIZE_MAX,newer=SIZE_MAX;
        bool queued=false;
        std::chrono::steady_clock::time_point ready_queued_at{};
        std::size_t ready_queue_depth_at_enqueue=0;
        std::uint64_t pending_ready_queue_wait_ns=0;
        std::uint64_t pending_ready_queue_wait_count=0;
        bool ready_queued_at_valid=false;
        std::chrono::steady_clock::time_point await_suspended_at{};
        bool await_suspended_at_valid=false;
        bool deferred_effect=false;
        std::optional<ComponentTaskStore::FailureKind> pending_cleanup_failure;
        std::string pending_cleanup_diagnostic;
        std::optional<std::size_t> pending_cleanup_owner;
        bool pending_cancellation=false;
        ComponentTaskStore::Scope scope;
        std::optional<ComponentCostProfile::RequestTierLedger::Identity> request_identity;
    };
    struct State {
        struct ReadyLane { std::size_t first=SIZE_MAX,last=SIZE_MAX,count=0; };
        enum class Checkpoint : std::uint8_t { HostJobs, NextTicks, Microtasks };
        ArenaIdentity identity;
        const std::thread::id thread=std::this_thread::get_id();
        std::shared_ptr<const CheckedComponentProgram> program;
        std::shared_ptr<const ComponentReferenceOwner> references;
        std::shared_ptr<ConstructionRoots> roots;
        std::shared_ptr<ComponentTaskStore> tasks;
        std::shared_ptr<ComponentModuleState> module;
        std::shared_ptr<ComponentEnvironmentStore> environments;
        ComponentInlineHost* inline_host=nullptr;
        ComponentCostProfile* cost_profile=nullptr;
        std::optional<ComponentCostProfile::RequestTierLedger::Identity> active_request;
        std::shared_ptr<ConstructionRoots> environment_roots;
        std::shared_ptr<GenerationJobs> job_generation;
        std::shared_ptr<GenerationJobs> original_generation;
        std::weak_ptr<GenerationJobs> candidate_generation;
        ComponentReadyQueue notifications;
        ComponentReadyQueue external_notifications;
        // Slot addresses are borrowed across child reservation and preparation.
        // A deque keeps those addresses stable while lazy growth appends a new
        // slot, unlike vector reallocation.
        std::deque<Slot> slots;std::vector<std::size_t> free;
        std::array<ReadyLane,4> ready_lanes{};Checkpoint checkpoint=Checkpoint::HostJobs;
        std::size_t count=0,slot_limit,word_limit,segment_words;
        bool busy=false,collecting=false,enumerating=false,stopped=false;
        State(std::shared_ptr<const CheckedComponentProgram> p,std::shared_ptr<const ComponentReferenceOwner> r,
            std::shared_ptr<ConstructionRoots> roots_owner,std::shared_ptr<ComponentTaskStore> tasks_owner,
            std::size_t limit,std::size_t words,std::size_t segment,
             std::shared_ptr<ComponentEnvironmentStore> environment_owner,
            std::shared_ptr<ConstructionRoots> environment_root_owner,
            std::shared_ptr<ComponentModuleState> module_owner,
            ComponentInlineHost* inline_host_owner,ComponentCostProfile* cost_profile_owner)
            :program(std::move(p)),references(std::move(r)),roots(std::move(roots_owner)),tasks(std::move(tasks_owner)),
             module(std::move(module_owner)),
             environments(std::move(environment_owner)),inline_host(inline_host_owner),cost_profile(cost_profile_owner),environment_roots(std::move(environment_root_owner)),
             job_generation(std::make_shared<GenerationJobs>(program,limit)),
             original_generation(job_generation),
             slot_limit(limit),word_limit(words),segment_words(segment) {
        }
        bool enter(std::string& error,bool allow_busy=false)const{
            if(thread!=std::this_thread::get_id() || (!allow_busy && busy) || collecting || enumerating || stopped){error="job scheduler requires its idle execution thread";return false;}return true;
        }
        static constexpr std::size_t lane_index(QueueClass queue) noexcept {
            return static_cast<std::size_t>(queue);
        }
        void enqueue(std::size_t index)noexcept{
            auto& slot=slots[index];
            if(slot.phase!=Phase::Ready || slot.queued || count>=slots.size())std::terminate();
            auto& lane=ready_lanes[lane_index(slot.queue_class)];
            if(slot.await_suspended_at_valid){
                if(cost_profile && cost_profile->enabled() && slot.request_identity){
                    const auto elapsed=std::chrono::steady_clock::now()-slot.await_suspended_at;
                    const auto wait_ns=std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
                    cost_profile->request_tier_ledger().record_scheduler_await_suspension(
                        *slot.request_identity,wait_ns>0?static_cast<std::uint64_t>(wait_ns):0);
                }
                slot.await_suspended_at_valid=false;
            }
            if(cost_profile && cost_profile->enabled()){
                slot.ready_queued_at=std::chrono::steady_clock::now();
                slot.ready_queue_depth_at_enqueue=count+1;
                slot.ready_queued_at_valid=true;
            }
            slot.older=lane.last;slot.newer=SIZE_MAX;
            if(lane.last==SIZE_MAX)lane.first=index;else slots[lane.last].newer=index;
            lane.last=index;slot.queued=true;++lane.count;++count;
        }
        void unlink(std::size_t index,bool dequeued)noexcept{
            auto& slot=slots[index];if(!slot.queued || slot.phase!=Phase::Ready || !count)std::terminate();
            auto& lane=ready_lanes[lane_index(slot.queue_class)];
            if(slot.ready_queued_at_valid){
                const auto unlinked_at=std::chrono::steady_clock::now();
                const auto elapsed=unlinked_at-slot.ready_queued_at;
                const auto wait_ns=std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
                if(cost_profile && cost_profile->enabled() && slot.request_identity){
                    const auto enqueued_at_ns=std::chrono::duration_cast<std::chrono::nanoseconds>(
                        slot.ready_queued_at.time_since_epoch()).count();
                    const auto unlinked_at_ns=std::chrono::duration_cast<std::chrono::nanoseconds>(
                        unlinked_at.time_since_epoch()).count();
                    cost_profile->request_tier_ledger().record_scheduler_ready_queue_interval(
                        *slot.request_identity,index,slot.generation,
                        enqueued_at_ns>0?static_cast<std::uint64_t>(enqueued_at_ns):0,
                        unlinked_at_ns>0?static_cast<std::uint64_t>(unlinked_at_ns):0,
                        slot.ready_queue_depth_at_enqueue,count,dequeued);
                }
                if(wait_ns>0)slot.pending_ready_queue_wait_ns+=static_cast<std::uint64_t>(wait_ns);
                ++slot.pending_ready_queue_wait_count;
                slot.ready_queued_at_valid=false;
                slot.ready_queue_depth_at_enqueue=0;
            }
            if(slot.older==SIZE_MAX)lane.first=slot.newer;else slots[slot.older].newer=slot.newer;
            if(slot.newer==SIZE_MAX)lane.last=slot.older;else slots[slot.newer].older=slot.older;
            slot.older=slot.newer=SIZE_MAX;slot.queued=false;--lane.count;--count;
        }
        std::size_t next_ready() noexcept {
            const auto& current_stack=ready_lanes[lane_index(QueueClass::CurrentStack)];
            const auto& ticks=ready_lanes[lane_index(QueueClass::NextTick)];
            const auto& microtasks=ready_lanes[lane_index(QueueClass::PromiseMicrotask)];
            const auto& hosts=ready_lanes[lane_index(QueueClass::HostJob)];
            if(current_stack.count)return current_stack.first;
            for(;;){
                switch(checkpoint){
                    case Checkpoint::HostJobs:
                        if(ticks.count){checkpoint=Checkpoint::NextTicks;return ticks.first;}
                        if(microtasks.count){checkpoint=Checkpoint::Microtasks;return microtasks.first;}
                        return hosts.first;
                    case Checkpoint::NextTicks:
                        if(ticks.count)return ticks.first;
                        if(microtasks.count){checkpoint=Checkpoint::Microtasks;return microtasks.first;}
                        checkpoint=Checkpoint::HostJobs;
                        break;
                    case Checkpoint::Microtasks:
                        if(microtasks.count)return microtasks.first;
                        if(ticks.count){checkpoint=Checkpoint::NextTicks;return ticks.first;}
                        checkpoint=Checkpoint::HostJobs;
                        break;
                }
            }
        }
        std::size_t first_ready_in_scope(QueueClass queue,const ComponentTaskStore::Scope& scope) const noexcept {
            for(auto index=ready_lanes[lane_index(queue)].first;index!=SIZE_MAX;index=slots[index].newer)
                if(slots[index].scope==scope)return index;
            return SIZE_MAX;
        }
        std::size_t next_ready_in_scope(const ComponentTaskStore::Scope& scope) noexcept {
            const auto initial_checkpoint=checkpoint;
            const auto current_stack=first_ready_in_scope(QueueClass::CurrentStack,scope);
            if(current_stack!=SIZE_MAX)return current_stack;
            const auto ticks=[&]{return first_ready_in_scope(QueueClass::NextTick,scope);};
            const auto microtasks=[&]{return first_ready_in_scope(QueueClass::PromiseMicrotask,scope);};
            const auto hosts=[&]{return first_ready_in_scope(QueueClass::HostJob,scope);};
            for(;;){
                switch(checkpoint){
                    case Checkpoint::HostJobs:
                        if(const auto ready=ticks();ready!=SIZE_MAX){checkpoint=Checkpoint::NextTicks;return ready;}
                        if(const auto ready=microtasks();ready!=SIZE_MAX){checkpoint=Checkpoint::Microtasks;return ready;}
                        if(const auto ready=hosts();ready!=SIZE_MAX)return ready;
                        checkpoint=initial_checkpoint;
                        return SIZE_MAX;
                    case Checkpoint::NextTicks:
                        if(const auto ready=ticks();ready!=SIZE_MAX)return ready;
                        if(const auto ready=microtasks();ready!=SIZE_MAX){checkpoint=Checkpoint::Microtasks;return ready;}
                        checkpoint=Checkpoint::HostJobs;
                        break;
                    case Checkpoint::Microtasks:
                        if(const auto ready=microtasks();ready!=SIZE_MAX)return ready;
                        if(const auto ready=ticks();ready!=SIZE_MAX){checkpoint=Checkpoint::NextTicks;return ready;}
                        checkpoint=Checkpoint::HostJobs;
                        break;
                }
            }
        }
        bool has_request_jobs(const ComponentCostProfile::RequestTierLedger::Identity& request) const noexcept {
            return std::any_of(slots.begin(), slots.end(), [&](const auto& slot) {
                return slot.request_identity == request;
            });
        }
        void release(std::size_t index)noexcept{
            auto& slot=slots[index];if(slot.queued)unlink(index,false);
            const auto request=slot.request_identity;
            slot.wait.reset();slot.preparation.reset();slot.deferred_effect=false;
            slot.ready_queued_at_valid=false;slot.ready_queue_depth_at_enqueue=0;slot.await_suspended_at_valid=false;
            slot.pending_ready_queue_wait_ns=0;slot.pending_ready_queue_wait_count=0;
            slot.pending_cleanup_failure.reset();slot.pending_cleanup_diagnostic.clear();slot.pending_cleanup_owner.reset();slot.pending_cancellation=false;
            if(slot.job && slot.job_generation && slot.job->reusable() &&
                slot.job->program_owner_.get()==slot.job_generation->program.get() &&
                slot.job->native_direct_eligibility_cache_.get()==slot.job_generation->native_eligibility_cache.get() &&
                slot.job->native_operation_handoff_sites_.get()==slot.job_generation->native_operation_handoff_sites.get()){
                auto& generation=*slot.job_generation;
                const auto words=slot.job->retained_words();
                const auto records=slot.job->retained_record_capacity();
                if(words<=GenerationJobs::reusable_job_words_limit &&
                    records<=GenerationJobs::reusable_job_records_limit &&
                    words<=GenerationJobs::reusable_pool_words_limit-generation.reusable_words &&
                    records<=GenerationJobs::reusable_pool_records_limit-generation.reusable_records &&
                    generation.reusable_jobs.size()<generation.reusable_jobs.capacity()){
                    generation.reusable_words+=words;
                    generation.reusable_records+=records;
                    generation.reusable_jobs.push_back(std::move(slot.job));
                }
            }
            slot.job.reset();
            slot.job_generation.reset();
            slot.root.reset();slot.scope.reset();slot.request_identity.reset();
            slot.queue_class=QueueClass::HostJob;
            slot.fire_and_forget_callback=false;slot.uncaught_exception_handler_root=false;
            slot.external_completion_await=false;
            slot.external_effect_ticket=0;
            slot.highest_external_effect_ticket=0;
            slot.external_effect_function=UINT32_MAX;
            slot.external_effect_instruction=UINT32_MAX;
            if(request && cost_profile){
                auto& ledger=cost_profile->request_tier_ledger();
                if(ledger.retirement_pending(*request) && !has_request_jobs(*request))
                    ledger.retire(*request);
            }
            slot.synchronous_result.reset();slot.synchronous_shape=UINT32_MAX;
            if(slot.generation==UINT64_MAX){slot.phase=Phase::Retired;return;}
            ++slot.generation;slot.phase=Phase::Free;free.push_back(index);
        }
        ~State(){if(thread!=std::this_thread::get_id() || busy || collecting || enumerating)std::terminate();}
    };
    std::shared_ptr<State> state_;
    bool coalesce_ready_await_=false;
    bool coalesce_async_children_=false;
    struct Busy {bool& flag;explicit Busy(bool& value):flag(value){flag=true;}~Busy(){flag=false;}};
    std::shared_ptr<GenerationJobs> current_generation(){
        auto generation=state_->job_generation;
        if(generation->candidate_map && !generation->candidate_map->unchanged()){
            generation=state_->original_generation;
            state_->job_generation=generation;
        }
        return generation;
    }
    [[nodiscard]] bool candidate_slot_available() const noexcept {
        return state_->job_generation==state_->original_generation && state_->candidate_generation.expired();
    }
    // The runtime authenticates host and module ownership before entering
    // here. Allocate the entire generation before the short plan lease, then
    // commit only if its original plans and candidate map are still exact.
    bool publish_candidate(const std::shared_ptr<const CheckedOptimizedGeneration::DerivedCandidate>& derivation,
        std::shared_ptr<const CheckedOptimizedGeneration::ClosureMap> map,
        std::shared_ptr<const CheckedOptimizedGeneration::ModuleProof> module,
        std::shared_ptr<const ComponentExecutionTiers> tiers,
        std::shared_ptr<ComponentJobOperations> operations,std::string& error){
        error.clear();if(!state_->enter(error))return false;Busy guard(state_->busy);
        if(!derivation || !map || map->original()!=state_->program.get() ||
           map->candidate()!=derivation->program().get() || !tiers || !operations ||
           tiers->program().get()!=map->candidate() || !operations->matches(*map->candidate(),*state_->references) ||
           (state_->module && !module) || state_->job_generation!=state_->original_generation ||
           !state_->candidate_generation.expired()){
            error="candidate publication requires one authenticated generation and idle original owner";return false;
        }
        auto generation=std::make_shared<GenerationJobs>(derivation->program(),state_->slot_limit);
        generation->candidate_map=std::move(map);generation->candidate_module=std::move(module);
        generation->candidate_tiers=std::move(tiers);generation->candidate_operations=std::move(operations);
        auto lease=CheckedOptimizedGeneration::acquire_plan_publication_lease(generation->candidate_map,error);
        if(!lease || !derivation->matches(*generation->candidate_map)){
            if(error.empty())error="candidate publication lost its original derivation";return false;
        }
        state_->candidate_generation=generation;
        state_->job_generation=std::move(generation);
        return true;
    }
    bool valid(Id id,Phase phase,std::string& error)const{
        if(id.owner_!=state_->identity.id() || id.slot_>=state_->slots.size() ||
            state_->slots[id.slot_].generation!=id.generation_ || state_->slots[id.slot_].phase!=phase){error="scheduler job identity is stale, foreign or in the wrong state";return false;}return true;
    }
    bool failed(const Slot& slot)const noexcept{
        // Completion callbacks may reject and release the producer before
        // returning to the scheduler turn. A released slot has no frame to
        // inspect; treat it as not locally failed and let the caller preserve
        // the callback's diagnostic instead of dereferencing retired state.
        return slot.job && std::any_of(slot.job->frames_.begin(),slot.job->frames_.end(),[](const auto& frame){return frame.phase==ComponentJobFrames::Phase::Failed;});
    }
    ComponentJobFrames::Handle active(const Slot& slot)const noexcept{
        if(slot.job->frames_.empty())std::terminate();
        return ComponentJobFrames::Handle(slot.job->frames_.back().memory,slot.job->frames_.back().storage,slot.job->frames_.size()-1);
    }
    std::optional<ComponentTaskStore::FailureKind> settle_failure(std::size_t index,ComponentTaskStore::FailureKind kind,std::string& error){
        auto& slot=state_->slots[index];
        // The OOM boundary must itself be allocation-free.  In particular,
        // the test allocator deliberately rejects every allocation while the
        // scheduler is converting bad_alloc into a typed failure.  Building a
        // fallback diagnostic here would throw a second bad_alloc and bypass
        // the scheduler's failure contract.
        if (kind!=ComponentTaskStore::FailureKind::OutOfMemory && error.empty()) {
            error = "scheduler execution failure without diagnostic";
            if (slot.job) {
                error += "; frames=" + std::to_string(slot.job->frames_.size());
                if (!slot.job->frames_.empty()) {
                    const auto& frame = slot.job->frames_.back();
                    error += "; phase=" + std::to_string(static_cast<unsigned>(frame.phase));
                    if (frame.execution && frame.execution->cleanup_cursor)
                        error += "; cleanup_cursor=active";
                }
            }
        }
        std::string settlement_error;
        if(slot.job && slot.root && std::any_of(slot.job->frames_.begin(),slot.job->frames_.end(),[](const auto& frame){
                return frame.execution && !frame.execution->cleanup.empty();
            })){
            slot.pending_cleanup_failure=kind;
            slot.pending_cleanup_diagnostic=error;
            for(std::size_t frame=slot.job->frames_.size();frame;--frame){
                if(slot.job->frames_[frame-1].execution && !slot.job->frames_[frame-1].execution->cleanup.empty()){
                    slot.pending_cleanup_owner=frame-1;
                    break;
                }
            }
            if(slot.phase==Phase::Running){
                slot.phase=Phase::Ready;
                state_->enqueue(index);
            }
            return ComponentTaskStore::FailureKind::None;
        }
        if(slot.synchronous_result){
            for(auto& frame:slot.job->frames_)frame.phase=ComponentJobFrames::Phase::Failed;
        }else{
            const bool settled=kind==ComponentTaskStore::FailureKind::OutOfMemory
                ? slot.job->reject_failed_producer_out_of_memory(*slot.root,settlement_error)
                : slot.job->reject_failed_producer(*slot.root,std::string(error),settlement_error);
            if(!settled)return {};
        }
        // Producer rejection marks the frame Failed but does not pop it.  Do
        // not release a frame that still owns cleanup or nested call state.
        // A plain failed root has no continuation left, however, so retire it
        // in this same scheduler turn and return its capacity immediately.
        if(slot.job && slot.root){
            std::string retirement_error;
            bool plain_failed_frames=true;
            for(const auto& frame:slot.job->frames_){
                if(frame.execution && !frame.execution->cleanup.empty()){plain_failed_frames=false;break;}
            }
            while(plain_failed_frames && slot.job->frames_.size()>1){
                auto& child=slot.job->frames_.back();
                if(child.producer && !child.producer->settled){
                    if(!child.producer->resolver->cancel(retirement_error)){plain_failed_frames=false;break;}
                    child.producer->settled=true;
                }
                slot.job->retire(active(slot));
            }
            if(plain_failed_frames && slot.job->pop(*slot.root,retirement_error) && slot.job->reusable()){
                state_->release(index);return kind;
            }
        }
        if(!slot.job || slot.job->reusable())state_->release(index);
        else if(error.empty())error="failed producer frame remains owned for retirement";
        return kind;
    }
    std::optional<ComponentTaskStore::FailureKind> settle_exception(std::size_t index,const char* diagnostic,std::string& error){
        try{error=diagnostic;}catch(const std::bad_alloc&){return settle_failure(index,ComponentTaskStore::FailureKind::OutOfMemory,error);}
        return settle_failure(index,ComponentTaskStore::FailureKind::Execution,error);
    }
    bool run_inline_child(Id child,std::uint64_t& remaining,std::uint64_t& consumed,std::string& error,
        bool* completed=nullptr,const std::atomic<bool>* yield_requested=nullptr){
        if(completed)*completed=false;
        // commit_slot publishes a child as Ready so the ordinary pump can
        // schedule it. Inline execution consumes that publication in the
        // same turn, therefore it must perform the exact Ready -> Running
        // transition before calling the running-only advancement boundary.
        if(!valid(child,Phase::Ready,error))return false;
        // A scheduler turn with no quantum left cannot enter a running frame.
        // Keep the child queued and let the next turn own the Ready -> Running
        // transition. This preserves the positive-quantum invariant and
        // avoids converting a resumable task into an unqueued stranded frame.
        if(remaining==0)return true;
        state_->unlink(child.slot_,true);
        state_->slots[child.slot_].phase=Phase::Running;
        // A child being coalesced into its caller cannot own a host-effect
        // suspension. Leave its pending effect queued for the ordinary pump,
        // which can return the ticket to the host before the caller resumes.
        EffectHandler defer_effect=[](Id,const ComponentJobFrames::Boundary&,
            std::string&,bool&,bool& retry){
            retry=true;
            return false;
        };
        auto step=advance_impl(child,remaining,error,&defer_effect,true,yield_requested);
        if(!step)return false;
        if(step->failure!=ComponentTaskStore::FailureKind::None)return true;
        if(completed)*completed=step->finished;
        if(!step->boundary)return true;
        const auto boundary=*step->boundary;
        if(boundary.steps>remaining)std::terminate();
        remaining-=boundary.steps;consumed+=boundary.steps;
        // An inline child cannot service its yielded Effect while its parent
        // owns this turn. Preserve the pending instruction and let the ordinary
        // queue deliver it to the quiescent pump (including collection requests).
        if(boundary.action==ComponentJobFrames::Action::Effect){
            auto& slot=state_->slots[child.slot_];
            if(slot.phase!=Phase::Running)std::terminate();
            slot.deferred_effect=true;
            slot.phase=Phase::Ready;state_->enqueue(child.slot_);
        }
        return true;
    }
    std::optional<Id> reserve_slot(std::string& error,ComponentTaskStore::Scope scope={}){
        if(state_->free.empty() && state_->slots.size()>=state_->slot_limit){error="scheduler execution capacity exhausted";return {};}
        if(!scope)scope=state_->tasks->execution_scope(error);if(!scope)return {};
        std::size_t index;
        if(state_->free.empty()){
            if(state_->slots.size()>=state_->slot_limit){error="scheduler execution capacity exhausted";return {};}
            index=state_->slots.size();
            // Retirement and cancellation are noexcept ownership boundaries:
            // once a slot exists, returning its index must not allocate. Grow
            // the recycle index before publishing the new slot so a later
            // release is allocation-free even under a forced OOM probe.
            if(state_->free.capacity()<=index)
                state_->free.reserve(index+1);
            state_->slots.emplace_back();
        }else{
            index=state_->free.back();state_->free.pop_back();
        }
        auto& slot=state_->slots[index];slot.scope=std::move(scope);slot.request_identity=state_->active_request;slot.phase=Phase::Reserved;
        return Id(state_->identity.id(),index,slot.generation);
    }
    std::unique_ptr<ComponentJobFrames> acquire_job(GenerationJobs& generation){
        if(!generation.reusable_jobs.empty()){
            auto job=std::move(generation.reusable_jobs.back());
            generation.reusable_jobs.pop_back();
            generation.reusable_words-=job->retained_words();
            generation.reusable_records-=job->retained_record_capacity();
            return job;
        }
        return std::make_unique<ComponentJobFrames>(generation.program->shapes(),state_->references,
            state_->word_limit,state_->segment_words,65536,state_->cost_profile,generation.native_eligibility_cache,generation.native_operation_handoff_sites);
    }
    std::optional<RootSubmission> submit_root_impl(
        std::uint32_t function,
        std::span<const std::span<const std::uint64_t>> arguments,
        std::shared_ptr<const ComponentExecutionTiers> tiers,
        std::shared_ptr<ComponentJobOperations> operations,
        VjValue closure,
        bool asynchronous,
        std::string& error,
        std::shared_ptr<const ComponentEnvironmentStore::PreparedClosure> prepared_closure = {},
        std::shared_ptr<GenerationJobs> admitted_generation = {},
        QueueClass queue_class=QueueClass::HostJob,
        bool detached_scope=false,
        bool completion_task=false,
        bool uncaught_exception_handler_root=false,
        bool fire_and_forget_callback=false){
        // Pin one checked generation for the entire admission transaction.
        auto generation=admitted_generation ? std::move(admitted_generation) : state_->job_generation;
        std::optional<ComponentJobFrames::CandidateRootAdmission> candidate_admission;
        if(generation->candidate_map){
            auto lease=[&]{
                try{return CheckedOptimizedGeneration::acquire_plan_publication_lease(
                    generation->candidate_map,error,true);}
                catch(...){return std::optional<CheckedOptimizedGeneration::PlanPublicationLease>{};}
            }();
            if(!lease){
                // No frame or Task has been published. New roots fall back;
                // existing slots keep their own generation and pinned plans.
                generation=state_->original_generation;
                state_->job_generation=generation;
                error.clear();
            }else{
                candidate_admission.emplace(generation->candidate_map);
            }
        }
        const auto& program=generation->program;
        if(generation->candidate_map &&
           (!generation->candidate_tiers || !generation->candidate_operations ||
            (state_->module && !generation->candidate_module))){
            error="candidate root requires its complete generation owners";return {};
        }
        if(function>=program->functions().size()){
            error="root submission function is outside its admitted program";return {};
        }
        if (!generation->candidate_map && !program->ensure_function_plan(function,error)) return {};
        const auto root_plan=generation->candidate_map
            ? generation->candidate_map->function_plan(*program,function)
            : program->function_plan(function,error);
        if(!root_plan || !root_plan->frame)return {};
        const auto& layout=*root_plan;
        if(!layout.target || layout.target->asynchronous()!=asynchronous){
            error=asynchronous?"root submission requires an admitted asynchronous function":"synchronous root requires an admitted synchronous function";
            error += " (function=" + std::to_string(function) + ", admitted=" +
                std::to_string(layout.target ? (layout.target->asynchronous() ? 1 : 0) : -1) + ")";
            return {};
        }
        std::size_t logical_parameters=0;
        for(const auto& parameter:layout.target->parameters())
            logical_parameters=std::max(logical_parameters,std::size_t(parameter.argument)+1);
        if(arguments.size()!=logical_parameters){
            error="root submission argument count differs from its admitted signature";return {};
        }
        ComponentTaskStore::Scope callback_scope;
        if(detached_scope){
            callback_scope=state_->tasks->detached_execution_scope(error);
            if(!callback_scope)return {};
        }
        const auto id=reserve_slot(error,std::move(callback_scope));if(!id)return {};
        auto& slot=state_->slots[id->slot_];
        ComponentTaskStore::ScopeLease scope(*state_->tasks,slot.scope);
        bool retained=false;
        try{
            auto job=acquire_job(*generation);
            auto root=job->push(root_plan->frame,error);if(!root)throw std::runtime_error(error);
            for(const auto& parameter:layout.target->parameters())
                if(!job->publish(*root,parameter.destination,arguments[parameter.argument],error)){
                    error="root argument publication (function="+std::to_string(function)+
                        ", parameter="+std::to_string(parameter.argument)+
                        ", destination="+std::to_string(parameter.destination)+
                        ", words="+std::to_string(arguments[parameter.argument].size())+
                        "): "+error;
                    throw std::runtime_error(error);
                }
            if(generation->candidate_map){
                tiers=generation->candidate_tiers;
                operations=generation->candidate_operations;
            }
            if(!job->bind_execution_impl(*root,program,function,error,std::move(tiers),closure.payload!=0,generation->candidate_map,root_plan))
                throw std::runtime_error(error);
            if(state_->module && !job->bind_module_state(state_->module,error,generation->candidate_module))throw std::runtime_error(error);
            if(!job->bind_tasks(state_->tasks,error))throw std::runtime_error(error);
            if(!job->bind_roots(state_->roots,error))throw std::runtime_error(error);
            // Every job may create a closure during ordinary execution. The
            // environment owner is therefore a job-domain dependency, not a
            // special property of roots submitted with an existing closure.
            if(!state_->environments || !state_->environment_roots ||
                !job->bind_environments_impl(state_->environments,state_->environment_roots,error,
                    generation->candidate_map,nullptr,candidate_admission ? &*candidate_admission : nullptr))
                throw std::runtime_error(error);
            if(state_->inline_host && !job->bind_inline_host(state_->inline_host,error))
                throw std::runtime_error(error);
            if(operations && !job->bind_operations(std::move(operations),error))throw std::runtime_error(error);
            if(closure.payload){
                {ComponentJobFrames::Busy guard(job->busy_);
                    const bool installed = prepared_closure
                        ? job->install_prepared_captures_impl(*root,*program,function,*prepared_closure,error)
                        : job->install_captures_impl(*root,*program,function,closure,error);
                    if(!installed)
                        throw std::runtime_error(error);
                }
            }
            VjValue task{};std::shared_ptr<std::vector<std::uint64_t>> synchronous_result;
            if(asynchronous || completion_task){
                const auto& graph=program->shapes()->graph();
                std::optional<std::uint32_t> task_shape;
                if(asynchronous){
                    task_shape=graph.identity(layout.target->result_shape());
                }else{
                    const auto completion=graph.identity(layout.target->result_shape());
                    if(completion){
                        for(std::uint32_t node=0;node<graph.nodes().size();++node){
                            const auto& candidate=graph.nodes()[node];
                            if(candidate.kind!=IR_TYPE_TASK || candidate.children.size()!=1 ||
                                graph.identity(candidate.children[0])!=completion)continue;
                            const auto identity=graph.identity(node);
                            if(!identity)continue;
                            if(task_shape && *task_shape!=*identity){
                                error="synchronous completion Task shape is ambiguous";throw std::runtime_error(error);
                            }
                            task_shape=identity;
                        }
                    }
                }
                if(!task_shape){error="root submission target has no canonical completion Task shape";throw std::runtime_error(error);}
                auto publication=state_->tasks->pending(*task_shape,error);
                if(!publication)throw std::runtime_error(error);
                struct PublicationGuard{ComponentTaskStore::Publication* publication;~PublicationGuard(){if(publication && publication->resolver){std::string detail;if(!publication->resolver->cancel(detail))std::terminate();}}} publication_guard{&*publication};
                task=publication->task;
                if(!job->bind_producer(*root,std::move(*publication),state_->roots,error,
                    completion_task,completion_task?*task_shape-1:UINT32_MAX))throw std::runtime_error(error);
                publication_guard.publication=nullptr;
            }else{
                const auto result_shape=program->shapes()->graph().identity(layout.target->result_shape());
                if(!result_shape){error="synchronous root has no canonical result shape";throw std::runtime_error(error);}
                synchronous_result=std::make_shared<std::vector<std::uint64_t>>();
                slot.synchronous_result=synchronous_result;slot.synchronous_shape=*result_shape;
            }
            slot.root=*root;slot.job_generation=generation;slot.job=std::move(job);
            slot.queue_class=queue_class;
            slot.fire_and_forget_callback=fire_and_forget_callback ||
                (queue_class==QueueClass::NextTick && !completion_task);
            slot.uncaught_exception_handler_root=uncaught_exception_handler_root;
            slot.phase=Phase::Ready;state_->enqueue(id->slot_);
            retained=true;
            return RootSubmission{*id,task,std::move(synchronous_result),slot.scope};
        }catch(const std::exception& exception){
            if(error.empty())error=exception.what();
            if(!retained)state_->release(id->slot_);
            return {};
        }catch(...){
            if(error.empty())error="root submission failed";
            if(!retained)state_->release(id->slot_);
            return {};
        }
    }
    bool prepare_slot(Id id,ComponentJobFrames& parent,const ComponentJobFrames::Handle& caller,std::string& error,
        const ComponentJobFrames::Invocation* resolved=nullptr,std::shared_ptr<GenerationJobs> parent_generation={}){
        if(!valid(id,Phase::Reserved,error) || state_->slots[id.slot_].preparation || !parent.enter(error) ||
            parent.program_owner_.get()!=(parent_generation ? parent_generation->program.get() : state_->program.get()) || parent.references_.get()!=state_->references.get() ||
            parent.task_owner_.get()!=state_->tasks.get()){
            error="scheduler preparation requires its unused reservation and exact parent domains";return false;
        }
        auto preparation=parent.prepare_async_child_impl(caller,state_->roots,state_->word_limit,state_->segment_words,error,resolved);
        if(!preparation)return false;
        // Pin the scheduler-managed parent's pool at preparation, rather than
        // consulting the current pool at commit. An independently constructed
        // parent has no scheduler-owned pool and its child is not recycled.
        auto& reserved=state_->slots[id.slot_];
        reserved.job_generation=std::move(parent_generation);
        reserved.preparation=std::move(preparation);return true;
    }
    std::optional<Id> commit_slot(Id id,ComponentJobFrames& parent,std::string& error){
        if(!valid(id,Phase::Reserved,error))return {};
        auto& slot=state_->slots[id.slot_];auto* prepared=slot.preparation.get();
        if(!prepared || !parent.enter(error) || !parent.valid(prepared->caller_,error) || !prepared->child_->enter(error) ||
            parent.program_owner_.get()!=(slot.job_generation ? slot.job_generation->program.get() : state_->program.get()) || parent.references_.get()!=state_->references.get() ||
            parent.task_owner_.get()!=state_->tasks.get() || !state_->roots->belongs_to(*state_->references)){
            if(error.empty())error="scheduler commit requires its idle exact prepared owners";return {};
        }
        auto& record=parent.frames_[prepared->caller_.slot_];
        if(prepared->caller_.slot_+1!=parent.frames_.size() || record.phase!=ComponentJobFrames::Phase::Running ||
            record.sequence!=prepared->sequence_ || record.sequence==UINT64_MAX || !record.execution ||
            record.execution->function!=prepared->function_ || record.execution->instruction!=prepared->instruction_ ||
            record.execution->returned || !record.execution->pending ||
            record.execution->pending->action!=(prepared->indirect_?ComponentJobFrames::Action::IndirectCall:ComponentJobFrames::Action::Effect) ||
            record.execution->pending->instruction!=prepared->instruction_){error="prepared async call no longer matches its parent cursor";return {};}
        auto& cursor=*record.execution;
        if(!cursor.plan){error="prepared async call lost its pinned caller plan";return {};}
        const auto& function=*cursor.plan;
        if(prepared->indirect_){
            if(cursor.instruction>=function.site_indices.size() || function.site_indices[cursor.instruction]==UINT32_MAX){
                error="prepared indirect async call lost its frozen site";return {};
            }
            const auto& admitted=cursor.program->indirect_sites()[function.site_indices[cursor.instruction]];
            if(admitted.site.get()!=prepared->site_.get()){error="prepared indirect async site differs";return {};}
            const auto* at=parent.range(*record.layout,admitted.function_value,error);if(!at)return {};
            bool same=false;prepared->caller_.storage_->with_words(prepared->caller_.memory_,[&](auto words){
                const auto* flags=reinterpret_cast<const unsigned char*>(words.data()+2*record.layout->storage().component_words);
                same=parent.inline_value(*record.layout,words,admitted.function_value,error) && flags[admitted.function_value] &&
                    parent.shapes_->layouts()[at->shape].words==1 && words[at->offset]==prepared->callable_payload_;
            });
            if(!same){error="prepared indirect async callable changed";return {};}
        }else{
            if(cursor.instruction>=function.site_indices.size() || function.site_indices[cursor.instruction]==UINT32_MAX ||
                cursor.program->direct_sites()[function.site_indices[cursor.instruction]].site.get()!=prepared->site_.get()){
                error="prepared async call lost its exact frozen site";return {};
            }
        }
        auto& child=*prepared->child_;
        // Preparing a child must preserve the parent's generation and cache
        // authority until the scheduler commits the pending call.
        if(child.program_owner_.get()!=parent.program_owner_.get() ||
            !child.shares_native_cache_owners(parent)) {
            error="prepared async child has a different checked generation or native cache owner";
            return {};
        }
        if(slot.job_generation &&
            (child.program_owner_.get()!=slot.job_generation->program.get() ||
             child.native_direct_eligibility_cache_.get()!=slot.job_generation->native_eligibility_cache.get() ||
             child.native_operation_handoff_sites_.get()!=slot.job_generation->native_operation_handoff_sites.get())) {
            error="prepared async child differs from its pinned scheduler generation";
            return {};
        }
        if(!child.frames_[prepared->root_.slot_].producer || child.frames_[prepared->root_.slot_].producer->settled || !child.valid(prepared->root_,error) || child.frames_.size()!=1 ||
            !child.frames_[0].execution || child.frames_[0].execution->entered || child.frames_[0].execution->pending ||
            !state_->tasks->validate(prepared->site_->result_shape_,prepared->task_,error) ||
            state_->tasks->state(prepared->task_,error)!=ComponentTaskStore::State::Pending){
            if(error.empty())error="prepared producer is not its unstarted pending Task";return {};
        }
        const ValueRange* receiver=nullptr;
        if(prepared->site_->receiver_){receiver=parent.range(*record.layout,*prepared->site_->receiver_,error);
            const auto expected_result=prepared->site_->result_shape();
            if(!receiver || !state_->tasks->validate(receiver->shape,prepared->task_,error) ||
                parent.shapes_->layouts()[receiver->shape].words!=1){
                if(error.empty()){
                    error="async Task destination differs from its admitted result (receiver="+
                        std::to_string(receiver ? receiver->shape : UINT32_MAX)+", admitted="+
                        std::to_string(expected_result)+", receiver_kind="+
                        std::to_string(receiver ? static_cast<unsigned>(parent.shapes_->graph().nodes()[receiver->shape].kind) : 0U)+", admitted_kind="+
                        std::to_string(static_cast<unsigned>(parent.shapes_->graph().nodes()[expected_result].kind))+")";
                }
                return {};
            }
        }
        // Queue membership is embedded in the reserved execution slot.
        if(state_->count>=state_->slots.size())std::terminate();
        ComponentJobFrames::Busy parent_guard(parent.busy_),child_guard(child.busy_);
        if(receiver)prepared->caller_.storage_->with_words(prepared->caller_.memory_,[&](auto words){
            words[receiver->offset]=prepared->task_.payload;
            auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*record.layout->storage().component_words);
            flags[*prepared->site_->receiver_]=1;
        });
        ++cursor.instruction;cursor.pending.reset();++record.sequence;
        slot.root.emplace(prepared->root_);slot.job=std::move(prepared->child_);slot.preparation.reset();
        slot.queue_class=QueueClass::PromiseMicrotask;slot.phase=Phase::Ready;
        state_->enqueue(id.slot_);
        return id;
    }
    struct SlotRollback {
        State& owner;std::size_t index;bool armed=true;
        ~SlotRollback(){
            if(owner.thread!=std::this_thread::get_id() || !owner.busy || owner.collecting || owner.enumerating)std::terminate();
            if(armed)owner.release(index);
        }
    };
public:
    // Diagnostic identity is bound to the committed HTTP root, never inferred
    // from a cancellation scope or a recycled slot number.
    bool bind_http_request_diagnostic(Id id, std::uint64_t request) noexcept {
        if (!state_->cost_profile) return false;
        auto& ledger=state_->cost_profile->request_tier_ledger();
        if (state_->thread!=std::this_thread::get_id() || !request ||
            id.owner_!=state_->identity.id() || id.slot_>=state_->slots.size() ||
            state_->slots[id.slot_].generation!=id.generation_ ||
            state_->slots[id.slot_].phase!=Phase::Ready) {
            ledger.mark_incomplete();return false;
        }
        const ComponentCostProfile::RequestTierLedger::Identity identity{
            request,id.owner_,id.slot_,id.generation_};
        const auto& generation=state_->slots[id.slot_].job_generation;
        if (!ledger.register_transfer_request(identity,generation && bool(generation->candidate_map))) return false;
        state_->slots[id.slot_].request_identity=identity;
        return true;
    }
    void capture_http_abort_diagnostic(Id id, std::uint64_t request) noexcept {
        if (!state_->cost_profile) return;
        state_->cost_profile->request_tier_ledger().capture_abort({request,id.owner_,id.slot_,id.generation_});
    }
    void retire_http_request_diagnostic(Id id, std::uint64_t request) noexcept {
        if (!state_->cost_profile) return;
        const ComponentCostProfile::RequestTierLedger::Identity identity{
            request,id.owner_,id.slot_,id.generation_};
        auto& ledger=state_->cost_profile->request_tier_ledger();
        // Transport cancellation can finish before joined scheduler cleanup.
        if (state_->has_request_jobs(identity)) ledger.defer_retirement(identity);
        else ledger.retire(identity);
    }
    void abandon_http_request_diagnostic(Id id, std::uint64_t request) noexcept {
        if (!state_->cost_profile) return;
        state_->cost_profile->request_tier_ledger().abandon({request,id.owner_,id.slot_,id.generation_});
    }
    bool belongs_to(const CheckedComponentProgram& program,const ComponentReferenceOwner& references) const noexcept {
        return state_ && state_->thread==std::this_thread::get_id() && !state_->busy &&
            state_->program.get()==&program && state_->references.get()==&references;
    }
    class Reservation final {
        friend class ComponentJobScheduler;
        std::shared_ptr<State> owner_;Id id_;bool active_=true;
        Reservation(std::shared_ptr<State> owner,Id id):owner_(std::move(owner)),id_(id){}
    public:
        Reservation(const Reservation&)=delete;
        Reservation& operator=(const Reservation&)=delete;
        Reservation(Reservation&& other)noexcept:owner_(std::move(other.owner_)),id_(other.id_),active_(other.active_){other.active_=false;}
        ~Reservation(){if(!active_)return;if(owner_->thread!=std::this_thread::get_id() || owner_->busy || owner_->collecting || owner_->enumerating)std::terminate();
            const auto& slot=owner_->slots[id_.slot_];if(slot.phase==Phase::Reserved && slot.generation==id_.generation_)owner_->release(id_.slot_);}
    };
    ComponentJobScheduler(std::shared_ptr<const CheckedComponentProgram> program,
        std::shared_ptr<const ComponentReferenceOwner> references,std::shared_ptr<ConstructionRoots> roots,
        std::shared_ptr<ComponentTaskStore> tasks,std::size_t limit,std::size_t word_limit,std::size_t segment_words,
        std::shared_ptr<ComponentEnvironmentStore> environments={},
        std::shared_ptr<ConstructionRoots> environment_roots={},
        std::shared_ptr<ComponentModuleState> module_owner={},
        ComponentInlineHost* inline_host_owner=nullptr,
        ComponentCostProfile* cost_profile_owner=nullptr,
        bool coalesce_ready_await=false,
        bool coalesce_async_children=false):
        coalesce_ready_await_(coalesce_ready_await),coalesce_async_children_(coalesce_async_children){
        if(!program || !references || !roots || !tasks || !limit || !word_limit || !segment_words ||
            !roots->belongs_to(*references) || !tasks->belongs_to(*program->shapes(),*references) ||
            (module_owner && !module_owner->belongs_to(*program,*references)) ||
            bool(environments)!=bool(environment_roots) ||
            (environments && !environments->belongs_to(*program,*references,*environment_roots)))
            throw std::invalid_argument("scheduler requires exact program, reference, Task and root owners and positive limits");
        state_=std::make_shared<State>(std::move(program),std::move(references),std::move(roots),std::move(tasks),limit,word_limit,segment_words,
            std::move(environments),std::move(environment_roots),std::move(module_owner),inline_host_owner,cost_profile_owner);
    }
    ComponentJobScheduler(const ComponentJobScheduler&)=delete;
    ComponentJobScheduler& operator=(const ComponentJobScheduler&)=delete;
    ~ComponentJobScheduler(){
        if(state_->thread!=std::this_thread::get_id() || state_->busy || state_->collecting || state_->enumerating)std::terminate();
        std::string error;
        if(!shutdown(error)){
            std::fprintf(stderr,"[component-scheduler] shutdown failed: %s\n",error.c_str());
            std::terminate();
        }
        state_->stopped=true;
    }
    std::optional<Reservation> reserve(std::string& error){
        error.clear();if(!state_->enter(error))return {};Busy guard(state_->busy);
        auto id=reserve_slot(error);if(!id)return {};return Reservation(state_,*id);
    }
    bool prepare(Reservation& reservation,ComponentJobFrames& parent,const ComponentJobFrames::Handle& caller,std::string& error){
        error.clear();if(!state_->enter(error))return false;Busy guard(state_->busy);
        if(!reservation.active_ || reservation.owner_.get()!=state_.get()){
            error="scheduler preparation requires its live reservation";return false;
        }
        return prepare_slot(reservation.id_,parent,caller,error);
    }
    std::optional<Id> commit(Reservation& reservation,ComponentJobFrames& parent,std::string& error){
        error.clear();if(!state_->enter(error))return {};Busy guard(state_->busy);
        if(!reservation.active_ || reservation.owner_.get()!=state_.get()){
            error="scheduler commit requires its live reservation";return {};
        }
        auto id=commit_slot(reservation.id_,parent,error);if(id)reservation.active_=false;return id;
    }
    std::optional<RootSubmission> submit_root(
        std::uint32_t function,
        std::span<const std::span<const std::uint64_t>> arguments,
        std::string& error,
        std::shared_ptr<const ComponentExecutionTiers> tiers={},
        std::shared_ptr<ComponentJobOperations> operations={}){
        error.clear();if(!state_->enter(error))return {};Busy guard(state_->busy);
        return submit_root_impl(function,arguments,std::move(tiers),std::move(operations),{},true,error);
    }
    std::optional<RootSubmission> submit_synchronous_root(
        std::uint32_t function,
        std::span<const std::span<const std::uint64_t>> arguments,
        std::string& error,
        std::shared_ptr<const ComponentExecutionTiers> tiers={},
        std::shared_ptr<ComponentJobOperations> operations={}){
        error.clear();if(!state_->enter(error))return {};Busy guard(state_->busy);
        return submit_root_impl(function,arguments,std::move(tiers),std::move(operations),{},false,error);
    }
    std::optional<CallablePlan> prepare_callable(VjValue callable,std::uint32_t signature,std::string& error,
        bool in_turn=false,std::shared_ptr<GenerationJobs> admitted_generation={}){
        error.clear();if(!state_->enter(error,in_turn))return {};
        std::optional<Busy> guard;if(!in_turn)guard.emplace(state_->busy);
        const auto generation=admitted_generation ? std::move(admitted_generation) : current_generation();
        if(!signature || generation->program->shapes()->graph().identity(signature-1)!=std::optional(signature) ||
            !state_->references->validate(state_->references->context.get(),*generation->program->shapes(),signature-1,callable,error)){
            if(error.empty())error="root callable has a foreign or noncanonical function shape";return {};
        }
        if(callable.tag!=VJ_VALUE_FUNCTION_ID || callable.auxiliary!=state_->references->value_arena){
            error="root callable is not a function value";return {};
        }
        CallablePlan plan{callable,signature,UINT32_MAX,{}, {}, false};
        if(ComponentEnvironmentStore::is_closure(callable.payload)){
            if(!state_->environments){error="root closure requires its environment owner";return {};}
            if(!state_->environments->borrow_closure(callable,[&](const auto& admitted,const auto&,auto& detail){
                if(!signature || !generation->program->shapes()->graph().structurally_equivalent(admitted.signature-1,signature-1)){detail="root closure signature differs from its admitted handler signature";return false;}
                plan.function=admitted.target;plan.closure=callable;return true;
            },error))return {};
            plan.prepared_closure = state_->environments->prepare_closure(callable,error);
            if (!plan.prepared_closure) return {};
        }else{
            if(callable.payload>=generation->program->functions().size()){
                error="root callable function id is outside its admitted program";return {};
            }
            plan.function=static_cast<std::uint32_t>(callable.payload);
        }
        const auto target_plan=generation->program->function_plan(plan.function,error);
        if (!target_plan) return {};
        if (!target_plan->target) { error="root callable has no admitted target"; return {}; }
        plan.asynchronous=target_plan->target->asynchronous();
        return plan;
    }
    std::optional<RootSubmission> submit_callable(
        const CallablePlan& plan,
        std::span<const std::span<const std::uint64_t>> arguments,
        std::string& error,
        std::shared_ptr<const ComponentExecutionTiers> tiers={},
        std::shared_ptr<ComponentJobOperations> operations={},
        bool uncaught_exception_handler_root=false,
        QueueClass queue_class=QueueClass::HostJob){
        error.clear();if(!state_->enter(error))return {};Busy guard(state_->busy);
        const auto generation=current_generation();
        const auto target_plan=generation->program->function_plan(plan.function,error);
        if(!target_plan)return {};
        if(!plan.signature || !target_plan->target ||
            target_plan->target->asynchronous()!=plan.asynchronous){
            error="root callable plan is stale or differs from its admitted target";return {};
        }
        return submit_root_impl(plan.function,arguments,std::move(tiers),std::move(operations),plan.closure,
            plan.asynchronous,error,plan.prepared_closure,generation,queue_class,false,false,
            uncaught_exception_handler_root);
    }
    std::optional<RootSubmission> submit_callable(
        const CallablePlan& plan,
        std::shared_ptr<ComponentOwnedValue> argument_owner,
        std::uint32_t argument_shape_word,
        std::string& error,
        std::shared_ptr<const ComponentExecutionTiers> tiers={},
        std::shared_ptr<ComponentJobOperations> operations={}){
        error.clear();
        if(!argument_owner || !argument_shape_word ||
            !argument_owner->belongs_to(*state_->program->shapes(),*state_->references,argument_shape_word)){
            error="root argument owner has a foreign checked shape";
            return {};
        }
        std::optional<RootSubmission> submission;
        const bool copied=argument_owner->borrow([&](std::span<const std::uint64_t> words,std::string& detail){
            const std::span<const std::uint64_t> argument(words.data(),words.size());
            const std::array arguments{argument};
            submission=submit_callable(plan,arguments,detail,std::move(tiers),std::move(operations));
            return bool(submission);
        },error);
        if(!copied)return {};
        return submission;
    }
    std::optional<RootSubmission> submit_callable(
        VjValue callable,
        std::uint32_t signature,
        std::span<const std::span<const std::uint64_t>> arguments,
        std::string& error,
        std::shared_ptr<const ComponentExecutionTiers> tiers={},
        std::shared_ptr<ComponentJobOperations> operations={}){
        error.clear();if(!state_->enter(error))return {};
        const auto generation=current_generation();
        if(!signature || state_->program->shapes()->graph().identity(signature-1)!=std::optional(signature) ||
            !state_->references->validate(state_->references->context.get(),*state_->program->shapes(),signature-1,callable,error)){
            if(error.empty())error="root callable has a foreign or noncanonical function shape";return {};
        }
        if(callable.tag!=VJ_VALUE_FUNCTION_ID || callable.auxiliary!=state_->references->value_arena){
            error="root callable is not a function value";return {};
        }
        if(ComponentEnvironmentStore::is_closure(callable.payload)){
            if(!state_->environments){error="root closure requires its environment owner";return {};}
            std::optional<std::uint32_t> target_function;
            if(!state_->environments->borrow_closure(callable,[&](const auto& admitted,const auto&,auto& detail){
                if(!signature || !state_->program->shapes()->graph().structurally_equivalent(admitted.signature-1,signature-1)){detail="root closure signature differs from its admitted handler signature";return false;}
                if(admitted.target>=state_->program->functions().size()){
                    detail="root closure target is outside its admitted program";return false;
                }
                target_function=admitted.target;
                return true;
            },error))return {};
            if (!generation->program->ensure_function_plan(*target_function,error)) return {};
            const auto target=generation->program->function_plan(*target_function,error);
            if(!target)return {};
            return submit_root_impl(*target_function,arguments,std::move(tiers),std::move(operations),callable,target->target->asynchronous(),error,{},generation);
        }
        if(callable.payload>=state_->program->functions().size()){
            error="root callable function id is outside its admitted program";return {};
        }
        const auto function=static_cast<std::uint32_t>(callable.payload);
        if (!generation->program->ensure_function_plan(function,error)) return {};
        const auto target=generation->program->function_plan(function,error);
        if(!target)return {};
        if(target->closure_code || target->signature!=signature){error="root callable function does not match its admitted handler signature";return {};}
        return submit_root_impl(function,arguments,std::move(tiers),std::move(operations),{},target->target->asynchronous(),error,{},generation);
    }
    std::uint64_t live_request_id(Id id) const noexcept {
        if (id.owner_ != state_->identity.id() || id.slot_ >= state_->slots.size()) return 0;
        const auto& slot = state_->slots[id.slot_];
        return slot.generation == id.generation_ && slot.scope ? slot.scope->live_request_id() : 0;
    }
    bool retains_scope(const ComponentTaskStore::Scope& scope) const noexcept {
        for (const auto& slot : state_->slots)
            if (slot.scope == scope && slot.phase != Phase::Free && slot.phase != Phase::Retired) return true;
        return false;
    }
    bool cancel_scope(const ComponentTaskStore::Scope& scope, std::string& error) {
        error.clear(); if (!state_->enter(error)) return false;
        for (std::size_t i = 0; i < state_->slots.size(); ++i) {
            const auto& slot = state_->slots[i];
            if (slot.scope == scope && slot.phase != Phase::Free && slot.phase != Phase::Retired)
                return cancel(Id(state_->identity.id(), i, slot.generation), error);
        }
        if (state_->inline_host && !state_->inline_host->cancel_scope(scope, error)) return false;
        return state_->tasks->cancel_execution(scope, error);
    }
    bool cleanup_requeued(Id id) const noexcept {
        return id.owner_==state_->identity.id() && id.slot_<state_->slots.size() &&
            state_->slots[id.slot_].generation==id.generation_ &&
            state_->slots[id.slot_].phase==Phase::Ready &&
            state_->slots[id.slot_].pending_cleanup_failure.has_value();
    }
    std::optional<Id> pop(std::string& error){
        error.clear();if(!state_->enter(error))return {};Busy guard(state_->busy);if(!state_->count)return {};
        const auto index=state_->next_ready();if(index==SIZE_MAX)return {};
        const auto id=Id(state_->identity.id(),index,state_->slots[index].generation);
        state_->unlink(index,true);state_->slots[index].phase=Phase::Running;return id;
    }
    std::optional<Id> pop_next_in_scope(const ComponentTaskStore::Scope& scope,std::string& error){
        error.clear();if(!state_->enter(error))return {};
        if(!scope){error="scheduler scoped pump requires a live execution scope";return {};}
        Busy guard(state_->busy);
        const auto index=state_->next_ready_in_scope(scope);
        if(index==SIZE_MAX)return {};
        auto& slot=state_->slots[index];
        const auto id=Id(state_->identity.id(),index,slot.generation);
        state_->unlink(index,true);
        slot.phase=Phase::Running;
        return id;
    }
    bool scope_has_active_jobs(const ComponentTaskStore::Scope& scope)const noexcept{
        return scope && std::any_of(state_->slots.begin(),state_->slots.end(),[&](const auto& slot){
            return slot.scope==scope && slot.phase!=Phase::Free && slot.phase!=Phase::Retired;
        });
    }
    bool scope_has_ready_jobs(const ComponentTaskStore::Scope& scope) const noexcept {
        return scope && std::any_of(state_->slots.begin(),state_->slots.end(),[&](const auto& slot) {
            return slot.scope == scope && slot.queued;
        });
    }
    bool has_current_stack_ready() const noexcept {
        return state_->ready_lanes[State::lane_index(QueueClass::CurrentStack)].count != 0;
    }
    bool has_parked_effects() const noexcept {
        return std::any_of(state_->slots.begin(), state_->slots.end(), [](const auto& slot) {
            return slot.phase == Phase::ParkedEffect;
        });
    }
    bool parked_effect_matches(Id id,std::uint64_t ticket) const noexcept {
        return ticket && id.owner_==state_->identity.id() && id.slot_<state_->slots.size() &&
            state_->slots[id.slot_].generation==id.generation_ &&
            state_->slots[id.slot_].phase==Phase::ParkedEffect &&
            state_->slots[id.slot_].external_effect_ticket==ticket;
    }
    bool yield_to_host(Id id,std::string& error){
        error.clear();if(!state_->enter(error) || !valid(id,Phase::Running,error))return false;
        Busy guard(state_->busy);auto& slot=state_->slots[id.slot_];
        slot.phase=Phase::Ready;state_->enqueue(id.slot_);return true;
    }
    bool park_effect_in_turn(Id id,const ComponentJobFrames::Boundary& boundary,
        std::uint64_t ticket,std::string& error){
        error.clear();
        if(!state_->enter(error,true) || !valid(id,Phase::Running,error))return false;
        auto& slot=state_->slots[id.slot_];
        if(!ticket || boundary.action!=ComponentJobFrames::Action::Effect || !slot.job ||
            slot.job->frames_.empty() || !slot.job->frames_.back().execution ||
            slot.job->frames_.back().execution->function!=boundary.function ||
            slot.job->frames_.back().execution->instruction!=boundary.instruction ||
            slot.external_effect_ticket || ticket<=slot.highest_external_effect_ticket){
            error="external effect park requires the exact active effect and a fresh increasing ticket";return false;
        }
        slot.external_effect_ticket=ticket;
        slot.highest_external_effect_ticket=ticket;
        slot.external_effect_function=boundary.function;
        slot.external_effect_instruction=boundary.instruction;
        slot.phase=Phase::ParkedEffect;
        return true;
    }
    std::optional<std::size_t> pump_notifications(std::string& error){
        error.clear();if(!state_->enter(error))return {};Busy guard(state_->busy);std::size_t admitted=0;
        while(auto token=state_->notifications.pop(error)){
            const auto route=token->route();
            if(route.domain!=state_->identity.id() || route.slot>=state_->slots.size())continue;
            auto& slot=state_->slots[route.slot];
            if(slot.generation!=route.generation || slot.phase!=Phase::Waiting || slot.wait.get()!=token.get())continue;
            slot.queue_class=slot.external_completion_await
                ? QueueClass::CurrentStack : QueueClass::PromiseMicrotask;
            slot.external_completion_await=false;
            slot.phase=Phase::Ready;state_->enqueue(route.slot);++admitted;
        }
        return admitted;
    }
    std::shared_ptr<ComponentReadyQueue::Token> watch_external_task(VjValue task,std::string& error,
        ComponentReadyQueue::Route route={}){
        error.clear();if(!state_->enter(error))return {};
        auto token=state_->external_notifications.token(error,route);
        if(!token || !state_->tasks->watch(task,token,error))return {};
        return token;
    }
    std::shared_ptr<ComponentReadyQueue::Token> pop_external_notification(std::string& error){
        error.clear();if(!state_->enter(error))return {};
        return state_->external_notifications.pop(error);
    }
private:
    std::optional<Step> advance_impl(Id id,std::uint64_t quantum,std::string& error,EffectHandler* effects,
        bool allow_busy=false,const std::atomic<bool>* yield_requested=nullptr){
        error.clear();if(!state_->enter(error,allow_busy)||!valid(id,Phase::Running,error))return {};
        if(!quantum){error="scheduler execution requires a positive quantum";return {};}
        std::optional<Busy> guard;if(!allow_busy)guard.emplace(state_->busy);
        // Diagnostic-only current-thread CPU envelope for one scheduler
        // advance. This does not alter admission, ownership, cancellation, or
        // fallback.
        std::optional<ComponentCostProfile::Scope> scheduler_scope;
        if (auto* profile = state_->cost_profile)
            scheduler_scope.emplace(profile, ComponentCostProfile::Phase::Scheduler);
        auto& slot=state_->slots[id.slot_];
        struct RequestTurn final {
            State& state;
            std::optional<ComponentCostProfile::RequestTierLedger::Identity> previous;
            std::optional<ComponentCostProfile::RequestTierLedger::Scope> scope;
            std::optional<ComponentCostProfile::RequestTierLedger::Suspend> suspend;
            RequestTurn(State& owner, const std::optional<ComponentCostProfile::RequestTierLedger::Identity>& identity)
                :state(owner),previous(owner.active_request) {
                state.active_request=identity;
                if(state.cost_profile){
                    if(state.inline_host)
                        state.inline_host->set_request_diagnostic_id(identity ? identity->request : 0);
                    auto& ledger=state.cost_profile->request_tier_ledger();
                    if(identity)scope.emplace(ledger,*identity);else suspend.emplace(ledger);
                }
            }
            ~RequestTurn(){
                if(state.cost_profile && state.inline_host)
                    state.inline_host->set_request_diagnostic_id(previous ? previous->request : 0);
                state.active_request=previous;
            }
        } request_turn(*state_,slot.request_identity);
        if(slot.request_identity && slot.pending_ready_queue_wait_count && state_->cost_profile){
            state_->cost_profile->request_tier_ledger().record_scheduler_ready_queue_wait(
                slot.pending_ready_queue_wait_ns,slot.pending_ready_queue_wait_count);
            slot.pending_ready_queue_wait_ns=0;
            slot.pending_ready_queue_wait_count=0;
        }
        ComponentTaskStore::ScopeLease scope(*state_->tasks,slot.scope);
        // Nested child advances execute inside the outer scheduler turn. The
        // parent interval includes that work, so recording both would double
        // count the same wall span for a single HTTP request.
        const bool owns_request_advance_span = slot.request_identity.has_value() &&
            request_turn.previous != slot.request_identity;
        struct RequestAdvanceTiming final {
            ComponentCostProfile* profile;
            std::uint64_t started;
            bool owns_span;
            RequestAdvanceTiming(ComponentCostProfile* value, bool owns_span) noexcept
                :profile(value),started(profile && owns_span ? profile->diagnostic_clock() : 0),
                 owns_span(owns_span){}
            ~RequestAdvanceTiming(){
                if(!profile || !owns_span)return;
                if(!started){
                    if(profile->sampling_phase_times())
                        profile->request_tier_ledger().record_scheduler_advance_cpu(0);
                    return;
                }
                const auto finished=profile->diagnostic_clock();
                profile->request_tier_ledger().record_scheduler_advance_cpu(
                    finished>=started?finished-started:0);
            }
        } request_advance_timing(state_->cost_profile,owns_request_advance_span);
        std::optional<ComponentJobFrames::Boundary> deferred_effect_boundary;
        try{
            if(slot.deferred_effect){
                const auto& execution=slot.job->frames_.back().execution;
                if(!execution || !execution->pending || execution->pending->action!=ComponentJobFrames::Action::Effect)
                    std::terminate();
                deferred_effect_boundary=*execution->pending;
                deferred_effect_boundary->steps=0;
                slot.deferred_effect=false;
            }
            if(slot.wait){
                ComponentCostProfile::Scope await_scope(state_->cost_profile,ComponentCostProfile::Phase::Await);
                if(!slot.job->complete_await(active(slot),slot.wait,error)){
                    if(!failed(slot))return {};
                    slot.wait.reset();
                    auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);if(!kind)return {};return Step{{},*kind};
                }
                slot.wait.reset();
            }
            std::uint64_t remaining=quantum,consumed=0;
            while(remaining){
                if(slot.pending_cancellation && !slot.job->frames_.empty()){
                    const auto current=active(slot);
                    auto& current_frame=slot.job->frames_[current.slot_];
                    const bool cleanup_owned_child = std::any_of(slot.job->frames_.begin(),
                        slot.job->frames_.begin()+current.slot_,[](const auto& frame){
                            return frame.execution && frame.execution->cleanup_cursor && frame.execution->cleanup_cursor->active;
                        });
                    if(!cleanup_owned_child && current_frame.execution && !current_frame.execution->cleanup.empty() &&
                       !current_frame.execution->cleanup_cursor){
                        current_frame.phase=ComponentJobFrames::Phase::Running;
                        if(!slot.job->begin_cleanup(current,error)){
                            current_frame.phase=ComponentJobFrames::Phase::Failed;
                            return {};
                        }
                    }else if(!cleanup_owned_child && !current_frame.producer && current_frame.execution && current_frame.incoming && slot.job->frames_.size()>1 &&
                             !current_frame.execution->cleanup_cursor){
                        // Cancellation can leave a callee frame deepest while
                        // its caller owns the registered cleanup. Retire that
                        // cancelled call in the same scheduler turn so the
                        // cleanup owner becomes deepest before unwind starts.
                        if(!slot.job->cancel_call(current,error,true)){
                            current_frame.phase=ComponentJobFrames::Phase::Failed;
                            auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);
                            if(!kind)return {};
                            return Step{{},*kind};
                        }
                        continue;
                    }else if(!cleanup_owned_child && current_frame.producer && current_frame.execution &&
                             slot.job->frames_.size()>1 && !current_frame.execution->cleanup_cursor){
                        // A fused async child may be the deepest frame while
                        // its caller owns the registered cleanup. Cancel the
                        // child Task publication before exposing that owner.
                        if(!slot.job->cancel_producer_child(current,error,true)){
                            current_frame.phase=ComponentJobFrames::Phase::Failed;
                            auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);
                            if(!kind)return {};
                            return Step{{},*kind};
                        }
                        continue;
                    }
                    const bool cleanup_pending=std::any_of(slot.job->frames_.begin(),slot.job->frames_.end(),[](const auto& frame){
                        return frame.execution && (!frame.execution->cleanup.empty() || frame.execution->cleanup_cursor);
                    });
                    if(!cleanup_pending && slot.job->frames_.size()==1){
                        const bool cleanup_failed=std::any_of(slot.job->frames_.begin(),slot.job->frames_.end(),[](const auto& frame){
                            return frame.execution && frame.execution->cleanup.state()==ComponentCleanupStack::State::Failed;
                        });
                        if(cleanup_failed){
                            slot.pending_cancellation=false;
                            slot.job->frames_.back().phase=ComponentJobFrames::Phase::Failed;
                            if(error.empty())error="cleanup failed during cancellation";
                            auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);
                            if(!kind)return {};
                            return Step{{},*kind};
                        }
                        const bool final_scope_owner = std::none_of(state_->slots.begin(),state_->slots.end(),[&](const auto& candidate){
                            return &candidate != &slot && candidate.scope == slot.scope &&
                                candidate.phase != Phase::Free && candidate.phase != Phase::Retired;
                        });
                        // Joined owners may still be awaiting their cleanup.
                        // Keep the shared scope and its native effects live
                        // until the final owner has completed that unwind.
                        if(final_scope_owner && state_->inline_host && !state_->inline_host->cancel_scope(slot.scope,error))return {};
                        if(!slot.job->cancel_producer(*slot.root,error))return {};
                        if(final_scope_owner && !state_->tasks->cancel_execution(slot.scope,error))return {};
                        if(!slot.job->pop(*slot.root,error))return {};
                        slot.pending_cancellation=false;
                        const auto scope=slot.scope;
                        state_->release(id.slot_);
                        (void)scope;
                        return Step{{},ComponentTaskStore::FailureKind::None,true};
                    }
                }
                if(slot.pending_cleanup_failure && slot.pending_cleanup_owner &&
                   *slot.pending_cleanup_owner<slot.job->frames_.size()){
                    const auto owner=*slot.pending_cleanup_owner;
                    if(owner+1!=slot.job->frames_.size()){
                        const auto& cleanup_frame=slot.job->frames_[owner];
                        if(cleanup_frame.execution && !cleanup_frame.execution->cleanup_cursor){
                            const auto child=active(slot);
                            const auto& child_frame=slot.job->frames_.back();
                            const bool retired=child_frame.incoming
                                ? slot.job->cancel_call(child,error,true)
                                : slot.job->cancel_producer_child(child,error,true);
                            if(!retired)return {};
                            continue;
                        }
                    }else{
                        auto cleanup_handle=active(slot);
                        auto& cleanup_frame=slot.job->frames_[owner];
                        if(cleanup_frame.execution && !cleanup_frame.execution->cleanup.empty() &&
                           !cleanup_frame.execution->cleanup_cursor){
                            cleanup_frame.phase=ComponentJobFrames::Phase::Running;
                            if(!slot.job->begin_cleanup(cleanup_handle,error)){
                                cleanup_frame.phase=ComponentJobFrames::Phase::Failed;
                                auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);
                                if(!kind)return {};
                                return Step{{},*kind};
                            }
                        }
                    }
                }
                if(slot.pending_cleanup_failure && slot.pending_cleanup_owner &&
                   *slot.pending_cleanup_owner<slot.job->frames_.size() &&
                   *slot.pending_cleanup_owner+1==slot.job->frames_.size() &&
                   slot.job->frames_[*slot.pending_cleanup_owner].execution &&
                   !slot.job->frames_[*slot.pending_cleanup_owner].execution->cleanup_cursor &&
                   slot.job->frames_[*slot.pending_cleanup_owner].execution->cleanup.empty()){
                    const auto pending_kind=*slot.pending_cleanup_failure;
                    const auto pending_diagnostic=slot.pending_cleanup_diagnostic;
                    slot.pending_cleanup_failure.reset();
                    slot.pending_cleanup_diagnostic.clear();
                    slot.pending_cleanup_owner.reset();
                    slot.job->frames_.back().phase=ComponentJobFrames::Phase::Failed;
                    error=pending_diagnostic;
                    auto kind=settle_failure(id.slot_,pending_kind,error);
                    if(!kind)return {};
                    return Step{{},*kind};
                }
                const auto current=active(slot);
                const auto frame_function=slot.job->frames_[current.slot_].execution
                    ? slot.job->frames_[current.slot_].execution->function : UINT32_MAX;
                std::optional<ComponentCostProfile::Scope> frame_scope;
                if (auto* profile = state_->cost_profile)
                    frame_scope.emplace(profile, ComponentCostProfile::Phase::Boundary,frame_function);
                std::optional<ComponentJobFrames::Boundary> boundary;
                {
                    std::optional<ComponentCostProfile::Scope> frame_execution_scope;
                    if (auto* profile = state_->cost_profile)
                        frame_execution_scope.emplace(profile, ComponentCostProfile::Phase::FrameExecution,frame_function);
                    if(deferred_effect_boundary){
                        boundary=std::move(deferred_effect_boundary);
                        deferred_effect_boundary.reset();
                    }else{
                        boundary=slot.job->advance(current,remaining,error,yield_requested);
                    }
                }
                if(!boundary){
                    if(!failed(slot))return {};
                    auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);if(!kind)return {};return Step{{},*kind};
                }
                if(boundary->steps>remaining)std::terminate();
                remaining-=boundary->steps;consumed+=boundary->steps;
                std::optional<ComponentCostProfile::Scope> boundary_admission_scope;
                if (auto* profile = state_->cost_profile)
                    boundary_admission_scope.emplace(profile, ComponentCostProfile::Phase::BoundaryAdmission,frame_function);
                if(boundary->action==ComponentJobFrames::Action::Continue)continue;
                if(boundary->action==ComponentJobFrames::Action::RunCleanup){
                    auto& cursor = *slot.job->frames_.back().execution;
                    const auto& operation = cursor.body_owner->instructions[cursor.instruction];
                    ++cursor.instruction;
                    cursor.pending.reset();
                    if (!slot.job->begin_cleanup(current, error, static_cast<std::uint32_t>(operation.immediate)))
                        return {};
                    continue;
                }
                if(boundary->action==ComponentJobFrames::Action::Raise){
                    auto& frame = slot.job->frames_.back();
                    auto& cursor = *frame.execution;
                    if (!cursor.failure || !cursor.plan || !cursor.body_owner) {
                        error = "exceptional completion has no admitted failure or cursor";
                        return {};
                    }
                    const auto& block = cursor.body_owner->blocks[cursor.plan->block_indices[cursor.block]];
                    if (block.exception_handler && (!slot.pending_cancellation ||
                        std::any_of(slot.job->frames_.begin(), slot.job->frames_.end(), [](const auto& candidate) {
                            return candidate.execution && candidate.execution->cleanup_cursor;
                        }))) {
                        cursor.predecessor = cursor.block;
                        cursor.block = block.exception_handler - 1;
                        cursor.instruction = 0;
                        cursor.entered = false;
                        cursor.pending.reset();
                        cursor.use_native = cursor.use_jit = cursor.use_optimized = cursor.use_trace = false;
                        cursor.native_fallback.deoptimize();
                        continue;
                    }
                    if (cursor.cleanup_cursor) {
                        auto& cleanup = *cursor.cleanup_cursor;
                        const bool resume_dispatch = cleanup.saved_failure && !cleanup.saved_pending;
                        cleanup.saved_failure = std::move(cursor.failure);
                        cursor.failure.reset();
                        cleanup.saved_returned = false;
                        if (!resume_dispatch) {
                            cleanup.saved_entered = false;
                            cleanup.saved_predecessor = UINT32_MAX;
                            if (const auto landing = cursor.cleanup.exception_landing()) {
                                cleanup.saved_block = landing - 1;
                                cleanup.saved_pending.reset();
                            } else {
                                const auto origin = cursor.cleanup.exception_origin();
                                if (origin != UINT32_MAX) cleanup.saved_block = origin;
                                cleanup.saved_pending = ComponentJobFrames::Boundary{
                                    ComponentJobFrames::Action::Raise, cleanup.saved_instruction, {}, 0, cursor.function};
                            }
                        }
                        const auto identity = cleanup.site_identity;
                        const auto registration = cleanup.registration;
                        (void)slot.job->complete_cleanup(current, identity, registration, error);
                        if (!error.empty()) return {};
                        continue;
                    }
                    if (!cursor.cleanup.empty()) {
                        if (!slot.job->begin_cleanup(current, error)) return {};
                        continue;
                    }
                    if (frame.incoming) {
                        auto failure = std::move(*cursor.failure);
                        if (!slot.job->cancel_call(current, error)) return {};
                        auto& caller = slot.job->frames_.back();
                        caller.phase = ComponentJobFrames::Phase::Running;
                        slot.job->raise_failure(*caller.execution, std::move(failure));
                        continue;
                    }
                    if (current.slot_ > 0 && frame.producer) {
                        if (!frame.producer->resolver->reject_failure(std::move(*cursor.failure), error)) return {};
                        frame.producer->settled = true;
                        if (!slot.job->pop(current, error)) return {};
                        continue;
                    }
                    error = cursor.failure->diagnostic;
                    const bool synchronous_root_failure = static_cast<bool>(slot.synchronous_result) &&
                        static_cast<bool>(cursor.failure->value);
                    auto uncaught_exception = (slot.fire_and_forget_callback || slot.synchronous_result)
                        ? cursor.failure->value : std::shared_ptr<ComponentOwnedValue>{};
                    const bool handler_failure=slot.uncaught_exception_handler_root;
                    const bool fire_and_forget_callback=slot.fire_and_forget_callback;
                    frame.phase = ComponentJobFrames::Phase::Failed;
                    auto kind = settle_failure(id.slot_, cursor.failure->kind, error);
                    if (!kind) return {};
                    Step step{{},*kind,false,std::move(uncaught_exception),handler_failure};
                    step.synchronous_root_failure=synchronous_root_failure;
                    step.fire_and_forget_callback=fire_and_forget_callback;
                    return step;
                }
                if(boundary->action==ComponentJobFrames::Action::IndirectCall){
                    bool admitted=false;
                    try{
                        std::optional<ComponentJobFrames::Invocation> selected;
                        if(slot.job->enter(error)){
                            ComponentJobFrames::Busy job_guard(slot.job->busy_);
                            selected=slot.job->select_indirect_impl(current,error);
                        }
                        if(selected){
                            if(selected->native){
                                // Native host callables are admitted indirect
                                // leaves, not language function bodies. Convert
                                // the pending indirect boundary into the same
                                // typed host effect path used by direct calls.
                                auto& pending=*slot.job->frames_[current.slot_].execution->pending;
                                pending.action=ComponentJobFrames::Action::Effect;
                                return Step{ComponentJobFrames::Boundary{ComponentJobFrames::Action::Effect,
                                    boundary->instruction,{},boundary->steps,boundary->function},
                                    ComponentTaskStore::FailureKind::None};
                            } else if(selected->target->asynchronous()){
                                bool fusion_candidate=false;
                                const auto& async_cursor=*slot.job->frames_[current.slot_].execution;
                                const auto async_body_owner=async_cursor.program->executable_body(async_cursor.function);
                                if(!async_body_owner){error="async indirect caller has no executable body";return {};}
                                const auto& async_body=*async_body_owner;
                                if(selected->site->receiver_){
                                    for(const auto& block:async_body.blocks){
                                        const auto block_end=block.first_instruction+block.instruction_count;
                                        if(async_cursor.instruction+1==block_end &&
                                            (block.terminator.kind==VJ_CPP_TERMINATOR_SUSPEND ||
                                             block.terminator.kind==VJ_CPP_TERMINATOR_RETURN) &&
                                            block.terminator.value==*selected->site->receiver_){
                                            fusion_candidate=true;break;
                                        }
                                    }
                                }
                                if(fusion_candidate){
                                    auto fused=slot.job->enter_admitted_fused_async_call(current,
                                        selected->site,selected->target,state_->roots,error,&*selected,true);
                                    if(fused){admitted=true;if(state_->cost_profile){state_->cost_profile->record_async_fused_entry();state_->cost_profile->record_async_fused_target(selected->function);}}
                                }else{
                                    auto child=reserve_slot(error);
                                    if(child){
                                        SlotRollback rollback{*state_,child->slot_};
                                        if(prepare_slot(*child,*slot.job,current,error,&*selected,slot.job_generation) && commit_slot(*child,*slot.job,error)){
                                            rollback.armed=false;admitted=true;
                                            if(state_->cost_profile){state_->cost_profile->record_async_scheduler_child();state_->cost_profile->record_async_scheduler_target(selected->function);}
                                            if(coalesce_async_children_ && !run_inline_child(*child,remaining,consumed,error,nullptr,yield_requested))return {};
                                        }
                                    }
                                }
                            }else{
                                // The indirect site and target were already
                                // authenticated by the immutable package
                                // publication. Reusing the ordinary entry
                                // here incorrectly rechecks pointer identity
                                // against a runtime-resolved callable and
                                // rejects a valid deepest caller. Keep the
                                // dynamic frame/phase checks, but consume the
                                // admitted call proof directly.
                                admitted=bool(slot.job->enter_admitted_call(
                                    current,selected->site,selected->target,error,
                                    selected->function,selected->closure));
                            }
                        }
                    }catch(...){slot.job->frames_[current.slot_].phase=ComponentJobFrames::Phase::Failed;throw;}
                    if(!admitted){
                        if(error.empty()) error="async indirect call admission failed";
                        slot.job->frames_[current.slot_].phase=ComponentJobFrames::Phase::Failed;
                        auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);if(!kind)return {};return Step{{},*kind};
                    }
                    continue;
                }
                if(boundary->action==ComponentJobFrames::Action::ManagedCall){
                    auto& frame=slot.job->frames_.back();const auto& cursor=*frame.execution;
                    if (!cursor.program || cursor.function >= cursor.program->functions().size() ||
                        !cursor.plan) {
                        error="managed-call boundary has no admitted caller plan";
                        slot.job->frames_[current.slot_].phase=ComponentJobFrames::Phase::Failed;
                        auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);
                        if(!kind)return {};
                        return Step{{},*kind};
                    }
                    const auto& function=*cursor.plan;
                    std::shared_ptr<const ComponentCallSite> site;
                    std::uint32_t target_function=UINT32_MAX;
                    if(boundary->managed_call){
                        const auto request=*boundary->managed_call;
                        target_function=request.target_function;
                        const auto* admitted_site = request.direct_site < cursor.program->direct_sites().size()
                            ? &cursor.program->direct_sites()[request.direct_site] : nullptr;
                        const auto resolved_target = admitted_site &&
                            admitted_site->resolved_target != UINT32_MAX
                            ? std::optional<std::uint32_t>(admitted_site->resolved_target)
                            : std::optional<std::uint32_t>{};
                        const bool package_identity_matches = !request.target_identity
                            ? !cursor.program->linked_program()
                            : (admitted_site && admitted_site->target_identity &&
                                *admitted_site->target_identity == *request.target_identity &&
                                cursor.program->function_matches_owner(
                                    request.target_function, *request.target_identity));
                        if(boundary->instruction>=function.site_indices.size() ||
                            request.direct_site==UINT32_MAX || !resolved_target ||
                            function.site_indices[boundary->instruction]!=request.direct_site ||
                            *resolved_target!=request.target_function ||
                            !package_identity_matches){
                            error="typed managed-call request differs from its admitted direct site";
                            slot.job->frames_[current.slot_].phase=ComponentJobFrames::Phase::Failed;
                            auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);if(!kind)return {};return Step{{},*kind};
                        }
                        site=cursor.program->direct_sites()[request.direct_site].site;
                        CheckedOptimizedGeneration::ClosureMap::FunctionPlanFailure plan_failure;
                        const auto target_plan=slot.job->environment_candidate_map_
                            ? slot.job->environment_candidate_map_->function_plan(
                                *cursor.program,target_function,&plan_failure)
                            : cursor.program->function_plan(target_function,error);
                        if(!target_plan || !target_plan->target){
                            if (slot.job->environment_candidate_map_ &&
                                plan_failure.reason!=CheckedOptimizedGeneration::ClosureMap::FunctionPlanFailureReason::None) {
                                using FailureReason=CheckedOptimizedGeneration::ClosureMap::FunctionPlanFailureReason;
                                if(plan_failure.reason==FailureReason::CandidateQuota){
                                    error="typed managed-call target plan exceeds candidate quota (function="+
                                        std::to_string(plan_failure.function)+", requested="+
                                        std::to_string(plan_failure.requestedBytes)+", reserved="+
                                        std::to_string(plan_failure.reservedBytes)+", limit="+
                                        std::to_string(plan_failure.limitBytes)+")";
                                }else if(plan_failure.reason==FailureReason::Allocation){
                                    error="typed managed-call target plan allocation failed (function="+
                                        std::to_string(plan_failure.function)+")";
                                }else if(plan_failure.reason==FailureReason::Unauthorized){
                                    error="typed managed-call target plan is not authorized by its checked generation";
                                }else if(plan_failure.reason==FailureReason::WrongCandidate){
                                    error="typed managed-call target plan uses a different checked generation";
                                }else if(plan_failure.reason==FailureReason::FunctionOutOfRange){
                                    error="typed managed-call target function is outside its checked generation";
                                }else{
                                    error="typed managed-call target plan materialization failed (function="+
                                        std::to_string(plan_failure.function)+")";
                                }
                            }else if (error.empty()) {
                                error="typed managed-call request has no admitted target";
                            }
                            slot.job->frames_[current.slot_].phase=ComponentJobFrames::Phase::Failed;
                            auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);if(!kind)return {};return Step{{},*kind};
                        }
                    }else{
                        if(boundary->instruction>=function.site_indices.size() || function.site_indices[boundary->instruction]==UINT32_MAX){
                            error="managed-call boundary has no admitted direct site";
                            slot.job->frames_[current.slot_].phase=ComponentJobFrames::Phase::Failed;
                            auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);if(!kind)return {};return Step{{},*kind};
                        }
                        const auto direct_site=function.site_indices[boundary->instruction];
                        if(direct_site>=cursor.program->direct_sites().size() ||
                            cursor.program->direct_sites()[direct_site].resolved_target==UINT32_MAX){
                            if(error.empty())error="managed-call boundary has no published target";
                            slot.job->frames_[current.slot_].phase=ComponentJobFrames::Phase::Failed;
                            auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);if(!kind)return {};return Step{{},*kind};
                        }
                        site=cursor.program->direct_sites()[direct_site].site;
                        target_function=cursor.program->direct_sites()[direct_site].resolved_target;
                    }
                    try{
                        const auto target_plan=slot.job->environment_candidate_map_
                            ? slot.job->environment_candidate_map_->function_plan(*cursor.program,target_function)
                            : cursor.program->function_plan(target_function,error);
                        if(!target_plan || !target_plan->target ||
                            !slot.job->enter_admitted_call(current,site,target_plan->target,error)){
                            slot.job->frames_[current.slot_].phase=ComponentJobFrames::Phase::Failed;
                            auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);if(!kind)return {};return Step{{},*kind};
                        }
                    }catch(...){slot.job->frames_[current.slot_].phase=ComponentJobFrames::Phase::Failed;throw;}
                    continue;
                }
                if(boundary->action==ComponentJobFrames::Action::Return &&
                   !slot.job->frames_.empty()){
                    // Return is also an unwind boundary.  Cancellation already
                    // enters registered cleanup through the path above, but
                    // normal and early returns must do the same before a
                    // callee is completed or the root is retired.  Begin the
                    // authenticated cleanup cursor once; it saves the return
                    // continuation and resumes this same checked frame after
                    // every cleanup body settles.
                    auto& returning = slot.job->frames_.back();
                    if (returning.execution && returning.execution->cleanup_cursor) {
                        auto& cursor = *returning.execution;
                        auto& cleanup = *cursor.cleanup_cursor;
                        cleanup.saved_returned = true;
                        cleanup.saved_pending = *boundary;
                        cleanup.saved_failure.reset();
                        const auto identity = cleanup.site_identity;
                        const auto registration = cleanup.registration;
                        (void)slot.job->complete_cleanup(current, identity, registration, error);
                        if (!error.empty()) return {};
                        continue;
                    }
                    if(returning.execution && !returning.execution->cleanup.empty() &&
                       !returning.execution->cleanup_cursor){
                        if(!slot.job->begin_cleanup(current,error,returning.execution->cleanup.innermost_scope())){
                            returning.phase=ComponentJobFrames::Phase::Failed;
                            auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);
                            if(!kind)return {};
                            return Step{{},*kind};
                        }
                        continue;
                    }
                }
                if(boundary->action==ComponentJobFrames::Action::Return && slot.job->frames_.size()>1){
                    try{
                        if(slot.job->frames_[current.slot_].producer){
                            if(!slot.job->complete_producer(current,error) || !slot.job->pop(current,error)){
                                slot.job->frames_[current.slot_].phase=ComponentJobFrames::Phase::Failed;
                                auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);if(!kind)return {};return Step{{},*kind};
                            }
                            if(state_->cost_profile && current.slot_>0)state_->cost_profile->record_async_fused_completion();
                        }else if(!slot.job->finish_call(current,boundary->result,error)){
                            slot.job->frames_[current.slot_].phase=ComponentJobFrames::Phase::Failed;
                            auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);if(!kind)return {};return Step{{},*kind};
                        }
                    }catch(...){slot.job->frames_[current.slot_].phase=ComponentJobFrames::Phase::Failed;throw;}
                    continue;
                }
                if(boundary->action==ComponentJobFrames::Action::Return && coalesce_async_children_){
                    // Product roots do not need to return a second boundary
                    // merely to let the pump call finish(). Complete the
                    // producer and retire the slot in this same scheduler
                    // turn. Test schedulers keep the explicit Return boundary
                    // because it is part of their isolated API contract.
                    const auto completion=finish(id,error,true);
                    if(!completion)return {};
                    return Step{{},*completion,true};
                }
                if(boundary->action==ComponentJobFrames::Action::Effect){
                    const auto& cursor=*slot.job->frames_.back().execution;
                    const auto body_owner=cursor.body_owner;
                    if(!body_owner){error="effect boundary has no executable body";return {};}
                    const auto& instructions=body_owner->instructions;
                    if(boundary->instruction>=instructions.size())std::terminate();
                    const auto& op=instructions[boundary->instruction];
                    if(!cursor.plan){error="effect boundary has no pinned caller plan";return {};}
                    const auto& function=*cursor.plan;
                    if(op.opcode==VJ_CPP_OPCODE_MAKE_CLOSURE ||
                        ((op.opcode==VJ_CPP_OPCODE_LOAD_LOCAL || op.opcode==VJ_CPP_OPCODE_STORE_LOCAL) && function.shared_locals[op.local_slot])){
                        if(effects){
                            bool settled=false,retry=false;
                            if(!(*effects)(id,*boundary,error,settled,retry)){
                                if(retry){boundary->steps=consumed;return Step{boundary,ComponentTaskStore::FailureKind::None};}
                                if(settled)return Step{{},ComponentTaskStore::FailureKind::None};
                                if(!failed(slot))return {};
                                auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);
                                if(!kind)return {};
                                return Step{{},*kind};
                            }
                            if(settled)return Step{{},ComponentTaskStore::FailureKind::None};
                            continue;
                        }
                        const bool completed=op.opcode==VJ_CPP_OPCODE_MAKE_CLOSURE?slot.job->complete_closure(current,error):slot.job->complete_shared_local(current,error);
                        if(!completed){
                            // The completion owner may reject the producer and
                            // retire this slot while reporting the failure. Do
                            // not dereference the released frame a second time.
                            if(!slot.job)
                                return Step{{},ComponentTaskStore::FailureKind::Execution};
                            slot.job->frames_[current.slot_].phase=ComponentJobFrames::Phase::Failed;
                            auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);if(!kind)return {};return Step{{},*kind};
                        }
                        continue;
                    }
                    std::uint32_t target_function = op.target_function;
                    if (op.opcode == VJ_CPP_OPCODE_CALL_DIRECT) {
                        // A deferred linked body may retain its authenticated
                        // external symbol in the raw instruction until its
                        // call-site catalog is published. The catalog owns
                        // the one-time relocation; use it instead of treating
                        // the encoded symbol as a component-local index.
                        if (cursor.instruction < function.site_indices.size() &&
                            function.site_indices[cursor.instruction] != UINT32_MAX) {
                            const auto direct_slot = function.site_indices[cursor.instruction];
                            if (direct_slot < cursor.program->direct_sites().size()) {
                                const auto resolved = cursor.program->direct_sites()[direct_slot].resolved_target;
                                if (resolved != UINT32_MAX) target_function = resolved;
                            }
                        }
                        if (target_function >= cursor.program->functions().size()) {
                            error="direct call target is outside the admitted program (caller=" +
                                std::to_string(cursor.function) + ", instruction=" +
                                std::to_string(boundary->instruction) + ", target=" +
                                std::to_string(target_function) + ", functions=" +
                                std::to_string(cursor.program->functions().size()) + ")";
                        }
                    }
                    const auto target_certificate = cursor.program->body_certificate(target_function);
                    if(op.opcode==VJ_CPP_OPCODE_CALL_DIRECT && !target_certificate){
                        error="direct call target has no published semantic certificate";
                        slot.job->frames_[current.slot_].phase=ComponentJobFrames::Phase::Failed;
                        auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);
                        if(!kind)return {};
                        return Step{{},*kind};
                    }
                    if(op.opcode==VJ_CPP_OPCODE_CALL_DIRECT && target_certificate->asynchronous){
                        bool admitted=false;
                        bool fusion_candidate=false;
                        try{
                            if(cursor.instruction<function.site_indices.size() &&
                                function.site_indices[cursor.instruction]!=UINT32_MAX){
                                const auto& direct=cursor.program->direct_sites()[function.site_indices[cursor.instruction]];
                                fusion_candidate=direct.continuation_fusion_candidate;
                                if(!fusion_candidate && direct.site->receiver_){
                                    const auto& candidate_body=*body_owner;
                                    for(const auto& block:candidate_body.blocks){
                                        const auto block_end=block.first_instruction+block.instruction_count;
                                        if(cursor.instruction+1==block_end &&
                                            (block.terminator.kind==VJ_CPP_TERMINATOR_SUSPEND ||
                                             block.terminator.kind==VJ_CPP_TERMINATOR_RETURN) &&
                                            block.terminator.value==*direct.site->receiver_){
                                            fusion_candidate=true;break;
                                        }
                                    }
                                }
                            }
                            if(fusion_candidate){
                                CheckedOptimizedGeneration::ClosureMap::FunctionPlanFailure plan_failure;
                                const auto target_plan=slot.job->environment_candidate_map_
                                    ? slot.job->environment_candidate_map_->function_plan(
                                        *cursor.program,target_function,&plan_failure)
                                    : cursor.program->function_plan(target_function,error);
                                if (!target_plan || !target_plan->target) {
                                    if(slot.job->environment_candidate_map_ && plan_failure.reason!=
                                        CheckedOptimizedGeneration::ClosureMap::FunctionPlanFailureReason::None){
                                        using FailureReason=CheckedOptimizedGeneration::ClosureMap::FunctionPlanFailureReason;
                                        if(plan_failure.reason==FailureReason::CandidateQuota){
                                            error="async fused target plan exceeds candidate quota (function="+
                                                std::to_string(plan_failure.function)+", requested="+
                                                std::to_string(plan_failure.requestedBytes)+", reserved="+
                                                std::to_string(plan_failure.reservedBytes)+", limit="+
                                                std::to_string(plan_failure.limitBytes)+")";
                                        }else if(plan_failure.reason==FailureReason::Allocation){
                                            error="async fused target plan allocation failed (function="+
                                                std::to_string(plan_failure.function)+")";
                                        }else if(plan_failure.reason==FailureReason::Unauthorized){
                                            error="async fused target plan is not authorized by its checked generation";
                                        }else if(plan_failure.reason==FailureReason::WrongCandidate){
                                            error="async fused target plan uses a different checked generation";
                                        }else if(plan_failure.reason==FailureReason::FunctionOutOfRange){
                                            error="async fused target plan function is outside its checked generation";
                                        }else{
                                            error="async fused target plan materialization failed (function="+
                                                std::to_string(plan_failure.function)+")";
                                        }
                                    }else if (error.empty()) error = "async fused target has no admitted function plan";
                                    admitted = false;
                                } else {
                                    auto child=slot.job->enter_admitted_fused_async_call(current,
                                        cursor.program->direct_sites()[function.site_indices[cursor.instruction]].site,
                                        target_plan->target,
                                        state_->roots,error,nullptr,true);
                                    if(child){admitted=true;if(state_->cost_profile){state_->cost_profile->record_async_fused_entry();state_->cost_profile->record_async_fused_target(target_function);}}
                                }
                            }else{
                                auto child=reserve_slot(error);
                                if(child){
                                    SlotRollback rollback{*state_,child->slot_};
                                    if(prepare_slot(*child,*slot.job,current,error,nullptr,slot.job_generation) && commit_slot(*child,*slot.job,error)){
                                        rollback.armed=false;admitted=true;
                                        if(state_->cost_profile){state_->cost_profile->record_async_scheduler_child();state_->cost_profile->record_async_scheduler_target(target_function);}
                                        if(coalesce_async_children_ && !run_inline_child(*child,remaining,consumed,error,nullptr,yield_requested))return {};
                                    }
                                }
                            }
                        }catch(...){slot.job->frames_[current.slot_].phase=ComponentJobFrames::Phase::Failed;throw;}
                        if(!admitted){
                            if(error.empty()) error="async direct call admission failed";
                            slot.job->frames_[current.slot_].phase=ComponentJobFrames::Phase::Failed;
                            auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);if(!kind)return {};return Step{{},*kind};
                        }
                        continue;
                    }
                }
                if(boundary->action==ComponentJobFrames::Action::Effect && effects){
                    bool settled=false,retry=false;
                    if(!(*effects)(id,*boundary,error,settled,retry)){
                        if(retry){boundary->steps=consumed;return Step{boundary,ComponentTaskStore::FailureKind::None};}
                        // The effect owner may have rejected and settled the
                        // producer already. In that case it is allowed to
                        // release the slot before returning; do not inspect
                        // the retired frame or attempt a second settlement.
                        if(settled)return Step{{},ComponentTaskStore::FailureKind::None};
                        if(!failed(slot))return {};
                        auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);
                        if(!kind)return {};
                        return Step{{},*kind};
                    }
                    if(settled)return Step{{},ComponentTaskStore::FailureKind::None};
                    if(slot.phase==Phase::ParkedEffect){
                        boundary->steps=consumed;
                        return Step{boundary,ComponentTaskStore::FailureKind::None,false,{},false,true,
                            slot.external_effect_ticket};
                    }
                    continue;
                }
                if(boundary->action==ComponentJobFrames::Action::Await){
                    if(coalesce_ready_await_){
                        const auto ready=slot.job->complete_ready_await(current,error);
                        if(ready==ComponentJobFrames::ReadyAwait::Failed){
                            if(!failed(slot))return {};
                            auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);if(!kind)return {};return Step{{},*kind};
                        }
                        if(ready==ComponentJobFrames::ReadyAwait::Completed)continue;
                    }
                    ComponentCostProfile::Scope await_scope(state_->cost_profile,ComponentCostProfile::Phase::Await);
                    auto token=slot.job->issue_await(current,state_->notifications,error,{id.owner_,id.slot_,id.generation_});
                    if(!token){
                        if(!failed(slot))return {};
                        auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);if(!kind)return {};return Step{{},*kind};
                    }
                    slot.queue_class=QueueClass::PromiseMicrotask;
                    slot.external_completion_await=boundary->external_completion_await;
                    slot.wait=std::move(token);slot.phase=Phase::Waiting;
                    slot.await_suspended_at_valid=state_->cost_profile && state_->cost_profile->enabled() &&
                        slot.request_identity.has_value();
                    if(slot.await_suspended_at_valid)slot.await_suspended_at=std::chrono::steady_clock::now();
                    const bool cleanup_await=std::any_of(slot.job->frames_.begin(),slot.job->frames_.end(),[](const auto& frame){
                        return frame.execution && frame.execution->cleanup_cursor && frame.execution->cleanup_cursor->active;
                    });
                    if(slot.pending_cancellation && !cleanup_await){
                        if(!slot.job->cancel_await(current,error))return {};
                        slot.wait.reset();
                        slot.phase=Phase::Ready;
                        state_->enqueue(id.slot_);
                        boundary->action=ComponentJobFrames::Action::Continue;
                    }
                }else if(boundary->action==ComponentJobFrames::Action::Yield){
                    // A scheduler quantum is an implementation detail. Keep
                    // this synchronous activation ahead of nextTick and host
                    // jobs until it reaches a real suspension or returns.
                    slot.queue_class=QueueClass::CurrentStack;
                    slot.phase=Phase::Ready;state_->enqueue(id.slot_);
                }else if(boundary->action==ComponentJobFrames::Action::NextTick ||
                         boundary->action==ComponentJobFrames::Action::ExternalCallback){
                    const bool external_callback=boundary->action==ComponentJobFrames::Action::ExternalCallback;
                    const auto fail_enqueue=[&]() -> std::optional<Step> {
                        if(error.empty())error="event-loop callback admission failed";
                        slot.job->frames_[current.slot_].phase=ComponentJobFrames::Phase::Failed;
                        auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);
                        if(!kind)return {};
                        return Step{{},*kind};
                    };
                    if(!boundary->next_tick_callback || !boundary->next_tick_signature ||
                       !boundary->result)
                        return fail_enqueue();
                    auto plan=prepare_callable(*boundary->next_tick_callback,
                        boundary->next_tick_signature,error,true,slot.job_generation);
                    if(!plan || plan->asynchronous)return fail_enqueue();
                    const std::span<const std::span<const std::uint64_t>> no_arguments{};
                    auto callback=submit_root_impl(plan->function,no_arguments,
                        slot.job->tiers_owner_,slot.job->operations_owner_,plan->closure,
                        false,error,plan->prepared_closure,slot.job_generation,
                        external_callback?QueueClass::CurrentStack:QueueClass::NextTick,
                        false,boundary->next_tick_wait,false,external_callback);
                    if(!callback)return fail_enqueue();
                    if(boundary->next_tick_wait &&
                       (!callback->task.payload ||
                        !slot.job->complete_next_tick(current,callback->task,error)))
                        return fail_enqueue();
                    continue;
                }
                boundary->steps=consumed;
                return Step{boundary,ComponentTaskStore::FailureKind::None};
            }
            slot.queue_class=QueueClass::CurrentStack;
            slot.phase=Phase::Ready;state_->enqueue(id.slot_);
            return Step{ComponentJobFrames::Boundary{ComponentJobFrames::Action::Yield,slot.job->frames_.back().execution->instruction,{},consumed,slot.job->frames_.back().execution->function},ComponentTaskStore::FailureKind::None};
        }catch(const ComponentCandidateMemory::LimitExceeded& failure){
            const auto* request=slot.request_identity ? &*slot.request_identity : nullptr;
            std::uint32_t cursor_function=UINT32_MAX,cursor_block=UINT32_MAX,
                cursor_instruction=UINT32_MAX,cursor_opcode=UINT32_MAX;
            if(slot.job && !slot.job->frames_.empty()){
                const auto& frame=slot.job->frames_.back();
                if(frame.execution){
                    cursor_function=frame.execution->function;
                    cursor_block=frame.execution->block;
                    cursor_instruction=frame.execution->instruction;
                    const auto& body=frame.execution->body_owner;
                    if(body && cursor_instruction<body->instructions.size())
                        cursor_opcode=static_cast<std::uint32_t>(
                            body->instructions[cursor_instruction].opcode);
                }
            }
            std::fprintf(stderr,
                "[component-job-scheduler] candidate allocation budget exceeded request=%llu owner=%u slot=%zu generation=%llu requested=%zu reserved=%zu owner_reserved=%zu limit=%zu function=%u cursor_function=%u cursor_block=%u cursor_instruction=%u cursor_opcode=%u frames=%zu\n",
                static_cast<unsigned long long>(request ? request->request : 0),
                request ? request->owner : 0,
                id.slot_,
                static_cast<unsigned long long>(id.generation_),
                failure.requested_bytes(),failure.reserved_bytes(),failure.owner_reserved_bytes(),
                failure.limit_bytes(),failure.function_index(),cursor_function,cursor_block,
                cursor_instruction,cursor_opcode,slot.job ? slot.job->frames_.size() : 0);
            if(slot.job){for(auto& frame:slot.job->frames_)frame.phase=ComponentJobFrames::Phase::Failed;}
            auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::OutOfMemory,error);if(!kind)return {};return Step{{},*kind};
        }catch(const std::bad_alloc& failure){
            // Allocation failure can occur in scheduler-owned admission
            // (slot reservation, plan publication, or frame growth) before
            // the frame executor has a chance to mark its own phase Failed.
            // It is still a producer OOM and must settle through the same
            // typed task failure path; rethrowing here loses the failure kind
            // and leaves callers observing a generic execution failure.
            const auto* request=slot.request_identity ? &*slot.request_identity : nullptr;
            std::fprintf(stderr,
                "[component-job-scheduler] allocation failed: %s request=%llu owner=%u slot=%zu generation=%llu frames=%zu\n",
                failure.what(),
                static_cast<unsigned long long>(request ? request->request : 0),
                request ? request->owner : 0,
                id.slot_,
                static_cast<unsigned long long>(id.generation_),
                slot.job ? slot.job->frames_.size() : 0);
            if(slot.job){for(auto& frame:slot.job->frames_)frame.phase=ComponentJobFrames::Phase::Failed;}
            auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::OutOfMemory,error);if(!kind)return {};return Step{{},*kind};
        }catch(const std::exception& exception){
            if(!failed(slot))throw;auto kind=settle_exception(id.slot_,exception.what(),error);if(!kind)return {};return Step{{},*kind};
        }catch(...){
            if(!failed(slot))throw;auto kind=settle_exception(id.slot_,"unclassified execution failure",error);if(!kind)return {};return Step{{},*kind};
        }
    }
public:
    std::optional<Step> advance(Id id,std::uint64_t quantum,std::string& error){
        return advance_impl(id,quantum,error,nullptr);
    }
    std::optional<Step> advance_with_effect(Id id,std::uint64_t quantum,EffectHandler& effects,std::string& error,
        const std::atomic<bool>* yield_requested=nullptr){
        // The pump owns one effect handler for its whole run loop. Passing it
        // by reference keeps the scheduler boundary allocation-free across
        // every ready/await continuation; constructing a new std::function
        // for each continuation made the dispatch path pay an avoidable
        // callable wrapper cost.
        return advance_impl(id,quantum,error,&effects,false,yield_requested);
    }
    // Diagnostic ownership boundary for one pump turn. The caller may inspect
    // the admitted function while the slot is ready or running, but it must
    // not retain the result after the scheduler turn because completion can
    // retire the slot.
    std::uint32_t function_for_turn(Id id) const noexcept {
        if(id.owner_!=state_->identity.id() || id.slot_>=state_->slots.size())std::terminate();
        const auto& slot=state_->slots[id.slot_];
        if(slot.generation!=id.generation_ ||
            (slot.phase!=Phase::Ready && slot.phase!=Phase::Running) ||
            !slot.job || slot.job->frames_.empty() || !slot.job->frames_.back().execution)std::terminate();
        return slot.job->frames_.back().execution->function;
    }
    // Effect completion runs synchronously inside advance_with_effect. The
    // active frame has already authenticated and pinned its immutable body
    // and function plan, so reuse those exact owners instead of repeating
    // package-table lookups for every effect.
    std::shared_ptr<const CheckedComponentProgram::FunctionPlan> plan_for_turn(
        Id id, std::string& error) const {
        error.clear();
        if(id.owner_!=state_->identity.id() || id.slot_>=state_->slots.size()) {
            error="effect plan request has an invalid scheduler owner"; return {};
        }
        const auto& slot=state_->slots[id.slot_];
        if(slot.generation!=id.generation_ || slot.phase!=Phase::Running || !slot.job ||
            slot.job->frames_.empty() || !slot.job->frames_.back().execution) {
            error="effect plan request has no active execution"; return {};
        }
        const auto& execution=*slot.job->frames_.back().execution;
        if(!execution.program || execution.function>=execution.program->functions().size() ||
            !execution.plan || !execution.body_owner ||
            execution.plan->body_owner.get()!=execution.body_owner.get()) {
            error="effect plan request has no pinned function plan"; return {};
        }
        return execution.plan;
    }
    template<class Inspect>
    bool inspect_effect_in_turn(Id id,const ComponentJobFrames::Boundary& boundary,
        Inspect&& inspect,std::string& error){
        error.clear();
        if(!state_->enter(error,true) || !valid(id,Phase::Running,error))return false;
        auto& slot=state_->slots[id.slot_];
        if(!slot.job || slot.job->frames_.empty() || !slot.job->frames_.back().execution ||
            slot.job->frames_.back().execution->function!=boundary.function ||
            slot.job->frames_.back().execution->instruction!=boundary.instruction ||
            boundary.action!=ComponentJobFrames::Action::Effect){
            error="effect inspection requires the exact running scheduler boundary";return false;
        }
        return slot.job->inspect_effect(active(slot),std::forward<Inspect>(inspect),error);
    }
    // Complete the exact typed host/effect boundary owned by a running slot.
    // The callback receives the admitted instruction, immutable source body,
    // and a non-retainable value access. It cannot manufacture a legacy
    // activation or publish outside the scheduler job.
    template<class Complete>
    bool complete_effect(Id id,Complete&& complete,std::string& error,
        ComponentTaskStore::FailureKind* settled_failure=nullptr,bool in_turn=false){
        error.clear();
        if(settled_failure)*settled_failure=ComponentTaskStore::FailureKind::None;
        if(!state_->enter(error,in_turn) || !valid(id,Phase::Running,error))return false;
        std::optional<Busy> guard;
        if(!in_turn)guard.emplace(state_->busy);
        auto& slot=state_->slots[id.slot_];
        ComponentTaskStore::ScopeLease scope(*state_->tasks,slot.scope);
        try{
            if(slot.wait || !slot.job->complete_effect(active(slot),std::forward<Complete>(complete),error)){
                if(!failed(slot))return false;
                const std::string diagnostic=error;
                const auto settled=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);
                if(settled_failure && settled)*settled_failure=*settled;
                if(error.empty())error=diagnostic;
                return false;
            }
            return true;
        }catch(const std::bad_alloc&){
            if(!failed(slot))throw;
            const auto settled=settle_failure(id.slot_,ComponentTaskStore::FailureKind::OutOfMemory,error);
            if(settled_failure && settled)*settled_failure=*settled;return false;
        }catch(const std::exception& exception){
            if(!failed(slot))throw;
            const auto settled=settle_exception(id.slot_,exception.what(),error);
            if(settled_failure && settled)*settled_failure=*settled;return false;
        }catch(...){
            if(!failed(slot))throw;
            const auto settled=settle_exception(id.slot_,"scheduler effect completion failed",error);
            if(settled_failure && settled)*settled_failure=*settled;return false;
        }
    }
    template<class Complete>
    bool complete_effect_in_turn(Id id,Complete&& complete,std::string& error,
        ComponentTaskStore::FailureKind* settled_failure=nullptr){
        return complete_effect(id,std::forward<Complete>(complete),error,settled_failure,true);
    }
    bool complete_effect_with_failure_in_turn(Id id,ComponentTaskStore::Failure failure,
        std::string& error,ComponentTaskStore::FailureKind* settled_failure=nullptr){
        error.clear();
        if(settled_failure)*settled_failure=ComponentTaskStore::FailureKind::None;
        if(!state_->enter(error,true) || !valid(id,Phase::Running,error))return false;
        auto& slot=state_->slots[id.slot_];
        ComponentTaskStore::ScopeLease scope(*state_->tasks,slot.scope);
        const auto kind=failure.kind;
        if(!slot.job->complete_effect_with_failure(active(slot),std::move(failure),error)){
            if(!failed(slot))return false;
            const auto settled=settle_failure(id.slot_,kind,error);
            if(settled_failure && settled)*settled_failure=*settled;
            return false;
        }
        return true;
    }
    template<class Complete>
    bool resume_parked_effect(Id id,std::uint64_t ticket,Complete&& complete,std::string& error,
        ComponentTaskStore::FailureKind* settled_failure=nullptr){
        error.clear();
        if(settled_failure)*settled_failure=ComponentTaskStore::FailureKind::None;
        if(!state_->enter(error) || !valid(id,Phase::ParkedEffect,error))return false;
        auto& slot=state_->slots[id.slot_];
        if(!ticket || slot.external_effect_ticket!=ticket || !slot.job || slot.job->frames_.empty() ||
            !slot.job->frames_.back().execution ||
            slot.job->frames_.back().execution->function!=slot.external_effect_function ||
            slot.job->frames_.back().execution->instruction!=slot.external_effect_instruction){
            error="external effect resume requires its live ticket and exact parked continuation";return false;
        }
        slot.phase=Phase::Running;
        bool completed=false;
        try{
            completed=complete_effect(id,std::forward<Complete>(complete),error,settled_failure);
        }catch(...){
            if(slot.phase==Phase::Running)slot.phase=Phase::ParkedEffect;
            throw;
        }
        if(!completed){
            if(slot.phase==Phase::Running)slot.phase=Phase::ParkedEffect;
            else{
                slot.external_effect_ticket=0;
                slot.external_effect_function=UINT32_MAX;
                slot.external_effect_instruction=UINT32_MAX;
            }
            return false;
        }
        slot.external_effect_ticket=0;
        slot.external_effect_function=UINT32_MAX;
        slot.external_effect_instruction=UINT32_MAX;
        slot.phase=Phase::Ready;
        state_->enqueue(id.slot_);
        return true;
    }
    bool resume_parked_effect_with_failure(Id id,std::uint64_t ticket,
        ComponentTaskStore::Failure failure,std::string& error){
        error.clear();
        if(!state_->enter(error) || !valid(id,Phase::ParkedEffect,error))return false;
        auto& slot=state_->slots[id.slot_];
        if(!ticket || slot.external_effect_ticket!=ticket || !slot.job || slot.job->frames_.empty() ||
            !slot.job->frames_.back().execution ||
            slot.job->frames_.back().execution->function!=slot.external_effect_function ||
            slot.job->frames_.back().execution->instruction!=slot.external_effect_instruction){
            error="external effect failure requires its live ticket and exact parked continuation";return false;
        }
        slot.phase=Phase::Running;
        bool completed=false;
        try{
            completed=slot.job->complete_effect_with_failure(active(slot),std::move(failure),error);
        }catch(...){
            if(slot.phase==Phase::Running)slot.phase=Phase::ParkedEffect;
            throw;
        }
        if(!completed){
            if(slot.phase==Phase::Running)slot.phase=Phase::ParkedEffect;
            else{
                slot.external_effect_ticket=0;
                slot.external_effect_function=UINT32_MAX;
                slot.external_effect_instruction=UINT32_MAX;
            }
            return false;
        }
        slot.external_effect_ticket=0;
        slot.external_effect_function=UINT32_MAX;
        slot.external_effect_instruction=UINT32_MAX;
        slot.phase=Phase::Ready;
        state_->enqueue(id.slot_);
        return true;
    }
    // Built-in effect completions are scheduler-owned operations as well.  The
    // product coordinator must not reach through active() and call frame
    // methods directly: doing so would bypass slot authentication and could
    // leave a failed producer rooted after an exception.
    bool complete_global(Id id,std::string& error,bool in_turn=false){
        error.clear();if(!state_->enter(error,in_turn)||!valid(id,Phase::Running,error))return false;
        std::optional<Busy> guard;if(!in_turn)guard.emplace(state_->busy);auto& slot=state_->slots[id.slot_];
        try{
            if(!slot.job->complete_global_effect(active(slot),error)){
                if(!failed(slot))return false;
                (void)settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);
                return false;
            }
            return true;
        }catch(const std::bad_alloc&){
            if(!failed(slot))throw;
            (void)settle_failure(id.slot_,ComponentTaskStore::FailureKind::OutOfMemory,error);return false;
        }catch(const std::exception& exception){
            if(!failed(slot))throw;
            (void)settle_exception(id.slot_,exception.what(),error);return false;
        }catch(...){
            if(!failed(slot))throw;
            (void)settle_exception(id.slot_,"scheduler global completion failed",error);return false;
        }
    }
    bool complete_global_in_turn(Id id,std::string& error){return complete_global(id,error,true);}
    bool complete_closure(Id id,std::string& error,bool in_turn=false){
        error.clear();if(!state_->enter(error,in_turn)||!valid(id,Phase::Running,error))return false;
        std::optional<Busy> guard;if(!in_turn)guard.emplace(state_->busy);auto& slot=state_->slots[id.slot_];
        try{
            if(!slot.job->complete_closure(active(slot),error)){
                if(!failed(slot))return false;
                (void)settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);
                return false;
            }
            return true;
        }catch(const std::bad_alloc&){
            if(!failed(slot))throw;
            (void)settle_failure(id.slot_,ComponentTaskStore::FailureKind::OutOfMemory,error);return false;
        }catch(const std::exception& exception){
            if(!failed(slot))throw;
            (void)settle_exception(id.slot_,exception.what(),error);return false;
        }catch(...){
            if(!failed(slot))throw;
            (void)settle_exception(id.slot_,"scheduler closure completion failed",error);return false;
        }
    }
    bool complete_closure_in_turn(Id id,std::string& error){return complete_closure(id,error,true);}
    bool complete_shared_local(Id id,std::string& error,bool in_turn=false){
        error.clear();if(!state_->enter(error,in_turn)||!valid(id,Phase::Running,error))return false;
        std::optional<Busy> guard;if(!in_turn)guard.emplace(state_->busy);auto& slot=state_->slots[id.slot_];
        try{
            if(!slot.job->complete_shared_local(active(slot),error)){
                if(!failed(slot))return false;
                (void)settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);
                return false;
            }
            return true;
        }catch(const std::bad_alloc&){
            if(!failed(slot))throw;
            (void)settle_failure(id.slot_,ComponentTaskStore::FailureKind::OutOfMemory,error);return false;
        }catch(const std::exception& exception){
            if(!failed(slot))throw;
            (void)settle_exception(id.slot_,exception.what(),error);return false;
        }catch(...){
            if(!failed(slot))throw;
            (void)settle_exception(id.slot_,"scheduler shared-local completion failed",error);return false;
        }
    }
    bool complete_shared_local_in_turn(Id id,std::string& error){return complete_shared_local(id,error,true);}
    std::optional<ComponentJobFrames::KernelCompletion> complete_allocating_kernel(Id id,std::string& error,bool in_turn=false){
        error.clear();if(!state_->enter(error,in_turn)||!valid(id,Phase::Running,error))return {};
        std::optional<Busy> guard;if(!in_turn)guard.emplace(state_->busy);auto& slot=state_->slots[id.slot_];
        try{
            auto result=slot.job->complete_allocating_kernel(active(slot),error,!in_turn);
            if(result)return result;
            if(!failed(slot))return {};
            settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);
            return {};
        }catch(const std::bad_alloc&){
            if(!failed(slot))throw;
            settle_failure(id.slot_,ComponentTaskStore::FailureKind::OutOfMemory,error);return {};
        }catch(const std::exception& exception){
            if(!failed(slot))throw;
            settle_exception(id.slot_,exception.what(),error);return {};
        }catch(...){
            if(!failed(slot))throw;
            settle_exception(id.slot_,"scheduler allocating-kernel completion failed",error);return {};
        }
    }
    std::optional<ComponentJobFrames::KernelCompletion> complete_allocating_kernel_in_turn(Id id,std::string& error){
        return complete_allocating_kernel(id,error,true);
    }
    std::optional<ComponentTaskStore::FailureKind> finish(Id id,std::string& error,bool allow_busy=false){
        error.clear();if(!state_->enter(error,allow_busy)||!valid(id,Phase::Running,error))return {};
        std::optional<Busy> guard;if(!allow_busy)guard.emplace(state_->busy);
        auto& slot=state_->slots[id.slot_];
        if(!slot.job || !slot.root || !slot.job->returned_root(*slot.root,error))return {};
        const auto retire_scope_if_settled=[&](const ComponentTaskStore::Scope& scope) noexcept {
            if (!state_->inline_host || !scope) return;
            for (const auto& candidate : state_->slots) {
                if (candidate.scope == scope && candidate.phase != Phase::Free && candidate.phase != Phase::Retired)
                    return;
            }
            state_->inline_host->retire_scope(scope);
        };
        const auto retire_failed=[&](std::string_view reason,bool retirement_attempted=false) noexcept {
            // Retirement is the scheduler's ownership boundary.  A failed
            // frame pop must reject/cancel the producer before releasing the
            // slot; terminating the process here would turn a recoverable
            // execution error into a runtime-wide outage.
            error.clear();
            try { error.assign(reason); } catch (...) { }
            // A synchronous frame has no producer cancellation path.  If its
            // pop failed, keep the slot and frame owned by the scheduler so a
            // later cleanup/retirement turn can retry instead of releasing a
            // live frame with a still-pending cleanup region.
            if(slot.synchronous_result && slot.job && slot.root){
                std::string cleanup_error;
                if(!slot.job->cleanup_retirement_ready(*slot.root,cleanup_error))
                    return std::optional<ComponentTaskStore::FailureKind>{ComponentTaskStore::FailureKind::Execution};
                if(retirement_attempted)
                    return std::optional<ComponentTaskStore::FailureKind>{ComponentTaskStore::FailureKind::Execution};
            }
            bool producer_cancelled=true;
            if(!slot.synchronous_result && slot.job && slot.root){
                try {
                    std::string ignored;
                    producer_cancelled=slot.job->cancel_producer(*slot.root,ignored);
                    if(!producer_cancelled && !ignored.empty()){
                        try { error=std::move(ignored); } catch (...) { }
                    }
                } catch (...) { producer_cancelled=false; }
            }
            if(!producer_cancelled || (slot.job && !slot.job->reusable()))
                return std::optional<ComponentTaskStore::FailureKind>{ComponentTaskStore::FailureKind::Execution};
            state_->release(id.slot_);
            return std::optional<ComponentTaskStore::FailureKind>{ComponentTaskStore::FailureKind::Execution};
        };
        try{
            if(slot.synchronous_result){
                if(!slot.job->read_returned(*slot.root,slot.synchronous_shape,*slot.synchronous_result,error))
                    return retire_failed("synchronous job result validation failed");
                if(!slot.job->pop(*slot.root,error))return retire_failed("synchronous job frame retirement failed",true);
                const auto scope=slot.scope;
                slot.synchronous_result.reset();slot.synchronous_shape=UINT32_MAX;state_->release(id.slot_);
                retire_scope_if_settled(scope);
                return ComponentTaskStore::FailureKind::None;
            }
            if(!slot.job->complete_producer(*slot.root,error)){
                return retire_failed("asynchronous producer completion failed");
            }
            if(!slot.job->pop(*slot.root,error))return retire_failed("asynchronous job frame retirement failed",true);
            const auto scope=slot.scope;
            state_->release(id.slot_);
            retire_scope_if_settled(scope);
            return ComponentTaskStore::FailureKind::None;
        }catch(const std::bad_alloc&){
            if(!failed(slot))throw;return settle_failure(id.slot_,ComponentTaskStore::FailureKind::OutOfMemory,error);
        }catch(const std::exception& exception){
            if(!failed(slot))throw;return settle_exception(id.slot_,exception.what(),error);
        }catch(...){
            if(!failed(slot))throw;return settle_exception(id.slot_,"unclassified execution failure",error);
        }
    }
    bool cancel(Id id,std::string& error){
        error.clear();if(!state_->enter(error))return false;
        if(id.owner_!=state_->identity.id() || id.slot_>=state_->slots.size() ||
            state_->slots[id.slot_].generation!=id.generation_ ||
            (state_->slots[id.slot_].phase!=Phase::Ready && state_->slots[id.slot_].phase!=Phase::Running &&
             state_->slots[id.slot_].phase!=Phase::Waiting && state_->slots[id.slot_].phase!=Phase::ParkedEffect)){
            error="scheduler cancellation requires its ready, running or waiting job";return false;
        }
        Busy guard(state_->busy);
        auto& slot=state_->slots[id.slot_];
        const auto scope=slot.scope;
        // Cancellation is a transaction over every owner in the shared
        // scope.  Refuse before touching host/task/producer state if a job
        // has attached frames that this boundary cannot drain.  A single
        // root frame has an explicit cancel -> pop path below; deeper jobs
        // require joined cleanup execution first.
        bool defer_cancellation=false;
        for(const auto& candidate:state_->slots){
            if(candidate.scope!=scope || candidate.phase==Phase::Free || candidate.phase==Phase::Retired ||
               !candidate.job)continue;
            if(candidate.job->depth()>1){
                defer_cancellation=true;
            }
            if(std::any_of(candidate.job->frames_.begin(),candidate.job->frames_.end(),[](const auto& frame){
                    return frame.execution && !frame.execution->cleanup.empty();
                })){
                defer_cancellation=true;
            }
        }
        if(defer_cancellation){
            // A yielded synchronous root may only be deep because its child
            // call is still on the checked frame stack.  Retire those child
            // frames immediately when no cleanup body owns them; otherwise a
            // caller that cancels from an idle turn would leave a phantom
            // Ready slot queued for a later pump.
            bool unresolved_cleanup=false;
            for(auto& candidate:state_->slots){
                if(candidate.scope!=scope || candidate.phase==Phase::Free || candidate.phase==Phase::Retired ||
                   !candidate.job)continue;
                const bool has_cleanup=std::any_of(candidate.job->frames_.begin(),candidate.job->frames_.end(),[](const auto& frame){
                    return frame.execution && !frame.execution->cleanup.empty();
                });
                if(has_cleanup){unresolved_cleanup=true;continue;}
                while(candidate.job->depth()>1){
                    const auto child=active(candidate);
                    const auto& frame=candidate.job->frames_.back();
                    if(frame.producer){
                        if(!candidate.job->cancel_producer_child(child,error,true))return false;
                    }else if(frame.incoming){
                        if(!candidate.job->cancel_call(child,error,true))return false;
                    }else{
                        error="scheduler cancellation found an unowned child frame";return false;
                    }
                }
            }
            if(!unresolved_cleanup)defer_cancellation=false;
        }
        if(defer_cancellation){
            for(std::size_t index=0;index<state_->slots.size();++index){
                auto& candidate=state_->slots[index];
                if(candidate.scope!=scope || candidate.phase==Phase::Free || candidate.phase==Phase::Retired ||
                   !candidate.job || !candidate.root)continue;
                if(candidate.phase==Phase::Waiting){
                    const auto waiting_handle=active(candidate);
                    const bool cleanup_await=std::any_of(candidate.job->frames_.begin(),candidate.job->frames_.end(),[](const auto& frame){
                        return frame.execution && frame.execution->cleanup_cursor && frame.execution->cleanup_cursor->active;
                    });
                    // A cleanup body owns its Await until the host effect has
                    // reconciled. Cancelling that token here would strand the
                    // joined cleanup cursor and lose the side effect it must
                    // settle before the scope can retire.
                    if(!cleanup_await){
                        if(!candidate.job->cancel_await(waiting_handle,error))return false;
                        candidate.wait.reset();
                        candidate.phase=Phase::Ready;
                        state_->enqueue(index);
                    }
                }else if(candidate.phase!=Phase::Ready){
                    // An abort can race the owner turn after it has issued an
                    // effect but before the next boundary publishes Waiting.
                    // Pending cancellation must still have a queue entry;
                    // otherwise the cleanup cursor is never entered.
                    candidate.phase=Phase::Ready;
                    state_->enqueue(index);
                }
                candidate.pending_cancellation=true;
            }
            return true;
        }
        // Give every frame owner the first chance to enter its checked cleanup
        // unwind.  Cancelling the task store first can invalidate the await
        // that a cleanup region still needs, and would make the cancellation
        // path release a frame before its external effects are reconciled.
        // A non-empty cleanup stack therefore leaves the scope untouched and
        // returns the explicit scheduler error from cancel_producer.
        for(std::size_t index=0;index<state_->slots.size();++index){
            auto& candidate=state_->slots[index];
            if(candidate.scope!=scope || candidate.phase==Phase::Free || candidate.phase==Phase::Retired ||
               !candidate.job || !candidate.root)continue;
            if(candidate.synchronous_result){
                if(!candidate.job->cleanup_retirement_ready(*candidate.root,error))return false;
                continue;
            }
            if(!candidate.job->cleanup_cancellation_ready(*candidate.root,error))return false;
        }
        // These owners can still fail without a producer mutation. Run them
        // first so a host/task admission error leaves every frame retryable.
        if (state_->inline_host && !state_->inline_host->cancel_scope(scope,error)) return false;
        for(std::size_t index=0;index<state_->slots.size();++index){
            auto& candidate=state_->slots[index];
            if(candidate.scope!=scope || candidate.phase==Phase::Free || candidate.phase==Phase::Retired ||
               candidate.synchronous_result || !candidate.job || !candidate.root)continue;
            if(!candidate.job->cancel_producer(*candidate.root,error))return false;
        }
        // Only after every frame has entered cleanup and cancelled its own
        // unsettled root may the task store settle the shared cancellation
        // scope. Doing this earlier makes the frame-level producer appear
        // settled and prevents cleanup from running at all.
        if(!state_->tasks->cancel_execution(scope,error))return false;
        // Attached async roots share the same execution cancellation scope.
        // Their producer/waiter owners retire before any slot can be reused.
        for(std::size_t index=0;index<state_->slots.size();++index){
            auto& child=state_->slots[index];
            if(child.scope!=scope || child.phase==Phase::Free || child.phase==Phase::Retired)continue;
            if(child.job && child.root && !child.job->pop(*child.root,error))return false;
            if(child.job && !child.job->reusable()){error="cancelled attached frame remains owned for retirement";return false;}
            state_->release(index);
        }
        return true;
    }
    // Retire every root before the owning runtime is destroyed. Product
    // sessions use this after a terminal initialization or execution fault;
    // silently relying on the destructor would leave synchronous result
    // frames live and turn a recoverable failure into std::terminate().
    bool shutdown(std::string& error){
        error.clear();
        if(!state_->enter(error))return false;
        for(;;){
            std::optional<Id> pending;
            {
                Busy guard(state_->busy);
                for(std::size_t index=0;index<state_->slots.size();++index){
                    auto& slot=state_->slots[index];
                    if(slot.phase==Phase::Reserved){
                        // A live Reservation may outlast the scheduler. It has
                        // not published a job and therefore needs no task or
                        // producer cancellation; invalidate its generation so
                        // its later destructor becomes a harmless no-op.
                        state_->release(index);
                        continue;
                    }
                    if(slot.phase!=Phase::Free && slot.phase!=Phase::Retired){
                        pending=Id(state_->identity.id(),index,slot.generation);break;
                    }
                }
            }
            if(!pending)return true;
            if(!cancel(*pending,error))return false;
            {
                Busy guard(state_->busy);
                const auto& slot=state_->slots[pending->slot_];
                if(slot.generation==pending->generation_ &&
                   slot.phase!=Phase::Free && slot.phase!=Phase::Retired){
                    error="scheduler shutdown could not retire a cancelled root";
                    return false;
                }
            }
        }
    }

    class CollectionLease final {
        std::shared_ptr<State> owner_;
        std::vector<std::unique_ptr<ComponentJobFrames::CollectionLease>> jobs_;
    public:
        explicit CollectionLease(ComponentJobScheduler& scheduler):owner_(scheduler.state_){
            std::string error;if(!owner_->enter(error))throw std::logic_error(error);Busy guard(owner_->busy);
            jobs_.reserve(owner_->slots.size());
            for(auto& slot:owner_->slots){auto* job=slot.job?slot.job.get():slot.preparation?slot.preparation->child_.get():nullptr;
                if(job)jobs_.push_back(std::make_unique<ComponentJobFrames::CollectionLease>(*job));}
            owner_->collecting=true;
        }
        CollectionLease(const CollectionLease&)=delete;
        ~CollectionLease(){if(owner_->thread!=std::this_thread::get_id() || !owner_->collecting || owner_->busy || owner_->enumerating)std::terminate();jobs_.clear();owner_->collecting=false;}
    };
    RootSource root_source(const RootSource* next=nullptr)noexcept{return {next,state_.get(),enumerate};}
    static bool enumerate(const void* context,RootSink sink,void* sink_context,std::string& error){
        if(!context){error="scheduler root traversal requires its owner context";return false;}
        auto& owner=*const_cast<State*>(static_cast<const State*>(context));
        if(owner.thread!=std::this_thread::get_id() || !owner.collecting || owner.busy || owner.enumerating || !sink){error="scheduler root traversal requires its frozen idle owner";return false;}
        Busy guard(owner.enumerating);
        for(const auto& slot:owner.slots){
            if (slot.synchronous_result && slot.synchronous_result->size()==1) {
                const VjValue task{VJ_VALUE_TASK_HANDLE, owner.tasks->arena_id(),
                                   (*slot.synchronous_result)[0]};
                if (!sink(sink_context, std::span<const VjValue>(&task, 1), error)) return false;
            }
            const auto* job=slot.job?slot.job.get():slot.preparation?slot.preparation->child_.get():nullptr;
            if(job && !ComponentJobFrames::enumerate(job,sink,sink_context,error))return false;}
        return true;
    }
};
} // namespace vj::engine::cpp
