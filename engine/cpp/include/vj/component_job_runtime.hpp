#pragma once

#include "vj/component_aggregate_executor.hpp"
#include "vj/component_host_executor.hpp"
#include "vj/component_execution_tiers.hpp"
#include "vj/component_job_operations.hpp"
#include "vj/component_job_scheduler.hpp"
#include "vj/component_cost_profile.hpp"
#include "vj/component_candidate_retry.hpp"
#include "vj/component_candidate_memory.hpp"
#include "vj/startup_trace_event.h"
#include <chrono>
#include <string_view>

namespace vj::engine::cpp {

// One owner domain for the replacement product runtime.  The domain contains
// only typed scheduler-era state; it deliberately does not expose an
// activation, callback event, or legacy execution session.
class ComponentJobRuntime final {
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
    std::unique_ptr<ComponentHostExecutor> host_;
    std::unique_ptr<ComponentJobScheduler> scheduler_;
    std::unique_ptr<ComponentCostProfile> cost_profile_;
    struct CandidateWork final {
        inline static std::atomic_flag admission=ATOMIC_FLAG_INIT;
        bool admitted=false;
        bool out_of_memory=false;
        std::shared_ptr<ComponentCandidateMemory> candidate_memory;
        std::stop_source cancellation;
        std::shared_ptr<const CheckedOptimizedGeneration::DerivedCandidate> derivation;
        std::shared_ptr<const CheckedOptimizedGeneration::ClosureMap> map;
        std::shared_ptr<const CheckedOptimizedGeneration::ModuleProof> module;
        std::shared_ptr<const ComponentHostExecutor::CandidateHostProof> host;
        std::string error;
        void release() noexcept {
            derivation.reset();map.reset();module.reset();host.reset();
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
    const std::thread::id thread_=std::this_thread::get_id();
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
    ComponentJobRuntime(const ComponentJobRuntime&)=delete;
    ComponentJobRuntime& operator=(const ComponentJobRuntime&)=delete;
    ~ComponentJobRuntime(){
        if(thread_!=std::this_thread::get_id() || busy_)std::terminate();
        stop_candidate_work();
        if(host_){std::string error;if(!host_->close_native(error))std::terminate();}
    }

    static std::shared_ptr<ComponentJobRuntime> create(
        std::shared_ptr<const CheckedComponentProgram> program,
        std::uint32_t entries,std::uint32_t words,std::string& error,
        SqliteStorageConfig storage={},std::FILE* output=stdout,
        std::string_view entry_path={},
        VjCppStartupTraceEventFn trace=nullptr, void* trace_context=nullptr,
        bool aot=false, std::shared_ptr<const ComponentNativeImage> native_image={}) {
        error.clear();
        if(!program || !program->source()->product_entry_admitted() || !entries || !words || !output ||
            !sqlite_storage_policy(storage.profile) || storage.busy_timeout_milliseconds<0){
            error="job runtime requires admitted product code, positive capacities and valid storage";
            return {};
        }
        auto runtime=std::shared_ptr<ComponentJobRuntime>(new ComponentJobRuntime);
        runtime->program_=std::move(program);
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
                aot ? "cpp.component-runtime.aot" : "cpp.component-runtime.native-image");
            if (native_image) {
                packaged_code = ComponentBaselineCode::load_image(
                    runtime->program_,*native_image,error,trace,trace_context);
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
                runtime->tasks_,std::move(capabilities),storage,output,entry_path);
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

    // Start only from checked hot feedback. This explicit owner API is not
    // called by ordinary execution until allocation-accounted bounds and
    // shutdown integration are qualified.
    bool start_candidate_work(std::string& error){
        error.clear();
        const auto epoch=program_->candidate_retry_epoch();
        if(thread_!=std::this_thread::get_id() || busy_ || candidate_work_stopped_ ||
           !candidate_retry_.eligible(epoch,ComponentCandidateRetry::Clock::now()) || candidate_job_.valid() ||
           !scheduler_ || !scheduler_->candidate_slot_available() || !tiers_ || !tiers_->optimized_generation_hot() ||
           CheckedComponentProgram::CompilerPool::on_compiler_worker()){
            error="candidate work requires an idle hot runtime owner";return false;
        }
        bool counted=false;
        try{
            auto work=std::make_shared<CandidateWork>();
            if(CandidateWork::admission.test_and_set(std::memory_order_acq_rel)){
                error="candidate compiler capacity is busy";return false;
            }
            work->admitted=true;
            candidate_retry_.submitted(epoch);counted=true;
            work->candidate_memory=std::make_shared<ComponentCandidateMemory>(64U*1024U*1024U);
            auto* pool=program_->compiler_pool();
            if(!pool){error="candidate work has no compiler worker";return false;}
            auto program=program_;
            std::weak_ptr<const void> module=module_;
            const auto words=frame_word_limit_;
            auto job=pool->submit_async([work,program,module,words]{
                try{
                    const auto token=work->cancellation.get_token();
                    work->derivation=CheckedOptimizedGeneration::prepare_derived_candidate(program,words,work->error,token,work->candidate_memory);
                    if(!work->derivation || token.stop_requested())return CheckedExecutableBodyJobRegistry::Result{};
                    const auto candidate=work->derivation->program();
                    work->map=CheckedOptimizedGeneration::prepare_closure_map(program,candidate,work->error,token,work->candidate_memory);
                    if(!work->map || token.stop_requested())return CheckedExecutableBodyJobRegistry::Result{};
                    work->host=ComponentHostExecutor::prepare_candidate_host_bindings(candidate,work->error,token,work->candidate_memory);
                    if(!work->host || token.stop_requested())return CheckedExecutableBodyJobRegistry::Result{};
                    if(!module.expired())work->module=CheckedOptimizedGeneration::prepare_module_proof(
                        program,candidate,module,work->error,work->candidate_memory);
                }catch(const ComponentCandidateMemory::LimitExceeded&){work->error="candidate allocation budget exceeded";}
                catch(const std::bad_alloc&){work->out_of_memory=true;}
                catch(const std::exception& exception){work->error=exception.what();}
                catch(...){work->error="candidate compiler work failed";}
                return CheckedExecutableBodyJobRegistry::Result{};
            });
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
        if(thread_!=std::this_thread::get_id() || busy_){error="candidate polling requires its idle owner thread";return false;}
        if(!candidate_job_.valid() || !candidate_job_.ready())return false;
        bool out_of_memory=false;
        try{(void)candidate_job_.get();}catch(const std::bad_alloc&){out_of_memory=true;}
        catch(const std::exception& exception){error=exception.what();}
        catch(...){error="candidate compiler task failed";}
        auto work=std::move(candidate_work_);
        struct RetireWork final {
            std::shared_ptr<CandidateWork>& work;
            ~RetireWork(){if(work)work->release();}
        } retire{work};
        if(candidate_work_stopped_ || !work || work->cancellation.stop_requested())return false;
        if(out_of_memory || work->out_of_memory){
            candidate_retry_.out_of_memory(ComponentCandidateRetry::Clock::now());
            error="candidate compiler out of memory";return false;
        }
        if(!error.empty())return false;
        if(!work->error.empty()){error=work->error;return false;}
        if(!work->derivation || !work->map || !work->host || (module_ && !work->module)){
            error="candidate compiler work was incomplete";
            return false;
        }
        return publish_optimized_candidate(work->derivation,std::move(work->map),std::move(work->module),work->host,error);
    }
    // Stop and join while all program, compiler-pool and host owners remain
    // alive. Neither this function nor its caller holds a publication lock.
    void stop_candidate_work() noexcept {
        if(thread_!=std::this_thread::get_id() || busy_)std::terminate();
        candidate_work_stopped_=true;
        if(candidate_work_)(void)candidate_work_->cancellation.request_stop();
        if(candidate_job_.valid()){
            try{(void)candidate_job_.get();}catch(...){}
        }
        if(candidate_work_)candidate_work_->release();
        candidate_work_.reset();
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
        if(thread_!=std::this_thread::get_id() || busy_ || !scheduler_ || !host_ || !derivation || !map ||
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
            auto candidate_operations=std::make_shared<ComponentJobOperations>(derivation->program(),context_->heap,references_,roots_);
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
