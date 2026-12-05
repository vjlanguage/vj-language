#pragma once

#include "vj/component_http_values.hpp"
#include "vj/component_runtime_generation.hpp"
#include "vj/component_job_pump.hpp"
#include "vj/http_transport.hpp"
#include "vj/process_shutdown.hpp"
#include "vj/runtime/startup_trace_impl.hpp"
#include "vj/runtime/diagnostic_config.hpp"
#include <array>
#include <atomic>
#include <chrono>
#include <deque>
#include <limits>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace vj::engine::cpp {

#ifndef _WIN32
struct HttpWorkerListenerBinding {
    std::mutex mutex;
    unsigned port = 0;
};
#endif

// HTTP ownership for the replacement runtime. Transport ids are translated
// directly to scheduler ids and fulfilled Task values.
class ComponentHttpJobCoordinator final {
public:
    enum class State { New, Open, Draining, Closing, Closed, Failed };
#ifndef _WIN32
    class ConnectionHandoff final {
        friend class ComponentHttpJobCoordinator;
        const std::thread::id thread_ = std::this_thread::get_id();
        struct Pending {
            int descriptor;
            bool configured = false;
            ~Pending() { if (descriptor >= 0) ::close(descriptor); }
        };
        struct Descriptor {
            int fd;
            bool configured;
        };
        std::mutex mutex_;
        ComponentHttpJobCoordinator* owner_;
        std::vector<Descriptor> descriptors_;
        std::size_t head_ = 0;
        std::size_t size_ = 0;
        std::atomic<bool> pending_{false};
        std::atomic<bool> drain_requested_{false};

        ConnectionHandoff(ComponentHttpJobCoordinator& owner, std::size_t capacity)
            : owner_(&owner), descriptors_(capacity) {}
        void disconnect() {
            std::lock_guard lock(mutex_);
            owner_ = nullptr;
            while (size_) ::close(pop_locked().fd);
        }
        Descriptor pop_locked() noexcept {
            const auto descriptor = descriptors_[head_];
            head_ = (head_ + 1) % descriptors_.size();
            if (!--size_) pending_.store(false,std::memory_order_release);
            return descriptor;
        }
        void adopt_pending(ComponentHttpJobCoordinator& owner) {
            if (!pending_.load(std::memory_order_acquire)) return;
            std::size_t remaining;
            {
                std::lock_guard lock(mutex_);
                remaining = size_;
            }
            while (remaining--) {
                Pending connection{-1};
                {
                    std::lock_guard lock(mutex_);
                    if (!size_ || drain_requested_.load(std::memory_order_relaxed)) break;
                    const auto entry = pop_locked();
                    connection.descriptor = entry.fd;
                    connection.configured = entry.configured;
                }
                std::string error;
                if (owner.adopt_connection(connection.descriptor, error, connection.configured))
                    connection.descriptor = -1;
            }
            // Enqueues that arrived behind this batch may have observed a
            // nonempty ring and skipped their own wake.
            std::lock_guard lock(mutex_);
            if (size_ && owner_ && !drain_requested_.load(std::memory_order_relaxed))
                owner.loop_.wake();
        }
    public:
        bool transfer(int descriptor, bool configured) {
            if (thread_ != std::this_thread::get_id()) return enqueue(descriptor, configured);
            ComponentHttpJobCoordinator* owner;
            {
                std::lock_guard lock(mutex_);
                if (drain_requested_.load(std::memory_order_relaxed)) return false;
                owner = owner_;
            }
            std::string error;
            return owner && owner->adopt_connection(descriptor, error, configured);
        }
        // Stop accepting new connections immediately. The execution owner
        // settles admitted requests on its existing wake source.
        void request_drain() {
            std::lock_guard lock(mutex_);
            if (owner_ && !drain_requested_.exchange(true, std::memory_order_release))
                owner_->loop_.wake();
        }
        // On rejection, the descriptor stays with the producer.
        bool enqueue(int descriptor, bool configured = false) {
            if (descriptor < 0) return false;
            std::lock_guard lock(mutex_);
            if (!owner_ || drain_requested_.load(std::memory_order_relaxed) ||
                size_ == descriptors_.size()) return false;
            descriptors_[(head_ + size_) % descriptors_.size()] = {descriptor, configured};
            if (++size_ == 1) {
                pending_.store(true,std::memory_order_release);
                owner_->loop_.wake();
            }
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
    bool listen_on_owner_ = false;
    bool reuse_port_listener_ = false;
    std::shared_ptr<HttpWorkerListenerBinding> worker_listener_binding_;
    std::function<void(unsigned)> worker_ready_;
    std::atomic<bool> worker_drain_requested_{false};
#ifndef _WIN32
    bool handoff_mode_ = false;
    std::optional<std::pair<std::string, unsigned>> handoff_endpoint_;
    std::shared_ptr<ConnectionHandoff> connection_handoff_;
    std::function<bool(std::string&)> handoff_ready_;
#endif
    std::unique_ptr<ComponentServiceTask> service_task_;
    std::shared_ptr<Wake> wake_;
    ComponentJobPump pump_;
    static constexpr std::size_t no_request_=std::numeric_limits<std::size_t>::max();
    struct RequestSlot {
        std::optional<Request> entry;
        std::size_t next_free=no_request_;
    };
    std::deque<RequestSlot> requests_;
    std::vector<std::size_t> scheduler_requests_;
    std::size_t free_request_=no_request_,request_count_=0,completed_count_=0;
    // A transport abort can be delivered while submit() is still moving a
    // scheduler submission into the request table. Keep that admission
    // window explicitly cancellable; otherwise the connection disappears
    // before its scheduler id is visible and the handler becomes orphaned.
    std::unordered_map<std::uint64_t, ComponentJobScheduler::Id> pending_admissions_;
    std::unordered_set<std::uint64_t> aborted_admissions_;
    // A request value crosses into scheduler admission before its Request
    // record can be published. Keep that producer value in an explicit root
    // slot for the whole admission window; the ordinary request list owns it
    // only after submit_callable has returned successfully.
    std::vector<std::shared_ptr<ComponentOwnedValue>> pending_inputs_;
    RootSource collection_root_source_{};
    std::optional<ComponentJobScheduler::Id> source_id_;
    VjValue source_task_{};
    unsigned source_result_word_=0;
    unsigned handler_signature_=0;
    vj::cpp_runtime::HttpMultipartFramingLimits multipart_limits_;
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
        const VjValue service = owner.service_task_ ? owner.service_task_->task() : VjValue{};
        const VjValue persistent[] = {service,owner.source_task_,owner.handler_};
        for(const auto& root:persistent)
            if(root.tag!=VJ_VALUE_INVALID && !sink(sink_context,std::span(&root,1),error))return false;
        for(const auto& slot:owner.requests_){
            if(!slot.entry)continue;
            const auto& request=*slot.entry;
            auto task=request.task;
            if(task.tag==VJ_VALUE_INVALID && request.synchronous_result && request.synchronous_result->size()==1){
                // A synchronous root owns the published Task word until settlement.
                task=VjValue{VJ_VALUE_TASK_HANDLE,owner.runtime_.tasks()->arena_id(),
                    (*request.synchronous_result)[0]};
            }
            if(task.tag!=VJ_VALUE_INVALID && !sink(sink_context,std::span(&task,1),error))return false;
        }
        for(const auto& slot:owner.requests_){
            if(!slot.entry)continue;
            const auto& request=*slot.entry;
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

    Request* request_at(std::size_t index) noexcept {
        if(index>=requests_.size() || !requests_[index].entry)return nullptr;
        return &*requests_[index].entry;
    }
    void erase_request(std::size_t index) noexcept {
        auto& slot=requests_[index];
        const auto scheduler=slot.entry->scheduler_id.slot();
        if(scheduler_requests_[scheduler]==index)scheduler_requests_[scheduler]=no_request_;
        if(slot.entry->completed)--completed_count_;
        slot.entry.reset();
        slot.next_free=free_request_;
        free_request_=index;
        --request_count_;
    }
    void clear_requests() noexcept {
        requests_.clear();scheduler_requests_.clear();
        free_request_=no_request_;request_count_=completed_count_=0;
    }
    void mark_completed(Request& request) noexcept {
        if(!request.completed){request.completed=true;++completed_count_;}
    }
    void reap_completed_requests() {
        for(std::size_t index=0;completed_count_ && index<requests_.size();++index){
            auto* request=request_at(index);
            if(!request || !request->completed)continue;
            runtime_.scheduler().retire_http_request_diagnostic(request->scheduler_id,request->transport_id);
            erase_request(index);
        }
    }


    bool owner(std::string& error) const {
        error.clear();
        if(thread_!=std::this_thread::get_id()){error="HTTP job coordinator requires its owner thread";return false;}
        return true;
    }
    static bool same(const ComponentJobScheduler::Id& left,const ComponentJobScheduler::Id& right) noexcept {return left==right;}
    static std::string log_field(std::string_view value, std::size_t limit=128){
        std::string result;
        result.reserve(std::min(value.size(),limit));
        for(const char c:value){
            if(result.size()>=limit)break;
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
        for(const auto& slot:requests_){
            if(!slot.entry)continue;
            const auto& request=*slot.entry;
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
        clear_requests();
        pending_inputs_.clear();
        pending_admissions_.clear();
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
        auto listen=values_->read_config(*config,error);if(!listen)return false;
        multipart_limits_.maximum_part_bytes=listen->body_limit;
        if(!handler_word || !runtime_.references()->validate(runtime_.references()->context.get(),*runtime_.program()->shapes(),handler_word-1,handler_,error))return false;
        handler_signature_=handler_word;
        service_task_=ComponentServiceTask::create(runtime_.program()->shapes(),runtime_.references(),runtime_.roots(),runtime_.tasks(),task_word,error);
        if(!service_task_)return false;
        auto abort_request = [this](auto request) { abort(request); };
        std::unique_ptr<HttpTransport> transport;
        vj::runtime::startup_trace_process_event("cpp.http.transport.constructed", 0.0);
        vj::runtime::startup_trace_process_event("cpp.http.listen.begin", 0.0);
        bool opened;
        std::unique_lock<std::mutex> listener_binding_lock;
#ifndef _WIN32
        if (handoff_mode_) {
            transport = std::make_unique<HttpTransport>(loop_,
                [this](auto request,auto value){submit(request,std::move(value));},abort_request);
            opened = transport->open_for_handoff(listen->body_limit, error);
            if (opened) handoff_endpoint_.emplace(std::move(listen->host), listen->port);
        } else
#endif
        if (listen_on_owner_) {
            transport = std::make_unique<HttpTransport>(loop_,
                [this](auto request,auto value){submit(request,std::move(value));},abort_request);
            if (reuse_port_listener_) {
                if (!worker_listener_binding_) {
                    error = "reuse-port HTTP worker has no shared listener binding";
                    service_task_.reset();
                    return false;
                }
                listener_binding_lock = std::unique_lock<std::mutex>(worker_listener_binding_->mutex);
                if (worker_listener_binding_->port) listen->port = worker_listener_binding_->port;
            }
            opened = reuse_port_listener_
                ? transport->listen(listen->host,listen->port,listen->body_limit,error)
                : transport->listen_exclusive(listen->host,listen->port,listen->body_limit,error);
            if (opened && reuse_port_listener_ && !worker_listener_binding_->port)
                worker_listener_binding_->port = transport->port();
        } else {
            transport = HttpTransport::listen_on_reactor(
                loop_, [this](auto request,auto value){submit(request,std::move(value));},abort_request,
                [this](std::string detail) { fail(detail); },
                listen->host, listen->port, listen->body_limit, error);
            opened = static_cast<bool>(transport);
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
            std::string log_method, log_path, request_id;
            if(access_log_enabled_){
                log_method=request.method;
                log_path=request.path;
                for(const auto& [name,value]:request.headers)
                    if(http_ascii_lower(name)=="x-request-id")request_id=value;
            }
            auto decoded_request = http_decode_request(std::move(request),multipart_limits_);
            auto sealed=values_->make_request(std::move(decoded_request),error);
            if(!sealed){
                if(error.empty())error="request value construction failed";else error="request value: "+error;
                fail(error);return;
            }
            std::shared_ptr<ComponentOwnedValue> retained(std::move(sealed));
            const auto* input_owner = retained.get();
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
            if (aborted_admissions_.erase(id) != 0 ||
                (state_ != State::Open && state_ != State::Draining)) {
                pending_admissions_.erase(id);
                std::erase_if(pending_inputs_, [input_owner](const auto& value) {
                    return value.get() == input_owner;
                });
                return;
            }
            auto admitted_input=std::move(pending_inputs_.back());
            pending_inputs_.pop_back();
            Request pending{id,submission->id,submission->task,std::move(admitted_input),
                std::move(log_method),std::move(log_path),std::move(request_id),true,false,false,submission->synchronous_result,{} };
            const auto scheduler=submission->id.slot();
            if(scheduler>=scheduler_requests_.size())scheduler_requests_.resize(scheduler+1,no_request_);
            const auto index=free_request_==no_request_ ? requests_.size() : free_request_;
            if(index==requests_.size())requests_.emplace_back();
            else free_request_=requests_[index].next_free;
            requests_[index].entry.emplace(std::move(pending));
            scheduler_requests_[scheduler]=index;
            ++request_count_;
            runtime_.scheduler().bind_http_request_diagnostic(submission->id,id);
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
        const auto found=std::find_if(requests_.begin(),requests_.end(),[&](const auto& slot){return slot.entry && slot.entry->transport_id==id;});
        if(found==requests_.end())return;
        const auto index=static_cast<std::size_t>(found-requests_.begin());
        auto& request=*found->entry;
        // Transport abort callbacks can re-enter while scheduler cancellation
        // is draining cleanup. Keep the request record visible for ownership,
        // but make the cancellation transition linear so the same producer
        // cannot be cancelled twice.
        if(request.cancellation_started)return;
        request.cancellation_started=true;
        runtime_.scheduler().capture_http_abort_diagnostic(request.scheduler_id,id);
        std::string error;
        if(request.scheduler_pending && !runtime_.scheduler().cancel(request.scheduler_id,error)){fail(error);return;}
        if(request.task_notification && !request.task_notification->cancel(error)){fail(error);return;}
        runtime_.scheduler().retire_http_request_diagnostic(request.scheduler_id,id);
        erase_request(index);
        if(vj::runtime::startup_trace_process_enabled())
            vj::runtime::startup_trace_process_metric("cpp.http.request.aborted",id);
        loop_.wake();
    }

    bool settle_request(std::size_t index,std::string& error,bool* rejected=nullptr){
        if(rejected)*rejected=false;
        auto* found=request_at(index);
        if(!found){error="HTTP request identity is stale";return false;}
        auto& request=*found;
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
            request.task_notification=runtime_.scheduler().watch_external_task(
                request.task,error,{0,index,request.transport_id});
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
        const bool profile = vj::runtime::runtime_diagnostic_config().http_profile_set && http_profile_samples_ < 64;
        using Clock=std::chrono::steady_clock;
        const auto profile_start = profile ? Clock::now() : Clock::time_point{};
        auto output=values_->read_response(*runtime_.tasks(),request.task,error);
        if(!output)return false;
        const auto profile_read_end = profile ? Clock::now() : Clock::time_point{};
        const auto status = output->status;
        const auto transport_id=request.transport_id;
        if(!transport_->respond(transport_id,std::move(*output),error))return false;
        // Per-request stderr is a bounded diagnostic sample only. The full
        // phase distribution is persisted by the component cost profile; an
        // unbounded line stream must never be allowed to perturb the HTTP
        // scheduler or its shutdown/drain protocol under load.
        if (profile) {
            const auto profile_end = Clock::now();
            ++http_profile_samples_;
            const auto ms=[](auto start,auto end){return std::chrono::duration<double,std::milli>(end-start).count();};
            std::fprintf(stderr,"[VJ_HTTP_PROFILE] component_http_phase read_response_ms=%.3f respond_ms=%.3f\n",
                ms(profile_start,profile_read_end),ms(profile_read_end,profile_end));
        }
        if(access_log_enabled_){
            std::fprintf(stdout, "%s %s %u req=%s\n", log_field(request.method).c_str(),
                         log_field(request.path).c_str(), status, log_field(request.request_id).c_str());
        }
        mark_completed(request);
        observe_response_completion(transport_id);
        return true;
    }

    bool reject_request(std::size_t index,std::string& error){
        auto* request=request_at(index);
        if(!request){error="HTTP request identity is stale";return false;}
        const auto transport_id=request->transport_id;
        if(!transport_ || !transport_->respond(transport_id,
            HttpTransportResponse{500,{{"content-type","application/json"}},
                "{\"error\":\"internal_error\"}"},error))return false;
        mark_completed(*request);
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
        const auto scheduler=id.slot();
        if(scheduler>=scheduler_requests_.size())return;
        const auto index=scheduler_requests_[scheduler];
        auto* found=request_at(index);
        if(!found || !found->scheduler_pending || !same(found->scheduler_id,id))return;
        if(vj::runtime::startup_trace_process_enabled())
            vj::runtime::startup_trace_process_metric("cpp.http.scheduler.terminal",found->transport_id);
        found->scheduler_pending=false;
        scheduler_requests_[scheduler]=no_request_;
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
                    log_field(*detail,512).c_str());
            } else if (!pump_.terminal_error().empty()) {
                std::fprintf(stderr,
                    "[component-http] request scheduler failed: method=%s path=%s req=%s transport=%llu error=%s\n",
                    log_field(found->method).c_str(), log_field(found->path).c_str(),
                    log_field(found->request_id).c_str(),
                    static_cast<unsigned long long>(found->transport_id),
                    log_field(pump_.terminal_error(),512).c_str());
            }
            const auto transport_id=found->transport_id;
            const bool responded=transport_ && transport_->respond(transport_id,
                HttpTransportResponse{500,{{"content-type","application/json"}},
                    "{\"error\":\"internal_error\"}"},response_error);
            mark_completed(*found);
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

    bool drain_external_notifications(std::string& error){
        while(auto token=runtime_.scheduler().pop_external_notification(error)){
            const auto route=token->route();
            auto* request=request_at(route.slot);
            if(!request || request->transport_id!=route.generation ||
               request->task_notification.get()!=token.get())continue;
            request->task_notification.reset();
            bool rejected=false;
            if(!settle_request(route.slot,error,&rejected)){
                if(!rejected)return false;
                error.clear();
                if(!reject_request(route.slot,error))return false;
            }
        }
        return error.empty();
    }

    bool drain(std::string& error,const HostLoop::DrainContext& loop_drain_context={}){
        if(!owner(error))return false;
        if(pumping_){error="HTTP job coordinator cannot pump recursively";return false;}
#ifndef _WIN32
        if (state_ == State::Open && connection_handoff_ &&
            connection_handoff_->drain_requested_.load(std::memory_order_acquire) &&
            !begin_drain(error)) return false;
        if (state_ == State::Open && connection_handoff_) connection_handoff_->adopt_pending(*this);
#endif
        if (state_ == State::Open && worker_drain_requested_.load(std::memory_order_acquire) &&
            !begin_drain(error)) return false;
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
            if(!drain_external_notifications(error))return false;
        }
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
        if(!drain_external_notifications(error))return false;
        reap_completed_requests();
        if(!pump_.collect_if_due(error,request_count_!=0))return false;
#ifndef _WIN32
        // Startup may await host work before reaching the HTTP effect.
        // Publish ingress only after the scheduler has admitted that effect.
        if (state_ == State::Open && handoff_ready_) {
            auto ready = std::exchange(handoff_ready_, {});
            if (!ready(error)) return false;
        }
        if (state_ == State::Open && worker_ready_) {
            auto ready = std::exchange(worker_ready_, {});
            ready(port());
        }
#endif
        if(state_==State::Failed){error.assign(failure_.data(),failure_size_);return false;}
        if(state_==State::Draining && !request_count_ && output_drained_ && service_task_ && service_task_->pending()){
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
        if(state_==State::Draining && !request_count_ && source_finished_){state_=State::Closed;if(loop_work_){loop_.release_work();loop_work_=false;}}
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
        loop_.watch_with_context(this,[this](const HostLoop::DrainContext& context){
            if(state_==State::Failed)return;
            std::string detail;if(!drain(detail,context))fail(detail);
        });watched_=true;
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
        loop_.watch_with_context(this,[this](const HostLoop::DrainContext& context){
            if(state_==State::Failed)return;
            std::string detail;if(!drain(detail,context))fail(detail);
        });watched_=true;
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
    std::size_t pending_count()const noexcept{return request_count_;}
    unsigned port()const noexcept{return transport_?transport_->port():0;}
    void request_worker_drain() noexcept {
        worker_drain_requested_.store(true,std::memory_order_release);
        loop_.wake();
    }
    bool start(std::uint32_t entry,std::string& error,bool listen_on_owner=false,
        bool reuse_port_listener=false,
        std::shared_ptr<HttpWorkerListenerBinding> worker_listener_binding={},
        std::function<void(unsigned)> worker_ready={}){
        if(!owner(error) || state_!=State::New){if(error.empty())error="HTTP job coordinator requires a new owner";return false;}
        if (reuse_port_listener && !listen_on_owner) {
            error = "reuse-port HTTP listeners require their execution owner loop";
            return false;
        }
        if (reuse_port_listener && (!worker_listener_binding || !worker_ready)) {
            error = "reuse-port HTTP listeners require shared binding and readiness";
            return false;
        }
        listen_on_owner_ = listen_on_owner;
        reuse_port_listener_ = reuse_port_listener;
        worker_listener_binding_ = std::move(worker_listener_binding);
        worker_ready_ = std::move(worker_ready);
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
    bool start_for_handoff(std::uint32_t entry, std::string& error,
        std::function<bool(std::string&)> ready = {}) {
        if (!owner(error) || state_ != State::New) {
            if (error.empty()) error = "HTTP handoff requires a new coordinator";
            return false;
        }
        handoff_mode_ = true;
        handoff_ready_ = std::move(ready);
        if (start(entry, error)) return true;
        handoff_ready_ = {};
        handoff_endpoint_.reset();
        handoff_mode_ = false;
        return false;
    }
    const std::optional<std::pair<std::string, unsigned>>& handoff_endpoint() const noexcept {
        return handoff_endpoint_;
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
    bool adopt_connection(int descriptor, std::string& error, bool configured = false) {
        if (!owner(error)) return false;
        if (!handoff_endpoint_ || state_ != State::Open || !transport_) {
            error = "HTTP connection handoff requires an open coordinator";
            return false;
        }
        return configured ? transport_->adopt_configured_connection(descriptor, error)
                          : transport_->adopt_connection(descriptor, error);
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
        try {
            transport_->drain([this]{output_drained_=true;loop_.wake();});
        } catch (const std::exception& exception) {
            error=exception.what();
            return false;
        }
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
        for(auto& slot:requests_){
            if(!slot.entry)continue;
            auto& request=*slot.entry;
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
        clear_requests();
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
        aborted_admissions_.clear();
        if(source_id_){std::string detail;if(!runtime_.scheduler().cancel(*source_id_,detail)){error=detail;return false;}source_id_.reset();source_cancelled_=true;}
        if(service_task_)service_task_->cancel();
        if(transport_)transport_->close();state_=State::Closed;if(loop_work_){loop_.release_work();loop_work_=false;}return true;
    }
};

} // namespace vj::engine::cpp
