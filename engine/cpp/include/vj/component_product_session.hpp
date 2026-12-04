#pragma once

#include "vj/component_http_job_coordinator.hpp"
#include "vj/component_product_result.hpp"
#include "vj/startup_trace_event.h"
#include "vj/runtime/startup_trace_impl.hpp"
#include <chrono>
#include <exception>

namespace vj::engine::cpp {

// Product ownership for the replacement runtime. The public session facade
// remains stable for the C ABI, while execution is owned by the job runtime.
class ComponentProductSession final {
    enum class Phase { New, Ready, Faulted, Closed };
    std::shared_ptr<const CheckedComponentProgram> program_;
    std::shared_ptr<ComponentJobRuntime> runtime_;
    ComponentRuntimeGenerationOwner generations_;
    std::unique_ptr<HostLoop> http_loop_;
    std::unique_ptr<ComponentHttpJobCoordinator> http_;
    const std::thread::id thread_=std::this_thread::get_id();
    Phase phase_=Phase::New;
    bool busy_=false;
    bool initializers_done_=false;

    ComponentProductSession(std::shared_ptr<const CheckedComponentProgram> program,
        std::shared_ptr<ComponentJobRuntime> runtime)
        :program_(std::move(program)),runtime_(std::move(runtime)){}
    bool owner(std::string& error) const {
        error.clear();
        if(thread_!=std::this_thread::get_id() || busy_ || phase_==Phase::Faulted || phase_==Phase::Closed){
            error="product operation requires its idle live owner thread";return false;
        }
        return true;
    }
    static bool result_shape(const CheckedComponentProgram& program,unsigned function,
        const CheckedComponentProgram::FunctionPlan& plan,unsigned& result,std::string& error){
        if(function>=program.functions().size() || !plan.target){
            error="product submission requires an admitted executable function";return false;
        }
        const auto canonical=program.shapes()->graph().identity(plan.target->result_shape());
        if(!canonical){error="product function has no canonical result shape";return false;}
        result=*canonical;return true;
    }
    bool ensure_initializers(std::string& error){
        if(initializers_done_)return true;
        const auto initializers = program_->source()->initializers_snapshot();
        const auto initializers_started = std::chrono::steady_clock::now();
        // The initializer count is a cardinality metric, not elapsed time.
        // Keep duration fields reserved for measured milliseconds so startup
        // attribution cannot mistake the number of initializers for latency.
        vj::runtime::startup_trace_process_event("cpp.initializers.begin", 0.0);
        vj::runtime::startup_trace_process_metric(
            "cpp.initializers.count", static_cast<unsigned long long>(initializers.size()));
        const std::array<std::span<const std::uint64_t>,0> arguments{};
        for(const auto function:initializers){
            const auto initializer_started = std::chrono::steady_clock::now();
            const auto initializer_prefix = "cpp.initializer." + std::to_string(function);
            const auto initializer_begin_event = initializer_prefix + ".begin";
            vj::runtime::startup_trace_process_event(initializer_begin_event.c_str(), 0.0);
            std::optional<ComponentJobScheduler::Id> completed;
            auto terminal_failure=ComponentTaskStore::FailureKind::None;
            std::string terminal_diagnostic;
            const auto fail=[&]{
                if(error.empty())error="execution failed";
                error="initializer "+std::to_string(function)+": "+error;
                const auto failed_event=initializer_prefix+".failed";
                vj::runtime::startup_trace_process_event(failed_event.c_str(),0.0);
                return false;
            };
            auto submission=runtime_->scheduler().submit_synchronous_root(function,arguments,error,runtime_->tiers(),runtime_->operations());
            if(!submission)return fail();
            ComponentJobPump pump(*runtime_,{},[&](auto id,auto failure){
                if(id==submission->id){
                    completed=id;
                    terminal_failure=failure;
                    // The callback sees this root's diagnostic before another
                    // job or turn can overwrite the pump's error argument.
                    if(failure!=ComponentTaskStore::FailureKind::None)
                        terminal_diagnostic=error;
                }
            });
            bool pump_failed=false;
            while(!completed){
                if(!pump.pump(ComponentJobRuntime::product_quantum,error)){
                    pump_failed=true;
                    break;
                }
            }
            if(terminal_failure!=ComponentTaskStore::FailureKind::None)
                error=std::move(terminal_diagnostic);
            if(pump_failed || terminal_failure!=ComponentTaskStore::FailureKind::None)
                return fail();
            const auto initializer_elapsed = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - initializer_started).count();
            const auto initializer_complete_event = initializer_prefix + ".complete";
            vj::runtime::startup_trace_process_event(initializer_complete_event.c_str(), initializer_elapsed);
        }
        const auto initializers_elapsed = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - initializers_started).count();
        vj::runtime::startup_trace_process_event(
            "cpp.initializers.complete", initializers_elapsed);
        initializers_done_=true;
        return true;
    }
    using HttpStart = std::function<bool(ComponentHttpJobCoordinator&, unsigned, std::string&)>;
    std::optional<ComponentProductResult> drive(unsigned function, std::string& error,
        bool standalone, HttpStart start_http = {}) {
        vj::runtime::startup_trace_process_event("cpp.scheduler-drive.begin", 0.0);
        const auto plan=program_->function_plan(function,error);
        if (!plan) return {};
        if (!plan->target) { error="product submission has no admitted target"; return {}; }
        vj::runtime::startup_trace_process_event("cpp.scheduler-drive.entry-plan", 0.0);
        const auto initializers = program_->source()->initializers_snapshot();
        if(function>=program_->functions().size() || program_->functions()[function].closure_code ||
            program_->source()->function_has_parameters(function) ||
            std::find(initializers.begin(), initializers.end(), function) != initializers.end()){
            error="product submission requires an ordinary zero-argument function";return {};
        }
        unsigned result_word=0;
        if(!result_shape(*program_,function,*plan,result_word,error))return {};
        const bool asynchronous=plan->target->asynchronous();
        if (start_http && !asynchronous) {
            error = "HTTP worker requires an asynchronous product entry";
            return {};
        }
        if(asynchronous){
            const auto task_shape=program_->shapes()->graph().identity(
                plan->target->result_shape());
            if(!task_shape || program_->shapes()->graph().nodes()[*task_shape-1].kind!=IR_TYPE_TASK){
                error="product asynchronous entry has no canonical Task result (result kind="+
                    std::to_string(task_shape ? static_cast<unsigned>(program_->shapes()->graph().nodes()[*task_shape-1].kind) : 0U)+
                    ", completion="+std::to_string(plan->target->completion_shape())+")";
                phase_=Phase::Faulted;return {};
            }
            const auto& children=program_->shapes()->graph().nodes()[*task_shape-1].children;
            if(children.size()!=1){
                error="product asynchronous entry Task has no canonical completion shape";phase_=Phase::Faulted;return {};
            }
            const auto completion=program_->shapes()->graph().identity(children[0]);
            if(!completion){
                error="product asynchronous entry completion shape is not canonical";phase_=Phase::Faulted;return {};
            }
            result_word=*completion;
        }
        busy_=true;
        // Once admitted, initialization, execution and result publication are
        // one activation. Unwinding must not leave that work eligible to replay.
        struct ActivationGuard {
            bool& busy;
            Phase& phase;
            const int exceptions=std::uncaught_exceptions();
            ~ActivationGuard() noexcept {
                if(std::uncaught_exceptions()>exceptions)phase=Phase::Faulted;
                busy=false;
            }
        } guard{busy_,phase_};
        vj::runtime::startup_trace_process_event("cpp.scheduler-drive.before-initializers", 0.0);
        if(!ensure_initializers(error)){phase_=Phase::Faulted;return {};}
        vj::runtime::startup_trace_process_event("cpp.scheduler-drive.after-initializers", 0.0);
        // All products share one post-initialization execution boundary.
        // Packaged AOT code is available now; source/program compilation
        // remains feedback-driven and may promote before this root ends.
        if(runtime_->tiers())runtime_->tiers()->enable_native_promotion();
        // An authenticated AOT package must publish its complete optimized
        // catalog before an asynchronous listener becomes observable. Leaving
        // this work to the first HTTP requests makes the promotion window race
        // with ordinary traffic and creates avoidable tail-latency spikes.
        if (asynchronous && runtime_->tiers() && runtime_->tiers()->aot_package()) {
            std::string promotion_error;
            if (!runtime_->tiers()->prepare_native_optimized(promotion_error)) {
                error = promotion_error.empty()
                    ? "authenticated AOT optimized tier failed before listener startup"
                    : promotion_error;
                phase_ = Phase::Faulted;
                return {};
            }
        }
        if(asynchronous){
            if(function!=program_->source()->entry_function()){
                error="asynchronous product submission cannot bypass its admitted entry";
                phase_=Phase::Faulted;return {};
            }
            http_loop_=std::make_unique<HostLoop>();
            runtime_->attach_candidate_completion_loop(http_loop_.get());
            http_=ComponentHttpJobCoordinator::create(generations_,*http_loop_,error);
            if(!http_ || !error.empty() ||
                !(start_http ? start_http(*http_, function, error) : http_->start(function,error))){
                if(error.empty() && http_)error=http_->failure();
                if(error.empty())error="asynchronous product coordinator failed before startup";
                phase_=Phase::Faulted;return {};
            }
            if(!http_->run(error,standalone)){phase_=Phase::Faulted;return {};}
            auto completed=http_->source_result(error);
            if(!completed){phase_=Phase::Faulted;return {};}
            auto result=ComponentProductResult::admit_job(runtime_,completed->first,completed->second,error);
            phase_=result?Phase::Ready:Phase::Faulted;return result;
        }
        // A completed product result may leave unreachable managed entries in
        // the heap. Reclaim at this quiescent boundary once an ownership
        // domain's debt threshold is reached; allocation kernels still force
        // collection when capacity is exhausted before publishing a value.
        if (phase_ == Phase::Ready) {
            ComponentJobPump collector(*runtime_);
            if(!collector.collect_if_due(error)){phase_=Phase::Faulted;return {};}
            if (runtime_->tiers() && runtime_->tiers()->promotion_enabled() && runtime_->tiers()->aot_package()) {
                std::string promotion_error;
                (void)runtime_->tiers()->prepare_native_optimized(promotion_error);
            }
        }
        std::optional<ComponentJobScheduler::Id> completed_id;
        ComponentTaskStore::FailureKind terminal_failure=ComponentTaskStore::FailureKind::None;
        const std::array<std::span<const std::uint64_t>,0> arguments{};
        auto submission=runtime_->scheduler().submit_synchronous_root(
            function,arguments,error,runtime_->tiers(),runtime_->operations());
        if(!submission){phase_=Phase::Faulted;return {};}
        const auto synchronous_result = submission->synchronous_result;
        // A product root may spawn scheduler child slots for async function
        // calls. Only completion of this submission's own slot ends the
        // product drive; child terminal events merely wake the next pump turn.
        ComponentJobPump pump(*runtime_,{},[&](auto id,auto failure){
            if(id==submission->id){ completed_id=id; terminal_failure=failure; }
        });
        while(!completed_id){
            if(!pump.pump(ComponentJobRuntime::product_quantum,error)){phase_=Phase::Faulted;return {};}
        }
        if(terminal_failure!=ComponentTaskStore::FailureKind::None){
            if(error.empty() && !pump.terminal_error().empty()) error=pump.terminal_error();
            if(error.empty()) error="synchronous product root execution failed";
            phase_=Phase::Faulted;
            return {};
        }
        if (!synchronous_result) {
            error = "synchronous product lost its result container";
            phase_ = Phase::Faulted;
            return {};
        }
        const auto& words=*synchronous_result;
        auto result=ComponentProductResult::admit_job(runtime_,result_word,words,error);
        phase_=result?Phase::Ready:Phase::Faulted;return result;
    }
public:
    ComponentProductSession(const ComponentProductSession&)=delete;
    ComponentProductSession& operator=(const ComponentProductSession&)=delete;
    ~ComponentProductSession(){
        if(thread_!=std::this_thread::get_id() || busy_)std::terminate();
        runtime_->attach_candidate_completion_loop(nullptr);
    }
    static std::unique_ptr<ComponentProductSession> create(std::shared_ptr<const CheckedComponentProgram> program,
        std::uint32_t entries,std::uint32_t words,std::string& error,SqliteStorageConfig storage={},std::FILE* output=stdout,std::string_view entry_path={},
        VjCppStartupTraceEventFn trace=nullptr,void* trace_context=nullptr,bool aot=false,
        std::shared_ptr<const ComponentNativeImage> native_image={},
        std::shared_ptr<SharedHttpRateLimits> shared_rate_limits={},
        std::shared_ptr<SqliteWorkerQueue::ExecutionPool> sqlite_executor={},
        std::shared_ptr<const ComponentBaselineCode> shared_aot_base={}){
        auto runtime=ComponentJobRuntime::create(program,entries,words,error,storage,output,entry_path,trace,trace_context,aot,std::move(native_image),std::move(shared_rate_limits),std::move(sqlite_executor),std::move(shared_aot_base));
        if(!runtime)return {};
        auto session=std::unique_ptr<ComponentProductSession>(new ComponentProductSession(std::move(program),std::move(runtime)));
        ComponentRuntimeGenerationOwner::Retired retired;
        if(!session->generations_.publish(session->runtime_,retired,error))return {};
        return session;
    }
    std::optional<ComponentProductResult> execute(std::string& error,bool standalone=false,
        bool listen_on_owner=false){
        if(!owner(error))return {};
        if(phase_!=Phase::New){error="product entry has already executed";return {};}
        if (!listen_on_owner) return drive(program_->source()->entry_function(),error,standalone);
        return drive(program_->source()->entry_function(),error,standalone,
            [](ComponentHttpJobCoordinator& coordinator,unsigned function,std::string& detail) {
                return coordinator.start(function,detail,true);
            });
    }
#ifndef _WIN32
    struct HttpWorkerReady {
        std::pair<std::string, unsigned> endpoint;
        std::shared_ptr<ComponentHttpJobCoordinator::ConnectionHandoff> queue;
        HostLoop& loop;
    };
    using HttpReady = std::function<void(HttpWorkerReady)>;
    std::optional<ComponentProductResult> execute_http_worker(
        std::size_t queue_capacity, const HttpReady& ready, std::string& error) {
        if (!owner(error)) return {};
        if (phase_ != Phase::New || !queue_capacity || !ready) {
            error = "HTTP worker requires a new product session, bounded queue and readiness callback";
            return {};
        }
        return drive(program_->source()->entry_function(), error, false,
            [&](ComponentHttpJobCoordinator& coordinator, unsigned function, std::string& detail) {
                return coordinator.start_for_handoff(function, detail,
                    [this, &coordinator, queue_capacity, ready](std::string& startup_error) {
                        auto queue = coordinator.connection_handoff(queue_capacity, startup_error);
                        if (!queue) return false;
                        ready({*coordinator.handoff_endpoint(), std::move(queue), *http_loop_});
                        return true;
                    });
            });
    }
#endif
    std::optional<ComponentProductResult> submit(unsigned function,std::string& error,bool standalone=false){
        if(!owner(error))return {};
        if(phase_!=Phase::Ready){error="product submission requires a completed entry";return {};}
        if(http_){error="HTTP product submissions are served through the admitted transport";return {};}
        return drive(function,error,standalone);
    }
    bool close(std::string& error){
        error.clear();
        if(thread_!=std::this_thread::get_id() || busy_){error="product close requires its idle owner thread";return false;}
        if(phase_==Phase::Closed)return true;
        runtime_->stop_candidate_work();
        if(http_ && !http_->close(error)){phase_=Phase::Faulted;return false;}
        if(!runtime_->scheduler().shutdown(error)){phase_=Phase::Faulted;return false;}
        runtime_->attach_candidate_completion_loop(nullptr);
        http_.reset();http_loop_.reset();phase_=Phase::Closed;return true;
    }
    const std::shared_ptr<ComponentJobRuntime>& runtime() const noexcept { return runtime_; }
};
} // namespace vj::engine::cpp
