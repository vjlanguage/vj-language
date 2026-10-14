#pragma once

#include "vj/component_aggregate_executor.hpp"
#include "vj/component_host_executor.hpp"
#include "vj/component_execution_tiers.hpp"
#include "vj/component_job_operations.hpp"
#include "vj/component_job_scheduler.hpp"
#include "vj/component_cost_profile.hpp"
#include "vj/startup_trace_event.h"
#include <chrono>
#include <cstdlib>
#include <string_view>

namespace vj::engine::cpp {

// One owner domain for the replacement product runtime.  The domain contains
// only typed scheduler-era state; it deliberately does not expose an
// activation, callback event, or legacy execution session.
class ComponentJobRuntime final {
    static ComponentExecutionTiers::PromotionPolicy promotion_policy_from_environment() noexcept {
        const char* value = std::getenv("VJ_COMPONENT_TIER_POLICY");
        if (!value || !*value || std::string_view(value) == "full")
            return ComponentExecutionTiers::PromotionPolicy::Full;
        if (std::string_view(value) == "typed-slot")
            return ComponentExecutionTiers::PromotionPolicy::TypedSlot;
        if (std::string_view(value) == "native-baseline")
            return ComponentExecutionTiers::PromotionPolicy::NativeBaseline;
        if (std::string_view(value) == "tiered-jit")
            return ComponentExecutionTiers::PromotionPolicy::TieredJit;
        if (std::string_view(value) == "trace")
            return ComponentExecutionTiers::PromotionPolicy::TraceSpecialized;
        return ComponentExecutionTiers::PromotionPolicy::Full;
    }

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

        static bool validate(void* opaque,const CheckedValueLayouts& shapes,
            std::uint32_t shape,VjValue value,std::string& error) {
            const auto& self=*static_cast<Context*>(opaque);
            if(!self.program || self.program->shapes().get()!=&shapes){
                error="job runtime reference has a foreign checked shape owner";
                return false;
            }
            const auto kind=shapes.graph().nodes()[shape].kind;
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
    const std::thread::id thread_=std::this_thread::get_id();
    bool busy_=false;

    ComponentJobRuntime()=default;

public:
    // Product execution uses a generous instruction quantum so ordinary
    // synchronous work runs in one turn, while callers and scheduler tests
    // may still pass a smaller explicit quantum when they need fairness or
    // deterministic suspension coverage.
    static constexpr std::uint64_t product_quantum = 4096;
    ComponentJobRuntime(const ComponentJobRuntime&)=delete;
    ComponentJobRuntime& operator=(const ComponentJobRuntime&)=delete;
    ~ComponentJobRuntime(){
        if(thread_!=std::this_thread::get_id() || busy_)std::terminate();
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
            heap->arena_id(),runtime->tasks_->arena_id(),runtime->context_,Context::validate});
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
        runtime->tiers_=ComponentExecutionTiers::create(runtime->program_,std::move(packaged_code),error,trace,trace_context,aot,
            promotion_policy_from_environment());
        if(!runtime->tiers_)return {};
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
                profile->bind(runtime->program_->source()->function_names());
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
};

} // namespace vj::engine::cpp
