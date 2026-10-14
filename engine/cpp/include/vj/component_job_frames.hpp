#pragma once
#include "vj/component_job_storage.hpp"
#include "vj/component_native_callable.hpp"
#include "vj/component_frame_layout.hpp"
#include "vj/component_reference_owner.hpp"
#include "vj/component_transfer.hpp"
#include "vj/component_call_site.hpp"
#include "vj/checked_component_program.hpp"
#include "vj/component_execution_tiers.hpp"
#include "vj/component_value_access.hpp"
#include "vj/component_job_operations.hpp"
#include "vj/component_module_state.hpp"
#include "vj/component_environment_store.hpp"
#include "vj/component_task_store.hpp"
#include "vj/component_inline_host.hpp"
#include "vj/component_cost_profile.hpp"
#include <exception>
#include "vj/component_value_walk.hpp"
#include "vj/root_source.hpp"
#include <algorithm>
#include <array>
#include <functional>
#include <unordered_map>
#include <unordered_set>
#include <deque>
namespace vj::engine::cpp {
// Typed job owner for scheduler frames, capture transfer, and result escape.
// ComponentJobScheduler owns these frames for every admitted product job; no
// legacy execution frame or scalar backend is part of this ownership model.
class ComponentJobFrames final {
    friend class ComponentJobScheduler;
public:
    enum class Action { Yield, Effect, ManagedCall, IndirectCall, Await, Return, Continue };
    enum class KernelCompletion { Completed, NeedsCollection };
    enum class ReadyAwait { Pending, Completed, Failed };
    class AsyncPreparation;
    struct ManagedCallRequest {
        std::uint32_t direct_site=UINT32_MAX;
        std::uint32_t target_function=UINT32_MAX;
        std::optional<CheckedFunctionId> target_identity;
    };
    struct Boundary {
        Action action;std::uint32_t instruction;std::optional<std::uint32_t> result;
        std::uint64_t steps;std::uint32_t function=UINT32_MAX;
        std::optional<ManagedCallRequest> managed_call;
    };
    class Handle final {
        friend class ComponentJobFrames;
        friend class ComponentJobScheduler;
        ComponentJobStorage::Handle memory_;
        ComponentJobStorage* storage_;
        std::size_t slot_;
        Handle(ComponentJobStorage::Handle memory,ComponentJobStorage* storage,std::size_t slot):memory_(memory),storage_(storage),slot_(slot){}
    public:
        Handle(const Handle&)=default;
        Handle& operator=(const Handle&)=default;
    };
private:
    enum class Phase { Running, Calling, Failed };
    struct Incoming { Handle parent;std::shared_ptr<const ComponentCallSite> site;std::shared_ptr<const ComponentCallTarget> target;std::uint64_t epoch; };
    struct Waiting {
        VjValue task;std::shared_ptr<ComponentReadyQueue::Token> notification;
        // The suspension site is authenticated once before the notification
        // is published.  Resumption consumes this immutable descriptor rather
        // than rediscovering the body terminator and resume operation through
        // the generic function tables on every completion.
        std::uint32_t await_value=UINT32_MAX;
        std::uint32_t resume_block=UINT32_MAX;
        std::uint32_t resume_instruction=UINT32_MAX;
        std::uint32_t result_value=UINT32_MAX;
        std::uint32_t result_type=VJ_CPP_SCALAR_VOID;
        std::uint32_t result_type_index=0;
        Waiting(VjValue value,std::shared_ptr<ComponentReadyQueue::Token> token,
            std::uint32_t await,std::uint32_t resume,std::uint32_t instruction,
            std::uint32_t result,std::uint32_t type,std::uint32_t type_index)
            :task(value),notification(std::move(token)),await_value(await),resume_block(resume),
             resume_instruction(instruction),result_value(result),result_type(type),result_type_index(type_index){}
        Waiting(const Waiting&)=delete;
        Waiting(Waiting&&)=default;
        ~Waiting(){if(notification){std::string error;if(!notification->cancel(error))std::terminate();}}
    };
    struct Producer {
        Handle frame;VjValue task;std::unique_ptr<ComponentTaskStore::Resolver> resolver;
        std::shared_ptr<ConstructionRoots> roots;std::uint32_t completion_shape;bool settled=false;
        Producer(Handle root,ComponentTaskStore::Publication publication,std::shared_ptr<ConstructionRoots> domain,std::uint32_t shape)
            :frame(root),task(publication.task),resolver(std::move(publication.resolver)),roots(std::move(domain)),completion_shape(shape){}
        Producer(const Producer&)=delete;
        Producer(Producer&&)=default;
        ~Producer(){if(resolver && !settled){std::string error;if(!resolver->cancel(error))std::terminate();}}
    };
    struct Execution {
        const CheckedComponentProgram* program;std::uint32_t function,block;
        std::uint32_t predecessor=UINT32_MAX,instruction=0;bool entered=false,returned=false;
        bool tier_decided=false,use_native=false,use_jit=false,use_optimized=false,use_trace=false;
        std::shared_ptr<const ComponentTracePlan> trace_plan;
        std::optional<Boundary> pending;
        bool allocation_retry=false;
        std::optional<Waiting> waiting;
        // Stable package identity for this activation. The local index remains
        // an execution-image lookup, while the identity authenticates its
        // package owner across frame and tier transitions.
        std::optional<CheckedFunctionId> identity;
        // The body is immutable after the first authenticated entry. Pin it
        // to this activation so scheduler turns do not repeat package-owner
        // lookup across effects or awaits.
        std::shared_ptr<const CheckedFunctionTables> body_owner;
        // The function plan is immutable after admission. Pin it to the
        // activation so each scheduler turn does not repeat the plan gate.
        std::shared_ptr<const CheckedComponentProgram::FunctionPlan> plan;
        // The package/function identity is authenticated once for this
        // immutable activation. Await continuations revisit the same frame;
        // retaining the proof avoids turning every resume into admission.
        mutable bool identity_authenticated=false;
    };
    struct Record {
        ComponentJobStorage::Handle memory;ComponentJobStorage* storage=nullptr;std::shared_ptr<const ComponentFrameLayout> layout;
        Phase phase=Phase::Running;std::uint64_t sequence=0,pending=0;std::optional<Incoming> incoming;std::optional<Execution> execution;
        std::optional<Producer> producer;
    };
    struct NativeActivation {
        std::shared_ptr<const ComponentFrameLayout> layout;
        std::vector<std::uint64_t> words;
        std::unique_ptr<ComponentValueAccess> access;
        std::uint8_t initialization_tag=1;
        bool active=false;
    };
    struct NativeActivationScope final {
        NativeActivation& activation;
        explicit NativeActivationScope(NativeActivation& value):activation(value){activation.active=true;}
        ~NativeActivationScope(){activation.active=false;}
        NativeActivationScope(const NativeActivationScope&)=delete;
        NativeActivationScope& operator=(const NativeActivationScope&)=delete;
    };
    // Context for a synchronous machine activation. Only operation plans
    // already admitted as nonallocating may use this context. Active native
    // activations are enumerated as collector roots, so reference-bearing
    // results may publish through the typed frame; allocation and suspension
    // still return to the managed boundary. This is the shared call ABI for
    // machine calls, rather than a per-opcode fast path.
    struct NativeMachineContext {
        ComponentValueAccess* access = nullptr;
        ComponentJobOperations* operations = nullptr;
        ComponentInlineHost* inline_host = nullptr;
        const CheckedFunctionTables* body = nullptr;
        const CheckedComponentProgram::FunctionLayout* layout = nullptr;
        std::string* error = nullptr;
        std::exception_ptr* exception = nullptr;
        std::uint32_t function = UINT32_MAX;
        ComponentJobFrames* owner = nullptr;
        std::uint64_t* remaining = nullptr;

        static bool admitted(const NativeMachineContext& context,
            const ComponentOperationPlan* operation) noexcept {
            if (!operation || !context.layout || !context.body ||
                operation->instruction() >= context.layout->operations.size() ||
                operation->instruction() >= context.body->instructions.size()) return false;
            return &context.layout->operations[operation->instruction()] == operation;
        }

        static ComponentNativeHelperStatus synchronous(void* opaque,
            const ComponentOperationPlan* operation) noexcept {
            auto& context = *static_cast<NativeMachineContext*>(opaque);
            try {
                if (!admitted(context, operation)) {
                    *context.error = "machine operation is outside its admitted function";
                    return ComponentNativeHelperStatus::Rejected;
                }
                if (!context.operations) return ComponentNativeHelperStatus::Handoff;
                if (operation->nonallocating() &&
                    !context.operations->result_contains_references(*operation))
                    return context.operations->execute(*operation, *context.access, *context.error)
                        ? ComponentNativeHelperStatus::Success
                        : ComponentNativeHelperStatus::Rejected;
                // Reference-bearing or allocating operations return to the
                // managed frame before publication.
                return ComponentNativeHelperStatus::Handoff;
            } catch (...) {
                if (context.exception) *context.exception = std::current_exception();
                return ComponentNativeHelperStatus::Exception;
            }
        }

        static ComponentNativeHelperStatus host(void* opaque,
            const ComponentOperationPlan* operation) noexcept {
            auto& context = *static_cast<NativeMachineContext*>(opaque);
            try {
                if (!admitted(context, operation)) {
                    *context.error = "machine host operation is outside its admitted function";
                    return ComponentNativeHelperStatus::Rejected;
                }
                if (context.operations && operation->nonallocating() &&
                    !context.operations->result_contains_references(*operation)) {
                    if (context.operations->execute(*operation, *context.access, *context.error))
                        return ComponentNativeHelperStatus::Success;
                    return ComponentNativeHelperStatus::Rejected;
                }
                return ComponentNativeHelperStatus::Handoff;
            } catch (...) {
                if (context.exception) *context.exception = std::current_exception();
                return ComponentNativeHelperStatus::Exception;
            }
        }

        static ComponentNativeHelperStatus direct(void* opaque,
            std::uint32_t instruction, std::uint32_t target) noexcept {
            auto& context = *static_cast<NativeMachineContext*>(opaque);
            try {
                if (!context.owner || !context.body || !context.layout ||
                    !context.remaining || instruction >= context.body->instructions.size())
                    return ComponentNativeHelperStatus::Handoff;
                const auto nested = context.owner->run_native_linear_body_call(
                    *context.access, *context.body, *context.layout,
                    instruction, target, *context.remaining, *context.error);
                if (!nested) {
                    context.error->clear();
                    return ComponentNativeHelperStatus::Handoff;
                }
                return *nested ? ComponentNativeHelperStatus::Success
                                : ComponentNativeHelperStatus::Rejected;
            } catch (...) {
                if (context.exception) *context.exception = std::current_exception();
                return ComponentNativeHelperStatus::Exception;
            }
        }
    };
    const std::thread::id thread_=std::this_thread::get_id();
    std::shared_ptr<const CheckedValueLayouts> shapes_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::shared_ptr<const CheckedComponentProgram> program_owner_;
    std::shared_ptr<const ComponentExecutionTiers> tiers_owner_;
    std::shared_ptr<ComponentJobOperations> operations_owner_;
    ComponentInlineHost* inline_host_=nullptr;
    ComponentCostProfile* cost_profile_=nullptr;
    std::shared_ptr<ComponentModuleState> module_owner_;
    std::shared_ptr<ComponentEnvironmentStore> environment_owner_;
    std::shared_ptr<ConstructionRoots> environment_roots_;
    std::shared_ptr<ComponentTaskStore> task_owner_;
    std::shared_ptr<ConstructionRoots> roots_owner_;
    ComponentJobStorage storage_;
    // Suspended asynchronous continuations have a separate bounded arena.
    // They can outlive the synchronous request activation that created them;
    // sharing one arena made pending Tasks consume the caller's stack budget
    // and forced an avoidable scheduler-child fallback under load.
    ComponentJobStorage continuation_storage_;
    const std::size_t frame_limit_;
    // Cached admission facts for the native tier.  These are immutable after
    // the pre-start host/module bindings are installed; rebuilding the call
    // graph at every CALL_DIRECT would turn a static proof into runtime work.
    // Eligibility is a property of the authenticated program and its bound
    // host/module owners, not of one request activation. Share the immutable
    // decision cache across reusable jobs so a hot call site is not forced to
    // rebuild the same transitive native proof for every request.
    std::shared_ptr<std::vector<std::uint8_t>> native_direct_eligibility_cache_;
    // Reusable activation storage for certificate-admitted synchronous calls.
    // It is indexed by nested native depth and is never visible to the
    // scheduler or collector while the native call is running.
    // Deque growth preserves the address of every existing activation while
    // nested native calls acquire deeper slots. NativeActivationScope keeps a
    // reference across those nested calls, so vector reallocation is unsafe.
    std::deque<NativeActivation> native_activations_;
    // Frame records are borrowed by ComponentValueAccess while a native
    // direct call pushes a nested frame. A vector reallocation invalidates the
    // caller's layout reference and causes use-after-reallocation in the
    // nested return path. Deque growth keeps existing records stable while
    // preserving indexed handles and deepest-frame pop semantics.
    std::deque<Record> frames_;
    std::vector<std::uint64_t> traversal_;
    bool busy_=false,collecting_=false,enumerating_=false;
    struct Busy { bool& flag;explicit Busy(bool& value):flag(value){flag=true;}~Busy(){flag=false;} };
    bool enter(std::string& error)const{
        if(thread_!=std::this_thread::get_id() || busy_ || collecting_ || enumerating_){error="typed job frame operation requires its idle owner thread";return false;}return true;
    }
    bool valid(const Handle& handle,std::string& error)const{
        if(handle.slot_>=frames_.size() || !handle.storage_ ||
            frames_[handle.slot_].storage!=handle.storage_ ||
            !handle.storage_->contains(handle.memory_)){
            error="typed job frame handle is stale or foreign";return false;
        }
        return true;
    }
    bool validate_execution_identity(const Execution& execution,std::string& error) const {
        error.clear();
        if (execution.identity_authenticated) return true;
        if (!execution.program) return true;
        const auto expected = execution.program->function_owner(execution.function);
        if (expected && execution.identity) {
            const auto package_owner = execution.program->package_unit_contains(*execution.identity);
            if (package_owner && !*package_owner) {
                error = "job execution identity is outside its authenticated package unit";
                return false;
            }
        }
        if (!expected) {
            execution.identity_authenticated=true;
            return true;
        }
        const auto& layout_owner = execution.program->function_owner(execution.function);
        if (!expected || !layout_owner || !execution.identity || *expected != *execution.identity ||
            *layout_owner != *execution.identity) {
            error = "job execution identity differs from its authenticated package owner";
            return false;
        }
        execution.identity_authenticated=true;
        return true;
    }
    const ValueRange* range(const ComponentFrameLayout& layout,std::uint32_t value,std::string& error)const{
        if(value>=layout.ranges().values.size() || layout.ranges().values[value].shape==UINT32_MAX){error="typed job value has no admitted range";return nullptr;}
        return &layout.ranges().values[value];
    }
    bool inline_value(const ComponentFrameLayout& layout,std::span<const std::uint64_t> words,
        std::uint32_t value,std::string& error)const{
        const auto binding=layout.binding_index(value);
        if(binding!=UINT32_MAX && words[layout.storage().binding_offset+binding]){
            error="shared local requires its canonical cell owner";return false;
        }
        return true;
    }
    NativeActivation& acquire_native_activation(const std::shared_ptr<const ComponentFrameLayout>& layout,
        std::size_t depth,bool generation_tags=true){
        if(native_activations_.size()<=depth)native_activations_.resize(depth+1);
        auto& activation=native_activations_[depth];
        if(activation.layout.get()!=layout.get()){
            activation.layout=layout;
            activation.words.resize(layout->storage().total_words);
            activation.initialization_tag=1;
            const auto& dimensions=layout->storage();
            auto* flags=reinterpret_cast<unsigned char*>(activation.words.data()+2*dimensions.component_words);
            activation.access=std::unique_ptr<ComponentValueAccess>(new ComponentValueAccess(
                layout,references_,
                std::span<std::uint64_t>(activation.words).first(dimensions.component_words),
                std::span<std::uint64_t>(activation.words).subspan(dimensions.component_words,dimensions.component_words),
                std::span<std::uint8_t>(flags,dimensions.values),
                std::span<std::uint8_t>(flags+dimensions.values,dimensions.values),
                std::span<std::uint64_t>(activation.words).subspan(
                    2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),
                {},
                std::span<const std::uint64_t>(activation.words).subspan(
                    dimensions.binding_offset,dimensions.binding_words),activation.initialization_tag));
            std::fill_n(flags,2*dimensions.values,0);
        }else if(activation.words.size()!=layout->storage().total_words){
            activation.words.resize(layout->storage().total_words);
            activation.initialization_tag=1;
            const auto& dimensions=layout->storage();
            auto* flags=reinterpret_cast<unsigned char*>(activation.words.data()+2*dimensions.component_words);
            activation.access=std::unique_ptr<ComponentValueAccess>(new ComponentValueAccess(
                layout,references_,
                std::span<std::uint64_t>(activation.words).first(dimensions.component_words),
                std::span<std::uint64_t>(activation.words).subspan(dimensions.component_words,dimensions.component_words),
                std::span<std::uint8_t>(flags,dimensions.values),
                std::span<std::uint8_t>(flags+dimensions.values,dimensions.values),
                std::span<std::uint64_t>(activation.words).subspan(
                    2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),
                {},
                std::span<const std::uint64_t>(activation.words).subspan(
                    dimensions.binding_offset,dimensions.binding_words),activation.initialization_tag));
            std::fill_n(flags,2*dimensions.values,0);
        } else if (generation_tags) {
            ++activation.initialization_tag;
            if(activation.initialization_tag==0){
                activation.initialization_tag=1;
                const auto& dimensions=layout->storage();
                auto* flags=reinterpret_cast<unsigned char*>(activation.words.data()+2*dimensions.component_words);
                std::fill_n(flags,2*dimensions.values,0);
            }
            activation.access->set_initialization_tag(activation.initialization_tag);
        } else {
            activation.initialization_tag=1;
            activation.access->set_initialization_tag(1);
            const auto& dimensions=layout->storage();
            auto* flags=reinterpret_cast<unsigned char*>(activation.words.data()+2*dimensions.component_words);
            std::fill_n(flags,2*dimensions.values,0);
        }
        const auto& dimensions=layout->storage();
        std::fill_n(activation.words.begin()+dimensions.binding_offset,dimensions.binding_words,0);
        return activation;
    }
    VjValue reference(IRTypeKind kind,std::uint64_t payload)const noexcept{
        if(kind==IR_TYPE_TASK)return {VJ_VALUE_TASK_HANDLE,references_->task_arena,payload};
        if(kind==IR_TYPE_FUNCTION)return {VJ_VALUE_FUNCTION_ID,references_->value_arena,payload};
        return {VJ_VALUE_HEAP_HANDLE,references_->value_arena,payload};
    }
    bool live_roots(const Record& record,const RootLiveSet*& live,std::string& error)const{
        live=nullptr;if(!record.execution || record.phase==Phase::Failed)return true;
        const auto& cursor=*record.execution;
        // An activation pins its immutable function plan at binding (or on
        // its first advance). Root enumeration must consume that same owner;
        // re-entering function_plan() here made every collection and await
        // resume pay the publication gate again. Keep the gate only as a
        // defensive fallback for records created before plan pinning.
        const auto function_owner = cursor.plan
            ? cursor.plan
            : cursor.program->function_plan(cursor.function,error);
        if(!function_owner)return false;
        const auto& function=*function_owner;
        const auto* root_map=cursor.program->root_liveness(cursor.function,error);
        if(!root_map)return false;
        if(cursor.block>=function.block_indices.size()){error="job root cursor block is outside its admitted map";return false;}
        const auto index=function.block_indices[cursor.block];
        if(index>=root_map->blocks.size()){error="job root cursor has no admitted block map";return false;}
        const auto& roots=root_map->blocks[index];
        if(!cursor.entered){
            const auto incoming=std::find_if(roots.incoming.begin(),roots.incoming.end(),
                [&](const auto& candidate){return candidate.predecessor==cursor.predecessor;});
            if(incoming!=roots.incoming.end())live=&incoming->roots;
            else if(cursor.predecessor==UINT32_MAX && !roots.before.empty())live=&roots.before.front();
            else {error="job root cursor has no admitted incoming edge";return false;}
        }else{
            const auto body_owner=cursor.program->executable_body(cursor.function);
            if(!body_owner){error="job root cursor has no executable body";return false;}
            const auto& block=body_owner->blocks[index];
            if(cursor.instruction<block.first_instruction || cursor.instruction-block.first_instruction>=roots.before.size()){error="job root cursor instruction is outside its admitted map";return false;}
            live=&roots.before[cursor.instruction-block.first_instruction];
        }
        if(live->size()!=record.layout->storage().values){error="job root map width differs from its frame";return false;}return true;
    }
    bool prune_roots(std::string& error){
        // Validate every cursor before changing any visible initialization state.
        for(const auto& record:frames_){const RootLiveSet* live;if(!live_roots(record,live,error))return false;}
        for(const auto& record:frames_){const RootLiveSet* live;if(!live_roots(record,live,error))std::terminate();if(!live)continue;
            if(!record.storage)std::terminate();
            record.storage->with_words(record.memory,[&](auto words){auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*record.layout->storage().component_words);
                for(std::size_t value=0;value<live->size();++value)if(!(*live)[value]){
                    // A stale root map must never clear a managed reference.
                    // Scalar slots can be pruned precisely; reference-bearing
                    // slots remain conservatively rooted until their frame is
                    // retired. This is the same safety boundary used by
                    // mature moving collectors when a precise map is absent.
                    const auto& range=record.layout->ranges().values[value];
                    if(range.shape==UINT32_MAX || !shapes_->layouts()[range.shape].contains_references){
                        flags[value]=0;
                    }
                }
            });
        }return true;
    }
public:
    class CollectionLease final {
        ComponentJobFrames& owner_;
    public:
        explicit CollectionLease(ComponentJobFrames& owner):owner_(owner){
            if(owner_.thread_!=std::this_thread::get_id() || owner_.busy_ || owner_.collecting_ || owner_.enumerating_)
                throw std::logic_error("typed job collection requires its idle owner thread");
            {Busy guard(owner_.busy_);std::string error;if(!owner_.prune_roots(error))throw std::logic_error(error);}
            owner_.collecting_=true;
        }
        CollectionLease(const CollectionLease&)=delete;
        CollectionLease& operator=(const CollectionLease&)=delete;
        ~CollectionLease(){
            if(owner_.thread_!=std::this_thread::get_id() || !owner_.collecting_ || owner_.busy_ || owner_.enumerating_)std::terminate();
            owner_.collecting_=false;
        }
    };
    ComponentJobFrames(std::shared_ptr<const CheckedValueLayouts> shapes,
        std::shared_ptr<const ComponentReferenceOwner> references,std::size_t word_limit,
        std::size_t segment_words,std::size_t frame_limit=65536,ComponentCostProfile* cost_profile=nullptr,
        std::shared_ptr<std::vector<std::uint8_t>> native_eligibility_cache={})
        :shapes_(std::move(shapes)),references_(std::move(references)),cost_profile_(cost_profile),storage_(word_limit,segment_words,frame_limit),continuation_storage_(word_limit,segment_words,frame_limit),frame_limit_(frame_limit),
         native_direct_eligibility_cache_(std::move(native_eligibility_cache)){
        if(!shapes_ || !references_ || !references_->value_arena || !references_->task_arena || !references_->context || !references_->validate)
            throw std::invalid_argument("typed job frames require retained shape and reference owners");
        if(!native_direct_eligibility_cache_)
            native_direct_eligibility_cache_=std::make_shared<std::vector<std::uint8_t>>();
        // Keep frame metadata lazy. The limit is a safety ceiling, not the
        // normal activation depth; reserving it for every reusable job made
        // the scheduler retain tens of thousands of unused records per job.
    }
    ComponentJobFrames(const ComponentJobFrames&)=delete;
    ComponentJobFrames& operator=(const ComponentJobFrames&)=delete;
    ~ComponentJobFrames(){if(thread_!=std::this_thread::get_id() || busy_ || collecting_ || enumerating_)std::terminate();}
    std::size_t depth()const{if(thread_!=std::this_thread::get_id())throw std::logic_error("typed job depth requires its owner thread");return frames_.size();}
    std::size_t retained_words()const {
        if(thread_!=std::this_thread::get_id())return SIZE_MAX;
        return storage_.retained_words()+continuation_storage_.retained_words();
    }
    std::size_t retained_record_capacity()const {
        if(thread_!=std::this_thread::get_id())return SIZE_MAX;
        return storage_.retained_record_capacity()+continuation_storage_.retained_record_capacity();
    }
    // A scheduler may retain an empty job owner for the next activation. Its
    // shape/storage arenas and immutable domain bindings are reusable once all
    // frame records have been retired; no task or execution state remains.
    bool reusable() const noexcept {
        return thread_==std::this_thread::get_id() && !busy_ && !collecting_ &&
            !enumerating_ && frames_.empty();
    }
private:
    std::optional<Handle> push_impl(std::shared_ptr<const ComponentFrameLayout> layout,std::string& error,
        bool overflow=false,bool continuation=false){
        if(!layout || layout->owner().get()!=shapes_.get() || frames_.size()==frame_limit_){error="typed job frame requires its admitted layout and available depth";return {};}
        traversal_.resize(std::max(traversal_.size(),layout->storage().traversal_words));
        auto& arena=continuation?continuation_storage_:storage_;
        auto memory=overflow ? arena.push_overflow(layout->storage().total_words)
                             : arena.push(layout->storage().total_words);
        if(!memory){error="typed job frame storage capacity exhausted";return {};}
        arena.with_words(*memory,[&](auto words){
            // Arena blocks may be recycled after a completed activation. The
            // initialization bitmap is the semantic guard, but stale raw
            // component words can still expose an old managed handle during
            // partial publication. Clear the payload at the activation
            // boundary so every frame starts from a deterministic state.
            std::fill_n(words.begin(),2*layout->storage().component_words,0);
            auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*layout->storage().component_words);
            std::fill_n(flags,2*layout->storage().values,0);
            std::fill_n(words.begin()+layout->storage().binding_offset,layout->storage().binding_words,0);
        });
        frames_.push_back({*memory,&arena,std::move(layout),Phase::Running,0,0,{},{}});return Handle(*memory,&arena,frames_.size()-1);
    }
    void retire(const Handle& handle){if(handle.slot_+1!=frames_.size() || !handle.storage_->pop(handle.memory_))std::terminate();frames_.pop_back();}
public:
    std::optional<Handle> push(std::shared_ptr<const ComponentFrameLayout> layout,std::string& error){
        error.clear();if(!enter(error))return {};Busy guard(busy_);
        if(!frames_.empty() && (frames_.back().phase!=Phase::Running || frames_.back().execution)){error="job growth requires a running deepest frame";return {};}
        return push_impl(std::move(layout),error);
    }
    bool pop(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        if(frames_[handle.slot_].incoming || frames_[handle.slot_].phase==Phase::Calling){error="linked call frames require completion or cancellation";return false;}
        if(handle.slot_+1!=frames_.size()){error="typed job retirement requires its deepest frame";return false;}
        if(handle.slot_==0 && frames_[handle.slot_].producer && !frames_[handle.slot_].producer->settled){if(!frames_[handle.slot_].producer->resolver->cancel(error))return false;frames_[handle.slot_].producer->settled=true;}
        if(!handle.storage_->pop(handle.memory_)){error="typed job frame retirement requires the deepest frame";return false;}
        frames_.pop_back();return true;
    }
    // Cancel a scheduler-owned root without pretending that execution returned
    // or failed. The producer Task is settled exactly once before the frame
    // storage is released by the scheduler.
    bool cancel_producer(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error)||handle.slot_!=0 || frames_.empty())return false;
        Busy guard(busy_);
        auto& producer=frames_[handle.slot_].producer;
        if(!producer || producer->settled){error="job cancellation requires its unsettled root producer";return false;}
        if(!producer->resolver->cancel(error))return false;
        producer->settled=true;
        for(auto& frame:frames_){frame.phase=Phase::Failed;if(frame.execution)frame.execution->waiting.reset();}
        return true;
    }
    bool publish(const Handle& handle,std::uint32_t value,std::span<const std::uint64_t> input,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        if(frames_[handle.slot_].phase!=Phase::Running || frames_[handle.slot_].execution){error="publication requires a running frame";return false;}
        const auto& layout=*frames_[handle.slot_].layout;const auto* at=range(layout,value,error);if(!at)return false;
        const auto count=shapes_->layouts()[at->shape].words;if(input.size()!=count){error="typed job publication differs from its admitted shape";return false;}
        bool accepted=false;
        handle.storage_->with_words(handle.memory_,[&](auto words){
            if(!inline_value(layout,words,value,error))return;
            auto staged=words.subspan(layout.storage().component_words,count);std::copy(input.begin(),input.end(),staged.begin());
            std::copy(staged.begin(),staged.end(),words.begin()+at->offset);
            auto* initialized=reinterpret_cast<unsigned char*>(words.data()+2*layout.storage().component_words);initialized[value]=1;accepted=true;
        });return accepted;
    }
private:
    bool shape_compatible(std::uint32_t left,std::uint32_t right,unsigned depth=0) const noexcept {
        if(left==right)return true;
        if(depth>32 || left==UINT32_MAX || right==UINT32_MAX || left>=shapes_->graph().nodes().size() || right>=shapes_->graph().nodes().size())return false;
        const auto& a=shapes_->graph().nodes()[left];const auto& b=shapes_->graph().nodes()[right];
        if(a.kind!=b.kind || a.children.size()!=b.children.size())return false;
        if(a.children.empty())return true;
        for(std::size_t i=0;i<a.children.size();++i)
            if(!shape_compatible(a.children[i],b.children[i],depth+1))return false;
        return true;
    }
    template<class Mapping> bool transfer_impl(const Handle& destination,ComponentJobFrames& source_owner,const Handle& source,std::size_t count,Mapping mapping,std::string& error){
        const auto& target=*frames_[destination.slot_].layout;const auto& origin=*source_owner.frames_[source.slot_].layout;
        if(count>target.storage().values){error="typed job transfer exceeds its destination table";return false;}
        bool accepted=false;
        const auto stage_and_publish=[&](auto output,auto input){
            auto* initialized=reinterpret_cast<unsigned char*>(output.data()+2*target.storage().component_words);
            auto* marked=initialized+target.storage().values;std::fill_n(marked,target.storage().values,0);
            const auto* written=reinterpret_cast<const unsigned char*>(input.data()+2*origin.storage().component_words);
            for(std::size_t i=0;i<count;++i){const auto item=mapping(i);
                const auto* to=range(target,item.destination,error);const auto* from=range(origin,item.source,error);
                if(!to||!from || !inline_value(target,output,item.destination,error) || !source_owner.inline_value(origin,input,item.source,error))return;
                if(marked[item.destination] || !written[item.source] || !shape_compatible(to->shape, from->shape)){
                    error="typed job transfer requires unique destinations and initialized matching shapes";return;
                }
                marked[item.destination]=1;const auto words_count=shapes_->layouts()[from->shape].words;
                // A return/argument boundary is a GC root publication point.
                // Do not treat a copied reference word as ownership proof:
                // validate every edge while the source frame is still live,
                // before the child can be retired or collection can run.
                if(shapes_->layouts()[from->shape].contains_references &&
                    !walk_component_value(*shapes_,from->shape,
                        input.subspan(from->offset,words_count),{},true,source_owner.traversal_,
                        [&](std::uint32_t shape,IRTypeKind kind,std::uint64_t payload){
                            return source_owner.references_->validate(
                                source_owner.references_->context.get(),*shapes_,shape,
                                source_owner.reference(kind,payload),error);
                        },error)) return;
                std::copy_n(input.begin()+from->offset,words_count,output.begin()+target.storage().component_words+to->offset);
            }
            // All source words were staged before any visible destination changes.
            for(std::size_t i=0;i<count;++i){const auto item=mapping(i);
                const auto& to=target.ranges().values[item.destination];const auto words_count=shapes_->layouts()[to.shape].words;
                std::copy_n(output.begin()+target.storage().component_words+to.offset,words_count,output.begin()+to.offset);
                initialized[item.destination]=1;
            }accepted=true;
        };
        if(&source_owner==this && destination.storage_==source.storage_ &&
            destination.storage_->contains(destination.memory_) && destination.storage_->contains(source.memory_))
            destination.storage_->with_pair_words(destination.memory_,source.memory_,stage_and_publish);
        else destination.storage_->with_words(destination.memory_,[&](auto output){source.storage_->with_words(source.memory_,[&](auto input){stage_and_publish(output,input);});});
        return accepted;
    }
    bool publish_return_value(const Handle& destination,const Handle& source,
        std::uint32_t destination_value,std::uint32_t source_value,std::string& error){
        auto& destination_record=frames_[destination.slot_];
        auto& source_record=frames_[source.slot_];
        bool accepted=false;
        destination.storage_->with_words(destination.memory_,[&](auto output_words){
            const auto& destination_dimensions=destination_record.layout->storage();
            auto* destination_flags=reinterpret_cast<unsigned char*>(output_words.data()+2*destination_dimensions.component_words);
            ComponentValueAccess output(destination_record.layout,references_,
                output_words.first(destination_dimensions.component_words),
                output_words.subspan(destination_dimensions.component_words,destination_dimensions.component_words),
                {destination_flags,destination_dimensions.values},
                {destination_flags+destination_dimensions.values,destination_dimensions.values},
                output_words.subspan(2*destination_dimensions.component_words+destination_dimensions.flag_words,destination_dimensions.traversal_words),{},
                output_words.subspan(destination_dimensions.binding_offset,destination_dimensions.binding_words));
            source.storage_->with_words(source.memory_,[&](auto input_words){
                const auto& source_dimensions=source_record.layout->storage();
                const auto* source_flags=reinterpret_cast<const unsigned char*>(input_words.data()+2*source_dimensions.component_words);
                ComponentValueAccess input(source_record.layout,references_,
                    input_words.first(source_dimensions.component_words),
                    input_words.subspan(source_dimensions.component_words,source_dimensions.component_words),
                    {const_cast<unsigned char*>(source_flags),source_dimensions.values},
                    {const_cast<unsigned char*>(source_flags)+source_dimensions.values,source_dimensions.values},
                    input_words.subspan(2*source_dimensions.component_words+source_dimensions.flag_words,source_dimensions.traversal_words),{},
                    input_words.subspan(source_dimensions.binding_offset,source_dimensions.binding_words));
                const auto words=input.read(source_value,error);
                if(words.empty() && !error.empty())return;
                accepted=output.publish(destination_value,words,error);
            });
        });
        return accepted;
    }

    // Direct synchronous calls arrive with a frozen call site and a freshly
    // zeroed callee frame. Mature runtimes do not re-run the general public
    // transfer protocol at this boundary: the checked parameter map is the
    // calling convention. Copy the admitted value ranges directly while
    // retaining the defensive initialization, owner, shape, and shared-cell
    // checks needed to keep a corrupt artifact from becoming executable.
    bool transfer_admitted_arguments(const Handle& destination,const Handle& source,
        const ComponentCallSite& site,const ComponentCallTarget& target,std::string& error){
        error.clear();
        if(!valid(destination,error)||!valid(source,error) || destination.slot_!=frames_.size()-1 ||
            source.slot_+1!=destination.slot_ || frames_[destination.slot_].phase!=Phase::Running)
            return false;
        const auto& to_layout=*frames_[destination.slot_].layout;
        const auto& from_layout=*frames_[source.slot_].layout;
        if(to_layout.owner().get()!=shapes_.get() || from_layout.owner().get()!=shapes_.get()){
            error="admitted argument transfer has a foreign call layout";
            return false;
        }
        std::vector<bool> covered(site.arguments_.size(),false);
        for(const auto parameter:target.parameters_){
            if(parameter.argument>=site.arguments_.size()){
                error="admitted argument transfer names an absent value";
                return false;
            }
            covered[parameter.argument]=true;
        }
        if(std::any_of(covered.begin(),covered.end(),[](bool value){return !value;})){
            error="admitted argument transfer omits a call argument";
            return false;
        }
        std::vector<std::pair<std::uint32_t,std::uint32_t>> reference_arguments;
        for(const auto parameter:target.parameters_){
            if(parameter.destination>=to_layout.ranges().values.size()){
                error="admitted argument transfer names an absent value";return false;
            }
            const auto source_value=site.arguments_[parameter.argument];
            if(source_value>=from_layout.ranges().values.size()){
                error="admitted argument transfer names an absent value";return false;
            }
            bool source_initialized=false,destination_initialized=false;
            source.storage_->with_words(source.memory_,[&](auto words){
                const auto* flags=reinterpret_cast<const unsigned char*>(words.data()+2*from_layout.storage().component_words);
                source_initialized=flags[source_value]!=0;
            });
            destination.storage_->with_words(destination.memory_,[&](auto words){
                const auto* flags=reinterpret_cast<const unsigned char*>(words.data()+2*to_layout.storage().component_words);
                destination_initialized=flags[parameter.destination]!=0;
            });
            const auto& to=to_layout.ranges().values[parameter.destination];
            const auto& from=from_layout.ranges().values[source_value];
            if(!source_initialized || destination_initialized || to.shape==UINT32_MAX || from.shape==UINT32_MAX ||
                !shapes_->graph().structurally_equivalent(to.shape,from.shape)){
                error="admitted argument transfer has an invalid initialized value";return false;
            }
            if(shapes_->layouts()[to.shape].contains_references)
                reference_arguments.emplace_back(parameter.destination,source_value);
        }
        for(const auto [destination_value,source_value]:reference_arguments)
            if(!publish_return_value(destination,source,destination_value,source_value,error)) return false;
        bool accepted=false;
        const auto transfer=[&](auto output,auto input){
            auto* initialized=reinterpret_cast<unsigned char*>(output.data()+2*to_layout.storage().component_words);
            const auto* source_initialized=reinterpret_cast<const unsigned char*>(input.data()+2*from_layout.storage().component_words);
            for(const auto parameter:target.parameters_){
                if(parameter.argument>=site.arguments_.size() || parameter.destination>=to_layout.ranges().values.size()){
                    error="admitted argument transfer names an absent value";return;
                }
                const auto source_value=site.arguments_[parameter.argument];
                const auto contains_references = source_value<from_layout.ranges().values.size() &&
                    shapes_->layouts()[from_layout.ranges().values[source_value].shape].contains_references;
                if(source_value>=from_layout.ranges().values.size() ||
                    !inline_value(to_layout,output,parameter.destination,error) ||
                    !inline_value(from_layout,input,source_value,error) ||
                    !source_initialized[source_value] || (initialized[parameter.destination] && !contains_references)){
                    error="admitted argument transfer has an invalid initialized value";return;
                }
                const auto& to=to_layout.ranges().values[parameter.destination];
                const auto& from=from_layout.ranges().values[source_value];
                if(to.shape==UINT32_MAX || from.shape==UINT32_MAX ||
                    !shapes_->graph().structurally_equivalent(to.shape,from.shape)){
                    error="admitted argument transfer differs from its frozen shape";return;
                }
                const auto words=shapes_->layouts()[to.shape].words;
                if(contains_references) continue;
                // The frozen call site and canonical shape certificate make
                // this an internal word transfer; ownership was established
                // when the value entered the managed domain.
                std::copy_n(input.begin()+from.offset,words,output.begin()+to.offset);
            }
            for(const auto parameter:target.parameters_){
                initialized[parameter.destination]=1;
            }
            accepted=true;
        };
        if(destination.storage_==source.storage_ && destination.storage_->contains(destination.memory_) && destination.storage_->contains(source.memory_))
            destination.storage_->with_pair_words(destination.memory_,source.memory_,transfer);
        else
            destination.storage_->with_words(destination.memory_,[&](auto output){source.storage_->with_words(source.memory_,[&](auto input){transfer(output,input);});});
        return accepted;
    }
    bool transfer_admitted_arguments(ComponentValueAccess& destination,ComponentValueAccess& source,
        const ComponentCallSite& site,const ComponentCallTarget& target,std::string& error){
        error.clear();
        if(destination.layout().get()!=target.frame_.get()) {
            error="admitted activation transfer has a foreign call layout";return false;
        }
        std::vector<bool> covered(site.arguments_.size(),false);
        for(const auto parameter:target.parameters_){
            if(parameter.argument>=site.arguments_.size()){
                error="admitted activation transfer names an absent value";return false;
            }
            covered[parameter.argument]=true;
        }
        if(std::any_of(covered.begin(),covered.end(),[](bool value){return !value;})){
            error="admitted activation transfer omits a call argument";
            return false;
        }
        for(const auto parameter:target.parameters_){
            if(parameter.destination>=destination.layout()->ranges().values.size()){
                error="admitted activation transfer names an absent value";return false;
            }
            const auto source_value=site.arguments_[parameter.argument];
            if(source_value>=source.layout()->ranges().values.size() ||
                !source.is_initialized(source_value) || destination.is_initialized(parameter.destination)){
                error="admitted activation transfer has an invalid initialized value";return false;
            }
            const auto& to=destination.layout()->ranges().values[parameter.destination];
            const auto& from=source.layout()->ranges().values[source_value];
            if(to.shape==UINT32_MAX || from.shape==UINT32_MAX ||
                !shapes_->graph().structurally_equivalent(to.shape,from.shape) ||
                !inline_value(*destination.layout(),destination.components_,parameter.destination,error) ||
                !inline_value(*source.layout(),source.components_,source_value,error)){
                if(error.empty())error="admitted activation transfer differs from its frozen shape";
                return false;
            }
            const auto words=shapes_->layouts()[to.shape].words;
            if(!destination.publish(parameter.destination,
                std::span<const std::uint64_t>(source.components_).subspan(from.offset,words),error))return false;
        }
        return true;
    }
    bool transfer_admitted_arguments(ComponentValueAccess& destination,ComponentValueAccess& source,
        std::span<const CheckedComponentProgram::NativeParameterMove> moves,std::string& error){
        error.clear();
        const auto transfer_start=cost_profile_ ? cost_profile_->diagnostic_clock() : 0;
        const auto finish_transfer=[&](bool result){
            if(cost_profile_){
                const auto end=cost_profile_->diagnostic_clock();
                if(end<transfer_start)std::terminate();
                cost_profile_->record_native_parameter_transfer_cpu(end-transfer_start);
            }
            return result;
        };
        for(const auto& move:moves){
            if(move.source_value>=source.initialized_.size() ||
                move.destination>=destination.initialized_.size() ||
                !source.is_initialized(move.source_value) || destination.is_initialized(move.destination) ||
                (move.source_binding!=UINT32_MAX &&
                    (move.source_binding>=source.bindings_.size() || source.bindings_[move.source_binding])) ||
                (move.destination_binding!=UINT32_MAX &&
                    (move.destination_binding>=destination.bindings_.size() || destination.bindings_[move.destination_binding])) ||
                move.source_offset>source.components_.size() ||
                move.destination_offset>destination.components_.size() ||
                move.words>source.components_.size()-move.source_offset ||
                move.words>destination.components_.size()-move.destination_offset)
                return finish_transfer(false);
            // NativeParameterMove is an authenticated publication-time
            // calling convention. For equal shapes its byte range is already
            // checked. A reference-bearing value can also use the direct copy
            // when both borrows share the same immutable reference owner: the
            // source was already validated at publication, and this native
            // activation is explicitly outside collection-capable execution.
            // Cross-owner or otherwise unknown values retain validation.
            const auto& source_range=source.layout()->ranges().values[move.source_value];
            const auto& destination_range=destination.layout()->ranges().values[move.destination];
            if(source_range.shape==destination_range.shape &&
                source_range.shape<shapes_->layouts().size() && move.words>0 &&
                move.words==shapes_->layouts()[source_range.shape].words &&
                !shapes_->layouts()[source_range.shape].contains_references){
                std::copy_n(source.components_.begin()+move.source_offset,move.words,
                    destination.components_.begin()+move.destination_offset);
                destination.mark_initialized(move.destination);
                if(cost_profile_) {
                    cost_profile_->record_native_parameter_direct_copy();
                    if(shapes_->layouts()[source_range.shape].contains_references)
                        cost_profile_->record_native_parameter_owner_copy();
                }
                continue;
            }
            if(cost_profile_) cost_profile_->record_native_parameter_validated_copy();
            if(!destination.publish(move.destination,
                std::span<const std::uint64_t>(source.components_).subspan(move.source_offset,move.words),error))
                return finish_transfer(false);
        }
        return finish_transfer(true);
    }
public:
    bool transfer(const Handle& destination,const Handle& source,std::span<const ComponentTransfer> transfers,std::string& error){
        error.clear();if(!enter(error)||!valid(destination,error)||!valid(source,error))return false;Busy guard(busy_);
        if(frames_[destination.slot_].phase!=Phase::Running || frames_[destination.slot_].execution){error="transfer requires a running destination";return false;}
        return transfer_impl(destination,*this,source,transfers.size(),[&](auto i){return transfers[i];},error);
    }
    // Preparation-only cross-job copy. Both execution owners exclude collection
    // and reentry while all source words are staged before destination publication.
    bool transfer_from(const Handle& destination,ComponentJobFrames& source_owner,const Handle& source,
        std::span<const ComponentTransfer> transfers,std::string& error){
        if(&source_owner==this)return transfer(destination,source,transfers,error);
        error.clear();if(!enter(error)||!source_owner.enter(error)||!valid(destination,error)||!source_owner.valid(source,error))return false;
        if(shapes_.get()!=source_owner.shapes_.get() || references_.get()!=source_owner.references_.get() ||
            frames_[destination.slot_].phase!=Phase::Running || frames_[destination.slot_].execution ||
            source_owner.frames_[source.slot_].phase!=Phase::Running){
            error="cross-job transfer requires an unstarted destination and exact canonical/reference owners";return false;
        }
        Busy destination_guard(busy_),source_guard(source_owner.busy_);
        return transfer_impl(destination,source_owner,source,transfers.size(),[&](auto i){return transfers[i];},error);
    }
private:
    bool install_captures_impl(const Handle& child,const CheckedComponentProgram& program,
        std::uint32_t selected_function,VjValue closure,std::string& error){
        if(!closure.payload)return true;
        if(!program.ensure_function_plan(selected_function,error))return false;
        if(!busy_ || !valid(child,error) || !environment_owner_ || selected_function>=program.functions().size() ||
            frames_[child.slot_].layout.get()!=program.functions()[selected_function].executable->frame.get()){
            error="capture installation requires its private exact child owner";return false;
        }
        const auto& selected_layout=*program.functions()[selected_function].executable;
        const auto& target=selected_layout.target;
        const bool installed=environment_owner_->borrow_closure(closure,[&](const auto& plan,const auto& captures,auto& detail){
            if(plan.target!=selected_function || plan.signature!=target->signature_){detail="closure capture plan differs from selected child";return false;}
            bool accepted=false;child.storage_->with_words(child.memory_,[&](auto words){const auto& dimensions=target->frame_->storage();
                auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
                auto bindings=words.subspan(dimensions.binding_offset,dimensions.binding_words);
                ComponentValueAccess access(target->frame_,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                    {flags,dimensions.values},{flags+dimensions.values,dimensions.values},words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},bindings);
                for(std::size_t i=0;i<captures.size();++i){const auto& spec=plan.captures[i];const auto local=selected_layout.local_base+spec.target_local;
                    if(local>=target->frame_->ranges().values.size() ||
                       target->frame_->ranges().values[local].shape==UINT32_MAX ||
                       target->frame_->ranges().values[local].shape+1!=spec.type_word){
                        detail="closure capture destination differs from the materialized target frame";return;
                    }
                    const auto binding=target->frame_->binding_index(local);
                    if(flags[local] || (binding!=UINT32_MAX&&bindings[binding])){detail="capture destination overlaps child parameters";return;}
                    if(spec.shared){
                        if(binding==UINT32_MAX || !environment_owner_->validate_cell(captures[i].cell,spec.type_word,detail))return;
                        bindings[binding]=captures[i].cell.payload;
                    }else if(!access.publish(local,captures[i].words,detail))return;
                }accepted=true;
            });return accepted;
        },error);
        return installed;
    }
    bool install_prepared_captures_impl(const Handle& child,
        const CheckedComponentProgram& program, std::uint32_t selected_function,
        const ComponentEnvironmentStore::PreparedClosure& prepared,
        std::string& error) {
        if (!busy_ || !valid(child,error) || !environment_owner_ ||
            selected_function >= program.functions().size() ||
            frames_[child.slot_].layout.get() != program.functions()[selected_function].executable->frame.get()) {
            error = "prepared capture installation requires its private exact child owner";
            return false;
        }
        const auto& selected_layout = *program.functions()[selected_function].executable;
        const auto& target = selected_layout.target;
        if (prepared.target != selected_function || prepared.signature != target->signature_) {
            error = "prepared closure capture plan differs from selected child";
            return false;
        }
        bool accepted = false;
        child.storage_->with_words(child.memory_, [&](auto words) {
            const auto& dimensions = target->frame_->storage();
            auto* flags = reinterpret_cast<unsigned char*>(words.data() + 2 * dimensions.component_words);
            auto bindings = words.subspan(dimensions.binding_offset, dimensions.binding_words);
            ComponentValueAccess access(target->frame_, references_,
                words.first(dimensions.component_words),
                words.subspan(dimensions.component_words, dimensions.component_words),
                {flags, dimensions.values},
                {flags + dimensions.values, dimensions.values},
                words.subspan(2 * dimensions.component_words + dimensions.flag_words,
                              dimensions.traversal_words), {}, bindings);
            for (const auto& capture : prepared.captures) {
                const auto local = selected_layout.local_base + capture.target_local;
                if (local >= target->frame_->ranges().values.size() ||
                    target->frame_->ranges().values[local].shape == UINT32_MAX ||
                    target->frame_->ranges().values[local].shape + 1 != capture.type_word) {
                    error = "prepared capture destination differs from materialized target frame";
                    return;
                }
                const auto binding = target->frame_->binding_index(local);
                if (flags[local] || (binding != UINT32_MAX && bindings[binding])) {
                    error = "prepared capture destination overlaps child parameters";
                    return;
                }
                if (capture.shared) {
                    if (binding == UINT32_MAX || !capture.cell.payload) {
                        error = "prepared shared capture has no canonical cell binding";
                        return;
                    }
                    bindings[binding] = capture.cell.payload;
                } else if (capture.snapshot.size() != capture.words ||
                           !access.publish(local, capture.snapshot, error)) {
                    if (error.empty()) error = "prepared capture snapshot publication failed";
                    return;
                }
            }
            accepted = true;
        });
        return accepted;
    }
    struct Invocation {
        std::shared_ptr<const ComponentCallSite> site;
        std::shared_ptr<const ComponentCallTarget> target;
        std::uint32_t function;
        VjValue closure{};
        VjValue callable{};
        bool native=false;
    };
    std::unique_ptr<AsyncPreparation> prepare_async_child_impl(const Handle& caller,
        std::shared_ptr<ConstructionRoots> roots,std::size_t word_limit,std::size_t segment_words,std::string& error,
        const Invocation* resolved=nullptr);
    std::optional<Invocation> select_indirect_impl(const Handle& caller,std::string& error){
        if(!busy_ || !valid(caller,error)){if(error.empty())error="indirect selection requires its guarded owner";return {};}
        std::shared_ptr<const ComponentCallSite> site;std::shared_ptr<const ComponentCallTarget> target;
        std::optional<std::uint32_t> selected;VjValue closure{};
        const auto& record=frames_[caller.slot_];
        if(caller.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution || record.execution->returned ||
            !record.execution->pending || record.execution->pending->action!=Action::IndirectCall){error="indirect entry requires its pending deepest caller";return {};}
        const auto& cursor=*record.execution;const auto& function=*cursor.program->functions()[cursor.function].executable;
        if(cursor.instruction>=function.indirect_indices.size() || function.indirect_indices[cursor.instruction]==SIZE_MAX){error="indirect entry has no frozen site";return {};}
        const auto& admitted=cursor.program->indirect_sites()[function.indirect_indices[cursor.instruction]];site=admitted.site;
        const auto* at=range(*record.layout,admitted.function_value,error);if(!at)return {};
        std::optional<std::uint64_t> payload;caller.storage_->with_words(caller.memory_,[&](auto words){
            const auto* flags=reinterpret_cast<const unsigned char*>(words.data()+2*record.layout->storage().component_words);
            if(!inline_value(*record.layout,words,admitted.function_value,error) || !flags[admitted.function_value] || shapes_->layouts()[at->shape].words!=1)return;
            payload=words[at->offset];
        });
        if(!payload){if(error.empty())error="indirect callable is uninitialized";return {};}
        const VjValue callable{VJ_VALUE_FUNCTION_ID,references_->value_arena,*payload};
        if(!references_->validate(references_->context.get(),*shapes_,at->shape,callable,error))return {};
        if(ComponentEnvironmentStore::is_closure(*payload)){
            if(!environment_owner_ || !environment_owner_->borrow_closure(callable,[&](const auto& plan,const auto&,auto& detail){
                if(!plan.signature || !site->signature_ || !shapes_->graph().structurally_equivalent(plan.signature-1,site->signature_-1)){detail="indirect closure signature differs";return false;}
                if (cursor.program->linked_program()) {
                    if (!plan.target_identity || !cursor.program->function_matches_owner(
                            plan.target, *plan.target_identity)) {
                        detail="indirect closure target has no authenticated package-local owner"; return false;
                    }
                }
                selected=plan.target; return true;
            },error))return {};
            closure=callable;
        }else if(ComponentNativeCallable::is_native(*payload)){
            const auto native=ComponentNativeCallable::lookup(*program_owner_,*payload,error);
            if(!native)return {};
            if(native->signature!=site->signature_){error="native callable differs from frozen indirect caller signature";return {};}
            return Invocation{std::move(site),{},UINT32_MAX,{},callable,true};
        }else{
            if(*payload>=cursor.program->functions().size() || cursor.program->functions()[*payload].closure_code){error="plain callable has no valid uncaptured body";return {};}
            if (cursor.program->linked_program()) {
                const auto identity = cursor.program->function_owner(
                    static_cast<std::uint32_t>(*payload));
                if (!identity || !cursor.program->function_matches_owner(
                        static_cast<std::uint32_t>(*payload), *identity)) {
                    error="plain callable has no authenticated package-local owner"; return {};
                }
            }
            selected=static_cast<std::uint32_t>(*payload);
        }
        if (!cursor.program->ensure_function_plan(*selected,error)) return {};
        target=cursor.program->functions()[*selected].executable->target;
        return Invocation{std::move(site),std::move(target),*selected,closure,callable,false};
    }
    std::optional<Handle> enter_call_impl(const Handle& caller,std::shared_ptr<const ComponentCallSite> site,std::string& error,
        std::shared_ptr<const ComponentCallTarget> selected={},std::optional<std::uint32_t> indirect_target={},VjValue closure={},bool admitted_static=false,bool overflow=false){
        error.clear();if(!enter(error)||!valid(caller,error))return {};Busy guard(busy_);
        auto target=selected?selected:(site?site->target_:nullptr);
        const bool signature_matches = site && target && site->signature_ && target->signature_ &&
            site->signature_ <= shapes_->graph().nodes().size() && target->signature_ <= shapes_->graph().nodes().size() &&
            shapes_->graph().structurally_equivalent(site->signature_-1, target->signature_-1);
        const bool invalid_deepest = caller.slot_+1!=frames_.size() || frames_[caller.slot_].phase!=Phase::Running ||
            frames_[caller.slot_].sequence==UINT64_MAX || !site || !target || target->asynchronous_ ||
            (!admitted_static && (site->caller_.get()!=frames_[caller.slot_].layout.get() || target->frame_->owner().get()!=shapes_.get() ||
            !signature_matches || (!indirect_target && site->target_ && site->target_.get()!=target.get())));
        if(invalid_deepest){
            error="call requires a running deepest caller and its admitted synchronous target";
            if (site && target) {
                error += " [caller=" + std::to_string(site->caller_.get()==frames_[caller.slot_].layout.get()) +
                    ",owner=" + std::to_string(target->frame_->owner().get()==shapes_.get()) +
                    ",sig=" + std::to_string(signature_matches) +
                    ",target=" + std::to_string(!site->target_ || site->target_.get()==target.get()) + "]";
            }
            return {};
        }
        std::optional<Execution> execution;
        if(const auto& cursor=frames_[caller.slot_].execution){
            const auto& function=*cursor->program->functions()[cursor->function].executable;
            if(indirect_target){
                if(cursor->returned || !cursor->pending || cursor->pending->action!=Action::IndirectCall ||
                    cursor->instruction>=function.indirect_indices.size() || function.indirect_indices[cursor->instruction]==SIZE_MAX ||
                    *indirect_target>=cursor->program->functions().size() ||
                    cursor->program->indirect_sites()[function.indirect_indices[cursor->instruction]].site.get()!=site.get() ||
                    cursor->program->functions()[*indirect_target].executable->target.get()!=target.get()){
                    error="indirect call differs from its pending admitted target";return {};
                }
                const auto target_body=cursor->program->executable_body(*indirect_target);
                if(!target_body){error="indirect call target has no executable body";return {};}
                execution.emplace(Execution{cursor->program,*indirect_target,target_body->descriptor.entry_block,UINT32_MAX,0,false,false,false,false,false,false,false,{}, {},false,{}, {}});
            }else{
            if(cursor->returned || !cursor->pending ||
                cursor->pending->action!=Action::ManagedCall ||
                cursor->instruction>=function.direct_indices.size() || function.direct_indices[cursor->instruction]==SIZE_MAX ||
                function.direct_indices[cursor->instruction]>=cursor->program->direct_sites().size()){error="call is not the cursor's pending admitted direct call";return {};}
            const auto direct_index=function.direct_indices[cursor->instruction];
            const auto& admitted=cursor->program->direct_sites()[direct_index];
            const auto resolved_target=admitted.resolved_target;
            if(resolved_target==UINT32_MAX || resolved_target>=cursor->program->functions().size() ||
                admitted.site.get()!=site.get() ||
                cursor->program->functions()[resolved_target].executable->target.get()!=target.get() ||
                cursor->program->functions()[resolved_target].closure_code){error="call target differs from its executable body";return {};}
                const auto target_body=cursor->program->executable_body(resolved_target);
                if(!target_body){error="direct call target has no executable body";return {};}
                execution.emplace(Execution{cursor->program,resolved_target,target_body->descriptor.entry_block,UINT32_MAX,0,false,false,false,false,false,false,false,{}, {},false,{}, {}});
            }
        }
        auto child=push_impl(target->frame_,error,overflow);if(!child)return {};
        try {
            if(!transfer_admitted_arguments(*child,caller,*site,*target,error)){retire(*child);return {};}
            if(closure.payload && !install_captures_impl(*child,*execution->program,*indirect_target,closure,error)){retire(*child);return {};}

        }catch(...){retire(*child);throw;}
        if(site->receiver_)caller.storage_->with_words(caller.memory_,[&](auto words){auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*site->caller_->storage().component_words);flags[*site->receiver_]=0;});
        auto& parent=frames_[caller.slot_];const auto epoch=++parent.sequence;
        if(execution)frames_.back().execution.emplace(std::move(*execution));
        if (frames_.back().execution && frames_.back().execution->program->linked_program()) {
            auto& child_execution = *frames_.back().execution;
            child_execution.identity = child_execution.program->function_owner(
                child_execution.function);
            if (!child_execution.identity) {
                error="child execution lacks an authenticated package function owner";
                retire(*child);return {};
            }
        }
        frames_.back().incoming.emplace(Incoming{caller,std::move(site),std::move(target),epoch});parent.pending=epoch;parent.phase=Phase::Calling;
        return child;
    }
public:
    std::optional<Handle> enter_call(const Handle& caller,std::shared_ptr<const ComponentCallSite> site,std::string& error,
        std::shared_ptr<const ComponentCallTarget> selected={}){
        return enter_call_impl(caller,std::move(site),error,std::move(selected));
    }
    // The checked program has already authenticated this direct site, target,
    // signature, and frame owner.  Product execution may reuse that immutable
    // proof and retain only dynamic caller/phase checks at the hot boundary.
    std::optional<Handle> enter_admitted_call(const Handle& caller,
        std::shared_ptr<const ComponentCallSite> site,
        std::shared_ptr<const ComponentCallTarget> target,std::string& error,
        std::optional<std::uint32_t> indirect_target={},VjValue closure={},bool overflow=false){
        return enter_call_impl(caller,std::move(site),error,std::move(target),indirect_target,
            std::move(closure),true,overflow);
    }
    // Publish an asynchronous child Task and keep the child frame in this
    // owner. This preserves the Task producer/completion contract while
    // removing a second scheduler slot and job object.
    std::optional<Handle> enter_admitted_fused_async_call(const Handle& caller,
        std::shared_ptr<const ComponentCallSite> site,
        std::shared_ptr<const ComponentCallTarget> target,
        std::shared_ptr<ConstructionRoots> roots,std::string& error,
        const Invocation* resolved_invocation=nullptr){
        error.clear();
        if(!enter(error)||!valid(caller,error)||!site||!target||!roots||!task_owner_||
            !roots->belongs_to(*references_)){return {};}
        if(caller.slot_+1!=frames_.size() || frames_[caller.slot_].phase!=Phase::Running ||
            !frames_[caller.slot_].execution || frames_[caller.slot_].execution->returned ||
            !frames_[caller.slot_].execution->pending ||
            (frames_[caller.slot_].execution->pending->action!=Action::Effect &&
             frames_[caller.slot_].execution->pending->action!=Action::IndirectCall) ||
            target->frame_->owner().get()!=shapes_.get() || !target->asynchronous_ ||
            (resolved_invocation && frames_[caller.slot_].execution->pending->action!=Action::IndirectCall) ||
            (!resolved_invocation && frames_[caller.slot_].execution->pending->action!=Action::Effect)){
            error="fused async entry requires its pending exact asynchronous call";return {};
        }
        auto& parent=frames_[caller.slot_];
        auto& cursor=*parent.execution;
        const auto& function=*cursor.program->functions()[cursor.function].executable;
        std::uint32_t selected_function=UINT32_MAX; VjValue closure{};
        if(resolved_invocation){
            if(resolved_invocation->native || !resolved_invocation->target ||
                resolved_invocation->site.get()!=site.get() || resolved_invocation->target.get()!=target.get() ||
                resolved_invocation->function>=cursor.program->functions().size()){
                error="fused async indirect target differs from its admitted body";return {};
            }
            selected_function=resolved_invocation->function;closure=resolved_invocation->closure;
        }else{
            if(cursor.instruction>=function.direct_indices.size() || function.direct_indices[cursor.instruction]==SIZE_MAX){
                error="fused async entry has no admitted direct site";return {};
            }
            const auto direct_index=function.direct_indices[cursor.instruction];
            if(direct_index>=cursor.program->direct_sites().size()){
                error="fused async entry direct site is outside its published table";return {};
            }
            const auto resolved=cursor.program->direct_sites()[direct_index].resolved_target;
            if(resolved==UINT32_MAX || resolved>=cursor.program->functions().size() ||
                cursor.program->functions()[resolved].executable->target.get()!=target.get() ||
                cursor.program->direct_sites()[direct_index].site.get()!=site.get() ||
                cursor.program->functions()[resolved].closure_code){
                if(error.empty())error="fused async entry target differs from its admitted body";
                return {};
            }
            selected_function=resolved;
        }
        // Attribute the full fused async activation cost (Task publication,
        // child storage, parameter transfer, execution binding, and producer
        // installation) separately from the checked instruction loop.  This
        // scope is diagnostic-only; it is inactive on the ordinary path.
        std::optional<ComponentCostProfile::Scope> fused_call_scope;
        if (cost_profile_)
            fused_call_scope.emplace(cost_profile_, ComponentCostProfile::Phase::Call,
                selected_function);
        const auto task_identity=shapes_->graph().identity(target->result_shape_);
        if(!task_identity){error="fused async target has no canonical Task shape";return {};}
        auto publication=task_owner_->pending(*task_identity,error);if(!publication)return {};
        struct PendingGuard {
            ComponentTaskStore::Publication* publication;
            ~PendingGuard(){if(publication && publication->resolver){std::string detail;if(!publication->resolver->cancel(detail))std::terminate();}}
        } pending_guard{&*publication};
        const auto task=publication->task;
        // Keep the common path in the caller's activation arena.  A pending
        // continuation is detached only when that arena is genuinely full;
        // this preserves the cheap same-arena transfer while preventing a
        // burst of suspended Tasks from consuming the synchronous budget.
        auto child=push_impl(target->frame_,error,false,false);
        if(!child){
            const auto primary_error=error;
            error.clear();
            child=push_impl(target->frame_,error,false,true);
            if(!child && error.empty())
                error=primary_error.empty() ? "typed job continuation storage capacity exhausted" : primary_error;
        }
        if(!child)return {};
        if(!transfer_impl(*child,*this,caller,target->parameters_.size(),[&](auto i){
            const auto formal=target->parameters_[i];
            return ComponentTransfer{formal.destination,site->arguments_[formal.argument]};
        },error)){retire(*child);return {};}
        if(!bind_execution_impl(*child,program_owner_,selected_function,error,tiers_owner_,bool(closure.payload))){retire(*child);return {};}
        if(closure.payload){Busy capture_guard(busy_);if(!install_captures_impl(*child,*program_owner_,selected_function,closure,error)){retire(*child);return {};}}
        auto& child_record=frames_[child->slot_];
        child_record.producer.emplace(*child,std::move(*publication),std::move(roots),target->completion_shape_);
        pending_guard.publication=nullptr;
        if(site->receiver_){
            const auto* receiver=range(*parent.layout,*site->receiver_,error);
            const auto expected=shapes_->graph().identity(site->result_shape_);
            if(!receiver || !expected || shapes_->graph().identity(receiver->shape)!=expected ||
                shapes_->layouts()[receiver->shape].words!=1){
                error="fused async Task receiver differs from its admitted result";
                retire(*child);return {};
            }
            caller.storage_->with_words(caller.memory_,[&](auto words){
                words[receiver->offset]=task.payload;
                auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*parent.layout->storage().component_words);
                flags[*site->receiver_]=1;
            });
        }
        ++cursor.instruction;cursor.pending.reset();++parent.sequence;
        return child;
    }
    std::optional<Handle> enter_indirect_call(const Handle& caller,std::string& error){
        error.clear();if(!enter(error)||!valid(caller,error))return {};
        std::optional<Invocation> selected;
        {Busy guard(busy_);selected=select_indirect_impl(caller,error);}
        if(!selected)return {};
        if(selected->native){
            error="native indirect callable must use the scheduler host-effect path";
            return {};
        }
        return enter_call_impl(caller,std::move(selected->site),error,std::move(selected->target),selected->function,selected->closure);
    }
    bool finish_call(const Handle& child,std::optional<std::uint32_t> returned,std::string& error){
        error.clear();if(!enter(error)||!valid(child,error))return false;Busy guard(busy_);
        auto& record=frames_[child.slot_];
        if(child.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.incoming){error="completion requires a running deepest callee";return false;}
        if(record.execution && (!record.execution->returned || !record.execution->pending || record.execution->pending->action!=Action::Return || record.execution->pending->result!=returned)){
            error="call completion requires its executed Return terminator";return false;
        }
        const auto& edge=*record.incoming;const auto parent=edge.parent;
        if(!valid(parent,error)||parent.slot_+1!=child.slot_ || frames_[parent.slot_].phase!=Phase::Calling || frames_[parent.slot_].pending!=edge.epoch){error="call completion issuer is invalid";return false;}
        const bool unit=shapes_->graph().nodes()[edge.target->result_shape_].kind==IR_TYPE_VOID;
        if(unit==returned.has_value()){error="call completion carrier differs from its result";return false;}
        if(returned){
            const auto* at=range(*record.layout,*returned,error);if(!at)return false;
            if(!shapes_->graph().structurally_equivalent(at->shape,edge.target->result_shape_)){error="call result shape differs";return false;}
            bool initialized=false;child.storage_->with_words(child.memory_,[&](auto words){const auto* flags=reinterpret_cast<const unsigned char*>(words.data()+2*record.layout->storage().component_words);initialized=flags[*returned]!=0;});
            if(!initialized){error="call result is uninitialized";return false;}
            if(edge.site->receiver_){
                const auto* destination=range(*frames_[parent.slot_].layout,*edge.site->receiver_,error);
                if(!destination || !shapes_->graph().structurally_equivalent(
                    destination->shape,edge.target->result_shape_)){
                    error="call receiver shape differs from admitted result";return false;
                }
                if(!publish_return_value(parent,child,*edge.site->receiver_,*returned,error)) return false;
            }
        }
        retire(child);auto& resumed=frames_[parent.slot_];resumed.phase=Phase::Running;resumed.pending=0;
        if(resumed.execution){++resumed.execution->instruction;resumed.execution->pending.reset();}return true;
    }
    bool cancel_call(const Handle& child,std::string& error){
        error.clear();if(!enter(error)||!valid(child,error))return false;Busy guard(busy_);
        if(!frames_[child.slot_].incoming){error="cancellation requires an incoming call";return false;}
        for(std::size_t i=child.slot_;i<frames_.size();++i){
            const auto& edge=frames_[i].incoming;if(!edge)continue;
            if(!valid(edge->parent,error)||edge->parent.slot_+1!=i || frames_[edge->parent.slot_].phase!=Phase::Calling || frames_[edge->parent.slot_].pending!=edge->epoch){error="cancelled call issuer is invalid";return false;}
        }
        while(frames_.size()>child.slot_){const auto slot=frames_.size()-1;
            if(const auto& edge=frames_.back().incoming){auto& parent=frames_[edge->parent.slot_];parent.phase=Phase::Failed;parent.pending=0;}
            retire(Handle(frames_.back().memory,frames_.back().storage,slot));
        }return true;
    }
    template<class Use> bool with_value(const Handle& handle,std::uint32_t value,Use&& use,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        const auto& layout=*frames_[handle.slot_].layout;const auto* at=range(layout,value,error);if(!at)return false;
        bool accepted=false;handle.storage_->with_words(handle.memory_,[&](auto words){
            if(!inline_value(layout,words,value,error))return;
            const auto* initialized=reinterpret_cast<const unsigned char*>(words.data()+2*layout.storage().component_words);
            if(!initialized[value]){error="typed job value is uninitialized";return;}
            accepted=use(std::span<const std::uint64_t>(words).subspan(at->offset,shapes_->layouts()[at->shape].words));
        });return accepted;
    }
    template<class Use> bool with_canonical_value(const Handle& handle,std::uint32_t value,Use&& use,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        const auto& record=frames_[handle.slot_];bool accepted=false;
        handle.storage_->with_words(handle.memory_,[&](auto words){const auto& dimensions=record.layout->storage();
            auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
            ComponentValueAccess access(record.layout,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},words.subspan(dimensions.binding_offset,dimensions.binding_words));
            accepted=access.with_value(value,std::forward<Use>(use),error);
        });return accepted;
    }
private:
    bool bind_execution_impl(const Handle& handle,std::shared_ptr<const CheckedComponentProgram> program,std::uint32_t function,std::string& error,std::shared_ptr<const ComponentExecutionTiers> tiers={},bool prepared_closure=false){
        error.clear();
        // Binding a frame only needs its immutable function plan.  The call
        // site catalog is published at the first admitted call/closure
        // instruction; constructing it here makes every root pay for calls
        // it may never execute.
        if (!program || !program->ensure_function_plan(function,error)) return false;
        if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);auto& record=frames_[handle.slot_];
        const auto bound_body=program->executable_body(function);
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || record.incoming || record.execution || !program || !bound_body ||
            function>=program->functions().size() || program->functions()[function].executable->frame.get()!=record.layout.get() || (program->functions()[function].closure_code && !prepared_closure) ||
            (program_owner_ && program_owner_.get()!=program.get()) || (tiers && tiers->program().get()!=program.get()) ||
            (program_owner_ && tiers && tiers_owner_.get()!=tiers.get())){error="execution binding requires its unbound exact admitted root body";return false;}
        const bool claimed_owner = !program_owner_;
        if(claimed_owner){program_owner_=std::move(program);tiers_owner_=std::move(tiers);}
        // The native eligibility table is immutable in shape after the
        // execution owner is bound.  Materialize it at admission time while
        // allocation is still allowed; the quantum loop must remain
        // allocation-free, including under the scheduler's OOM probe.
        if (!native_direct_eligibility_cache_ ||
            native_direct_eligibility_cache_->size()!=program_owner_->functions().size()) {
            if (!native_direct_eligibility_cache_)
                native_direct_eligibility_cache_=std::make_shared<std::vector<std::uint8_t>>();
            native_direct_eligibility_cache_->assign(program_owner_->functions().size(),0);
        }
        record.execution.emplace(Execution{program_owner_.get(),function,0,UINT32_MAX,0,false,false,false,false,false,false,false,{}, {},false,{}, {}});
        if (program_owner_->linked_program())
            record.execution->identity = program_owner_->function_owner(function);
        if (program_owner_->linked_program() &&
            (!record.execution->identity || !program_owner_->function_owner(function) ||
             *program_owner_->function_owner(function) != *record.execution->identity ||
             !program_owner_->function_matches_owner(function, *record.execution->identity))) {
            record.execution.reset();
            if (claimed_owner) { program_owner_.reset(); tiers_owner_.reset(); }
            error="execution binding lacks an authenticated package function owner";return false;
        }
        record.execution->block=bound_body->descriptor.entry_block;
        record.execution->plan=program_owner_->functions()[function].executable;
        return true;
    }
public:
    bool bind_execution(const Handle& handle,std::shared_ptr<const CheckedComponentProgram> program,std::uint32_t function,std::string& error,std::shared_ptr<const ComponentExecutionTiers> tiers={}){
        return bind_execution_impl(handle,std::move(program),function,error,std::move(tiers));
    }
    // Complete tier admission only after the job has all owners required by
    // the native proof (operations, module, environment, and host). Binding
    // the execution alone is intentionally insufficient because product
    // submission installs those owners in a later, allocation-capable step.
    bool finalize_native_admission(std::string& error) {
        error.clear();
        if (!enter(error) || !program_owner_ || frames_.empty() ||
            !frames_.back().execution) return false;
        Busy guard(busy_);
        if (!tiers_owner_) return true;
        if (!native_direct_eligibility_cache_ ||
            native_direct_eligibility_cache_->size()!=program_owner_->functions().size()) {
            error="native eligibility table is not materialized at execution admission";
            return false;
        }
        const auto function=frames_.back().execution->function;
        std::string proof_error;
        const bool eligible=native_direct_call_eligible(function,proof_error);
        (*native_direct_eligibility_cache_)[function]=eligible?1:2;
        // A negative capability proof is a valid interpreter decision. Only
        // structural publication failures are returned to the caller.
        if (!eligible && !proof_error.empty()) {
            error = std::move(proof_error);
            return false;
        }
        return true;
    }
    bool bind_operations(std::shared_ptr<ComponentJobOperations> operations,std::string& error){
        error.clear();if(!enter(error))return false;Busy guard(busy_);
        if(operations_owner_){
            if(operations_owner_.get()==operations.get())return true;
            error="job kernel binding cannot replace its retained owner";return false;
        }
        if(!program_owner_ || operations_owner_ || frames_.size()!=1 || frames_.back().phase!=Phase::Running || !frames_.back().execution ||
            frames_.back().execution->entered || frames_.back().execution->pending || !operations || !operations->matches(*program_owner_,*references_)){
            error="job kernel binding requires its unstarted exact program and heap";return false;
        }
        operations_owner_=std::move(operations);return true;
    }
    bool bind_inline_host(ComponentInlineHost* host,std::string& error){
        error.clear();if(!enter(error) || !host || inline_host_){
            if(host && inline_host_==host)return true;
            if(error.empty())error="job inline host binding requires one live owner";return false;
        }
        inline_host_=host;return true;
    }
    std::unique_ptr<AsyncPreparation> prepare_async_child(const Handle& caller,
        std::shared_ptr<ConstructionRoots> roots,std::size_t word_limit,std::size_t segment_words,std::string& error){
        return prepare_async_child_impl(caller,std::move(roots),word_limit,segment_words,error);
    }
    bool bind_producer(const Handle& handle,ComponentTaskStore::Publication&& publication,std::shared_ptr<ConstructionRoots> roots,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);auto& record=frames_[handle.slot_];
        if(record.producer || !task_owner_ || frames_.size()!=1 || handle.slot_!=0 || record.phase!=Phase::Running || !record.execution ||
            record.execution->entered || record.execution->pending || !roots || !roots->belongs_to(*references_) || !publication.resolver ||
            !publication.resolver->belongs_to(*task_owner_,publication.task)){error="producer binding requires its unstarted root and exact Task publication";return false;}
        const auto& target=*program_owner_->functions()[record.execution->function].executable->target;
        if(!target.asynchronous() || !task_owner_->validate(target.result_shape_,publication.task,error)){
            if(error.empty())error="producer Task differs from its asynchronous result contract";return false;
        }
        if(task_owner_->state(publication.task,error)!=ComponentTaskStore::State::Pending){if(error.empty())error="producer Task must be pending";return false;}
        record.producer.emplace(handle,std::move(publication),std::move(roots),target.completion_shape_);return true;
    }
    bool complete_producer(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);auto& record=frames_[handle.slot_];
        auto& producer=record.producer;
        if(!producer || producer->settled || !valid(producer->frame,error) || handle.slot_+1!=frames_.size() ||
            record.phase!=Phase::Running || !record.execution || !record.execution->returned || !record.execution->pending ||
            record.execution->pending->action!=Action::Return){error="producer settlement requires its actual returned frame";return false;}
        try{
            auto result=ValueConstruction::create(shapes_,producer->roots,*shapes_->graph().identity(producer->completion_shape),error);
            if(!result){record.phase=Phase::Failed;return false;}
            bool written=false;handle.storage_->with_words(handle.memory_,[&](auto words){
                const auto returned=record.execution->pending->result;
                if(!returned){if(shapes_->graph().nodes()[producer->completion_shape].kind!=IR_TYPE_VOID){error="producer lacks its declared result";return;}written=result->write({},std::span<const std::uint64_t>{},error);return;}
                const auto& at=record.layout->ranges().values[*returned];
                if(!shapes_->graph().structurally_equivalent(at.shape,producer->completion_shape)){error="producer result canonical shape differs";return;}
                const auto* flags=reinterpret_cast<const unsigned char*>(words.data()+2*record.layout->storage().component_words);
                if(!flags[*returned]){error="producer result is uninitialized";return;}
                written=result->write({},std::span<const std::uint64_t>(words).subspan(at.offset,shapes_->layouts()[at.shape].words),error);
            });
            if(!written || !producer->resolver->fulfill(*result,error)){record.phase=Phase::Failed;return false;}
            producer->settled=true;return true;
        }catch(...){record.phase=Phase::Failed;throw;}
    }
    bool read_returned(const Handle& handle,std::uint32_t result_shape,std::vector<std::uint64_t>& output,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);auto& record=frames_[handle.slot_];
        if(frames_.size()!=1 || handle.slot_!=0 || record.phase!=Phase::Running || !record.execution ||
            !record.execution->returned || !record.execution->pending || record.execution->pending->action!=Action::Return){
            error="synchronous result requires its actual returned root";return false;
        }
        const auto canonical=result_shape && shapes_->graph().identity(result_shape-1)==std::optional(result_shape)
            ? std::optional<std::uint32_t>{result_shape-1} : std::nullopt;
        if(!canonical || *canonical>=shapes_->layouts().size()){error="synchronous result shape is not canonical";return false;}
        const auto& expected=shapes_->layouts()[*canonical];
        if(shapes_->graph().nodes()[*canonical].kind==IR_TYPE_VOID){output.clear();return true;}
        const auto returned=record.execution->pending->result;
        if(!returned || *returned>=record.layout->ranges().values.size()){error="synchronous result lacks its declared value";return false;}
        const auto& at=record.layout->ranges().values[*returned];
        if(!shapes_->graph().equivalent(at.shape,*canonical) || expected.words!=shapes_->layouts()[at.shape].words){error="synchronous result shape differs from its declaration";return false;}
        output.resize(expected.words);
        bool copied=false;
        handle.storage_->with_words(handle.memory_,[&](auto words){
            const auto* flags=reinterpret_cast<const unsigned char*>(words.data()+2*record.layout->storage().component_words);
            if(!flags[*returned]){error="synchronous result is uninitialized";return;}
            std::copy_n(words.begin()+at.offset,expected.words,output.begin());copied=true;
        });
        return copied;
    }
private:
    bool reject_failed_producer_impl(const Handle& handle,std::string* diagnostic,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        auto& producer=frames_[handle.slot_].producer;
        if(!producer || producer->settled || handle.slot_!=0 || !valid(producer->frame,error) ||
            std::none_of(frames_.begin(),frames_.end(),[](const auto& frame){return frame.phase==Phase::Failed;})){
            error="producer rejection requires its actual failed execution and unsettled root";return false;
        }
        const bool rejected=diagnostic?producer->resolver->reject_owned(std::move(*diagnostic),error):producer->resolver->reject_out_of_memory(error);
        if(!rejected)return false;producer->settled=true;
        for(auto& frame:frames_){frame.phase=Phase::Failed;if(frame.execution)frame.execution->waiting.reset();}
        return true;
    }
public:
    bool reject_failed_producer(const Handle& handle,std::string diagnostic,std::string& error){return reject_failed_producer_impl(handle,&diagnostic,error);}
    bool reject_failed_producer_out_of_memory(const Handle& handle,std::string& error){return reject_failed_producer_impl(handle,nullptr,error);}
    bool bind_tasks(std::shared_ptr<ComponentTaskStore> tasks,std::string& error){
        error.clear();if(!enter(error))return false;Busy guard(busy_);
        if(task_owner_){
            if(task_owner_.get()==tasks.get())return true;
            error="Task binding cannot replace its retained owner";return false;
        }
        if(!program_owner_ || task_owner_ || frames_.size()!=1 || !frames_.back().execution ||
            frames_.back().phase!=Phase::Running || frames_.back().execution->entered || frames_.back().execution->pending ||
            !tasks || !tasks->belongs_to(*shapes_,*references_)){error="Task binding requires its unstarted exact job";return false;}
        task_owner_=std::move(tasks);return true;
    }
    bool bind_roots(std::shared_ptr<ConstructionRoots> roots,std::string& error){
        error.clear();if(!enter(error))return false;Busy guard(busy_);
        if(roots_owner_){
            if(roots_owner_.get()==roots.get())return true;
            error="construction-root binding cannot replace its retained owner";return false;
        }
        if(!program_owner_ || frames_.size()!=1 || !frames_.back().execution ||
            frames_.back().phase!=Phase::Running || frames_.back().execution->entered ||
            frames_.back().execution->pending || !roots || !roots->belongs_to(*references_)){
            error="construction-root binding requires an unstarted exact job";return false;
        }
        roots_owner_=std::move(roots);return true;
    }
    std::shared_ptr<ComponentReadyQueue::Token> issue_await(const Handle& handle,ComponentReadyQueue& queue,std::string& error,
        ComponentReadyQueue::Route route=ComponentReadyQueue::Route()){
        error.clear();if(!enter(error)||!valid(handle,error))return {};Busy guard(busy_);auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution || !task_owner_ ||
            !record.execution->pending || record.execution->pending->action!=Action::Await || record.execution->waiting){error="Await issue requires its deepest unissued suspension";return {};}
        auto& cursor=*record.execution;
        if (!validate_execution_identity(cursor,error)) return {};
        if (tiers_owner_ && cursor.identity && !tiers_owner_->validate_function_identity(
                cursor.function, *cursor.identity, error)) return {};
        const auto& function=*cursor.program->functions()[cursor.function].executable;
        const auto body_owner=cursor.program->executable_body(cursor.function);
        if(!body_owner){error="Await issue has no executable body";return {};}
        const auto& body=*body_owner;
        const auto& block=body.blocks[function.block_indices[cursor.block]];const auto& term=block.terminator;
        if(term.kind!=VJ_CPP_TERMINATOR_SUSPEND || cursor.instruction!=block.first_instruction+block.instruction_count || cursor.pending->instruction!=cursor.instruction){error="Await issue differs from its admitted terminator";return {};}
        std::shared_ptr<ComponentReadyQueue::Token> notification;
        try{handle.storage_->with_words(handle.memory_,[&](auto words){const auto& dimensions=record.layout->storage();auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
            ComponentValueAccess access(record.layout,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},words.subspan(dimensions.binding_offset,dimensions.binding_words));
            std::uint64_t payload;if(!access.scalar(term.value,payload,error)){record.phase=Phase::Failed;return;}
            const VjValue task{VJ_VALUE_TASK_HANDLE,references_->task_arena,payload};
            if(!task_owner_->validate(record.layout->ranges().values[term.value].shape,task,error)){record.phase=Phase::Failed;return;}
            auto token=queue.token(error,route);if(!token)return;
            if(!task_owner_->watch(task,token,error)){record.phase=Phase::Failed;return;}
            const auto& resume=body.blocks[function.block_indices[term.first_block]];
            const auto& operation=body.instructions[resume.first_instruction];
            cursor.waiting.emplace(task,std::move(token),term.value,term.first_block,
                resume.first_instruction,operation.result,operation.result_type,term.result_type_index);
            notification=cursor.waiting->notification;
        });}catch(...){record.phase=Phase::Failed;throw;}return notification;
    }
    // A Task can already be fulfilled when an async child completed in the
    // same scheduler turn. Resume directly in that case; returning through
    // Waiting would manufacture a notification and a second scheduler turn
    // for a continuation that has no external suspension.
    ReadyAwait complete_ready_await(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return ReadyAwait::Failed;Busy guard(busy_);auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution || !task_owner_ ||
            !record.execution->pending || record.execution->pending->action!=Action::Await){error="ready Await requires its deepest unissued suspension";return ReadyAwait::Failed;}
        auto& cursor=*record.execution;
        if (!validate_execution_identity(cursor,error)) {
            record.phase=Phase::Failed;
            return ReadyAwait::Failed;
        }
        // The scheduler probes this before issuing the notification.  With
        // no descriptor there is nothing to complete inline yet; let the
        // normal issue path authenticate and publish the suspension.
        if(!cursor.waiting)return ReadyAwait::Pending;
        if(cursor.waiting->await_value==UINT32_MAX ||
            cursor.waiting->resume_block==UINT32_MAX || cursor.waiting->resume_instruction==UINT32_MAX ||
            (cursor.waiting->result_type!=VJ_CPP_SCALAR_VOID && cursor.waiting->result_value==UINT32_MAX)){
            error="ready Await has no authenticated continuation descriptor";record.phase=Phase::Failed;return ReadyAwait::Failed;
        }
        const auto& waiting=*cursor.waiting;
        if(cursor.pending->instruction!=cursor.instruction){error="ready Await differs from its admitted terminator";record.phase=Phase::Failed;return ReadyAwait::Failed;}
        ReadyAwait ready=ReadyAwait::Pending;
        try{handle.storage_->with_words(handle.memory_,[&](auto words){const auto& dimensions=record.layout->storage();auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
            ComponentValueAccess access(record.layout,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},words.subspan(dimensions.binding_offset,dimensions.binding_words));
            std::uint64_t payload;if(!access.scalar(waiting.await_value,payload,error)){record.phase=Phase::Failed;ready=ReadyAwait::Failed;return;}
            const VjValue task{VJ_VALUE_TASK_HANDLE,references_->task_arena,payload};
            if(!task_owner_->validate(record.layout->ranges().values[waiting.await_value].shape,task,error)){record.phase=Phase::Failed;ready=ReadyAwait::Failed;return;}
            const auto state=task_owner_->state(task,error);if(!state){record.phase=Phase::Failed;ready=ReadyAwait::Failed;return;}
            if(!state){record.phase=Phase::Failed;ready=ReadyAwait::Failed;return;}
            if(*state==ComponentTaskStore::State::Pending){ready=ReadyAwait::Pending;return;}
            if(*state!=ComponentTaskStore::State::Fulfilled){
                if(*state==ComponentTaskStore::State::Rejected){auto diagnostic=task_owner_->diagnostic(task,error);if(diagnostic)error=diagnostic->empty()?"awaited Task was rejected":*diagnostic;}
                else error="awaited Task was cancelled";
                record.phase=Phase::Failed;ready=ReadyAwait::Failed;return;
            }
            const bool completed=task_owner_->borrow_result(task,[&](auto result,std::string& detail){
                if(waiting.result_type==VJ_CPP_SCALAR_VOID){if(!result.empty()){detail="Void Await received a payload";return false;}return true;}
                if(!waiting.result_type_index || !shapes_->graph().structurally_equivalent(record.layout->ranges().values[waiting.result_value].shape,waiting.result_type_index-1)){detail="Await destination canonical shape differs";return false;}
                return access.publish(waiting.result_value,result,detail);
            },error);
            if(!completed){record.phase=Phase::Failed;ready=ReadyAwait::Failed;return;}
            cursor.predecessor=cursor.block;cursor.block=waiting.resume_block;cursor.instruction=waiting.resume_instruction+1;cursor.entered=true;cursor.pending.reset();ready=ReadyAwait::Completed;
        });}catch(...){record.phase=Phase::Failed;throw;}
        return ready;
    }
    bool complete_await(const Handle& handle,const std::shared_ptr<ComponentReadyQueue::Token>& notification,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution || !record.execution->pending ||
            record.execution->pending->action!=Action::Await || !record.execution->waiting || !notification ||
            record.execution->waiting->notification.get()!=notification.get() || !notification->taken()){
            error="Await completion requires its exact dequeued notification";return false;
        }
        auto& cursor=*record.execution;
        if (!validate_execution_identity(cursor,error)) {
            record.phase=Phase::Failed;
            cursor.waiting.reset();
            return false;
        }
        if (!cursor.waiting || cursor.waiting->await_value==UINT32_MAX ||
            cursor.waiting->resume_block==UINT32_MAX || cursor.waiting->resume_instruction==UINT32_MAX ||
            (cursor.waiting->result_type!=VJ_CPP_SCALAR_VOID && cursor.waiting->result_value==UINT32_MAX)) {
            error="Await completion has no authenticated continuation descriptor";
            record.phase=Phase::Failed;
            cursor.waiting.reset();
            return false;
        }
        const auto& waiting=*cursor.waiting;
        if (cursor.pending->instruction!=cursor.instruction) {
            error="Await completion differs from its admitted terminator";
            record.phase=Phase::Failed;
            cursor.waiting.reset();
            return false;
        }
        try{
            const auto state=task_owner_->state(waiting.task,error);if(!state){record.phase=Phase::Failed;return false;}
            if(*state==ComponentTaskStore::State::Pending){error="Await completion Task is still pending";return false;}
            if(*state!=ComponentTaskStore::State::Fulfilled){
                if(*state==ComponentTaskStore::State::Rejected){auto diagnostic=task_owner_->diagnostic(waiting.task,error);if(!diagnostic){record.phase=Phase::Failed;return false;}error=diagnostic->empty()?"awaited Task was rejected":*diagnostic;}
                else error="awaited Task was cancelled";
                record.phase=Phase::Failed;cursor.waiting.reset();return false;
            }
            bool completed=false;
            handle.storage_->with_words(handle.memory_,[&](auto words){const auto& dimensions=record.layout->storage();auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
                ComponentValueAccess access(record.layout,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                    {flags,dimensions.values},{flags+dimensions.values,dimensions.values},words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},words.subspan(dimensions.binding_offset,dimensions.binding_words));
                completed=task_owner_->borrow_result(waiting.task,[&](auto result,std::string& detail){
                    if(waiting.result_type==VJ_CPP_SCALAR_VOID){if(!result.empty()){detail="Void Await received a payload";return false;}return true;}
                    if(!waiting.result_type_index || !shapes_->graph().structurally_equivalent(record.layout->ranges().values[waiting.result_value].shape,waiting.result_type_index-1)){detail="Await destination canonical shape differs";return false;}
                    return access.publish(waiting.result_value,result,detail);
                },error);
            });
            if(!completed){record.phase=Phase::Failed;return false;}
            const auto resume_block=waiting.resume_block;
            const auto resume_instruction=waiting.resume_instruction;
            cursor.waiting.reset();cursor.predecessor=cursor.block;cursor.block=resume_block;cursor.instruction=resume_instruction+1;cursor.entered=true;cursor.pending.reset();return true;
        }catch(...){record.phase=Phase::Failed;throw;}
    }
    bool cancel_await(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution || !record.execution->pending ||
            record.execution->pending->action!=Action::Await || !record.execution->waiting){error="Await cancellation requires its issued suspension";return false;}
        record.execution->waiting.reset();record.execution->pending.reset();record.phase=Phase::Failed;return true;
    }
    bool bind_module_state(std::shared_ptr<ComponentModuleState> state,std::string& error){
        error.clear();if(!enter(error))return false;Busy guard(busy_);
        if(module_owner_){
            if(module_owner_.get()==state.get())return true;
            error="module binding cannot replace its retained owner";return false;
        }
        if(!program_owner_ || module_owner_ || frames_.size()!=1 || !frames_.back().execution ||
            frames_.back().phase!=Phase::Running || frames_.back().execution->entered || frames_.back().execution->pending ||
            !state || !state->matches(*program_owner_,*references_)){error="module binding requires its unstarted exact job";return false;}
        module_owner_=std::move(state);return true;
    }
    bool bind_environments(std::shared_ptr<ComponentEnvironmentStore> environments,
        std::shared_ptr<ConstructionRoots> roots,std::string& error){
        error.clear();if(!enter(error))return false;Busy guard(busy_);
        if(environment_owner_){
            if(environment_owner_.get()==environments.get() && environment_roots_.get()==roots.get())return true;
            error="environment binding cannot replace its retained owners";return false;
        }
        if(!program_owner_ || environment_owner_ || frames_.size()!=1 || !frames_.back().execution ||
            frames_.back().phase!=Phase::Running || frames_.back().execution->entered || frames_.back().execution->pending ||
            !environments || !roots || !roots->idle() || !environments->belongs_to(*program_owner_,*references_,*roots)){
            error="environment binding requires its unstarted exact job";return false;
        }
        environment_owner_=std::move(environments);environment_roots_=std::move(roots);return true;
    }
    // Internal closure publication used by both the scheduler Effect owner
    // and the native baseline helper. The caller owns the busy guard; this
    // function deliberately does not re-enter the job or create a second
    // guard while native code is borrowing the same frame.
    bool complete_closure_impl(const Handle& handle,std::string& error){
        auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size()){error="closure completion frame is not deepest";return false;}
        if(record.phase!=Phase::Running){error="closure completion frame is not running";return false;}
        if(!record.execution){error="closure completion frame has no execution";return false;}
        if(record.execution->returned){error="closure completion frame already returned";return false;}
        if(!record.execution->pending){error="closure completion has no pending effect";return false;}
        if(record.execution->pending->action!=Action::Effect){error="closure completion pending action is not Effect";return false;}
        if(!environment_owner_){error="closure completion has no environment owner";return false;}
        auto& cursor=*record.execution;const auto& function=*cursor.program->functions()[cursor.function].executable;
        const auto body_owner=cursor.program->executable_body(cursor.function);
        if(!body_owner){error="closure completion has no executable body";return false;}
        const auto& instructions=body_owner->instructions;
        if(cursor.instruction>=instructions.size() || cursor.pending->instruction!=cursor.instruction ||
            instructions[cursor.instruction].opcode!=VJ_CPP_OPCODE_MAKE_CLOSURE){
            error="pending Effect is not an admitted closure creation";return false;
        }
        const auto site=function.closure_indices[cursor.instruction];
        if(site>=cursor.program->closure_sites().size()){error="closure creation has no frozen capture plan";return false;}
        const auto& plan=cursor.program->closure_sites()[site];const auto& op=instructions[cursor.instruction];bool completed=false;
        try{handle.storage_->with_words(handle.memory_,[&](auto words){const auto& dimensions=record.layout->storage();
            auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
            auto bindings=words.subspan(dimensions.binding_offset,dimensions.binding_words);
            ComponentValueAccess access(record.layout,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},bindings);
            for(const auto& capture:plan.captures){
                if(!capture.shared)continue;const auto local=function.local_base+capture.source_local;
                const auto binding=record.layout->binding_index(local);
                if(binding==UINT32_MAX){error="shared capture has no frozen binding (function="+
                    std::to_string(cursor.function)+", local="+std::to_string(local)+
                    ", localBase="+std::to_string(function.local_base)+
                    ", values="+std::to_string(record.layout->ranges().values.size())+
                    ", bindings="+std::to_string(record.layout->storage().binding_words)+")";return;}
                if(bindings[binding])continue;
                auto cell=environment_owner_->cell(capture.type_word,error);if(!cell)return;
                if(!access.with_value(local,[&](const auto& value){return environment_owner_->assign(*cell,value,error);},error))return;
                bindings[binding]=cell->payload;flags[local]=0;
            }
            auto closure=environment_owner_->build_closure(site,[&](auto& writer,auto& detail){
                for(const auto& capture:plan.captures){
                    const auto local=function.local_base+capture.source_local;
                    const auto binding=record.layout->binding_index(local);
                    const auto payload=binding==UINT32_MAX?0:bindings[binding];
                    if(payload){const VjValue cell{VJ_VALUE_HEAP_HANDLE,environment_owner_->cell_arena(),payload};
                        if(!(capture.shared?writer.share(cell,detail):writer.copy_cell(cell,detail)))return false;
                    }else{
                        if(capture.shared){detail="shared capture promotion did not publish its binding";return false;}
                        if(!access.with_value(local,[&](const auto& value){return writer.copy(value,detail);},detail))return false;
                    }
                }
                return true;
            },error);
            if(!closure)return;const std::uint64_t payload[]{closure->payload};
            if(!access.publish(op.result,payload,error))return;
            ++cursor.instruction;cursor.pending.reset();completed=true;
        });}catch(...){record.phase=Phase::Failed;throw;}
        if(!completed)record.phase=Phase::Failed;return completed;
    }
    bool complete_closure(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        return complete_closure_impl(handle,error);
    }
    bool complete_shared_local(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution || record.execution->returned ||
            !record.execution->pending || record.execution->pending->action!=Action::Effect || !environment_owner_){
            error="shared local completion requires its deepest pending Effect";return false;
        }
        auto& cursor=*record.execution;const auto& function=*cursor.program->functions()[cursor.function].executable;
        const auto body_owner=cursor.program->executable_body(cursor.function);
        if(!body_owner){error="shared local completion has no executable body";return false;}
        const auto& instructions=body_owner->instructions;
        if(cursor.instruction>=instructions.size() || cursor.pending->instruction!=cursor.instruction){
            error="shared local Effect has no exact admitted instruction";return false;
        }
        const auto& op=instructions[cursor.instruction];
        if((op.opcode!=VJ_CPP_OPCODE_LOAD_LOCAL && op.opcode!=VJ_CPP_OPCODE_STORE_LOCAL) ||
            op.local_slot>=function.shared_locals.size() || !function.shared_locals[op.local_slot]){
            error="pending Effect is not an admitted shared local transfer";return false;
        }
        const auto local=function.local_base+op.local_slot;
        const auto binding=record.layout->binding_index(local);
        if(binding==UINT32_MAX){error="shared local has no frozen binding slot";return false;}
        const auto type=*shapes_->graph().identity(record.layout->ranges().values[local].shape);
        bool completed=false;
        try{handle.storage_->with_words(handle.memory_,[&](auto words){const auto& dimensions=record.layout->storage();
            auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
            auto& payload=words[dimensions.binding_offset+binding];
            ComponentValueAccess access(record.layout,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},words.subspan(dimensions.binding_offset,dimensions.binding_words));
            VjValue cell{VJ_VALUE_HEAP_HANDLE,environment_owner_->cell_arena(),payload};
            if(payload){if(!environment_owner_->validate_cell(cell,type,error))return;}
            else{
                auto created=environment_owner_->cell(type,error);if(!created)return;cell=*created;
                if(op.opcode==VJ_CPP_OPCODE_LOAD_LOCAL && !access.with_value(local,[&](const auto& value){return environment_owner_->assign(cell,value,error);},error))return;
            }
            if(op.opcode==VJ_CPP_OPCODE_STORE_LOCAL){
                if(!access.with_value(op.left,[&](const auto& value){return environment_owner_->assign(cell,value,error);},error))return;
            }else{
                if(!environment_owner_->borrow_cell(cell,[&](auto input,auto& detail){return access.publish(op.result,input,detail);},error))return;
            }
            payload=cell.payload;flags[local]=0;completed=true;
            ++cursor.instruction;cursor.pending.reset();
        });}catch(...){record.phase=Phase::Failed;throw;}
        if(!completed)record.phase=Phase::Failed;return completed;
    }
    bool complete_global_effect(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution || record.execution->returned ||
            !record.execution->pending || record.execution->pending->action!=Action::Effect || !module_owner_){error="global completion requires its deepest pending Effect";return false;}
        auto& cursor=*record.execution;
        const auto body_owner=cursor.program->executable_body(cursor.function);
        if(!body_owner){error="global completion has no executable body";return false;}
        const auto& instructions=body_owner->instructions;
        if(cursor.instruction>=instructions.size() || cursor.pending->instruction!=cursor.instruction ||
            (instructions[cursor.instruction].opcode!=VJ_CPP_OPCODE_LOAD_GLOBAL && instructions[cursor.instruction].opcode!=VJ_CPP_OPCODE_STORE_GLOBAL)){
            error="pending Effect is not an admitted global transfer";return false;
        }
        bool completed=false;
        try{handle.storage_->with_words(handle.memory_,[&](auto words){const auto& dimensions=record.layout->storage();auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
            ComponentValueAccess access(record.layout,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},words.subspan(dimensions.binding_offset,dimensions.binding_words));
            completed=module_owner_->execute(instructions[cursor.instruction],access,error);
            if(completed){++cursor.instruction;cursor.pending.reset();}else record.phase=Phase::Failed;
        });}catch(...){record.phase=Phase::Failed;throw;}return completed;
    }
    std::optional<KernelCompletion> complete_allocating_kernel(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return {};Busy guard(busy_);auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution || record.execution->returned ||
            !record.execution->pending || record.execution->pending->action!=Action::Effect || !operations_owner_){
            error="allocating completion requires its deepest pending Effect";return {};
        }
        auto& cursor=*record.execution;const auto& function=*cursor.program->functions()[cursor.function].executable;
        if(cursor.instruction>=function.operations.size() || cursor.pending->instruction!=cursor.instruction ||
            !ComponentJobOperations::allocating_kernel(function.operations[cursor.instruction])){
            error="pending Effect is not an admitted allocating kernel";return {};
        }
        const auto& operation=function.operations[cursor.instruction];const auto& layout=*record.layout;
        std::optional<KernelCompletion> result;
        try{handle.storage_->with_words(handle.memory_,[&](auto words){
            const auto& dimensions=layout.storage();auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
            ComponentValueAccess access(record.layout,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},words.subspan(dimensions.binding_offset,dimensions.binding_words));
            const auto demand=operations_owner_->allocation_entries(operation,access,error);
            if(!demand){record.phase=Phase::Failed;return;}
            const auto available=operations_owner_->heap_->available_entries(error);
            if(!available){record.phase=Phase::Failed;return;}
            if(*demand>*available){
                if(cursor.allocation_retry){error="allocating kernel capacity exhausted after its collection retry";record.phase=Phase::Failed;return;}
                cursor.allocation_retry=true;result=KernelCompletion::NeedsCollection;return;
            }
            if(!operations_owner_->execute(operation,access,error,true)){record.phase=Phase::Failed;return;}
            ++cursor.instruction;cursor.pending.reset();cursor.allocation_retry=false;result=KernelCompletion::Completed;
        });}catch(...){record.phase=Phase::Failed;throw;}
        return result;
    }

    // Native direct-call admission is deliberately narrower than general
    // execution. It accepts the current function body when its instructions
    // are executable by the native baseline emitter. A direct callee is its
    // own admission decision: synchronous native callees are recursively
    // proved, while async callees cross one explicit fused activation
    // boundary; managed calls and mutable shared locals remain outside it.
    bool native_direct_call_eligible(std::uint32_t function,std::string& error) const {
        std::uint32_t rejection_reason=0;
        const auto reject_eligibility=[&](std::uint32_t reason,std::uint32_t culprit){
            if(rejection_reason==0){
                rejection_reason=reason;
                if(cost_profile_){
                    cost_profile_->record_native_direct_eligibility_reject(reason);
                    cost_profile_->record_native_direct_eligibility_target(reason,culprit);
                    cost_profile_->record_native_direct_eligibility_root(reason,function);
                }
            }
            return false;
        };
        if (!program_owner_ || function >= program_owner_->functions().size()) return reject_eligibility(1,function);
        std::vector<std::uint8_t> state(program_owner_->functions().size(),0);
        std::function<bool(std::uint32_t)> visit = [&](std::uint32_t index) -> bool {
            if (index >= state.size()) return reject_eligibility(2,index);
            if (state[index] == 1) return reject_eligibility(3,index);
            if (state[index] == 2) return true;
            // Native admission consumes the immutable call-site catalog at the
            // callback boundary. Managed calls remain scheduler-owned; async
            // calls are admitted only as explicit fused activation boundaries.
            std::string plan_error;
            if (!program_owner_->ensure_function_plan(index, plan_error)) {
                error = std::move(plan_error);
                return reject_eligibility(4,index);
            }
            state[index] = 1;
            const auto& layout = *program_owner_->functions()[index].executable;
            // An asynchronous function may still have a native prefix. Its
            // suspend terminator and asynchronous direct calls are explicit
            // scheduler boundaries in the native ABI; only the managed body
            // after that boundary remains outside this proof.
            if (!layout.target || index >= program_owner_->functions().size()) {
                state[index] = 0; return reject_eligibility(4,index);
            }
            if (std::any_of(layout.shared_locals.begin(),layout.shared_locals.end(),[](std::uint8_t value){return value!=0;})) {
                state[index] = 0; return reject_eligibility(5,index);
            }
            const auto body_owner = program_owner_->executable_body(index);
            if(!body_owner){state[index]=0;return reject_eligibility(4,index);}
            const auto& body = *body_owner;
            std::unordered_map<std::uint32_t,std::size_t> block_indices;
            block_indices.reserve(body.blocks.size());
            for (std::size_t block_index=0;block_index<body.blocks.size();++block_index) {
                if (!block_indices.emplace(body.blocks[block_index].id,block_index).second) {
                    state[index]=0; return reject_eligibility(6,index);
                }
            }
            std::unordered_set<std::uint32_t> visiting_blocks,visited_blocks;
            std::function<bool(std::uint32_t)> visit_block = [&](std::uint32_t block_id) -> bool {
                if (visited_blocks.contains(block_id)) return true;
                // A back edge is an ordinary synchronous loop. It is not a
                // scheduler boundary; the first visit already authenticates
                // the loop body and its terminator before execution.
                if (visiting_blocks.contains(block_id)) return true;
                visiting_blocks.insert(block_id);
                const auto found=block_indices.find(block_id);
                if (found==block_indices.end()) return reject_eligibility(7,index);
                const auto& block=body.blocks[found->second];
                const auto begin=static_cast<std::size_t>(block.first_instruction);
                const auto end=begin+block.instruction_count;
                if (end>body.instructions.size() || end>layout.operations.size()) return reject_eligibility(8,index);
                for (std::size_t instruction_index=begin;instruction_index<end;++instruction_index) {
                    const auto& instruction=body.instructions[instruction_index];
                // Admission must use the same instruction capability set as
                // the native linear emitter.  A boundary or undecodable
                // instruction cannot be executed by the caller-owned
                // activation; rejecting it here prevents the emitter from
                // running a prefix and repeating that work in a managed
                // child frame.
                if (instruction_index >= layout.native_instructions.size()) {
                    state[index]=0; return reject_eligibility(8,index);
                }
                const auto native_kind = layout.native_instructions[instruction_index].kind;
                const bool runtime_boundary_opcode =
                    instruction.opcode == VJ_CPP_OPCODE_PHI ||
                    instruction.opcode == VJ_CPP_OPCODE_CALL_HOST ||
                    instruction.opcode == VJ_CPP_OPCODE_RECORD_PRIMITIVE ||
                    instruction.opcode == VJ_CPP_OPCODE_ARRAY_PRIMITIVE ||
                    instruction.opcode == VJ_CPP_OPCODE_NEGATE_INT ||
                    instruction.opcode == VJ_CPP_OPCODE_NOT_BOOL ||
                    instruction.opcode == VJ_CPP_OPCODE_NEGATE_FLOAT;
                if ((native_kind == CheckedComponentProgram::NativeInstruction::Kind::Invalid &&
                     !runtime_boundary_opcode) ||
                    (native_kind == CheckedComponentProgram::NativeInstruction::Kind::Boundary &&
                     !runtime_boundary_opcode)) {
                    if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                    state[index]=0; return reject_eligibility(9,index);
                }
                // The native helper ABI can execute an operation plan without
                // leaving the caller-owned activation when it is nonallocating
                // and has no managed-reference result. Reference-producing
                // plans remain at the managed boundary until their publication
                // contract is explicitly admitted by the native ABI.
                const auto& operation = layout.operations[instruction_index];
                if (operation.kind() != ComponentOperationPlan::Kind::Boundary &&
                    (!operation.nonallocating() || !operations_owner_ ||
                     operations_owner_->result_contains_references(operation))) {
                    if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                    state[index]=0; return reject_eligibility(14,index);
                }
                switch (instruction.opcode) {
                case VJ_CPP_OPCODE_BOOL_CONSTANT: case VJ_CPP_OPCODE_INT_CONSTANT:
                case VJ_CPP_OPCODE_FLOAT_CONSTANT: case VJ_CPP_OPCODE_FUNCTION_ID:
                case VJ_CPP_OPCODE_PHI:
                case VJ_CPP_OPCODE_LOAD_LOCAL: case VJ_CPP_OPCODE_STORE_LOCAL:
                case VJ_CPP_OPCODE_LOAD_GLOBAL:
                    if(instruction.opcode==VJ_CPP_OPCODE_LOAD_GLOBAL && !module_owner_){
                        state[index]=0; return reject_eligibility(11,index);
                    }
                    break;
                case VJ_CPP_OPCODE_ADD_INT: case VJ_CPP_OPCODE_SUBTRACT_INT:
                case VJ_CPP_OPCODE_MULTIPLY_INT: case VJ_CPP_OPCODE_LESS_THAN_INT:
                case VJ_CPP_OPCODE_EQUAL_INT: case VJ_CPP_OPCODE_EQUAL_BOOL:
                case VJ_CPP_OPCODE_NEGATE_INT: case VJ_CPP_OPCODE_NOT_BOOL:
                case VJ_CPP_OPCODE_ADD_FLOAT: case VJ_CPP_OPCODE_SUBTRACT_FLOAT:
                case VJ_CPP_OPCODE_MULTIPLY_FLOAT: case VJ_CPP_OPCODE_DIVIDE_FLOAT:
                case VJ_CPP_OPCODE_NEGATE_FLOAT: case VJ_CPP_OPCODE_LESS_THAN_FLOAT:
                case VJ_CPP_OPCODE_EQUAL_FLOAT:
                case VJ_CPP_OPCODE_INT_TO_FLOAT:
                    break;
                case VJ_CPP_OPCODE_CALL_HOST:
                    // The native host helper never performs an effectful host
                    // call in the borrowed activation. It returns Handoff
                    // with the cursor still on this instruction, and the
                    // checked scheduler executes that instruction exactly
                    // once. This is the resumable native/managed boundary;
                    // requiring an inline host implementation here would
                    // incorrectly demote every effectful function before its
                    // native prefix can run.
                    if (!inline_host_) {
                        if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                        state[index]=0; return reject_eligibility(13,index);
                    }
                    break;
                case VJ_CPP_OPCODE_RECORD_PRIMITIVE: case VJ_CPP_OPCODE_ARRAY_PRIMITIVE: {
                    // The immutable operation plan is the typed proof for
                    // aggregate reads, lengths, and nonallocating string
                    // operations. Native execution already dispatches these
                    // plans through their specialized helpers; rejecting
                    // them here would turn every typed access into a job
                    // boundary merely because it is not a scalar opcode.
                    // An allocating plan is different: discovering the
                    // allocation only after entering native code would
                    // execute a partial body and then repeat it in a managed
                    // frame. Publish that capability boundary here.
                    // A bounded allocation can still mutate the heap before a
                    // later nested call forces managed fallback, which would
                    // replay the body.
                    // Keep every allocating operation behind the managed
                    // frame boundary until native deoptimization can resume
                    // after the last committed instruction.
                    if (ComponentJobOperations::requires_allocation(layout.operations[instruction_index]) ||
                        (!layout.operations[instruction_index].nonallocating() &&
                         !(instruction.opcode==VJ_CPP_OPCODE_CALL_HOST && inline_host_))) {
                        if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                        state[index]=0; return reject_eligibility(10,index);
                    }
                    break;
                case VJ_CPP_OPCODE_STRING_CONSTANT:
                    // Literal-pool entries are immutable rooted references.
                    // The operation plan carries the authenticated pool key,
                    // so this is the one reference-producing operation that
                    // may remain in the native activation.
                    break;
                }
                case VJ_CPP_OPCODE_MAKE_CLOSURE:
                    // The native closure helper publishes through the same
                    // environment owner and frozen capture plan as the
                    // checked Effect path.  It is safe to admit only after
                    // that owner is bound; invocation of the resulting
                    // closure still remains a separate managed call edge.
                    if(!environment_owner_ || instruction_index>=layout.closure_indices.size() ||
                        layout.closure_indices[instruction_index]==SIZE_MAX ||
                        layout.closure_indices[instruction_index]>=program_owner_->closure_sites().size()){
                        state[index]=0; return reject_eligibility(11,index);
                    }
                    break;
                case VJ_CPP_OPCODE_CALL_DIRECT:
                    // Native synchronous callees use the same borrowed
                    // activation and authenticated parameter-transfer table
                    // as the linear native executor. Admit only that
                    // dispatch class and recursively authenticate the callee;
                    // asynchronous or managed calls remain scheduler-owned
                    // boundaries and cannot be entered from native code.
                    if (instruction_index >= layout.direct_indices.size() ||
                        layout.direct_indices[instruction_index] == SIZE_MAX ||
                        layout.direct_indices[instruction_index] >= program_owner_->direct_sites().size()) {
                        state[index]=0; return reject_eligibility(11,index);
                    }
                    {
                        const auto& site = program_owner_->direct_sites()[layout.direct_indices[instruction_index]];
                        // A synchronous native target is recursively admitted.
                        // An asynchronous target is an explicit fused
                        // activation boundary. Managed targets remain outside
                        // the native proof and use the managed-call boundary.
                        if (site.resolved_target == UINT32_MAX || !site.site ||
                            (site.dispatch_class != CheckedComponentProgram::DirectDispatchClass::NativeSynchronous &&
                             site.dispatch_class != CheckedComponentProgram::DirectDispatchClass::Asynchronous)) {
                            state[index]=0; return reject_eligibility(11,index);
                        }
                        if (site.dispatch_class == CheckedComponentProgram::DirectDispatchClass::NativeSynchronous &&
                            !visit(site.resolved_target)) {
                            state[index]=0; return reject_eligibility(11,index);
                        }
                    }
                    break;
                default:
                    if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                    state[index] = 0; return reject_eligibility(12,index);
                }
                }
                const auto& terminator=block.terminator;
                bool successor_ok=true;
                switch (terminator.kind) {
                case VJ_CPP_TERMINATOR_RETURN: break;
                case VJ_CPP_TERMINATOR_BRANCH:
                    successor_ok=visit_block(terminator.first_block); break;
                case VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH:
                    successor_ok=visit_block(terminator.first_block) && visit_block(terminator.second_block); break;
                case VJ_CPP_TERMINATOR_SUSPEND:
                    successor_ok=layout.target->asynchronous(); break;
                case VJ_CPP_TERMINATOR_FAILURE:
                    successor_ok=false; break;
                default: successor_ok=false; break;
                }
                visiting_blocks.erase(block_id);
                if (!successor_ok) return reject_eligibility(12,index);
                visited_blocks.insert(block_id);
                return true;
            };
            if (!visit_block(body.descriptor.entry_block)) { state[index]=0; return reject_eligibility(13,index); }
            state[index] = 2;
            // Publish successful proofs for every synchronously reachable
            // native callee. Native execution may enter those callees from
            // the borrowed activation without another allocation-capable
            // admission boundary.
            if (native_direct_eligibility_cache_ &&
                index < native_direct_eligibility_cache_->size())
                (*native_direct_eligibility_cache_)[index] = 1;
            return true;
        };
        if (!visit(function)) {
            error.clear();
            return false;
        }
        return true;
    }


    // Execute a proven one-block synchronous body in a caller-owned native
    // activation. The activation uses the existing typed storage owner, but
    // does not publish an Incoming edge, scheduler phase, cursor, or Task.
    // Any unsupported operation returns nullopt so the ordinary managed-call
    // boundary remains the sole fallback for effects and control transfer.
    std::optional<bool> run_native_linear_body_call(ComponentValueAccess& caller_access,
        const CheckedFunctionTables& caller_body,const CheckedComponentProgram::FunctionLayout& caller_layout,
        std::uint32_t instruction,std::uint32_t target,std::uint64_t& remaining,std::string& error,
        std::uint32_t depth=0) {
        // A synchronous call cycle must fall back to the managed boundary. The
        // instruction budget is charged only after a body returns, so it cannot
        // protect this recursive expansion by itself.
        constexpr std::uint32_t kMaxNativeLinearDepth=32;
        const auto reject_linear=[&](std::uint32_t reason){
            if(cost_profile_)cost_profile_->record_native_linear_reject(reason);
            return std::optional<bool>{};
        };
        if(depth>=kMaxNativeLinearDepth)return reject_linear(1);
        std::uint64_t local_remaining=remaining;
        if(target>=program_owner_->functions().size() || instruction>=caller_body.instructions.size() ||
            instruction>=caller_layout.direct_indices.size() ||
            caller_body.instructions[instruction].opcode!=VJ_CPP_OPCODE_CALL_DIRECT)
            return reject_linear(2);
        const auto site_index=caller_layout.direct_indices[instruction];
        if(site_index==SIZE_MAX || site_index>=program_owner_->direct_sites().size())return reject_linear(2);
        const auto& admitted=program_owner_->direct_sites()[site_index];
        if(!admitted.site || !admitted.native_activation_candidate)return reject_linear(2);
        // The native direct helper has already resolved and authenticated the
        // target before entering this fast path. Nested calls carry the same
        // target from the admitted NativeInstruction. Re-resolving the site
        // here repeated package-map work on every invocation; the immutable
        // checked metadata is the publication-time source of truth.
        if(admitted.resolved_target==UINT32_MAX ||
            (target!=admitted.target && target!=admitted.resolved_target))return reject_linear(2);
        target=admitted.resolved_target;
        const auto& target_layout=*program_owner_->functions()[target].executable;
        const auto body_owner=program_owner_->executable_body(target);
        if(!body_owner)return reject_linear(2);
        const auto& body=*body_owner;
        ComponentCostProfile::Scope native_call_scope(cost_profile_,ComponentCostProfile::Phase::Call,target);
        if(body.blocks.size()>64)return reject_linear(4);
        if(local_remaining<body.instructions.size()+3 || body.blocks.size()>64)
            return reject_linear(4);
        const auto& call=caller_body.instructions[instruction];
        std::string detail;
        auto& activation=acquire_native_activation(target_layout.frame,depth);
        NativeActivationScope activation_scope(activation);
        bool completed=false,unsupported=false,body_reason_recorded=false;
        {
            if(!activation.access){
                error="native activation has no cached value access";
                return false;
            }
            auto& access=*activation.access;
            if(!transfer_admitted_arguments(access,caller_access,
                std::span<const CheckedComponentProgram::NativeParameterMove>(admitted.native_parameter_moves),detail))return false;
            auto execute=[&](){
                const auto reject_body=[&](std::uint32_t reason){
                    unsupported=true;
                    body_reason_recorded=true;
                    if(cost_profile_)cost_profile_->record_native_linear_body_reason(reason);
                };
                const auto& value_ranges=target_layout.frame->ranges().values;
                const auto scalar_read=[&](std::uint32_t value,std::uint64_t& output){
                    if(value>=value_ranges.size()){detail="admitted scalar read names an absent value";return false;}
                    return access.scalar_admitted(value,value_ranges[value],output,detail);
                };
                const auto scalar_read_frozen=[&](const NativeValueSlot& slot,std::uint64_t& output){
                    return access.scalar_admitted(slot,output,detail);
                };
                const auto scalar_write_frozen=[&](const NativeValueSlot& slot,std::uint64_t output){
                    return access.publish_scalar_admitted(slot,output,detail);
                };
                const auto copy_frozen=[&](const NativeValueSlot& destination,
                    const NativeValueSlot& source){
                    return access.copy_admitted(destination,source,detail);
                };
                auto find_block=[&](std::uint32_t id)->std::optional<std::size_t>{
                    if(id>=target_layout.block_indices.size())return std::nullopt;
                    const auto candidate=target_layout.block_indices[id];
                    if(candidate>=body.blocks.size())return std::nullopt;
                    return candidate;
                };
                auto block_index=find_block(body.descriptor.entry_block);
                if(!block_index){reject_body(1);return;}
                std::uint32_t predecessor=UINT32_MAX;
                std::size_t steps=0;
                // Loops are ordinary synchronous work, not a scheduler edge.
                // Charge every executed instruction against the native budget
                // and keep only a hard safety ceiling for malformed admitted
                // control flow.
                const std::size_t max_steps=static_cast<std::size_t>(local_remaining);
                while(block_index){
                    const auto& block=body.blocks[*block_index];
                    const auto& block_plan=target_layout.blocks[*block_index];
                    if(predecessor!=UINT32_MAX){
                        if(!block_plan.incoming.empty()){
                            const auto incoming=block_plan.incoming.find(predecessor);
                            if(incoming==block_plan.incoming.end()){reject_body(2);return;}
                            for(const auto transfer:incoming->second){
                                const auto input=access.read(transfer.source,detail);
                                if(input.empty() && !detail.empty())return;
                                if(!access.publish(transfer.destination,input,detail))return;
                            }
                        }
                    }
                    const auto begin=static_cast<std::size_t>(block_plan.first_non_phi);
                    const auto end=static_cast<std::size_t>(block.first_instruction)+block.instruction_count;
                    if(begin>end || end>body.instructions.size() || end>target_layout.operations.size()){
                        reject_body(3);return;
                    }
                    for(std::size_t index=begin;index<end;++index){
                    const auto& op=body.instructions[index];
                    if(index>=target_layout.native_instructions.size()){
                        reject_body(4);return;
                    }
                    const auto& decoded_instruction=target_layout.native_instructions[index];
                    const auto decoded=decoded_instruction.kind;
                    if(steps>=max_steps || local_remaining==0){reject_body(5);return;}
                    ++steps;--local_remaining;
                    if(decoded==CheckedComponentProgram::NativeInstruction::Kind::DirectCall){
                        if (!native_direct_eligibility_cache_ ||
                            decoded_instruction.target >= native_direct_eligibility_cache_->size()) {
                            reject_body(13); return;
                        }
                        auto& nested_eligibility =
                            (*native_direct_eligibility_cache_)[decoded_instruction.target];
                        if (!nested_eligibility) {
                            std::string nested_error;
                            nested_eligibility = native_direct_call_eligible(
                                decoded_instruction.target, nested_error) ? 1 : 2;
                        }
                        if (nested_eligibility != 1) {
                            reject_body(14); return;
                        }
                        const auto nested=run_native_linear_body_call(access,body,target_layout,
                            static_cast<std::uint32_t>(index),decoded_instruction.target,local_remaining,detail,depth+1);
                        if(!nested){unsupported=true;if(cost_profile_)cost_profile_->record_native_linear_reject_opcode(op.opcode);return;}
                        if(!*nested)return;
                        continue;
                    }
                    if(decoded==CheckedComponentProgram::NativeInstruction::Kind::StoreLocal){
                        if(!copy_frozen(decoded_instruction.result_slot,decoded_instruction.left_slot))return;
                        continue;
                    }
                    if(op.result==UINT32_MAX){unsupported=true;if(cost_profile_)cost_profile_->record_native_linear_reject_opcode(op.opcode);return;}
                    const auto& plan=target_layout.operations[index];
                    if(decoded!=CheckedComponentProgram::NativeInstruction::Kind::Boundary &&
                       decoded!=CheckedComponentProgram::NativeInstruction::Kind::ScalarConstant &&
                       decoded!=CheckedComponentProgram::NativeInstruction::Kind::FunctionConstant &&
                       decoded!=CheckedComponentProgram::NativeInstruction::Kind::ScalarBinary &&
                       decoded!=CheckedComponentProgram::NativeInstruction::Kind::ScalarUnary &&
                       decoded!=CheckedComponentProgram::NativeInstruction::Kind::FloatBinary &&
                       decoded!=CheckedComponentProgram::NativeInstruction::Kind::LoadLocal &&
                       decoded!=CheckedComponentProgram::NativeInstruction::Kind::LoadGlobal){
                        if(decoded==CheckedComponentProgram::NativeInstruction::Kind::AggregateCopy){
                            if(plan.operands().size()!=1 || !copy_frozen(decoded_instruction.result_slot,decoded_instruction.left_slot))return;
                        }else if(decoded==CheckedComponentProgram::NativeInstruction::Kind::NonallocatingPlan){
                            // A fixed-shape aggregate copy is already fully
                            // described by the frozen operation plan. Keep it
                            // on the admitted typed-slot path instead of
                            // re-entering the generic operation dispatcher,
                            // which repeats value discovery and publication
                            // checks for every word.
                            if(!operations_owner_ ||
                                operations_owner_->result_contains_references(plan) ||
                                !operations_owner_->execute_native_admitted(plan,access,detail))return;
                        }else if(decoded==CheckedComponentProgram::NativeInstruction::Kind::InlineString){
                            unsupported=true;if(cost_profile_)cost_profile_->record_native_linear_reject_opcode(op.opcode);return;
                        }else if(ComponentJobOperations::requires_allocation(plan)){
                            // The bounded kernel performs the demand check
                            // before publication and returns Handoff when
                            // collection or more capacity would be required.
                            // This keeps the reusable activation outside the
                            // collector root map while allowing the same
                            // non-collecting allocation fast path used by the
                            // generic native boundary.
                            unsupported=true;if(cost_profile_)cost_profile_->record_native_linear_reject_opcode(op.opcode);return;
                        }else{unsupported=true;if(cost_profile_)cost_profile_->record_native_linear_reject_opcode(op.opcode);return;}
                        continue;
                    }
                    if(op.opcode==VJ_CPP_OPCODE_CALL_HOST){
                        unsupported=true;if(cost_profile_)cost_profile_->record_native_linear_reject_opcode(op.opcode);return;
                    }
                    std::uint64_t left=0,right=0,value=0;bool reference_value=false;
                    if(decoded==CheckedComponentProgram::NativeInstruction::Kind::ScalarConstant){
                        value=std::bit_cast<std::uint64_t>(op.immediate);
                    }else if(decoded==CheckedComponentProgram::NativeInstruction::Kind::FunctionConstant){
                        value=std::bit_cast<std::uint64_t>(op.immediate);reference_value=true;
                    }else if(decoded==CheckedComponentProgram::NativeInstruction::Kind::LoadLocal){
                        if(!copy_frozen(decoded_instruction.result_slot,decoded_instruction.left_slot))return;continue;
                    }else if(decoded==CheckedComponentProgram::NativeInstruction::Kind::LoadGlobal){
                        if(!module_owner_ || !module_owner_->execute(op,access,detail))return;
                        continue;
                    }else if(decoded==CheckedComponentProgram::NativeInstruction::Kind::ScalarBinary){
                        if(!scalar_read_frozen(decoded_instruction.left_slot,left)||
                           !scalar_read_frozen(decoded_instruction.right_slot,right))return;
                        switch(decoded_instruction.binary){
                        case CheckedComponentProgram::NativeInstruction::Binary::AddInt:value=left+right;break;
                        case CheckedComponentProgram::NativeInstruction::Binary::SubtractInt:value=left-right;break;
                        case CheckedComponentProgram::NativeInstruction::Binary::MultiplyInt:value=left*right;break;
                        case CheckedComponentProgram::NativeInstruction::Binary::LessThanInt:value=std::bit_cast<std::int64_t>(left)<std::bit_cast<std::int64_t>(right);break;
                        default:value=left==right;break;
                        }
                    }else if(decoded==CheckedComponentProgram::NativeInstruction::Kind::FloatBinary){
                        if(!scalar_read_frozen(decoded_instruction.left_slot,left)||
                           !scalar_read_frozen(decoded_instruction.right_slot,right))return;
                        switch(decoded_instruction.binary){
                        case CheckedComponentProgram::NativeInstruction::Binary::AddFloat:value=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)+std::bit_cast<double>(right));break;
                        case CheckedComponentProgram::NativeInstruction::Binary::SubtractFloat:value=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)-std::bit_cast<double>(right));break;
                        case CheckedComponentProgram::NativeInstruction::Binary::MultiplyFloat:value=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)*std::bit_cast<double>(right));break;
                        case CheckedComponentProgram::NativeInstruction::Binary::DivideFloat:value=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)/std::bit_cast<double>(right));break;
                        case CheckedComponentProgram::NativeInstruction::Binary::LessThanFloat:value=std::bit_cast<double>(left)<std::bit_cast<double>(right);break;
                        default:value=std::bit_cast<double>(left)==std::bit_cast<double>(right);break;
                        }
                    }else if(decoded==CheckedComponentProgram::NativeInstruction::Kind::ScalarUnary){
                        if(!scalar_read_frozen(decoded_instruction.left_slot,left))return;
                        value=std::bit_cast<std::uint64_t>(static_cast<double>(std::bit_cast<std::int64_t>(left)));
                    }else if(op.opcode==VJ_CPP_OPCODE_NEGATE_INT || op.opcode==VJ_CPP_OPCODE_NOT_BOOL){
                        if(!scalar_read_frozen(decoded_instruction.left_slot,left))return;value=op.opcode==VJ_CPP_OPCODE_NEGATE_INT?std::uint64_t{0}-left:left==0;
                    }else if(op.opcode==VJ_CPP_OPCODE_NEGATE_FLOAT){
                        if(!scalar_read_frozen(decoded_instruction.left_slot,left))return;value=std::bit_cast<std::uint64_t>(-std::bit_cast<double>(left));
                    }else{
                        unsupported=true;if(cost_profile_)cost_profile_->record_native_linear_reject_opcode(op.opcode);return;
                    }
                    if(reference_value){if(!access.publish_reference(op.result,value,detail))return;}
                    else if(!scalar_write_frozen(decoded_instruction.result_slot,value))return;
                    }
                    if(steps>=max_steps || local_remaining==0){unsupported=true;return;}
                    ++steps;--local_remaining;
                    const auto& terminator=block.terminator;
                    if(terminator.kind==VJ_CPP_TERMINATOR_BRANCH){
                        predecessor=block.id;block_index=find_block(terminator.first_block);continue;
                    }
                    if(terminator.kind==VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH){
                        std::uint64_t condition=0;
                        if(!scalar_read(terminator.value,condition))return;
                        predecessor=block.id;block_index=find_block(condition?terminator.first_block:terminator.second_block);continue;
                    }
                    if(terminator.kind!=VJ_CPP_TERMINATOR_RETURN){reject_body(6);return;}
                    if(body.descriptor.result_type!=VJ_CPP_SCALAR_VOID && terminator.value==UINT32_MAX){reject_body(7);return;}
                    if(call.result!=UINT32_MAX){
                        const auto output=access.read(terminator.value,detail);
                        if(output.empty() && !detail.empty())return;
                        if(!caller_access.publish(call.result,output,detail))return;
                    }
                    completed=true;break;
                }
            };
            const auto execution_start=cost_profile_ ? cost_profile_->diagnostic_clock() : 0;
            execute();
            if(cost_profile_){
                const auto execution_end=cost_profile_->diagnostic_clock();
                if(execution_end<execution_start)std::terminate();
                // Inclusive by design: nested admitted bodies remain part of
                // the caller's native execution envelope. Parameter transfer
                // is measured separately, so this split exposes whether the
                // boundary or the body dominates without changing execution.
                cost_profile_->record_native_linear_execution_cpu(execution_end-execution_start);
            }
        }
        if(unsupported){
            error.clear();
            if(cost_profile_){
                if(!body_reason_recorded)cost_profile_->record_native_linear_body_reason(8);
                cost_profile_->record_native_linear_reject(7);
            }
            return std::nullopt;
        }
        if(!completed){
            if(cost_profile_){cost_profile_->record_native_linear_reject(8);cost_profile_->record_native_linear_failure(detail);}
            error.clear();return false;
        }
        remaining=local_remaining;
        if(cost_profile_)cost_profile_->record_native_linear_body_completion();
        return true;
    }

    // Execute a structurally pure synchronous body through its published
    // machine entry. The body may contain ordinary branches, but it cannot
    // cross a host, allocation, reference, closure, PHI, or nested-call
    // boundary. Its temporary typed activation is therefore invisible to the
    // scheduler and collector. More general calls use the checked boundary.
    std::optional<bool> run_native_machine_call(const Handle& caller,
        ComponentValueAccess& caller_access,std::uint32_t instruction,
        std::uint32_t target,std::uint64_t& remaining,std::string& error) {
        const auto unsupported = [&]() -> std::optional<bool> { error.clear(); return std::nullopt; };
        if (!tiers_owner_ || target >= program_owner_->functions().size() ||
            caller.slot_ >= frames_.size() || !frames_[caller.slot_].execution)
            return unsupported();
        if (!program_owner_->ensure_function_plan(target, error)) return false;
        const auto& caller_execution = *frames_[caller.slot_].execution;
        const auto& caller_layout = *program_owner_->functions()[caller_execution.function].executable;
        if (instruction >= caller_layout.direct_indices.size()) return unsupported();
        const auto site_index = caller_layout.direct_indices[instruction];
        if (site_index == SIZE_MAX || site_index >= program_owner_->direct_sites().size()) return unsupported();
        const auto& site = program_owner_->direct_sites()[site_index];
        if (site.resolved_target == UINT32_MAX ||
            (site.resolved_target != target && site.target != target) ||
            !site.native_activation_candidate ||
            (site.native_parameter_moves.empty() &&
             program_owner_->functions()[target].executable->target &&
             !program_owner_->functions()[target].executable->target->parameters().empty()))
            return unsupported();
        const auto& target_layout = *program_owner_->functions()[target].executable;
        const auto body_ptr = program_owner_->executable_body(target);
        if (!body_ptr) return unsupported();
        const auto& body = *body_ptr;
        if (body.descriptor.asynchronous || body.blocks.empty() || body.blocks.size() > 64)
            return unsupported();
        // Native control flow already carries authenticated block edges. Only
        // reject joins that require materialising PHI transfers; a branch with
        // no value merge can stay in the same typed activation. Treating every
        // CFG edge as a frame boundary needlessly routes ordinary conditionals
        // through the managed call path.
        for (std::size_t block_index = 0; block_index < body.blocks.size(); ++block_index)
            for (const auto& [predecessor, transfers] : target_layout.blocks[block_index].incoming)
                if (!transfers.empty()) return unsupported();
        // Keep the machine-entry cutover limited to operations that cannot
        // allocate, publish references, or suspend.  Those operations can use
        // the same authenticated typed activation without entering the
        // scheduler; all other effects remain explicit call boundaries.
        for (const auto& operation : body.instructions) {
            switch (operation.opcode) {
            case VJ_CPP_OPCODE_BOOL_CONSTANT: case VJ_CPP_OPCODE_INT_CONSTANT:
            case VJ_CPP_OPCODE_FLOAT_CONSTANT: case VJ_CPP_OPCODE_LOAD_LOCAL:
            case VJ_CPP_OPCODE_STORE_LOCAL: case VJ_CPP_OPCODE_ADD_INT:
            case VJ_CPP_OPCODE_SUBTRACT_INT: case VJ_CPP_OPCODE_MULTIPLY_INT:
            case VJ_CPP_OPCODE_LESS_THAN_INT: case VJ_CPP_OPCODE_EQUAL_INT:
            case VJ_CPP_OPCODE_EQUAL_BOOL: case VJ_CPP_OPCODE_ADD_FLOAT:
            case VJ_CPP_OPCODE_SUBTRACT_FLOAT: case VJ_CPP_OPCODE_MULTIPLY_FLOAT:
            case VJ_CPP_OPCODE_DIVIDE_FLOAT: case VJ_CPP_OPCODE_LESS_THAN_FLOAT:
            case VJ_CPP_OPCODE_EQUAL_FLOAT: case VJ_CPP_OPCODE_NEGATE_INT:
            case VJ_CPP_OPCODE_NEGATE_FLOAT: case VJ_CPP_OPCODE_NOT_BOOL:
                break;
            case VJ_CPP_OPCODE_RECORD_PRIMITIVE: case VJ_CPP_OPCODE_ARRAY_PRIMITIVE:
            case VJ_CPP_OPCODE_STRING_CONSTANT: case VJ_CPP_OPCODE_CALL_HOST:
                break;
            default: return unsupported();
            }
        }
        auto native_code = tiers_owner_->native_optimized();
        if (!native_code) native_code = tiers_owner_->native_baseline();
        if (!native_code) return unsupported();
        const auto caller_body_owner = program_owner_->executable_body(caller_execution.function);
        if(!caller_body_owner) return unsupported();
        const auto& caller_body = *caller_body_owner;
        if (instruction >= caller_body.instructions.size()) return unsupported();
        const auto& call = caller_body.instructions[instruction];
        auto& activation = acquire_native_activation(target_layout.frame,0,false);
        NativeActivationScope activation_scope(activation);
        if (!activation.access || !transfer_admitted_arguments(*activation.access,caller_access,
                std::span<const CheckedComponentProgram::NativeParameterMove>(site.native_parameter_moves),error))
            return error.empty() ? unsupported() : std::optional<bool>{false};
        const auto& dimensions = target_layout.frame->storage();
        auto* flags = reinterpret_cast<unsigned char*>(activation.words.data()+2*dimensions.component_words);
        std::exception_ptr machine_exception;
        ComponentNativeCursor cursor{body.descriptor.entry_block,0,UINT32_MAX,0};
        ComponentNativeControl control{remaining};
        NativeMachineContext machine_context{
            activation.access.get(), operations_owner_.get(), inline_host_, &body,
            &target_layout, &error, &machine_exception, target, this,
            &control.remaining};
        const ComponentNativeFrame::PublishReference reject_reference = [](void*,std::uint32_t,std::uint64_t) noexcept { return ComponentNativeHelperStatus::Handoff; };
        const ComponentNativeFrame::ParallelTransfer reject_transfer = [](void*,const ComponentTransfer*,std::uint64_t) noexcept { return ComponentNativeHelperStatus::Handoff; };
        const ComponentNativeFrame::SynchronousOperationBatch reject_operation_batch = [](void*,const ComponentOperationPlan*,std::uint64_t) noexcept { return ComponentNativeHelperStatus::Handoff; };
        const ComponentNativeFrame::DirectCall direct = &NativeMachineContext::direct;
        const ComponentNativeFrame::IndirectCall reject_indirect = [](void*,std::uint32_t) noexcept { return ComponentNativeHelperStatus::Handoff; };
        const ComponentNativeFrame::ClosureOperation reject_closure = [](void*,std::uint32_t) noexcept { return ComponentNativeHelperStatus::Handoff; };
        const ComponentNativeFrame::GlobalOperation reject_global = [](void*,std::uint32_t) noexcept { return ComponentNativeHelperStatus::Handoff; };
        ComponentNativeFrame frame{
            activation.words.data(),flags,activation.words.data()+dimensions.component_words,
            flags+dimensions.values,dimensions.component_words,dimensions.values,
            &machine_context,reject_reference,reject_transfer,&NativeMachineContext::synchronous,
            reject_operation_batch,&NativeMachineContext::host,direct,reject_indirect,
            reject_closure,reject_global};
        if (!native_code->run(target,frame,cursor,control,error)) return false;
        if (machine_exception) std::rethrow_exception(machine_exception);
        if (control.exit != ComponentNativeExit::Return) return unsupported();
        if (cursor.block >= target_layout.block_indices.size()) return unsupported();
        const auto block_index = target_layout.block_indices[cursor.block];
        if (block_index >= body.blocks.size() ||
            body.blocks[block_index].terminator.kind != VJ_CPP_TERMINATOR_RETURN)
            return unsupported();
        const auto returned = body.blocks[block_index].terminator.value;
        if (body.descriptor.result_type != VJ_CPP_SCALAR_VOID && returned == UINT32_MAX)
            return unsupported();
        if (call.result != UINT32_MAX) {
            const auto output = activation.access->read(returned,error);
            if (output.empty() && !error.empty()) return false;
            if (!caller_access.publish(call.result,output,error)) return false;
        }
        remaining = control.remaining;
        if (cost_profile_) cost_profile_->record_native_machine_call_completion();
        return true;
    }

    std::optional<bool> run_native_linear_frame_call(const Handle& caller,
        ComponentValueAccess& caller_access,std::uint32_t instruction,
        std::uint32_t target,std::uint64_t& remaining,std::string& error,
        const ComponentCallSite* resolved_site=nullptr) {
        const auto miss=[&](std::uint32_t reason){
            if(cost_profile_)cost_profile_->record_native_linear_frame_miss(reason);
            return std::optional<bool>{};
        };
        if(target>=program_owner_->functions().size())return miss(1);
        if(!program_owner_->ensure_function_plan(target,error))return false;
        if(caller.slot_>=frames_.size() || !frames_[caller.slot_].execution)return miss(2);
        const auto& caller_execution=*frames_[caller.slot_].execution;
        const auto& caller_layout=*program_owner_->functions()[caller_execution.function].executable;
        const auto caller_body_ptr=program_owner_->executable_body(caller_execution.function);
        if(!caller_body_ptr)return miss(2);
        const auto& caller_body=*caller_body_ptr;
        if(const auto recursive=run_native_linear_body_call(caller_access,caller_body,caller_layout,
            instruction,target,remaining,error))return recursive;
        const auto& target_layout=*program_owner_->functions()[target].executable;
        const auto body_ptr=program_owner_->executable_body(target);
        if(!body_ptr)return miss(3);
        const auto& body=*body_ptr;
        if(body.descriptor.asynchronous || body.blocks.size()!=1 || body.instructions.empty() ||
            body.descriptor.entry_block!=body.blocks.front().id ||
            body.blocks.front().terminator.kind!=VJ_CPP_TERMINATOR_RETURN ||
            body.blocks.front().terminator.value==UINT32_MAX ||
            std::find(target_layout.shared_locals.begin(),target_layout.shared_locals.end(),1)!=target_layout.shared_locals.end())
            return miss(3);
        const auto begin=static_cast<std::size_t>(body.blocks.front().first_instruction);
        const auto end=begin+body.blocks.front().instruction_count;
        if(begin!=0 || end!=body.instructions.size() || remaining<body.instructions.size()+3)
            return miss(4);
        if(instruction>=caller_body.instructions.size() ||
            (caller_body.instructions[instruction].opcode!=VJ_CPP_OPCODE_CALL_DIRECT &&
             caller_body.instructions[instruction].opcode!=VJ_CPP_OPCODE_CALL_INDIRECT))
            return miss(5);
        const auto site_index=instruction<program_owner_->functions()[caller_execution.function].direct_indices.size()
            ? program_owner_->functions()[caller_execution.function].direct_indices[instruction] : SIZE_MAX;
        const auto* site_ptr=resolved_site;
        if(!site_ptr){
            if(site_index==SIZE_MAX || site_index>=program_owner_->direct_sites().size())return miss(6);
            site_ptr=program_owner_->direct_sites()[site_index].site.get();
        }
        if(!site_ptr)return miss(7);
        const auto& site=*site_ptr;
        const auto& call=caller_body.instructions[instruction];
        if(call.call_argument_count!=site.arguments_.size() ||
            (body.descriptor.result_type==VJ_CPP_SCALAR_VOID) != (call.result==UINT32_MAX))return miss(8);
        const auto& target_parameters=target_layout.target->parameters();
        if(target_parameters.size()>64)return miss(9);
        for(const auto parameter:target_parameters)
            if(parameter.argument>=site.arguments_.size())return miss(10);
        std::string detail;
        auto child=push_impl(target_layout.frame,detail);
        if(!child)return miss(11);
        bool completed=false;
        try {
            if(!transfer_admitted_arguments(*child,caller,site,*target_layout.target,detail)){
                retire(*child);return false;
            }
            child->storage_->with_words(child->memory_,[&](auto words){
                const auto& layout=*target_layout.frame;const auto& dimensions=layout.storage();
                auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
                ComponentValueAccess access(target_layout.frame,references_,words.first(dimensions.component_words),
                    words.subspan(dimensions.component_words,dimensions.component_words),
                    {flags,dimensions.values},{flags+dimensions.values,dimensions.values},
                    words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},
                    words.subspan(dimensions.binding_offset,dimensions.binding_words));
                const auto scalar_read=[&](std::uint32_t value,std::uint64_t& output){return access.scalar(value,output,detail);};
                const auto scalar_write=[&](std::uint32_t value,std::uint64_t output){return access.publish_scalar(value,output,detail);};
                for(const auto& op:body.instructions){
                    if(op.result==UINT32_MAX){detail="native linear region has an instruction without a result";return;}
                    const auto& plan=target_layout.operations[static_cast<std::size_t>(&op-body.instructions.data())];
                    if(plan.kind()!=ComponentOperationPlan::Kind::Boundary){
                        if(!operations_owner_)return;
                        if(plan.nonallocating()){
                            if(operations_owner_->result_contains_references(plan))return;
                            if(!operations_owner_->execute_native_admitted(plan,access,detail))return;
                        }else if(operations_owner_->execute_bounded_allocation(plan,access,detail)!=ComponentNativeHelperStatus::Success)return;
                        continue;
                    }
                    std::uint64_t left=0,right=0,value=0;
                    switch(op.opcode){
                    case VJ_CPP_OPCODE_BOOL_CONSTANT:case VJ_CPP_OPCODE_INT_CONSTANT:case VJ_CPP_OPCODE_FLOAT_CONSTANT:
                        value=std::bit_cast<std::uint64_t>(op.immediate);break;
                    case VJ_CPP_OPCODE_LOAD_LOCAL:
                        if(!access.copy(op.result,target_layout.local_base+op.local_slot,detail))return;continue;
                    case VJ_CPP_OPCODE_STORE_LOCAL:
                        if(!access.copy(target_layout.local_base+op.local_slot,op.left,detail))return;continue;
                    case VJ_CPP_OPCODE_LOAD_GLOBAL:
                        return;
                    case VJ_CPP_OPCODE_ADD_INT:case VJ_CPP_OPCODE_SUBTRACT_INT:case VJ_CPP_OPCODE_MULTIPLY_INT:
                    case VJ_CPP_OPCODE_LESS_THAN_INT:case VJ_CPP_OPCODE_EQUAL_INT:case VJ_CPP_OPCODE_EQUAL_BOOL:
                        if(!scalar_read(op.left,left)||!scalar_read(op.right,right))return;
                        if(op.opcode==VJ_CPP_OPCODE_ADD_INT)value=left+right;
                        else if(op.opcode==VJ_CPP_OPCODE_SUBTRACT_INT)value=left-right;
                        else if(op.opcode==VJ_CPP_OPCODE_MULTIPLY_INT)value=left*right;
                        else if(op.opcode==VJ_CPP_OPCODE_LESS_THAN_INT)value=std::bit_cast<std::int64_t>(left)<std::bit_cast<std::int64_t>(right);
                        else value=left==right;break;
                    case VJ_CPP_OPCODE_ADD_FLOAT:case VJ_CPP_OPCODE_SUBTRACT_FLOAT:case VJ_CPP_OPCODE_MULTIPLY_FLOAT:
                    case VJ_CPP_OPCODE_DIVIDE_FLOAT:case VJ_CPP_OPCODE_LESS_THAN_FLOAT:case VJ_CPP_OPCODE_EQUAL_FLOAT:
                        if(!scalar_read(op.left,left)||!scalar_read(op.right,right))return;
                        if(op.opcode==VJ_CPP_OPCODE_ADD_FLOAT)value=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)+std::bit_cast<double>(right));
                        else if(op.opcode==VJ_CPP_OPCODE_SUBTRACT_FLOAT)value=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)-std::bit_cast<double>(right));
                        else if(op.opcode==VJ_CPP_OPCODE_MULTIPLY_FLOAT)value=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)*std::bit_cast<double>(right));
                        else if(op.opcode==VJ_CPP_OPCODE_DIVIDE_FLOAT)value=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)/std::bit_cast<double>(right));
                        else if(op.opcode==VJ_CPP_OPCODE_LESS_THAN_FLOAT)value=std::bit_cast<double>(left)<std::bit_cast<double>(right);
                        else value=std::bit_cast<double>(left)==std::bit_cast<double>(right);break;
                    case VJ_CPP_OPCODE_NEGATE_INT:case VJ_CPP_OPCODE_NOT_BOOL:
                        if(!scalar_read(op.left,left))return;value=op.opcode==VJ_CPP_OPCODE_NEGATE_INT?std::uint64_t{0}-left:left==0;break;
                    case VJ_CPP_OPCODE_NEGATE_FLOAT:
                        if(!scalar_read(op.left,left))return;value=std::bit_cast<std::uint64_t>(-std::bit_cast<double>(left));break;
                    default:return;
                    }
                    if(!scalar_write(op.result,value))return;
                }
                const auto returned=body.blocks.front().terminator.value;
                if(call.result!=UINT32_MAX){
                    const auto output=access.read(returned,detail);
                    if(output.empty() && !detail.empty())return;
                    if(!caller_access.publish(call.result,output,detail))return;
                }
                completed=true;
            });
            retire(*child);
        }catch(...){retire(*child);throw;}
        if(!completed){error.clear();return false;}
        remaining-=static_cast<std::uint64_t>(body.instructions.size()+3);
        if(cost_profile_) cost_profile_->record_native_linear_managed_frame_completion();
        return true;
    }

    // A deliberately narrow internal-ABI fast path for pure scalar leaves.
    // This is the first native call class that does not create a scheduler
    // child frame.  It is restricted to one-block functions with parameter
    // loads and scalar arithmetic only; any aggregate, host, allocation,
    // branch, or nested call remains on the checked child-frame path.
    std::optional<bool> run_native_scalar_leaf_call(const Handle& caller,
        ComponentValueAccess& access,std::uint32_t instruction,std::uint32_t target,
        std::uint64_t& remaining,std::string& error,
        const ComponentCallSite* resolved_site=nullptr) {
        if (target >= program_owner_->functions().size()) return std::nullopt;
        if (!program_owner_->ensure_function_plan(target, error)) return false;
        const auto body_owner = program_owner_->executable_body(target);
        if(!body_owner)return std::nullopt;
        const auto& body = *body_owner;
        if (body.descriptor.asynchronous || body.blocks.size()!=1 || body.instructions.empty() ||
            body.instructions.size()>32 || body.descriptor.result_type==VJ_CPP_SCALAR_VOID ||
            body.descriptor.result_type==VJ_CPP_SCALAR_STRING || body.descriptor.result_type==VJ_CPP_SCALAR_HANDLE)
            return std::nullopt;
        const auto& block=body.blocks.front();
        if (block.terminator.kind!=VJ_CPP_TERMINATOR_RETURN || block.terminator.value==UINT32_MAX)
            return std::nullopt;
        const auto begin=static_cast<std::size_t>(block.first_instruction);
        const auto end=begin+block.instruction_count;
        if (begin!=0 || end!=body.instructions.size())
            return std::nullopt;
        const auto caller_body_owner=program_owner_->executable_body(frames_[caller.slot_].execution->function);
        if(!caller_body_owner)return std::nullopt;
        const auto& caller_body=*caller_body_owner;
        if (instruction>=caller_body.instructions.size() ||
            (caller_body.instructions[instruction].opcode!=VJ_CPP_OPCODE_CALL_DIRECT &&
             caller_body.instructions[instruction].opcode!=VJ_CPP_OPCODE_CALL_INDIRECT))
            return std::nullopt;
        const auto& call=caller_body.instructions[instruction];
        if (call.call_argument_count!=body.parameters.size() ||
            call.first_call_argument>caller_body.call_arguments.size() ||
            call.call_argument_count>caller_body.call_arguments.size()-call.first_call_argument)
            return std::nullopt;
        const auto& caller_layout=*program_owner_->functions()[frames_[caller.slot_].execution->function].executable;
        const auto site_index=instruction<caller_layout.direct_indices.size() ? caller_layout.direct_indices[instruction] : SIZE_MAX;
        const auto* direct_site=resolved_site;
        const CheckedComponentProgram::DirectSite* published_site=nullptr;
        if(!direct_site){
            if(site_index==SIZE_MAX || site_index>=program_owner_->direct_sites().size()) return std::nullopt;
            published_site=&program_owner_->direct_sites()[site_index];
            direct_site=published_site->site.get();
        }
        if(!direct_site || (direct_site->target() &&
            direct_site->target()!=program_owner_->functions()[target].executable->target))
            return std::nullopt;
        const auto& target_layout=*program_owner_->functions()[target].executable;
        const auto& target_parameters=target_layout.target->parameters();
        if(body.parameters.size()>32 || body.descriptor.value_count>64)return std::nullopt;
        std::array<std::uint32_t,32> mapped_arguments{};
        mapped_arguments.fill(UINT32_MAX);
        if (published_site && published_site->native_scalar_parameter_sources.size() == body.parameters.size()) {
            for (std::size_t parameter_index = 0; parameter_index < body.parameters.size(); ++parameter_index)
                mapped_arguments[parameter_index] = published_site->native_scalar_parameter_sources[parameter_index];
        } else {
            for(std::size_t parameter_index=0;parameter_index<body.parameters.size();++parameter_index){
                const auto& parameter=body.parameters[parameter_index];
                const auto local_destination=target_layout.local_base+parameter.local_slot;
                auto mapping=std::find_if(target_parameters.begin(),target_parameters.end(),
                    [&](const auto& item){return item.destination==local_destination;});
                if(mapping==target_parameters.end() && parameter.value!=UINT32_MAX)
                    mapping=std::find_if(target_parameters.begin(),target_parameters.end(),
                        [&](const auto& item){return item.destination==parameter.value;});
                if(mapping==target_parameters.end() || mapping->argument>=direct_site->arguments_.size()) return std::nullopt;
                mapped_arguments[parameter_index]=direct_site->arguments_[mapping->argument];
            }
        }
        // Internal scalar ABI admission is representation-based, not merely
        // result-type-based. A scalar-result wrapper may still receive a
        // string or aggregate argument, which cannot be read as one word.
        // Reject that shape before execution so the typed region or managed
        // boundary preserves the general representation.
        const auto& caller_ranges=caller_layout.frame->ranges().values;
        const auto& shape_layouts=program_owner_->shapes()->layouts();
        for(std::size_t argument_index=0;argument_index<call.call_argument_count;++argument_index){
            const auto value=mapped_arguments[argument_index];
            if(value>=caller_ranges.size() || caller_ranges[value].shape>=shape_layouts.size()) return std::nullopt;
            const auto& shape=shape_layouts[caller_ranges[value].shape];
            if(shape.kind!=ValueLayoutKind::Scalar || shape.words!=1) return std::nullopt;
        }
        const auto cost=static_cast<std::uint64_t>(body.instructions.size()+1);
        if (!remaining || remaining<cost) return std::nullopt;
        std::array<std::uint64_t,64> values{};
        std::array<std::uint8_t,64> initialized{};
        const auto parameter_value=[&](std::uint32_t value,std::uint64_t& output)->bool {
            if(value>=body.parameters.size()) return false;
            const auto& parameter=body.parameters[value];
            if(parameter.value==UINT32_MAX || parameter.value>=values.size()) return false;
            const auto argument=mapped_arguments[value];
            if(!access.scalar(argument,output,error)) return false;
            values[parameter.value]=output;initialized[parameter.value]=1;return true;
        };
        const auto operand=[&](std::uint32_t value,std::uint64_t& output)->bool {
            if(value>=body.descriptor.value_count || !initialized[value]) return false;
            output=values[value];return true;
        };
        std::uint64_t result=0;
        for(const auto& op:body.instructions){
            if(op.result==UINT32_MAX || op.result>=body.descriptor.value_count) return std::nullopt;
            std::uint64_t left=0,right=0;
            switch(op.opcode){
            case VJ_CPP_OPCODE_LOAD_LOCAL: {
                const auto found=std::find_if(body.parameters.begin(),body.parameters.end(),
                    [&](const auto& parameter){return parameter.local_slot==op.local_slot;});
                if(found==body.parameters.end()) return std::nullopt;
                const auto index=static_cast<std::size_t>(found-body.parameters.begin());
                if(!parameter_value(static_cast<std::uint32_t>(index),result)) return false;
                break;
            }
            case VJ_CPP_OPCODE_BOOL_CONSTANT: case VJ_CPP_OPCODE_INT_CONSTANT:
                result=op.immediate;break;
            case VJ_CPP_OPCODE_FLOAT_CONSTANT:
                result=op.immediate;break;
            case VJ_CPP_OPCODE_ADD_INT: if(!operand(op.left,left)||!operand(op.right,right))return false;result=left+right;break;
            case VJ_CPP_OPCODE_SUBTRACT_INT: if(!operand(op.left,left)||!operand(op.right,right))return false;result=left-right;break;
            case VJ_CPP_OPCODE_MULTIPLY_INT: if(!operand(op.left,left)||!operand(op.right,right))return false;result=left*right;break;
            case VJ_CPP_OPCODE_LESS_THAN_INT: if(!operand(op.left,left)||!operand(op.right,right))return false;result=static_cast<std::int64_t>(left)<static_cast<std::int64_t>(right);break;
            case VJ_CPP_OPCODE_EQUAL_INT: case VJ_CPP_OPCODE_EQUAL_BOOL: if(!operand(op.left,left)||!operand(op.right,right))return false;result=left==right;break;
            case VJ_CPP_OPCODE_NEGATE_INT: if(!operand(op.left,left))return false;result=0-left;break;
            case VJ_CPP_OPCODE_NOT_BOOL: if(!operand(op.left,left))return false;result=!left;break;
            case VJ_CPP_OPCODE_ADD_FLOAT: case VJ_CPP_OPCODE_SUBTRACT_FLOAT:
            case VJ_CPP_OPCODE_MULTIPLY_FLOAT: case VJ_CPP_OPCODE_DIVIDE_FLOAT:
            case VJ_CPP_OPCODE_NEGATE_FLOAT: case VJ_CPP_OPCODE_LESS_THAN_FLOAT:
            case VJ_CPP_OPCODE_EQUAL_FLOAT: return std::nullopt;
            default: return std::nullopt;
            }
            values[op.result]=result;initialized[op.result]=1;
        }
        if (!operand(block.terminator.value,result)) return false;
        if (call.result==UINT32_MAX || !access.publish_scalar(call.result,result,error)) return false;
        remaining-=cost;
        if(cost_profile_) cost_profile_->record_native_scalar_leaf_completion();
        return true;
    }

    // Resolve an indirect callable once at the native boundary.  Only targets
    // that are proven synchronous scalar/linear leaves stay in the current
    // activation; async, allocating, effectful, or otherwise unsupported
    // targets return Handoff so the ordinary authenticated scheduler protocol
    // remains the owner of the suspension.
    ComponentNativeHelperStatus run_native_indirect_call(const Handle& caller,std::uint32_t instruction,
        std::uint64_t& remaining,ComponentValueAccess& caller_access,std::string& error) {
        error.clear();
        const auto fallback = [&](std::uint32_t reason) {
            if (cost_profile_) cost_profile_->record_native_indirect_fallback_reason(reason);
            error.clear();
            return ComponentNativeHelperStatus::Handoff;
        };
        if (caller.slot_ >= frames_.size() || !frames_[caller.slot_].execution) return fallback(4);
        auto& cursor=*frames_[caller.slot_].execution;
        cursor.instruction=instruction;
        const auto caller_body_owner=cursor.program->executable_body(cursor.function);
        if(!caller_body_owner)return fallback(5);
        const auto& caller_body=*caller_body_owner;
        if(instruction>=caller_body.instructions.size())return fallback(5);
        cursor.pending=Boundary{Action::IndirectCall,instruction,
            caller_body.instructions[instruction].result_type==VJ_CPP_SCALAR_VOID
                ? std::optional<std::uint32_t>{}
                : std::optional<std::uint32_t>(caller_body.instructions[instruction].result),0,cursor.function};
        std::optional<Invocation> selected;
        selected=select_indirect_impl(caller,error);
        if (!selected) {
            if(cost_profile_)cost_profile_->record_native_indirect_fallback_reason(0);
            if(cost_profile_ && !error.empty())cost_profile_->record_native_indirect_failure(error);
            cursor.pending.reset();error.clear();return ComponentNativeHelperStatus::Handoff;
        }
        if (selected->native) {
            // A native callable is an authenticated host identity, not a
            // language frame. Route it through the same inline host contract
            // as a direct CALL_HOST so indirect function values do not create
            // a scheduler boundary. Async or allocating hosts return
            // Unsupported and retain the ordinary effect owner.
            if (!inline_host_) return fallback(0);
            const auto result = inline_host_->try_execute_inline(
                cursor.function, caller_body.instructions[instruction], caller_body,
                caller_access, error);
            if (result == ComponentInlineHostResult::Completed)
                return ComponentNativeHelperStatus::Success;
            if (result == ComponentInlineHostResult::Unsupported)
                return fallback(0);
            return ComponentNativeHelperStatus::Rejected;
        }
        if (!selected->target) return fallback(0);
        if(selected->target->asynchronous()){
            if(!roots_owner_ || !task_owner_){if(cost_profile_)cost_profile_->record_native_indirect_fallback_reason(1);cursor.pending.reset();error.clear();return ComponentNativeHelperStatus::Handoff;}
            const bool was_busy_after_selection=busy_;busy_=false;
            std::optional<Handle> child;
            try {
                child=enter_admitted_fused_async_call(caller,selected->site,selected->target,
                    roots_owner_,error,&*selected);
            } catch (...) { busy_=was_busy_after_selection; throw; }
            busy_=was_busy_after_selection;
            if(child){
                cursor.instruction=instruction+1;
                return ComponentNativeHelperStatus::Activation;
            }
            if(cost_profile_)cost_profile_->record_native_indirect_fallback_reason(2);
            error.clear();return ComponentNativeHelperStatus::Handoff;
        }
        // Indirect call targets carry the same checked body certificate as a
        // direct site. Reuse the native scalar/linear leaves before creating a
        // managed child frame; this is the indirect equivalent of the direct
        // call fast path and removes repeated activation for stable callables.
        if(selected->function<program_owner_->functions().size()){
            if(!native_direct_eligibility_cache_ || selected->function>=native_direct_eligibility_cache_->size()){
                return fallback(6);
            }
            auto& eligibility=(*native_direct_eligibility_cache_)[selected->function];
            if(!eligibility){
                std::string eligibility_error;
                eligibility=native_direct_call_eligible(selected->function,eligibility_error)?1:2;
            }
            // The linear activation path has no capture installation phase.
            // A closure target must first enter the authenticated capture
            // owner; otherwise argument transfer fails and the native turn
            // needlessly hands the whole call back to the scheduler.
            if(eligibility==1 && !selected->closure.payload){
                if(const auto scalar=run_native_scalar_leaf_call(caller,caller_access,instruction,
                    selected->function,remaining,error,selected->site.get())){
                    if(!*scalar)error.clear();
                    return *scalar?ComponentNativeHelperStatus::Success:fallback(7);
                }
                if(const auto linear=run_native_linear_frame_call(caller,caller_access,instruction,
                    selected->function,remaining,error,selected->site.get())){
                    if(!*linear)error.clear();
                    return *linear?ComponentNativeHelperStatus::Success:fallback(8);
                }
            }
        }
        // A synchronous indirect target belongs to the same job. Push
        // its authenticated managed frame without returning through the
        // scheduler queue; the enclosing advance turn will continue from the
        // new deepest frame and finish_call will resume this caller.
        const bool was_busy=busy_;busy_=false;
        std::optional<Handle> child;
        try {
            child=enter_call_impl(caller,selected->site,error,selected->target,
                selected->function,selected->closure);
        } catch (...) { busy_=was_busy; throw; }
        busy_=was_busy;
        if(child){
            cursor.instruction=instruction;
            return ComponentNativeHelperStatus::CallActivation;
        }
        return fallback(3);
    }

    ComponentNativeHelperStatus run_native_direct_call(const Handle& caller,std::uint32_t instruction,
        std::uint32_t target,std::uint64_t& remaining,std::string& error,
        ComponentValueAccess& caller_access) {
        error.clear();
        const auto reject = [&](std::uint32_t reason) {
            if(cost_profile_) cost_profile_->record_native_direct_reject(reason);
            return ComponentNativeHelperStatus::Handoff;
        };
        if (caller.slot_ >= frames_.size() || !caller.storage_ || !caller.storage_->contains(caller.memory_) ||
            caller.slot_ + 1 != frames_.size() || !frames_[caller.slot_].execution) return reject(1);
        if (target >= program_owner_->functions().size() ||
            !program_owner_->ensure_function_plan(target, error)) return reject(2);
        auto& record = frames_[caller.slot_];
        auto& cursor = *record.execution;
        // Native code owns the live cursor while it is running. Publish the
        // call instruction into the checked cursor before entering the shared
        // call-frame machinery; the outer advance copies the native cursor
        // back after the native activation returns.
        cursor.instruction = instruction;
        const auto& function = *program_owner_->functions()[cursor.function].executable;
        if (instruction >= function.direct_indices.size() || function.direct_indices[instruction] == SIZE_MAX ||
            function.direct_indices[instruction] >= program_owner_->direct_sites().size()) return reject(6);
        const auto site_index=function.direct_indices[instruction];
        const auto& direct_site=program_owner_->direct_sites()[site_index];
        if (cost_profile_) {
            cost_profile_->record_direct_dispatch_class(
                static_cast<std::uint8_t>(direct_site.dispatch_class));
        }
        // The publication phase authenticated and relocated this site. The
        // incoming target is still checked against the immutable source-site
        // index, while execution uses the already-resolved component slot.
        if (target != direct_site.target || direct_site.resolved_target == UINT32_MAX)
            return reject(7);
        target=direct_site.resolved_target;
        if (target>=program_owner_->functions().size()) return reject(2);
        const auto caller_body_owner=program_owner_->executable_body(cursor.function);
        if(!caller_body_owner)return reject(9);
        const auto& caller_body=*caller_body_owner;
        if (instruction>=caller_body.instructions.size()) return reject(9);
        const auto& call=caller_body.instructions[instruction];
        if (direct_site.dispatch_class == CheckedComponentProgram::DirectDispatchClass::Asynchronous) {
            if(!roots_owner_ || !task_owner_)return reject(3);
            cursor.pending=Boundary{Action::Effect,instruction,
                call.result_type==VJ_CPP_SCALAR_VOID?std::optional<std::uint32_t>{}:std::optional<std::uint32_t>(call.result),0,cursor.function};
            const bool was_busy=busy_;busy_=false;
            std::optional<Handle> child;
            try {
                child=enter_admitted_fused_async_call(caller,direct_site.site,
                    program_owner_->functions()[target].executable->target,roots_owner_,error);
            } catch (...) { busy_=was_busy; throw; }
            busy_=was_busy;
            if(child){
                cursor.instruction=instruction+1;
                return ComponentNativeHelperStatus::Activation;
            }
            cursor.pending.reset();error.clear();return reject(3);
        }
        std::uint32_t managed_reason=2;
        if (direct_site.dispatch_class == CheckedComponentProgram::DirectDispatchClass::NativeSynchronous) {
            if (!native_direct_eligibility_cache_ || target>=native_direct_eligibility_cache_->size()) return reject(3);
            auto& eligibility=(*native_direct_eligibility_cache_)[target];
            if (!eligibility) {
                std::string eligibility_error;
                eligibility=native_direct_call_eligible(target,eligibility_error)?1:2;
            }
            if (eligibility==1) {
                managed_reason=3;
                if (const auto scalar_leaf=run_native_scalar_leaf_call(caller,caller_access,instruction,target,remaining,error)) {
                    if (!*scalar_leaf) error.clear();
                    if (!*scalar_leaf) return reject(4);
                    return *scalar_leaf ? ComponentNativeHelperStatus::Success : ComponentNativeHelperStatus::Handoff;
                }
                error.clear();
                if (const auto machine_call=run_native_machine_call(caller,caller_access,instruction,target,remaining,error)) {
                    if (!*machine_call) error.clear();
                    if (!*machine_call) return reject(4);
                    return *machine_call ? ComponentNativeHelperStatus::Success : ComponentNativeHelperStatus::Handoff;
                }
                managed_reason=4;
                if (const auto linear=run_native_linear_frame_call(caller,caller_access,instruction,target,remaining,error)) {
                    if (!*linear) error.clear();
                    if (!*linear) return reject(5);
                    return *linear ? ComponentNativeHelperStatus::Success : ComponentNativeHelperStatus::Handoff;
                }
            }
        }
        // A synchronous callee that is not eligible for borrowed native
        // execution can still be entered directly into the same job. This is
        // the mature-runtime deoptimization boundary: publish the exact
        // checked call site, push one authenticated managed frame, and let the
        // current turn continue at the new deepest frame. Returning Handoff
        // here would make the scheduler rediscover the same call and pay a
        // second dispatch boundary on every invocation.
        if ((direct_site.dispatch_class == CheckedComponentProgram::DirectDispatchClass::NativeSynchronous ||
             direct_site.dispatch_class == CheckedComponentProgram::DirectDispatchClass::Managed) &&
            direct_site.site &&
            target < program_owner_->functions().size() &&
            program_owner_->functions()[target].executable &&
            program_owner_->functions()[target].executable->target) {
            cursor.pending = Boundary{Action::ManagedCall, instruction,
                call.result_type == VJ_CPP_SCALAR_VOID
                    ? std::optional<std::uint32_t>{}
                    : std::optional<std::uint32_t>(call.result), 0, cursor.function};
            const bool was_busy = busy_;
            busy_ = false;
            std::optional<Handle> child;
            try {
                child = enter_call_impl(caller, direct_site.site, error,
                    program_owner_->functions()[target].executable->target, target);
            } catch (...) {
                busy_ = was_busy;
                throw;
            }
            busy_ = was_busy;
            if (child) {
                cursor.instruction = instruction;
                return ComponentNativeHelperStatus::CallActivation;
            }
            cursor.pending.reset();
            error.clear();
        }
        if (cost_profile_)
            cost_profile_->record_native_managed_frame_reason(managed_reason);
        error.clear();
        return reject(10);
    }

    std::optional<Boundary> advance(const Handle& handle,std::uint64_t quantum,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return {};Busy guard(busy_);auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution || record.execution->returned || record.execution->pending || !quantum){error="execution advance requires its running deepest cursor and a quantum";return {};}
        auto& cursor=*record.execution;
        if (!validate_execution_identity(cursor,error)) return {};
        // Function plans are the immutable execution contract.  Call-site
        // catalogs are a separate publication boundary and must stay lazy:
        // entering a function that never reaches a call must not construct
        // every direct/indirect site in that body.  The concrete call cases
        // below publish their site immediately before consuming it.
        if (!cursor.plan) {
            if (!cursor.program->ensure_function_plan(cursor.function,error)) return {};
            if (cursor.function >= cursor.program->functions().size() ||
                !(cursor.plan = cursor.program->functions()[cursor.function].executable)) {
                error = "execution advance has no admitted function plan";
                return {};
            }
        }
        const auto& function=*cursor.plan;
        if (!cursor.body_owner) {
            cursor.body_owner = cursor.program->executable_body(cursor.function);
            if (!cursor.body_owner) { error="execution advance has no executable body"; return {}; }
        }
        const auto& body=*cursor.body_owner;
        const auto& layout=*record.layout;std::optional<Boundary> output;const auto budget=quantum;
        if(!native_direct_eligibility_cache_ ||
            native_direct_eligibility_cache_->size()!=program_owner_->functions().size()) {
            error="execution eligibility table was not materialized at admission";
            return {};
        }
        if (!cursor.tier_decided) {
            cursor.tier_decided = true;
            // Count every admitted invocation, including the interpreter-only
            // phase. The baseline tier is deliberately published after the
            // feedback threshold, so requiring it to exist before calling the
            // promotion gate would make the feedback loop unreachable.
            cursor.use_native = tiers_owner_ &&
                tiers_owner_->promote_native_for_invocation(cursor.function);
            if (cursor.use_native) {
                // Promotion feedback only says that a function is hot.  It
                // is not a capability proof.  Authenticate the complete
                // body against the native ABI before switching this frame;
                // otherwise an unsupported operation can run a native prefix
                // and corrupt the subsequent managed continuation.
                auto& eligibility = (*native_direct_eligibility_cache_)[cursor.function];
                if (!eligibility) {
                    std::string eligibility_error;
                    eligibility = native_direct_call_eligible(cursor.function, eligibility_error)
                        ? 1 : 2;
                }
                if (eligibility != 1)
                    cursor.use_native = false;
            }
            if (tiers_owner_ && tiers_owner_->jit_candidate(cursor.function)) {
                (void)tiers_owner_->schedule_jit(cursor.function);
            }
            cursor.use_jit = cursor.use_native && tiers_owner_ &&
                tiers_owner_->promote_jit_for_invocation(cursor.function);
            cursor.use_optimized = cursor.use_native && tiers_owner_ &&
                tiers_owner_->has(ComponentExecutionTiers::Kind::NativeOptimized) &&
                tiers_owner_->promote_optimized_for_invocation(cursor.function);
            cursor.use_trace = tiers_owner_ && tiers_owner_->promote_trace_for_invocation(cursor.function);
            if (cursor.use_trace)
                cursor.trace_plan = tiers_owner_->trace_for(cursor.function);
        }
        if (cursor.use_native && tiers_owner_ && tiers_owner_->has(ComponentExecutionTiers::Kind::NativeBaseline)) {
            // Reserve only the small reusable segment.  Do not preallocate the
            // largest transitive child frame: multiplying that requirement by
            // every retained job turns the activation pool into a process-sized
            // heap cache.  A direct call that needs more space is rejected by
            // can_push_without_growth() and takes the managed fallback.
            (void)storage_.prepare_nested_segment();
        }
        try { handle.storage_->with_words(handle.memory_,[&](auto words){
            auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*layout.storage().component_words);
            const auto& dimensions=layout.storage();
            ComponentValueAccess access(record.layout,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},words.subspan(dimensions.binding_offset,dimensions.binding_words));
            const auto read=[&](std::uint32_t value,std::uint64_t& bits){return access.scalar(value,bits,error);};
            const auto write=[&](std::uint32_t value,std::uint64_t bits,bool reference_value=false){return reference_value?access.publish_reference(value,bits,error):access.publish_scalar(value,bits,error);};
            const auto parallel=[&](std::span<const ComponentTransfer> moves){return access.parallel(moves,error);};
            const auto trace_scalar=[&](const auto& op) {
                std::uint64_t left=0,right=0,value=0;
                switch(op.opcode){
                case VJ_CPP_OPCODE_BOOL_CONSTANT: case VJ_CPP_OPCODE_INT_CONSTANT:
                case VJ_CPP_OPCODE_FLOAT_CONSTANT:
                    value=std::bit_cast<std::uint64_t>(op.immediate); break;
                case VJ_CPP_OPCODE_ADD_INT: case VJ_CPP_OPCODE_SUBTRACT_INT:
                case VJ_CPP_OPCODE_MULTIPLY_INT: case VJ_CPP_OPCODE_LESS_THAN_INT:
                case VJ_CPP_OPCODE_EQUAL_INT: case VJ_CPP_OPCODE_EQUAL_BOOL:
                    if(!read(op.left,left)||!read(op.right,right)) return false;
                    if(op.opcode==VJ_CPP_OPCODE_ADD_INT) value=left+right;
                    else if(op.opcode==VJ_CPP_OPCODE_SUBTRACT_INT) value=left-right;
                    else if(op.opcode==VJ_CPP_OPCODE_MULTIPLY_INT) value=left*right;
                    else if(op.opcode==VJ_CPP_OPCODE_LESS_THAN_INT)
                        value=std::bit_cast<std::int64_t>(left)<std::bit_cast<std::int64_t>(right);
                    else value=left==right;
                    break;
                case VJ_CPP_OPCODE_ADD_FLOAT: case VJ_CPP_OPCODE_SUBTRACT_FLOAT:
                case VJ_CPP_OPCODE_MULTIPLY_FLOAT: case VJ_CPP_OPCODE_DIVIDE_FLOAT:
                case VJ_CPP_OPCODE_LESS_THAN_FLOAT: case VJ_CPP_OPCODE_EQUAL_FLOAT:
                    if(!read(op.left,left)||!read(op.right,right)) return false;
                    if(op.opcode==VJ_CPP_OPCODE_ADD_FLOAT)
                        value=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)+std::bit_cast<double>(right));
                    else if(op.opcode==VJ_CPP_OPCODE_SUBTRACT_FLOAT)
                        value=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)-std::bit_cast<double>(right));
                    else if(op.opcode==VJ_CPP_OPCODE_MULTIPLY_FLOAT)
                        value=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)*std::bit_cast<double>(right));
                    else if(op.opcode==VJ_CPP_OPCODE_DIVIDE_FLOAT)
                        value=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)/std::bit_cast<double>(right));
                    else if(op.opcode==VJ_CPP_OPCODE_LESS_THAN_FLOAT)
                        value=std::bit_cast<double>(left)<std::bit_cast<double>(right);
                    else value=std::bit_cast<double>(left)==std::bit_cast<double>(right);
                    break;
                case VJ_CPP_OPCODE_NEGATE_INT: case VJ_CPP_OPCODE_NOT_BOOL:
                    if(!read(op.left,left)) return false;
                    value=op.opcode==VJ_CPP_OPCODE_NEGATE_INT?std::uint64_t{0}-left:left==0;
                    break;
                case VJ_CPP_OPCODE_NEGATE_FLOAT:
                    if(!read(op.left,left)) return false;
                    value=std::bit_cast<std::uint64_t>(-std::bit_cast<double>(left));
                    break;
                case VJ_CPP_OPCODE_INT_TO_FLOAT:
                    if(!read(op.left,left)) return false;
                    value=std::bit_cast<std::uint64_t>(static_cast<double>(std::bit_cast<std::int64_t>(left)));
                    break;
                default:
                    error="trace scalar region contains an unsupported opcode";
                    return false;
                }
                return write(op.result,value);
            };
            const auto stop=[&](Action action,std::optional<std::uint32_t> result={},std::optional<ManagedCallRequest> managed_call={}){
                output=Boundary{action,cursor.instruction,result,budget-quantum,cursor.function,std::move(managed_call)};
                cursor.pending=output;
            };
            const auto fail=[&]{record.phase=Phase::Failed;output.reset();};
            const auto branch=[&](std::uint32_t block){cursor.predecessor=cursor.block;cursor.block=block;cursor.entered=false;};
            if(cursor.use_native && tiers_owner_ && tiers_owner_->has(ComponentExecutionTiers::Kind::NativeBaseline)){
                if(cost_profile_)cost_profile_->record_native_run(cursor.function);
                ComponentNativeCursor native_cursor{cursor.block,cursor.instruction,cursor.predecessor,cursor.entered?1u:0u};
                ComponentNativeControl control{quantum};
                std::optional<ComponentCostProfile::Scope> native_prepare_scope;
                if(cost_profile_) native_prepare_scope.emplace(cost_profile_,ComponentCostProfile::Phase::NativePrepare,cursor.function);
                struct NativeContext {
                    Record& record;ComponentNativeCursor& cursor;std::string& error;
                    ComponentValueAccess& access;ComponentJobOperations* operations;
                    ComponentModuleState* module;
                    ComponentInlineHost* inline_host;
                    ComponentCostProfile* profile;
                    ComponentJobFrames* owner;Handle caller;ComponentNativeControl& control;
                    decltype(write)& writer;decltype(parallel)& mover;std::exception_ptr exception;
                    static ComponentNativeHelperStatus reference(void* opaque,std::uint32_t value,std::uint64_t bits)noexcept{
                        auto& context=*static_cast<NativeContext*>(opaque);
                        try{return context.writer(value,bits,true)?ComponentNativeHelperStatus::Success:ComponentNativeHelperStatus::Rejected;}
                        catch(...){context.exception=std::current_exception();return ComponentNativeHelperStatus::Exception;}
                    }
                    static ComponentNativeHelperStatus parallel(void* opaque,const ComponentTransfer* moves,std::uint64_t count)noexcept{
                        auto& context=*static_cast<NativeContext*>(opaque);
                        try{
                            const auto& execution=*context.record.execution;const auto& function=*execution.program->functions()[execution.function].executable;
                            if(context.cursor.block>=function.block_indices.size()){context.error="native phi block differs from its catalog";return ComponentNativeHelperStatus::Rejected;}
                            const auto& incoming=function.blocks[function.block_indices[context.cursor.block]].incoming;
                            const auto found=incoming.find(context.cursor.predecessor);
                            if(found==incoming.end() || found->second.data()!=moves || found->second.size()!=count){context.error="native phi map differs from its admitted edge";return ComponentNativeHelperStatus::Rejected;}
                            return context.mover({moves,static_cast<std::size_t>(count)})?ComponentNativeHelperStatus::Success:ComponentNativeHelperStatus::Rejected;
                        }catch(...){context.exception=std::current_exception();return ComponentNativeHelperStatus::Exception;}
                    }
                    static ComponentNativeHelperStatus synchronous(void* opaque,const ComponentOperationPlan* operation)noexcept{
                        auto& context=*static_cast<NativeContext*>(opaque);
                        try{
                            const auto& execution=*context.record.execution;const auto& operations=execution.program->functions()[execution.function].executable->operations;
                            // The native emitter passes an operation pointer
                            // from this authenticated function table. The
                            // public checked boundary has already validated
                            // function and instruction identity; repeating
                            // those pointer checks for every helper call made
                            // the internal ABI pay scheduler-level costs.
                            if(!operation || operation->instruction()>=operations.size()){context.error="native helper plan is absent or outside its admitted function";return ComponentNativeHelperStatus::Rejected;}
                            if(!context.operations)return ComponentNativeHelperStatus::Handoff;
                            if(operation->nonallocating() &&
                                !context.operations->result_contains_references(*operation))
                                return context.operations->execute(*operation,context.access,context.error)?ComponentNativeHelperStatus::Success:ComponentNativeHelperStatus::Rejected;
                            if(operation->nonallocating())
                                return context.operations->execute(*operation,context.access,context.error)?ComponentNativeHelperStatus::Success:ComponentNativeHelperStatus::Rejected;
                            // Active native storage is rooted by the job's
                            // collector enumerator. Allocating operations
                            // still hand off to the managed frame.
                            return ComponentNativeHelperStatus::Handoff;
                        }catch(...){context.exception=std::current_exception();return ComponentNativeHelperStatus::Exception;}
                    }
                    static ComponentNativeHelperStatus host(void* opaque,const ComponentOperationPlan* operation)noexcept{
                        auto& context=*static_cast<NativeContext*>(opaque);
                        try{
                            const auto& execution=*context.record.execution;
                            const auto& function=*execution.program->functions()[execution.function].executable;
                            const auto body_owner=execution.body_owner;
                            if(!body_owner){context.error="native host operation has no executable body";return ComponentNativeHelperStatus::Rejected;}
                            const auto& body=*body_owner;
                            if(!operation || operation->instruction()>=function.operations.size() ||
                                operation->instruction()>=body.instructions.size()){
                                context.error="native host operation is absent or outside its admitted function";
                                return ComponentNativeHelperStatus::Rejected;
                            }
                            if(context.profile)context.profile->record_native_host_call();
                            // Checked language-runtime and aggregate operations are already
                            // represented by an immutable operation plan. Execute them through
                            // the existing typed kernel while the native frame is borrowed;
                            // crossing the scheduler here only adds a continuation boundary.
                            if(context.operations && operation->kind()!=ComponentOperationPlan::Kind::Boundary &&
                                operation->nonallocating() &&
                                !context.operations->result_contains_references(*operation)){
                                if(context.operations->execute(*operation,context.access,context.error)){
                                    if(context.profile)context.profile->record_native_host_completion();
                                    return ComponentNativeHelperStatus::Success;
                                }
                                return ComponentNativeHelperStatus::Rejected;
                            }
                            // Boundary host operations may have a synchronous
                            // implementation even when they publish a managed
                            // result (for example UUID or a bounded string).
                            // Native activations are registered with the job
                            // root enumerator while active, and the inline
                            // host owner performs its own capacity and
                            // suspension checks. Try the authenticated host
                            // implementation first; only an explicit
                            // Unsupported result crosses the scheduler.
                            const auto& host_instruction=body.instructions[operation->instruction()];
                            if(context.inline_host){
                                const auto inline_result=context.inline_host->try_execute_inline(
                                    execution.function,host_instruction,body,
                                    context.access,context.error);
                                if(inline_result==ComponentInlineHostResult::Completed){
                                    if(context.profile)context.profile->record_native_host_completion();
                                    return ComponentNativeHelperStatus::Success;
                                }
                                if(inline_result==ComponentInlineHostResult::Failed)
                                    return ComponentNativeHelperStatus::Rejected;
                                context.error.clear();
                            }
                            if(context.profile){context.profile->record_native_host_handoff();context.profile->record_native_host_handoff_identity(host_instruction.host_module_index,host_instruction.host_function_ordinal);}
                            return ComponentNativeHelperStatus::Handoff;
                        }catch(...){context.exception=std::current_exception();return ComponentNativeHelperStatus::Exception;}
                    }
                    static ComponentNativeHelperStatus direct(void* opaque,std::uint32_t instruction,std::uint32_t target)noexcept{
                        auto& context=*static_cast<NativeContext*>(opaque);
                        try {
                            if (context.profile) context.profile->record_native_direct_call();
                            const auto status=context.owner->run_native_direct_call(context.caller,instruction,target,
                                context.control.remaining,context.error,context.access);
                            if (status==ComponentNativeHelperStatus::Success) {
                                if (context.profile) context.profile->record_native_direct_completion(target);
                            } else if(status==ComponentNativeHelperStatus::Activation){
                                context.cursor.instruction=instruction+1;
                                if(context.profile)context.profile->record_async_fused_entry();
                            } else if(status==ComponentNativeHelperStatus::CallActivation){
                                if (context.profile) context.profile->record_native_managed_frame_activation(target);
                            } else if(status==ComponentNativeHelperStatus::Handoff){
                                if (context.profile) context.profile->record_native_direct_fallback();
                            }
                            return status;
                        } catch (...) { context.exception=std::current_exception(); return ComponentNativeHelperStatus::Exception; }
                    }
                    static ComponentNativeHelperStatus indirect(void* opaque,std::uint32_t instruction)noexcept{
                        auto& context=*static_cast<NativeContext*>(opaque);
                        try {
                            const auto status=context.owner->run_native_indirect_call(
                                context.caller,instruction,context.control.remaining,context.access,context.error);
                            if(status==ComponentNativeHelperStatus::Activation)
                                context.cursor.instruction=instruction+1;
                            if(context.profile){
                                if(status==ComponentNativeHelperStatus::Activation)context.profile->record_native_indirect_activation();
                                else if(status==ComponentNativeHelperStatus::CallActivation)context.profile->record_native_indirect_frame_activation();
                                else if(status==ComponentNativeHelperStatus::Handoff){
                                    context.profile->record_native_indirect_fallback();
                                    context.profile->record_native_indirect_fallback_reason(7);
                                }
                            }
                            return status;
                        } catch (...) { context.exception=std::current_exception(); return ComponentNativeHelperStatus::Exception; }
                    }
                    static ComponentNativeHelperStatus closure(void* opaque,std::uint32_t)noexcept{
                        auto& context=*static_cast<NativeContext*>(opaque);
                        try {
                            return context.owner->complete_closure_impl(context.caller,context.error)
                                ? ComponentNativeHelperStatus::Success
                                : ComponentNativeHelperStatus::Handoff;
                        } catch (...) { context.exception=std::current_exception(); return ComponentNativeHelperStatus::Exception; }
                    }
                    static ComponentNativeHelperStatus global(void* opaque,std::uint32_t instruction)noexcept{
                        auto& context=*static_cast<NativeContext*>(opaque);
                        try {
                            if(!context.module)return ComponentNativeHelperStatus::Handoff;
                            const auto body_owner=context.record.execution->body_owner;
                            if(!body_owner){context.error="native global operation has no executable body";return ComponentNativeHelperStatus::Rejected;}
                            const auto& body=*body_owner;
                            if(instruction>=body.instructions.size()){
                                context.error="native global operation is outside its admitted function";
                                return ComponentNativeHelperStatus::Rejected;
                            }
                            return context.module->execute(body.instructions[instruction],context.access,context.error)
                                ? ComponentNativeHelperStatus::Success : ComponentNativeHelperStatus::Rejected;
                        } catch (...) { context.exception=std::current_exception(); return ComponentNativeHelperStatus::Exception; }
                    }
                    static ComponentNativeHelperStatus synchronous_batch(void* opaque,const ComponentOperationPlan* first,std::uint64_t count)noexcept{
                        auto& context=*static_cast<NativeContext*>(opaque);
                        try{
                            const auto& execution=*context.record.execution;const auto& operations=execution.program->functions()[execution.function].executable->operations;
                            const auto begin=reinterpret_cast<std::uintptr_t>(operations.data());
                            const auto end=begin+operations.size()*sizeof(ComponentOperationPlan);
                            const auto at=reinterpret_cast<std::uintptr_t>(first);
                            if(!first || !count || at<begin || at>end || (at-begin)%sizeof(ComponentOperationPlan)!=0 ||
                                count>operations.size()-(at-begin)/sizeof(ComponentOperationPlan)){
                                context.error="native operation batch differs from its admitted function";return ComponentNativeHelperStatus::Rejected;
                            }
                            const auto offset=(at-begin)/sizeof(ComponentOperationPlan);
                            if(!context.operations)return ComponentNativeHelperStatus::Handoff;
                            for(std::uint64_t i=0;i<count;++i){
                                const auto& operation=operations[offset+i];
                                if(operation.function()!=execution.function || !operation.nonallocating()){
                                    context.error="native operation batch crosses its admitted execution boundary";return ComponentNativeHelperStatus::Rejected;
                                }
                                const bool ok = !context.operations->result_contains_references(operation)
                                    ? context.operations->execute(operation,context.access,context.error)
                                    : false;
                                if(!ok)return ComponentNativeHelperStatus::Rejected;
                            }
                            return ComponentNativeHelperStatus::Success;
                        }catch(...){context.exception=std::current_exception();return ComponentNativeHelperStatus::Exception;}
                    }
                } context{record,native_cursor,error,access,operations_owner_.get(),module_owner_.get(),inline_host_,cost_profile_,this,handle,control,write,parallel,{}};
                ComponentNativeFrame frame{words.data(),flags,words.data()+layout.storage().component_words,flags+layout.storage().values,
                    layout.ranges().words,layout.storage().values,&context,NativeContext::reference,NativeContext::parallel,
                    NativeContext::synchronous,NativeContext::synchronous_batch,NativeContext::host,NativeContext::direct,
                    NativeContext::indirect,NativeContext::closure,NativeContext::global};
                const auto native_code = cursor.use_jit ? tiers_owner_->jit_for(cursor.function) :
                    (cursor.use_optimized ? tiers_owner_->native_optimized() : tiers_owner_->native_baseline());
                native_prepare_scope.reset();
                bool accepted=false;
                {
                    ComponentCostProfile::Scope native_scope(cost_profile_,ComponentCostProfile::Phase::Native,cursor.function);
                    accepted=native_code->run(cursor.function,frame,native_cursor,control,error);
                }
                if(cost_profile_) cost_profile_->record_native_instructions(budget-control.remaining,cursor.function);
                if(context.exception)std::rethrow_exception(context.exception);
                cursor.block=native_cursor.block;cursor.instruction=native_cursor.instruction;cursor.predecessor=native_cursor.predecessor;cursor.entered=native_cursor.entered!=0;
                quantum=control.remaining;
                if(!accepted){fail();return;}
                if(control.exit==ComponentNativeExit::Continue){
                    // A synchronous indirect call pushed a managed child
                    // frame into this job. Let the scheduler re-enter the
                    // deepest frame without publishing a ready boundary.
                    output=Boundary{Action::Continue,cursor.instruction,{},budget-quantum,cursor.function};
                    return;
                }
                if(control.exit==ComponentNativeExit::Yield){output=Boundary{Action::Yield,cursor.instruction,{},budget-quantum,cursor.function};return;}
                if(control.exit==ComponentNativeExit::Return || control.exit==ComponentNativeExit::Await){
                    if(cursor.block>=function.block_indices.size()){
                        error="native terminal exit has no admitted block";fail();return;
                    }
                    const auto& terminal=body.blocks[function.block_indices[cursor.block]].terminator;
                    if(control.exit==ComponentNativeExit::Return){
                        if(terminal.kind!=VJ_CPP_TERMINATOR_RETURN){
                            error="native return exit disagrees with its checked terminator";fail();return;
                        }
                        const auto result=terminal.result_type==VJ_CPP_SCALAR_VOID
                            ? std::optional<std::uint32_t>{} : std::optional<std::uint32_t>(terminal.value);
                        if(result && (*result>=layout.ranges().values.size() || !flags[*result])){
                            error="native return exit has an uninitialized result";fail();return;
                        }
                        cursor.returned=true;
                        stop(Action::Return,result);
                    }else{
                        if(terminal.kind!=VJ_CPP_TERMINATOR_SUSPEND){
                            error="native await exit disagrees with its checked terminator";fail();return;
                        }
                        stop(Action::Await);
                    }
                    return;
                }
                if(control.exit==ComponentNativeExit::Handoff && cost_profile_){
                    cost_profile_->record_native_handoff();
                    cost_profile_->record_native_handoff_reason(control.reserved);
                    if(cursor.instruction<body.instructions.size()){
                        cost_profile_->record_native_handoff_opcode(body.instructions[cursor.instruction].opcode);
                        if(body.instructions[cursor.instruction].opcode==VJ_CPP_OPCODE_CALL_DIRECT)
                            cost_profile_->record_native_direct_handoff_target(body.instructions[cursor.instruction].target_function);
                    }
                }
                if(control.exit!=ComponentNativeExit::Handoff){if(error.empty())error=control.exit==ComponentNativeExit::Uninitialized?"native cursor input is uninitialized":"native cursor or helper rejected execution";fail();return;}
                // Native code deliberately stops at an ordinary direct call.
                // Publish the existing scheduler boundary immediately instead
                // of spending another interpreter turn rediscovering the same
                // instruction.  The scheduler still owns child creation,
                // argument transfer, roots, collection, and return validation.
                if(cursor.instruction<body.instructions.size() &&
                    body.instructions[cursor.instruction].opcode==VJ_CPP_OPCODE_CALL_DIRECT){
                    const auto& call=body.instructions[cursor.instruction];
                    const auto target_certificate=call.target_function<cursor.program->functions().size()
                        ? cursor.program->body_certificate(call.target_function) : nullptr;
                    if(call.target_function>=cursor.program->functions().size() || !target_certificate ||
                        cursor.instruction>=function.direct_indices.size() ||
                        function.direct_indices[cursor.instruction]==SIZE_MAX ||
                        function.direct_indices[cursor.instruction]>UINT32_MAX){
                        error="native direct-call handoff target is outside the checked program";
                        fail();return;
                    }
                    const auto direct_site=static_cast<std::uint32_t>(function.direct_indices[cursor.instruction]);
                    if(direct_site>=cursor.program->direct_sites().size()){
                        error="native direct-call handoff target has no published call site";
                        fail();return;
                    }
                    if(cursor.program->direct_sites()[direct_site].resolved_target==UINT32_MAX &&
                        !cursor.program->ensure_call_site(cursor.function,cursor.instruction,error)){
                        fail();return;
                    }
                    if(cursor.program->direct_sites()[direct_site].resolved_target==UINT32_MAX ||
                        cursor.program->direct_sites()[direct_site].resolved_target>=cursor.program->functions().size()){
                        error="native direct-call handoff target has no resolved target";
                        fail();return;
                    }
                    const auto resolved_target=cursor.program->direct_sites()[direct_site].resolved_target;
                    const auto resolved_certificate=cursor.program->body_certificate(resolved_target);
                    if(!resolved_certificate){
                        error="native direct-call handoff target has no semantic certificate";
                        fail();return;
                    }
                    const auto action=resolved_certificate->asynchronous
                        ? Action::Effect : Action::ManagedCall;
                    stop(action,call.result_type==VJ_CPP_SCALAR_VOID?std::nullopt:std::optional(call.result),
                        ManagedCallRequest{direct_site,resolved_target,cursor.program->direct_sites()[direct_site].target_identity});
                    return;
                }
                // Native helpers may hand off a host, aggregate, closure, or
                // indirect operation after executing the preceding prefix.
                // Preserve the checked cursor and publish the ordinary managed
                // boundary so the product effect path executes that instruction
                // exactly once.
                if (cursor.instruction < body.instructions.size()) {
                    const auto& handed = body.instructions[cursor.instruction];
                    if (handed.opcode == VJ_CPP_OPCODE_CALL_INDIRECT) {
                        stop(Action::IndirectCall,
                            handed.result_type == VJ_CPP_SCALAR_VOID ? std::nullopt : std::optional(handed.result));
                        return;
                    }
                    stop(Action::Effect,
                        handed.result_type == VJ_CPP_SCALAR_VOID || handed.result == UINT32_MAX
                            ? std::nullopt : std::optional(handed.result));
                    return;
                }
                if(error.empty()) error="native handoff has no admitted continuation";
                fail();return;
            }
            while(quantum){--quantum;
                if(cost_profile_)cost_profile_->record_checked_instruction(cursor.function);
                const auto& trace = cursor.trace_plan;
                const auto trace_hit = trace && cursor.block == trace->block_id();
                const auto index = trace_hit ? trace->block_index() : function.block_indices[cursor.block];
                const auto& block=body.blocks[index];
                if(!cursor.entered){const auto& plan=function.blocks[index];if(!plan.incoming.empty()){
                    const auto found=plan.incoming.find(cursor.predecessor);if(found==plan.incoming.end()){error="cursor phi predecessor is absent";fail();return;}
                    if(!parallel(found->second)){fail();return;}}
                    cursor.instruction=plan.first_non_phi;cursor.entered=true;
                }
                // A published trace plan is a proof-bounded straight-line
                // sequence. Batch only its nonallocating operation plans and
                // non-shared scalar local moves; branches, calls, allocation,
                // host effects, shared locals, and reference-producing results
                // remain ordinary boundaries. The next iteration still visits
                // the ordinary terminator logic, so return and budget
                // semantics remain unchanged.
                if (trace_hit && trace->specialized_operations() && operations_owner_ &&
                    cursor.instruction >= trace->first_instruction() &&
                    cursor.instruction < trace->first_instruction() + trace->instruction_count()) {
                    const auto trace_end = trace->first_instruction() + trace->instruction_count();
                    while (cursor.instruction < trace_end) {
                        const auto& trace_instruction = body.instructions[cursor.instruction];
                        const auto is_trace_scalar = [](auto opcode) {
                            switch (opcode) {
                            case VJ_CPP_OPCODE_BOOL_CONSTANT: case VJ_CPP_OPCODE_INT_CONSTANT:
                            case VJ_CPP_OPCODE_FLOAT_CONSTANT: case VJ_CPP_OPCODE_ADD_INT:
                            case VJ_CPP_OPCODE_SUBTRACT_INT: case VJ_CPP_OPCODE_MULTIPLY_INT:
                            case VJ_CPP_OPCODE_LESS_THAN_INT: case VJ_CPP_OPCODE_EQUAL_INT:
                            case VJ_CPP_OPCODE_EQUAL_BOOL: case VJ_CPP_OPCODE_ADD_FLOAT:
                            case VJ_CPP_OPCODE_SUBTRACT_FLOAT: case VJ_CPP_OPCODE_MULTIPLY_FLOAT:
                            case VJ_CPP_OPCODE_DIVIDE_FLOAT: case VJ_CPP_OPCODE_LESS_THAN_FLOAT:
                            case VJ_CPP_OPCODE_EQUAL_FLOAT: case VJ_CPP_OPCODE_NEGATE_INT:
                            case VJ_CPP_OPCODE_NEGATE_FLOAT: case VJ_CPP_OPCODE_NOT_BOOL:
                                return true;
                            default:
                                return false;
                            }
                        }(trace_instruction.opcode);
                        if (is_trace_scalar) {
                            if (!trace_scalar(trace_instruction)) {
                                fail();
                                return;
                            }
                            ++cursor.instruction;
                            if (!quantum) break;
                            --quantum;
                            if (cost_profile_) cost_profile_->record_checked_instruction(cursor.function);
                            continue;
                        }
                        if (trace_instruction.opcode == VJ_CPP_OPCODE_LOAD_LOCAL ||
                            trace_instruction.opcode == VJ_CPP_OPCODE_STORE_LOCAL) {
                            if (trace_instruction.local_slot >= function.shared_locals.size() ||
                                function.shared_locals[trace_instruction.local_slot]) {
                                error = "trace local operation crosses a shared-local boundary";
                                fail();
                                return;
                            }
                            const ComponentTransfer move{
                                trace_instruction.opcode == VJ_CPP_OPCODE_LOAD_LOCAL
                                    ? trace_instruction.result
                                    : function.local_base + trace_instruction.local_slot,
                                trace_instruction.opcode == VJ_CPP_OPCODE_LOAD_LOCAL
                                    ? function.local_base + trace_instruction.local_slot
                                    : trace_instruction.left};
                            if (!parallel({&move, 1})) {
                                fail();
                                return;
                            }
                            ++cursor.instruction;
                            if (!quantum) break;
                            --quantum;
                            if (cost_profile_) cost_profile_->record_checked_instruction(cursor.function);
                            continue;
                        }
                        const auto& trace_operation = function.operations[cursor.instruction];
                        if (!operations_owner_->execute_admitted(trace_operation, access, error)) {
                            fail();
                            return;
                        }
                        ++cursor.instruction;
                        if (!quantum) break;
                        --quantum;
                        if (cost_profile_) cost_profile_->record_checked_instruction(cursor.function);
                    }
                    continue;
                }
                if(cursor.instruction==block.first_instruction+block.instruction_count){const auto& term=block.terminator;
                    if(term.kind==VJ_CPP_TERMINATOR_BRANCH){branch(term.first_block);continue;}
                    if(term.kind==VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH){std::uint64_t condition;if(!read(term.value,condition)){fail();return;}branch(condition?term.first_block:term.second_block);continue;}
                    if(term.kind==VJ_CPP_TERMINATOR_SUSPEND){stop(Action::Await);return;}
                    if(term.kind==VJ_CPP_TERMINATOR_FAILURE){
                        error="language throw";
                        fail();
                        return;
                    }
                    auto returned=term.result_type==VJ_CPP_SCALAR_VOID?std::optional<std::uint32_t>{}:std::optional(term.value);
                    if(returned && !flags[*returned]){error="cursor Return input is uninitialized";fail();return;}
                    cursor.returned=true;stop(Action::Return,returned);return;
                }
                const auto& op=body.instructions[cursor.instruction];
                const auto& operation=function.operations[cursor.instruction];
                if(operations_owner_ && operation.nonallocating()){
                    if(!operations_owner_->execute_admitted(operation,access,error)){fail();return;}
                    ++cursor.instruction;continue;
                }
                if (inline_host_) {
                    const auto inline_result=inline_host_->try_execute_inline(
                        cursor.function,op,body,access,error);
                    if (inline_result==ComponentInlineHostResult::Failed){
                        fail();return;
                    }
                    if (inline_result==ComponentInlineHostResult::Completed){
                        ++cursor.instruction;continue;
                    }
                }
                std::uint64_t left=0,right=0,value=0;bool reference_value=false;
                switch(op.opcode){
                case VJ_CPP_OPCODE_BOOL_CONSTANT:case VJ_CPP_OPCODE_INT_CONSTANT:case VJ_CPP_OPCODE_FLOAT_CONSTANT:
                case VJ_CPP_OPCODE_FUNCTION_ID:
                    value=std::bit_cast<std::uint64_t>(op.immediate);reference_value=op.opcode==VJ_CPP_OPCODE_FUNCTION_ID;break;
                case VJ_CPP_OPCODE_LOAD_LOCAL:case VJ_CPP_OPCODE_STORE_LOCAL:{
                    if(op.local_slot>=function.shared_locals.size()){
                        error="checked local slot is outside its shared-local table (function="+
                            std::to_string(cursor.function)+", instruction="+std::to_string(cursor.instruction)+
                            ", local="+std::to_string(op.local_slot)+", shared="+
                            std::to_string(function.shared_locals.size())+")";fail();return;
                    }
                    if(function.shared_locals[op.local_slot]){stop(Action::Effect,op.opcode==VJ_CPP_OPCODE_LOAD_LOCAL?std::optional(op.result):std::nullopt);return;}
                    const ComponentTransfer move{op.opcode==VJ_CPP_OPCODE_LOAD_LOCAL?op.result:function.local_base+op.local_slot,op.opcode==VJ_CPP_OPCODE_LOAD_LOCAL?function.local_base+op.local_slot:op.left};
                    if(!parallel({&move,1})){fail();return;}++cursor.instruction;continue;}
                case VJ_CPP_OPCODE_ADD_INT:case VJ_CPP_OPCODE_SUBTRACT_INT:case VJ_CPP_OPCODE_MULTIPLY_INT:case VJ_CPP_OPCODE_LESS_THAN_INT:case VJ_CPP_OPCODE_EQUAL_INT:case VJ_CPP_OPCODE_EQUAL_BOOL:
                    if(!read(op.left,left)||!read(op.right,right)){fail();return;}
                    if(op.opcode==VJ_CPP_OPCODE_ADD_INT)value=left+right;else if(op.opcode==VJ_CPP_OPCODE_SUBTRACT_INT)value=left-right;else if(op.opcode==VJ_CPP_OPCODE_MULTIPLY_INT)value=left*right;
                    else if(op.opcode==VJ_CPP_OPCODE_LESS_THAN_INT)value=std::bit_cast<std::int64_t>(left)<std::bit_cast<std::int64_t>(right);else value=left==right;break;
                case VJ_CPP_OPCODE_ADD_FLOAT:case VJ_CPP_OPCODE_SUBTRACT_FLOAT:case VJ_CPP_OPCODE_MULTIPLY_FLOAT:
                case VJ_CPP_OPCODE_DIVIDE_FLOAT:case VJ_CPP_OPCODE_LESS_THAN_FLOAT:case VJ_CPP_OPCODE_EQUAL_FLOAT:
                    if(!read(op.left,left)||!read(op.right,right)){fail();return;}
                    if(op.opcode==VJ_CPP_OPCODE_ADD_FLOAT)value=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)+std::bit_cast<double>(right));
                    else if(op.opcode==VJ_CPP_OPCODE_SUBTRACT_FLOAT)value=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)-std::bit_cast<double>(right));
                    else if(op.opcode==VJ_CPP_OPCODE_MULTIPLY_FLOAT)value=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)*std::bit_cast<double>(right));
                    else if(op.opcode==VJ_CPP_OPCODE_DIVIDE_FLOAT)value=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)/std::bit_cast<double>(right));
                    else if(op.opcode==VJ_CPP_OPCODE_LESS_THAN_FLOAT)value=std::bit_cast<double>(left)<std::bit_cast<double>(right);
                    else value=std::bit_cast<double>(left)==std::bit_cast<double>(right);break;
                case VJ_CPP_OPCODE_NEGATE_INT:case VJ_CPP_OPCODE_NOT_BOOL:
                    if(!read(op.left,left)){fail();return;}value=op.opcode==VJ_CPP_OPCODE_NEGATE_INT?std::uint64_t{0}-left:left==0;break;
                case VJ_CPP_OPCODE_NEGATE_FLOAT:
                    if(!read(op.left,left)){fail();return;}value=std::bit_cast<std::uint64_t>(-std::bit_cast<double>(left));break;
                case VJ_CPP_OPCODE_INT_TO_FLOAT:
                    if(!read(op.left,left)){fail();return;}
                    value=std::bit_cast<std::uint64_t>(static_cast<double>(std::bit_cast<std::int64_t>(left)));
                    break;
                case VJ_CPP_OPCODE_CALL_DIRECT:{
                    // The frozen direct-site table is already authenticated at
                    // package publication. CALL_DIRECT must not re-enter the
                    // lazy call-site builder on every invocation.
                    if(cursor.instruction>=function.direct_indices.size()){error="cursor direct-call site is outside its admitted index";fail();return;}
                    const auto site_index=function.direct_indices[cursor.instruction];
                    if(site_index==SIZE_MAX || site_index>UINT32_MAX || site_index>=cursor.program->direct_sites().size()){
                        error="cursor direct-call site has no frozen target";fail();return;
                    }
                    const auto site=static_cast<std::uint32_t>(site_index);
                    if(cursor.program->direct_sites()[site].resolved_target==UINT32_MAX &&
                        !cursor.program->ensure_call_site(cursor.function,cursor.instruction,error)){
                        fail();return;
                    }
                    const auto resolved_target = cursor.program->direct_sites()[site].resolved_target;
                    if (resolved_target == UINT32_MAX) {
                        error="cursor direct-call site has no resolved target";fail();return;
                    }
                    const auto& published_site=cursor.program->direct_sites()[site];
                    // Source-lazy targets intentionally publish an unbound
                    // call site until invocation. Dispatch class is the
                    // authenticated async fact; dereferencing the optional
                    // target object would turn a valid deferred call into a
                    // null-pointer failure.
                    stop(published_site.dispatch_class==CheckedComponentProgram::DirectDispatchClass::Asynchronous
                        ? Action::Effect : Action::ManagedCall,
                        op.result_type==VJ_CPP_SCALAR_VOID?std::nullopt:std::optional(op.result),
                        ManagedCallRequest{site,resolved_target,published_site.target_identity});return;}
                case VJ_CPP_OPCODE_RECORD_PRIMITIVE:case VJ_CPP_OPCODE_ARRAY_PRIMITIVE:
                    if(op.immediate==4){if(!access.copy(op.result,body.call_arguments[op.first_call_argument].value,error)){fail();return;}++cursor.instruction;continue;}
                    stop(Action::Effect,op.result_type==VJ_CPP_SCALAR_VOID?std::nullopt:std::optional(op.result));return;
                case VJ_CPP_OPCODE_CALL_INDIRECT:
                    if (!cursor.program->ensure_call_site(cursor.function,cursor.instruction,error)){fail();return;}
                    stop(Action::IndirectCall,op.result_type==VJ_CPP_SCALAR_VOID?std::nullopt:std::optional(op.result));return;
                case VJ_CPP_OPCODE_MAKE_CLOSURE:
                    if (!cursor.program->ensure_call_site(cursor.function,cursor.instruction,error)){fail();return;}
                    stop(Action::Effect,op.result_type==VJ_CPP_SCALAR_VOID?std::nullopt:std::optional(op.result));return;
                default:stop(Action::Effect,op.result_type==VJ_CPP_SCALAR_VOID || op.result==UINT32_MAX?std::nullopt:std::optional(op.result));return;
                }
                if(!write(op.result,value,reference_value)){fail();return;}++cursor.instruction;
            }
            output=Boundary{Action::Yield,cursor.instruction,{},budget,cursor.function};
        }); }catch(...){record.phase=Phase::Failed;throw;}return output;
    }

    // Complete one admitted Effect without manufacturing a legacy activation.
    // The callback receives the exact source instruction, its immutable body
    // table and one lexical value borrow. It cannot re-enter this job, retain
    // the borrow, collect, schedule, or invoke source code. Cursor advancement
    // is committed only after the callback reports success.
    // Native managed calls need a non-destructive probe for effects:
    // Unsupported means "return to the normal scheduler boundary", while a
    // failed effect must poison the child. Reusing complete_effect would turn
    // a capability miss into a permanent frame failure.
    template<class Complete>
    std::optional<bool> try_complete_inline_effect(const Handle& handle,Complete&& complete,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution ||
            record.execution->returned || !record.execution->pending ||
            record.execution->pending->action!=Action::Effect ||
            record.execution->pending->instruction!=record.execution->instruction){
            error="inline effect completion requires its exact deepest boundary";return false;
        }
        auto& cursor=*record.execution;const auto& function=*cursor.program->functions()[cursor.function].executable;
        const auto body_owner=cursor.program->executable_body(cursor.function);
        if(!body_owner){error="inline effect has no executable body";record.phase=Phase::Failed;return false;}
        const auto& body=*body_owner;
        if(cursor.instruction>=body.instructions.size() || cursor.instruction>=function.operations.size()){
            error="inline effect cursor is outside its admitted tables";record.phase=Phase::Failed;return false;
        }
        ComponentInlineHostResult result=ComponentInlineHostResult::Unsupported;
        try{handle.storage_->with_words(handle.memory_,[&](auto words){
            const auto& dimensions=record.layout->storage();
            auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
            ComponentValueAccess access(record.layout,references_,words.first(dimensions.component_words),
                words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},
                words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},
                words.subspan(dimensions.binding_offset,dimensions.binding_words));
            result=std::forward<Complete>(complete)(cursor.function,body.instructions[cursor.instruction],body,access,error);
        });}catch(...){record.phase=Phase::Failed;throw;}
        if(result==ComponentInlineHostResult::Unsupported){error.clear();return std::nullopt;}
        if(result==ComponentInlineHostResult::Failed){record.phase=Phase::Failed;return false;}
        ++cursor.instruction;cursor.pending.reset();cursor.allocation_retry=false;return true;
    }

    template<class Complete>
    bool complete_effect(const Handle& handle,Complete&& complete,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution ||
            record.execution->returned || !record.execution->pending ||
            record.execution->pending->action!=Action::Effect ||
            record.execution->pending->instruction!=record.execution->instruction){
            error="effect completion requires its exact deepest pending job boundary";return false;
        }
        auto& cursor=*record.execution;const auto& function=*cursor.program->functions()[cursor.function].executable;
        const auto body_owner=cursor.program->executable_body(cursor.function);
        if(!body_owner){error="effect completion has no executable body";record.phase=Phase::Failed;return false;}
        const auto& body=*body_owner;
        if(cursor.instruction>=body.instructions.size() || cursor.instruction>=function.operations.size()){
            error="effect completion cursor is outside its admitted instruction tables";record.phase=Phase::Failed;return false;
        }
        bool completed=false;
        try{
            handle.storage_->with_words(handle.memory_,[&](auto words){
                const auto& dimensions=record.layout->storage();
                auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
                ComponentValueAccess access(record.layout,references_,
                    words.first(dimensions.component_words),
                    words.subspan(dimensions.component_words,dimensions.component_words),
                    {flags,dimensions.values},
                    {flags+dimensions.values,dimensions.values},
                    words.subspan(2*dimensions.component_words+dimensions.flag_words,
                        dimensions.traversal_words),{},
                    words.subspan(dimensions.binding_offset,dimensions.binding_words));
                completed=std::forward<Complete>(complete)(body.instructions[cursor.instruction],body,access,error);
            });
        }catch(...){record.phase=Phase::Failed;throw;}
        if(!completed){record.phase=Phase::Failed;return false;}
        ++cursor.instruction;cursor.pending.reset();cursor.allocation_retry=false;return true;
    }
    RootSource root_source(const RootSource* parent=nullptr)noexcept{return {parent,this,enumerate};}
    static bool enumerate(const void* context,RootSink sink,void* sink_context,std::string& error){
        error.clear();
        if(!context||!sink){error="typed job roots require an owner and sink";return false;}
        auto& job=*static_cast<ComponentJobFrames*>(const_cast<void*>(context));if(job.thread_!=std::this_thread::get_id() || job.busy_ || job.enumerating_){error="typed job root enumeration requires its permitted owner scope";return false;}Busy guard(job.enumerating_);
        for (const auto& frame : job.frames_)
            if(frame.producer && !sink(sink_context,std::span(&frame.producer->task,1),error))return false;
        for(const auto& frame : job.frames_){
            if(!frame.storage){error="job root frame has no storage owner";return false;}
            bool accepted=true;
            frame.storage->with_words(frame.memory,[&](auto words){
            const auto& layout=*frame.layout;
            for(auto payload:words.subspan(layout.storage().binding_offset,layout.storage().binding_words))if(payload){
                if(!job.environment_owner_){error="bound job local has no environment owner";accepted=false;return;}
                const VjValue cell{VJ_VALUE_HEAP_HANDLE,job.environment_owner_->cell_arena(),payload};
                if(!sink(sink_context,{&cell,1},error)){accepted=false;return;}
            }
            const auto* initialized=reinterpret_cast<const unsigned char*>(words.data()+2*layout.storage().component_words);
            for(std::size_t value=0;value<layout.storage().values;++value){
                if(!initialized[value])continue;
                const auto at=layout.ranges().values[value];
                if(!job.shapes_->layouts()[at.shape].contains_references)continue;
                if(!walk_component_value(*job.shapes_,at.shape,words.subspan(at.offset,job.shapes_->layouts()[at.shape].words),{},true,job.traversal_,
                    [&](std::uint32_t,IRTypeKind kind,std::uint64_t payload){const auto reference=job.reference(kind,payload);return sink(sink_context,{&reference,1},error);},error)){accepted=false;return;}
            }
            });
            if(!accepted || !error.empty())return false;
        }
        // Native activations are reusable storage, not frame records. While
        // one is active it can hold freshly allocated strings/arrays before
        // the managed caller receives the result. Treat those slots as roots
        // during any collector boundary so a native handoff cannot expose a
        // stale generation handle.
        for(const auto& activation : job.native_activations_){
            if(!activation.active || !activation.layout || !activation.access)continue;
            const auto& layout=*activation.layout;
            const auto* flags=reinterpret_cast<const unsigned char*>(activation.words.data()+2*layout.storage().component_words);
            for(std::size_t value=0;value<layout.storage().values;++value){
                if(!flags[value])continue;
                const auto at=layout.ranges().values[value];
                if(!job.shapes_->layouts()[at.shape].contains_references)continue;
                if(!walk_component_value(*job.shapes_,at.shape,
                    std::span<const std::uint64_t>(activation.words).subspan(at.offset,job.shapes_->layouts()[at.shape].words),{},true,job.traversal_,
                    [&](std::uint32_t,IRTypeKind kind,std::uint64_t payload){
                        const auto reference=job.reference(kind,payload);
                        return sink(sink_context,{&reference,1},error);
                    },error))return false;
            }
        }
        return true;
    }
};
// Unpublished child ownership. No execution or parent publication API is exposed
// before scheduler admission. Abandoning preparation cancels its output Task.
class ComponentJobFrames::AsyncPreparation final {
    friend class ComponentJobFrames;
    friend class ComponentJobScheduler;
    std::unique_ptr<ComponentJobFrames> child_;
    Handle caller_,root_;
    std::uint32_t function_,instruction_;
    std::uint64_t sequence_;
    std::shared_ptr<const ComponentCallSite> site_;
    std::uint32_t result_shape_;
    VjValue task_;
    bool indirect_;
    std::uint64_t callable_payload_;
    AsyncPreparation(std::unique_ptr<ComponentJobFrames> child,Handle caller,Handle root,
        std::uint32_t function,std::uint32_t instruction,std::uint64_t sequence,
        std::shared_ptr<const ComponentCallSite> site,std::uint32_t result_shape,VjValue task,bool indirect,std::uint64_t callable_payload)
        :child_(std::move(child)),caller_(caller),root_(root),function_(function),instruction_(instruction),
         sequence_(sequence),site_(std::move(site)),result_shape_(result_shape),task_(task),indirect_(indirect),callable_payload_(callable_payload){}
public:
    AsyncPreparation(const AsyncPreparation&)=delete;
    AsyncPreparation& operator=(const AsyncPreparation&)=delete;
    VjValue task() const noexcept{return task_;}
    std::uint32_t result_shape() const noexcept{return result_shape_;}
    RootSource root_source(const RootSource* next=nullptr)const{return child_->root_source(next);}
    CollectionLease freeze(){return CollectionLease(*child_);}
};
inline std::unique_ptr<ComponentJobFrames::AsyncPreparation> ComponentJobFrames::prepare_async_child_impl(
    const Handle& caller,std::shared_ptr<ConstructionRoots> roots,std::size_t word_limit,std::size_t segment_words,std::string& error,const Invocation* resolved){
    error.clear();if(!enter(error)||!valid(caller,error))return {};Busy guard(busy_);
    auto& record=frames_[caller.slot_];
    if(caller.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution || !task_owner_ ||
        !roots || !roots->belongs_to(*references_)){
        error="async preparation requires its deepest running caller and exact idle Task/root owners";return {};
    }
    const auto& cursor=*record.execution;const auto& function=*cursor.program->functions()[cursor.function].executable;
    const auto body_owner=cursor.program->executable_body(cursor.function);
    if(!body_owner){error="async preparation has no executable body";return {};}
    const auto& body=*body_owner;
    if(cursor.returned || !cursor.pending || cursor.pending->instruction!=cursor.instruction || cursor.instruction>=body.instructions.size()){
        error="async preparation requires its actual pending call";return {};
    }
    const bool indirect=cursor.pending->action==Action::IndirectCall;
    std::optional<Invocation> selected;
    if(indirect){
        selected=resolved?std::optional<Invocation>(*resolved):select_indirect_impl(caller,error);if(!selected)return {};
        if(selected->native || !selected->target){
            error="native indirect callable cannot enter an asynchronous language child";
            return {};
        }
        if(selected->function>=cursor.program->functions().size() || cursor.instruction>=function.indirect_indices.size() ||
            function.indirect_indices[cursor.instruction]==SIZE_MAX ||
            cursor.program->indirect_sites()[function.indirect_indices[cursor.instruction]].site.get()!=selected->site.get() ||
            cursor.program->functions()[selected->function].executable->target.get()!=selected->target.get()){
            error="resolved async invocation differs from its pending site";return {};
        }
    }
    else{
        if(cursor.pending->action!=Action::Effect || body.instructions[cursor.instruction].opcode!=VJ_CPP_OPCODE_CALL_DIRECT ||
            cursor.instruction>=function.direct_indices.size() || function.direct_indices[cursor.instruction]==SIZE_MAX){
            error="async preparation has no frozen direct call";return {};
        }
        const auto& admitted=cursor.program->direct_sites()[function.direct_indices[cursor.instruction]];
        if(!cursor.program->ensure_function_plan(admitted.target,error)) return {};
        if(cursor.program->functions()[admitted.target].closure_code){error="direct async target requires capture authority";return {};}
        selected=Invocation{admitted.site,cursor.program->functions()[admitted.target].executable->target,admitted.target,{},{}};
    }
    const auto& target=selected->target;
    const bool async_signature_matches = selected->site && selected->site->signature_ && target->signature_ &&
        selected->site->signature_ <= shapes_->graph().nodes().size() && target->signature_ <= shapes_->graph().nodes().size() &&
        shapes_->graph().structurally_equivalent(selected->site->signature_-1, target->signature_-1);
    if(!target->asynchronous_ || selected->site->caller_.get()!=record.layout.get() || !async_signature_matches ||
        (selected->site->target_ && selected->site->target_.get()!=target.get())){
        error="async preparation requires its exact admitted asynchronous target";return {};
    }
    const auto task_shape=target->result_shape_;
    auto child=std::make_unique<ComponentJobFrames>(shapes_,references_,word_limit,segment_words,frame_limit_,cost_profile_);
    auto root=child->push(target->frame_,error);if(!root)return {};
    {Busy child_guard(child->busy_);
        if(!child->transfer_impl(*root,*this,caller,target->parameters_.size(),[&](auto i){
            const auto formal=target->parameters_[i];return ComponentTransfer{formal.destination,selected->site->arguments_[formal.argument]};
        },error))return {};
    }
    if(!child->bind_execution_impl(*root,program_owner_,selected->function,error,tiers_owner_,bool(selected->closure.payload)) ||
        !child->bind_tasks(task_owner_,error) ||
        !child->bind_roots(roots,error) ||
        (operations_owner_ && !child->bind_operations(operations_owner_,error)) ||
        (inline_host_ && !child->bind_inline_host(inline_host_,error)) ||
        (module_owner_ && !child->bind_module_state(module_owner_,error)) ||
        (environment_owner_ && !child->bind_environments(environment_owner_,environment_roots_,error)))return {};
    if(!child->finalize_native_admission(error))return {};
    {Busy child_guard(child->busy_);
        if(!child->install_captures_impl(*root,*program_owner_,selected->function,selected->closure,error))return {};
    }
    auto publication=task_owner_->pending(*shapes_->graph().identity(task_shape),error);if(!publication)return {};
    struct PendingGuard {
        ComponentTaskStore::Publication& publication;
        ~PendingGuard(){if(publication.resolver){std::string detail;if(!publication.resolver->cancel(detail))std::terminate();}}
    } pending_guard{*publication};
    const auto task=publication->task;
    if(!child->bind_producer(*root,std::move(*publication),std::move(roots),error))return {};
    return std::unique_ptr<AsyncPreparation>(new AsyncPreparation(std::move(child),caller,*root,cursor.function,
        cursor.instruction,record.sequence,selected->site,*shapes_->graph().identity(task_shape),task,indirect,selected->callable.payload));
}
} // namespace vj::engine::cpp
