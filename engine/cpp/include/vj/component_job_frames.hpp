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
#include "vj/component_cleanup_stack.hpp"
#include "vj/runtime/startup_trace_impl.hpp"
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
        struct CleanupCursor final {
            std::uint32_t site_identity=UINT32_MAX,body_function=UINT32_MAX,
                body_block=UINT32_MAX,parent_block=UINT32_MAX;
            std::uint64_t registration=UINT64_MAX;
            std::uint32_t block=UINT32_MAX,instruction=0,predecessor=UINT32_MAX;
            bool entered=false,active=false;
            std::uint32_t saved_block=UINT32_MAX,saved_instruction=0,saved_predecessor=UINT32_MAX;
            bool saved_entered=false,saved_returned=false;
            std::optional<Boundary> saved_pending;
        };
        const CheckedComponentProgram* program;std::uint32_t function,block;
        Execution(const CheckedComponentProgram* owner,std::uint32_t function_id,std::uint32_t entry)
            :program(owner),function(function_id),block(entry) {}
        std::uint32_t predecessor=UINT32_MAX,instruction=0;bool entered=false,returned=false;
        bool tier_decided=false,use_native=false,use_jit=false,use_optimized=false;
        std::uint64_t tier_epoch=0;
        std::uint64_t feedback_epoch=0;
        std::optional<Boundary> pending;
        bool allocation_retry=false;
        std::optional<Waiting> waiting;
        // Cleanup registration is owned by the activation and survives an
        // await until the scheduler has joined every registered region.
        ComponentCleanupStack cleanup;
        // Once runtime cleanup execution is wired, this cursor becomes the
        // sole continuation authority for a cleanup body across await.
        std::optional<CleanupCursor> cleanup_cursor;
        // Lazily retained dominator facts for advisory backedge feedback.
        // The fixed storage keeps feedback allocation-free and bounded.
        std::array<std::uint64_t, 64> cfg_dominators{};
        std::array<std::uint64_t, 64> cfg_predecessors{};
        std::uint32_t cfg_dominator_count=0;
        bool cfg_dominators_ready=false;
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
        mutable std::optional<RootLiveSet> cleanup_live;
        std::optional<Producer> producer;
    };
    // Lexical machine borrow of an existing checked child frame. The frame
    // remains the scheduler/root owner across a native yield or handoff.
    struct NativeMachineContext {
        ComponentValueAccess* access = nullptr;
        ComponentJobOperations* operations = nullptr;
        const CheckedFunctionTables* body = nullptr;
        const CheckedComponentProgram::FunctionLayout* layout = nullptr;
        std::string* error = nullptr;
        std::exception_ptr* exception = nullptr;
        std::uint32_t function = UINT32_MAX;
        ComponentCostProfile* profile = nullptr;
        const ComponentNativeCursor* cursor = nullptr;
        ComponentJobFrames* frames = nullptr;
        Handle caller;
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
                if (operation->requires_allocation()) {
                    return context.operations->execute_bounded_allocation(
                        *operation, *context.access, *context.error);
                }
                if (context.operations->supports_borrowed_kernel(*operation))
                    return context.operations->execute(*operation, *context.access, *context.error)
                        ? ComponentNativeHelperStatus::Success
                        : ComponentNativeHelperStatus::Rejected;
                // Reference-bearing operations without the bounded helper
                // contract return to the managed frame before publication.
                return ComponentNativeHelperStatus::Handoff;
            } catch (...) {
                if (context.exception) *context.exception = std::current_exception();
                return ComponentNativeHelperStatus::Exception;
            }
        }

        static ComponentNativeHelperStatus direct(void* opaque,
            std::uint32_t instruction, std::uint32_t target) noexcept {
            auto& context = *static_cast<NativeMachineContext*>(opaque);
            if (!context.frames || !context.remaining || !context.error)
                return ComponentNativeHelperStatus::Handoff;
            try {
                std::uint32_t resolved_target = UINT32_MAX;
                const auto status = context.frames->run_native_direct_call(
                    context.caller, instruction, target, *context.remaining,
                    *context.error, resolved_target);
                return status;
            } catch (...) {
                if (context.exception) *context.exception = std::current_exception();
                return ComponentNativeHelperStatus::Exception;
            }
        }

        static ComponentNativeHelperStatus indirect(void* opaque,
            std::uint32_t instruction) noexcept {
            auto& context = *static_cast<NativeMachineContext*>(opaque);
            if (!context.frames || !context.access || !context.error)
                return ComponentNativeHelperStatus::Handoff;
            try {
                return context.frames->run_native_indirect_call(
                    context.caller, instruction, *context.access, *context.error);
            } catch (...) {
                if (context.exception) *context.exception = std::current_exception();
                return ComponentNativeHelperStatus::Exception;
            }
        }

        static ComponentNativeHelperStatus closure(void* opaque,
            std::uint32_t) noexcept {
            auto& context = *static_cast<NativeMachineContext*>(opaque);
            if (!context.frames || !context.error)
                return ComponentNativeHelperStatus::Handoff;
            try {
                return context.frames->complete_closure_impl(context.caller, *context.error)
                    ? ComponentNativeHelperStatus::Success
                    : ComponentNativeHelperStatus::Handoff;
            } catch (...) {
                if (context.exception) *context.exception = std::current_exception();
                return ComponentNativeHelperStatus::Exception;
            }
        }

        static ComponentNativeHelperStatus reference(void* opaque,
            std::uint32_t value,std::uint64_t word) noexcept {
            auto& context=*static_cast<NativeMachineContext*>(opaque);
            try {
                if (context.access && context.error &&
                    context.access->publish_reference(value,word,*context.error))
                    return ComponentNativeHelperStatus::Success;
                return ComponentNativeHelperStatus::Rejected;
            } catch (...) {
                if (context.exception) *context.exception = std::current_exception();
                return ComponentNativeHelperStatus::Exception;
            }
        }

        static ComponentNativeHelperStatus parallel(void* opaque,
            const ComponentTransfer* moves, std::uint64_t count) noexcept {
            auto& context = *static_cast<NativeMachineContext*>(opaque);
            try {
                if (!context.access || !context.layout || !context.cursor ||
                    context.cursor->block >= context.layout->block_indices.size())
                    return ComponentNativeHelperStatus::Rejected;
                const auto block_index = context.layout->block_indices[context.cursor->block];
                if (block_index >= context.layout->blocks.size())
                    return ComponentNativeHelperStatus::Rejected;
                const auto& incoming = context.layout->blocks[block_index].incoming;
                const auto found = incoming.find(context.cursor->predecessor);
                if (found == incoming.end() || found->second.data() != moves || found->second.size() != count)
                    return ComponentNativeHelperStatus::Rejected;
                return context.access->parallel({moves, static_cast<std::size_t>(count)}, *context.error)
                    ? ComponentNativeHelperStatus::Success : ComponentNativeHelperStatus::Rejected;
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
                if (context.operations && operation->requires_allocation())
                    return context.operations->execute_bounded_allocation(
                        *operation, *context.access, *context.error);
                if (context.operations && context.operations->supports_borrowed_kernel(*operation)) {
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

    };
    const std::thread::id thread_=std::this_thread::get_id();
    std::shared_ptr<const CheckedValueLayouts> shapes_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::shared_ptr<const CheckedComponentProgram> program_owner_;
    std::shared_ptr<const ComponentExecutionTiers> tiers_owner_;
    std::shared_ptr<ComponentJobOperations> operations_owner_;
    ComponentInlineHost* inline_host_=nullptr;
    ComponentCostProfile* cost_profile_=nullptr;
    static ComponentCostProfile::Phase allocation_phase(const ComponentOperationPlan& operation) noexcept {
        switch(operation.kind()){
        case ComponentOperationPlan::Kind::ArrayBuild:return ComponentCostProfile::Phase::ArrayBuild;
        case ComponentOperationPlan::Kind::Literal:return ComponentCostProfile::Phase::Literal;
        case ComponentOperationPlan::Kind::String:return ComponentCostProfile::Phase::StringHost;
        default:return ComponentCostProfile::Phase::ArrayUpdate; // Includes append.
        }
    }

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
    // the host/module bindings are installed; rebuilding the call graph at
    // every borrowed CALL_DIRECT would turn a static proof into runtime work.
    // Eligibility is a property of the authenticated program and its bound
    // host/module owners, not of one request activation. Share the immutable
    // decision cache across reusable jobs so a hot call site is not forced to
    // rebuild the same transitive native proof for every request.
    std::shared_ptr<std::vector<std::uint8_t>> native_direct_eligibility_cache_;
    // Frame records are borrowed by ComponentValueAccess while a native
    // direct call pushes a nested frame. A vector reallocation invalidates the
    // caller's layout reference and causes use-after-reallocation in the
    // nested return path. Deque growth keeps existing records stable while
    // preserving indexed handles and deepest-frame pop semantics.
    std::deque<Record> frames_;
    std::vector<std::uint64_t> traversal_;
    bool busy_=false,collecting_=false,enumerating_=false;
    struct Busy { bool& flag;explicit Busy(bool& value):flag(value){flag=true;}~Busy(){flag=false;} };
    bool enter(std::string& error,bool allow_busy=false)const{
        if(thread_!=std::this_thread::get_id() || (!allow_busy && busy_) || collecting_ || enumerating_){error="typed job frame operation requires its idle owner thread";return false;}return true;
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
        if(cursor.cleanup_cursor && cursor.cleanup_cursor->active){
            live=root_map->cleanup_roots(cursor.cleanup_cursor->site_identity);
            if(!live){
                error="job cleanup cursor has no authenticated cleanup root map (site="+
                    std::to_string(cursor.cleanup_cursor->site_identity)+", entries="+
                    std::to_string(root_map->cleanup_entry.size())+")";
                return false;
            }
        }
        const auto body_owner=cursor.body_owner ? cursor.body_owner : cursor.program->executable_body(cursor.function);
        if(!body_owner || root_map->body_owner.get()!=body_owner.get() ||
            function.frame.get()!=record.layout.get()){
            error="job root map differs from its pinned body and frame";return false;
        }
        if(cursor.cleanup_cursor && cursor.cleanup_cursor->active){
            if(live->size()!=record.layout->storage().values){error="job cleanup root map width differs from its frame";return false;}
            return true;
        }
        // Registered cleanup bodies may read values that are dead at the
        // ordinary return cursor. Until the scheduler publishes the exact
        // cleanup cursor, union every authenticated cleanup-entry map so a GC
        // cannot clear a dependency before the deferred body gets its first
        // instruction. If an older primitive has no map, retain the complete
        // initialized frame as a safe fallback for that record.
        if(!cursor.cleanup.empty()){
            if(!record.cleanup_live){
                try { record.cleanup_live.emplace(record.layout->storage().values); }
                catch(const std::bad_alloc&) { live=nullptr; return true; }
            }
            if(record.cleanup_live->size()!=record.layout->storage().values){
                error="job cleanup root scratch differs from its frame";
                return false;
            }
            record.cleanup_live->reset();
            bool missing=false;
            cursor.cleanup.for_each_region([&](const auto& region){
                if(const auto* roots=root_map->cleanup_roots(region.identity))
                    record.cleanup_live->merge(*roots);
                else
                    missing=true;
            });
            live=missing ? nullptr : &*record.cleanup_live;
            return true;
        }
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
            if(index>=body_owner->blocks.size()){error="job root map block differs from its pinned body";return false;}
            const auto& block=body_owner->blocks[index];
            if(cursor.instruction<block.first_instruction || cursor.instruction-block.first_instruction>=roots.before.size()){error="job root cursor instruction is outside its admitted map";return false;}
            live=&roots.before[cursor.instruction-block.first_instruction];
        }
        if(live->size()!=record.layout->storage().values){error="job root map width differs from its frame";return false;}return true;
    }
    bool prune_roots(std::string& error){
        // Validate every cursor before changing any visible initialization state.
        for(const auto& record:frames_){const RootLiveSet* live;if(!live_roots(record,live,error))return false;}
        // A suspended Await retains its checked continuation and may resume
        // through a phi transfer whose source is owned by the pre-suspension
        // cursor. Keep initialized values in this activation until the exact
        // notification is consumed; ordinary liveness pruning resumes after
        // the continuation publishes its result.
        if(std::any_of(frames_.begin(),frames_.end(),[](const auto& record){
            return record.execution && record.execution->waiting.has_value();
        })) return true;
        for(const auto& record:frames_){
            const RootLiveSet* live;if(!live_roots(record,live,error))std::terminate();if(!live)continue;
            if(!record.storage)std::terminate();
            record.storage->with_words(record.memory,[&](auto words){auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*record.layout->storage().component_words);
                for(std::size_t value=0;value<live->size();++value)if(!(*live)[value]){
                    // The map was authenticated against the complete pinned
                    // body/frame before any flags changed. Dead references,
                    // like scalars, are inaccessible after this boundary.
                    flags[value]=0;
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
        frames_.push_back({*memory,&arena,std::move(layout),Phase::Running,0,0,{},{},{},{}});
        return Handle(*memory,&arena,frames_.size()-1);
    }
    // Cancellation must not silently bypass a registered cleanup region. An
    // empty stack settles immediately; a non-empty stack is handed back to
    // the scheduler for region execution before producer settlement.
    bool begin_cleanup_unwind(std::string& error) {
        for (auto& frame : frames_) {
            if (!frame.execution) continue;
            if (!frame.execution->cleanup.request_cancellation(error)) return false;
            if (frame.execution->cleanup.begin_unwind(error)) {
                error = "cleanup unwind requires scheduler execution before settlement";
                return false;
            }
        }
        return true;
    }
    void retire(const Handle& handle){if(handle.slot_+1!=frames_.size() || !handle.storage_->pop_admitted(handle.memory_))std::terminate();frames_.pop_back();}
public:
    std::optional<Handle> push(std::shared_ptr<const ComponentFrameLayout> layout,std::string& error){
        error.clear();if(!enter(error))return {};Busy guard(busy_);
        if(!frames_.empty() && (frames_.back().phase!=Phase::Running || frames_.back().execution)){error="job growth requires a running deepest frame";return {};}
        return push_impl(std::move(layout),error);
    }
    bool register_cleanup(const Handle& handle, ComponentCleanupStack::Region region,
                         std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        auto& frame=frames_[handle.slot_];
        if(frame.phase!=Phase::Running || !frame.execution){error="cleanup registration requires a running execution frame";return false;}
        return frame.execution->cleanup.register_region(region,error);
    }
    // The checked cursor calls this while advance() already owns the frame's
    // busy guard.  Re-entering the public boundary would reject the exact
    // owner turn that is registering the authenticated region.
    bool register_cleanup_in_turn(const Handle& handle, ComponentCleanupStack::Region region,
                                  std::string& error){
        error.clear();if(!enter(error,true)||!valid(handle,error))return false;
        auto& frame=frames_[handle.slot_];
        if(frame.phase!=Phase::Running || !frame.execution){error="cleanup registration requires a running execution frame";return false;}
        return frame.execution->cleanup.register_region(region,error);
    }
    std::optional<ComponentCleanupStack::Region> begin_cleanup(const Handle& handle,
                                                                std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return {};Busy guard(busy_);
        auto& frame=frames_[handle.slot_];
        if(!frame.execution){error="cleanup unwind requires an execution frame";return {};}
        if(!frame.execution->cleanup.request_cancellation(error))return {};
        auto region=frame.execution->cleanup.begin_unwind(error);
        if(!region)return {};
        if(vj::runtime::startup_trace_process_enabled())
            vj::runtime::startup_trace_process_metric("cpp.cleanup.begin", region->identity);
        if(region->body_function!=frame.execution->function || !frame.execution->body_owner){
            frame.execution->cleanup.abort_remaining(error);
            error="cleanup unwind region does not belong to the active checked function";
            return {};
        }
        const auto& body=*frame.execution->body_owner;
        if(region->parent_block!=UINT32_MAX){
            const auto parent=std::find_if(body.blocks.begin(),body.blocks.end(),
                [&](const auto& block){return block.id==region->parent_block;});
            if(parent==body.blocks.end()){
                frame.execution->cleanup.abort_remaining(error);
                error="cleanup unwind region has no admitted parent block";
                return {};
            }
        }
        const auto found=std::find_if(body.blocks.begin(),body.blocks.end(),
            [&](const auto& block){return block.id==region->body_block;});
        if(found==body.blocks.end()){
            frame.execution->cleanup.abort_remaining(error);
            error="cleanup unwind region has no admitted body block";
            return {};
        }
        auto& execution=*frame.execution;
        if (execution.cleanup_cursor && execution.cleanup_cursor->active) {
            error="cleanup unwind already has an active checked cursor";
            return {};
        }
        execution.cleanup_cursor = Execution::CleanupCursor{
            region->identity,region->body_function,region->body_block,
            region->parent_block,region->registration,region->body_block,0,
            UINT32_MAX,false,true,
            execution.block,execution.instruction,execution.predecessor,execution.entered,
            execution.returned,execution.pending};
        execution.block=region->body_block;
        execution.instruction=0;
        execution.predecessor=UINT32_MAX;
        execution.entered=false;
        execution.returned=false;
        execution.pending.reset();
        return region;
    }
    std::optional<Execution::CleanupCursor> cleanup_cursor(const Handle& handle,
                                                            std::string& error) const {
        error.clear();
        if(!enter(error)||!valid(handle,error))return {};
        const auto& frame=frames_[handle.slot_];
        if(!frame.execution){error="cleanup cursor requires an execution frame";return {};}
        return frame.execution->cleanup_cursor;
    }
    std::optional<ComponentCleanupStack::Region> complete_cleanup(
        const Handle& handle,std::uint32_t expected_identity,
        std::uint64_t expected_registration,std::string& error){
        error.clear();if(!enter(error,true)||!valid(handle,error))return {};
        std::optional<Busy> guard;
        if(!busy_) guard.emplace(busy_);
        auto& frame=frames_[handle.slot_];
        if(!frame.execution){error="cleanup completion requires an execution frame";return {};}
        auto& execution=*frame.execution;
        if(!execution.cleanup_cursor || !execution.cleanup_cursor->active){error="cleanup completion requires an active checked cursor";return {};}
        const auto saved_block=execution.cleanup_cursor->saved_block;
        const auto saved_instruction=execution.cleanup_cursor->saved_instruction;
        const auto saved_predecessor=execution.cleanup_cursor->saved_predecessor;
        const auto saved_entered=execution.cleanup_cursor->saved_entered;
        const auto saved_returned=execution.cleanup_cursor->saved_returned;
        auto saved_pending=execution.cleanup_cursor->saved_pending;
        auto next=frame.execution->cleanup.complete_region(expected_identity,expected_registration,error);
        if(!error.empty())return {};
        if(vj::runtime::startup_trace_process_enabled())
            vj::runtime::startup_trace_process_metric("cpp.cleanup.complete", expected_identity);
        if(!next){
            frame.execution->cleanup_cursor.reset();
            execution.block=saved_block;
            execution.instruction=saved_instruction;
            execution.predecessor=saved_predecessor;
            execution.entered=saved_entered;
            execution.returned=saved_returned;
            execution.pending=std::move(saved_pending);
            return next;
        }
        if(next->body_function!=frame.execution->function || !frame.execution->body_owner){
            frame.execution->cleanup_cursor.reset();
            frame.execution->cleanup.abort_remaining(error);
            error="next cleanup region does not belong to the active checked function";
            return {};
        }
        const auto found=std::find_if(frame.execution->body_owner->blocks.begin(),
            frame.execution->body_owner->blocks.end(),
            [&](const auto& block){return block.id==next->body_block;});
        if(found==frame.execution->body_owner->blocks.end()){
            frame.execution->cleanup_cursor.reset();
            frame.execution->cleanup.abort_remaining(error);
            error="next cleanup region has no admitted body block";
            return {};
        }
        if(next->parent_block!=UINT32_MAX){
            const auto parent=std::find_if(frame.execution->body_owner->blocks.begin(),
                frame.execution->body_owner->blocks.end(),
                [&](const auto& block){return block.id==next->parent_block;});
            if(parent==frame.execution->body_owner->blocks.end()){
                frame.execution->cleanup_cursor.reset();
                frame.execution->cleanup.abort_remaining(error);
                error="next cleanup region has no admitted parent block";
                return {};
            }
        }
        execution.cleanup_cursor=Execution::CleanupCursor{
            next->identity,next->body_function,next->body_block,next->parent_block,
            next->registration,next->body_block,0,UINT32_MAX,false,true,
            saved_block,saved_instruction,saved_predecessor,saved_entered,
            saved_returned,std::move(saved_pending)};
        execution.block=next->body_block;
        execution.instruction=0;
        execution.predecessor=UINT32_MAX;
        execution.entered=false;
        execution.returned=false;
        execution.pending.reset();
        return next;
    }
    bool pop(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        if(frames_[handle.slot_].incoming || frames_[handle.slot_].phase==Phase::Calling){error="linked call frames require completion or cancellation";return false;}
        if(frames_[handle.slot_].execution &&
           frames_[handle.slot_].execution->cleanup.state()!=ComponentCleanupStack::State::Settled &&
           !frames_[handle.slot_].execution->cleanup.empty()){
            error="typed job retirement requires settled cleanup regions";return false;
        }
        if(handle.slot_+1!=frames_.size()){error="typed job retirement requires its deepest frame";return false;}
        if(handle.slot_==0 && frames_[handle.slot_].producer && !frames_[handle.slot_].producer->settled){if(!frames_[handle.slot_].producer->resolver->cancel(error))return false;frames_[handle.slot_].producer->settled=true;}
        if(!handle.storage_->pop(handle.memory_)){error="typed job frame retirement requires the deepest frame";return false;}
        frames_.pop_back();return true;
    }
    // Drive registered checked cleanup regions to a settled stack before a
    // producer is rejected or cancelled.  The ordinary checked cursor remains
    // the only execution engine; a cleanup Await is returned to the scheduler
    // as an explicit boundary instead of being treated as completed.
    bool drain_cleanup(const Handle& handle,std::uint64_t quantum,std::string& error,
                       bool& awaiting){
        error.clear();awaiting=false;
        if(!enter(error)||!valid(handle,error)||handle.slot_!=0 || !quantum)return false;
        if(frames_.empty())return false;
        for(std::size_t index=0;index<frames_.size();++index){
            if(!frames_[index].execution || frames_[index].execution->cleanup.empty())continue;
            if(index+1!=frames_.size()){
                error="cleanup execution requires the deepest frame";
                return false;
            }
            if(!begin_cleanup(handle,error))return false;
            while(index<frames_.size() && frames_[index].execution &&
                  frames_[index].execution->cleanup_cursor &&
                  frames_[index].execution->cleanup_cursor->active){
                const auto frame_count=frames_.size();
                auto boundary=advance(handle,quantum,error);
                if(!boundary)return false;
                if(frames_.size()!=frame_count || index+1!=frames_.size()){
                    error="cleanup execution cannot retain a child frame across unwind";
                    return false;
                }
                if(boundary->action==Action::Await){
                    awaiting=true;
                    error="cleanup execution reached an Await boundary";
                    return false;
                }
                if(boundary->action!=Action::Continue){
                    error="cleanup execution crossed an unexpected scheduler boundary";
                    return false;
                }
            }
        }
        return true;
    }
    // Cancel a scheduler-owned root without pretending that execution returned
    // or failed. The producer Task is settled exactly once before the frame
    // storage is released by the scheduler.
    bool cancel_producer(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error)||handle.slot_!=0 || frames_.empty())return false;
        Busy guard(busy_);
        auto producer_index=std::find_if(frames_.begin(),frames_.end(),[](const auto& frame){return frame.producer.has_value();});
        if(producer_index==frames_.end()){
            // All asynchronous child producers may already have been settled
            // and retired while the owning cleanup frame remains. In that
            // state there is no resolver left for this boundary; only allow
            // the cancellation to continue when no cleanup unwind is still
            // pending.
            if(!begin_cleanup_unwind(error)) return false;
            for(auto& frame:frames_){frame.phase=Phase::Failed;if(frame.execution)frame.execution->waiting.reset();}
            return true;
        }
        auto& producer=producer_index->producer;
        // Failed execution has already aborted its cleanup stack and rejected
        // the producer.  There is no unwind body left to run in this terminal
        // state; permit the scheduler's retirement turn to pop the frame.
        const bool failed_cleanup_is_terminal=std::all_of(frames_.begin(),frames_.end(),[](const auto& frame){
            if(frame.phase!=Phase::Failed)return false;
            if(!frame.execution)return true;
            return frame.execution->cleanup.empty() &&
                (frame.execution->cleanup.state()==ComponentCleanupStack::State::Open ||
                 frame.execution->cleanup.state()==ComponentCleanupStack::State::Failed ||
                 frame.execution->cleanup.state()==ComponentCleanupStack::State::Settled);
        });
        if(failed_cleanup_is_terminal){
            if(!producer->settled){
                if(!producer->resolver->cancel(error))return false;
                producer->settled=true;
            }
            for(auto& frame:frames_){frame.phase=Phase::Failed;if(frame.execution)frame.execution->waiting.reset();}
            return true;
        }
        if(producer->settled){
            // A terminal callback may have settled the producer before the
            // owner retires its frame. Cancellation now only performs the
            // checked cleanup/unwind; it must not attempt a second resolver
            // settlement.
            if(!begin_cleanup_unwind(error)) return false;
            for(auto& frame:frames_){frame.phase=Phase::Failed;if(frame.execution)frame.execution->waiting.reset();}
            return true;
        }
        if(!begin_cleanup_unwind(error)) return false;
        if(!producer->resolver->cancel(error))return false;
        producer->settled=true;
        for(auto& frame:frames_){frame.phase=Phase::Failed;if(frame.execution)frame.execution->waiting.reset();}
        return true;
    }
    // Read-only cancellation preflight. The scheduler uses this for every
    // frame in a shared scope before mutating any producer or task state.
    bool cleanup_cancellation_ready(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error)||handle.slot_!=0 || frames_.empty())return false;
        Busy guard(busy_);
        const auto& producer=frames_[handle.slot_].producer;
        if(!producer){error="job cancellation requires its root producer";return false;}
        for(const auto& frame:frames_){
            if(!frame.execution)continue;
            const auto state=frame.execution->cleanup.state();
            if(state==ComponentCleanupStack::State::Unwinding ||
               (state==ComponentCleanupStack::State::Open && !frame.execution->cleanup.empty())){
                error="job cancellation requires joined cleanup execution";return false;
            }
            if(state==ComponentCleanupStack::State::Failed){error="job cancellation encountered failed cleanup";return false;}
        }
        return true;
    }
    bool cleanup_retirement_ready(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        for(const auto& frame:frames_){
            if(!frame.execution)continue;
            const auto state=frame.execution->cleanup.state();
            if(state==ComponentCleanupStack::State::Unwinding ||
               (state==ComponentCleanupStack::State::Open && !frame.execution->cleanup.empty()) ||
               (state==ComponentCleanupStack::State::Failed && !frame.execution->cleanup.empty())){
                error="job retirement requires settled cleanup execution";return false;
            }
        }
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
                !(shapes_->graph().structurally_equivalent(to.shape,from.shape) ||
                  shapes_->graph().relocatable_equivalent(to.shape,from.shape))){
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
                    !(shapes_->graph().structurally_equivalent(to.shape,from.shape) ||
                      shapes_->graph().relocatable_equivalent(to.shape,from.shape))){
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
                execution.emplace(Execution{cursor->program,*indirect_target,target_body->descriptor.entry_block});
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
                execution.emplace(Execution{cursor->program,resolved_target,target_body->descriptor.entry_block});
            }
        }
        auto child=push_impl(target->frame_,error,overflow);
        if(!child && !overflow){
            const auto primary_error=error;
            error.clear();
            child=push_impl(target->frame_,error,true,false);
            if(!child && error.empty()) error=primary_error;
        }
        if(!child)return {};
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
    bool cancel_call(const Handle& child,std::string& error,bool allow_busy=false){
        error.clear();if(!enter(error,allow_busy)||!valid(child,error))return false;
        std::optional<Busy> guard;
        if(!busy_)guard.emplace(busy_);
        if(!frames_[child.slot_].incoming){error="cancellation requires an incoming call";return false;}
        for(std::size_t i=child.slot_;i<frames_.size();++i){
            const auto& edge=frames_[i].incoming;if(!edge)continue;
            if(!valid(edge->parent,error)||edge->parent.slot_+1!=i || frames_[edge->parent.slot_].phase!=Phase::Calling || frames_[edge->parent.slot_].pending!=edge->epoch){error="cancelled call issuer is invalid";return false;}
        }
        while(frames_.size()>child.slot_){const auto slot=frames_.size()-1;
            if(auto& producer=frames_.back().producer){
                if(!producer->settled && !producer->resolver->cancel(error))return false;
                producer->settled=true;
            }
            if(const auto& edge=frames_.back().incoming){auto& parent=frames_[edge->parent.slot_];parent.phase=Phase::Failed;parent.pending=0;}
            retire(Handle(frames_.back().memory,frames_.back().storage,slot));
        }return true;
    }
    // Cancel and retire a deepest asynchronous child before its caller's
    // cleanup can become the active frame.  Producer children own a Task
    // publication just like the root producer, but their resolver is scoped
    // to the child frame and must be settled before that frame is retired.
    bool cancel_producer_child(const Handle& child,std::string& error,bool allow_busy=false){
        error.clear();if(!enter(error,allow_busy)||!valid(child,error))return false;
        std::optional<Busy> guard;
        if(!busy_)guard.emplace(busy_);
        if(child.slot_+1!=frames_.size() || !frames_[child.slot_].producer){
            error="producer child cancellation requires the deepest producer frame";return false;
        }
        auto& producer=frames_[child.slot_].producer;
        if(producer->settled){error="producer child cancellation requires an unsettled producer";return false;}
        if(!producer->resolver->cancel(error))return false;
        producer->settled=true;
        if(const auto& edge=frames_[child.slot_].incoming){
            if(!valid(edge->parent,error) || edge->parent.slot_+1!=child.slot_ ||
               frames_[edge->parent.slot_].phase!=Phase::Calling ||
               frames_[edge->parent.slot_].pending!=edge->epoch){
                return false;
            }
            auto& parent=frames_[edge->parent.slot_];
            parent.phase=Phase::Failed;
            parent.pending=0;
        }
        retire(child);
        return true;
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
        record.execution.emplace(Execution{program_owner_.get(),function,0});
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
        bool cleanup_failed_terminal=false;
        for(const auto& frame:frames_){
            if(!frame.execution) continue;
            if(frame.execution->cleanup.state()==ComponentCleanupStack::State::Failed){
                if(!frame.execution->cleanup.empty()){
                    error="failed cleanup still owns pending regions";
                    return false;
                }
                cleanup_failed_terminal=true;
            }
        }
        if(!cleanup_failed_terminal && !begin_cleanup_unwind(error)) return false;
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
        const auto& frame_layout = function.frame;
        try{handle.storage_->with_words(handle.memory_,[&](auto words){const auto& dimensions=frame_layout->storage();auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
            ComponentValueAccess access(frame_layout,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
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
        const auto fail_await=[&](){
            if(cursor.cleanup_cursor && cursor.cleanup_cursor->active){
                std::string cleanup_error;
                (void)cursor.cleanup.abort_remaining(cleanup_error);
                cursor.cleanup_cursor.reset();
            }
            cursor.waiting.reset();
            // A failed Await is terminal for this continuation.  Leaving the
            // old Await pending would make the scheduler reject the next
            // advance before it can settle the producer or finish cleanup.
            cursor.pending.reset();
            record.phase=Phase::Failed;
        };
        if (!validate_execution_identity(cursor,error)) {
            fail_await();
            return false;
        }
        if (!cursor.waiting || cursor.waiting->await_value==UINT32_MAX ||
            cursor.waiting->resume_block==UINT32_MAX || cursor.waiting->resume_instruction==UINT32_MAX ||
            (cursor.waiting->result_type!=VJ_CPP_SCALAR_VOID && cursor.waiting->result_value==UINT32_MAX)) {
            error="Await completion has no authenticated continuation descriptor";
            fail_await();
            return false;
        }
        const auto& waiting=*cursor.waiting;
        if (cursor.pending->instruction!=cursor.instruction) {
            error="Await completion differs from its admitted terminator";
            fail_await();
            return false;
        }
        try{
            const auto state=task_owner_->state(waiting.task,error);if(!state){fail_await();return false;}
            if(*state==ComponentTaskStore::State::Pending){error="Await completion Task is still pending";return false;}
            if(*state!=ComponentTaskStore::State::Fulfilled){
                if(*state==ComponentTaskStore::State::Rejected){auto diagnostic=task_owner_->diagnostic(waiting.task,error);if(!diagnostic){fail_await();return false;}error=diagnostic->empty()?"awaited Task was rejected":*diagnostic;}
                else error="awaited Task was cancelled";
                fail_await();return false;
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
            if(!completed){fail_await();return false;}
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
    std::optional<KernelCompletion> complete_allocating_kernel(const Handle& handle,std::string& error,bool collection_boundary=true){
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
        const auto& operation=function.operations[cursor.instruction];const auto& layout=*function.frame;
        // Attribute pending allocation at its owning completion boundary. This
        // includes capacity checks and retry requests, not only successful work.
        ComponentCostProfile::Scope allocation_scope(cost_profile_,allocation_phase(operation),cursor.function);
        std::optional<KernelCompletion> result;
        try{handle.storage_->with_words(handle.memory_,[&](auto words){
            const auto& dimensions=layout.storage();auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
            ComponentValueAccess access(function.frame,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},words.subspan(dimensions.binding_offset,dimensions.binding_words));
            const auto demand=operations_owner_->allocation_entries(operation,access,error);
            if(!demand){record.phase=Phase::Failed;return;}
            const auto available=operations_owner_->heap_->available_entries(error);
            if(!available){record.phase=Phase::Failed;return;}
            if(*demand>*available){
                if(cursor.allocation_retry){error="allocating kernel capacity exhausted after its collection retry";record.phase=Phase::Failed;return;}
                // An inline scheduler turn can only yield a collection request.
                // Consume the retry budget when the quiescent pump takes that
                // request, rather than on both sides of the same handoff.
                if(collection_boundary)cursor.allocation_retry=true;
                result=KernelCompletion::NeedsCollection;return;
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
    // proved; async edges, effectful boundaries and mutable shared locals
    // remain scheduler-owned.
    bool native_direct_call_eligible(std::uint32_t function,std::string& error,
        bool* transient_context=nullptr) const {
        std::uint32_t rejection_reason=0;
        const auto reject_eligibility=[&](std::uint32_t reason,std::uint32_t culprit,bool transient=false){
            if(rejection_reason==0){
                rejection_reason=reason;
                if(cost_profile_ && transient)
                    cost_profile_->record_native_direct_eligibility_transient_reject();
                if(cost_profile_ && !transient){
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
                    instruction.opcode == VJ_CPP_OPCODE_CALL_INDIRECT ||
                    instruction.opcode == VJ_CPP_OPCODE_MAKE_CLOSURE ||
                    instruction.opcode == VJ_CPP_OPCODE_RECORD_PRIMITIVE ||
                    instruction.opcode == VJ_CPP_OPCODE_ARRAY_PRIMITIVE ||
                    instruction.opcode == VJ_CPP_OPCODE_STRING_CONSTANT ||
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
                // The native helper ABI can execute nonallocating scalar plans
                // and capacity-checked allocations while retaining the
                // caller-owned checked activation. Reference-bearing results
                // are admitted only through that bounded publication helper.
                const auto& operation = layout.operations[instruction_index];
                if (operation.kind() != ComponentOperationPlan::Kind::Boundary &&
                    (!operations_owner_ || !operations_owner_->supports_borrowed_kernel(operation))) {
                    if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                    state[index]=0; return reject_eligibility(14,index);
                }
                switch (instruction.opcode) {
                case VJ_CPP_OPCODE_BOOL_CONSTANT: case VJ_CPP_OPCODE_INT_CONSTANT:
                case VJ_CPP_OPCODE_FLOAT_CONSTANT: case VJ_CPP_OPCODE_FUNCTION_ID:
                case VJ_CPP_OPCODE_PHI:
                case VJ_CPP_OPCODE_LOAD_LOCAL: case VJ_CPP_OPCODE_STORE_LOCAL:
                case VJ_CPP_OPCODE_LOAD_GLOBAL:
                    if((instruction.opcode==VJ_CPP_OPCODE_LOAD_GLOBAL ||
                        instruction.opcode==VJ_CPP_OPCODE_STORE_GLOBAL) && !module_owner_){
                        if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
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
                    // Only the exact leaf kernel contract can execute in this
                    // borrowed activation. The frame's authenticated inline
                    // host owner is the second half of that proof: it either
                    // completes the synchronous operation while this checked
                    // root remains registered, or returns Unsupported and the
                    // native emitter hands the same cursor back to the
                    // scheduler. Without that owner, preserve the old
                    // eligibility rejection.
                    if (!inline_host_) {
                        if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                        if (transient_context) *transient_context=true;
                        state[index]=0; return reject_eligibility(13,index);
                    }
                    break;
                case VJ_CPP_OPCODE_RECORD_PRIMITIVE: case VJ_CPP_OPCODE_ARRAY_PRIMITIVE: {
                    // The immutable operation plan is the typed proof for
                    // aggregate reads, lengths, and nonallocating string
                    // operations. The helper checks capacity before
                    // publication and returns Handoff without advancing the
                    // checked cursor, preserving ordinary deoptimization.
                    if (!operations_owner_ ||
                        !operations_owner_->supports_borrowed_kernel(layout.operations[instruction_index])) {
                        if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                        state[index]=0; return reject_eligibility(10,index);
                    }
                    break;
                case VJ_CPP_OPCODE_STRING_CONSTANT:
                    // Reference-producing literal plans have already failed
                    // the borrowed capability check above.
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
                        if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                        state[index]=0; return reject_eligibility(11,index);
                    }
                    break;
                case VJ_CPP_OPCODE_CALL_INDIRECT:
                    // The native indirect helper authenticates the call site,
                    // resolves the callable identity, and preserves managed
                    // or async scheduler boundaries on Unsupported/Handoff.
                    // Admission therefore requires the same immutable call
                    // site proof before the native entry can be selected.
                    if(!program_owner_->ensure_call_site(index,
                        static_cast<std::uint32_t>(instruction_index),error)){
                        if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                        state[index]=0; return reject_eligibility(11,index);
                    }
                    break;
                case VJ_CPP_OPCODE_CALL_DIRECT:
                    // The call site is an authenticated scheduler boundary.
                    // Native direct dispatch validates the target and then
                    // either continues through a checked child, fuses an
                    // async activation, or returns Handoff at the exact
                    // cursor. The caller therefore does not need to inherit
                    // the callee's whole-body eligibility proof.
                    // Materialize the immutable call-site row before reading
                    // its resolved target.  Direct-site publication is lazy
                    // on source/program lanes; inspecting the row first
                    // would reject an authenticated site as reason=11 and
                    // permanently keep that edge in checked execution.
                    if (!program_owner_->ensure_call_site(index,
                        static_cast<std::uint32_t>(instruction_index), error)) {
                        if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                        state[index]=0; return reject_eligibility(11,index);
                    }
                    if (instruction_index >= layout.direct_indices.size() ||
                        layout.direct_indices[instruction_index] == SIZE_MAX ||
                        layout.direct_indices[instruction_index] >= program_owner_->direct_sites().size()) {
                        if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                        state[index]=0; return reject_eligibility(11,index);
                    }
                    if (program_owner_->direct_sites()[layout.direct_indices[instruction_index]].resolved_target == UINT32_MAX) {
                        if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                        state[index]=0; return reject_eligibility(11,index);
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


    // Execute a structurally pure synchronous body through its published
    // machine entry. The body may contain ordinary branches and authenticated
    // PHI transfers, but it cannot cross a host, allocation, reference,
    // closure, or nested-call boundary. Admit its checked frame before machine entry so every partial
    // exit retains the same slots, roots and resumable cursor.
    std::optional<ComponentNativeHelperStatus> run_native_machine_call(const Handle& caller,
        std::uint32_t instruction,
        std::uint32_t target,std::uint64_t& remaining,std::string& error) {
        const auto unsupported = [&](std::uint32_t reason = 0) -> std::optional<ComponentNativeHelperStatus> {
            if (cost_profile_) cost_profile_->record_native_machine_reject(reason);
            error.clear(); return std::nullopt;
        };
        if (!tiers_owner_ || target >= program_owner_->functions().size() ||
            caller.slot_ >= frames_.size() || !frames_[caller.slot_].execution)
            return unsupported(1);
        if (!program_owner_->ensure_function_plan(target, error)) return ComponentNativeHelperStatus::Rejected;
        const auto& caller_execution = *frames_[caller.slot_].execution;
        const auto& caller_layout = *program_owner_->functions()[caller_execution.function].executable;
        if (instruction >= caller_layout.direct_indices.size()) return unsupported(2);
        const auto site_index = caller_layout.direct_indices[instruction];
        if (site_index == SIZE_MAX || site_index >= program_owner_->direct_sites().size()) return unsupported(2);
        const auto& site = program_owner_->direct_sites()[site_index];
        const auto native_plan=program_owner_->native_call_plan(caller_execution.function,instruction,error);
        if (site.resolved_target == UINT32_MAX ||
            (site.resolved_target != target && site.target != target) ||
            !native_plan || !native_plan->activation_candidate ||
            (native_plan->parameter_moves.empty() &&
             program_owner_->functions()[target].executable->target &&
             !program_owner_->functions()[target].executable->target->parameters().empty()))
            return unsupported(3);
        const auto& target_layout = *program_owner_->functions()[target].executable;
        const auto body_ptr = program_owner_->executable_body(target);
        if (!body_ptr) return unsupported(4);
        const auto& body = *body_ptr;
        if (body.descriptor.asynchronous || body.blocks.empty())
            return unsupported(4);
        // Keep the machine-entry cutover limited to operations that cannot
        // allocate, publish references, or suspend.  Those operations can use
        // the same authenticated typed activation without entering the
        // scheduler; all other effects remain explicit call boundaries.
        for (const auto& operation : body.instructions) {
            switch (operation.opcode) {
            case VJ_CPP_OPCODE_BOOL_CONSTANT: case VJ_CPP_OPCODE_INT_CONSTANT:
            case VJ_CPP_OPCODE_FLOAT_CONSTANT: case VJ_CPP_OPCODE_LOAD_LOCAL:
            case VJ_CPP_OPCODE_STORE_LOCAL: case VJ_CPP_OPCODE_PHI:
            case VJ_CPP_OPCODE_FUNCTION_ID:
            case VJ_CPP_OPCODE_LOAD_GLOBAL: case VJ_CPP_OPCODE_STORE_GLOBAL:
            case VJ_CPP_OPCODE_ADD_INT:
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
            case VJ_CPP_OPCODE_CALL_DIRECT:
                // The admission proof recursively authenticates synchronous
                // scalar callees. The native callback below executes that
                // callee with the same checked frame and remaining budget.
                break;
            case VJ_CPP_OPCODE_CALL_INDIRECT:
            case VJ_CPP_OPCODE_MAKE_CLOSURE:
                // These callbacks retain the checked root and preserve the
                // scheduler boundary on Handoff/Activation. Their immutable
                // call-site and capture proofs were established by admission.
                break;
            default:
                if (cost_profile_) {
                    cost_profile_->record_native_machine_reject(5);
                    cost_profile_->record_native_machine_reject_opcode(operation.opcode);
                }
                error.clear(); return std::nullopt;
            }
        }
        // Use the same callee feedback owner as a rooted activation. A cold
        // ordinary callee first enters its checked frame; packaged AOT is
        // already available after initialization.
        if (!tiers_owner_->native_for_progress(target,true)) return unsupported(6);
        if (tiers_owner_->jit_candidate(target)) (void)tiers_owner_->schedule_jit(target);
        (void)tiers_owner_->promote_trace_for_invocation(target);
        const bool use_optimized=tiers_owner_->promote_optimized_for_invocation(target);
        const bool use_jit=!use_optimized && tiers_owner_->promote_jit_for_invocation(target);
        auto native_code=use_optimized ? tiers_owner_->native_optimized() :
            (use_jit ? tiers_owner_->jit_for(target) : tiers_owner_->native_baseline());
        if (!native_code) return unsupported(7);
        // A published catalog is shared by the program, but individual entry
        // versions may still be lazy.  Compile the exact target before
        // allocating a child frame; an unavailable entry must take the
        // ordinary checked fallback and cannot fail a live request.
        if (!native_code->ensure_compiled(target,error)) return unsupported(7);
        const auto selected_tier=use_optimized ? ComponentCostProfile::RootedNativeTier::Optimized :
            (use_jit ? ComponentCostProfile::RootedNativeTier::Jit : ComponentCostProfile::RootedNativeTier::Baseline);
        const auto caller_body_owner = program_owner_->executable_body(caller_execution.function);
        if(!caller_body_owner) return unsupported(8);
        const auto& caller_body = *caller_body_owner;
        if (instruction >= caller_body.instructions.size()) return unsupported(8);
        const auto& call = caller_body.instructions[instruction];
        auto& parent_execution=*frames_[caller.slot_].execution;
        // Native dispatch may arrive with a borrowed cursor that has already
        // advanced past this call.  The managed child admission contract is
        // keyed by the exact pending direct instruction, so publish the
        // current call before entering the authenticated child frame.
        parent_execution.instruction=instruction;
        parent_execution.pending=Boundary{Action::ManagedCall,instruction,
            call.result_type==VJ_CPP_SCALAR_VOID ? std::optional<std::uint32_t>{} :
                std::optional<std::uint32_t>(call.result),0,parent_execution.function,{}};
        const auto idle=[&](auto&& operation) {
            const bool was_busy=busy_;busy_=false;
            try { auto result=operation();busy_=was_busy;return result; }
            catch (...) {busy_=was_busy;throw;}
        };
        // The checked native plan already authenticated this exact direct
        // site, target, signature and frame owner. Reuse that proof at the
        // machine boundary; enter_admitted_call keeps the dynamic deepest
        // caller/phase checks while avoiding a second static admission pass.
        const auto child=idle([&]{return enter_admitted_call(caller,site.site,target_layout.target,error);});
        if(!child){
            if (cost_profile_) cost_profile_->record_native_machine_failure(error);
            parent_execution.pending.reset();
            return unsupported(9);
        }
        auto& child_record=frames_[child->slot_];
        auto& execution=*child_record.execution;
        execution.plan=program_owner_->functions()[target].executable;
        execution.body_owner=body_ptr;
        execution.tier_decided=true;
        (void)tiers_owner_->promote_native_for_invocation(target);
        if(!validate_execution_identity(execution,error)) {
            child_record.phase=Phase::Failed;return ComponentNativeHelperStatus::Rejected;
        }
        std::exception_ptr machine_exception;
        ComponentNativeCursor cursor{execution.block,execution.instruction,execution.predecessor,execution.entered?1u:0u};
        const auto entry_budget=remaining;
        ComponentNativeControl control{remaining};
        bool accepted=false;
        child->storage_->with_words(child->memory_,[&](auto words){
            const auto& dimensions=target_layout.frame->storage();
            auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
            ComponentValueAccess access(child_record.layout,references_,words.first(dimensions.component_words),
                words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},
                words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),
                {},words.subspan(dimensions.binding_offset,dimensions.binding_words));
            NativeMachineContext machine_context{
                &access,operations_owner_.get(),&body,&target_layout,&error,&machine_exception,
                target,cost_profile_,nullptr,this,*child,&control.remaining};
            machine_context.cursor = &cursor;
            const ComponentNativeFrame::PublishReference publish_reference = &NativeMachineContext::reference;
            const ComponentNativeFrame::SynchronousOperationBatch reject_operation_batch = [](void*,const ComponentOperationPlan*,std::uint64_t) noexcept { return ComponentNativeHelperStatus::Handoff; };
            const ComponentNativeFrame::DirectCall direct_call = &NativeMachineContext::direct;
            const ComponentNativeFrame::IndirectCall indirect_call = &NativeMachineContext::indirect;
            const ComponentNativeFrame::ClosureOperation closure_operation = &NativeMachineContext::closure;
            const ComponentNativeFrame::GlobalOperation reject_global = [](void*,std::uint32_t) noexcept { return ComponentNativeHelperStatus::Handoff; };
            ComponentNativeFrame frame{
                words.data(),flags,words.data()+dimensions.component_words,
                flags+dimensions.values,dimensions.component_words,dimensions.values,
                &machine_context,publish_reference,&NativeMachineContext::parallel,&NativeMachineContext::synchronous,
                reject_operation_batch,&NativeMachineContext::host,direct_call,indirect_call,
                closure_operation,reject_global};
            if (cost_profile_) {
                cost_profile_->record_borrowed_native_entry(selected_tier,target);
                frame.trace_attempt=+[](void* raw) noexcept {
                    auto& context=*static_cast<NativeMachineContext*>(raw);
                    context.profile->record_native_trace_attempt(context.function);
                };
                frame.trace_exit=+[](void* raw,ComponentNativeExit) noexcept {
                    auto& context=*static_cast<NativeMachineContext*>(raw);
                    context.profile->record_native_trace_exit(context.function);
                };
                frame.trace_completed=+[](void* raw,std::uint64_t count) noexcept {
                    auto& context=*static_cast<NativeMachineContext*>(raw);
                    context.profile->record_native_trace_completion(count,context.function);
                };
            }
            accepted=native_code->run(target,frame,cursor,control,error);
        });
        if(control.remaining>entry_budget){
            error="native callee increased its checked-work budget";
            child_record.phase=Phase::Failed;return ComponentNativeHelperStatus::Rejected;
        }
        remaining=control.remaining;
        const auto consumed=entry_budget-remaining;
        if(cost_profile_)cost_profile_->record_borrowed_native_instructions(selected_tier,consumed,target);
        tiers_owner_->observe_execution(target,consumed);
        execution.block=cursor.block;execution.instruction=cursor.instruction;
        execution.predecessor=cursor.predecessor;execution.entered=cursor.entered!=0;
        if(machine_exception){child_record.phase=Phase::Failed;std::rethrow_exception(machine_exception);}
        if(!accepted){child_record.phase=Phase::Failed;return ComponentNativeHelperStatus::Rejected;}
        if(control.exit==ComponentNativeExit::Continue)
            return ComponentNativeHelperStatus::CallActivation;
        if(control.exit==ComponentNativeExit::Yield || control.exit==ComponentNativeExit::Handoff)
            return ComponentNativeHelperStatus::CallActivation;
        if(control.exit!=ComponentNativeExit::Return || cursor.block>=target_layout.block_indices.size()){
            if(error.empty())error="native callee did not produce a recoverable boundary";
            child_record.phase=Phase::Failed;return ComponentNativeHelperStatus::Rejected;
        }
        const auto block_index=target_layout.block_indices[cursor.block];
        if(block_index>=body.blocks.size() || body.blocks[block_index].terminator.kind!=VJ_CPP_TERMINATOR_RETURN){
            error="native callee returned outside its checked Return";
            child_record.phase=Phase::Failed;return ComponentNativeHelperStatus::Rejected;
        }
        const auto returned=body.blocks[block_index].terminator.value;
        const auto result=body.descriptor.result_type==VJ_CPP_SCALAR_VOID ?
            std::optional<std::uint32_t>{} : std::optional<std::uint32_t>(returned);
        execution.returned=true;
        execution.pending=Boundary{Action::Return,execution.instruction,result,consumed,target,{}};
        if(!idle([&]{return finish_call(*child,result,error);})){
            child_record.phase=Phase::Failed;return ComponentNativeHelperStatus::Rejected;
        }
        if(cost_profile_)cost_profile_->record_native_machine_call_completion();
        return ComponentNativeHelperStatus::Success;
    }

    ComponentNativeHelperStatus run_native_indirect_call(const Handle& caller,std::uint32_t instruction,
        ComponentValueAccess& caller_access,std::string& error) {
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
        // The native path may reach this call before any checked execution.
        // Publish its lazy site at the same boundary as typed/direct calls;
        // selection requires that site's authenticated signature and frame.
        if(!cursor.program->ensure_call_site(cursor.function,instruction,error))
            return ComponentNativeHelperStatus::Rejected;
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
        std::uint32_t& resolved_target) {
        error.clear();resolved_target=UINT32_MAX;
        const auto reject = [&](std::uint32_t reason) {
            if(cost_profile_) cost_profile_->record_native_direct_reject(reason);
            return ComponentNativeHelperStatus::Handoff;
        };
        if (caller.slot_ >= frames_.size() || !caller.storage_ || !caller.storage_->contains(caller.memory_) ||
            caller.slot_ + 1 != frames_.size() || !frames_[caller.slot_].execution) return reject(1);
        auto& record = frames_[caller.slot_];
        auto& cursor = *record.execution;
        const auto caller_body_owner=program_owner_->executable_body(cursor.function);
        if(!caller_body_owner)return reject(9);
        const auto& caller_body=*caller_body_owner;
        if (instruction>=caller_body.instructions.size()) return reject(9);
        const auto& call=caller_body.instructions[instruction];
        // Emitted code carries the checked body's logical symbol, which can
        // be external to this component's slot numbering. Authenticate it
        // before publishing the site, then demand only the resolved plan.
        if (call.opcode!=VJ_CPP_OPCODE_CALL_DIRECT || call.target_function!=target)
            return reject(7);
        if (!program_owner_->ensure_call_site(cursor.function,instruction,error))
            return reject(6);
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
        // Publication authenticated the package relocation. Never treat the
        // source body's logical symbol as a component frame index.
        if (direct_site.resolved_target == UINT32_MAX)
            return reject(7);
        target=direct_site.resolved_target;
        resolved_target=target;
        if (target>=program_owner_->functions().size() ||
            !program_owner_->ensure_function_plan(target,error)) return reject(2);
        if (direct_site.dispatch_class == CheckedComponentProgram::DirectDispatchClass::Asynchronous) {
            if(cost_profile_)cost_profile_->record_direct_dispatch_class(2);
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
        const auto native_plan=program_owner_->native_call_plan(cursor.function,instruction,error);
        if (!native_plan) return reject(3);
        if(cost_profile_)cost_profile_->record_direct_dispatch_class(native_plan->activation_candidate?1:0);
        if (native_plan->activation_candidate) {
            if (!native_direct_eligibility_cache_ || target>=native_direct_eligibility_cache_->size()) return reject(3);
            auto& eligibility=(*native_direct_eligibility_cache_)[target];
            if (!eligibility) {
                std::string eligibility_error;
                bool transient_context=false;
                const bool eligible=native_direct_call_eligible(target,eligibility_error,&transient_context);
                if (!transient_context) eligibility=eligible?1:2;
            }
            if (eligibility==1) {
                managed_reason=3;
                if (const auto machine_call=run_native_machine_call(caller,instruction,target,remaining,error))
                    return *machine_call;
            }
        }
        // A synchronous callee that is not eligible for borrowed native
        // execution can still be entered directly into the same job. This is
        // the mature-runtime deoptimization boundary: publish the exact
        // checked call site, push one authenticated managed frame, and let the
        // current turn continue at the new deepest frame. Returning Handoff
        // here would make the scheduler rediscover the same call and pay a
        // second dispatch boundary on every invocation.
        if (direct_site.dispatch_class == CheckedComponentProgram::DirectDispatchClass::Synchronous &&
            direct_site.site &&
            target < program_owner_->functions().size() &&
            program_owner_->functions()[target].executable &&
            program_owner_->functions()[target].executable->target) {
            // This is the managed deoptimization boundary: the native
            // activation has authenticated the call site but cannot execute
            // the callee in its borrowed ABI. Publish the boundary before
            // entering the managed child so diagnostics distinguish a real
            // deoptimization from an asynchronous JIT compilation failure.
            if (vj::runtime::startup_trace_process_enabled())
                vj::runtime::startup_trace_process_metric("cpp.component-tier.deoptimized", target);
            cursor.pending = Boundary{Action::ManagedCall, instruction,
                call.result_type == VJ_CPP_SCALAR_VOID
                    ? std::optional<std::uint32_t>{}
                    : std::optional<std::uint32_t>(call.result), 0, cursor.function};
            const bool was_busy = busy_;
            busy_ = false;
            std::optional<Handle> child;
            try {
                child = enter_call_impl(caller, direct_site.site, error,
                    program_owner_->functions()[target].executable->target);
            } catch (...) {
                busy_ = was_busy;
                throw;
            }
            busy_ = was_busy;
            if (child) {
                cursor.instruction = instruction;
                return ComponentNativeHelperStatus::CallActivation;
            }
            if (cost_profile_ && !error.empty())
                cost_profile_->record_native_linear_failure(error);
            cursor.pending.reset();
            error.clear();
        }
        if (cost_profile_)
            cost_profile_->record_native_managed_frame_reason(managed_reason);
        if (cost_profile_)
            cost_profile_->record_native_direct_handoff_target(target);
        error.clear();
        return reject(10);
    }

    std::optional<Boundary> advance(const Handle& handle,std::uint64_t quantum,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return {};Busy guard(busy_);auto& record=frames_[handle.slot_];
        const bool resumed_return = record.execution && record.execution->returned &&
            record.execution->pending && record.execution->pending->action==Action::Return;
        if(handle.slot_+1!=frames_.size() ||
           (record.phase!=Phase::Running && !(record.phase==Phase::Failed && record.execution &&
               record.execution->cleanup_cursor && record.execution->cleanup_cursor->active)) ||
           !record.execution || ((!resumed_return) && (record.execution->returned || record.execution->pending)) || !quantum){error="execution advance requires its running deepest cursor and a quantum";return {};}
        if (resumed_return) {
            auto boundary=*record.execution->pending;
            boundary.steps=0;
            return boundary;
        }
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
        // A resumed cursor may be executing a callee after a native/managed
        // boundary while the frame record still carries the caller's cached
        // layout.  The checked operation table is owned by this cursor plan;
        // bind value access to that exact immutable frame owner.
        const auto& layout=*function.frame;std::optional<Boundary> output;const auto budget=quantum;
        bool entry_feedback_sampled=false;
        if(!native_direct_eligibility_cache_ ||
            native_direct_eligibility_cache_->size()!=program_owner_->functions().size()) {
            error="execution eligibility table was not materialized at admission";
            return {};
        }
        if (!cursor.tier_decided) {
            cursor.tier_decided = true;
            cursor.use_native = tiers_owner_ &&
                tiers_owner_->promote_native_for_invocation(cursor.function);
            entry_feedback_sampled = tiers_owner_ != nullptr;
        } else if (tiers_owner_ && !cursor.use_native) {
            // Resume the same words/flags/cursor at an existing scheduler
            // boundary. Borrowed callee eligibility does not gate this frame.
            cursor.use_native = tiers_owner_->native_for_progress(cursor.function);
        }
        if (tiers_owner_) {
            if (tiers_owner_->jit_candidate(cursor.function))
                (void)tiers_owner_->schedule_jit(cursor.function);
            const auto epoch = tiers_owner_->publication_epoch();
            const auto feedback_epoch = tiers_owner_->feedback_epoch();
            if (cursor.tier_epoch != epoch || cursor.feedback_epoch != feedback_epoch) {
                cursor.use_optimized = cursor.use_native &&
                    tiers_owner_->has(ComponentExecutionTiers::Kind::NativeOptimized) &&
                    tiers_owner_->promote_optimized_for_invocation(cursor.function);
                cursor.use_jit = cursor.use_native && !cursor.use_optimized &&
                    tiers_owner_->promote_jit_for_invocation(cursor.function);
                cursor.tier_epoch = epoch;
                cursor.feedback_epoch = feedback_epoch;
            }
            (void)tiers_owner_->promote_trace_for_invocation(cursor.function);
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
            ComponentValueAccess access(function.frame,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},words.subspan(dimensions.binding_offset,dimensions.binding_words));
            const auto read=[&](std::uint32_t value,std::uint64_t& bits){return access.scalar(value,bits,error);};
            const auto write=[&](std::uint32_t value,std::uint64_t bits,bool reference_value=false){return reference_value?access.publish_reference(value,bits,error):access.publish_scalar(value,bits,error);};
            const auto parallel=[&](std::span<const ComponentTransfer> moves){return access.parallel(moves,error);};
            const auto stop=[&](Action action,std::optional<std::uint32_t> result={},std::optional<ManagedCallRequest> managed_call={}){
                output=Boundary{action,cursor.instruction,result,budget-quantum,cursor.function,std::move(managed_call)};
                cursor.pending=output;
            };
            const auto fail=[&]{
                if(cursor.cleanup_cursor && cursor.cleanup_cursor->active){
                    std::string cleanup_error;
                    (void)cursor.cleanup.abort_remaining(cleanup_error);
                    cursor.cleanup_cursor.reset();
                }
                record.phase=Phase::Failed;
                output.reset();
            };
            // Compute dominators from the authenticated checked CFG once per
            // activation. A CFG backedge is an edge to a block that
            // dominates its source; block-array order is not a valid proxy.
            if (!cursor.cfg_dominators_ready) {
                const auto block_count = function.blocks.size();
                if (block_count <= cursor.cfg_dominators.size()) {
                    const auto all = block_count == 64 ? UINT64_MAX :
                        (block_count ? ((UINT64_C(1) << block_count) - 1) : 0);
                    const auto entry_id = body.descriptor.entry_block;
                    const auto entry_index = entry_id < function.block_indices.size()
                        ? function.block_indices[entry_id] : block_count;
                    std::fill(cursor.cfg_dominators.begin(), cursor.cfg_dominators.end(), 0);
                    std::fill(cursor.cfg_predecessors.begin(), cursor.cfg_predecessors.end(), 0);
                    for (std::size_t predecessor_index = 0; predecessor_index < block_count; ++predecessor_index) {
                        const auto& terminator = body.blocks[predecessor_index].terminator;
                        const auto add_successor = [&](std::uint32_t successor) {
                            if (successor >= function.block_indices.size()) return;
                            const auto successor_index = function.block_indices[successor];
                            if (successor_index < block_count)
                                cursor.cfg_predecessors[successor_index] |= UINT64_C(1) << predecessor_index;
                        };
                        if (terminator.kind == VJ_CPP_TERMINATOR_BRANCH)
                            add_successor(terminator.first_block);
                        else if (terminator.kind == VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH) {
                            add_successor(terminator.first_block);
                            add_successor(terminator.second_block);
                        }
                    }
                    if (entry_index < block_count) {
                        cursor.cfg_dominators[entry_index] = UINT64_C(1) << entry_index;
                        for (std::size_t index = 0; index < block_count; ++index)
                            if (index != entry_index)
                            cursor.cfg_dominators[index] = all;
                    }
                    bool changed = true;
                    while (changed) {
                        changed = false;
                        for (std::size_t index = 0; index < block_count; ++index) {
                            if (index == entry_index) continue;
                            auto next = all;
                            const auto predecessors = cursor.cfg_predecessors[index];
                            if (!predecessors) next = 0;
                            else for (std::size_t predecessor_index = 0; predecessor_index < block_count; ++predecessor_index)
                                if (predecessors & (UINT64_C(1) << predecessor_index))
                                    next &= cursor.cfg_dominators[predecessor_index];
                            next |= UINT64_C(1) << index;
                            if (next != cursor.cfg_dominators[index]) {
                                cursor.cfg_dominators[index] = next;
                                changed = true;
                            }
                        }
                    }
                    cursor.cfg_dominator_count = static_cast<std::uint32_t>(block_count);
                }
                cursor.cfg_dominators_ready = true;
            }
            const auto branch=[&](std::uint32_t block){
                // Backedge feedback is advisory only and never bypasses trace
                // proof or checked fallback.
                if (tiers_owner_) {
                    const auto current_index = function.block_indices[cursor.block];
                    const auto target_index = function.block_indices[block];
                    if (cursor.cfg_dominators_ready && current_index < cursor.cfg_dominator_count &&
                        target_index < cursor.cfg_dominator_count &&
                        (cursor.cfg_dominators[current_index] & (UINT64_C(1) << target_index)))
                        tiers_owner_->observe_backedge(cursor.function);
                }
                cursor.predecessor=cursor.block;cursor.block=block;cursor.entered=false;
            };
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
                    std::uint32_t direct_instruction=UINT32_MAX, direct_target=UINT32_MAX;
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
                            if(operation->requires_allocation()){
                                // No collection can run with native operand views
                                // alive. Capacity decline leaves this instruction
                                // uncommitted for the existing scheduler retry.
                                ComponentCostProfile::Scope allocation_scope(context.profile,
                                    ComponentJobFrames::allocation_phase(*operation),execution.function);
                                return context.operations->execute_bounded_allocation(*operation,context.access,context.error);
                            }
                            if(operation->nonallocating())
                                return context.operations->execute(*operation,context.access,context.error)?ComponentNativeHelperStatus::Success:ComponentNativeHelperStatus::Rejected;
                            // Boundary plans keep their ordinary host/effect
                            // protocol; they are not checked kernel operations.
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
                            if(context.operations && operation->kind()!=ComponentOperationPlan::Kind::Boundary){
                                // This frame owns a durable cursor and checked
                                // roots. Use the same publication contract as
                                // rooted synchronous/batch operations, including
                                // reference-bearing values and capacity-bounded
                                // allocation. Borrowed callees retain their
                                // separate leaf capability proof.
                                const auto status=synchronous(opaque,operation);
                                if(status==ComponentNativeHelperStatus::Success && context.profile)
                                    context.profile->record_native_host_completion();
                                return status;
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
                            context.direct_instruction=instruction;
                            const auto status=context.owner->run_native_direct_call(context.caller,instruction,target,
                                context.control.remaining,context.error,context.direct_target);
                            if (status==ComponentNativeHelperStatus::Success) {
                                if (context.profile) context.profile->record_native_direct_completion(context.direct_target);
                            } else if(status==ComponentNativeHelperStatus::Activation){
                                context.cursor.instruction=instruction+1;
                                if(context.profile)context.profile->record_async_fused_entry();
                            } else if(status==ComponentNativeHelperStatus::CallActivation){
                                if (context.profile) context.profile->record_native_managed_frame_activation(context.direct_target);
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
                                context.caller,instruction,context.access,context.error);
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
                                const bool ok=context.operations->execute(operation,context.access,context.error);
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
                if (cost_profile_) {
                    frame.trace_attempt=+[](void* raw) noexcept {
                        auto& context=*static_cast<NativeContext*>(raw);
                        context.profile->record_native_trace_attempt(context.record.execution->function);
                    };
                    frame.trace_exit=+[](void* raw,ComponentNativeExit) noexcept {
                        auto& context=*static_cast<NativeContext*>(raw);
                        context.profile->record_native_trace_exit(context.record.execution->function);
                    };
                    frame.trace_completed=+[](void* raw,std::uint64_t count) noexcept {
                        auto& context=*static_cast<NativeContext*>(raw);
                        context.profile->record_native_trace_completion(count,context.record.execution->function);
                    };
                }
                const auto native_code = cursor.use_optimized ? tiers_owner_->native_optimized() :
                    (cursor.use_jit ? tiers_owner_->jit_for(cursor.function) : tiers_owner_->native_baseline());
                if (!native_code) {
                    // Retirement may win after the eligibility check. Nothing
                    // has executed: resume the same checked cursor and budget.
                    cursor.use_native = false;
                    cursor.use_jit = false;
                    cursor.use_optimized = false;
                } else {
                    const auto selected_tier=cursor.use_optimized ? ComponentCostProfile::RootedNativeTier::Optimized :
                        (cursor.use_jit ? ComponentCostProfile::RootedNativeTier::Jit :
                         ComponentCostProfile::RootedNativeTier::Baseline);
                    if (cost_profile_) cost_profile_->record_rooted_native_entry(selected_tier,cursor.function);
                    native_prepare_scope.reset();
                    bool accepted=false;
                    {
                        ComponentCostProfile::Scope native_scope(cost_profile_,ComponentCostProfile::Phase::Native,cursor.function);
                        accepted=native_code->run(cursor.function,frame,native_cursor,control,error);
                    }
                    if(cost_profile_) cost_profile_->record_native_instructions(budget-control.remaining,cursor.function);
                    if(cost_profile_) cost_profile_->record_rooted_native_instructions(selected_tier,budget-control.remaining,cursor.function);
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
                            if (cursor.cleanup_cursor && cursor.cleanup_cursor->active) {
                                const auto identity=cursor.cleanup_cursor->site_identity;
                                const auto registration=cursor.cleanup_cursor->registration;
                                (void)complete_cleanup(handle,identity,registration,error);
                                if(!error.empty()){fail();return;}
                                output=Boundary{Action::Continue,cursor.instruction,{},budget-quantum,cursor.function};
                                return;
                            }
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
                                cost_profile_->record_native_direct_handoff_target(
                                    context.direct_instruction==cursor.instruction?context.direct_target:UINT32_MAX);
                        }
                    }
                    if(control.exit!=ComponentNativeExit::Handoff){
                        if(error.empty()) {
                            if(control.exit==ComponentNativeExit::Uninitialized) {
                                error="native cursor input is uninitialized (function="+std::to_string(cursor.function)+
                                    ", block="+std::to_string(cursor.block)+", instruction="+std::to_string(cursor.instruction)+
                                    ", entered="+std::to_string(cursor.entered)+")";
                            } else error="native cursor or helper rejected execution";
                        }
                        fail();return;
                    }
                    // Resume the one checked loop at the uncommitted instruction.
                    // It owns scalar fallback, lazy call-site admission and every
                    // Effect/Call/Await boundary, so native prefixes are not replayed.
                }
            }
            while(quantum){--quantum;
                const auto index = function.block_indices[cursor.block];
                const auto& block=body.blocks[index];
                if(!cursor.entered){const auto& plan=function.blocks[index];if(!plan.incoming.empty()){
                    const auto found=plan.incoming.find(cursor.predecessor);if(found==plan.incoming.end()){error="cursor phi predecessor is absent";fail();return;}
                    if(!parallel(found->second)){fail();return;}}
                    cursor.instruction=plan.first_non_phi;cursor.entered=true;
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
                    cursor.returned=true;
                    if (cursor.cleanup_cursor && cursor.cleanup_cursor->active) {
                        const auto identity=cursor.cleanup_cursor->site_identity;
                        const auto registration=cursor.cleanup_cursor->registration;
                        (void)complete_cleanup(handle,identity,registration,error);
                        if(!error.empty()){fail();return;}
                        output=Boundary{Action::Continue,cursor.instruction,{},budget-quantum,cursor.function};
                        return;
                    }
                    stop(Action::Return,returned);return;
                }
                const auto& op=body.instructions[cursor.instruction];
                const auto& operation=function.operations[cursor.instruction];
                if(cost_profile_) {
                    cost_profile_->record_checked_instruction(cursor.function);
                    cost_profile_->record_checked_opcode(op.opcode);
                }
                if(operations_owner_ && operation.nonallocating()){
                    if(!operations_owner_->execute_admitted(operation,access,error)){fail();return;}
                    ++cursor.instruction;continue;
                }
                if (op.opcode == VJ_CPP_OPCODE_REGISTER_CLEANUP) {
                    if (op.immediate < 0 || static_cast<std::uint64_t>(op.immediate) > UINT32_MAX ||
                        op.reserved2 == UINT32_MAX) {
                        error = "checked cleanup registration has invalid admitted block identity";
                        fail(); return;
                    }
                    const auto body_block = static_cast<std::uint32_t>(op.immediate);
                    const auto body_found = std::find_if(body.blocks.begin(), body.blocks.end(),
                        [&](const auto& candidate) { return candidate.id == body_block; });
                    const auto parent_found = std::find_if(body.blocks.begin(), body.blocks.end(),
                        [&](const auto& candidate) { return candidate.id == op.reserved2; });
                    if (body_found == body.blocks.end() || parent_found == body.blocks.end()) {
                        error = "checked cleanup registration refers to an unadmitted block";
                        fail(); return;
                    }
                    if (!register_cleanup_in_turn(handle, ComponentCleanupStack::Region{
                            op.reserved, cursor.function, body_block, op.reserved2, false}, error)) {
                        fail(); return;
                    }
                    if(vj::runtime::startup_trace_process_enabled())
                        vj::runtime::startup_trace_process_metric("cpp.cleanup.register", op.reserved);
                    ++cursor.instruction;
                    continue;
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
                    if (published_site.dispatch_class == CheckedComponentProgram::DirectDispatchClass::Synchronous &&
                        tiers_owner_ && tiers_owner_->native_for_progress(resolved_target,true) &&
                        native_direct_eligibility_cache_ && resolved_target < native_direct_eligibility_cache_->size()) {
                        auto& eligibility = (*native_direct_eligibility_cache_)[resolved_target];
                        // Checked execution consumes only an already-published
                        // proof. First admission remains owned by the native
                        // boundary, where the complete host/root context is
                        // available; this path must not change cache timing.
                        if (eligibility == 1) {
                            const auto target_body = cursor.program->executable_body(resolved_target);
                            // A checked caller may borrow the machine callee
                            // only when this quantum can finish that bounded
                            // body. Otherwise the native entry would create
                            // a child that immediately yields, adding a
                            // managed activation without removing checked
                            // work; the original managed boundary is cheaper
                            // and preserves the established continuation path.
                            if (!target_body || target_body->instructions.size() > quantum) {
                                // Budget is a transient scheduler condition,
                                // not an eligibility proof. Leave the cache
                                // unchanged so a later native caller can
                                // retry with a larger quantum.
                            } else {
                                const auto caller_function = cursor.function;
                                const auto call_instruction = cursor.instruction;
                                const auto native_call = run_native_machine_call(
                                    handle, call_instruction, resolved_target, quantum, error);
                                if (native_call) {
                                    if (*native_call == ComponentNativeHelperStatus::Success) {
                                    // finish_call committed the result and
                                    // advanced the parent cursor. Resume the
                                    // same checked activation without replaying
                                    // the direct call.
                                        output = Boundary{Action::Continue, call_instruction,
                                            {}, budget - quantum, caller_function};
                                        return;
                                    }
                                    if (*native_call == ComponentNativeHelperStatus::CallActivation) {
                                    // The child retained the authenticated
                                    // incoming edge but yielded before its
                                    // return. Let the scheduler resume that
                                    // deepest frame without replaying CALL_DIRECT.
                                        output = Boundary{Action::Continue, call_instruction,
                                            {}, budget - quantum, caller_function};
                                        return;
                                    }
                                    fail();
                                    return;
                                }
                                error.clear();
                            }
                        }
                    }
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
        }); }catch(...){record.phase=Phase::Failed;throw;}
        if(output && tiers_owner_)tiers_owner_->observe_execution(output->function,output->steps,entry_feedback_sampled);
        return output;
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
            const auto& dimensions=function.frame->storage();
            auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
            ComponentValueAccess access(function.frame,references_,words.first(dimensions.component_words),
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
                const auto& dimensions=function.frame->storage();
                auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
                ComponentValueAccess access(function.frame,references_,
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
