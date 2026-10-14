#pragma once

#include "vj/component_http_job_coordinator.hpp"
#include "vj/component_product_result.hpp"
#include "vj/startup_trace_event.h"
#include "vj/runtime/startup_trace_impl.hpp"
#include <chrono>
#include <csignal>

namespace vj::engine::cpp {

// Product ownership for the replacement runtime. The public session facade
// remains stable for the C ABI, while execution is owned by the job runtime.
class ComponentProductSession final {
    inline static volatile std::sig_atomic_t product_shutdown_requested_=0;
    static void receive_product_shutdown(int) noexcept { product_shutdown_requested_=1; }
    class ProductWake final : public NativeCompletionWake {
        HostLoop* loop_;
    public:
        explicit ProductWake(HostLoop& loop):loop_(&loop){}
        void notify() noexcept override { loop_->wake(); }
    };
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
        unsigned& result,std::string& error){
        if (!program.ensure_function_plan(function,error)) return false;
        if(function>=program.functions().size() || !program.functions()[function].executable->target){
            error="product submission requires an admitted executable function";return false;
        }
        const auto canonical=program.shapes()->graph().identity(program.functions()[function].executable->target->result_shape());
        if(!canonical){error="product function has no canonical result shape";return false;}
        result=*canonical;return true;
    }
    static bool function_has_http_effect(const CheckedComponentProgram& program,unsigned function,
        std::vector<std::uint8_t>& visited) {
        if (function >= program.functions().size() || visited[function]) return false;
        visited[function] = 1;
        const auto body_owner=program.executable_body(function);
        if(!body_owner)return false;
        for (const auto& instruction : body_owner->instructions) {
            if ((instruction.opcode == VJ_CPP_OPCODE_CALL_HOST ||
                 instruction.opcode == VJ_CPP_OPCODE_HOST_FUNCTION_ID) &&
                instruction.host_module_index == vj_http_host_module &&
                instruction.host_function_ordinal == static_cast<unsigned>(VJCompilerHostIdentity::HttpServe))
                return true;
            if (instruction.opcode == VJ_CPP_OPCODE_CALL_DIRECT &&
                instruction.target_function < program.functions().size() &&
                function_has_http_effect(program, instruction.target_function, visited))
                return true;
            if (instruction.opcode == VJ_CPP_OPCODE_CALL_INDIRECT) {
                if (instruction.target_function < program.functions().size() &&
                    function_has_http_effect(program, instruction.target_function, visited))
                    return true;
                // An unresolved indirect edge can target an admitted HTTP
                // handler. Keep the product on the coordinator path until
                // the runtime has resolved the callable identity; sending it
                // through an effect-free pump would reject a valid HTTP
                // boundary before the coordinator can observe it.
                return true;
            }
        }
        return false;
    }
    static bool entry_has_http_effect(const CheckedComponentProgram& program,unsigned function) {
        // An asynchronous product entry owns a persistent activation. Its
        // admitted callable graph may resolve route handlers through runtime
        // function values after submission, so a static direct-edge walk
        // cannot soundly prove that HTTP is absent. Keep the coordinator as
        // the owner for every async product; it also handles async entries
        // that finish without opening a listener.
        if (function < program.functions().size() && program.functions()[function].executable &&
            program.functions()[function].executable->target &&
            program.functions()[function].executable->target->asynchronous()) return true;
        std::vector<std::uint8_t> visited(program.functions().size(), 0);
        return function_has_http_effect(program, function, visited);
    }
    bool ensure_initializers(std::string& error){
        if(initializers_done_)return true;
        const auto initializers = program_->source()->initializers_snapshot();
        const auto initializers_started = std::chrono::steady_clock::now();
        vj::runtime::startup_trace_process_event(
            "cpp.initializers.begin", static_cast<double>(initializers.size()));
        const std::array<std::span<const std::uint64_t>,0> arguments{};
        for(const auto function:initializers){
            const auto initializer_started = std::chrono::steady_clock::now();
            const auto initializer_prefix = "cpp.initializer." + std::to_string(function);
            const auto initializer_begin_event = initializer_prefix + ".begin";
            vj::runtime::startup_trace_process_event(initializer_begin_event.c_str(), 0.0);
            std::optional<ComponentJobScheduler::Id> completed;
            auto submission=runtime_->scheduler().submit_synchronous_root(function,arguments,error,runtime_->tiers(),runtime_->operations());
            if(!submission){
                const auto initializer_failed_event = initializer_prefix + ".failed";
                vj::runtime::startup_trace_process_event(initializer_failed_event.c_str(), 0.0);
                return false;
            }
            ComponentJobPump pump(*runtime_,{},[&](auto id,auto){completed=id;});
            while(!completed)if(!pump.pump(ComponentJobRuntime::product_quantum,error)){
                error = "initializer " + std::to_string(function) + ": " + error;
                const auto initializer_failed_event = initializer_prefix + ".failed";
                vj::runtime::startup_trace_process_event(initializer_failed_event.c_str(), 0.0);
                return false;
            }
            const auto initializer_elapsed = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - initializer_started).count();
            const auto initializer_complete_event = initializer_prefix + ".complete";
            vj::runtime::startup_trace_process_event(initializer_complete_event.c_str(), initializer_elapsed);
        }
        const auto initializers_elapsed = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - initializers_started).count();
        vj::runtime::startup_trace_process_event(
            "cpp.initializers.complete", initializers_elapsed);
        initializers_done_=true;return true;
    }
    std::optional<ComponentProductResult> drive(unsigned function,std::string& error,bool standalone){
        vj::runtime::startup_trace_process_event("cpp.scheduler-drive.begin", 0.0);
        if (!program_->ensure_function_plan(function,error)) return {};
        vj::runtime::startup_trace_process_event("cpp.scheduler-drive.entry-plan", 0.0);
        const auto initializers = program_->source()->initializers_snapshot();
        if(function>=program_->functions().size() || program_->functions()[function].closure_code ||
            program_->source()->function_has_parameters(function) ||
            std::find(initializers.begin(), initializers.end(), function) != initializers.end()){
            error="product submission requires an ordinary zero-argument function";return {};
        }
        unsigned result_word=0;
        if(!result_shape(*program_,function,result_word,error))return {};
        const bool asynchronous=program_->functions()[function].executable->target->asynchronous();
        if(asynchronous && entry_has_http_effect(*program_, function)){
            const auto task_shape=program_->shapes()->graph().identity(
                program_->functions()[function].executable->target->result_shape());
            if(!task_shape || program_->shapes()->graph().nodes()[*task_shape-1].kind!=IR_TYPE_TASK){
                error="product asynchronous entry has no canonical Task result (result kind="+
                    std::to_string(task_shape ? static_cast<unsigned>(program_->shapes()->graph().nodes()[*task_shape-1].kind) : 0U)+
                    ", completion="+std::to_string(program_->functions()[function].executable->target->completion_shape())+")";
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
        busy_=true;struct Guard{bool& busy;~Guard(){busy=false;}} guard{busy_};
        vj::runtime::startup_trace_process_event("cpp.scheduler-drive.before-initializers", 0.0);
        if(!ensure_initializers(error)){phase_=Phase::Faulted;return {};}
        vj::runtime::startup_trace_process_event("cpp.scheduler-drive.after-initializers", 0.0);
        if(asynchronous && entry_has_http_effect(*program_, function)){
            if(function!=program_->source()->entry_function()){
                error="asynchronous product submission cannot bypass its admitted entry";
                phase_=Phase::Faulted;return {};
            }
            http_loop_=std::make_unique<HostLoop>();
            http_=ComponentHttpJobCoordinator::create(generations_,*http_loop_,error);
            if(!http_ || !error.empty() || !http_->start(function,error)){
                if(error.empty())error=http_->failure();
                if(error.empty())error="asynchronous product coordinator failed before startup";
                phase_=Phase::Faulted;return {};
            }
            if(!http_->run(error,standalone)){phase_=Phase::Faulted;return {};}
            auto completed=http_->source_result(error);
            if(!completed){phase_=Phase::Faulted;return {};}
            auto result=ComponentProductResult::admit_job(runtime_,completed->first,completed->second,error);
            phase_=result?Phase::Ready:Phase::Faulted;return result;
        }
        // A completed product result may retain only its published value, but
        // the previous activation can still have left unreachable managed
        // entries in the heap. Reclaim at this quiescent boundary before
        // constructing the next activation, when no current frame needs to
        // remain rooted.
        if (phase_ == Phase::Ready) {
            ComponentJobPump collector(*runtime_);
            if(!collector.collect_now(error)){phase_=Phase::Faulted;return {};}
            if (runtime_->tiers() && runtime_->tiers()->promotion_enabled() && runtime_->tiers()->aot_package()) {
                std::string promotion_error;
                (void)runtime_->tiers()->prepare_native_optimized(promotion_error);
            }
        }
        std::optional<ComponentJobScheduler::Id> completed_id;
        ComponentTaskStore::FailureKind terminal_failure=ComponentTaskStore::FailureKind::None;
        const std::array<std::span<const std::uint64_t>,0> arguments{};
        auto submission=asynchronous
            ? runtime_->scheduler().submit_root(function,arguments,error,runtime_->tiers(),runtime_->operations())
            : runtime_->scheduler().submit_synchronous_root(function,arguments,error,runtime_->tiers(),runtime_->operations());
        if(!submission){phase_=Phase::Faulted;return {};}
        const auto synchronous_result = submission->synchronous_result;
        // A product root may spawn scheduler child slots for async function
        // calls. Only completion of this submission's own slot ends the
        // product drive; child terminal events merely wake the next pump turn.
        ComponentJobPump pump(*runtime_,{},[&](auto id,auto failure){
            if(id==submission->id){ completed_id=id; terminal_failure=failure; }
        });
        if (asynchronous && standalone) {
            // Ordinary async products (workers, migrations and other CLI
            // services) need the same host ownership contract as HTTP. The
            // previous path had no signal owner and consequently died with
            // SIGTERM/143 instead of cancelling its root and closing cleanly.
            HostLoop loop;
            auto wake=std::make_shared<ProductWake>(loop);
            if(!runtime_->host().set_native_wakeup(wake,error)){phase_=Phase::Faulted;return {};}
            int source_key=0;
            bool shutdown_requested=false, cancellation_applied=false;
            bool loop_failed=false;
            bool work_released=false;
            std::string loop_error;
            // Generated startup code may install a process handler during its
            // first scheduler turn. Install the component owner after that
            // turn and refresh it before each later turn; long-lived workers
            // must cancel through the scheduler instead of exiting by signal.
                if(!pump.pump(ComponentJobRuntime::product_quantum,error)){phase_=Phase::Faulted;return {};}
            if(completed_id){
                std::string ignored;
                if(!runtime_->host().set_native_wakeup(nullptr,ignored)){phase_=Phase::Faulted;error=ignored;return {};}
            } else {
            loop.retain_work();
            auto release_work=[&]{if(!work_released){loop.release_work();work_released=true;}};
            product_shutdown_requested_=0;
            const auto previous_term=std::signal(SIGTERM,receive_product_shutdown);
            const auto previous_int=std::signal(SIGINT,receive_product_shutdown);
            try {
                loop.watch(&source_key,[&]{
                    if(loop_failed)return;
                    std::string detail;
                    std::signal(SIGTERM,receive_product_shutdown);
                    std::signal(SIGINT,receive_product_shutdown);
                    if(product_shutdown_requested_)shutdown_requested=true;
                    if(shutdown_requested && !cancellation_applied){
                        cancellation_applied=true;
                        if(!runtime_->scheduler().cancel(submission->id,detail)){
                            loop_error=detail.empty()?"product shutdown cancellation failed":detail;
                            loop_failed=true;release_work();return;
                        }
                    }
                    if(!pump.pump(ComponentJobRuntime::product_quantum,detail)){
                        loop_error=detail.empty()?"product scheduler drive failed":detail;
                        loop_failed=true;release_work();return;
                    }
                    if(shutdown_requested){
                        // Cancellation is the terminal lifecycle action for a
                        // standalone worker. Do not wait for the cancelled
                        // timer to become due again after its root is closed.
                        release_work();return;
                    }
                    if(completed_id || loop_failed){
                        release_work();return;
                    }
                    auto pending=runtime_->host().native_pending(detail);
                    if(!pending){loop_error=detail.empty()?"native pending state failed":detail;loop_failed=true;release_work();return;}
                    if(*pending){
                        auto deadline=runtime_->host().deadline(detail);
                        if(!detail.empty()){loop_error=detail;loop_failed=true;release_work();return;}
                        if(deadline){
                            const auto now=ComponentTimerService::Clock::now();
                            auto delay=std::chrono::duration_cast<std::chrono::milliseconds>(*deadline-now);
                            if(delay.count()<=0)delay=std::chrono::milliseconds(1);
                            loop.arm_wakeup(&source_key,delay);
                        }
                    }
                });
                loop.wake();
                loop.run();
            } catch(const std::exception& exception) {
                loop_error=exception.what();loop_failed=true;
            }
            std::signal(SIGTERM,previous_term);
            std::signal(SIGINT,previous_int);
            if(loop_failed){
                std::string ignored;
                loop.unwatch(&source_key);
                (void)runtime_->host().set_native_wakeup(nullptr,ignored);
                phase_=Phase::Faulted;error=loop_error;return {};
            }
            loop.unwatch(&source_key);
            std::string ignored;
            if(!runtime_->host().set_native_wakeup(nullptr,ignored)){phase_=Phase::Faulted;error=ignored;return {};}
            if(shutdown_requested){
                const auto completion=program_->shapes()->graph().identity(
                    program_->functions()[function].executable->target->completion_shape());
                if(!completion){phase_=Phase::Faulted;error="standalone shutdown has no canonical completion shape";return {};}
                const auto kind=program_->shapes()->graph().nodes()[*completion-1].kind;
                if(kind!=IR_TYPE_VOID && kind!=IR_TYPE_I1 && kind!=IR_TYPE_I64 && kind!=IR_TYPE_F64){
                    phase_=Phase::Faulted;error="standalone shutdown requires a scalar or void product result";return {};
                }
                const auto words=program_->shapes()->layouts()[*completion-1].words;
                std::vector<std::uint64_t> shutdown_words(words,0);
                auto result=ComponentProductResult::admit_job(runtime_,*completion,shutdown_words,error);
                phase_=result?Phase::Ready:Phase::Faulted;return result;
            }
            }
        } else {
            while(!completed_id){
                if(!pump.pump(ComponentJobRuntime::product_quantum,error)){phase_=Phase::Faulted;return {};}
                if(!completed_id){
                    if(submission->task.tag != VJ_VALUE_INVALID){
                        auto state=runtime_->tasks()->state(submission->task,error);
                        if(!state || *state!=ComponentTaskStore::State::Pending){
                            if(error.empty())error="product task stopped before completion";
                            phase_=Phase::Faulted;return {};
                        }
                    }
                }
            }
        }
        if(terminal_failure!=ComponentTaskStore::FailureKind::None){
            if(error.empty() && !pump.terminal_error().empty()) error=pump.terminal_error();
            if(error.empty()) error="synchronous product root execution failed";
            phase_=Phase::Faulted;
            return {};
        }
        std::vector<std::uint64_t> words;
        if (!asynchronous && !synchronous_result) {
            error = "synchronous product lost its result container";
            phase_ = Phase::Faulted;
            return {};
        }
        if(asynchronous){
            auto state=runtime_->tasks()->state(submission->task,error);
            if(!state || *state!=ComponentTaskStore::State::Fulfilled){
                if(state && *state==ComponentTaskStore::State::Rejected){
                    auto diagnostic=runtime_->tasks()->diagnostic(submission->task,error);
                    if(diagnostic && !diagnostic->empty())error=*diagnostic;
                    else if(error.empty())error="asynchronous product entry did not fulfill its Task";
                }else if(state && *state==ComponentTaskStore::State::Cancelled){
                    error="asynchronous product entry Task was cancelled";
                }else if(state && *state==ComponentTaskStore::State::Pending){
                    error="asynchronous product entry Task remained pending after scheduler completion";
                }else if(error.empty()){
                    error="asynchronous product entry did not fulfill its Task";
                }
                phase_=Phase::Faulted;return {};
            }
            if(!runtime_->tasks()->borrow_result(submission->task,[&](auto value,std::string& detail){
                (void)detail; words.assign(value.begin(),value.end());return true;
            },error)){phase_=Phase::Faulted;return {};}
        }else{
            words=synchronous_result ? *synchronous_result : std::vector<std::uint64_t>{};
        }
        auto result=ComponentProductResult::admit_job(runtime_,result_word,words,error);
        if (result && runtime_->tiers()) {
            // The first product activation is the cold correctness boundary.
            // Only after its result has been published may ordinary
            // synchronous products begin feedback-driven native promotion.
            // This keeps compilation and tier selection out of the first
            // observable result while allowing later submissions to use the
            // same checked program and frame contract.
            runtime_->tiers()->enable_native_promotion();
        }
        phase_=result?Phase::Ready:Phase::Faulted;return result;
    }
public:
    ComponentProductSession(const ComponentProductSession&)=delete;
    ComponentProductSession& operator=(const ComponentProductSession&)=delete;
    ~ComponentProductSession(){if(thread_!=std::this_thread::get_id() || busy_)std::terminate();}
    static std::unique_ptr<ComponentProductSession> create(std::shared_ptr<const CheckedComponentProgram> program,
        std::uint32_t entries,std::uint32_t words,std::string& error,SqliteStorageConfig storage={},std::FILE* output=stdout,std::string_view entry_path={},
        VjCppStartupTraceEventFn trace=nullptr,void* trace_context=nullptr,bool aot=false,
        std::shared_ptr<const ComponentNativeImage> native_image={}){
        auto runtime=ComponentJobRuntime::create(program,entries,words,error,storage,output,entry_path,trace,trace_context,aot,std::move(native_image));
        if(!runtime)return {};
        auto session=std::unique_ptr<ComponentProductSession>(new ComponentProductSession(std::move(program),std::move(runtime)));
        ComponentRuntimeGenerationOwner::Retired retired;
        if(!session->generations_.publish(session->runtime_,retired,error))return {};
        return session;
    }
    std::optional<ComponentProductResult> execute(std::string& error,bool standalone=false){
        if(!owner(error))return {};
        if(phase_!=Phase::New){error="product entry has already executed";return {};}
        return drive(program_->source()->entry_function(),error,standalone);
    }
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
        if(http_ && !http_->close(error)){phase_=Phase::Faulted;return false;}
        http_.reset();http_loop_.reset();phase_=Phase::Closed;return true;
    }
    const std::shared_ptr<ComponentJobRuntime>& runtime() const noexcept { return runtime_; }
};
} // namespace vj::engine::cpp
