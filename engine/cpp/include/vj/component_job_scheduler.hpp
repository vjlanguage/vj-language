#pragma once
#include "vj/component_job_frames.hpp"
#include "vj/component_inline_host.hpp"
#include <deque>
namespace vj::engine::cpp {
// Thread-owned execution slots. Reservation precedes preparation; commit contains
// no allocation or callback. Await notification and execution share slot ownership.
class ComponentJobScheduler final {
public:
    class Id final {
        friend class ComponentJobScheduler;
        std::uint32_t owner_=0;std::size_t slot_=0;std::uint64_t generation_=0;
        Id(std::uint32_t owner,std::size_t slot,std::uint64_t generation):owner_(owner),slot_(slot),generation_(generation){}
    public:
        Id()=default;
        bool operator==(const Id&) const = default;
    };
    struct Step {
        std::optional<ComponentJobFrames::Boundary> boundary;
        ComponentTaskStore::FailureKind failure=ComponentTaskStore::FailureKind::None;
        bool finished=false;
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
    enum class Phase { Free, Reserved, Ready, Running, Waiting, Retired };
    struct Slot {
        std::uint64_t generation=1;Phase phase=Phase::Free;
        std::unique_ptr<ComponentJobFrames::AsyncPreparation> preparation;
        std::unique_ptr<ComponentJobFrames> job;
        std::optional<ComponentJobFrames::Handle> root;
        std::shared_ptr<std::vector<std::uint64_t>> synchronous_result;
        std::uint32_t synchronous_shape=UINT32_MAX;
        std::shared_ptr<ComponentReadyQueue::Token> wait;
        std::size_t older=SIZE_MAX,newer=SIZE_MAX;
        bool queued=false;
        bool deferred_effect=false;
        std::optional<ComponentTaskStore::FailureKind> pending_cleanup_failure;
        std::string pending_cleanup_diagnostic;
        std::optional<std::size_t> pending_cleanup_owner;
        bool pending_cancellation=false;
        ComponentTaskStore::Scope scope;
    };
    struct State {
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
        std::shared_ptr<ConstructionRoots> environment_roots;
        // Native admission facts are stable for the authenticated program and
        // bound product owners. Sharing this cache across request jobs avoids
        // repeating transitive eligibility proofs at every hot call site.
        std::shared_ptr<std::vector<std::uint8_t>> native_eligibility_cache;
        ComponentReadyQueue notifications;
        ComponentReadyQueue external_notifications;
        // Slot addresses are borrowed across child reservation and preparation.
        // A deque keeps those addresses stable while lazy growth appends a new
        // slot, unlike vector reallocation.
        std::deque<Slot> slots;std::vector<std::size_t> free;
        std::vector<std::unique_ptr<ComponentJobFrames>> reusable_jobs;
        // A single host-loop owner normally needs only a small working set of
        // empty jobs.  Retaining every historical activation made the cache a
        // process-lifetime heap for request peaks.  Keep a bounded small-job
        // cache and discard oversized arenas on retirement.
        static constexpr std::size_t reusable_job_limit=32;
        static constexpr std::size_t reusable_job_words_limit=16*1024;
        static constexpr std::size_t reusable_job_records_limit=256;
        std::size_t first=SIZE_MAX,last=SIZE_MAX,count=0,slot_limit,word_limit,segment_words;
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
             native_eligibility_cache(std::make_shared<std::vector<std::uint8_t>>(program->functions().size(),0)),
             slot_limit(limit),word_limit(words),segment_words(segment) {
            // Keep reuse bounded by a small thread-local working set. Retaining
            // one arena for every historical request would turn an activation
            // pool into an unbounded heap cache under sustained load.
            reusable_jobs.reserve(std::min(limit,reusable_job_limit));
        }
        bool enter(std::string& error,bool allow_busy=false)const{
            if(thread!=std::this_thread::get_id() || (!allow_busy && busy) || collecting || enumerating || stopped){error="job scheduler requires its idle execution thread";return false;}return true;
        }
        void enqueue(std::size_t index)noexcept{
            auto& slot=slots[index];
            if(slot.phase!=Phase::Ready || slot.queued || count>=slots.size())std::terminate();
            slot.older=last;slot.newer=SIZE_MAX;
            if(last==SIZE_MAX)first=index;else slots[last].newer=index;
            last=index;slot.queued=true;++count;
        }
        void unlink(std::size_t index)noexcept{
            auto& slot=slots[index];if(!slot.queued || slot.phase!=Phase::Ready || !count)std::terminate();
            if(slot.older==SIZE_MAX)first=slot.newer;else slots[slot.older].newer=slot.newer;
            if(slot.newer==SIZE_MAX)last=slot.older;else slots[slot.newer].older=slot.older;
            slot.older=slot.newer=SIZE_MAX;slot.queued=false;--count;
        }
        void release(std::size_t index)noexcept{
            auto& slot=slots[index];if(slot.queued)unlink(index);
            slot.wait.reset();slot.preparation.reset();slot.deferred_effect=false;
            slot.pending_cleanup_failure.reset();slot.pending_cleanup_diagnostic.clear();slot.pending_cleanup_owner.reset();slot.pending_cancellation=false;
            if(slot.job && slot.job->reusable() &&
                slot.job->retained_words()<=reusable_job_words_limit &&
                slot.job->retained_record_capacity()<=reusable_job_records_limit &&
                reusable_jobs.size()<reusable_jobs.capacity())
                reusable_jobs.push_back(std::move(slot.job));
            else slot.job.reset();
            slot.root.reset();slot.scope.reset();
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
        if(slot.synchronous_result){
            // A failed synchronous result may still own a live frame (for
            // example when checked cleanup could not be retired).  Preserve
            // that frame for the caller's retry/retirement turn; State::release
            // resets the job and would make ComponentJobFrames terminate.
            if(!slot.job || slot.job->reusable())state_->release(index);
            else if(error.empty())error="failed synchronous job frame remains owned for retirement";
            return kind;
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
        bool settled=false;
        if(kind==ComponentTaskStore::FailureKind::OutOfMemory){
            settled=slot.job->reject_failed_producer_out_of_memory(*slot.root,settlement_error);
        }else{
            std::string diagnostic=error;
            settled=slot.job->reject_failed_producer(*slot.root,std::move(diagnostic),settlement_error);
        }
        if(!settled)return {};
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
    bool run_inline_child(Id child,std::uint64_t& remaining,std::uint64_t& consumed,std::string& error,EffectHandler* effects,
        bool* completed=nullptr){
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
        state_->unlink(child.slot_);
        state_->slots[child.slot_].phase=Phase::Running;
        auto step=advance_impl(child,remaining,error,effects,true);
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
    std::optional<Id> reserve_slot(std::string& error){
        if(state_->free.empty() && state_->slots.size()>=state_->slot_limit){error="scheduler execution capacity exhausted";return {};}
        auto scope=state_->tasks->execution_scope(error);if(!scope)return {};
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
        auto& slot=state_->slots[index];slot.scope=std::move(scope);slot.phase=Phase::Reserved;
        return Id(state_->identity.id(),index,slot.generation);
    }
    std::unique_ptr<ComponentJobFrames> acquire_job(){
        if(!state_->reusable_jobs.empty()){
            auto job=std::move(state_->reusable_jobs.back());
            state_->reusable_jobs.pop_back();
            return job;
        }
        return std::make_unique<ComponentJobFrames>(state_->program->shapes(),state_->references,
            state_->word_limit,state_->segment_words,65536,state_->cost_profile,state_->native_eligibility_cache);
    }
    std::optional<RootSubmission> submit_root_impl(
        std::uint32_t function,
        std::span<const std::span<const std::uint64_t>> arguments,
        std::shared_ptr<const ComponentExecutionTiers> tiers,
        std::shared_ptr<ComponentJobOperations> operations,
        VjValue closure,
        bool asynchronous,
        std::string& error,
        std::shared_ptr<const ComponentEnvironmentStore::PreparedClosure> prepared_closure = {}){
        if(function>=state_->program->functions().size()){
            error="root submission function is outside its admitted program";return {};
        }
        if (!state_->program->ensure_function_plan(function,error)) return {};
        const auto& layout=*state_->program->functions()[function].executable;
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
        const auto id=reserve_slot(error);if(!id)return {};
        auto& slot=state_->slots[id->slot_];
        ComponentTaskStore::ScopeLease scope(*state_->tasks,slot.scope);
        bool retained=false;
        try{
            auto job=acquire_job();
            auto root=job->push(layout.frame,error);if(!root)throw std::runtime_error(error);
            for(const auto& parameter:layout.target->parameters())
                if(!job->publish(*root,parameter.destination,arguments[parameter.argument],error)){
                    error="root argument publication (function="+std::to_string(function)+
                        ", parameter="+std::to_string(parameter.argument)+
                        ", destination="+std::to_string(parameter.destination)+
                        ", words="+std::to_string(arguments[parameter.argument].size())+
                        "): "+error;
                    throw std::runtime_error(error);
                }
            if(!job->bind_execution_impl(*root,state_->program,function,error,std::move(tiers),closure.payload!=0))
                throw std::runtime_error(error);
            if(state_->module && !job->bind_module_state(state_->module,error))throw std::runtime_error(error);
            if(!job->bind_tasks(state_->tasks,error))throw std::runtime_error(error);
            if(!job->bind_roots(state_->roots,error))throw std::runtime_error(error);
            // Every job may create a closure during ordinary execution. The
            // environment owner is therefore a job-domain dependency, not a
            // special property of roots submitted with an existing closure.
            if(!state_->environments || !state_->environment_roots ||
                !job->bind_environments(state_->environments,state_->environment_roots,error))
                throw std::runtime_error(error);
            if(state_->inline_host && !job->bind_inline_host(state_->inline_host,error))
                throw std::runtime_error(error);
            if(operations && !job->bind_operations(std::move(operations),error))throw std::runtime_error(error);
            if(closure.payload){
                {ComponentJobFrames::Busy guard(job->busy_);
                    const bool installed = prepared_closure
                        ? job->install_prepared_captures_impl(*root,*state_->program,function,*prepared_closure,error)
                        : job->install_captures_impl(*root,*state_->program,function,closure,error);
                    if(!installed)
                        throw std::runtime_error(error);
                }
            }
            VjValue task{};std::shared_ptr<std::vector<std::uint64_t>> synchronous_result;
            if(asynchronous){
                const auto task_shape=state_->program->shapes()->graph().identity(layout.target->result_shape());
                if(!task_shape){error="root submission target has no canonical Task shape";throw std::runtime_error(error);}
                auto publication=state_->tasks->pending(*task_shape,error);
                if(!publication)throw std::runtime_error(error);
                struct PublicationGuard{ComponentTaskStore::Publication* publication;~PublicationGuard(){if(publication && publication->resolver){std::string detail;if(!publication->resolver->cancel(detail))std::terminate();}}} publication_guard{&*publication};
                task=publication->task;
                if(!job->bind_producer(*root,std::move(*publication),state_->roots,error))throw std::runtime_error(error);
                publication_guard.publication=nullptr;
            }else{
                const auto result_shape=state_->program->shapes()->graph().identity(layout.target->result_shape());
                if(!result_shape){error="synchronous root has no canonical result shape";throw std::runtime_error(error);}
                synchronous_result=std::make_shared<std::vector<std::uint64_t>>();
                slot.synchronous_result=synchronous_result;slot.synchronous_shape=*result_shape;
            }
            slot.root=*root;slot.job=std::move(job);slot.phase=Phase::Ready;state_->enqueue(id->slot_);
            retained=true;
            return RootSubmission{*id,task,std::move(synchronous_result)};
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
    bool prepare_slot(Id id,ComponentJobFrames& parent,const ComponentJobFrames::Handle& caller,std::string& error,const ComponentJobFrames::Invocation* resolved=nullptr){
        if(!valid(id,Phase::Reserved,error) || state_->slots[id.slot_].preparation || !parent.enter(error) ||
            parent.program_owner_.get()!=state_->program.get() || parent.references_.get()!=state_->references.get() ||
            parent.task_owner_.get()!=state_->tasks.get()){
            error="scheduler preparation requires its unused reservation and exact parent domains";return false;
        }
        auto preparation=parent.prepare_async_child_impl(caller,state_->roots,state_->word_limit,state_->segment_words,error,resolved);
        if(!preparation)return false;state_->slots[id.slot_].preparation=std::move(preparation);return true;
    }
    std::optional<Id> commit_slot(Id id,ComponentJobFrames& parent,std::string& error){
        if(!valid(id,Phase::Reserved,error))return {};
        auto& slot=state_->slots[id.slot_];auto* prepared=slot.preparation.get();
        if(!prepared || !parent.enter(error) || !parent.valid(prepared->caller_,error) || !prepared->child_->enter(error) ||
            parent.program_owner_.get()!=state_->program.get() || parent.references_.get()!=state_->references.get() ||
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
        auto& cursor=*record.execution;const auto& function=*cursor.program->functions()[cursor.function].executable;
        if(prepared->indirect_){
            if(cursor.instruction>=function.indirect_indices.size() || function.indirect_indices[cursor.instruction]==SIZE_MAX){
                error="prepared indirect async call lost its frozen site";return {};
            }
            const auto& admitted=cursor.program->indirect_sites()[function.indirect_indices[cursor.instruction]];
            if(admitted.site.get()!=prepared->site_.get()){error="prepared indirect async site differs";return {};}
            const auto* at=parent.range(*record.layout,admitted.function_value,error);if(!at)return {};
            bool same=false;parent.storage_.with_words(prepared->caller_.memory_,[&](auto words){
                const auto* flags=reinterpret_cast<const unsigned char*>(words.data()+2*record.layout->storage().component_words);
                same=parent.inline_value(*record.layout,words,admitted.function_value,error) && flags[admitted.function_value] &&
                    parent.shapes_->layouts()[at->shape].words==1 && words[at->offset]==prepared->callable_payload_;
            });
            if(!same){error="prepared indirect async callable changed";return {};}
        }else{
            if(cursor.instruction>=function.direct_indices.size() || function.direct_indices[cursor.instruction]==SIZE_MAX ||
                cursor.program->direct_sites()[function.direct_indices[cursor.instruction]].site.get()!=prepared->site_.get()){
                error="prepared async call lost its exact frozen site";return {};
            }
        }
        auto& child=*prepared->child_;
        if(!child.frames_[prepared->root_.slot_].producer || child.frames_[prepared->root_.slot_].producer->settled || !child.valid(prepared->root_,error) || child.frames_.size()!=1 ||
            !child.frames_[0].execution || child.frames_[0].execution->entered || child.frames_[0].execution->pending ||
            !state_->tasks->validate(prepared->site_->result_shape_,prepared->task_,error) ||
            state_->tasks->state(prepared->task_,error)!=ComponentTaskStore::State::Pending){
            if(error.empty())error="prepared producer is not its unstarted pending Task";return {};
        }
        const ValueRange* receiver=nullptr;
        if(prepared->site_->receiver_){receiver=parent.range(*record.layout,*prepared->site_->receiver_,error);
            const auto expected_result=prepared->site_->result_shape();
            const auto receiver_identity=receiver ? parent.shapes_->graph().identity(receiver->shape) : std::optional<std::uint32_t>{};
            const auto expected_identity=parent.shapes_->graph().identity(expected_result);
            if(!receiver || !receiver_identity || !expected_identity || receiver_identity!=expected_identity || parent.shapes_->layouts()[receiver->shape].words!=1){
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
        if(receiver)parent.storage_.with_words(prepared->caller_.memory_,[&](auto words){
            words[receiver->offset]=prepared->task_.payload;
            auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*record.layout->storage().component_words);
            flags[*prepared->site_->receiver_]=1;
        });
        ++cursor.instruction;cursor.pending.reset();++record.sequence;
        slot.root.emplace(prepared->root_);slot.job=std::move(prepared->child_);slot.preparation.reset();slot.phase=Phase::Ready;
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
        bool coalesce_async_children=false):coalesce_ready_await_(coalesce_ready_await),coalesce_async_children_(coalesce_async_children){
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
        if(!shutdown(error))std::terminate();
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
    std::optional<CallablePlan> prepare_callable(VjValue callable,std::uint32_t signature,std::string& error,bool in_turn=false){
        error.clear();if(!state_->enter(error,in_turn))return {};
        std::optional<Busy> guard;if(!in_turn)guard.emplace(state_->busy);
        if(!signature || state_->program->shapes()->graph().identity(signature-1)!=std::optional(signature) ||
            !state_->references->validate(state_->references->context.get(),*state_->program->shapes(),signature-1,callable,error)){
            if(error.empty())error="root callable has a foreign or noncanonical function shape";return {};
        }
        if(callable.tag!=VJ_VALUE_FUNCTION_ID || callable.auxiliary!=state_->references->value_arena){
            error="root callable is not a function value";return {};
        }
        CallablePlan plan{callable,signature,UINT32_MAX,{}, {}, false};
        if(ComponentEnvironmentStore::is_closure(callable.payload)){
            if(!state_->environments){error="root closure requires its environment owner";return {};}
            if(!state_->environments->borrow_closure(callable,[&](const auto& admitted,const auto&,auto& detail){
                if(!signature || !state_->program->shapes()->graph().structurally_equivalent(admitted.signature-1,signature-1)){detail="root closure signature differs from its admitted handler signature";return false;}
                plan.function=admitted.target;plan.closure=callable;return true;
            },error))return {};
            plan.prepared_closure = state_->environments->prepare_closure(callable,error);
            if (!plan.prepared_closure) return {};
        }else{
            if(callable.payload>=state_->program->functions().size()){
                error="root callable function id is outside its admitted program";return {};
            }
            plan.function=static_cast<std::uint32_t>(callable.payload);
        }
        if (!state_->program->ensure_function_plan(plan.function,error)) return {};
        plan.asynchronous=state_->program->functions()[plan.function].executable->target->asynchronous();
        return plan;
    }
    std::optional<RootSubmission> submit_callable(
        const CallablePlan& plan,
        std::span<const std::span<const std::uint64_t>> arguments,
        std::string& error,
        std::shared_ptr<const ComponentExecutionTiers> tiers={},
        std::shared_ptr<ComponentJobOperations> operations={}){
        error.clear();if(!state_->enter(error))return {};Busy guard(state_->busy);
        if (!state_->program->ensure_function_plan(plan.function,error)) return {};
        if(plan.function>=state_->program->functions().size() || !plan.signature ||
            !state_->program->functions()[plan.function].executable->target ||
            state_->program->functions()[plan.function].executable->target->asynchronous()!=plan.asynchronous){
            error="root callable plan is stale or differs from its admitted target";return {};
        }
        return submit_root_impl(plan.function,arguments,std::move(tiers),std::move(operations),plan.closure,plan.asynchronous,error,plan.prepared_closure);
    }
    std::optional<RootSubmission> submit_callable(
        VjValue callable,
        std::uint32_t signature,
        std::span<const std::span<const std::uint64_t>> arguments,
        std::string& error,
        std::shared_ptr<const ComponentExecutionTiers> tiers={},
        std::shared_ptr<ComponentJobOperations> operations={}){
        error.clear();if(!state_->enter(error))return {};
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
            if (!state_->program->ensure_function_plan(*target_function,error)) return {};
            const auto target=state_->program->function_plan(*target_function,error);
            if(!target)return {};
            return submit_root_impl(*target_function,arguments,std::move(tiers),std::move(operations),callable,target->target->asynchronous(),error);
        }
        if(callable.payload>=state_->program->functions().size()){
            error="root callable function id is outside its admitted program";return {};
        }
        const auto function=static_cast<std::uint32_t>(callable.payload);
        if (!state_->program->ensure_function_plan(function,error)) return {};
        const auto target=state_->program->function_plan(function,error);
        if(!target)return {};
        if(target->closure_code || target->signature!=signature){error="root callable function does not match its admitted handler signature";return {};}
        return submit_root_impl(function,arguments,std::move(tiers),std::move(operations),{},target->target->asynchronous(),error);
    }
    std::optional<Id> pop(std::string& error){
        error.clear();if(!state_->enter(error))return {};Busy guard(state_->busy);if(!state_->count)return {};
        const auto index=state_->first;const auto id=Id(state_->identity.id(),index,state_->slots[index].generation);
        state_->unlink(index);state_->slots[index].phase=Phase::Running;return id;
    }
    std::optional<std::size_t> pump_notifications(std::string& error){
        error.clear();if(!state_->enter(error))return {};Busy guard(state_->busy);std::size_t admitted=0;
        while(auto token=state_->notifications.pop(error)){
            const auto route=token->route();
            if(route.domain!=state_->identity.id() || route.slot>=state_->slots.size())continue;
            auto& slot=state_->slots[route.slot];
            if(slot.generation!=route.generation || slot.phase!=Phase::Waiting || slot.wait.get()!=token.get())continue;
            slot.phase=Phase::Ready;state_->enqueue(route.slot);++admitted;
        }
        return admitted;
    }
    std::shared_ptr<ComponentReadyQueue::Token> watch_external_task(VjValue task,std::string& error){
        error.clear();if(!state_->enter(error))return {};
        auto token=state_->external_notifications.token(error);
        if(!token || !state_->tasks->watch(task,token,error))return {};
        return token;
    }
    std::shared_ptr<ComponentReadyQueue::Token> pop_external_notification(std::string& error){
        error.clear();if(!state_->enter(error))return {};
        return state_->external_notifications.pop(error);
    }
private:
    std::optional<Step> advance_impl(Id id,std::uint64_t quantum,std::string& error,EffectHandler* effects,bool allow_busy=false){
        error.clear();if(!state_->enter(error,allow_busy)||!valid(id,Phase::Running,error))return {};
        if(!quantum){error="scheduler execution requires a positive quantum";return {};}
        std::optional<Busy> guard;if(!allow_busy)guard.emplace(state_->busy);
        auto& slot=state_->slots[id.slot_];
        ComponentTaskStore::ScopeLease scope(*state_->tasks,slot.scope);
        try{
            if(slot.deferred_effect){
                const auto& execution=slot.job->frames_.back().execution;
                if(!execution || !execution->pending || execution->pending->action!=ComponentJobFrames::Action::Effect)
                    std::terminate();
                auto boundary=*execution->pending;boundary.steps=0;
                slot.deferred_effect=false;
                return Step{boundary,ComponentTaskStore::FailureKind::None};
            }
            if(slot.wait){
                ComponentCostProfile::Scope await_scope(state_->cost_profile,ComponentCostProfile::Phase::Await);
                if(!slot.job->complete_await(active(slot),slot.wait,error)){
                    if(!failed(slot))return {};
                    auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);if(!kind)return {};return Step{{},*kind};
                }
                slot.wait.reset();
            }
            std::uint64_t remaining=quantum,consumed=0;
            while(remaining){
                if(slot.pending_cancellation && !slot.job->frames_.empty()){
                    const auto current=active(slot);
                    auto& current_frame=slot.job->frames_[current.slot_];
                    const bool cleanup_owned_child = current_frame.incoming &&
                        current_frame.incoming->parent.slot_ < slot.job->frames_.size() &&
                        slot.job->frames_[current_frame.incoming->parent.slot_].execution &&
                        slot.job->frames_[current_frame.incoming->parent.slot_].execution->cleanup_cursor;
                    if(current_frame.execution && !current_frame.execution->cleanup.empty() &&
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
                        if(state_->inline_host && !state_->inline_host->cancel_scope(slot.scope,error))return {};
                        if(!slot.job->cancel_producer(*slot.root,error))return {};
                        if(!state_->tasks->cancel_execution(slot.scope,error))return {};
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
                        // A cleanup body has an active child frame. Let the
                        // ordinary call/return machinery retire it before
                        // re-entering the owner cleanup cursor.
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
                ComponentCostProfile::Scope frame_scope(state_->cost_profile,ComponentCostProfile::Phase::Boundary,frame_function);
                auto boundary=slot.job->advance(current,remaining,error);
                if(!boundary){
                    if(!failed(slot))return {};
                    auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);if(!kind)return {};return Step{{},*kind};
                }
                if(boundary->steps>remaining)std::terminate();
                remaining-=boundary->steps;consumed+=boundary->steps;
                if(boundary->action==ComponentJobFrames::Action::Continue)continue;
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
                                        selected->site,selected->target,state_->roots,error,&*selected);
                                    if(fused){admitted=true;if(state_->cost_profile){state_->cost_profile->record_async_fused_entry();state_->cost_profile->record_async_fused_target(selected->function);}}
                                }else{
                                    auto child=reserve_slot(error);
                                    if(child){
                                        SlotRollback rollback{*state_,child->slot_};
                                        if(prepare_slot(*child,*slot.job,current,error,&*selected) && commit_slot(*child,*slot.job,error)){
                                            rollback.armed=false;admitted=true;
                                            if(state_->cost_profile){state_->cost_profile->record_async_scheduler_child();state_->cost_profile->record_async_scheduler_target(selected->function);}
                                            if(coalesce_async_children_ && !run_inline_child(*child,remaining,consumed,error,effects))return {};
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
                    const auto& function=*cursor.program->functions()[cursor.function].executable;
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
                        if(boundary->instruction>=function.direct_indices.size() ||
                            request.direct_site==UINT32_MAX || !resolved_target ||
                            function.direct_indices[boundary->instruction]!=request.direct_site ||
                            *resolved_target!=request.target_function ||
                            !package_identity_matches){
                            error="typed managed-call request differs from its admitted direct site";
                            slot.job->frames_[current.slot_].phase=ComponentJobFrames::Phase::Failed;
                            auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);if(!kind)return {};return Step{{},*kind};
                        }
                        site=cursor.program->direct_sites()[request.direct_site].site;
                        if(target_function>=cursor.program->functions().size() ||
                            !cursor.program->ensure_function_plan(target_function,error) ||
                            !cursor.program->functions()[target_function].executable->target){
                            // Preserve the owning admission/lowering error.
                            // The generic message is only a fallback; replacing
                            // the real cause makes source-owner failures look
                            // like scheduler defects and prevents root-cause
                            // diagnosis at the boundary that rejected them.
                            if(error.empty()) error="typed managed-call request has no admitted target";
                            slot.job->frames_[current.slot_].phase=ComponentJobFrames::Phase::Failed;
                            auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);if(!kind)return {};return Step{{},*kind};
                        }
                    }else{
                        if(boundary->instruction>=function.direct_indices.size() || function.direct_indices[boundary->instruction]==SIZE_MAX){
                            error="managed-call boundary has no admitted direct site";
                            slot.job->frames_[current.slot_].phase=ComponentJobFrames::Phase::Failed;
                            auto kind=settle_failure(id.slot_,ComponentTaskStore::FailureKind::Execution,error);if(!kind)return {};return Step{{},*kind};
                        }
                        const auto direct_site=function.direct_indices[boundary->instruction];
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
                        if(target_function>=cursor.program->functions().size() ||
                            !cursor.program->ensure_function_plan(target_function,error) ||
                            !slot.job->enter_admitted_call(current,site,
                            cursor.program->functions()[target_function].executable->target,error)){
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
                    if(returning.execution && !returning.execution->cleanup.empty() &&
                       !returning.execution->cleanup_cursor){
                        if(!slot.job->begin_cleanup(current,error)){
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
                    const auto& function=*cursor.program->functions()[cursor.function].executable;
                    if(op.opcode==VJ_CPP_OPCODE_MAKE_CLOSURE ||
                        ((op.opcode==VJ_CPP_OPCODE_LOAD_LOCAL || op.opcode==VJ_CPP_OPCODE_STORE_LOCAL) && function.shared_locals[op.local_slot])){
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
                        if (cursor.instruction < function.direct_indices.size() &&
                            function.direct_indices[cursor.instruction] != SIZE_MAX) {
                            const auto direct_slot = function.direct_indices[cursor.instruction];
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
                            if(cursor.instruction<function.direct_indices.size() &&
                                function.direct_indices[cursor.instruction]!=SIZE_MAX){
                                const auto& direct=cursor.program->direct_sites()[function.direct_indices[cursor.instruction]];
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
                                if (!cursor.program->ensure_function_plan(target_function, error) ||
                                    !cursor.program->functions()[target_function].executable ||
                                    !cursor.program->functions()[target_function].executable->target) {
                                    if (error.empty()) error = "async fused target has no admitted function plan";
                                    admitted = false;
                                } else {
                                    auto child=slot.job->enter_admitted_fused_async_call(current,
                                        cursor.program->direct_sites()[function.direct_indices[cursor.instruction]].site,
                                        cursor.program->functions()[target_function].executable->target,
                                        state_->roots,error);
                                    if(child){admitted=true;if(state_->cost_profile){state_->cost_profile->record_async_fused_entry();state_->cost_profile->record_async_fused_target(target_function);}}
                                }
                            }else{
                                auto child=reserve_slot(error);
                                if(child){
                                    SlotRollback rollback{*state_,child->slot_};
                                    if(prepare_slot(*child,*slot.job,current,error) && commit_slot(*child,*slot.job,error)){
                                        rollback.armed=false;admitted=true;
                                        if(state_->cost_profile){state_->cost_profile->record_async_scheduler_child();state_->cost_profile->record_async_scheduler_target(target_function);}
                                        if(coalesce_async_children_ && !run_inline_child(*child,remaining,consumed,error,effects))return {};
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
                    slot.wait=std::move(token);slot.phase=Phase::Waiting;
                    const auto& awaiting_execution=*slot.job->frames_[current.slot_].execution;
                    if(slot.pending_cancellation &&
                       !(awaiting_execution.cleanup_cursor && awaiting_execution.cleanup_cursor->active)){
                        if(!slot.job->cancel_await(current,error))return {};
                        slot.wait.reset();
                        slot.phase=Phase::Ready;
                        state_->enqueue(id.slot_);
                        boundary->action=ComponentJobFrames::Action::Continue;
                    }
                }else if(boundary->action==ComponentJobFrames::Action::Yield){
                    slot.phase=Phase::Ready;state_->enqueue(id.slot_);
                }
                boundary->steps=consumed;
                return Step{boundary,ComponentTaskStore::FailureKind::None};
            }
            slot.phase=Phase::Ready;state_->enqueue(id.slot_);
            return Step{ComponentJobFrames::Boundary{ComponentJobFrames::Action::Yield,slot.job->frames_.back().execution->instruction,{},consumed,slot.job->frames_.back().execution->function},ComponentTaskStore::FailureKind::None};
        }catch(const std::bad_alloc&){
            // Allocation failure can occur in scheduler-owned admission
            // (slot reservation, plan publication, or frame growth) before
            // the frame executor has a chance to mark its own phase Failed.
            // It is still a producer OOM and must settle through the same
            // typed task failure path; rethrowing here loses the failure kind
            // and leaves callers observing a generic execution failure.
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
    std::optional<Step> advance_with_effect(Id id,std::uint64_t quantum,EffectHandler& effects,std::string& error){
        // The pump owns one effect handler for its whole run loop. Passing it
        // by reference keeps the scheduler boundary allocation-free across
        // every ready/await continuation; constructing a new std::function
        // for each continuation made the dispatch path pay an avoidable
        // callable wrapper cost.
        return advance_impl(id,quantum,error,&effects);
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
    std::shared_ptr<const CheckedFunctionTables> body_for_turn(
        Id id, std::string& error) const {
        error.clear();
        if(id.owner_!=state_->identity.id() || id.slot_>=state_->slots.size()) {
            error="effect body request has an invalid scheduler owner"; return {};
        }
        const auto& slot=state_->slots[id.slot_];
        if(slot.generation!=id.generation_ || slot.phase!=Phase::Running || !slot.job ||
            slot.job->frames_.empty() || !slot.job->frames_.back().execution) {
            error="effect body request has no active execution"; return {};
        }
        const auto& execution=*slot.job->frames_.back().execution;
        if(!execution.body_owner) {
            error="effect body request has no pinned executable body"; return {};
        }
        return execution.body_owner;
    }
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
            !execution.program->functions()[execution.function].executable) {
            error="effect plan request has no pinned function plan"; return {};
        }
        return execution.program->functions()[execution.function].executable;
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
            (state_->slots[id.slot_].phase!=Phase::Ready && state_->slots[id.slot_].phase!=Phase::Running && state_->slots[id.slot_].phase!=Phase::Waiting)){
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
                    const auto& waiting_frame=candidate.job->frames_[waiting_handle.slot_];
                    const bool cleanup_await=waiting_frame.execution && waiting_frame.execution->cleanup_cursor &&
                        waiting_frame.execution->cleanup_cursor->active;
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
                    const auto& slot=state_->slots[index];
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
