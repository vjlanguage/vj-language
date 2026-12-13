#pragma once
#include "vj/http_request_body_limit.hpp"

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
#include <map>
#include <set>
#include <bit>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace vj::engine::cpp {

class ComponentHttpLiveResponseExchange {
public:
    using EndCompletion = std::function<void(std::shared_ptr<NativeResource>)>;
    virtual ~ComponentHttpLiveResponseExchange() = default;
    virtual bool write_head(HttpTransportResponseHead head, std::string& error) = 0;
    virtual bool write(HttpTransportText chunk, std::string& error) = 0;
    virtual bool externally_ended() const { return false; }
    virtual bool wait_drain(std::function<void(bool)> callback, std::string& error) = 0;
    virtual bool end(HttpTransportResponseHead head, HttpTransportText chunk, std::string& error) = 0;
    virtual bool end_with_callback(HttpTransportResponseHead, HttpTransportText, EndCompletion,
        std::string& error) {
        error = "response end callbacks require a Node external ServerResponse";
        return false;
    }
    virtual bool write_information(std::int64_t status,
        std::vector<std::pair<HttpTransportText, HttpTransportText>> headers,
        std::string& error, HttpTransport::InformationCompletion callback) = 0;
    virtual bool add_trailers(std::vector<std::pair<HttpTransportText, HttpTransportText>> headers,
        std::string& error) = 0;
    virtual bool destroy() = 0;
    virtual bool next() = 0;
    virtual bool next_with_headers(
        std::int64_t status,
        std::vector<std::pair<HttpTransportText, HttpTransportText>> headers,
        std::string& error) = 0;
    virtual bool next_with_error(std::int64_t, std::vector<std::pair<HttpTransportText, HttpTransportText>>,
        std::int64_t, std::string, std::string&) { return false; }
    virtual bool send_file(HttpTransportResponseHead head, std::string path,
        HttpTransport::FileCompletion callback, std::string& error,
        bool remove_file_after_open = false, bool* committed = nullptr) = 0;
    virtual bool on_response_complete(HttpTransport::ResponseCompletion callback) = 0;
};

class ComponentNativeHttpLiveResponseExchange final : public ComponentHttpLiveResponseExchange {
    HttpTransport& transport_;
    const std::uint64_t request_;
public:
    ComponentNativeHttpLiveResponseExchange(HttpTransport& transport, std::uint64_t request)
        : transport_(transport), request_(request) {}

    bool write_head(HttpTransportResponseHead head, std::string& error) override {
        return transport_.write_head(request_, std::move(head), error);
    }
    bool write(HttpTransportText chunk, std::string& error) override {
        return transport_.write(request_, {}, std::move(chunk), error);
    }
    bool wait_drain(std::function<void(bool)> callback, std::string& error) override {
        return transport_.wait_writable(request_, std::move(callback), error);
    }
    bool end(HttpTransportResponseHead head, HttpTransportText chunk, std::string& error) override {
        return transport_.end(request_, std::move(head), std::move(chunk), error);
    }
    bool write_information(std::int64_t status,
        std::vector<std::pair<HttpTransportText, HttpTransportText>> headers,
        std::string& error, HttpTransport::InformationCompletion callback) override {
        return transport_.write_information(request_, status, std::move(headers), error,
            std::move(callback));
    }
    bool add_trailers(std::vector<std::pair<HttpTransportText, HttpTransportText>> headers,
        std::string& error) override {
        return transport_.add_trailers(request_, std::move(headers), error);
    }
    bool destroy() override { return transport_.destroy(request_); }
    bool next() override { return false; }
    bool next_with_headers(
        std::int64_t,
        std::vector<std::pair<HttpTransportText, HttpTransportText>>, std::string&) override {
        return false;
    }
    bool send_file(HttpTransportResponseHead head, std::string path,
        HttpTransport::FileCompletion callback, std::string& error,
        bool remove_file_after_open = false, bool* committed = nullptr) override {
        return transport_.send_file(request_, std::move(head), std::move(path),
            std::move(callback), error, remove_file_after_open, committed);
    }
    bool on_response_complete(HttpTransport::ResponseCompletion callback) override {
        return transport_.on_response_complete(request_, std::move(callback));
    }
};

#ifndef _WIN32
struct HttpWorkerListenerBinding {
    std::mutex mutex;
    const std::size_t worker_count;
    std::vector<std::shared_ptr<ComponentHttpServerGroup>> groups;
    std::vector<std::optional<std::size_t>> source_counts;
    std::vector<std::weak_ptr<NativeCompletionWake>> wakes;
    std::string failure;
    explicit HttpWorkerListenerBinding(std::size_t count=1)
        : worker_count(count), source_counts(count), wakes(count) {}
    void fail_locked(std::string_view reason) {
        if (failure.empty()) failure = reason;
        for (const auto& weak : wakes) if (const auto wake = weak.lock()) wake->notify();
    }
    void source_finished(std::size_t worker, std::size_t count) {
        std::lock_guard lock(mutex);
        source_counts[worker] = count;
        if (groups.size() > count) fail_locked("HTTP worker source finished before joining every listener group");
    }
};
#endif

// HTTP ownership for the replacement runtime. Transport ids are translated
// directly to scheduler ids and fulfilled Task values.
class ComponentHttpJobCoordinator final {
    friend struct ComponentHttpJobCoordinatorTestAccess;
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
    struct ServerEvents {
        std::deque<std::uint64_t> pending;
        std::unordered_map<std::uint64_t, ComponentTaskStore::Scope> admitted;
        std::unique_ptr<ComponentServiceTask> waiter;
        unsigned result_word = 0;
    };
    bool deliver_server_event(ServerEvents& events, std::string& error) {
        if (!events.waiter || events.pending.empty()) return true;
        // Parsed requests run through their synchronous callbacks before user
        // data listeners. A partial header or a suspended handler must not block input.
        const auto kind = events.pending.front() & 7u;
        const auto socket = events.pending.front() >> 3;
        if (kind == 5u || kind == 3u) {
            const auto found = events.admitted.find(socket);
            if (found != events.admitted.end()) {
                if (kind == 5u && runtime_.scheduler().scope_has_ready_jobs(found->second)) return true;
                events.admitted.erase(found);
            }
        }
        auto output = ValueConstruction::create(runtime_.program()->shapes(),runtime_.roots(),events.result_word,error);
        if (!output || !output->write({},std::array<std::uint64_t,1>{events.pending.front()},error) ||
            !events.waiter->fulfill(*output,error)) return false;
        events.pending.pop_front();
        events.waiter.reset();
        return true;
    }
    struct Listener {
        std::shared_ptr<ServerEvents> events;
        std::shared_ptr<ComponentHttpServerRegistry::Server> server;
        std::unique_ptr<HttpTransport> transport;
        std::unique_ptr<ComponentServiceTask> service_task;
        std::unique_ptr<ComponentServiceTask> readiness_task;
        unsigned handle_word = 0;
        bool local_closed = false;
        unsigned handler_signature = 0;
        VjValue handler{};
        std::optional<ComponentJobScheduler::CallablePlan> handler_plan;
        vj::cpp_runtime::HttpMultipartFramingLimits multipart_limits;
        std::size_t requests = 0;
        bool output_drained = false;
        bool live = false;
    };
    struct InformationTask {
        std::uint64_t id = 0;
        std::unique_ptr<ComponentServiceTask> task;
    };
    struct DrainTask {
        std::uint64_t id = 0;
        std::unique_ptr<ComponentServiceTask> task;
    };
    struct Request {
        enum class BodyReadMode { None, Chunks, Collect };
        Listener* listener = nullptr;
        ComponentTaskStore::Scope scope;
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
        std::uint64_t live_token = 0;
        std::unique_ptr<ComponentServiceTask> file_task;
        std::vector<InformationTask> information_tasks;
        std::vector<DrainTask> drain_tasks;
        std::unique_ptr<ComponentServiceTask> end_callback_task;
        unsigned end_callback_completion_word = 0;
        bool handler_done = false;
        bool transport_done = false;
        bool headers_sent = false;
        bool ending = false;
        bool file_failed_after_commit = false;
        bool terminal_file_completion_delivered = false;
        bool scope_abort_pending = false;
        bool body_rejection_delivered = false;
        unsigned response_status = 200;
        std::uint64_t body_stream_token = 0;
        std::shared_ptr<HttpTransportRequestBodyStream> body_stream;
        BodyReadMode body_read_mode = BodyReadMode::None;
        std::deque<std::unique_ptr<ComponentServiceTask>> body_chunk_tasks;
        std::unique_ptr<ComponentServiceTask> body_collect_task;
        std::string body_collect_data;
        std::shared_ptr<ComponentHttpLiveResponseExchange> live_response;
    };
    ComponentJobRuntime& runtime_;
    ComponentRuntimeGenerationOwner::Lease generation_;
    HostLoop& loop_;
    std::unique_ptr<ComponentHttpValues> values_;
    std::shared_ptr<ComponentHttpServerRegistry> server_registry_;
    std::vector<std::unique_ptr<Listener>> listeners_;
    std::unique_ptr<Listener> external_live_listener_;
    void (*external_live_wakeup_)(void*) noexcept = nullptr;
    void* external_live_wakeup_context_ = nullptr;
    std::uint64_t next_external_request_id_ = 1;
    ComponentJobPump::Turn last_turn_ = ComponentJobPump::Turn::Complete;
    bool listen_on_owner_ = false;
    bool reuse_port_listener_ = false;
    std::shared_ptr<HttpWorkerListenerBinding> worker_listener_binding_;
    std::function<void(unsigned)> worker_ready_;
    std::size_t worker_index_ = 0, source_listen_count_ = 0;
    ComponentTaskStore::Scope source_scope_;
    std::string worker_failure_;
    std::atomic<bool> worker_drain_requested_{false};
#ifndef _WIN32
    bool handoff_mode_ = false;
    std::optional<std::pair<std::string, unsigned>> handoff_endpoint_;
    std::shared_ptr<ConnectionHandoff> connection_handoff_;
    std::function<bool(std::string&)> handoff_ready_;
#endif
    std::shared_ptr<Wake> wake_;
    ComponentJobPump pump_;
    static constexpr std::size_t no_request_=std::numeric_limits<std::size_t>::max();
    struct RequestSlot {
        std::optional<Request> entry;
        std::size_t next_free=no_request_;
    };
    std::deque<RequestSlot> requests_;
    std::vector<std::size_t> scheduler_requests_;
    std::unordered_map<std::uint64_t,std::size_t> live_requests_;
    std::unordered_map<std::uint64_t,std::size_t> body_stream_requests_;
    std::uint64_t next_live_token_ = 1;
    std::uint64_t next_body_stream_token_ = 1;
    std::uint64_t next_live_information_task_ = 1;
    std::uint64_t next_live_drain_task_ = 1;
    std::shared_ptr<int> callback_lifetime_ = std::make_shared<int>(0);
    std::size_t free_request_=no_request_,request_count_=0,completed_count_=0;
    // A transport abort can be delivered while submit() is still moving a
    // scheduler submission into the request table. Keep that admission
    // window explicitly cancellable; otherwise the connection disappears
    // before its scheduler id is visible and the handler becomes orphaned.
    using TransportIdentity = std::pair<std::size_t, std::uint64_t>;
    std::map<TransportIdentity, ComponentJobScheduler::Id> pending_admissions_;
    std::set<TransportIdentity> aborted_admissions_;
    // A request value crosses into scheduler admission before its Request
    // record can be published. Keep that producer value in an explicit root
    // slot for the whole admission window; the ordinary request list owns it
    // only after submit_callable has returned successfully.
    std::vector<std::shared_ptr<ComponentOwnedValue>> pending_inputs_;
    RootSource collection_root_source_{};
    std::optional<ComponentJobScheduler::Id> source_id_;
    VjValue source_task_{};
    std::shared_ptr<std::vector<std::uint64_t>> synchronous_source_result_;
    unsigned source_result_word_=0;
    struct EmbeddedSynchronousRoot {
        ComponentJobScheduler::Id id;
        ComponentTaskStore::Scope scope;
        VjValue task{};
        std::shared_ptr<std::vector<std::uint64_t>> result;
        bool completed=false;
        ComponentTaskStore::FailureKind failure=ComponentTaskStore::FailureKind::None;
        std::shared_ptr<ComponentOwnedValue> failure_value;
        std::string diagnostic;
    };
    std::optional<EmbeddedSynchronousRoot> embedded_synchronous_root_;
    State state_=State::New;
    bool pumping_=false,watched_=false,source_finished_=false,source_cancelled_=false,loop_work_=false;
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
        if (owner.source_task_.tag != VJ_VALUE_INVALID &&
            !sink(sink_context, std::span(&owner.source_task_, 1), error)) return false;
        if(owner.embedded_synchronous_root_ &&
            owner.embedded_synchronous_root_->task.tag!=VJ_VALUE_INVALID &&
            !sink(sink_context,std::span(&owner.embedded_synchronous_root_->task,1),error))return false;
        for (const auto& listener : owner.listeners_) {
            if (!listener) continue;
            const VjValue service = listener->service_task ? listener->service_task->task() : VjValue{};
            for (const auto& root : {service, listener->handler})
                if (root.tag != VJ_VALUE_INVALID && !sink(sink_context, std::span(&root, 1), error)) return false;
        }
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
        auto* listener = slot.entry->listener;
        const auto scheduler=slot.entry->scheduler_id.slot();
        if(scheduler_requests_[scheduler]==index)scheduler_requests_[scheduler]=no_request_;
        if(slot.entry->completed)--completed_count_;
        if (slot.entry->live_token) live_requests_.erase(slot.entry->live_token);
        if (slot.entry->body_stream_token) {
            body_stream_requests_.erase(slot.entry->body_stream_token);
            server_registry_->erase_request_body_stream(slot.entry->body_stream_token);
        }
        slot.entry.reset();
        slot.next_free=free_request_;
        free_request_=index;
        --request_count_;
        --listener->requests;
    }
    void clear_requests() noexcept {
        for (auto& listener : listeners_) if (listener) listener->requests = 0;
        requests_.clear();scheduler_requests_.clear();live_requests_.clear();body_stream_requests_.clear();
        server_registry_->clear_request_body_streams();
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
    void fail(std::string_view reason, bool log_http_failure = true) noexcept {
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
            if (log_http_failure) std::fprintf(stderr,"[component-http] %s\n",field.data());
        }
        state_=State::Failed;
        if (worker_listener_binding_) try {
            std::lock_guard lock(worker_listener_binding_->mutex);
            worker_listener_binding_->fail_locked(reason);
        } catch (...) {}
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
        for (auto& listener : listeners_) {
            if (!listener) continue;
            if (listener->service_task) try { listener->service_task->cancel(); } catch (...) {}
            if (listener->readiness_task) try { listener->readiness_task->cancel(); } catch (...) {}
            if (listener->transport) try { listener->transport->close(); } catch (...) {}
        }
        if(watched_)try {loop_.cancel_wakeup(this);} catch (...) {}
        if(loop_work_){try {loop_.release_work();} catch (...) {} loop_work_=false;}
    }

    bool begin_listener_drain(Listener& listener, std::int64_t milliseconds, std::string& error) {
        using Registry = ComponentHttpServerRegistry;
        if (listener.server->phase != Registry::Phase::Listening) return true;
        if (milliseconds < -1) { error = "HTTP close deadline must be nonnegative"; return false; }
        if (milliseconds >= 0) {
            const auto now = std::chrono::steady_clock::now();
            const auto maximum = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::time_point::max() - now).count();
            if (milliseconds > maximum) { error = "HTTP close deadline exceeds the monotonic clock range"; return false; }
            listener.server->deadline = now + std::chrono::milliseconds(milliseconds);
        }
        listener.server->phase = Registry::Phase::Draining;
        listener.output_drained = false;
        listener.transport->drain([this, target = &listener] { target->output_drained = true; loop_.wake(); });
        loop_.wake();
        return true;
    }

    bool request_listener_drain(Listener& listener, std::int64_t milliseconds, std::string& error) {
        const auto group = listener.server->group;
        if (!group) return begin_listener_drain(listener,milliseconds,error);
        if (milliseconds < -1) { error = "HTTP close deadline must be nonnegative"; return false; }
        std::optional<std::chrono::steady_clock::time_point> deadline;
        if (milliseconds >= 0) {
            const auto now = std::chrono::steady_clock::now();
            const auto maximum = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::time_point::max() - now).count();
            if (milliseconds > maximum) { error = "HTTP close deadline exceeds the monotonic clock range"; return false; }
            deadline = now + std::chrono::milliseconds(milliseconds);
        }
        {
            std::lock_guard lock(group->mutex);
            if (group->phase == ComponentHttpServerGroup::Phase::Listening ||
                group->phase == ComponentHttpServerGroup::Phase::Binding) {
                group->phase = ComponentHttpServerGroup::Phase::Draining;
                group->deadline = deadline;
                group->wake_locked();
            }
        }
        return synchronize_listener(listener,error);
    }

    bool drain_worker_failure(std::string_view reason, std::string& error) {
        const bool first_failure = worker_failure_.empty();
        if (first_failure) worker_failure_ = reason;
        for (auto& target : listeners_) {
            if (!target) continue;
            auto& listener = *target;
            if (listener.readiness_task) {
                if (listener.readiness_task->pending() && !listener.readiness_task->reject(worker_failure_,error)) return false;
                listener.readiness_task.reset();
            }
            if (const auto group = listener.server->group) {
                std::lock_guard lock(group->mutex);
                // Failed startup has no execution owner for unbound members.
                // Every bound member still acknowledges its own cleanup.
                bool changed = false;
                if (group->phase == ComponentHttpServerGroup::Phase::Binding ||
                    group->phase == ComponentHttpServerGroup::Phase::Listening) {
                    group->phase = ComponentHttpServerGroup::Phase::Draining;
                    group->deadline.reset();
                    changed = true;
                }
                for (std::size_t index = 0; index < group->bound.size(); ++index) {
                    if (!group->bound[index] && !group->drained[index]) {
                        group->drained[index] = true; changed = true;
                    }
                }
                if (changed) group->wake_locked();
            }
            if (!request_listener_drain(listener,-1,error)) return false;
        }
        if (first_failure) loop_.wake();
        return true;
    }

    bool synchronize_listener(Listener& listener, std::string& error) {
        const auto group = listener.server->group;
        if (!group) return true;
        ComponentHttpServerGroup::Phase phase;
        std::optional<std::chrono::steady_clock::time_point> deadline;
        bool exceeded;
        {
            std::lock_guard lock(group->mutex);
            phase = group->phase; deadline = group->deadline; exceeded = group->deadline_exceeded;
        }
        if (phase == ComponentHttpServerGroup::Phase::Binding) return true;
        if (listener.readiness_task) {
            auto output = ValueConstruction::create(runtime_.program()->shapes(),runtime_.roots(),listener.handle_word,error);
            if (!output || !server_registry_->publish(listener.server,*output,error) ||
                !listener.readiness_task->fulfill(*output,error)) return false;
            listener.readiness_task.reset();
            loop_.wake();
        }
        if (phase == ComponentHttpServerGroup::Phase::Draining &&
            listener.server->phase == ComponentHttpServerRegistry::Phase::Listening) {
            if (!begin_listener_drain(listener,-1,error)) return false;
            listener.server->deadline = deadline;
        }
        if (phase == ComponentHttpServerGroup::Phase::Closed) listener.server->deadline_exceeded = exceeded;
        return true;
    }

    Request* live_request(std::uint64_t token) noexcept {
        const auto found = live_requests_.find(token);
        return found == live_requests_.end() ? nullptr : request_at(found->second);
    }

    Request* body_stream_request(std::uint64_t token) noexcept {
        const auto found = body_stream_requests_.find(token);
        return found == body_stream_requests_.end() ? nullptr : request_at(found->second);
    }

    void finish_live_request(Request& request) {
        if (request.handler_done && request.transport_done && !request.file_task &&
            request.information_tasks.empty() && request.drain_tasks.empty() &&
            !request.end_callback_task &&
            !request.scope_abort_pending &&
            (!request.cancellation_started || !runtime_.scheduler().retains_scope(request.scope)))
            mark_completed(request);
    }

    void settle_live_handler(Request& request, bool rejected = false) {
        request.handler_done = true;
        if (rejected && !request.transport_done && request.file_task) {
            request.ending = true;
            if (request.live_response) request.live_response->destroy();
        }
        if (request.live_response && !request.transport_done && !request.ending && !request.file_task &&
            (rejected || !request.headers_sent) && !request.live_response->externally_ended()) {
            std::string error;
            request.ending = true;
            if (request.headers_sent) {
                request.live_response->destroy();
            } else if (request.live_response->end({500,{{"content-type","application/json"}},std::nullopt},
                    HttpTransportText("{\"error\":\"internal_error\"}"),error)) {
                request.headers_sent = true;
                request.response_status = 500;
            }
        }
        finish_live_request(request);
    }

    void complete_live_transport(std::uint64_t token,HttpTransportTerminal result) {
        auto* request = live_request(token);
        if (!request || request->transport_done) return;
        request->transport_done = true;
        if (result == HttpTransportTerminal::aborted && !request->file_failed_after_commit) {
            if (request->listener == external_live_listener_.get()) {
                // Node owns the exchange lifecycle; a closed socket does not cancel its route task.
            } else if (request->file_task || request->terminal_file_completion_delivered ||
                       request->body_rejection_delivered || request->body_collect_task || !request->body_chunk_tasks.empty()) {
                // Let pending reads receive the stream rejection before releasing their scope.
                request->scope_abort_pending = true;
            } else {
                abort(*request->listener,request->transport_id);
                request = live_request(token);
                if (!request) return;
            }
        } else if (result == HttpTransportTerminal::completed) {
            if (access_log_enabled_) {
                std::fprintf(stdout,"%s %s %u req=%s\n",log_field(request->method).c_str(),
                    log_field(request->path).c_str(),request->response_status,log_field(request->request_id).c_str());
            }
            observe_response_completion(request->transport_id);
        }
        finish_live_request(*request);
        loop_.wake();
    }

    void complete_live_end_callback(std::uint64_t token,
        std::shared_ptr<NativeResource> error_value) {
        auto* request = live_request(token);
        if (!request || !request->end_callback_task) return;
        std::string error;
        const auto completion_word = request->end_callback_completion_word;
        auto result = ValueConstruction::create(runtime_.program()->shapes(),runtime_.roots(),
            completion_word,error);
        const auto optional = component_optional_layout(*runtime_.program()->shapes(),
            completion_word - 1,error);
        if (!result || !optional) {
            fail(error.empty() ? "HTTP response end callback result construction failed" : error);
            return;
        }
        if (error_value) {
            auto value = values_->make_node_value(std::move(error_value),error);
            const unsigned path[]{optional->child};
            if (!value || !result->select({},optional->present,error) ||
                !result->adopt(path,*value,error)) {
                fail(error.empty() ? "HTTP response end error value construction failed" : error);
                return;
            }
        } else {
            std::vector<std::uint64_t> absent(runtime_.program()->shapes()->layouts()[completion_word - 1].words);
            if (absent.empty()) {
                fail("HTTP response end callback optional has no discriminator");
                return;
            }
            absent.front() = optional->absent;
            if (!result->write({},absent,error)) {
                fail(error.empty() ? "HTTP response end callback null construction failed" : error);
                return;
            }
        }
        auto task = std::move(request->end_callback_task);
        request->end_callback_completion_word = 0;
        if (!task->fulfill(*result,error)) {
            fail(error.empty() ? "HTTP response end callback Task fulfillment failed" : error);
            return;
        }
        loop_.wake();
    }

    void complete_live_file(std::uint64_t token,HttpTransportFileResult result) {
        auto* request = live_request(token);
        if (!request || !request->file_task) return;
        request->headers_sent = request->headers_sent || result.headers_sent;
        // A committed file read failure closes the socket, but its awaiting
        // handler still owns the transfer error and middleware continuation.
        request->file_failed_after_commit =
            result.state == HttpTransportFileResult::State::failed && result.headers_sent;
        request->terminal_file_completion_delivered =
            result.state != HttpTransportFileResult::State::failed || result.headers_sent;
        request->ending = request->terminal_file_completion_delivered;
        if (result.state == HttpTransportFileResult::State::completed)
            result.status = request->response_status;
        std::string error;
        auto value = values_->make_transfer(std::move(result),error);
        if (!value || !request->file_task->fulfill(*value,error)) { fail(error); return; }
        request->file_task.reset();
        if (request->handler_done) settle_live_handler(*request);
        loop_.wake();
    }

    void complete_live_information(std::uint64_t token, std::uint64_t task_id, bool written) {
        auto* request = live_request(token);
        if (!request) return;
        const auto pending = std::find_if(request->information_tasks.begin(),
            request->information_tasks.end(), [task_id](const auto& item) {
                return item.id == task_id;
            });
        if (pending == request->information_tasks.end()) return;
        std::string error;
        if (pending->task->pending()) {
            const auto cancelled = pending->task->cancellation_requested(error);
            if (!cancelled) {
                fail(error.empty() ? "HTTP informational response Task state failed" : error);
                return;
            }
            if (*cancelled) {
                pending->task->cancel();
            } else if (written) {
                if (!pending->task->fulfill(error)) {
                    fail(error.empty() ? "HTTP informational response Task fulfillment failed" : error);
                    return;
                }
            } else if (!pending->task->reject("HTTP informational response was not written", error)) {
                fail(error.empty() ? "HTTP informational response Task rejection failed" : error);
                return;
            }
        }
        request->information_tasks.erase(pending);
        finish_live_request(*request);
        loop_.wake();
    }

    void complete_live_drain(std::uint64_t token, std::uint64_t task_id, bool drained,
        std::string_view failure = "HTTP response closed before drain") {
        auto* request = live_request(token);
        if (!request) return;
        const auto pending = std::find_if(request->drain_tasks.begin(),
            request->drain_tasks.end(), [task_id](const auto& item) {
                return item.id == task_id;
            });
        if (pending == request->drain_tasks.end()) return;
        std::string error;
        if (pending->task->pending()) {
            const auto cancelled = pending->task->cancellation_requested(error);
            if (!cancelled) {
                fail(error.empty() ? "HTTP response drain Task state failed" : error);
                return;
            }
            if (*cancelled) {
                pending->task->cancel();
            } else if (drained) {
                if (!pending->task->fulfill(error)) {
                    fail(error.empty() ? "HTTP response drain Task fulfillment failed" : error);
                    return;
                }
            } else if (!pending->task->reject(failure, error)) {
                fail(error.empty() ? "HTTP response drain Task rejection failed" : error);
                return;
            }
        }
        request->drain_tasks.erase(pending);
        finish_live_request(*request);
        loop_.wake();
    }

    template<class Operands>
    bool complete_live_response(VJCompilerHostIdentity identity,unsigned result,unsigned result_word,
        const Operands& operands,ComponentValueAccess& frame,std::string& error) {
        using I = VJCompilerHostIdentity;
        const auto one = [&](std::size_t index) -> std::optional<std::uint64_t> {
            std::optional<std::uint64_t> payload;
            if (!frame.with_value(operands[index].value,[&](const auto& value) {
                const auto words = value.words();
                if (words.size() != 1) { error = "HTTP response operand is not one canonical word"; return false; }
                payload = words.front();
                return true;
            },error)) return {};
            return payload;
        };
        const auto token = one(0);
        if (!token) return false;
        auto* request = live_request(*token);
        const auto scope = runtime_.tasks()->current_scope(error);
        if (!error.empty()) return false;
        if (request && request->scope != scope) request = nullptr;
        const auto publish_bool = [&](bool value) {
            return frame.publish(result,std::array<std::uint64_t,1>{value},error);
        };
        if (identity == I::HttpLiveHeadersSent)
            return publish_bool(request && request->headers_sent);

        auto* transport = request && !request->transport_done ? request->live_response.get() : nullptr;
        if (identity == I::HttpLiveEndWithCallback || identity == I::HttpLiveEndWithHeadAndCallback) {
            auto task = ComponentServiceTask::create(runtime_.program()->shapes(),
                runtime_.references(),runtime_.roots(),runtime_.tasks(),result_word,error);
            if (!task) return false;
            const auto task_handle = task->task().payload;
            if (!transport || request->ending || request->file_task || request->end_callback_task) {
                if (!task->reject("HTTP response is no longer writable",error)) return false;
                return frame.publish(result,std::array<std::uint64_t,1>{task_handle},error);
            }
            const auto& task_type = runtime_.program()->shapes()->graph().nodes()[result_word - 1];
            if (task_type.kind != IR_TYPE_TASK || task_type.children.size() != 1) {
                error = "HTTP response end callback requires its checked Task result";
                return false;
            }
            const auto completion_word = runtime_.program()->shapes()->graph().identity(
                task_type.children[0]);
            if (!completion_word) {
                error = "HTTP response end callback result is not canonical";
                return false;
            }
            HttpTransportResponseHead head;
            std::size_t bytes_argument = 1;
            if (identity == I::HttpLiveEndWithHeadAndCallback) {
                const auto status = one(1);
                if (!status) return false;
                const auto headers = one(2);
                if (!headers) return false;
                auto decoded = values_->read_head(*status,*headers,error);
                if (!decoded) return false;
                head = std::move(*decoded);
                bytes_argument = 3;
            }
            const auto bytes_word = one(bytes_argument);
            if (!bytes_word) return false;
            auto chunk = values_->read_chunk(*bytes_word,error);
            if (!chunk) return false;
            const auto live_token = request->live_token;
            const auto response_status = head.status;
            request->end_callback_completion_word = *completion_word;
            request->end_callback_task = std::move(task);
            std::string detail;
            const bool accepted = transport->end_with_callback(std::move(head),std::move(*chunk),
                [this,life=std::weak_ptr(callback_lifetime_),live_token](auto error_value) {
                    if (!life.expired()) complete_live_end_callback(live_token,std::move(error_value));
                },detail);
            if (!accepted) {
                auto pending = std::move(request->end_callback_task);
                request->end_callback_completion_word = 0;
                if (!pending->reject(detail.empty() ? "HTTP response end callback is unsupported" : detail,
                    error)) return false;
            } else {
                if (!request->headers_sent) request->response_status = response_status;
                request->ending = true;
                request->headers_sent = true;
            }
            if (!frame.publish(result,std::array<std::uint64_t,1>{task_handle},error)) return false;
            if (accepted && request->handler_done) finish_live_request(*request);
            return true;
        }
        if (identity == I::HttpLiveDestroy) {
            if (transport && !request->ending) {
                request->ending = true;
                transport->destroy();
            }
            return true;
        }
        if (identity == I::HttpLiveNext) {
            if (!transport || request->ending) return publish_bool(false);
            auto exchange = request->live_response;
            request->ending = true;
            const bool advanced = exchange && exchange->next();
            if (!advanced) {
                request->ending = false;
                return publish_bool(false);
            }
            request->transport_done = true;
            request->live_response.reset();
            finish_live_request(*request);
            return publish_bool(advanced);
        }
        if (identity == I::HttpLiveNextWithHeaders) {
            std::int64_t status = 0;
            if (!frame.with_value(operands[1].value,[&](const auto& value) {
                if (value.words().size() != 1) { error = "HTTP next status is not one integer word"; return false; }
                status = std::bit_cast<std::int64_t>(value.words()[0]); return true;
            },error)) return false;
            const auto headers_word = one(2);
            if (!headers_word) return false;
            auto headers = values_->read_headers(*headers_word,error);
            if (!headers) return false;
            if (!transport || request->ending) return publish_bool(false);
            std::string detail;
            const bool advanced = request->live_response && request->live_response->next_with_headers(
                status,std::move(*headers),detail);
            if (!detail.empty()) {
                error = std::move(detail);
                return false;
            }
            if (!advanced) return publish_bool(false);
            request->ending = true;
            request->transport_done = true;
            request->live_response.reset();
            finish_live_request(*request);
            return publish_bool(true);
        }
        if (identity == I::HttpLiveNextWithError) {
            std::int64_t response_status = 0;
            if (!frame.with_value(operands[1].value,[&](const auto& value) {
                if (value.words().size() != 1) { error = "HTTP staged response status is not one integer word"; return false; }
                response_status = std::bit_cast<std::int64_t>(value.words()[0]); return true;
            },error)) return false;
            const auto headers_word = one(2);
            if (!headers_word) return false;
            auto headers = values_->read_headers(*headers_word,error);
            if (!headers) return false;
            std::int64_t error_status = 0;
            if (!frame.with_value(operands[3].value,[&](const auto& value) {
                if (value.words().size() != 1) { error = "HTTP next error status is not one integer word"; return false; }
                error_status = std::bit_cast<std::int64_t>(value.words()[0]); return true;
            },error)) return false;
            std::string message;
            if (!frame.with_value(operands[4].value,[&](const auto& value) {
                if (value.words().size() != 1) { error = "HTTP next error message is not one String handle"; return false; }
                const auto text = runtime_.heap()->string(
                    {VJ_VALUE_HEAP_HANDLE, runtime_.heap()->arena_id(), value.words()[0]}, error);
                if (!text) return false;
                message = *text;
                return true;
            },error)) return false;
            if (!transport || request->ending) return publish_bool(false);
            std::string detail;
            const bool advanced = request->live_response && request->live_response->next_with_error(
                response_status,std::move(*headers),error_status,std::move(message),detail);
            if (!detail.empty()) {
                error = std::move(detail);
                return false;
            }
            if (!advanced) return publish_bool(false);
            request->ending = true;
            request->transport_done = true;
            request->live_response.reset();
            finish_live_request(*request);
            return publish_bool(true);
        }
        if (identity == I::HttpLiveSendFile) {
            if (!values_) { error = "HTTP file transfer requires its admitted listener"; return false; }
            std::optional<HttpTransportResponse> file;
            if (transport && !request->ending && !request->file_task &&
                !frame.with_value(operands[1].value,[&](const auto& value) {
                    file = values_->read_response_words(value.words(),error);
                    return bool(file);
                },error)) return false;
            auto task = ComponentServiceTask::create(runtime_.program()->shapes(),runtime_.references(),
                runtime_.roots(),runtime_.tasks(),result_word,error);
            if (!task) return false;
            const auto handle = task->task().payload;
            std::string detail;
            bool committed = false;
            if (file && transport->send_file({file->status,std::move(file->headers),std::nullopt},
                    std::move(file->file_path),
                    [this,life=std::weak_ptr(callback_lifetime_),id=*token](auto transfer) {
                        if (!life.expired()) complete_live_file(id,std::move(transfer));
                    },detail,file->remove_file_after_open,&committed)) {
                request->file_task = std::move(task);
                request->response_status = file->status;
                request->headers_sent = request->headers_sent || committed;
            } else {
                const auto state = transport ? HttpTransportFileResult::State::failed : HttpTransportFileResult::State::aborted;
                auto value = values_->make_transfer({state,transport ? 500U : 0U,
                    detail.empty() ? "HTTP exchange is no longer writable" : std::move(detail),
                    request && request->headers_sent},error);
                if (!value || !task->fulfill(*value,error)) return false;
            }
            return frame.publish(result,std::array<std::uint64_t,1>{handle},error);
        }
        if (identity == I::HttpLiveWriteInformation) {
            const auto status = one(1);
            if (!status) return false;
            const auto headers_word = one(2);
            if (!headers_word) return false;
            auto headers = values_->read_headers(*headers_word,error);
            if (!headers) return false;
            auto task = ComponentServiceTask::create(runtime_.program()->shapes(),
                runtime_.references(),runtime_.roots(),runtime_.tasks(),result_word,error);
            if (!task) return false;
            const auto task_handle = task->task().payload;
            if (!request || !transport || request->ending || request->file_task) {
                if (!task->reject("HTTP response is no longer writable", error)) return false;
                return frame.publish(result,std::array<std::uint64_t,1>{task_handle},error);
            }
            const auto code = std::bit_cast<std::int64_t>(*status);
            const auto task_id = next_live_information_task_++;
            const auto live_token = request->live_token;
            std::string detail;
            (void)transport->write_information(code,std::move(*headers),detail,
                [this,life=std::weak_ptr(callback_lifetime_),live_token,task_id](bool written) {
                    if (!life.expired()) complete_live_information(live_token,task_id,written);
                });
            if (!detail.empty()) {
                error = std::move(detail);
                return false;
            }
            request->information_tasks.push_back({task_id,std::move(task)});
            return frame.publish(result,std::array<std::uint64_t,1>{task_handle},error);
        }
        if (identity == I::HttpLiveWaitDrain) {
            auto task = ComponentServiceTask::create(runtime_.program()->shapes(),
                runtime_.references(),runtime_.roots(),runtime_.tasks(),result_word,error);
            if (!task) return false;
            const auto task_handle = task->task().payload;
            if (!request || !transport || request->ending || request->file_task) {
                if (!task->reject("HTTP response is no longer writable", error)) return false;
                return frame.publish(result,std::array<std::uint64_t,1>{task_handle},error);
            }
            if (next_live_drain_task_ == 0 ||
                next_live_drain_task_ == std::numeric_limits<std::uint64_t>::max()) {
                error = "HTTP response drain Task identity exhausted";
                return false;
            }
            const auto task_id = next_live_drain_task_++;
            const auto live_token = request->live_token;
            request->drain_tasks.push_back({task_id,std::move(task)});
            std::string detail;
            const bool registered = transport->wait_drain(
                [this,life=std::weak_ptr(callback_lifetime_),live_token,task_id](bool drained) {
                    if (!life.expired()) complete_live_drain(live_token,task_id,drained);
                }, detail);
            if (!registered) {
                complete_live_drain(live_token,task_id,false,
                    detail.empty() ? "could not wait for HTTP response drain" : detail);
            }
            return frame.publish(result,std::array<std::uint64_t,1>{task_handle},error);
        }
        if (!transport || request->ending || request->file_task) return publish_bool(false);
        if (identity == I::HttpLiveAddTrailers) {
            const auto headers_word = one(1);
            if (!headers_word) return false;
            auto headers = values_->read_headers(*headers_word,error);
            if (!headers) return false;
            std::string detail;
            const bool accepted = transport->add_trailers(std::move(*headers),detail);
            if (!detail.empty()) {
                error = std::move(detail);
                return false;
            }
            return publish_bool(accepted);
        }
        HttpTransportResponseHead head;
        if (identity == I::HttpLiveWriteHead || identity == I::HttpLiveSend) {
            const auto status = one(1);
            if (!status) return false;
            const auto headers = one(2);
            if (!headers) return false;
            auto decoded = values_->read_head(*status,*headers,error);
            if (!decoded) return false;
            head = std::move(*decoded);
        }
        const auto status = head.status;
        std::string detail;
        bool accepted = false;
        if (identity == I::HttpLiveWriteHead) {
            accepted = transport->write_head(std::move(head),detail);
        } else {
            const auto bytes = one(identity == I::HttpLiveSend ? 3 : 1);
            if (!bytes) return false;
            auto chunk = values_->read_chunk(*bytes,error);
            if (!chunk) return false;
            if (identity == I::HttpLiveWrite) {
                const bool commits = !chunk->view().empty();
                accepted = transport->write(std::move(*chunk),detail);
                if (!commits) return publish_bool(accepted);
            } else
                accepted = transport->end(std::move(head),std::move(*chunk),detail);
        }
        if (accepted || (identity == I::HttpLiveWrite && detail.empty())) {
            if (!request->headers_sent) request->response_status = status;
            request->headers_sent = true;
            request->ending = identity == I::HttpLiveEnd || identity == I::HttpLiveSend;
        }
        return publish_bool(accepted);
    }

    bool fulfill_request_body_task(ComponentServiceTask& task,std::string_view bytes,
        std::string& error) {
        auto value=ValueConstruction::create(runtime_.program()->shapes(),runtime_.roots(),
            values_->request_body_bytes_word(),error);
        if(!value)return false;
        const auto* data=reinterpret_cast<const std::uint8_t*>(bytes.data());
        if(!values_->write_request_body_bytes(*value,std::span<const std::uint8_t>(data,bytes.size()),error))
            return false;
        return task.fulfill(*value,error);
    }

    bool reject_request_body_task(ComponentServiceTask& task,std::string_view reason,
        std::shared_ptr<NativeResource> rejection_value,std::string& error){
        if(!rejection_value)return task.reject(reason,error);
        auto value=values_->make_node_value(std::move(rejection_value),error);
        return value && task.reject_value(*value,error);
    }

    bool settle_request_body_reads(std::string& error) {
        bool progressed=false;
        for(auto& slot:requests_){
            if(!slot.entry || !slot.entry->body_stream)continue;
            auto& request=*slot.entry;
            if(request.body_read_mode==Request::BodyReadMode::Chunks){
                while(!request.body_chunk_tasks.empty()){
                    auto& task=*request.body_chunk_tasks.front();
                    if(task.pending()){
                        const auto cancelled=task.cancellation_requested(error);
                        if(!cancelled)return false;
                        if(*cancelled){task.cancel();request.body_chunk_tasks.pop_front();progressed=true;continue;}
                    }
                    std::string chunk,reason;
                    std::shared_ptr<NativeResource> rejection_value;
                    const auto state=request.body_stream->read(chunk,reason,&rejection_value);
                    if(state==HttpTransportRequestBodyStream::ReadState::Pending)break;
                    if(state==HttpTransportRequestBodyStream::ReadState::Aborted){
                        if(!reject_request_body_task(task,reason,std::move(rejection_value),error))return false;
                        request.body_rejection_delivered = true;
                    }else if(state==HttpTransportRequestBodyStream::ReadState::End){
                        if(!fulfill_request_body_task(task,{},error))return false;
                    }else if(!fulfill_request_body_task(task,chunk,error))return false;
                    request.body_chunk_tasks.pop_front();
                    progressed=true;
                }
            }else if(request.body_read_mode==Request::BodyReadMode::Collect && request.body_collect_task){
                auto& task=*request.body_collect_task;
                if(task.pending()){
                    const auto cancelled=task.cancellation_requested(error);
                    if(!cancelled)return false;
                    if(*cancelled){task.cancel();request.body_collect_task.reset();progressed=true;continue;}
                }
                for(;;){
                    std::string chunk,reason;
                    std::shared_ptr<NativeResource> rejection_value;
                    const auto state=request.body_stream->read(chunk,reason,&rejection_value);
                    if(state==HttpTransportRequestBodyStream::ReadState::Pending)break;
                    if(state==HttpTransportRequestBodyStream::ReadState::Aborted){
                        if(!reject_request_body_task(task,reason,std::move(rejection_value),error))return false;
                        request.body_rejection_delivered = true;
                        request.body_collect_task.reset();
                        progressed=true;
                        break;
                    }
                    if(state==HttpTransportRequestBodyStream::ReadState::End){
                        if(!fulfill_request_body_task(task,request.body_collect_data,error))return false;
                        request.body_collect_task.reset();
                        progressed=true;
                        break;
                    }
                    request.body_collect_data.append(chunk);
                }
            }
        }
        if(progressed)loop_.wake();
        return true;
    }

    template<class Operands>
    bool complete_request_body(VJCompilerHostIdentity identity,unsigned result,unsigned task_word,
        const Operands& operands,ComponentValueAccess& frame,std::string& error) {
        std::uint64_t token=0;
        if(operands.size()!=1 || !frame.with_value(operands[0].value,[&](const auto& value){
            if(value.words().size()!=1){error="HTTP request body stream is not one capability word";return false;}
            token=value.words()[0];return true;
        },error))return false;
        const auto scope=runtime_.tasks()->current_scope(error);
        if(!error.empty())return false;
        auto task=ComponentServiceTask::create(runtime_.program()->shapes(),runtime_.references(),
            runtime_.roots(),runtime_.tasks(),task_word,error);
        if(!task)return false;
        const auto handle=task->task();
        const bool collect=identity==VJCompilerHostIdentity::HttpRequestBodyCollect;
        auto* request=token ? body_stream_request(token) : nullptr;
        if(!token){
            if(!fulfill_request_body_task(*task,{},error))return false;
        }else if(!request || request->scope!=scope || request->completed || request->cancellation_started){
            if(!task->reject("HTTP request body stream is no longer active",error))return false;
        }else if(collect && request->body_read_mode==Request::BodyReadMode::Chunks){
            if(!task->reject("HTTP request body stream is already being read as chunks",error))return false;
        }else if(!collect && request->body_read_mode==Request::BodyReadMode::Collect){
            if(!task->reject("HTTP request body stream is already being collected",error))return false;
        }else if(collect && (request->body_read_mode==Request::BodyReadMode::Collect || request->body_collect_task)){
            if(!task->reject("HTTP request body can only be collected once",error))return false;
        }else{
            request->body_read_mode=collect?Request::BodyReadMode::Collect:Request::BodyReadMode::Chunks;
            if(collect)request->body_collect_task=std::move(task);
            else request->body_chunk_tasks.push_back(std::move(task));
            if(!settle_request_body_reads(error))return false;
        }
        return frame.publish(result,std::array<std::uint64_t,1>{handle.payload},error);
    }

    bool complete_http(ComponentJobScheduler::Id id,std::uint32_t function,
        const VjCppScalarCfgInstruction& op,const CheckedFunctionTables& body,
        ComponentValueAccess& frame,std::string& error){
        const auto identity = static_cast<VJCompilerHostIdentity>(op.host_function_ordinal);
        const bool live = identity == VJCompilerHostIdentity::HttpListenLiveNodeTargets;
        const bool live_operation = vj_http_live_response_operation(op.host_function_ordinal);
        const auto targetMode = live || identity == VJCompilerHostIdentity::HttpListenNodeTargets
            ? HttpRequestTargetMode::nodeOriginForm : HttpRequestTargetMode::strict;
        const bool listening = identity == VJCompilerHostIdentity::HttpServe ||
            identity == VJCompilerHostIdentity::HttpListen || identity == VJCompilerHostIdentity::HttpListenNodeTargets || live;
        const auto signature = runtime_.program()->source()->host_signature({vj_http_host_module,op.host_function_ordinal});
        if (!signature || state_ == State::Failed || state_ == State::Closing ||
            (listening && (state_ == State::Draining || state_ == State::Closed || !worker_failure_.empty()))) {
            error = "HTTP lifecycle effect is outside its admitted live coordinator"; return false;
        }
        const auto& graph=runtime_.program()->shapes()->graph();
        const auto& type=graph.nodes()[*signature];
        const auto plan=runtime_.scheduler().plan_for_turn(id,error);
        if (type.kind != IR_TYPE_FUNCTION || type.children.size() != op.call_argument_count + 1 ||
            (op.result == UINT32_MAX && identity != VJCompilerHostIdentity::HttpLiveDestroy) ||
            function >= runtime_.program()->functions().size() || !plan ||
            plan->body_owner.get() != &body || !plan->frame || frame.layout().get() != plan->frame.get()) {
            error = "HTTP lifecycle effect lacks its checked body and signature"; return false;
        }
        const auto base = reinterpret_cast<std::uintptr_t>(body.instructions.data());
        const auto address = reinterpret_cast<std::uintptr_t>(&op);
        if (address < base || (address-base)%sizeof(VjCppScalarCfgInstruction)) {
            error = "HTTP lifecycle effect is outside its pinned body"; return false;
        }
        const auto instruction = static_cast<std::size_t>((address-base)/sizeof(VjCppScalarCfgInstruction));
        if (instruction >= body.instructions.size() || &body.instructions[instruction] != &op ||
            instruction >= plan->operations.size()) {
            error = "HTTP lifecycle effect lacks its canonical operation"; return false;
        }
        const auto operands = plan->operations[instruction].operands();
        if (operands.size() != op.call_argument_count) { error = "HTTP lifecycle operands differ from its signature"; return false; }
        const auto task_word = *graph.identity(type.children[0]);
        if (live_operation) return complete_live_response(identity,op.result,task_word,operands,frame,error);
        const auto result_word = graph.identity(plan->frame->ranges().values[op.result].shape);
        if (!result_word || !graph.structurally_equivalent(*result_word-1, task_word-1)) {
            error = "HTTP lifecycle result differs from its admitted Task"; return false;
        }
        if(identity==VJCompilerHostIdentity::HttpRequestBodyRead ||
            identity==VJCompilerHostIdentity::HttpRequestBodyCollect)
            return complete_request_body(identity,op.result,task_word,operands,frame,error);
        if (!listening) {
            std::shared_ptr<ComponentHttpServerRegistry::Server> server;
            if (!frame.with_value(operands[0].value,[&](const auto& value) {
                server = server_registry_->read(value.words(), error); return bool(server);
            },error)) return false;
            if (server->phase != ComponentHttpServerRegistry::Phase::Closed &&
                (server->id >= listeners_.size() || !listeners_[server->id])) {
                error = "HTTP listener capability has no coordinator owner"; return false;
            }
            if (identity == VJCompilerHostIdentity::HttpSocketRead ||
                identity == VJCompilerHostIdentity::HttpSocketWrite) {
                const auto socket = frame.read(operands[1].value,error);
                if (!error.empty() || socket.size()!=1) return false;
                const auto socket_id = socket[0];
                auto* transport = server->phase == ComponentHttpServerRegistry::Phase::Closed
                    ? nullptr : listeners_[server->id]->transport.get();
                if (identity == VJCompilerHostIdentity::HttpSocketRead) {
                    std::string chunk;
                    if (transport && !transport->socket_read(socket_id,chunk,error)) return false;
                    const auto bytes = runtime_.heap()->make_bytes(*result_word,
                        std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(chunk.data()),chunk.size()),error);
                    return bytes && frame.publish(op.result,std::array<std::uint64_t,1>{bytes->payload},error);
                }
                const auto payload = frame.read(operands[2].value,error);
                if (!error.empty() || payload.size()!=1) return false;
                const auto chunk = values_->read_chunk(payload[0],error);
                if (!chunk) return false;
                const auto finish = frame.read(operands[3].value,error);
                if (!error.empty() || finish.size()!=1) return false;
                bool writable = false;
                if (transport && !transport->socket_write(socket_id,chunk->view(),finish[0]!=0,writable,error))
                    return false;
                return frame.publish(op.result,std::array<std::uint64_t,1>{writable ? 1u : 0u},error);
            }
            if (identity == VJCompilerHostIdentity::HttpSocketControl) {
                std::array<std::uint64_t,3> args{};
                for (unsigned i = 0; i < args.size(); ++i) {
                    const auto arg = frame.read(operands[i+1].value,error);
                    if (!error.empty() || arg.size()!=1) return false;
                    args[i] = arg[0];
                }
                auto* transport = server->phase == ComponentHttpServerRegistry::Phase::Closed
                    ? nullptr : listeners_[server->id]->transport.get();
                std::int64_t result = args[1] == 0;
                if (transport && !transport->socket_control(args[0],args[1],
                        std::bit_cast<std::int64_t>(args[2]),result,error)) return false;
                return frame.publish(op.result,std::array<std::uint64_t,1>{
                    std::bit_cast<std::uint64_t>(result)},error);
            }
            if (identity == VJCompilerHostIdentity::HttpServerDisconnect) {
                const auto target = frame.read(operands[1].value,error);
                if (!error.empty() || target.size()!=1) return false;
                auto* transport = server->phase == ComponentHttpServerRegistry::Phase::Closed
                    ? nullptr : listeners_[server->id]->transport.get();
                if (transport && !transport->disconnect_sockets(std::bit_cast<std::int64_t>(target[0]),error)) return false;
                return frame.publish(op.result,std::array<std::uint64_t,1>{transport ? 1u : 0u},error);
            }
            if (identity == VJCompilerHostIdentity::HttpServerTimeout) {
                const auto key = frame.read(operands[1].value,error);
                if (!error.empty() || key.size()!=1) return false;
                const auto option = key[0];
                const auto duration = frame.read(operands[2].value,error);
                if (!error.empty() || duration.size()!=1) return false;
                auto* transport = server->phase == ComponentHttpServerRegistry::Phase::Listening
                    ? listeners_[server->id]->transport.get() : nullptr;
                if (transport && !transport->set_server_timeout(option,std::bit_cast<std::int64_t>(duration[0]),error)) return false;
                return frame.publish(op.result,std::array<std::uint64_t,1>{transport ? 1u : 0u},error);
            }
            if (identity == VJCompilerHostIdentity::HttpServerEvent) {
                auto waiter = ComponentServiceTask::create(runtime_.program()->shapes(),runtime_.references(),
                    runtime_.roots(),runtime_.tasks(),task_word,error);
                if (!waiter) return false;
                const auto task = waiter->task();
                const auto word = *graph.identity(graph.nodes()[task_word-1].children[0]);
                if (server->phase == ComponentHttpServerRegistry::Phase::Closed || !listeners_[server->id]->transport) {
                    auto output = ValueConstruction::create(runtime_.program()->shapes(),runtime_.roots(),word,error);
                    if (!output || !output->write({},std::array<std::uint64_t,1>{0},error) || !waiter->fulfill(*output,error)) return false;
                } else {
                    auto& listener = *listeners_[server->id];
                    if (!listener.events) {
                        listener.events = std::make_shared<ServerEvents>();
                        listener.events->result_word = word;
                        if (!listener.transport->on_server_event(
                            [weak=std::weak_ptr<ServerEvents>(listener.events),wake=wake_](std::string_view name,std::uint64_t socket_id) {
                                if (auto events=weak.lock()) {
                                    // Socket IDs start at one. Zero terminates the event stream.
                                    const auto kind = name == "connection" ? 1u : name == "timeout" ? 2u : name == "close" ? 3u :
                                        name == "end" ? 4u : name == "data" ? 5u : name == "drain" ? 6u : 7u;
                                    events->pending.push_back((socket_id << 3) | kind);
                                    wake->notify();
                                }
                            },error)) return false;
                    }
                    auto& events = *listener.events;
                    if (events.waiter) { error="HTTP server already has an event consumer"; return false; }
                    events.waiter = std::move(waiter);
                    if (!deliver_server_event(events,error)) return false;
                }
                return frame.publish(op.result,std::array<std::uint64_t,1>{task.payload},error);
            }
            if (identity == VJCompilerHostIdentity::HttpServerClose && server->phase != ComponentHttpServerRegistry::Phase::Closed) {
                auto& listener = *listeners_[server->id];
                std::int64_t milliseconds = 0;
                if (!frame.with_value(operands[1].value,[&](const auto& value) {
                    if (value.words().size() != 1) { error = "HTTP close deadline is not one integer word"; return false; }
                    milliseconds = std::bit_cast<std::int64_t>(value.words()[0]); return true;
                },error) || !request_listener_drain(listener,milliseconds,error)) return false;
            }
            auto observer = server_registry_->observer(server,task_word,error);
            if (!observer) return false;
            const auto task = observer->task();
            if (observer->pending()) server->observers.push_back(std::move(observer));
            return frame.publish(op.result,std::array<std::uint64_t,1>{task.payload},error);
        }
        if (!values_ || operands.size() != 2) { error = "HTTP listen requires config and handler values"; return false; }
        const auto config_word = values_->config_word();
        auto config = ValueConstruction::create(runtime_.program()->shapes(),runtime_.roots(),config_word,error);
        if (!config || !frame.with_value(operands[0].value,[&](const auto& value) { return config->write({},value.words(),error); },error)) return false;
        auto binding = values_->read_config(*config,error); if (!binding) return false;
        auto listener = std::make_unique<Listener>();
        auto* target = listener.get();
        listener->live = live;
        listener->handler_signature = *graph.identity(type.children[2]);
        if (!frame.with_value(operands[1].value,[&](const auto& value) {
            if (value.words().size() != 1) { error = "HTTP handler is not one canonical function word"; return false; }
            listener->handler = {VJ_VALUE_FUNCTION_ID,runtime_.references()->value_arena,value.words()[0]}; return true;
        },error) || !runtime_.references()->validate(runtime_.references()->context.get(),*runtime_.program()->shapes(),
            listener->handler_signature-1,listener->handler,error)) return false;
        listener->multipart_limits.maximum_part_bytes = binding->body_limit;
        auto publication = ComponentServiceTask::create(runtime_.program()->shapes(),runtime_.references(),runtime_.roots(),runtime_.tasks(),task_word,error);
        if (!publication) return false;
        auto request = [this,target](auto id, auto value) { submit(*target,id,std::move(value)); };
        // Live exchanges receive a deferred terminal notification. Socket
        // closure from a host effect must not reenter scheduler cancellation.
        auto aborted = [this,target](auto id) { if (!target->live) abort(*target,id); };
        bool opened = false;
        std::shared_ptr<ComponentHttpServerGroup> group;
        const auto scope = runtime_.tasks()->current_scope(error);
        if (!error.empty()) return false;
        if (reuse_port_listener_ && scope == source_scope_) {
            auto& shared = *worker_listener_binding_;
            std::lock_guard lock(shared.mutex);
            if (!shared.failure.empty()) { error = shared.failure; return false; }
            const auto ordinal = source_listen_count_++;
            for (const auto& count : shared.source_counts) {
                if (count && *count <= ordinal) {
                    shared.fail_locked("HTTP worker source did not join a replicated listener group");
                    error = shared.failure; return false;
                }
            }
            if (shared.groups.size() <= ordinal) {
                group = std::make_shared<ComponentHttpServerGroup>(shared.worker_count);
                group->host = binding->host;
                group->requested_port = binding->port;
                group->body_limit = binding->body_limit;
                group->keepAlive = binding->keep_alive;
                group->targetMode = targetMode;
                shared.groups.push_back(group);
            } else group = shared.groups[ordinal];
        }
#ifndef _WIN32
        if (handoff_mode_) {
            listener->transport = std::make_unique<HttpTransport>(loop_,request,aborted,targetMode,listener->live);
            opened = listener->transport->open_for_handoff(binding->body_limit,error,binding->keep_alive);
            if (opened) handoff_endpoint_.emplace(binding->host,binding->port);
        } else
#endif
        if (listen_on_owner_) {
            listener->transport = std::make_unique<HttpTransport>(loop_,request,aborted,targetMode,listener->live);
            if (group) {
                std::lock_guard lock(group->mutex);
                if (group->phase != ComponentHttpServerGroup::Phase::Binding ||
                    group->host != binding->host || group->requested_port != binding->port ||
                    group->body_limit != binding->body_limit || group->keepAlive != binding->keep_alive ||
                    group->targetMode != targetMode || group->bound[worker_index_]) {
                    error = "HTTP workers disagree on a replicated listener configuration"; return false;
                }
                group->wakes[worker_index_] = wake_;
                opened = listener->transport->listen(binding->host,group->port ? group->port : binding->port,
                    binding->body_limit,error,binding->keep_alive);
                if (opened) {
                    group->port = listener->transport->port();
                    group->bound[worker_index_] = true;
                    if (std::all_of(group->bound.begin(),group->bound.end(),[](bool value) { return value; }) &&
                        group->phase == ComponentHttpServerGroup::Phase::Binding)
                        group->phase = ComponentHttpServerGroup::Phase::Listening;
                    group->wake_locked();
                }
            } else opened = listener->transport->listen_exclusive(binding->host,binding->port,
                binding->body_limit,error,binding->keep_alive);
        } else {
            listener->transport = HttpTransport::listen_on_reactor(loop_,request,aborted,
                [this](std::string detail) { fail(detail); },binding->host,binding->port,
                binding->body_limit,error,targetMode,binding->keep_alive,listener->live);
            opened = bool(listener->transport);
        }
        if (!opened) {
            if (!live || group) return false;
            const auto task = publication->task();
            const auto diagnostic = std::exchange(error,{});
            if (!publication->reject(diagnostic,error)) return false;
            return frame.publish(op.result,std::array<std::uint64_t,1>{task.payload},error);
        }
        listener->server = server_registry_->create(
            std::string(listener->transport->address()), std::string(listener->transport->family()),
            listener->transport->port(), error);
        if (!listener->server) return false;
        listener->server->group = group;
        const auto slot = listener->server->id;
        if (listeners_.size() <= slot) listeners_.resize(slot+1);
        listeners_[slot] = std::move(listener);
        state_ = State::Open;
        if (!loop_work_) { loop_.retain_work(); loop_work_ = true; }
        const auto task = publication->task();
        if (identity == VJCompilerHostIdentity::HttpServe) target->service_task = std::move(publication);
        else {
            target->handle_word = *graph.identity(graph.nodes()[task_word-1].children[0]);
            target->readiness_task = std::move(publication);
            if (group) {
                if (!synchronize_listener(*target,error)) return false;
            } else {
                auto output = ValueConstruction::create(runtime_.program()->shapes(),runtime_.roots(),target->handle_word,error);
                if (!output || !server_registry_->publish(target->server,*output,error) ||
                    !target->readiness_task->fulfill(*output,error)) return false;
                target->readiness_task.reset();
            }
        }
        vj::runtime::startup_trace_process_event("cpp.http.listen.complete",0.0);
        return frame.publish(op.result,std::array<std::uint64_t,1>{task.payload},error);
    }

    void submit(Listener& listener,std::uint64_t id,HttpTransportRequest request){
        bool accepting = listener.server->phase == ComponentHttpServerRegistry::Phase::Listening;
        if (const auto group = listener.server->group) {
            std::lock_guard lock(group->mutex);
            accepting = accepting && group->phase == ComponentHttpServerGroup::Phase::Listening;
        }
        if (!accepting) {
            std::string ignored;
            (void)listener.transport->respond(id,HttpTransportResponse{503,{},"server closing"},ignored);
            return;
        }
        const TransportIdentity transport_key{listener.server->id, id};
        try{
            std::string error;
            if (!request.body_stream || !next_body_stream_token_ ||
                next_body_stream_token_ > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
                fail("HTTP request body stream capability could not be allocated");
                return;
            }
            const auto body_stream_token = next_body_stream_token_++;
            auto body_stream = request.body_stream;
            if (!server_registry_->register_request_body_stream(body_stream_token, body_stream, error)) {
                fail(error.empty() ? "HTTP request body stream registration failed" : error);
                return;
            }
            struct BodyStreamRegistration {
                std::shared_ptr<ComponentHttpServerRegistry> registry;
                std::uint64_t token;
                bool active = true;
                ~BodyStreamRegistration() {
                    if (active) registry->erase_request_body_stream(token);
                }
                void commit() noexcept { active = false; }
            } body_stream_registration{server_registry_, body_stream_token};
            if(!listener.handler_plan){
                auto plan=runtime_.scheduler().prepare_callable(listener.handler,listener.handler_signature,error);
                if(!plan){if(error.empty())error="handler plan preparation failed";else error="handler plan: "+error;fail(error);return;}
                listener.handler_plan=std::move(*plan);
            }
            std::string log_method, log_path, request_id;
            if(access_log_enabled_){
                log_method=request.method;
                log_path=request.path;
                for(const auto& [name,value]:request.headers)
                    if(http_ascii_lower(name)=="x-request-id")request_id=value;
            }
            const auto socket_id = request.socket_id;
            auto decoded_request = http_decode_request(std::move(request),listener.multipart_limits);
            auto sealed=values_->make_request(std::move(decoded_request),body_stream_token,error);
            if(!sealed){
                if(error.empty())error="request value construction failed";else error="request value: "+error;
                fail(error);return;
            }
            std::shared_ptr<ComponentOwnedValue> retained(std::move(sealed));
            const auto* input_owner = retained.get();
            pending_inputs_.push_back(std::move(retained));
            std::optional<ComponentJobScheduler::RootSubmission> submission;
            const auto live_token = listener.live ? next_live_token_++ : 0;
            if (listener.live) {
                const std::array<std::uint64_t,1> handle{live_token};
                pending_inputs_.back()->borrow([&](auto input,std::string& detail) {
                    const std::array<std::span<const std::uint64_t>,2> arguments{input,handle};
                    submission = runtime_.scheduler().submit_callable(*listener.handler_plan,arguments,
                        detail,runtime_.tiers(),runtime_.operations());
                    return bool(submission);
                },error);
            } else {
                submission=runtime_.scheduler().submit_callable(*listener.handler_plan,pending_inputs_.back(),
                    values_->request_word(),error,runtime_.tiers(),runtime_.operations());
            }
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
            pending_admissions_[transport_key] = submission->id;
            if (aborted_admissions_.erase(transport_key) != 0 ||
                listener.server->phase != ComponentHttpServerRegistry::Phase::Listening) {
                pending_admissions_.erase(transport_key);
                std::erase_if(pending_inputs_, [input_owner](const auto& value) {
                    return value.get() == input_owner;
                });
                return;
            }
            auto admitted_input=std::move(pending_inputs_.back());
            pending_inputs_.pop_back();
            Request pending{&listener,submission->scope,id,submission->id,submission->task,std::move(admitted_input),
                std::move(log_method),std::move(log_path),std::move(request_id),true,false,false,submission->synchronous_result,{} };
            if (socket_id && listener.events)
                listener.events->admitted.insert_or_assign(socket_id, submission->scope);
            pending.body_stream_token = body_stream_token;
            pending.body_stream = std::move(body_stream);
            const auto scheduler=submission->id.slot();
            if(scheduler>=scheduler_requests_.size())scheduler_requests_.resize(scheduler+1,no_request_);
            const auto index=free_request_==no_request_ ? requests_.size() : free_request_;
            if(index==requests_.size())requests_.emplace_back();
            else free_request_=requests_[index].next_free;
            requests_[index].entry.emplace(std::move(pending));
            scheduler_requests_[scheduler]=index;
            if (live_token) {
                requests_[index].entry->live_token = live_token;
                live_requests_.emplace(live_token,index);
                requests_[index].entry->live_response = std::make_shared<ComponentNativeHttpLiveResponseExchange>(
                    *listener.transport, id);
            }
            body_stream_requests_.emplace(body_stream_token,index);
            ++request_count_;
            ++listener.requests;
            runtime_.scheduler().bind_http_request_diagnostic(submission->id,id);
            pending_admissions_.erase(transport_key);
            body_stream_registration.commit();
            guard.commit();
            if (live_token && !requests_[index].entry->live_response->on_response_complete(
                [this,life=std::weak_ptr(callback_lifetime_),live_token](auto result) {
                    if (!life.expired()) complete_live_transport(live_token,result);
                })) {
                complete_live_transport(live_token,HttpTransportTerminal::aborted);
                return;
            }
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

    void cancel_admitted_request(Request& request) {
        if (std::exchange(request.cancellation_started, true)) return;
        runtime_.scheduler().capture_http_abort_diagnostic(request.scheduler_id,request.transport_id);
        std::string error;
        if(!runtime_.scheduler().cancel_scope(request.scope,error)){fail(error);return;}
        if(request.task_notification && !request.task_notification->cancel(error)){fail(error);return;}
        runtime_.scheduler().retire_http_request_diagnostic(request.scheduler_id,request.transport_id);
        request.task_notification.reset();
        if (!request.live_token && !runtime_.scheduler().retains_scope(request.scope)) mark_completed(request);
        if(vj::runtime::startup_trace_process_enabled())
            vj::runtime::startup_trace_process_metric("cpp.http.request.aborted",request.transport_id);
        loop_.wake();
    }

    void abort(Listener& listener,std::uint64_t id){
        if(vj::runtime::startup_trace_process_enabled())
            vj::runtime::startup_trace_process_metric("cpp.http.request.abort-observed",id);
        if (listener.server) {
            const TransportIdentity transport_key{listener.server->id, id};
            if (const auto pending = pending_admissions_.find(transport_key);
                pending != pending_admissions_.end()) {
                const auto scheduler_id = pending->second;
                pending_admissions_.erase(pending);
                aborted_admissions_.insert(transport_key);
                std::string error;
                if (!runtime_.scheduler().cancel(scheduler_id, error)) {
                    fail(error.empty() ? "HTTP request admission cancellation failed" : error);
                    return;
                }
                loop_.wake();
                return;
            }
        }
        const auto found = std::find_if(requests_.begin(), requests_.end(), [&](const auto& slot) {
            return slot.entry && slot.entry->listener == &listener && slot.entry->transport_id == id;
        });
        if (found != requests_.end()) cancel_admitted_request(*found->entry);
    }

    bool settle_request(std::size_t index,std::string& error,bool* rejected=nullptr){
        if(rejected)*rejected=false;
        auto* found=request_at(index);
        if(!found){error="HTTP request identity is stale";return false;}
        auto& request=*found;
        if(request.synchronous_result){
            if(request.synchronous_result->size()!=1){error="HTTP handler Task result is not one canonical word";return false;}
            const auto signature = request.listener->handler_signature;
            const auto task_word=signature && signature-1<runtime_.program()->shapes()->graph().nodes().size()
                ? runtime_.program()->shapes()->graph().nodes()[signature-1].children.empty()
                    ? 0U : *runtime_.program()->shapes()->graph().identity(runtime_.program()->shapes()->graph().nodes()[signature-1].children[0])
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
        if (request.live_token) {
            settle_live_handler(request);
            return true;
        }
        const bool profile = vj::runtime::runtime_diagnostic_config().http_profile_set && http_profile_samples_ < 64;
        using Clock=std::chrono::steady_clock;
        const auto profile_start = profile ? Clock::now() : Clock::time_point{};
        auto output=values_->read_response(*runtime_.tasks(),request.task,error);
        if(!output)return false;
        const auto profile_read_end = profile ? Clock::now() : Clock::time_point{};
        const auto status = output->status;
        const auto transport_id=request.transport_id;
        if(!request.listener->transport->respond(transport_id,std::move(*output),error))return false;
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
        if (request->live_token) {
            settle_live_handler(*request,true);
            return true;
        }
        const auto transport_id=request->transport_id;
        if(!request->listener->transport || !request->listener->transport->respond(transport_id,
            HttpTransportResponse{500,{{"content-type","application/json"}},
                "{\"error\":\"internal_error\"}"},error))return false;
        mark_completed(*request);
        observe_response_completion(transport_id);
        return true;
    }

    void terminal(ComponentJobScheduler::Id id,ComponentTaskStore::FailureKind failure){
        if(embedded_synchronous_root_ && same(embedded_synchronous_root_->id,id)){
            auto& root=*embedded_synchronous_root_;
            root.failure=failure;
            if(failure!=ComponentTaskStore::FailureKind::None){
                if(root.task.tag!=VJ_VALUE_INVALID){
                    std::string detail;
                    const auto rejection=runtime_.tasks()->rejection(root.task,detail);
                    if(rejection){
                        root.diagnostic=rejection->diagnostic;
                        root.failure_value=rejection->value;
                    }else if(!detail.empty())root.diagnostic=std::move(detail);
                }else{
                    root.diagnostic=pump_.terminal_error();
                }
            }
            root.completed=true;
            return;
        }
        if(source_id_ && same(*source_id_,id)){
            if(failure!=ComponentTaskStore::FailureKind::None){
                if (synchronous_source_result_) {
                    fail(pump_.terminal_error().empty() ? "synchronous HTTP entry failed" : pump_.terminal_error(), !listeners_.empty());
                    return;
                }
                if (worker_listener_binding_) {
                    std::string detail;
                    const auto diagnostic=runtime_.tasks()->diagnostic(source_task_,detail);
                    const std::string reason=diagnostic && !diagnostic->empty() ? *diagnostic : "source job failed";
                    {
                        std::lock_guard lock(worker_listener_binding_->mutex);
                        worker_listener_binding_->fail_locked(reason);
                    }
                    source_finished_=true;source_id_.reset();
                    if (!drain_worker_failure(reason,detail)) fail(detail);
                    return;
                }
                if (failure==ComponentTaskStore::FailureKind::OutOfMemory) fail("source job out of memory");
                else {
                    std::string detail;
                    const auto diagnostic=runtime_.tasks()->diagnostic(source_task_,detail);
                    fail(diagnostic && !diagnostic->empty() ? *diagnostic : "source job failed");
                }
                return;
            }
            source_finished_=true;source_id_.reset();
            if (worker_listener_binding_) worker_listener_binding_->source_finished(worker_index_,source_listen_count_);
            if (listeners_.empty()) {
                state_ = State::Closed;
                if (loop_work_) { loop_.release_work(); loop_work_ = false; }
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
        if (found->cancellation_started) return;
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
            if (found->live_token) {
                settle_live_handler(*found,true);
                return;
            }
            const auto transport_id=found->transport_id;
            const bool responded=found->listener->transport && found->listener->transport->respond(transport_id,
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
    void terminal_failure(ComponentJobScheduler::Id id,ComponentTaskStore::FailureKind failure,
        const std::shared_ptr<ComponentOwnedValue>& failure_value){
        if(!embedded_synchronous_root_ || !same(embedded_synchronous_root_->id,id) ||
            failure==ComponentTaskStore::FailureKind::None)return;
        embedded_synchronous_root_->failure=failure;
        embedded_synchronous_root_->failure_value=failure_value;
    }

    bool drain_external_notifications(std::string& error){
        while(auto token=runtime_.scheduler().pop_external_notification(error)){
            const auto route=token->route();
            auto* request=request_at(route.slot);
            if(!request || request->transport_id!=route.generation ||
               request->task_notification.get()!=token.get())continue;
            request->task_notification.reset();
            if (request->cancellation_started) continue;
            bool rejected=false;
            if(!settle_request(route.slot,error,&rejected)){
                if(!rejected)return false;
                error.clear();
                if(!reject_request(route.slot,error))return false;
            }
        }
        return error.empty();
    }

    bool settle_listeners(std::string& error) {
        using Phase = ComponentHttpServerRegistry::Phase;
        if (!server_registry_->poll(error)) return false;
        if (worker_listener_binding_) {
            std::string failure;
            {
                std::lock_guard lock(worker_listener_binding_->mutex);
                failure = worker_listener_binding_->failure;
            }
            if (!failure.empty() && !drain_worker_failure(failure,error)) return false;
        }
        const auto now = std::chrono::steady_clock::now();
        for (auto& target : listeners_) {
            if (!target) continue;
            auto& listener = *target;
            if (!synchronize_listener(listener,error)) return false;
            if (listener.events && !deliver_server_event(*listener.events,error)) return false;
            if (!listener.local_closed && listener.server->phase == Phase::Draining && listener.server->deadline &&
                *listener.server->deadline <= now && (!listener.output_drained || listener.requests)) {
                listener.server->phase = Phase::Cancelling;
                listener.server->deadline_exceeded = true;
                if (const auto group = listener.server->group) {
                    std::lock_guard lock(group->mutex);
                    group->deadline_exceeded = true;
                    group->wake_locked();
                }
                listener.output_drained = false;
                for (auto& slot : requests_) {
                    if (!slot.entry || slot.entry->listener != &listener || slot.entry->cancellation_started) continue;
                    auto& request = *slot.entry;
                    if (request.file_task || (request.terminal_file_completion_delivered && !request.handler_done)) {
                        request.scope_abort_pending = true;
                        continue;
                    }
                    abort(listener,request.transport_id);
                    if (state_ == State::Failed) { error.assign(failure_.data(),failure_size_); return false; }
                }
                listener.transport->force_close([this, target = &listener] { target->output_drained = true; loop_.wake(); });
            }
        }
        for (auto& slot : requests_) {
            if (!slot.entry || slot.entry->completed) continue;
            auto& request = *slot.entry;
            if (request.scope_abort_pending && request.handler_done && request.transport_done && !request.file_task) {
                request.scope_abort_pending = false;
                abort(*request.listener,request.transport_id);
                if (state_ == State::Failed) { error.assign(failure_.data(),failure_size_); return false; }
            }
            if (!request.cancellation_started || runtime_.scheduler().retains_scope(request.scope)) continue;
            if (request.task.tag != VJ_VALUE_INVALID) {
                const auto state = runtime_.tasks()->state(request.task,error);
                if (!state) return false;
                if (*state == ComponentTaskStore::State::Pending) continue;
            }
            if (request.live_token) {
                request.handler_done = true;
                finish_live_request(request);
            } else mark_completed(request);
        }
        reap_completed_requests();
        bool all_closed = true;
        for (auto& target : listeners_) {
            if (!target) continue;
            auto& listener = *target;
            if (!listener.local_closed &&
                (listener.server->phase == Phase::Draining || listener.server->phase == Phase::Cancelling) &&
                !listener.requests && listener.output_drained) {
                if (listener.events && listener.events->waiter) {
                    listener.events->pending.push_back(0);
                    if (!deliver_server_event(*listener.events,error)) return false;
                }
                listener.local_closed = true;
                listener.handler = {};
                listener.handler_plan.reset();
                listener.transport.reset();
                if (const auto group = listener.server->group) {
                    std::lock_guard lock(group->mutex);
                    group->drained[worker_index_] = true;
                    if (std::all_of(group->drained.begin(),group->drained.end(),[](bool value) { return value; }))
                        group->phase = ComponentHttpServerGroup::Phase::Closed;
                    group->wake_locked();
                }
            }
            bool settled = listener.local_closed;
            if (const auto group = listener.server->group) {
                std::lock_guard lock(group->mutex);
                settled = settled && group->phase == ComponentHttpServerGroup::Phase::Closed;
                if (settled) listener.server->deadline_exceeded = group->deadline_exceeded;
            }
            if (settled) {
                if (listener.service_task && listener.service_task->pending() && !listener.service_task->fulfill(error)) return false;
                if (!server_registry_->settle(listener.server,error)) return false;
                target.reset();
                loop_.wake();
                continue;
            }
            all_closed = all_closed && listener.server->phase == Phase::Closed;
        }
        if (all_closed && source_finished_ && !runtime_.scheduler().retains_scope(source_scope_)) {
            state_ = State::Closed;
            if (loop_work_) { loop_.release_work(); loop_work_ = false; }
        }
        return true;
    }

    bool drain(std::string& error,const HostLoop::DrainContext& loop_drain_context={},
        std::uint64_t quantum=ComponentJobRuntime::product_quantum,
        ComponentJobPump::ExternalEffect external_effect={},
        ComponentJobPump::InlineExternalEffect inline_external_effect={},
        std::optional<ComponentTaskStore::Scope> selected_scope={},
        bool host_loop_drives_pump=true,
        bool stop_after_external_callback_failure=false){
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
        if(!settle_request_body_reads(error))return false;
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
            turn=pump_.pump(quantum,error,true,
                selected_scope || !host_loop_drives_pump ? nullptr : host_wake_pending,
                selected_scope?nullptr:&loop_,
                selected_scope || !host_loop_drives_pump ? nullptr : loop_.native_yield_signal(),std::move(external_effect),
                std::move(inline_external_effect),selected_scope,
                stop_after_external_callback_failure);
        } catch(const std::exception& exception) {
            error=std::string("component HTTP pump threw: ")+exception.what();
            return false;
        } catch(...) {
            error="component HTTP pump threw an unknown exception";
            return false;
        }
        if(!turn)return false;
        last_turn_=*turn;
        // Keep readiness in the scheduler, but hand control back to the reactor
        // before resuming it. A queued host wake already owns that next turn.
        if(*turn==ComponentJobPump::Turn::Yielded && host_loop_drives_pump &&
           !loop_.has_pending_wake())loop_.wake();
        if(!drain_external_notifications(error))return false;
        if(!settle_request_body_reads(error))return false;
        reap_completed_requests();
        if(!pump_.collect_if_due(error,request_count_!=0))return false;
#ifndef _WIN32
        // Startup may await host work before reaching the HTTP effect.
        // Publish ingress only after the scheduler has admitted that effect.
        if (state_ == State::Open && handoff_ready_) {
            auto ready = std::exchange(handoff_ready_, {});
            if (!ready(error)) return false;
        }
#endif
        if(state_==State::Failed){error.assign(failure_.data(),failure_size_);return false;}
        if (!settle_listeners(error)) return false;
        if (worker_ready_) {
            unsigned ready_port = 0;
            bool published = false;
            if (worker_listener_binding_) {
                std::lock_guard lock(worker_listener_binding_->mutex);
                if (!worker_listener_binding_->groups.empty()) {
                    const auto& group = worker_listener_binding_->groups.front();
                    std::lock_guard group_lock(group->mutex);
                    published = group->phase != ComponentHttpServerGroup::Phase::Binding;
                    ready_port = group->port;
                } else published = source_finished_;
            } else { ready_port = port(); published = ready_port || source_finished_; }
            if (published) { auto ready = std::exchange(worker_ready_, {}); ready(ready_port); }
        }
        // Worker completions wake the loop directly. Clock tasks and database
        // retries need a native timer for their earliest outstanding deadline.
        auto deadline=runtime_.host().deadline(error);
        if(!error.empty())return false;
        for (const auto& listener : listeners_) {
            if (listener && !listener->local_closed && listener->server->phase == ComponentHttpServerRegistry::Phase::Draining &&
                listener->server->deadline && (!deadline || *listener->server->deadline < *deadline))
                deadline = listener->server->deadline;
        }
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
            },[this](auto id,auto failure){terminal(id,failure);},&collection_root_source_,{},
            [this](auto id,auto failure,const auto& value){terminal_failure(id,failure,value);}),
          access_log_enabled_(access_logging_enabled()){
        collection_root_source_={nullptr,this,enumerate_collection_roots};
        loop_.check_owner();
        // The common async coordinator also owns programs without HTTP effects.
        // Only the admitted HttpServe capability requires protocol value shapes.
        server_registry_ = runtime_.host().http_servers();
        if(runtime.program()->source()->host_signature(
                {vj_http_host_module,static_cast<unsigned>(VJCompilerHostIdentity::HttpServe)}) ||
           runtime.program()->source()->host_signature(
                {vj_http_host_module,static_cast<unsigned>(VJCompilerHostIdentity::HttpListen)}) ||
           runtime.program()->source()->host_signature(
                {vj_http_host_module,static_cast<unsigned>(VJCompilerHostIdentity::HttpListenNodeTargets)}) ||
           runtime.program()->source()->host_signature(
                {vj_http_host_module,static_cast<unsigned>(VJCompilerHostIdentity::HttpListenLiveNodeTargets)})) {
            values_=ComponentHttpValues::bind(runtime.program(),runtime.heap(),runtime.references(),runtime.roots(),error);
            if(!values_)return;
            if (runtime.program()->source()->host_signature(
                {vj_http_host_module,static_cast<unsigned>(VJCompilerHostIdentity::HttpLiveSendFile)}) &&
                !values_->bind_transfer(error)) return;
        }
        if(!runtime_.host().set_native_wakeup(wake_,error))return;
        loop_.watch_with_context(this,[this](const HostLoop::DrainContext& context){
            if(state_==State::Failed)return;
            if(external_live_listener_){
                if(external_live_wakeup_)external_live_wakeup_(external_live_wakeup_context_);
                return;
            }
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
            },[this](auto id,auto failure){terminal(id,failure);},&collection_root_source_,{},
            [this](auto id,auto failure,const auto& value){terminal_failure(id,failure,value);}),
          access_log_enabled_(access_logging_enabled()){
        collection_root_source_={nullptr,this,enumerate_collection_roots};
        loop_.check_owner();
        server_registry_ = runtime_.host().http_servers();
        if(runtime_.program()->source()->host_signature(
                {vj_http_host_module,static_cast<unsigned>(VJCompilerHostIdentity::HttpServe)}) ||
           runtime_.program()->source()->host_signature(
                {vj_http_host_module,static_cast<unsigned>(VJCompilerHostIdentity::HttpListen)}) ||
           runtime_.program()->source()->host_signature(
                {vj_http_host_module,static_cast<unsigned>(VJCompilerHostIdentity::HttpListenNodeTargets)}) ||
           runtime_.program()->source()->host_signature(
                {vj_http_host_module,static_cast<unsigned>(VJCompilerHostIdentity::HttpListenLiveNodeTargets)})) {
            values_=ComponentHttpValues::bind(runtime_.program(),runtime_.heap(),runtime_.references(),runtime_.roots(),error);
            if(!values_)return;
            if (runtime_.program()->source()->host_signature(
                {vj_http_host_module,static_cast<unsigned>(VJCompilerHostIdentity::HttpLiveSendFile)}) &&
                !values_->bind_transfer(error)) return;
        }
        if(!runtime_.host().set_native_wakeup(wake_,error))return;
        loop_.watch_with_context(this,[this](const HostLoop::DrainContext& context){
            if(state_==State::Failed)return;
            if(external_live_listener_){
                if(external_live_wakeup_)external_live_wakeup_(external_live_wakeup_context_);
                return;
            }
            std::string detail;if(!drain(detail,context))fail(detail);
        });watched_=true;
    }
public:
    ComponentHttpJobCoordinator(const ComponentHttpJobCoordinator&)=delete;
    ComponentHttpJobCoordinator& operator=(const ComponentHttpJobCoordinator&)=delete;
    ~ComponentHttpJobCoordinator(){
        if(thread_!=std::this_thread::get_id() || pumping_)std::terminate();
        callback_lifetime_.reset();
        if (worker_listener_binding_ && state_ != State::Closed) {
            std::lock_guard lock(worker_listener_binding_->mutex);
            worker_listener_binding_->fail_locked("HTTP execution owner stopped before its listeners closed");
        }
#ifndef _WIN32
        if (connection_handoff_) connection_handoff_->disconnect();
#endif
        for (auto& listener : listeners_) {
            if (!listener) continue;
            if (listener->transport) listener->transport->close();
            if (listener->service_task) listener->service_task->cancel();
            if (listener->readiness_task) listener->readiness_task->cancel();
        }
        if(loop_work_){loop_.release_work();loop_work_=false;}
        if(watched_)loop_.unwatch(this);
        if(wake_)wake_->disconnect();
    }
    State state()const noexcept{return state_;}
    bool set_external_live_wakeup(void (*wakeup)(void*) noexcept, void* context,
        std::string& error){
        if(!owner(error) || state_!=State::New || external_live_listener_ ||
            !wakeup || !context){
            if(error.empty())error="external live wakeup must be registered before its handler";
            return false;
        }
        external_live_wakeup_=wakeup;
        external_live_wakeup_context_=context;
        return true;
    }
    void set_request_admitted_hook(std::function<void()> hook) {
        if (state_ != State::New) throw std::logic_error("request admission hook must be set before HTTP start");
        request_admitted_hook_ = std::move(hook);
    }
    std::string_view failure()const noexcept{return {failure_.data(),failure_size_};}
    std::size_t pending_count()const noexcept{return request_count_;}
    unsigned port()const noexcept {
        for (const auto& listener : listeners_) if (listener && listener->transport) return listener->transport->port();
        return 0;
    }
    void request_worker_drain() noexcept {
        worker_drain_requested_.store(true,std::memory_order_release);
        loop_.wake();
    }
    bool start(std::uint32_t entry,std::string& error,bool listen_on_owner=false,
        bool reuse_port_listener=false,
        std::shared_ptr<HttpWorkerListenerBinding> worker_listener_binding={},
        std::function<void(unsigned)> worker_ready={},std::size_t worker_index=0){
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
        worker_index_ = worker_index;
        if (worker_listener_binding_) {
            std::lock_guard lock(worker_listener_binding_->mutex);
            if (worker_index_ >= worker_listener_binding_->worker_count) { error = "HTTP worker index is outside its group"; return false; }
            worker_listener_binding_->wakes[worker_index_] = wake_;
        }
        const auto plan=runtime_.program()->function_plan(entry,error);
        if(!plan || !plan->target){
            error="HTTP product entry requires an admitted function";return false;
        }
        const bool asynchronous = plan->target->asynchronous();
        const auto& graph=runtime_.program()->shapes()->graph();
        const auto entry_shape=plan->target->result_shape();
        const auto entry_word=*graph.identity(entry_shape);
        if(entry_word==0 || entry_word>graph.nodes().size()){
            error="HTTP source entry has an invalid result shape";return false;
        }
        const auto& entry_type=graph.nodes()[entry_word-1];
        if(asynchronous && (entry_type.kind!=IR_TYPE_TASK || entry_type.children.empty())){
            error="HTTP source entry has no canonical Task result";return false;
        }
        const std::array<std::span<const std::uint64_t>,0> arguments{};
        if (!asynchronous && entry_type.kind != IR_TYPE_VOID && entry_type.kind != IR_TYPE_I64) {
            error="HTTP process entry must return void or int";return false;
        }
        auto submission = asynchronous
            ? runtime_.scheduler().submit_root(entry,arguments,error,runtime_.tiers(),runtime_.operations())
            : runtime_.scheduler().submit_synchronous_root(entry,arguments,error,runtime_.tiers(),runtime_.operations());
        if(!submission)return false;source_id_=submission->id;
        source_task_=submission->task;
        source_scope_=submission->scope;
        source_cancelled_=false;
        synchronous_source_result_=submission->synchronous_result;
        source_result_word_=asynchronous ? *graph.identity(entry_type.children[0]) : entry_word;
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
        if (!handoff_endpoint_ || state_ != State::Open || listeners_.empty() || !listeners_.front()) {
            error = "HTTP connection handoff requires an open coordinator";
            return false;
        }
        return configured ? listeners_.front()->transport->adopt_configured_connection(descriptor, error)
                          : listeners_.front()->transport->adopt_connection(descriptor, error);
    }
#endif
    bool pump(std::string& error){return drain(error);}
    struct EmbeddedSynchronousResult {
        std::shared_ptr<std::vector<std::uint64_t>> result;
        ComponentTaskStore::FailureKind failure=ComponentTaskStore::FailureKind::None;
        std::shared_ptr<ComponentOwnedValue> failure_value;
        std::string diagnostic;
    };
    bool can_accept_embedded_root() const noexcept {
        return external_live_listener_ && state_==State::New &&
            !embedded_synchronous_root_ && !pumping_;
    }
    std::optional<EmbeddedSynchronousResult> submit_embedded_synchronous_root(
        unsigned function,std::span<const std::span<const std::uint64_t>> arguments,
        std::string& error,ComponentJobPump::InlineExternalEffect inline_external_effect={}){
        if(!owner(error))return {};
        if(!can_accept_embedded_root()){
            error="embedded synchronous product requires its idle prepared live coordinator";
            return {};
        }
        auto submission=runtime_.scheduler().submit_synchronous_root(
            function,arguments,error,runtime_.tiers(),runtime_.operations());
        if(!submission)return {};
        embedded_synchronous_root_.emplace(EmbeddedSynchronousRoot{
            submission->id,submission->scope,submission->task,
            std::move(submission->synchronous_result)});
        const auto root_id=submission->id;
        while(!embedded_synchronous_root_->completed){
            if(!drain(error,{},ComponentJobRuntime::product_quantum,{},inline_external_effect,
                embedded_synchronous_root_->scope)){
                embedded_synchronous_root_.reset();
                return {};
            }
            if(!embedded_synchronous_root_->completed && last_turn_==ComponentJobPump::Turn::Waiting){
                error="embedded synchronous root is waiting for external work";
                std::string cancel_error;
                if(!runtime_.scheduler().cancel(root_id,cancel_error) && !cancel_error.empty())
                    error+="; cancellation failed: "+cancel_error;
                embedded_synchronous_root_.reset();
                return {};
            }
        }
        auto completed=std::move(*embedded_synchronous_root_);
        embedded_synchronous_root_.reset();
        return EmbeddedSynchronousResult{
            std::move(completed.result),completed.failure,
            std::move(completed.failure_value),std::move(completed.diagnostic)};
    }
    std::optional<ComponentJobPump::Turn> pump_embedded(std::uint64_t quantum,
        ComponentJobPump::ExternalEffect external_effect,std::string& error,
        bool propagate_external_callback_failure=false,
        ComponentJobPump::ExternalCallbackFailure* external_callback_failure=nullptr){
        if(!owner(error))return {};
        if(!external_live_listener_ || state_!=State::New){
            error="embedded HTTP pump requires its prepared external exchange listener";return {};
        }
        // Node owns this event loop and schedules subsequent pump turns itself.
        // The VJ HostLoop does not run in external-live mode, so its wake flag
        // cannot be consumed and must not gate this embedded scheduler pump.
        if(!drain(error,{},quantum,std::move(external_effect),{}, {},false,
            propagate_external_callback_failure))return {};
        if(propagate_external_callback_failure){
            auto callback_failure=pump_.take_external_callback_failure(
                last_turn_!=ComponentJobPump::Turn::ExternalCallbackThrew);
            if(callback_failure){
                if(!external_callback_failure){
                    error="external callback propagation requires its thrown value output";
                    return {};
                }
                *external_callback_failure=std::move(*callback_failure);
                if(last_turn_==ComponentJobPump::Turn::ExternalCallbackThrew)
                    return ComponentJobPump::Turn::ExternalCallbackThrew;
            }
        }
        return last_turn_;
    }

    bool prepare_external_live_handler(VjValue handler,std::uint32_t signature,std::string& error){
        if(!owner(error))return false;
        if(state_!=State::New || !values_ ||
            handler.tag!=VJ_VALUE_FUNCTION_ID || handler.auxiliary!=runtime_.references()->value_arena){
            error="external live handler requires a new coordinator and an owned function value";return false;
        }
        if(!external_live_wakeup_){
            error="external live handler requires its host event-loop wakeup";return false;
        }
        const auto& graph=runtime_.program()->shapes()->graph();
        if(!signature || signature>graph.nodes().size()){
            error="external live handler signature is outside the admitted type graph";return false;
        }
        const auto& node=graph.nodes()[signature-1];
        const auto request_node=runtime_.program()->source()->host_nominal_node(VJCompilerHostType::HttpRequest);
        const auto response_node=runtime_.program()->source()->host_nominal_node(VJCompilerHostType::HttpResponseHandle);
        const auto request_word=request_node ? graph.identity(*request_node) : std::nullopt;
        const auto response_word=response_node ? graph.identity(*response_node) : std::nullopt;
        const auto request_shape=node.kind==IR_TYPE_FUNCTION && node.children.size()==3
            ? graph.identity(node.children[1]) : std::nullopt;
        const auto response_shape=node.kind==IR_TYPE_FUNCTION && node.children.size()==3
            ? graph.identity(node.children[2]) : std::nullopt;
        const auto task_shape=node.kind==IR_TYPE_FUNCTION && node.children.size()==3
            ? graph.identity(node.children[0]) : std::nullopt;
        if(!request_word || !response_word || !request_shape || !response_shape || !task_shape ||
            *request_shape!=*request_word || *response_shape!=*response_word ||
            graph.nodes()[*task_shape-1].kind!=IR_TYPE_TASK ||
            graph.nodes()[*task_shape-1].children.size()!=1 ||
            graph.nodes()[graph.nodes()[*task_shape-1].children[0]].kind!=IR_TYPE_VOID){
            error="external live handler must have the checked (Request, ResponseHandle) -> Task signature";return false;
        }
        if(external_live_listener_){
            if(!graph.structurally_equivalent(signature-1,
                external_live_listener_->handler_signature-1)){
                error="external live handler differs from the prepared Request/ResponseHandle signature";
                return false;
            }
            return bool(runtime_.scheduler().prepare_callable(handler,signature,error));
        }
        auto listener=std::make_unique<Listener>();
        listener->live=true;
        listener->handler=handler;
        listener->handler_signature=signature;
        listener->multipart_limits.maximum_part_bytes=http_max_request_body_bytes;
        listener->handler_plan=runtime_.scheduler().prepare_callable(handler,signature,error);
        if(!listener->handler_plan)return false;
        external_live_listener_=std::move(listener);
        return true;
    }

    std::optional<std::uint64_t> admit_external_live_request(HttpRequestValueInput input,
        std::shared_ptr<HttpTransportRequestBodyStream> body_stream,
        std::shared_ptr<ComponentHttpLiveResponseExchange> response,
        std::optional<std::pair<VjValue,std::uint32_t>> selected_handler,
        std::string& error){
        if(!owner(error))return {};
        if(state_!=State::New || !external_live_listener_ || !values_ || !body_stream || !response ||
            !next_external_request_id_ ||
            next_external_request_id_>static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) ||
            !next_live_token_ ||
            next_live_token_>static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())){
            error="external live request requires its prepared coordinator, body stream, response exchange and available identity";return {};
        }
        const ComponentJobScheduler::CallablePlan* handler_plan =
            &*external_live_listener_->handler_plan;
        std::optional<ComponentJobScheduler::CallablePlan> selected_handler_plan;
        if (selected_handler) {
            const auto [handler,signature] = *selected_handler;
            const auto& graph = runtime_.program()->shapes()->graph();
            if (!signature || signature > graph.nodes().size() ||
                !graph.structurally_equivalent(signature - 1,
                    external_live_listener_->handler_signature - 1)) {
                error = "external live request handler differs from its admitted Request/ResponseHandle signature";
                return {};
            }
            selected_handler_plan = runtime_.scheduler().prepare_callable(handler,signature,error);
            if (!selected_handler_plan) return {};
            handler_plan = &*selected_handler_plan;
        }
        const auto request_method=input.method;
        const auto request_path=input.path;
        const auto request_id=next_external_request_id_++;
        const auto body_stream_token=next_body_stream_token_++;
        if(!body_stream_token || body_stream_token>static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())){
            error="HTTP request body stream capability could not be allocated";return {};
        }
        if(!server_registry_->register_request_body_stream(body_stream_token,body_stream,error))return {};
        struct BodyStreamRegistration {
            std::shared_ptr<ComponentHttpServerRegistry> registry;
            std::uint64_t token;
            bool active=true;
            ~BodyStreamRegistration(){if(active)registry->erase_request_body_stream(token);}
            void commit() noexcept {active=false;}
        } body_registration{server_registry_,body_stream_token};
        auto sealed=values_->make_request(std::move(input),body_stream_token,error);
        if(!sealed)return {};
        std::shared_ptr<ComponentOwnedValue> retained(std::move(sealed));
        std::optional<ComponentJobScheduler::RootSubmission> submission;
        if(!retained->borrow([&](auto words,std::string& detail){
            const std::array<std::uint64_t,1> handle{next_live_token_};
            const std::array<std::span<const std::uint64_t>,2> arguments{words,handle};
            submission=runtime_.scheduler().submit_callable(*handler_plan,arguments,
                detail,runtime_.tiers(),runtime_.operations());
            return bool(submission);
        },error))return {};
        if(!submission)return {};
        struct SubmissionGuard {
            ComponentJobRuntime& runtime;
            ComponentJobScheduler::Id id;
            bool active=true;
            ~SubmissionGuard(){if(active){std::string ignored;(void)runtime.scheduler().cancel(id,ignored);}}
            void commit() noexcept {active=false;}
        } submission_guard{runtime_,submission->id};
        submission->scope->bind_live_request(request_id);
        Request pending{external_live_listener_.get(),submission->scope,request_id,submission->id,
            submission->task,std::move(retained),request_method,request_path,{},true,false,false,
            submission->synchronous_result,{}};
        pending.body_stream_token=body_stream_token;
        pending.body_stream=std::move(body_stream);
        const auto scheduler=submission->id.slot();
        if(scheduler>=scheduler_requests_.size())scheduler_requests_.resize(scheduler+1,no_request_);
        const auto index=free_request_==no_request_ ? requests_.size() : free_request_;
        if(index==requests_.size())requests_.emplace_back();
        else free_request_=requests_[index].next_free;
        const auto live_token=next_live_token_++;
        pending.live_token=live_token;
        pending.live_response=std::move(response);
        requests_[index].entry.emplace(std::move(pending));
        scheduler_requests_[scheduler]=index;
        live_requests_.emplace(live_token,index);
        body_stream_requests_.emplace(body_stream_token,index);
        ++request_count_;
        ++external_live_listener_->requests;
        runtime_.scheduler().bind_http_request_diagnostic(submission->id,request_id);
        body_registration.commit();
        submission_guard.commit();
        if(!requests_[index].entry->live_response->on_response_complete(
            [this,life=std::weak_ptr(callback_lifetime_),live_token](auto terminal){
                if(!life.expired())complete_live_transport(live_token,terminal);
            })){
            complete_live_transport(live_token,HttpTransportTerminal::aborted);
            error="external response exchange refused its completion callback";
            return {};
        }
        loop_.wake();
        return request_id;
    }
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
        state_=State::Draining;
        for (auto& listener : listeners_)
            if (listener && !request_listener_drain(*listener,-1,error)) return false;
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
        if (!worker_failure_.empty()) { error = worker_failure_; return false; }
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
        if (source_finished_ && synchronous_source_result_)
            return std::pair{source_result_word_,*synchronous_source_result_};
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
        for (auto& listener : listeners_) {
            if (!listener) continue;
            if (listener->service_task) listener->service_task->cancel();
            if (listener->readiness_task) listener->readiness_task->cancel();
            if (listener->transport) listener->transport->close();
        }
        state_=State::Closed;if(loop_work_){loop_.release_work();loop_work_=false;}return true;
    }
};

} // namespace vj::engine::cpp
