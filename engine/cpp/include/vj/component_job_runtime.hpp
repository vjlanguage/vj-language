#pragma once
#include "vj/thread_identity.hpp"

#include "vj/component_aggregate_executor.hpp"
#include "vj/component_host_executor.hpp"
#include "vj/component_execution_tiers.hpp"
#include "vj/component_job_operations.hpp"
#include "vj/component_job_scheduler.hpp"
#include "vj/component_cost_profile.hpp"
#include "vj/component_candidate_retry.hpp"
#include "vj/component_candidate_memory.hpp"
#include "vj/component_candidate_cancellation.hpp"
#include "vj/host_loop.hpp"
#include "vj/startup_trace_event.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <string_view>

namespace vj::engine::cpp {

// One owner domain for the replacement product runtime.  The domain contains
// only typed scheduler-era state; it deliberately does not expose an
// activation, callback event, or legacy execution session.
class ComponentJobRuntime final {
    class CandidateCompletionWake final {
        std::mutex mutex_;
        HostLoop* loop_ = nullptr;
    public:
        void attach(HostLoop* loop) noexcept {
            std::lock_guard lock(mutex_);
            loop_ = loop;
        }
        void notify() noexcept {
            std::lock_guard lock(mutex_);
            if (loop_) loop_->wake();
        }
        static void notify_context(void* context) noexcept {
            static_cast<CandidateCompletionWake*>(context)->notify();
        }
    };
    std::shared_ptr<CandidateCompletionWake> candidate_completion_wake_=
        std::make_shared<CandidateCompletionWake>();

    class StartupPhase final {
        using Clock = std::chrono::steady_clock;
        VjCppStartupTraceEventFn callback_;
        void* context_;
        const char* phase_;
        Clock::time_point started_;
    public:
        StartupPhase(VjCppStartupTraceEventFn callback, void* context, const char* phase) noexcept
            : callback_(callback), context_(context), phase_(phase),
              started_(callback ? Clock::now() : Clock::time_point{}) {}
        ~StartupPhase() { finish(); }
        void finish() noexcept {
            if (!callback_) return;
            const auto elapsed = std::chrono::duration<double, std::milli>(Clock::now() - started_).count();
            callback_(context_, phase_, elapsed);
            callback_ = nullptr;
        }
    };
    static bool validate_compiler_resource(void*, std::uint32_t kind,
        const std::shared_ptr<NativeResource>& resource, std::string& error) {
        if (!resource || resource->kind() != kind) {
            error = "compiler-owned native resource kind does not match its admitted shape";
            return false;
        }
        return true;
    }
    struct Context {
        std::shared_ptr<const CheckedComponentProgram> program;
        std::shared_ptr<ComponentHeap> heap;
        std::shared_ptr<ComponentTaskStore> tasks;
        std::shared_ptr<ComponentEnvironmentStore> environments;

        static bool validate_kind(const Context& self,const CheckedValueLayouts& shapes,
            IRTypeKind kind,std::uint32_t shape,VjValue value,std::string& error) {
            if(kind==IR_TYPE_FUNCTION){
                if(ComponentNativeCallable::is_native(value.payload)){
                    if(!self.heap || value.auxiliary!=self.heap->arena_id()){
                        error="native callable has a foreign value arena";
                        return false;
                    }
                    return ComponentNativeCallable::validate(*self.program,shape,value,error);
                }
                if(self.environments && ComponentEnvironmentStore::is_closure(value.payload))
                    return self.environments->validate_callable(shape,value,error);
                if(!self.heap || value.tag!=VJ_VALUE_FUNCTION_ID ||
                    value.auxiliary!=self.heap->arena_id() ||
                    value.payload>=self.program->functions().size() ||
                    self.program->functions()[value.payload].closure_code ||
                    shape>=shapes.graph().nodes().size() ||
                    self.program->functions()[value.payload].signature==0 ||
                    !shapes.graph().structurally_equivalent(
                        self.program->functions()[value.payload].signature-1, shape)){
                    error="function reference is not an admitted canonical job callable (payload="+
                        std::to_string(value.payload)+", shape="+std::to_string(shape)+
                        ", tag="+std::to_string(value.tag)+", arena="+std::to_string(value.auxiliary)+
                        ", functions="+std::to_string(self.program->functions().size())+
                        ", closure="+std::to_string(value.payload<self.program->functions().size() &&
                            self.program->functions()[value.payload].closure_code)+")";
                    return false;
                }
                return true;
            }
            if(kind==IR_TYPE_TASK)
                return self.tasks && self.tasks->validate(shape,value,error);
            return self.heap && self.heap->validate(shape,value,error);
        }
        static bool validate_owner(const Context& self,const CheckedValueLayouts& shapes,
            std::uint32_t shape,std::string& error) {
            if(!self.program || self.program->shapes().get()!=&shapes){
                error="job runtime reference has a foreign checked shape owner";
                return false;
            }
            if(shape>=shapes.graph().nodes().size()){
                error="job runtime reference has an invalid checked shape";
                return false;
            }
            return true;
        }
        static bool validate(void* opaque,const CheckedValueLayouts& shapes,
            std::uint32_t shape,VjValue value,std::string& error) {
            const auto& self=*static_cast<Context*>(opaque);
            if(!validate_owner(self,shapes,shape,error))return false;
            return validate_kind(self,shapes,shapes.graph().nodes()[shape].kind,
                shape,value,error);
        }
        static bool validate_leaf(void* opaque,const CheckedValueLayouts& shapes,
            IRTypeKind admitted_kind,std::uint32_t shape,VjValue value,std::string& error) {
            const auto& self=*static_cast<Context*>(opaque);
            if(!validate_owner(self,shapes,shape,error))return false;
            // NativeCallPlan pins the source shape and leaf kind together in
            // this checked-program generation. The leaf API is reached only
            // from that admitted transfer path, so dispatch on the retained
            // proof instead of loading the immutable type node for every leaf.
            return validate_kind(self,shapes,admitted_kind,shape,value,error);
        }
        static bool validate_leaf_batch(void* opaque,const CheckedValueLayouts& shapes,
            std::span<const std::uint64_t> words,
            std::span<const ComponentReferenceTransferLeaf> leaves,std::string& error) {
            const auto& self=*static_cast<Context*>(opaque);
            if (!self.program || self.program->shapes().get()!=&shapes) {
                error="job runtime reference has a foreign checked shape owner";
                return false;
            }
            const auto value_arena=self.heap ? self.heap->arena_id() : 0;
            const auto task_arena=self.tasks ? self.tasks->arena_id() : 0;
            for (const auto& leaf : leaves) {
                if (leaf.source_offset>=words.size() || leaf.source_shape>=shapes.graph().nodes().size()) {
                    error="authenticated reference leaf differs from its checked source frame";
                    return false;
                }
                const auto payload=words[leaf.source_offset];
                if (!leaf.reference) {
                    if (leaf.kind==IR_TYPE_I1 && payload>1) {
                        error="component Bool payload is invalid";
                        return false;
                    }
                    continue;
                }
                const auto tag=leaf.kind==IR_TYPE_TASK ? VJ_VALUE_TASK_HANDLE :
                    (leaf.kind==IR_TYPE_FUNCTION ? VJ_VALUE_FUNCTION_ID : VJ_VALUE_HEAP_HANDLE);
                const auto arena=leaf.kind==IR_TYPE_TASK ? task_arena : value_arena;
                if (!validate_kind(self,shapes,leaf.kind,leaf.source_shape,
                    VjValue{tag,arena,payload},error)) return false;
            }
            return true;
        }
    };

    std::shared_ptr<const CheckedComponentProgram> program_;
    std::shared_ptr<Context> context_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::shared_ptr<ConstructionRoots> roots_;
    std::shared_ptr<ComponentModuleState> module_;
    std::shared_ptr<ComponentEnvironmentStore> environments_;
    std::shared_ptr<ComponentTaskStore> tasks_;
    std::shared_ptr<ComponentJobOperations> operations_;
    std::shared_ptr<const ComponentExecutionTiers> tiers_;
    std::unique_ptr<ComponentCostProfile> cost_profile_;
    std::unique_ptr<ComponentHostExecutor> host_;
    std::unique_ptr<ComponentJobScheduler> scheduler_;
    std::size_t candidate_memory_peak_bytes_=0;
    std::shared_ptr<ComponentCandidateMemory> candidate_memory_owner_;
    std::shared_ptr<ComponentCandidateMemory> worker_promotion_memory_;
    struct CandidateWork final {
        using Clock=std::chrono::steady_clock;
        struct DurationTimer final {
            double* output;
            Clock::time_point started;
            explicit DurationTimer(double* value) noexcept
                : output(value),started(value?Clock::now():Clock::time_point{}){}
            ~DurationTimer(){
                if(output)*output=std::chrono::duration<double,std::milli>(Clock::now()-started).count();
            }
        };
        struct CompletionTimestamp final {
            CandidateWork& work;
            ~CompletionTimestamp(){
                if(work.timing_enabled)work.worker_completed_at=Clock::now();
            }
        };
        inline static std::atomic_flag admission=ATOMIC_FLAG_INIT;
        bool admitted=false;
        bool out_of_memory=false;
        bool timing_enabled=false;
        std::shared_ptr<ComponentCandidateMemory> candidate_memory;
        std::shared_ptr<const CheckedComponentProgram> candidate_program;
        std::uint64_t candidate_plan_epoch=0;
        std::uint64_t candidate_source_body_epoch=0;
        Clock::time_point submitted_at{};
        Clock::time_point worker_completed_at{};
        double queue_wait_ms=-1;
        double derivation_ms=-1;
        CheckedOptimizedGeneration::DerivationPhases derivation_phases;
        double closure_map_ms=-1;
        CheckedOptimizedGeneration::ClosureMapPhases closure_map_phases;
        double host_bindings_ms=-1;
        double module_proof_ms=-1;
        double worker_total_ms=-1;
        double publication_ms=-1;
        ComponentCandidateMemory::ExternalReservation compiler_stack_reservation;
        ComponentCandidateMemory::ExternalReservation error_buffer_reservation;
        std::atomic<bool> cancellation_requested{false};
        std::shared_ptr<const CheckedOptimizedGeneration::DerivedCandidate> derivation;
        std::shared_ptr<const CheckedOptimizedGeneration::ClosureMap> map;
        std::shared_ptr<const CheckedOptimizedGeneration::ModuleProof> module;
        std::shared_ptr<const ComponentHostExecutor::CandidateHostProof> host;
        std::string error;
        // A source-body publication changes the set of complete bodies the
        // candidate can capture; cancel and retry instead of deriving across
        // that transition.
        static bool plan_invalidated(const void* context) noexcept {
            const auto& self=*static_cast<const CandidateWork*>(context);
            return !self.candidate_program ||
                self.candidate_program->candidate_plan_invalidation_epoch()!=self.candidate_plan_epoch ||
                self.candidate_program->candidate_source_body_epoch()!=self.candidate_source_body_epoch;
        }
        std::string_view invalidation_reason() const noexcept {
            if(!candidate_program)return "optimized candidate cancelled: source program unavailable";
            const bool plan_changed=candidate_program->candidate_plan_invalidation_epoch()!=candidate_plan_epoch;
            const bool source_changed=candidate_program->candidate_source_body_epoch()!=candidate_source_body_epoch;
            if(plan_changed && source_changed)
                return "optimized candidate cancelled: plan and source body epochs changed";
            if(plan_changed)return "optimized candidate cancelled: plan epoch changed";
            if(source_changed)return "optimized candidate cancelled: source body epoch changed";
            return "optimized candidate cancelled";
        }
        bool prepare_source_closure_callers(ComponentCandidateCancellation cancellation) {
            if(candidate_program->functions().size()>CheckedOptimizedGeneration::maximum_functions){
                set_error("optimized candidate exceeds function budget");return false;
            }
            for(std::uint32_t function=0;function<candidate_program->functions().size();++function){
                if(cancellation.stop_requested()){set_error("optimized candidate cancelled");return false;}
                const auto certificate=candidate_program->body_certificate(function);
                if(!certificate || std::atomic_load_explicit(&certificate->body,std::memory_order_acquire) ||
                   !candidate_program->source()->deferred_body_may_create_closure(function))continue;
                if(!candidate_program->materialize_deferred_body(function,error))return false;
                // Advance past this caller's publication before taking
                // the derivation snapshot. Other body changes still cancel it.
                if(candidate_program->candidate_source_body_change_since(candidate_source_body_epoch)!=function){
                    set_error("optimized candidate cancelled");return false;
                }
                ++candidate_source_body_epoch;
            }
            return true;
        }
        void reserve_error_buffer() {
            error_buffer_reservation=candidate_memory->reserve_external(4097);
            error.reserve(4096);
            error_buffer_reservation.resize(error.capacity()+1);
        }
        void set_error(std::string_view message) {
            const auto length=message.size()<error.capacity()?message.size():error.capacity();
            error.assign(message.data(),length);
        }
        void release() noexcept {
            derivation.reset();map.reset();module.reset();host.reset();
            compiler_stack_reservation.reset();
            error_buffer_reservation.reset();
            candidate_program.reset();
            if(admitted){admitted=false;admission.clear(std::memory_order_release);}
        }
        ~CandidateWork(){release();}
    };
    std::shared_ptr<CandidateWork> candidate_work_;
    CheckedComponentProgram::CompilerPool::AsyncResult candidate_job_;
    bool candidate_work_stopped_=false;
    ComponentCandidateRetry candidate_retry_;
    std::uint32_t frame_word_limit_=0;
    VjCppStartupTraceEventFn trace_=nullptr;
    void* trace_context_=nullptr;
    const std::thread::id thread_=current_thread_id();
    bool busy_=false;

    ComponentJobRuntime()=default;

public:
    // Product execution amortizes scheduler-boundary bookkeeping over a
    // meaningful batch of checked instructions.  The scheduler still yields
    // at every explicit suspension and callers/tests may pass a smaller
    // quantum when they need fairness or deterministic suspension coverage.
    // The previous 4096-instruction product quantum turned a 10M-iteration
    // ordinary loop into roughly 15K boundary turns; 65536 keeps cancellation
    // boundaries explicit while removing that fixed dispatch tax.
    static constexpr std::uint64_t product_quantum = 65536;
    void attach_candidate_completion_loop(HostLoop* loop) noexcept {
        candidate_completion_wake_->attach(loop);
    }
    ComponentJobRuntime(const ComponentJobRuntime&)=delete;
    ComponentJobRuntime& operator=(const ComponentJobRuntime&)=delete;
    ~ComponentJobRuntime(){
        if(thread_!=current_thread_id() || busy_)std::terminate();
        candidate_completion_wake_->attach(nullptr);
        stop_candidate_work();
        if(host_){std::string error;if(!host_->close_native(error))std::terminate();}
        if(cost_profile_ && candidate_memory_owner_)
            cost_profile_->record_candidate_memory_peak(candidate_memory_owner_->budget_peak_reserved_bytes(),
                candidate_memory_owner_->peak_reserved_bytes(),
                candidate_memory_owner_->limit_bytes()+sizeof(ComponentCandidateMemory));
    }

    static std::shared_ptr<ComponentJobRuntime> create(
        std::shared_ptr<const CheckedComponentProgram> program,
        std::uint32_t entries,std::uint32_t words,std::string& error,
        SqliteStorageConfig storage={},std::FILE* output=stdout,
        std::string_view entry_path={},
        VjCppStartupTraceEventFn trace=nullptr, void* trace_context=nullptr,
        bool aot=false, std::shared_ptr<const ComponentNativeImage> native_image={},
        std::shared_ptr<SharedHttpRateLimits> shared_rate_limits={},
        std::shared_ptr<SqliteWorkerQueue::ExecutionPool> sqlite_executor={},
        std::shared_ptr<const ComponentBaselineCode> shared_aot_base={}) {
        error.clear();
        if(!program || !program->source()->product_entry_admitted() || !entries || !words || !output ||
            !sqlite_storage_policy(storage.profile) || storage.busy_timeout_milliseconds<0){
            error="job runtime requires admitted product code, positive capacities and valid storage";
            return {};
        }
        if (shared_aot_base && (!aot || native_image || shared_aot_base->program() != program)) {
            error = "shared AOT baseline requires its exact source program";
            return {};
        }
        auto runtime=std::shared_ptr<ComponentJobRuntime>(new ComponentJobRuntime);
        runtime->program_=std::move(program);
        // Workers share checked code, while each publishes and retires its own
        // optimized generations. Account those generations to their owner.
        if (shared_rate_limits)
            runtime->worker_promotion_memory_ = CheckedComponentProgram::make_promotion_memory_owner();
        runtime->candidate_retry_.observe_source_body_epoch(
            runtime->program_->candidate_source_body_epoch(),ComponentCandidateRetry::Clock::now());
        runtime->frame_word_limit_=words;
        runtime->trace_=trace;runtime->trace_context_=trace_context;
        std::unique_ptr<ComponentDatabaseCapabilities> capabilities;
        {
            StartupPhase phase(trace,trace_context,"cpp.component-runtime.capabilities");
            for(const auto& contract:vj_compiler_host_contracts())
                if(contract.module==vj_db_host_module && runtime->program_->source()->host_signature({contract.module,static_cast<unsigned>(contract.identity)})){
                    capabilities=ComponentDatabaseCapabilities::create(std::min(entries,65536u),error);
                    if(!capabilities)return {};
                    break;
                }
        }
        ComponentNativePolicy native_policy;
        if (capabilities) {
            native_policy = capabilities->policy();
        } else {
            // Product programs may use compiler-authenticated resources such
            // as Ed25519 keys without opening a database.  They still need a
            // live heap policy; an empty policy made every such construction
            // fail after the call had already crossed the admitted boundary.
            native_policy = {std::make_shared<int>(0), validate_compiler_resource};
        }
        std::shared_ptr<ComponentTaskStore> tasks;
        std::shared_ptr<ComponentEnvironmentStore> environments;
        {
            StartupPhase phase(trace,trace_context,"cpp.component-runtime.storage");
            tasks=ComponentTaskStore::create(runtime->program_->shapes(),entries,error);
            if(!tasks)return {};
            environments=ComponentEnvironmentStore::create(runtime->program_,entries,error);
            if(!environments)return {};
        }
        ComponentCodePolicy code{runtime->program_,[](const void* opaque,VjValue value,std::string& detail){
            const auto& owner=*static_cast<const CheckedComponentProgram*>(opaque);
            if(ComponentNativeCallable::is_native(value.payload))
                return ComponentNativeCallable::lookup(owner,value.payload,detail).has_value();
            if(value.payload>=owner.functions().size() || owner.functions()[value.payload].closure_code){
                detail="job collection root is not an admitted direct function";
                return false;
            }
            return true;
        }};
        std::shared_ptr<ComponentHeap> heap;
        {
            StartupPhase phase(trace,trace_context,"cpp.component-runtime.heap");
            heap=std::make_shared<ComponentHeap>(runtime->program_->shapes(),entries,words,native_policy,std::move(code));
        }
        runtime->context_=std::make_shared<Context>(Context{runtime->program_,heap,tasks,environments});
        runtime->tasks_=std::move(tasks);runtime->environments_=std::move(environments);
        runtime->references_=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{
            heap->arena_id(),runtime->tasks_->arena_id(),runtime->context_,Context::validate,
            Context::validate_leaf,Context::validate_leaf_batch});
        if(!heap->bind_references(runtime->references_,error) ||
            !runtime->tasks_->bind_references(runtime->references_,error))return {};
        runtime->roots_=std::make_shared<ConstructionRoots>(runtime->references_);
        if(!runtime->environments_->bind(runtime->references_,runtime->roots_,error))return {};
        {
            StartupPhase phase(trace,trace_context,"cpp.component-runtime.module");
            // A program without module globals does not need persistent global
            // storage. The scheduler already treats the module owner as
            // optional, so avoid freezing an empty layout and allocating its
            // words, staging, traversal, and initialization tables.
            if (runtime->program_->source()->global_type_count() != 0)
                runtime->module_=ComponentModuleState::create(runtime->program_,runtime->references_,words,error);
        }
        if(!error.empty())return {};
        // Keep the typed-slot tier available as the correctness fallback, but
        // hydrate the published native baseline from the package whenever it
        // carries one.  AOT publishes that same owner as optimized code;
        // ordinary packages publish it as the baseline tier.  Neither path
        // regenerates machine code during startup.
        std::shared_ptr<const ComponentBaselineCode> packaged_code;
        {
            StartupPhase phase(trace,trace_context,
                shared_aot_base ? "cpp.component-runtime.aot-worker-catalog" :
                aot ? "cpp.component-runtime.aot" : "cpp.component-runtime.native-image");
            if (shared_aot_base) {
                packaged_code = ComponentBaselineCode::create_worker_catalog(
                    std::move(shared_aot_base),error,trace,trace_context);
            } else if (native_image) {
                packaged_code = ComponentBaselineCode::load_image(
                    runtime->program_,native_image,error,trace,trace_context);
                if (!packaged_code) {
                    // A package with a valid outer digest can still carry a
                    // native image from an incompatible emitter revision.
                    // Reject the image as executable input, then preserve
                    // correctness through the authenticated checked program.
                    error.clear();
                    if (trace) trace(trace_context, "cpp.component-native-image.fallback", 0.0);
                    packaged_code=ComponentBaselineCode::compile(
                        runtime->program_,error,trace,trace_context,aot);
                }
            } else if (aot) {
                packaged_code=ComponentBaselineCode::compile(runtime->program_,error,trace,trace_context,true);
            }
            if (aot && !packaged_code)return {};
        }
        runtime->tiers_=ComponentExecutionTiers::create(runtime->program_,std::move(packaged_code),error,trace,trace_context,aot);
        if(!runtime->tiers_)return {};
        runtime->tiers_->request_baseline_after_admission();
        try{
            StartupPhase phase(trace,trace_context,"cpp.component-runtime.operations");
            runtime->operations_=std::make_shared<ComponentJobOperations>(runtime->program_,heap,runtime->references_,runtime->roots_);
        }catch(const std::exception& exception){error=exception.what();return {};}catch(...){error="job operation owner construction failed";return {};}
        {
            StartupPhase phase(trace,trace_context,"cpp.component-runtime.host");
            runtime->host_=ComponentHostExecutor::bind(runtime->program_,heap,runtime->references_,runtime->roots_,error,
                runtime->tasks_,std::move(capabilities),storage,output,entry_path,std::move(shared_rate_limits),std::move(sqlite_executor));
        }
        if(!runtime->host_)return {};
        try {
            auto profile=std::make_unique<ComponentCostProfile>();
            if(profile->enabled()) {
                const auto source=runtime->program_->source();
                profile->bind(source->function_names(),source->entry_function(),
                    source->function_source_offsets(),source->function_source_paths());
                runtime->cost_profile_=std::move(profile);
            }
        } catch(const std::exception& exception) {
            error=exception.what();return {};
        } catch(...) {
            error="component CPU profile construction failed";return {};
        }
        if(runtime->cost_profile_ && !runtime->host_->set_request_tier_ledger(
                &runtime->cost_profile_->request_tier_ledger(), error))return {};
        try{
            StartupPhase phase(trace,trace_context,"cpp.component-runtime.scheduler");
            runtime->scheduler_=std::make_unique<ComponentJobScheduler>(runtime->program_,runtime->references_,runtime->roots_,
                runtime->tasks_,entries,words,128,runtime->environments_,runtime->roots_,runtime->module_,runtime->host_.get(),runtime->cost_profile_.get(),true,true);
        }catch(const std::exception& exception){error=exception.what();return {};}catch(...){error="job scheduler construction failed";return {};}
        return runtime;
    }

    const std::shared_ptr<const CheckedComponentProgram>& program()const noexcept{return program_;}
    const std::shared_ptr<ComponentHeap>& heap()const noexcept{return context_->heap;}
    const std::shared_ptr<const ComponentReferenceOwner>& references()const noexcept{return references_;}
    const std::shared_ptr<ConstructionRoots>& roots()const noexcept{return roots_;}
    const std::shared_ptr<ComponentModuleState>& module()const noexcept{return module_;}
    const std::shared_ptr<ComponentEnvironmentStore>& environments()const noexcept{return environments_;}
    const std::shared_ptr<ComponentTaskStore>& tasks()const noexcept{return tasks_;}
    const std::shared_ptr<ComponentJobOperations>& operations()const noexcept{return operations_;}
    const std::shared_ptr<const ComponentExecutionTiers>& tiers()const noexcept{return tiers_;}
    ComponentAggregateExecutor& aggregate()const noexcept {
        return const_cast<ComponentJobOperations&>(*operations_).aggregate();
    }
    ComponentHostExecutor& host()const noexcept{return *host_;}
    ComponentJobScheduler& scheduler()const noexcept{return *scheduler_;}
    ComponentCostProfile* cost_profile()const noexcept{return cost_profile_.get();}
    std::size_t candidate_memory_peak_bytes()const noexcept{return candidate_memory_peak_bytes_;}

    std::optional<ComponentCandidateRetry::TimePoint> candidate_retry_deadline() noexcept {
        if(thread_!=current_thread_id() || busy_ || candidate_work_stopped_ || candidate_job_.valid() ||
           !scheduler_ || !tiers_ || !scheduler_->candidate_slot_available() || !tiers_->optimized_generation_hot() ||
           CandidateWork::admission.test(std::memory_order_acquire))
            return std::nullopt;
        const auto now=ComponentCandidateRetry::Clock::now();
        const auto epoch=program_->candidate_source_body_epoch();
        candidate_retry_.observe_source_body_epoch(epoch,now);
        if(!candidate_retry_.eligible(program_->candidate_retry_epoch(),now))return std::nullopt;
        return candidate_retry_.source_body_retry_deadline(now);
    }

    // Start only from checked hot feedback on the owning thread.
    bool start_candidate_work(std::string& error){
        error.clear();
        const auto epoch=program_->candidate_retry_epoch();
        if(thread_!=current_thread_id() || busy_ || candidate_work_stopped_ ||
           !candidate_retry_.eligible(epoch,ComponentCandidateRetry::Clock::now()) || candidate_job_.valid() ||
           !scheduler_ || !scheduler_->candidate_slot_available() || !tiers_ || !tiers_->optimized_generation_hot() ||
           CheckedComponentProgram::CompilerPool::on_compiler_worker()){
            error="candidate work requires an idle hot runtime owner";return false;
        }
        bool counted=false;
        try{
            if(CandidateWork::admission.test_and_set(std::memory_order_acq_rel)){
                error="candidate compiler capacity is busy";return false;
            }
            struct AdmissionGuard {
                bool owns_slot=true;
                ~AdmissionGuard(){
                    if(owns_slot)CandidateWork::admission.clear(std::memory_order_release);
                }
            } admission_guard;
            auto candidate_memory = worker_promotion_memory_
                ? ComponentCandidateMemory::create_child_owner(worker_promotion_memory_)
                : program_->candidate_generation_memory_owner();
            candidate_memory_owner_=candidate_memory;
            auto work=component_candidate_make_shared<CandidateWork>(candidate_memory);
            work->admitted=true;
            admission_guard.owns_slot=false;
            work->candidate_memory=std::move(candidate_memory);
            work->candidate_program=program_;
            work->candidate_plan_epoch=program_->candidate_plan_invalidation_epoch();
            work->candidate_source_body_epoch=program_->candidate_source_body_epoch();
            work->timing_enabled=cost_profile_!=nullptr;
            work->reserve_error_buffer();
            candidate_retry_.submitted(epoch);counted=true;
            auto* pool=program_->compiler_pool();
            if(!pool){
#if defined(__APPLE__) || defined(__linux__)
                candidate_retry_.out_of_memory(ComponentCandidateRetry::Clock::now());
#endif
                error="candidate work has no compiler worker";return false;
            }
            work->compiler_stack_reservation=pool->reserve_candidate_worker_stack(work->candidate_memory);
            std::weak_ptr<const void> module=module_;
            const auto words=frame_word_limit_;
            auto completion_wake=candidate_completion_wake_;
            if(work->timing_enabled)work->submitted_at=CandidateWork::Clock::now();
            // CandidateWork owns the program until the result is observed on
            // the runtime thread. Do not capture another strong program
            // reference in the worker closure: the program owns this pool,
            // and releasing the closure's last reference on a pool worker
            // would make the pool destroy and join itself.
            auto job=pool->submit_async([work,module,words,completion_wake]{
                (void)completion_wake;
                const auto worker_started=work->timing_enabled?CandidateWork::Clock::now():CandidateWork::Clock::time_point{};
                CandidateWork::CompletionTimestamp completion{*work};
                if(work->timing_enabled)
                    work->queue_wait_ms=std::chrono::duration<double,std::milli>(worker_started-work->submitted_at).count();
                CandidateWork::DurationTimer worker_total(work->timing_enabled?&work->worker_total_ms:nullptr);
                try{
                    const ComponentCandidateCancellation token{&work->cancellation_requested,
                        work.get(),&CandidateWork::plan_invalidated};
                    if(!work->prepare_source_closure_callers(token))return CheckedExecutableBodyJobRegistry::Result{};
                    {
                        CandidateWork::DurationTimer derivation(work->timing_enabled?&work->derivation_ms:nullptr);
                        work->derivation=CheckedOptimizedGeneration::prepare_derived_candidate(work->candidate_program,words,work->error,token,
                            work->candidate_memory,work->timing_enabled?&work->derivation_phases:nullptr);
                    }
                    if(token.stop_requested()){
                        work->set_error("optimized candidate cancelled");
                        return CheckedExecutableBodyJobRegistry::Result{};
                    }
                    if(!work->derivation)return CheckedExecutableBodyJobRegistry::Result{};
                    const auto candidate=work->derivation->program();
                    {
                        CandidateWork::DurationTimer closure_map(work->timing_enabled?&work->closure_map_ms:nullptr);
                        work->map=CheckedOptimizedGeneration::prepare_closure_map(
                            work->candidate_program,candidate,work->error,token,work->candidate_memory,
                            work->timing_enabled?&work->closure_map_phases:nullptr);
                    }
                    if(token.stop_requested()){
                        work->set_error("optimized candidate cancelled");
                        return CheckedExecutableBodyJobRegistry::Result{};
                    }
                    if(!work->map)return CheckedExecutableBodyJobRegistry::Result{};
                    {
                        CandidateWork::DurationTimer host_bindings(work->timing_enabled?&work->host_bindings_ms:nullptr);
                        work->host=ComponentHostExecutor::prepare_candidate_host_bindings(candidate,work->error,token,work->candidate_memory);
                    }
                    if(token.stop_requested()){
                        work->set_error("optimized candidate cancelled");
                        return CheckedExecutableBodyJobRegistry::Result{};
                    }
                    if(!work->host)return CheckedExecutableBodyJobRegistry::Result{};
                    if(!module.expired()){
                        CandidateWork::DurationTimer module_proof(work->timing_enabled?&work->module_proof_ms:nullptr);
                        work->module=CheckedOptimizedGeneration::prepare_module_proof(
                            work->candidate_program,candidate,module,work->error,work->candidate_memory);
                    }
                }catch(const ComponentCandidateMemory::LimitExceeded& failure){
                    char message[160];
                    const int length=std::snprintf(message,sizeof(message),
                        "candidate allocation budget exceeded (request=%zu reserved=%zu limit=%zu function=%u)",
                        failure.requested_bytes(),failure.reserved_bytes(),failure.limit_bytes(),
                        static_cast<unsigned>(failure.function_index()));
                    work->set_error(length>0?std::string_view(message,
                        std::min<std::size_t>(static_cast<std::size_t>(length),sizeof(message)-1)):
                        std::string_view{"candidate allocation budget exceeded"});
                }
                catch(const std::bad_alloc&){work->out_of_memory=true;}
                catch(const std::exception& exception){work->set_error(exception.what());}
                catch(...){work->set_error("candidate compiler work failed");}
                return CheckedExecutableBodyJobRegistry::Result{};
            },work->candidate_memory,CheckedComponentProgram::CompilerPool::WorkKind::Candidate,
                &CandidateCompletionWake::notify_context,completion_wake.get());
            candidate_work_=std::move(work);candidate_job_=std::move(job);return true;
        }catch(const std::bad_alloc&){
            if(!counted)candidate_retry_.submitted(epoch);
            candidate_retry_.out_of_memory(ComponentCandidateRetry::Clock::now());
            error="candidate compiler submission out of memory";return false;
        }catch(const std::exception& exception){if(!counted)candidate_retry_.submitted(epoch);error=exception.what();return false;}
        catch(...){if(!counted)candidate_retry_.submitted(epoch);error="candidate compiler submission failed";return false;}
    }
    // Polling never waits for the compiler. The scheduler commits only after
    // all proofs have been prepared and revalidated on its owner thread.
    bool poll_candidate_work(std::string& error){
        error.clear();
        if(thread_!=current_thread_id() || busy_){error="candidate polling requires its idle owner thread";return false;}
        if(!candidate_job_.valid() || !candidate_job_.ready())return false;
        bool out_of_memory=false;
        try{(void)candidate_job_.get();}catch(const std::bad_alloc&){out_of_memory=true;}
        catch(const std::exception& exception){error=exception.what();}
        catch(...){error="candidate compiler task failed";}
        auto work=std::move(candidate_work_);
        auto disposition=ComponentCostProfile::CandidateMemoryDisposition::Failed;
        struct RetireWork final {
            std::shared_ptr<CandidateWork>& work;
            ComponentCostProfile* cost_profile;
            ComponentCostProfile::CandidateMemoryDisposition& disposition;
            ~RetireWork(){
                if(!work)return;
                const auto memory=work->candidate_memory;
                work->release();
                work.reset();
                if(cost_profile && memory)
                    cost_profile->record_candidate_memory_owner_reserved_after_attempt(
                        memory->reserved_bytes(),disposition);
            }
        } retire{work,cost_profile_.get(),disposition};
        struct RecordCandidateTimings final {
            const std::shared_ptr<CandidateWork>& work;
            ComponentCostProfile* profile;
            ~RecordCandidateTimings(){
                if(!work || !profile || !work->timing_enabled)return;
                const auto record=[&](ComponentCostProfile::CandidateDuration phase,double value){
                    if(value>=0)profile->record_candidate_duration(phase,value);
                };
                record(ComponentCostProfile::CandidateDuration::QueueWait,work->queue_wait_ms);
                record(ComponentCostProfile::CandidateDuration::Derivation,work->derivation_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationSourceValidation,work->derivation_phases.source_validation_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationCapture,work->derivation_phases.capture_ms);
                record(ComponentCostProfile::CandidateDuration::CaptureTableSnapshot,work->derivation_phases.capture.table_snapshot_ms);
                record(ComponentCostProfile::CandidateDuration::CaptureDeferredBodyRelocation,
                    work->derivation_phases.capture.deferred_body_relocation_ms);
                record(ComponentCostProfile::CandidateDuration::CaptureUnitCreation,work->derivation_phases.capture.unit_creation_ms);
                record(ComponentCostProfile::CandidateDuration::CaptureUnitWireEncode,
                    work->derivation_phases.capture.unit_creation.wire_encode_ms);
                record(ComponentCostProfile::CandidateDuration::CaptureUnitOwnerValidation,
                    work->derivation_phases.capture.unit_creation.owner_validation_ms);
                record(ComponentCostProfile::CandidateDuration::CaptureRetainedCatalogValidation,
                    work->derivation_phases.capture.retained_catalog_validation_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationCanonicalLink,work->derivation_phases.canonical_link_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationCanonicalLinkOwnerSelection,
                    work->derivation_phases.canonical_link_owner_selection_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationCanonicalLinkMetadata,
                    work->derivation_phases.canonical_link_metadata_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationCanonicalLinkInitialization,
                    work->derivation_phases.canonical_link_initialization_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationCanonicalLinkRelocations,
                    work->derivation_phases.canonical_link_relocations_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationCanonicalLinkPublication,
                    work->derivation_phases.canonical_link_publication_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationCanonicalLinkClosure,
                    work->derivation_phases.canonical_link_closure_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationCanonicalLinkInitialAdmission,
                    work->derivation_phases.canonical_link_initial_admission_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationCanonicalLinkFunctionAdmission,
                    work->derivation_phases.canonical_link_function_admission_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationCanonicalLinkLinkedPublication,
                    work->derivation_phases.canonical_link_linked_publication_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationCanonicalLinkMetadataHost,
                    work->derivation_phases.canonical_link_metadata_host_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationCanonicalLinkCaptureLayout,
                    work->derivation_phases.canonical_link_capture_layout_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationCanonicalLinkBodyAdmission,
                    work->derivation_phases.canonical_link_body_admission_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationCanonicalLinkAnchorAdmission,
                    work->derivation_phases.canonical_link_anchor_admission_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationCanonicalLinkAggregateHost,
                    work->derivation_phases.canonical_link_aggregate_host_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationCanonicalLinkTypeTransfer,
                    work->derivation_phases.canonical_link_type_transfer_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationCanonicalLinkTypeTransferState,
                    work->derivation_phases.canonical_link_type_transfer_state_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationCanonicalLinkTypeTransferSetup,
                    work->derivation_phases.canonical_link_type_transfer_setup_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationCanonicalLinkTypeTransferConstraints,
                    work->derivation_phases.canonical_link_type_transfer_constraints_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationCanonicalLinkTypeTransferResolution,
                    work->derivation_phases.canonical_link_type_transfer_resolution_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationCanonicalLinkTypeTransferMaterialize,
                    work->derivation_phases.canonical_link_type_transfer_materialize_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationOptimizedRepublish,work->derivation_phases.optimized_republish_ms);
                record(ComponentCostProfile::CandidateDuration::OptimizedPublishPass,work->derivation_phases.optimized_publish_pass_ms);
                record(ComponentCostProfile::CandidateDuration::OptimizedInitialAdmission,work->derivation_phases.optimized_initial_admission_ms);
                record(ComponentCostProfile::CandidateDuration::OptimizedRewritePass,work->derivation_phases.optimized_rewrite_pass_ms);
                record(ComponentCostProfile::CandidateDuration::OptimizedRecheck,work->derivation_phases.optimized_recheck_ms);
                record(ComponentCostProfile::CandidateDuration::OptimizedRecheckMetadataHost,
                    work->derivation_phases.optimized_recheck_metadata_host_ms);
                record(ComponentCostProfile::CandidateDuration::OptimizedRecheckFunctions,
                    work->derivation_phases.optimized_recheck_functions_ms);
                record(ComponentCostProfile::CandidateDuration::OptimizedRecheckClonedRows,
                    work->derivation_phases.optimized_recheck_cloned_rows_ms);
                record(ComponentCostProfile::CandidateDuration::OptimizedRecheckRebuiltRows,
                    work->derivation_phases.optimized_recheck_rebuilt_rows_ms);
                record(ComponentCostProfile::CandidateDuration::OptimizedRecheckCaptureLayout,
                    work->derivation_phases.optimized_recheck_capture_layout_ms);
                record(ComponentCostProfile::CandidateDuration::OptimizedRecheckBodies,
                    work->derivation_phases.optimized_recheck_bodies_ms);
                record(ComponentCostProfile::CandidateDuration::OptimizedRecheckAnchors,
                    work->derivation_phases.optimized_recheck_anchors_ms);
                record(ComponentCostProfile::CandidateDuration::OptimizedRecheckAggregateHost,
                    work->derivation_phases.optimized_recheck_aggregate_host_ms);
                record(ComponentCostProfile::CandidateDuration::OptimizedRecheckTypeTransfer,
                    work->derivation_phases.optimized_recheck_type_transfer_ms);
                record(ComponentCostProfile::CandidateDuration::OptimizedMetadataRebuild,work->derivation_phases.optimized_metadata_rebuild_ms);
                record(ComponentCostProfile::CandidateDuration::OptimizedBaselineRepublish,work->derivation_phases.optimized_baseline_republish_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationFreeze,work->derivation_phases.freeze_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationBindingValidation,work->derivation_phases.binding_validation_ms);
                record(ComponentCostProfile::CandidateDuration::DerivationFinalSourceValidation,work->derivation_phases.final_source_validation_ms);
                record(ComponentCostProfile::CandidateDuration::ClosureMap,work->closure_map_ms);
                record(ComponentCostProfile::CandidateDuration::ClosureMapPlanValidation,
                    work->closure_map_phases.plan_validation_ms);
                record(ComponentCostProfile::CandidateDuration::ClosureMapBindingValidation,
                    work->closure_map_phases.binding_validation_ms);
                record(ComponentCostProfile::CandidateDuration::ClosureMapAllFunctionPlans,
                    work->closure_map_phases.candidate_closure_plans_ms);
                record(ComponentCostProfile::CandidateDuration::ClosureMapCandidateSiteAdmission,
                    work->closure_map_phases.candidate_site_admission_ms);
                record(ComponentCostProfile::CandidateDuration::ClosureMapCandidateCallerIndex,
                    work->closure_map_phases.candidate_caller_index_ms);
                record(ComponentCostProfile::CandidateDuration::ClosureMapOriginalSiteMaterialization,
                    work->closure_map_phases.original_site_materialization_ms);
                record(ComponentCostProfile::CandidateDuration::ClosureMapSourceTargetIndex,
                    work->closure_map_phases.source_target_index_ms);
                record(ComponentCostProfile::CandidateDuration::ClosureMapOwnerPinning,
                    work->closure_map_phases.owner_pinning_ms);
                record(ComponentCostProfile::CandidateDuration::ClosureMapSiteMatching,
                    work->closure_map_phases.site_matching_ms);
                record(ComponentCostProfile::CandidateDuration::HostBindings,work->host_bindings_ms);
                record(ComponentCostProfile::CandidateDuration::ModuleProof,work->module_proof_ms);
                record(ComponentCostProfile::CandidateDuration::WorkerTotal,work->worker_total_ms);
                const auto observed=CandidateWork::Clock::now();
                if(work->worker_completed_at!=CandidateWork::Clock::time_point{})
                    record(ComponentCostProfile::CandidateDuration::OwnerObservation,
                        std::chrono::duration<double,std::milli>(observed-work->worker_completed_at).count());
                record(ComponentCostProfile::CandidateDuration::EndToEnd,
                    std::chrono::duration<double,std::milli>(observed-work->submitted_at).count());
            }
        } timing{work,cost_profile_.get()};
        if(work && work->candidate_memory) {
            candidate_memory_peak_bytes_=std::max(candidate_memory_peak_bytes_,
                work->candidate_memory->budget_peak_reserved_bytes());
            if(cost_profile_)
                cost_profile_->record_candidate_memory(work->candidate_memory->budget_peak_reserved_bytes(),
                    work->candidate_memory->peak_reserved_bytes(),
                    work->candidate_memory->limit_bytes()+sizeof(ComponentCandidateMemory));
        }
        if(candidate_work_stopped_ || !work || work->cancellation_requested.load(std::memory_order_acquire)){
            disposition=ComponentCostProfile::CandidateMemoryDisposition::Cancelled;
            return false;
        }
        if(out_of_memory || work->out_of_memory){
            candidate_retry_.out_of_memory(ComponentCandidateRetry::Clock::now());
            error="candidate compiler out of memory";return false;
        }
        if(!error.empty())return false;
        if(!work->error.empty()){
            if(work->error=="optimized candidate cancelled"){
                disposition=ComponentCostProfile::CandidateMemoryDisposition::Cancelled;
                error=work->invalidation_reason();
                if (cost_profile_) {
                    const auto function = work->candidate_program->candidate_source_body_change_since(
                        work->candidate_source_body_epoch);
                    const auto names = work->candidate_program->source()->function_names();
                    if (function && *function < names.size()) {
                        const auto& name = names[*function];
                        cost_profile_->record_candidate_source_body_change(*function,
                            std::string_view{name.data(), name.size()});
                    }
                }
            }else error=work->error;
            return false;
        }
        if(!work->derivation || !work->map || !work->host || (module_ && !work->module)){
            error="candidate compiler work was incomplete";
            return false;
        }
        bool published=false;
        {
            CandidateWork::DurationTimer publication(work->timing_enabled?&work->publication_ms:nullptr);
            published=publish_optimized_candidate(work->derivation,std::move(work->map),std::move(work->module),work->host,error);
        }
        disposition=published ? ComponentCostProfile::CandidateMemoryDisposition::Published :
            ComponentCostProfile::CandidateMemoryDisposition::Failed;
        if(work->timing_enabled)
            cost_profile_->record_candidate_duration(ComponentCostProfile::CandidateDuration::Publication,work->publication_ms);
        return published;
    }
    // Service candidate work at a scheduler boundary without waiting for the
    // compiler. Checked execution remains available on every failure.
    void service_candidate_work() {
        if (thread_ != current_thread_id() || busy_ || candidate_work_stopped_ || !scheduler_ || !tiers_)
            return;
        const auto now=ComponentCandidateRetry::Clock::now();
        candidate_retry_.observe_source_body_epoch(program_->candidate_source_body_epoch(),now);
        std::string detail;
        if (candidate_job_.valid()) {
            if (!candidate_job_.ready()) return;
            const bool published = poll_candidate_work(detail);
            if (cost_profile_) cost_profile_->record_candidate_event(published
                ? ComponentCostProfile::CandidateEvent::Published : ComponentCostProfile::CandidateEvent::Failed);
            if (cost_profile_ && !published) cost_profile_->record_candidate_failure(detail);
            if (trace_) trace_(trace_context_, published ? "cpp.candidate.published" : "cpp.candidate.failed", 0.0);
            return;
        }
        if (!tiers_->optimized_generation_hot() || !scheduler_->candidate_slot_available() ||
            CandidateWork::admission.test(std::memory_order_acquire) ||
            !candidate_retry_.source_body_quiet(now) ||
            !candidate_retry_.eligible(program_->candidate_retry_epoch(), now))
            return;
        const auto submit_started=cost_profile_?std::chrono::steady_clock::now():std::chrono::steady_clock::time_point{};
        const bool submitted = start_candidate_work(detail);
        if(cost_profile_)
            cost_profile_->record_candidate_duration(ComponentCostProfile::CandidateDuration::OwnerSubmission,
                std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-submit_started).count());
        if (cost_profile_) cost_profile_->record_candidate_event(submitted
            ? ComponentCostProfile::CandidateEvent::Submitted : ComponentCostProfile::CandidateEvent::Failed);
        if (cost_profile_ && !submitted) cost_profile_->record_candidate_failure(detail);
        if (trace_) trace_(trace_context_, submitted ? "cpp.candidate.submitted" : "cpp.candidate.failed", 0.0);
    }
    // Stop and join while all program, compiler-pool and host owners remain
    // alive. Neither this function nor its caller holds a publication lock.
    void stop_candidate_work() noexcept {
        if(thread_!=current_thread_id() || busy_)std::terminate();
        candidate_work_stopped_=true;
        if(candidate_work_)candidate_work_->cancellation_requested.store(true,std::memory_order_release);
        if(candidate_job_.valid()){
            try{(void)candidate_job_.get();}catch(...){}
        }
        const auto memory=candidate_work_?candidate_work_->candidate_memory:
            std::shared_ptr<ComponentCandidateMemory>{};
        if(memory && cost_profile_)
            cost_profile_->record_candidate_memory(memory->budget_peak_reserved_bytes(),
                memory->peak_reserved_bytes(),memory->limit_bytes()+sizeof(ComponentCandidateMemory));
        if(candidate_work_)candidate_work_->release();
        candidate_work_.reset();
        if(memory && cost_profile_)
            cost_profile_->record_candidate_memory_owner_reserved_after_attempt(memory->reserved_bytes(),
                ComponentCostProfile::CandidateMemoryDisposition::ShutdownDiscarded);
    }

    // Owner-thread commit for a background-prepared candidate. This does not
    // start background derivation or change feedback thresholds; ordinary
    // product promotion must arrange those separately.
    bool publish_optimized_candidate(
        const std::shared_ptr<const CheckedOptimizedGeneration::DerivedCandidate>& derivation,
        std::shared_ptr<const CheckedOptimizedGeneration::ClosureMap> map,
        std::shared_ptr<const CheckedOptimizedGeneration::ModuleProof> module,
        const std::shared_ptr<const ComponentHostExecutor::CandidateHostProof>& host_proof,
        std::string& error){
        error.clear();
        if(thread_!=current_thread_id() || busy_ || !scheduler_ || !host_ || !derivation || !map ||
           map->original()!=program_.get() || map->candidate()!=derivation->program().get() ||
           !derivation->matches(*map)){
            error="optimized candidate requires its exact idle runtime owner";return false;
        }
        if(!host_->verify_candidate_generation_bindings(host_proof,*map,error))return false;
        if(module_ && (!module || !module_->accepts_candidate(*derivation->program(),*references_,*module,error))){
            if(error.empty())error="optimized candidate lacks the runtime module proof";return false;
        }
        try{
            auto candidate_tiers=ComponentExecutionTiers::create(derivation->program(),{},error,trace_,trace_context_);
            if(!candidate_tiers)return false;
            if(!candidate_tiers->inherit_generation_feedback(*tiers_,*map)){
                error="optimized candidate cannot inherit async continuation feedback";return false;
            }
            derivation->program()->activate_runtime_allocations();
            if(!tiers_->forward_async_continuation_feedback_to(candidate_tiers,*map)){
                error="optimized candidate cannot inherit async continuation feedback";return false;
            }
            auto candidate_operations=component_candidate_make_shared<ComponentJobOperations>(
                derivation->program()->candidate_memory_owner(),derivation->program(),context_->heap,references_,roots_);
            if(tiers_->promotion_enabled())candidate_tiers->enable_native_promotion();
            if(!scheduler_->publish_candidate(derivation,std::move(map),std::move(module),candidate_tiers,
                std::move(candidate_operations),error))return false;
            candidate_tiers->request_baseline_after_admission();
            return true;
        }catch(const std::exception& exception){error=exception.what();return false;}
        catch(...){error="optimized candidate publication failed";return false;}
    }
};

} // namespace vj::engine::cpp
