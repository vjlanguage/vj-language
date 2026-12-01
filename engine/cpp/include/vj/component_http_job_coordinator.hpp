#pragma once

#include "vj/component_http_values.hpp"
#include "vj/component_runtime_generation.hpp"
#include "vj/component_job_pump.hpp"
#include "vj/http_transport.hpp"
#include "vj/process_shutdown.hpp"
#include "vj/runtime/startup_trace_impl.hpp"
#include "vj/runtime/diagnostic_config.hpp"
#include <array>
#include <chrono>
#include <limits>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace vj::engine::cpp {

// HTTP ownership for the replacement runtime. Transport ids are translated
// directly to scheduler ids and fulfilled Task values.
class ComponentHttpJobCoordinator final {
public:
    enum class State { New, Open, Draining, Closing, Closed, Failed };
#ifndef _WIN32
    class ConnectionHandoff final : public std::enable_shared_from_this<ConnectionHandoff> {
        friend class ComponentHttpJobCoordinator;
        struct Pending {
            int descriptor = -1;
            ~Pending() { if (descriptor >= 0) ::close(descriptor); }
        };
        std::mutex mutex_;
        ComponentHttpJobCoordinator* owner_;
        const std::size_t capacity_;
        std::size_t pending_ = 0;
        std::atomic<bool> drain_requested_{false};

        ConnectionHandoff(ComponentHttpJobCoordinator& owner, std::size_t capacity)
            : owner_(&owner), capacity_(capacity) {}
        void disconnect() {
            std::lock_guard lock(mutex_);
            owner_ = nullptr;
        }
    public:
        // Stop accepting new connections immediately. The execution owner
        // settles admitted requests on its existing wake source.
        void request_drain() {
            std::lock_guard lock(mutex_);
            if (owner_ && !drain_requested_.exchange(true, std::memory_order_release))
                owner_->loop_.wake();
        }
        // On rejection or an exception, the descriptor stays with the producer.
        bool enqueue(int descriptor) {
            if (descriptor < 0) return false;
            std::lock_guard lock(mutex_);
            if (!owner_ || drain_requested_.load(std::memory_order_relaxed) || pending_ == capacity_) return false;
            auto self = shared_from_this();
            auto connection = std::make_shared<Pending>();
            owner_->loop_.post([self, connection] {
                ComponentHttpJobCoordinator* owner;
                {
                    std::lock_guard lock(self->mutex_);
                    --self->pending_;
                    owner = self->drain_requested_.load(std::memory_order_relaxed) ? nullptr : self->owner_;
                }
                std::string error;
                if (owner && owner->adopt_connection(connection->descriptor, error))
                    connection->descriptor = -1;
            });
            connection->descriptor = descriptor;
            ++pending_;
            return true;
        }
    };
#endif
private:
    class Wake final : public NativeCompletionWake {
        std::mutex mutex_;
        HostLoop* loop_;
    public:
        explicit Wake(HostLoop& loop):loop_(&loop){}
        void notify() noexcept override {
            std::lock_guard lock(mutex_);
            if(loop_)loop_->wake();
        }
        void disconnect() noexcept {std::lock_guard lock(mutex_);loop_=nullptr;}
    };
    struct Request {
        std::uint64_t transport_id=0;
        ComponentJobScheduler::Id scheduler_id;
        VjValue task{};
        std::shared_ptr<ComponentOwnedValue> input_value;
        unsigned response_word=0;
        std::string method, path, request_id;
        bool scheduler_pending=false;
        bool cancellation_started=false;
        bool completed=false;
        std::shared_ptr<std::vector<std::uint64_t>> synchronous_result;
        std::shared_ptr<ComponentReadyQueue::Token> task_notification;
    };
    ComponentJobRuntime& runtime_;
    ComponentRuntimeGenerationOwner::Lease generation_;
    HostLoop& loop_;
    std::unique_ptr<ComponentHttpValues> values_;
    std::unique_ptr<HttpTransport> transport_;
#ifndef _WIN32
    std::optional<std::pair<std::string, unsigned>> handoff_endpoint_;
    std::shared_ptr<ConnectionHandoff> connection_handoff_;
    std::function<bool(std::string&)> handoff_ready_;
#endif
    std::unique_ptr<ComponentServiceTask> service_task_;
    std::shared_ptr<Wake> wake_;
    ComponentJobPump pump_;
    std::vector<Request> requests_;
    // A transport abort can be delivered while submit() is still moving a
    // scheduler submission into the request table. Keep that admission
    // window explicitly cancellable; otherwise the connection disappears
    // before its scheduler id is visible and the handler becomes orphaned.
    std::unordered_map<std::uint64_t, ComponentJobScheduler::Id> pending_admissions_;
    std::unordered_map<std::uint64_t, ComponentOwnedValue*> pending_admission_inputs_;
    std::unordered_set<std::uint64_t> aborted_admissions_;
    // A request value crosses into scheduler admission before its Request
    // record can be published. Keep that producer value in an explicit root
    // slot for the whole admission window; the ordinary request list owns it
    // only after submit_callable has returned successfully.
    std::vector<std::shared_ptr<ComponentOwnedValue>> pending_inputs_;
    std::vector<VjValue> collection_roots_;
    RootSource collection_root_source_{};
    std::optional<ComponentJobScheduler::Id> source_id_;
    VjValue source_task_{};
    unsigned source_result_word_=0;
    unsigned handler_signature_=0;
    unsigned response_word_=0;
    VjValue handler_{};
    std::optional<ComponentJobScheduler::CallablePlan> handler_plan_;
    State state_=State::New;
    bool pumping_=false,watched_=false,source_finished_=false,source_cancelled_=false,output_drained_=false,loop_work_=false;
    bool access_log_enabled_=false;
    std::uint32_t http_profile_samples_=0;
    std::function<void()> request_admitted_hook_;
    // Keep tier promotion behind a real warm-up boundary.  A listener-ready
    // process must not compile optional code merely because the first probe
    // received a response; mature runtimes collect feedback first.
    std::array<char,513> failure_{};
    std::size_t failure_size_=0;
    const std::thread::id thread_=std::this_thread::get_id();

    static bool enumerate_collection_roots(const void* context,RootSink sink,void* sink_context,std::string& error){
        const auto& owner=*static_cast<const ComponentHttpJobCoordinator*>(context);
        if(!sink(sink_context,std::span<const VjValue>(owner.collection_roots_),error))return false;
        for(const auto& request:owner.requests_){
            if(!request.input_value)continue;
            const auto source=request.input_value->root_source();
            if(!enumerate_root_sources(&source,sink,sink_context,error))return false;
        }
        for(const auto& input:owner.pending_inputs_){
            if(!input)continue;
            const auto source=input->root_source();
            if(!enumerate_root_sources(&source,sink,sink_context,error))return false;
        }
        return true;
    }

    void refresh_collection_roots(){
        collection_roots_.clear();
        if(service_task_)collection_roots_.push_back(service_task_->task());
        if(source_task_.tag!=VJ_VALUE_INVALID)collection_roots_.push_back(source_task_);
        if(handler_.tag!=VJ_VALUE_INVALID)collection_roots_.push_back(handler_);
        for(const auto& request:requests_)
            if(request.task.tag!=VJ_VALUE_INVALID){
                collection_roots_.push_back(request.task);
            } else if(request.synchronous_result && request.synchronous_result->size()==1){
                // A synchronous root may publish its Task word through the
                // result buffer before settle_request() transfers that word
                // into Request::task. Keep the canonical handle rooted across
                // GC in this transition window; zero Request::task is not a
                // valid substitute and would let the collector retire it.
                collection_roots_.push_back(VjValue{VJ_VALUE_TASK_HANDLE,
                    runtime_.tasks()->arena_id(),(*request.synchronous_result)[0]});
            }
    }

    void reap_completed_requests() {
        for (const auto& request : requests_) {
            if (request.completed)
                runtime_.scheduler().retire_http_request_diagnostic(
                    request.scheduler_id, request.transport_id);
        }
        requests_.erase(std::remove_if(requests_.begin(),requests_.end(),
            [](const Request& request){return request.completed;}),requests_.end());
    }


    bool owner(std::string& error) const {
        error.clear();
        if(thread_!=std::this_thread::get_id()){error="HTTP job coordinator requires its owner thread";return false;}
        return true;
    }
    static bool same(const ComponentJobScheduler::Id& left,const ComponentJobScheduler::Id& right) noexcept {return left==right;}
    static std::string log_field(std::string_view value){
        std::string result;
        result.reserve(std::min<std::size_t>(value.size(),128));
        for(const char c:value){
            if(result.size()>=128)break;
            const bool safe=(c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'||c==':'||c=='/';
            result.push_back(safe?c:'_');
        }
        return result.empty()?std::string("-"):result;
    }
    static bool access_logging_enabled() noexcept {
        const char* value=std::getenv("VJ_HTTP_ACCESS_LOG");
        return value && (std::string_view(value)=="1" || std::string_view(value)=="true" ||
                         std::string_view(value)=="TRUE" || std::string_view(value)=="on" ||
                         std::string_view(value)=="ON");
    }
    void fail(std::string_view reason) noexcept {
        if(failure_size_==0) {
            const auto message=reason.empty()?std::string_view("HTTP job coordinator failed"):reason;
            failure_size_=std::min(message.size(),failure_.size()-1);
            for(std::size_t i=0;i<failure_size_;++i)failure_[i]=message[i];
            failure_[failure_size_]='\0';
            std::array<char,129> field{};
            const auto field_size=std::min<std::size_t>(failure_size_,field.size()-1);
            for(std::size_t i=0;i<field_size;++i){
                const char c=failure_[i];
                const bool safe=(c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||
                    c=='-'||c=='_'||c=='.'||c==':'||c=='/';
                field[i]=safe?c:'_';
            }
            if(field_size==0)field[0]='-';
            std::fprintf(stderr,"[component-http] %s\n",field.data());
        }
        state_=State::Failed;
#ifndef _WIN32
        if (connection_handoff_) connection_handoff_->disconnect();
#endif
        for(const auto& request:requests_){
            try {
                std::string error;
                if(request.scheduler_pending)(void)runtime_.scheduler().cancel(request.scheduler_id,error);
            } catch (...) {}
            try {
                std::string error;
                if(request.task_notification)(void)request.task_notification->cancel(error);
            } catch (...) {}
            try {
                runtime_.scheduler().abandon_http_request_diagnostic(
                    request.scheduler_id, request.transport_id);
            } catch (...) {}
        }
        for (const auto& [transport_id, scheduler_id] : pending_admissions_) {
            (void)transport_id;
            try {
                std::string error;
                (void)runtime_.scheduler().cancel(scheduler_id, error);
            } catch (...) {}
        }
        requests_.clear();
        pending_inputs_.clear();
        pending_admissions_.clear();
        pending_admission_inputs_.clear();
        aborted_admissions_.clear();
        if(source_id_){
            try {std::string error;(void)runtime_.scheduler().cancel(*source_id_,error);} catch (...) {}
            source_id_.reset();
        }
        if(service_task_)try {service_task_->cancel();} catch (...) {}
        if(transport_)try {transport_->close();} catch (...) {}
        if(watched_)try {loop_.cancel_wakeup(this);} catch (...) {}
        if(loop_work_){try {loop_.release_work();} catch (...) {} loop_work_=false;}
    }

    bool complete_http(ComponentJobScheduler::Id id,std::uint32_t function,
        const VjCppScalarCfgInstruction& op,const CheckedFunctionTables& body,
        ComponentValueAccess& frame,std::string& error){
        vj::runtime::startup_trace_process_event("cpp.http.effect.enter", 0.0);
        const auto signature=runtime_.program()->source()->host_signature(
            {vj_http_host_module,static_cast<unsigned>(VJCompilerHostIdentity::HttpServe)});
        if(!signature || op.call_argument_count!=2 || state_!=State::New){
            error="HTTP service effect is not the single admitted source boundary (state="+
                std::to_string(static_cast<unsigned>(state_))+", function="+
                std::to_string(function)+", arguments="+
                std::to_string(op.call_argument_count)+")";return false;
        }
        const auto& graph=runtime_.program()->shapes()->graph();
        const auto& type=graph.nodes()[*signature];
        if(type.kind!=IR_TYPE_FUNCTION || type.children.size()!=3 || op.result==UINT32_MAX){
            error="HTTP service signature is not its admitted Task/config/handler shape";return false;
        }
        const auto plan=runtime_.scheduler().plan_for_turn(id,error);
        if(function>=runtime_.program()->functions().size() || !plan || plan->body_owner.get()!=&body ||
            !plan->frame || frame.layout().get()!=plan->frame.get()){
            error="HTTP service body has a foreign checked owner";return false;
        }
        const auto base=reinterpret_cast<std::uintptr_t>(body.instructions.data());
        const auto address=reinterpret_cast<std::uintptr_t>(&op);
        if(address<base || (address-base)%sizeof(VjCppScalarCfgInstruction)!=0){
            error="HTTP service effect is outside its pinned body";return false;
        }
        const auto instruction_index=static_cast<std::size_t>((address-base)/sizeof(VjCppScalarCfgInstruction));
        if (instruction_index>=body.instructions.size() || &body.instructions[instruction_index]!=&op ||
            instruction_index >= plan->operations.size()) {
            error = "HTTP service effect has no canonical operation owner";
            return false;
        }
        const auto& operation = plan->operations[instruction_index];
        if (operation.operands().size() != 2) {
            error = "HTTP service effect lacks its canonical config and handler operands";
            return false;
        }
        const auto config_id=operation.operands()[0].value;
        const auto handler_id=operation.operands()[1].value;
        const auto config_word=values_->config_word();
        const auto handler_word=*graph.identity(type.children[2]);
        const auto task_word=*graph.identity(type.children[0]);
        if(!config_word || config_word > graph.nodes().size() || type.children[1] >= graph.nodes().size() ||
            !graph.structurally_equivalent(config_word - 1, type.children[1])){
            error="HTTP service config shape differs from the canonical HttpServerConfig contract";
            return false;
        }
        const auto result_word=graph.identity(plan->frame->ranges().values[op.result].shape);
        if(!result_word || !task_word || *result_word > graph.nodes().size() || task_word > graph.nodes().size() ||
            !graph.structurally_equivalent(*result_word - 1, task_word - 1)){
            error="HTTP service result differs from its admitted Task shape";return false;}
        auto config=ValueConstruction::create(runtime_.program()->shapes(),runtime_.roots(),config_word,error);if(!config)return false;
        if(!frame.with_value(config_id,[&](const auto& value){return config->write({},value.words(),error);},error))return false;
        if(!frame.with_value(handler_id,[&](const auto& value){
            const auto words=value.words();
            if(words.size()!=1){error="HTTP handler value is not a canonical function word";return false;}
            handler_=VjValue{VJ_VALUE_FUNCTION_ID,runtime_.references()->value_arena,words[0]};return true;
        },error))return false;
        // The handler closure is the persistent owner of the compiled router
        // and every route closure captured by it. Register it before any
        // remaining setup allocation can trigger collection; waiting for the
        // next pump boundary leaves those nested captures invisible during
        // this effect and can reclaim string fields from LoginConfig.
        refresh_collection_roots();
        auto listen=values_->read_config(*config,error);if(!listen)return false;
        if(!handler_word || !runtime_.references()->validate(runtime_.references()->context.get(),*runtime_.program()->shapes(),handler_word-1,handler_,error))return false;
        handler_signature_=handler_word;
        response_word_=values_->response_word();
        service_task_=ComponentServiceTask::create(runtime_.program()->shapes(),runtime_.references(),runtime_.roots(),runtime_.tasks(),task_word,error);
        if(!service_task_)return false;
        auto transport=std::make_unique<HttpTransport>(loop_,
            [this](auto request,auto value){submit(request,std::move(value));},
            [this](auto request){abort(request);});
        vj::runtime::startup_trace_process_event("cpp.http.transport.constructed", 0.0);
        vj::runtime::startup_trace_process_event("cpp.http.listen.begin", 0.0);
        bool opened;
#ifndef _WIN32
        if (handoff_endpoint_) {
            if (handoff_endpoint_->first != listen->host || handoff_endpoint_->second != listen->port) {
                error = "HTTP handoff endpoint differs from the checked listener configuration";
                service_task_.reset();
                return false;
            }
            opened = transport->open_for_handoff(listen->body_limit, error);
        } else
#endif
        {
            opened = transport->listen(listen->host, listen->port, listen->body_limit, error);
        }
        if (!opened) { service_task_.reset(); return false; }
        vj::runtime::startup_trace_process_event("cpp.http.listen.complete", 0.0);
        transport_=std::move(transport);state_=State::Open;
        if(!loop_work_){loop_.retain_work();loop_work_=true;}
        const std::uint64_t words[]{service_task_->task().payload};
        return frame.publish(op.result,words,error);
    }

    void submit(std::uint64_t id,HttpTransportRequest request){
        if(state_!=State::Open && state_!=State::Draining)return;
        try{
            std::string error;
            if(!handler_plan_){
                auto plan=runtime_.scheduler().prepare_callable(handler_,handler_signature_,error);
                if(!plan){if(error.empty())error="handler plan preparation failed";else error="handler plan: "+error;fail(error);return;}
                handler_plan_=std::move(*plan);
            }
            auto input=ValueConstruction::create(runtime_.program()->shapes(),runtime_.roots(),values_->request_word(),error);
            auto decoded_request = http_decode_request(request);
            if(!input || !values_->make_request(decoded_request,*input,error)){
                if(error.empty())error="request value construction failed";else error="request value: "+error;
                fail(error);return;
            }
            auto sealed=input->seal(error);
            if(!sealed){
                if(error.empty())error="request value sealing failed";
                fail(error);return;
            }
            std::shared_ptr<ComponentOwnedValue> retained(std::move(sealed));
            pending_inputs_.push_back(std::move(retained));
            std::optional<ComponentJobScheduler::RootSubmission> submission;
            submission=runtime_.scheduler().submit_callable(*handler_plan_,pending_inputs_.back(),
                values_->request_word(),error,runtime_.tiers(),runtime_.operations());
            if(!submission){
                pending_inputs_.pop_back();
                if(error.empty())error="handler submission failed";else error="handler submission: "+error;
                fail(error);return;
            }
            struct SubmissionGuard {
                ComponentJobRuntime& runtime;
                ComponentJobScheduler::Id id;
                bool active=true;
                ~SubmissionGuard(){
                    if(active){std::string ignored;(void)runtime.scheduler().cancel(id,ignored);}
                }
                void commit() noexcept {active=false;}
            } guard{runtime_,submission->id};
            pending_admissions_[id] = submission->id;
            pending_admission_inputs_[id] = pending_inputs_.back().get();
            if (aborted_admissions_.erase(id) != 0 ||
                (state_ != State::Open && state_ != State::Draining)) {
                pending_admissions_.erase(id);
                const auto input = pending_admission_inputs_.find(id);
                if (input != pending_admission_inputs_.end()) {
                    const auto* owner = input->second;
                    pending_inputs_.erase(std::remove_if(pending_inputs_.begin(),
                                                         pending_inputs_.end(),
                        [owner](const auto& value) { return value.get() == owner; }),
                        pending_inputs_.end());
                    pending_admission_inputs_.erase(input);
                }
                return;
            }
            std::string request_id;
            for (const auto& [name, value] : request.headers)
                if (http_ascii_lower(name) == "x-request-id") request_id = value;
            auto admitted_input=std::move(pending_inputs_.back());
            pending_inputs_.pop_back();
            pending_admission_inputs_.erase(id);
            Request pending{id,submission->id,submission->task,std::move(admitted_input),response_word_,
                request.method,request.path,std::move(request_id),true,false,false,submission->synchronous_result,{} };
            requests_.push_back(std::move(pending));
            runtime_.scheduler().bind_http_request_diagnostic(submission->id,id);
            // Publish the task handle at the exact ownership transition from
            // admission staging to the request table. GC stress may collect
            // during the same re-entrant loop turn; waiting for drain() to
            // refresh the supplemental roots leaves this newly admitted task
            // invisible to that collection boundary.
            refresh_collection_roots();
            pending_admissions_.erase(id);
            guard.commit();
            if(vj::runtime::startup_trace_process_enabled())
                vj::runtime::startup_trace_process_metric("cpp.http.request.admitted",id);
            if (request_admitted_hook_) request_admitted_hook_();
            loop_.wake();
        }catch(const std::exception& exception){fail(exception.what());}
        catch(...){fail("HTTP request submission failed");}
    }

    static void observe_response_completion(std::uint64_t id) noexcept {
        if(vj::runtime::startup_trace_process_enabled())
            vj::runtime::startup_trace_process_metric("cpp.http.request.completed",id);
    }

    void abort(std::uint64_t id){
        if(vj::runtime::startup_trace_process_enabled())
            vj::runtime::startup_trace_process_metric("cpp.http.request.abort-observed",id);
        if (const auto pending = pending_admissions_.find(id);
            pending != pending_admissions_.end()) {
            const auto scheduler_id = pending->second;
            // Remove the publication record before invoking cancellation.
            // Scheduler cancellation may synchronously re-enter the transport
            // abort callback; the reentrant callback must observe the same
            // admission as already cancelled rather than cancelling it twice.
            pending_admissions_.erase(pending);
            aborted_admissions_.insert(id);
            std::string error;
            if (!runtime_.scheduler().cancel(scheduler_id, error)) {
                fail(error.empty() ? "HTTP request admission cancellation failed" : error);
                return;
            }
            loop_.wake();
            return;
        }
        const auto found=std::find_if(requests_.begin(),requests_.end(),[&](const auto& request){return request.transport_id==id;});
        if(found==requests_.end())return;
        // Transport abort callbacks can re-enter while scheduler cancellation
        // is draining cleanup. Keep the request record visible for ownership,
        // but make the cancellation transition linear so the same producer
        // cannot be cancelled twice.
        if(found->cancellation_started)return;
        found->cancellation_started=true;
        runtime_.scheduler().capture_http_abort_diagnostic(found->scheduler_id,id);
        std::string error;
        if(found->scheduler_pending && !runtime_.scheduler().cancel(found->scheduler_id,error)){fail(error);return;}
        if(found->task_notification && !found->task_notification->cancel(error)){fail(error);return;}
        runtime_.scheduler().retire_http_request_diagnostic(found->scheduler_id, id);
        requests_.erase(found);
        if(vj::runtime::startup_trace_process_enabled())
            vj::runtime::startup_trace_process_metric("cpp.http.request.aborted",id);
        loop_.wake();
    }

    bool settle_request(std::size_t index,std::string& error,bool* rejected=nullptr){
        if(rejected)*rejected=false;
        if(index>=requests_.size()){error="HTTP request identity is stale";return false;}
        auto& request=requests_[index];
        if(request.synchronous_result){
            if(request.synchronous_result->size()!=1){error="HTTP handler Task result is not one canonical word";return false;}
            const auto task_word=handler_signature_ && handler_signature_-1<runtime_.program()->shapes()->graph().nodes().size()
                ? runtime_.program()->shapes()->graph().nodes()[handler_signature_-1].children.empty()
                    ? 0U : *runtime_.program()->shapes()->graph().identity(runtime_.program()->shapes()->graph().nodes()[handler_signature_-1].children[0])
                : 0U;
            const auto task_shape=task_word ? task_word-1 : 0U;
            request.task=VjValue{VJ_VALUE_TASK_HANDLE,runtime_.tasks()->arena_id(),(*request.synchronous_result)[0]};
            request.synchronous_result.reset();
            if(!task_word || !runtime_.tasks()->validate(task_shape,request.task,error)){
                return false;
            }
        }
        auto state=runtime_.tasks()->state(request.task,error);
        if(!state)return false;
        if(*state==ComponentTaskStore::State::Pending){
            request.task_notification=runtime_.scheduler().watch_external_task(request.task,error);
            return bool(request.task_notification);
        }
        if(*state==ComponentTaskStore::State::Rejected){
            auto diagnostic=runtime_.tasks()->diagnostic(request.task,error);
            error=diagnostic && !diagnostic->empty()?*diagnostic:"HTTP handler Task was rejected";
            std::fprintf(stderr, "[component-http] handler task rejected: %s\n",
                         log_field(error).c_str());
            if(rejected)*rejected=true;
            return false;
        }
        if(*state!=ComponentTaskStore::State::Fulfilled){error="HTTP handler Task was not fulfilled";return false;}
        auto response=ValueConstruction::create(runtime_.program()->shapes(),runtime_.roots(),request.response_word,error);
        if(!response || !runtime_.tasks()->borrow_result(request.task,[&](auto words,std::string& detail){return response->write({},words,detail);},error))return false;
        const auto profile_start = std::chrono::steady_clock::now();
        auto output=values_->read_response(*response,error);
        if(!output)return false;
        const auto profile_read_end = std::chrono::steady_clock::now();
        const auto status = output->status;
        const auto transport_id=request.transport_id;
        if(!transport_->respond(transport_id,std::move(*output),error))return false;
        const auto profile_end = std::chrono::steady_clock::now();
        // Per-request stderr is a bounded diagnostic sample only. The full
        // phase distribution is persisted by the component cost profile; an
        // unbounded line stream must never be allowed to perturb the HTTP
        // scheduler or its shutdown/drain protocol under load.
        if (vj::runtime::runtime_diagnostic_config().http_profile_set && http_profile_samples_ < 64) {
            ++http_profile_samples_;
            const auto ms=[](auto start,auto end){return std::chrono::duration<double,std::milli>(end-start).count();};
            std::fprintf(stderr,"[VJ_HTTP_PROFILE] component_http_phase read_response_ms=%.3f respond_ms=%.3f\n",
                ms(profile_start,profile_read_end),ms(profile_read_end,profile_end));
        }
        if(access_log_enabled_){
            std::fprintf(stdout, "%s %s %u req=%s\n", log_field(request.method).c_str(),
                         log_field(request.path).c_str(), status, log_field(request.request_id).c_str());
        }
        request.completed=true;
        observe_response_completion(transport_id);
        return true;
    }

    bool reject_request(std::size_t index,std::string& error){
        if(index>=requests_.size()){error="HTTP request identity is stale";return false;}
        const auto transport_id=requests_[index].transport_id;
        if(!transport_ || !transport_->respond(transport_id,
            HttpTransportResponse{500,{{"content-type","application/json"}},
                "{\"error\":\"internal_error\"}"},error))return false;
        requests_[index].completed=true;
        observe_response_completion(transport_id);
        return true;
    }

    void terminal(ComponentJobScheduler::Id id,ComponentTaskStore::FailureKind failure){
        if(source_id_ && same(*source_id_,id)){
            if(failure!=ComponentTaskStore::FailureKind::None){
                if (failure==ComponentTaskStore::FailureKind::OutOfMemory) fail("source job out of memory");
                else {
                    std::string detail;
                    const auto diagnostic=runtime_.tasks()->diagnostic(source_task_,detail);
                    fail(diagnostic && !diagnostic->empty() ? *diagnostic : "source job failed");
                }
                return;
            }
            source_finished_=true;source_id_.reset();
            if(state_==State::New){
                state_=State::Closed;
                if(loop_work_){loop_.release_work();loop_work_=false;}
            }
            return;
        }
        const auto found=std::find_if(requests_.begin(),requests_.end(),[&](const auto& request){return request.scheduler_pending && same(request.scheduler_id,id);});
        if(found==requests_.end())return;
        const auto index=static_cast<std::size_t>(found-requests_.begin());
        if(vj::runtime::startup_trace_process_enabled())
            vj::runtime::startup_trace_process_metric("cpp.http.scheduler.terminal",found->transport_id);
        requests_[index].scheduler_pending=false;
        if(failure!=ComponentTaskStore::FailureKind::None){
            std::string response_error;
            std::string diagnostic;
            const auto detail = runtime_.tasks()->diagnostic(found->task, diagnostic);
            if (detail && !detail->empty()) {
                std::fprintf(stderr,
                    "[component-http] request task failed: method=%s path=%s req=%s transport=%llu error=%s\n",
                    log_field(found->method).c_str(), log_field(found->path).c_str(),
                    log_field(found->request_id).c_str(),
                    static_cast<unsigned long long>(found->transport_id),
                    log_field(*detail).c_str());
            } else if (!pump_.terminal_error().empty()) {
                std::fprintf(stderr,
                    "[component-http] request scheduler failed: method=%s path=%s req=%s transport=%llu error=%s\n",
                    log_field(found->method).c_str(), log_field(found->path).c_str(),
                    log_field(found->request_id).c_str(),
                    static_cast<unsigned long long>(found->transport_id),
                    log_field(pump_.terminal_error()).c_str());
            }
            const auto transport_id=found->transport_id;
            const bool responded=transport_ && transport_->respond(transport_id,
                HttpTransportResponse{500,{{"content-type","application/json"}},
                    "{\"error\":\"internal_error\"}"},response_error);
            requests_[index].completed=true;
            if(responded)observe_response_completion(transport_id);
            if(!responded)fail(response_error.empty()?"failed HTTP error response":response_error);
            return;
        }
        std::string error;
        bool rejected=false;
        if(!settle_request(index,error,&rejected)){
            if(rejected){
                error.clear();
                if(!reject_request(index,error))fail(error);
                return;
            }
            fail(error);
        }
    }

    bool drain(std::string& error,const HostLoop::DrainContext& loop_drain_context={}){
        if(!owner(error))return false;
        if(pumping_){error="HTTP job coordinator cannot pump recursively";return false;}
#ifndef _WIN32
        if (state_ == State::Open && connection_handoff_ &&
            connection_handoff_->drain_requested_.load(std::memory_order_acquire) &&
            !begin_drain(error)) return false;
#endif
        auto coordinator_drain_started=vj::runtime::runtime_diagnostic_config().http_profile_set
            ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
        if(coordinator_drain_started!=std::chrono::steady_clock::time_point{} &&
            loop_drain_context.origin!=HostLoop::DrainOrigin::NonWake &&
            loop_drain_context.handler_entered!=std::chrono::steady_clock::time_point{} &&
            coordinator_drain_started<loop_drain_context.handler_entered)
            coordinator_drain_started=loop_drain_context.handler_entered;
        // Completed responses retain their Task roots until the previous
        // pump's collection boundary has passed. This prevents a stale root
        // snapshot from referring to a released request while also ensuring
        // newly admitted requests are rooted before the next pump.
        reap_completed_requests();
        pumping_=true;struct Guard{bool& flag;~Guard(){flag=false;}} guard{pumping_};
        if (!loop_drain_context.completion_scan_preceded) {
            if(!runtime_.host().drain_native(error,coordinator_drain_started,loop_drain_context))return false;
            while(auto token=runtime_.scheduler().pop_external_notification(error)){
                const auto found=std::find_if(requests_.begin(),requests_.end(),[&](const auto& request){return request.task_notification.get()==token.get();});
                if(found==requests_.end())continue;
                const auto index=static_cast<std::size_t>(found-requests_.begin());
                requests_[index].task_notification.reset();
                bool rejected=false;
                if(!settle_request(index,error,&rejected)){
                    if(rejected){
                        error.clear();
                        if(!reject_request(index,error))return false;
                        continue;
                    }
                    return false;
                }
            }
        }
        // Publish the current request/task identities before entering the pump.
        // The pump may allocate and collect internally; delaying this refresh
        // until after the pump leaves newly admitted HTTP task results outside
        // the supplemental root set during that collection window.
        refresh_collection_roots();
        if(loop_drain_context.origin==HostLoop::DrainOrigin::WakeHandler &&
           loop_.has_deferred_callbacks_for_current_wake()){
            // Native completions and roots are current before callbacks run.
            // Only this coordinator's product quantum follows the callback
            // snapshot; unrelated HostLoop sources must not be replayed.
            loop_.request_post_handler_drain(this,true);
            return true;
        }
        std::optional<ComponentJobPump::Turn> turn;
        const auto host_wake_pending=[](void* context) noexcept {
            return static_cast<HostLoop*>(context)->has_pending_wake();
        };
        try {
            // Native completions were drained immediately before this pump
            // turn. Native CFG backedges sample the host wake at a bounded
            // cadence so a long native job can return to the reactor promptly.
            turn=pump_.pump(ComponentJobRuntime::product_quantum,error,true,
                host_wake_pending,&loop_,loop_.native_yield_signal());
        } catch(const std::exception& exception) {
            error=std::string("component HTTP pump threw: ")+exception.what();
            return false;
        } catch(...) {
            error="component HTTP pump threw an unknown exception";
            return false;
        }
        if(!turn)return false;
        // Keep readiness in the scheduler, but hand control back to the reactor
        // before resuming it. This wake is asynchronous and allocates no job.
        if(*turn==ComponentJobPump::Turn::Yielded)loop_.wake();
        while(auto token=runtime_.scheduler().pop_external_notification(error)){
            const auto found=std::find_if(requests_.begin(),requests_.end(),[&](const auto& request){return request.task_notification.get()==token.get();});
            if(found==requests_.end())continue;
            const auto index=static_cast<std::size_t>(found-requests_.begin());
            requests_[index].task_notification.reset();
            bool rejected=false;
            if(!settle_request(index,error,&rejected)){
                if(rejected){
                    error.clear();
                    if(!reject_request(index,error))return false;
                    continue;
                }
                return false;
            }
        }
        reap_completed_requests();
        refresh_collection_roots();
        if(!pump_.collect_if_due(error))return false;
#ifndef _WIN32
        // Startup may await host work before reaching the HTTP effect.
        // Publish ingress only after the scheduler has admitted that effect.
        if (state_ == State::Open && handoff_ready_) {
            auto ready = std::exchange(handoff_ready_, {});
            if (!ready(error)) return false;
        }
#endif
        if(state_==State::Failed){error.assign(failure_.data(),failure_size_);return false;}
        if(state_==State::Draining && requests_.empty() && output_drained_ && service_task_ && service_task_->pending()){
            if(!service_task_->fulfill(error))return false;
            std::optional<ComponentJobPump::Turn> final_turn;
            try {
                final_turn=pump_.pump(ComponentJobRuntime::product_quantum,error,false,
                    host_wake_pending,&loop_,loop_.native_yield_signal());
            } catch(const std::exception& exception) {
                error=std::string("component HTTP final pump threw: ")+exception.what();
                return false;
            } catch(...) {
                error="component HTTP final pump threw an unknown exception";
                return false;
            }
            if(!final_turn)return false;
            if(*final_turn==ComponentJobPump::Turn::Yielded)loop_.wake();
        }
        if(state_==State::Failed){error.assign(failure_.data(),failure_size_);return false;}
        if(state_==State::Draining && requests_.empty() && source_finished_){state_=State::Closed;if(loop_work_){loop_.release_work();loop_work_=false;}}
        // Worker completions wake the loop directly. Clock tasks and database
        // retries need a native timer for their earliest outstanding deadline.
        auto deadline=runtime_.host().deadline(error);
        if(!error.empty())return false;
        const auto candidate_retry=runtime_.candidate_retry_deadline();
        if(candidate_retry && (!deadline || *candidate_retry<*deadline))deadline=candidate_retry;
        if(deadline && state_!=State::Closed){
            const auto remaining=std::chrono::ceil<std::chrono::milliseconds>(
                *deadline-std::chrono::steady_clock::now());
            loop_.arm_wakeup(this,std::clamp(remaining,std::chrono::milliseconds(1),
                std::chrono::milliseconds(std::numeric_limits<int>::max())));
        }else{
            loop_.cancel_wakeup(this);
        }
        return true;
    }

public:
    static std::unique_ptr<ComponentHttpJobCoordinator> create(
        ComponentRuntimeGenerationOwner& generations, HostLoop& loop, std::string& error) {
        auto lease = generations.acquire(error);
        if (!lease) return {};
        return std::unique_ptr<ComponentHttpJobCoordinator>(
            new ComponentHttpJobCoordinator(std::move(lease), loop, error));
    }
    ComponentHttpJobCoordinator(ComponentJobRuntime& runtime,HostLoop& loop,std::string& error)
        :runtime_(runtime),loop_(loop),wake_(std::make_shared<Wake>(loop)),pump_(runtime,
            [this](auto id,auto function,const auto& op,const auto& body,auto& frame,std::string& detail){
                return complete_http(id,function,op,body,frame,detail);
            },[this](auto id,auto failure){terminal(id,failure);},&collection_root_source_),
          access_log_enabled_(access_logging_enabled()){
        collection_root_source_={nullptr,this,enumerate_collection_roots};
        loop_.check_owner();
        // The common async coordinator also owns programs without HTTP effects.
        // Only the admitted HttpServe capability requires protocol value shapes.
        if(runtime.program()->source()->host_signature(
                {vj_http_host_module,static_cast<unsigned>(VJCompilerHostIdentity::HttpServe)})) {
            values_=ComponentHttpValues::bind(runtime.program(),runtime.heap(),runtime.references(),runtime.roots(),error);
            if(!values_)return;
        }
        if(!runtime_.host().set_native_wakeup(wake_,error))return;
        loop_.watch_with_context(this,[this](const HostLoop::DrainContext& context){std::string detail;if(!drain(detail,context))fail(detail);});watched_=true;
    }
private:
    ComponentHttpJobCoordinator(ComponentRuntimeGenerationOwner::Lease generation,
        HostLoop& loop, std::string& error)
        :runtime_(*generation.runtime()),generation_(std::move(generation)),loop_(loop),
         wake_(std::make_shared<Wake>(loop)),pump_(runtime_,
            [this](auto id,auto function,const auto& op,const auto& body,auto& frame,std::string& detail){
                return complete_http(id,function,op,body,frame,detail);
            },[this](auto id,auto failure){terminal(id,failure);},&collection_root_source_),
          access_log_enabled_(access_logging_enabled()){
        collection_root_source_={nullptr,this,enumerate_collection_roots};
        loop_.check_owner();
        if(runtime_.program()->source()->host_signature(
                {vj_http_host_module,static_cast<unsigned>(VJCompilerHostIdentity::HttpServe)})) {
            values_=ComponentHttpValues::bind(runtime_.program(),runtime_.heap(),runtime_.references(),runtime_.roots(),error);
            if(!values_)return;
        }
        if(!runtime_.host().set_native_wakeup(wake_,error))return;
        loop_.watch_with_context(this,[this](const HostLoop::DrainContext& context){std::string detail;if(!drain(detail,context))fail(detail);});watched_=true;
    }
public:
    ComponentHttpJobCoordinator(const ComponentHttpJobCoordinator&)=delete;
    ComponentHttpJobCoordinator& operator=(const ComponentHttpJobCoordinator&)=delete;
    ~ComponentHttpJobCoordinator(){
        if(thread_!=std::this_thread::get_id() || pumping_)std::terminate();
#ifndef _WIN32
        if (connection_handoff_) connection_handoff_->disconnect();
#endif
        if(transport_)transport_->close();
        if(service_task_)service_task_->cancel();
        if(loop_work_){loop_.release_work();loop_work_=false;}
        if(watched_)loop_.unwatch(this);
        if(wake_)wake_->disconnect();
    }
    State state()const noexcept{return state_;}
    void set_request_admitted_hook(std::function<void()> hook) {
        if (state_ != State::New) throw std::logic_error("request admission hook must be set before HTTP start");
        request_admitted_hook_ = std::move(hook);
    }
    std::string_view failure()const noexcept{return {failure_.data(),failure_size_};}
    std::size_t pending_count()const noexcept{return requests_.size();}
    unsigned port()const noexcept{return transport_?transport_->port():0;}
    bool start(std::uint32_t entry,std::string& error){
        if(!owner(error) || state_!=State::New){if(error.empty())error="HTTP job coordinator requires a new owner";return false;}
        const auto plan=runtime_.program()->function_plan(entry,error);
        if(!plan || !plan->target || !plan->target->asynchronous()){
            error="HTTP product entry requires an admitted asynchronous function";return false;
        }
        const auto& graph=runtime_.program()->shapes()->graph();
        const auto entry_shape=plan->target->result_shape();
        const auto entry_word=*graph.identity(entry_shape);
        if(entry_word==0 || entry_word>graph.nodes().size()){
            error="HTTP source entry has an invalid result shape";return false;
        }
        const auto& entry_type=graph.nodes()[entry_word-1];
        if(entry_type.kind!=IR_TYPE_TASK || entry_type.children.empty()){
            error="HTTP source entry has no canonical Task result";return false;
        }
        const std::array<std::span<const std::uint64_t>,0> arguments{};
        auto submission=runtime_.scheduler().submit_root(entry,arguments,error,runtime_.tiers(),runtime_.operations());
        if(!submission)return false;source_id_=submission->id;
        source_task_=submission->task;
        source_cancelled_=false;
        source_result_word_=*graph.identity(entry_type.children[0]);
        loop_.retain_work();loop_work_=true;
        if(!drain(error)){fail(error);return false;}
        // An async product entry may complete without ever issuing HTTP
        // (for example a test-mode configuration branch). Treat that as a
        // normal closed coordinator so the same scheduler path remains valid
        // for both conditional and unconditional service startup.
        if(source_finished_ && state_==State::New)state_=State::Closed;
        return state_==State::Open || state_==State::Closed || state_==State::New;
    }
#ifndef _WIN32
    bool start_for_handoff(std::uint32_t entry, std::string host, unsigned port, std::string& error,
        std::function<bool(std::string&)> ready = {}) {
        if (!owner(error) || state_ != State::New) {
            if (error.empty()) error = "HTTP handoff requires a new coordinator";
            return false;
        }
        handoff_endpoint_.emplace(std::move(host), port);
        handoff_ready_ = std::move(ready);
        if (start(entry, error)) return true;
        handoff_ready_ = {};
        handoff_endpoint_.reset();
        return false;
    }
    std::shared_ptr<ConnectionHandoff> connection_handoff(std::size_t capacity, std::string& error) {
        if (!owner(error)) return {};
        if (!handoff_endpoint_ || state_ != State::Open || !capacity || connection_handoff_) {
            error = "HTTP connection queue requires a new bounded handoff on an open coordinator";
            return {};
        }
        connection_handoff_ = std::shared_ptr<ConnectionHandoff>(new ConnectionHandoff(*this, capacity));
        return connection_handoff_;
    }
    // The sender keeps ownership on rejection by the coordinator or transport.
    bool adopt_connection(int descriptor, std::string& error) {
        if (!owner(error)) return false;
        if (!handoff_endpoint_ || state_ != State::Open || !transport_) {
            error = "HTTP connection handoff requires an open coordinator";
            return false;
        }
        return transport_->adopt_connection(descriptor, error);
    }
#endif
    bool pump(std::string& error){return drain(error);}
    bool begin_drain(std::string& error){
        if(!owner(error))return false;
        if(state_==State::Closed || state_==State::Draining)return true;
        // A valid async product entry may be a worker or one-shot task that
        // never opens an HTTP listener. Process shutdown still uses the same
        // coordinator, so its New state must follow the cancellation/close
        // contract instead of pretending a transport exists.
        if(state_==State::New)return close(error);
        if(state_!=State::Open){error="HTTP job coordinator is not open for drain";return false;}
#ifndef _WIN32
        if (connection_handoff_) connection_handoff_->disconnect();
#endif
        state_=State::Draining;output_drained_=false;
        transport_->drain([this]{output_drained_=true;loop_.wake();});
        loop_.wake();return true;
    }
    bool run(std::string& error,bool standalone=false){
        if(!owner(error))return false;
        if(state_!=State::Open && state_!=State::Draining && state_!=State::Closed && state_!=State::New){
            error="HTTP job coordinator requires an open service";return false;
        }
        std::unique_ptr<ProcessShutdown> shutdown;
        try{
            if(standalone)shutdown=std::make_unique<ProcessShutdown>(loop_,[this]{
                std::string detail;if(!begin_drain(detail))fail(detail);
            });
            if(state_!=State::Closed)loop_.run();
        }catch(const std::exception& exception){error=exception.what();return false;}
        if(state_==State::Failed){error.assign(failure_.data(),failure_size_);return false;}
        return true;
    }
    std::optional<std::pair<unsigned,std::vector<std::uint64_t>>> source_result(std::string& error) const {
        error.clear();
        if(source_cancelled_ && state_==State::Closed && source_result_word_){
            const auto& graph=runtime_.program()->shapes()->graph();
            const auto shape=graph.identity(source_result_word_);
            if(!shape || *shape==0 || *shape>runtime_.program()->shapes()->layouts().size()){
                error="cancelled source has no canonical completion shape";return {};
            }
            return std::pair{source_result_word_,
                std::vector<std::uint64_t>(runtime_.program()->shapes()->layouts()[*shape-1].words,0)};
        }
        if(!source_finished_ || !source_task_.payload || !source_result_word_){
            error="HTTP source result is not settled";return {};
        }
        std::vector<std::uint64_t> words;
        if(!runtime_.tasks()->borrow_result(source_task_,[&](auto value,std::string&){words.assign(value.begin(),value.end());return true;},error))return {};
        return std::pair{source_result_word_,std::move(words)};
    }
    bool close(std::string& error){
        if(!owner(error))return false;
#ifndef _WIN32
        if (connection_handoff_) connection_handoff_->disconnect();
#endif
        if(state_==State::Closed)return true;
        state_=State::Closing;
        if(watched_)loop_.cancel_wakeup(this);
        for(auto& request:requests_){
            std::string detail;
            // A request may already have handed its scheduler job to an
            // external native producer.  In that state scheduler_pending is
            // false but the notification token still owns a queue edge.  The
            // old close path dropped the request vector without cancelling
            // that edge, allowing a wake after transport destruction.
            if(request.task_notification && !request.task_notification->cancel(detail)){
                fail(detail.empty()?"HTTP request notification cancellation failed":detail);
                error.assign(failure_.data(),failure_size_);return false;
            }
            request.task_notification.reset();
            if(request.scheduler_pending && !runtime_.scheduler().cancel(request.scheduler_id,detail)){
                fail(detail.empty()?"HTTP request cancellation failed":detail);
                error.assign(failure_.data(),failure_size_);return false;
            }
        }
        requests_.clear();
        for (const auto& [transport_id, scheduler_id] : pending_admissions_) {
            (void)transport_id;
            std::string detail;
            if (!runtime_.scheduler().cancel(scheduler_id, detail)) {
                fail(detail.empty() ? "HTTP pending admission cancellation failed" : detail);
                error.assign(failure_.data(),failure_size_);
                return false;
            }
        }
        pending_admissions_.clear();
        pending_admission_inputs_.clear();
        aborted_admissions_.clear();
        if(source_id_){std::string detail;if(!runtime_.scheduler().cancel(*source_id_,detail)){error=detail;return false;}source_id_.reset();source_cancelled_=true;}
        if(service_task_)service_task_->cancel();
        if(transport_)transport_->close();state_=State::Closed;if(loop_work_){loop_.release_work();loop_work_=false;}return true;
    }
};

} // namespace vj::engine::cpp
