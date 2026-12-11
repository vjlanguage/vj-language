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
    void (*external_live_wakeup_)(void*) noexcept = nullptr;
    void* external_live_wakeup_context_ = nullptr;
    bool external_live_wakeup_registered_=false;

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
    bool register_external_live_wakeup(std::string& error){
        if(!http_ || !external_live_wakeup_ || external_live_wakeup_registered_)return true;
        if(!http_->set_external_live_wakeup(external_live_wakeup_,
            external_live_wakeup_context_,error))return false;
        external_live_wakeup_registered_=true;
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
        bool standalone, HttpStart start_http = {},
        std::span<ValueConstruction* const> parameters = {},bool retain_sync_failure=false,
        ComponentJobPump::InlineExternalEffect inline_external_effect={}) {
        vj::runtime::startup_trace_process_event("cpp.scheduler-drive.begin", 0.0);
        const auto plan=program_->function_plan(function,error);
        if (!plan) return {};
        if (!plan->target) { error="product submission has no admitted target"; return {}; }
        vj::runtime::startup_trace_process_event("cpp.scheduler-drive.entry-plan", 0.0);
        const auto initializers = program_->source()->initializers_snapshot();
        if(function>=program_->functions().size() || program_->functions()[function].closure_code ||
            std::find(initializers.begin(), initializers.end(), function) != initializers.end()){
            error="product submission requires an ordinary function";return {};
        }
        unsigned result_word=0;
        if(!result_shape(*program_,function,*plan,result_word,error))return {};
        const bool asynchronous=plan->target->asynchronous();
        const auto& signature=program_->shapes()->graph().nodes()[plan->target->signature()-1];
        if (signature.children.size()!=parameters.size()+1) { error="product submission argument count differs from its admitted signature"; return {}; }
        for (std::size_t i=0;i<parameters.size();++i) {
            const auto word=program_->shapes()->graph().identity(signature.children[i+1]);
            if (!parameters[i] || !word || !parameters[i]->belongs_to(*program_->shapes(),*runtime_->references(),*word,*runtime_->roots())) {
                error="product submission argument has a foreign owner or shape"; return {};
            }
        }
        if (asynchronous && !parameters.empty()) { error="asynchronous product arguments are not supported"; return {}; }
        if (start_http && !asynchronous) {
            error = "HTTP worker requires an asynchronous product entry";
            return {};
        }
        if (asynchronous && http_) {
            error = "asynchronous product submission requires an embedded ready session";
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
            if(!http_ || !error.empty() || !register_external_live_wakeup(error) ||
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
            if (!http_) {
                ComponentJobPump collector(*runtime_);
                if(!collector.collect_if_due(error)){phase_=Phase::Faulted;return {};}
            }
            if (runtime_->tiers() && runtime_->tiers()->promotion_enabled() && runtime_->tiers()->aot_package()) {
                std::string promotion_error;
                (void)runtime_->tiers()->prepare_native_optimized(promotion_error);
            }
        }
        ComponentTaskStore::FailureKind terminal_failure=ComponentTaskStore::FailureKind::None;
        std::shared_ptr<ComponentOwnedValue> terminal_value;
        std::string terminal_diagnostic;
        std::shared_ptr<std::vector<std::uint64_t>> synchronous_result;
        std::vector<std::vector<std::uint64_t>> storage(parameters.size());
        std::vector<std::span<const std::uint64_t>> arguments(parameters.size());
        for (std::size_t i=0;i<parameters.size();++i) {
            if (!parameters[i]->borrow([&](std::span<const std::uint64_t> words,std::string&) {
                storage[i].assign(words.begin(),words.end());return true;
            },error)) return {};
            arguments[i]=storage[i];
        }
        if (http_) {
            if (!http_->can_submit_embedded_synchronous_root()) {
                error="HTTP product submissions are served through the admitted transport";
                return {};
            }
            auto completed=http_->submit_embedded_synchronous_root(function,arguments,error,
                std::move(inline_external_effect));
            if(!completed){phase_=Phase::Faulted;return {};}
            terminal_failure=completed->failure;
            terminal_value=std::move(completed->failure_value);
            terminal_diagnostic=std::move(completed->diagnostic);
            synchronous_result=std::move(completed->result);
        } else {
            std::optional<ComponentJobScheduler::Id> completed_id;
            auto submission=runtime_->scheduler().submit_synchronous_root(
                function,arguments,error,runtime_->tiers(),runtime_->operations());
            if(!submission){phase_=Phase::Faulted;return {};}
            synchronous_result=submission->synchronous_result;
            ComponentJobPump pump(*runtime_,{},[&](auto id,auto failure){
                if(id==submission->id){ completed_id=id; terminal_failure=failure; }
            },nullptr,{},[&](auto id,auto failure,const auto& value){
                if(id==submission->id && failure!=ComponentTaskStore::FailureKind::None)
                    terminal_value=value;
            },std::move(inline_external_effect));
            while(!completed_id){
                const auto turn=pump.pump(ComponentJobRuntime::product_quantum,error,false,
                    nullptr,nullptr,nullptr,{}, {},submission->scope);
                if(!turn){
                    phase_=Phase::Faulted;return {};
                }
                if(!completed_id && *turn==ComponentJobPump::Turn::Waiting){
                    error="synchronous product root is waiting for external work";
                    std::string cancel_error;
                    if(!runtime_->scheduler().cancel(submission->id,cancel_error) && !cancel_error.empty())
                        error+="; cancellation failed: "+cancel_error;
                    phase_=Phase::Faulted;return {};
                }
            }
            terminal_diagnostic=pump.terminal_error();
        }
        if(terminal_failure!=ComponentTaskStore::FailureKind::None){
            if(retain_sync_failure && terminal_value){
                const auto type_word=terminal_value->type_word();
                if(type_word && type_word<=runtime_->heap()->shapes()->layouts().size() &&
                    runtime_->heap()->shapes()->layouts()[type_word-1].resource_kind==
                        static_cast<std::uint32_t>(VJCompilerHostType::NodeValue)){
                    auto failure=ComponentProductResult::admit_failure(runtime_,terminal_value,error);
                    phase_=failure?Phase::Ready:Phase::Faulted;
                    return failure;
                }
            }
            if(error.empty() && !terminal_diagnostic.empty()) error=std::move(terminal_diagnostic);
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
    bool set_external_live_wakeup(void (*wakeup)(void*) noexcept,void* context,
        std::string& error){
        if(!owner(error))return false;
        if((phase_!=Phase::New && phase_!=Phase::Ready) || external_live_wakeup_ ||
            !wakeup || !context || (http_ && http_->state()!=ComponentHttpJobCoordinator::State::New)){
            error="external live wakeup must be registered before its HTTP coordinator starts";
            return false;
        }
        external_live_wakeup_=wakeup;
        external_live_wakeup_context_=context;
        if(register_external_live_wakeup(error))return true;
        external_live_wakeup_=nullptr;
        external_live_wakeup_context_=nullptr;
        return false;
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
        unsigned port;
        std::function<void()> request_drain;
    };
    using HttpReady = std::function<void(HttpWorkerReady)>;
    std::optional<ComponentProductResult> execute_http_worker(
        const HttpReady& ready, std::string& error,
        std::shared_ptr<HttpWorkerListenerBinding> listener_binding,std::size_t worker_index=0) {
        if (!owner(error)) return {};
        if (phase_ != Phase::New || !ready) {
            error = "HTTP worker requires a new product session and readiness callback";
            return {};
        }
        return drive(program_->source()->entry_function(), error, false,
            [&](ComponentHttpJobCoordinator& coordinator, unsigned function, std::string& detail) {
                return coordinator.start(function, detail, true, true, std::move(listener_binding),
                    [&](unsigned port) {
                        ready({port, [&coordinator] { coordinator.request_worker_drain(); }});
                    },worker_index);
            });
    }
#endif
    std::optional<ComponentProductResult> submit(unsigned function,std::string& error,bool standalone=false){
        if(!owner(error))return {};
        if(phase_!=Phase::Ready){error="product submission requires a completed entry";return {};}
        if(http_ && !http_->can_submit_embedded_synchronous_root()){
            error="HTTP product submissions are served through the admitted transport";return {};
        }
        return drive(function,error,standalone);
    }
    std::optional<ComponentProductResult> submit_with_inline_external_effect(unsigned function,
        ComponentJobPump::InlineExternalEffect inline_external_effect,std::string& error){
        if(!owner(error))return {};
        if(phase_!=Phase::Ready){error="product submission requires a completed entry";return {};}
        if(http_ && !http_->can_submit_embedded_synchronous_root()){
            error="HTTP product submissions are served through the admitted transport";return {};
        }
        return drive(function,error,false,{},std::span<ValueConstruction* const>{},true,
            std::move(inline_external_effect));
    }
    std::optional<ComponentProductResult> submit(unsigned function,
        std::span<ValueConstruction* const> parameters,std::string& error){
        if(!owner(error))return {};
        if(phase_!=Phase::Ready){error="product submission requires a completed entry";return {};}
        if(http_ && !http_->can_submit_embedded_synchronous_root()){
            error="HTTP product submissions are served through the admitted transport";return {};
        }
        return drive(function,error,false,{},parameters,true);
    }
    std::unique_ptr<ValueConstruction> argument_from_result(
        const ComponentProductResult& result,std::string& error){
        if(!owner(error))return {};
        if(phase_!=Phase::Ready || (http_ && !http_->can_submit_embedded_synchronous_root())){
            error="product result argument requires an embedded ready session";return {};
        }
        if(!result.valid(error))return {};
        if(result.job_runtime_.get()!=runtime_.get() || result.type()->kind==IR_TYPE_VOID){
            error="product result argument requires a retained value from the same session";return {};
        }
        auto argument=ValueConstruction::create(program_->shapes(),runtime_->roots(),result.type_word_,error);
        if(!argument || !argument->write({},result.job_words_,error))return {};
        return argument;
    }
    std::optional<bool> function_is_async(unsigned function,std::string& error) const {
        if(!owner(error))return {};
        if(phase_!=Phase::Ready || (http_ && !http_->can_submit_embedded_synchronous_root())){
            error="function inspection requires an embedded ready session";return {};
        }
        const auto plan=program_->function_plan(function,error);
        if(!plan)return {};
        if(!plan->target){error="function inspection requires an admitted executable function";return {};}
        return plan->target->asynchronous();
    }
    bool prepare_embedded(std::string& error){
        if(!owner(error))return false;
        if(phase_!=Phase::New){error="embedded product preparation requires a new session";return false;}
        busy_=true;
        struct Guard{
            bool& busy;Phase& phase;bool committed=false;
            const int exceptions=std::uncaught_exceptions();
            ~Guard(){if(!committed || std::uncaught_exceptions()>exceptions)phase=Phase::Faulted;busy=false;}
        } guard{busy_,phase_};
        if(!ensure_initializers(error)){phase_=Phase::Faulted;return false;}
        if(runtime_->tiers())runtime_->tiers()->enable_native_promotion();
        if(runtime_->tiers() && runtime_->tiers()->aot_package()){
            std::string promotion_error;
            if(!runtime_->tiers()->prepare_native_optimized(promotion_error)){
                error=promotion_error.empty()?"authenticated AOT optimized tier failed before embedded execution":promotion_error;
                phase_=Phase::Faulted;return false;
            }
        }
        phase_=Phase::Ready;
        guard.committed=true;
        return true;
    }
    bool prepare_embedded_http(const ComponentProductResult& handler,std::string& error){
        if(!owner(error) || (phase_!=Phase::New && phase_!=Phase::Ready)){
            if(error.empty())error="embedded HTTP preparation requires a new or ready product session";
            return false;
        }
        if(handler.job_runtime_.get()!=runtime_.get() || handler.failed() ||
            !handler.type() || handler.type()->kind!=IR_TYPE_FUNCTION){
            error="embedded HTTP handler must be a successful function result from this product session";
            return false;
        }
        const auto words=handler.words(error);
        if(!error.empty() || words.size()!=1){
            if(error.empty())error="embedded HTTP handler function must contain one canonical word";
            return false;
        }
        const VjValue callable{VJ_VALUE_FUNCTION_ID,runtime_->references()->value_arena,words[0]};
        const auto signature=handler.type_word();
        if(http_)
            return http_->prepare_external_live_handler(callable,signature,error);
        if(phase_==Phase::New && !prepare_embedded(error))return false;
        http_loop_=std::make_unique<HostLoop>();
        runtime_->attach_candidate_completion_loop(http_loop_.get());
        try{
            http_=std::make_unique<ComponentHttpJobCoordinator>(*runtime_,*http_loop_,error);
        }catch(const std::exception& exception){error=exception.what();}
        catch(...){error="embedded HTTP coordinator construction failed";}
        if(!http_ || !error.empty() || !register_external_live_wakeup(error) ||
            !http_->prepare_external_live_handler(callable,signature,error)){
            if(error.empty())error="embedded HTTP coordinator rejected its live handler";
            phase_=Phase::Faulted;
            return false;
        }
        return true;
    }
    std::optional<std::uint64_t> admit_external_live_request(HttpRequestValueInput input,
        std::shared_ptr<HttpTransportRequestBodyStream> body_stream,
        std::shared_ptr<ComponentHttpLiveResponseExchange> response,std::string& error){
        return admit_external_live_request(std::move(input),std::move(body_stream),
            std::move(response),nullptr,error);
    }
    std::optional<std::uint64_t> admit_external_live_request(HttpRequestValueInput input,
        std::shared_ptr<HttpTransportRequestBodyStream> body_stream,
        std::shared_ptr<ComponentHttpLiveResponseExchange> response,
        const ComponentProductResult* selected_handler,std::string& error){
        if(!owner(error) || phase_!=Phase::Ready || !http_){
            if(error.empty())error="external live request requires a prepared HTTP product session";
            return {};
        }
        std::optional<std::pair<VjValue,std::uint32_t>> selected_callable;
        if (selected_handler) {
            if (selected_handler->job_runtime_.get()!=runtime_.get() || selected_handler->failed() ||
                !selected_handler->type() || selected_handler->type()->kind!=IR_TYPE_FUNCTION) {
                error="selected external live handler must be a successful same-session function result";
                return {};
            }
            const auto words=selected_handler->words(error);
            if(!error.empty() || words.size()!=1){
                if(error.empty())error="selected external live handler must contain one canonical function word";
                return {};
            }
            selected_callable.emplace(VjValue{VJ_VALUE_FUNCTION_ID,
                runtime_->references()->value_arena,words[0]},selected_handler->type_word());
        }
        return http_->admit_external_live_request(std::move(input),std::move(body_stream),
            std::move(response),std::move(selected_callable),error);
    }
    std::optional<ComponentProductResult> begin_async(unsigned function,
        std::span<ValueConstruction* const> parameters,std::string& error){
        if(!owner(error))return {};
        if(phase_!=Phase::Ready || http_){
            error="asynchronous product submission requires an embedded ready session";return {};
        }
        const auto plan=program_->function_plan(function,error);
        if(!plan)return {};
        const auto initializers=program_->source()->initializers_snapshot();
        if(!plan->target || function>=program_->functions().size() ||
            program_->functions()[function].closure_code ||
            std::find(initializers.begin(),initializers.end(),function)!=initializers.end()){
            error="asynchronous product submission requires an admitted ordinary function";return {};
        }
        if(!plan->target->asynchronous()){
            error="asynchronous product submission requires an async function";return {};
        }
        const auto signature=plan->target->signature();
        if(!signature || signature>program_->shapes()->graph().nodes().size() ||
            program_->shapes()->graph().nodes()[signature-1].kind!=IR_TYPE_FUNCTION){
            error="asynchronous product signature is not canonical";return {};
        }
        const auto& parameters_shape=program_->shapes()->graph().nodes()[signature-1].children;
        if(parameters_shape.size()!=parameters.size()+1){
            error="product submission argument count differs from its admitted signature";return {};
        }
        for(std::size_t i=0;i<parameters.size();++i){
            const auto word=program_->shapes()->graph().identity(parameters_shape[i+1]);
            if(!parameters[i] || !word || !parameters[i]->belongs_to(
                *program_->shapes(),*runtime_->references(),*word,*runtime_->roots())){
                error="product submission argument has a foreign owner or shape";return {};
            }
        }
        const auto task_shape=program_->shapes()->graph().identity(plan->target->result_shape());
        if(!task_shape || program_->shapes()->graph().nodes()[*task_shape-1].kind!=IR_TYPE_TASK ||
            program_->shapes()->graph().nodes()[*task_shape-1].children.size()!=1){
            error="asynchronous product function has no canonical Task result";return {};
        }
        std::vector<std::vector<std::uint64_t>> storage(parameters.size());
        std::vector<std::span<const std::uint64_t>> arguments(parameters.size());
        for(std::size_t i=0;i<parameters.size();++i){
            if(!parameters[i]->borrow([&](std::span<const std::uint64_t> words,std::string&){
                storage[i].assign(words.begin(),words.end());return true;
            },error))return {};
            arguments[i]=storage[i];
        }
        struct SubmissionGuard{
            Phase& phase;bool published=false;
            const int exceptions=std::uncaught_exceptions();
            ~SubmissionGuard(){if(!published || std::uncaught_exceptions()>exceptions)phase=Phase::Faulted;}
        } guard{phase_};
        const auto submitted=runtime_->scheduler().submit_root(
            function,arguments,error,runtime_->tiers(),runtime_->operations());
        if(!submitted)return {};
        const std::array<std::uint64_t,1> task_word{submitted->task.payload};
        auto retained=ComponentProductResult::admit_job(runtime_,*task_shape,task_word,error);
        if(!retained)return {};
        guard.published=true;
        return retained;
    }
    std::optional<ComponentJobPump::Turn> pump_async(std::uint64_t quantum,std::string& error,
        ComponentJobPump::ExternalEffect external_effect={}){
        if(!owner(error))return {};
        if(phase_!=Phase::Ready){error="embedded pump requires a ready session";return {};}
        if(http_){
            auto turn=http_->pump_embedded(quantum,std::move(external_effect),error);
            if(!turn)phase_=Phase::Faulted;
            return turn;
        }
        busy_=true;
        struct Guard{bool& busy;~Guard(){busy=false;}} guard{busy_};
        ComponentJobPump pump(*runtime_,{},{},nullptr,std::move(external_effect));
        auto turn=pump.pump(quantum,error);
        if(!turn)phase_=Phase::Faulted;
        return turn;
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
