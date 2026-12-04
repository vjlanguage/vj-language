#pragma once
#include "vj/database_resource.hpp"
#include "vj/sqlite_worker_queue.hpp"
#include "vj/runtime/startup_trace_impl.hpp"
#include "vj/runtime/diagnostic_config.hpp"
#include "vj/host_loop.hpp"
#include <array>
#include <deque>
#include <atomic>

namespace vj::engine::cpp {
// Native scheduling and physical ownership, independent of managed Task/value storage.
class NativeDatabaseOperations final {
public:
    using Operation=SqliteWorkerQueue::Operation;
    using Clock=std::chrono::steady_clock;
    struct Input{
        Operation operation=Operation::Query;
        bool close=false;
        std::string filename;
        SqliteWorkerQueue::StatementText sql;
        std::vector<SqliteValue> parameters;
        std::shared_ptr<DatabaseResource> database;
        std::shared_ptr<DatabaseTransactionState> transaction;
        std::vector<SqliteWorkerQueue::WriteStep> batch;
        std::size_t owner_slot=0;
    };
    enum class Failure{None,Admission,Worker,Publication,Cancelled,Cleanup};
    struct Outcome{
        std::uint64_t id=0;
        std::optional<SqliteRows> rows;
        std::optional<std::int64_t> affected;
        std::unique_ptr<SqlitePool> pool;
        std::shared_ptr<DatabaseTransactionState> transaction;
        SqliteError error;
        bool cancelled=false;
        Failure failure=Failure::None;
        Clock::time_point profile_submitted{}, profile_acquired{}, profile_worker_started{}, profile_worker_finished{}, profile_completion_published{}, profile_coordinator_drain_started{}, profile_owner_drain_started{}, profile_owner_accepted{};
        HostLoop::DrainOrigin profile_drain_origin=HostLoop::DrainOrigin::NonWake;
        Clock::time_point profile_handler_entered{};
        Clock::time_point profile_native_wake_callback_entered{};
        int profile_native_wake_blocker_type = -1;
        Clock::time_point profile_native_wake_signal_started{};
        Clock::time_point profile_native_wake_signal_returned{};
        std::uint64_t profile_native_wake_generation=0;
        std::size_t owner_slot=0;
    };
private:
    struct Wake{
        std::mutex mutex;
        std::shared_ptr<NativeCompletionWake> target;
        std::atomic<bool> signaled{false};
        static void notify(void* opaque) noexcept{
            auto& self=*static_cast<Wake*>(opaque);
            if(self.signaled.exchange(true,std::memory_order_acq_rel))return;
            std::lock_guard lock(self.mutex);
            if(self.target)self.target->notify();
        }
    };
    struct Job{
        Operation operation;
        bool close=false,writer=false,cancelled=false,done=false,budget_initialized=false;
        bool park_observed=false;
        std::size_t bytes=0;
        std::shared_ptr<DatabaseResource> database;
        std::shared_ptr<DatabaseTransactionState> transaction;
        std::shared_ptr<DatabaseTransactionRetirement> retirement;
        std::optional<SqlitePool::RetirementReceipt> reader_receipt;
        std::optional<SqliteWorkerQueue::Request> waiting;
        Job* waiting_previous=nullptr;
        Job* waiting_next=nullptr;
        std::optional<Clock::time_point> parked;
        std::optional<Clock::time_point> admission_started;
        std::optional<Clock::time_point> admission_retry_at;
        Clock::time_point profile_writer_granted{}, profile_writer_ready{};
        std::chrono::nanoseconds remaining{};
        Outcome result;
        std::unique_ptr<SqlitePool> cancelled_pool;
    };
    // A job stays in its slot through worker completion and any retry.
    // Shutdown drains the worker queue before destroying the slots.
    static_assert(std::is_nothrow_move_constructible_v<Job>);
    struct JobEntry final : Job {
        explicit JobEntry(Job&& job) noexcept : Job(std::move(job)) {
            if(waiting)waiting->cancellation=&cancellation;
        }
        std::atomic<bool> cancellation{false};
    };
    std::shared_ptr<Wake> wake_=std::make_shared<Wake>();
    std::shared_ptr<DatabaseServiceOwner> owner_;
    std::unique_ptr<SqliteCleanupQueue> cleanup_;
    std::unique_ptr<SqliteWorkerQueue> queue_;
    // The low bits locate the slot. The sequence keeps IDs ordered and
    // distinguishes a new job from an earlier occupant of the same slot.
    static constexpr unsigned job_slot_bits_=17;
    static constexpr std::uint64_t job_slot_mask_=(std::uint64_t{1}<<job_slot_bits_)-1;
    static constexpr std::size_t no_free_job_=static_cast<std::size_t>(-1);
    struct JobSlot {
        std::optional<JobEntry> entry;
        std::size_t next_free=no_free_job_;
    };
    std::deque<JobSlot> jobs_;
    std::size_t free_job_=no_free_job_, job_count_=0;
    std::array<Job*,64> close_order_{};
    const JobEntry* find_job(std::uint64_t id) const noexcept {
        const auto index=id & job_slot_mask_;
        if(index>=jobs_.size())return nullptr;
        const auto& entry=jobs_[index].entry;
        return entry && entry->result.id==id ? &*entry : nullptr;
    }
    JobEntry* find_job(std::uint64_t id) noexcept {
        return const_cast<JobEntry*>(std::as_const(*this).find_job(id));
    }
    void erase_job(std::uint64_t id) noexcept {
        const auto index=id & job_slot_mask_;
        auto& slot=jobs_[index];
        slot.entry.reset();
        slot.next_free=free_job_;
        free_job_=index;
        --job_count_;
    }
    std::vector<Job*> ready_jobs_;
    std::vector<Job*> deferred_jobs_;
    static bool later_job(const Job* left, const Job* right) noexcept {
        return left->result.id > right->result.id;
    }
    std::size_t close_jobs_ = 0;
    // Only waiting jobs with a deferred pool retry count here.
    std::size_t admission_retries_ = 0;
    Job* first_waiting_=nullptr;
    Job* last_waiting_=nullptr;
    void link_waiting(Job& job) noexcept {
        // New submissions append at the tail; resumed jobs retain ID order.
        auto* previous=last_waiting_;
        while(previous && previous->result.id>job.result.id)previous=previous->waiting_previous;
        auto* next=previous?previous->waiting_next:first_waiting_;
        job.waiting_previous=previous;
        job.waiting_next=next;
        if(previous)previous->waiting_next=&job;else first_waiting_=&job;
        if(next)next->waiting_previous=&job;else last_waiting_=&job;
    }
    void clear_admission_retry(Job& job) noexcept {
        if (!job.admission_retry_at) return;
        job.admission_retry_at.reset();
        --admission_retries_;
    }
    void clear_waiting(Job& job) noexcept {
        if (!job.waiting) return;
        clear_admission_retry(job);
        if(job.waiting_previous)job.waiting_previous->waiting_next=job.waiting_next;
        else first_waiting_=job.waiting_next;
        if(job.waiting_next)job.waiting_next->waiting_previous=job.waiting_previous;
        else last_waiting_=job.waiting_previous;
        job.waiting_previous=nullptr;
        job.waiting_next=nullptr;
        job.waiting.reset();
    }
    std::vector<std::weak_ptr<DatabaseResource>> databases_;
    struct TransactionEntry{std::weak_ptr<DatabaseTransactionState> state;std::uint64_t reserved=0;};
    std::vector<TransactionEntry> transactions_;
    TransactionEntry* transaction_entry(const std::shared_ptr<DatabaseTransactionState>& state){
        for(auto& entry:transactions_)if(entry.state.lock()==state)return &entry;
        return nullptr;
    }
    void prune_transactions(){std::erase_if(transactions_,[](const auto& entry){return entry.state.expired();});}
    struct Retirement {
        std::shared_ptr<DatabaseTransactionRetirement> record;
        std::weak_ptr<DatabaseResource> database;
    };
    std::vector<Retirement> retirements_;
    std::uint64_t next_=1;
    std::size_t workers_,capacity_,budget_,bytes_=0,connections_;
    static constexpr std::array<const char*, 6> http_profile_operations_{
        "query", "execute", "open", "begin", "commit", "rollback"};
    static_assert(http_profile_operations_.size() == static_cast<unsigned>(Operation::Rollback) + 1);
    struct HttpProfileSample {
        const char* drain_origin;
        const char* wake_blocker;
        std::uint64_t generation;
        std::array<double, 9> milliseconds;
        Clock::time_point acquired;
        Clock::time_point worker_started;
    };
    struct HttpProfileWindow {
        std::array<HttpProfileSample, 128> samples{};
        std::size_t next = 0;
        std::size_t size = 0;
    };
    std::unique_ptr<std::array<HttpProfileWindow, http_profile_operations_.size()>> http_profile_;
    void write_http_profile() const noexcept {
        if (!http_profile_) return;
        const auto owner_identity = std::hash<std::thread::id>{}(thread_);
        const auto nanoseconds = [](Clock::time_point time) {
            return static_cast<long long>(
                std::chrono::duration_cast<std::chrono::nanoseconds>(time.time_since_epoch()).count());
        };
        for (std::size_t operation = 0; operation < http_profile_->size(); ++operation) {
            const auto& window = (*http_profile_)[operation];
            const auto start = (window.next + window.samples.size() - window.size) % window.samples.size();
            for (std::size_t i = 0; i < window.size; ++i) {
                const auto& sample = window.samples[(start + i) % window.samples.size()];
                const auto& ms = sample.milliseconds;
                std::fprintf(stderr, "[VJ_HTTP_PROFILE] component_db_async owner=%s drain_origin=%s wake_blocker=%s wake_generation=%llu publish_to_signal_ms=%.3f signal_call_ms=%.3f signal_to_callback_ms=%.3f queue_ms=%.3f acquire_ms=%.3f worker_ms=%.3f owner_after_ms=%.3f writer_grant_ms=%.3f writer_drain_ms=%.3f owner_thread=%zu acquired_ns=%lld worker_started_ns=%lld\n",
                    http_profile_operations_[operation], sample.drain_origin, sample.wake_blocker,
                    static_cast<unsigned long long>(sample.generation),
                    ms[0], ms[1], ms[2], ms[3], ms[4], ms[5], ms[6], ms[7], ms[8],
                    owner_identity, nanoseconds(sample.acquired), nanoseconds(sample.worker_started));
            }
        }
    }
    SqliteStorageConfig storage_;
    std::shared_ptr<SqliteWorkerQueue::ExecutionPool> shared_pool_;
    const std::thread::id thread_=std::this_thread::get_id();
    bool stopped_=false,busy_=false;
    bool owner(std::string& error) const{
        error.clear();if(thread_!=std::this_thread::get_id() || busy_ || stopped_){error="native database owner is not live and idle";return false;}return true;
    }
    struct Busy{bool& value;explicit Busy(bool& flag):value(flag){value=true;}~Busy(){value=false;}};
    static void retirement_requested(void*,DatabaseTransactionRetirement& record) noexcept{record.requested=true;}
    void start(){
        if(queue_)return;
        auto cleanup=std::make_unique<SqliteCleanupQueue>(Wake::notify,wake_.get());
        auto queue=std::make_unique<SqliteWorkerQueue>(workers_,capacity_,Wake::notify,wake_.get(),
            vj::runtime::runtime_diagnostic_config().http_profile_set,shared_pool_);
        cleanup_=std::move(cleanup);queue_=std::move(queue);
    }
    void retire(DatabaseTransactionState& state) noexcept{
        state.status=DatabaseTransactionState::Status::Done;state.lease.reset();
        if(state.retirement)state.retirement->requested=true;
    }
    void finish(Job& job) noexcept{
        if(job.done) return;
        if(job.retirement && !job.transaction)job.retirement->requested=true;
        job.done=true;
        // Nontransactional jobs have already requested retirement here.
        // Once their receipt is ready it cannot become pending again.
        if (!job.transaction && !job.cancelled_pool && ready(job)) {
            ready_jobs_.push_back(&job);
            std::push_heap(ready_jobs_.begin(), ready_jobs_.end(), later_job);
        } else {
            deferred_jobs_.push_back(&job);
        }
    }
    bool admission_wait_expired(Job& job) {
        const auto now=Clock::now();
        if(!job.admission_started)job.admission_started=now;
        const bool expired=now-*job.admission_started>=std::chrono::milliseconds(storage_.busy_timeout_milliseconds);
        if (!expired) {
            if (!job.admission_retry_at) ++admission_retries_;
            job.admission_retry_at = now + std::chrono::milliseconds(1);
        }
        return expired;
    }
    void fail(Job& job,int code,std::string_view message){
        job.result.error={code,std::string(message)};job.result.failure=Failure::Admission;
        clear_waiting(job);
        if(job.transaction){retire(*job.transaction);if(auto* entry=transaction_entry(job.transaction))entry->reserved=0;}
        finish(job);
    }
    void retry_admission(const DatabaseResource& database) noexcept {
        // A completion without blocked admissions cannot change dispatch.
        for (auto* job = first_waiting_; admission_retries_ && job; job = job->waiting_next) {
            if (job->database.get() == &database) clear_admission_retry(*job);
        }
    }
    void collect_retirements(){
        std::erase_if(retirements_,[this](const Retirement& retirement){
            const auto& record = retirement.record;
            if(!record->requested || (record->receipt && !record->receipt->ready()))return false;
            const bool releases_writer = static_cast<bool>(record->writer);
            record->execution_intent.reset();
            record->writer.reset();
            // Cleanup can retire the ticket after the last worker completion.
            if (releases_writer)
                if (const auto database = retirement.database.lock()) retry_admission(*database);
            return true;
        });
    }
    bool ready(const Job& job) const{
        return job.done && (!job.cancelled_pool || job.cancelled_pool->status().closed) &&
            (!job.reader_receipt || job.reader_receipt->ready()) &&
            (!job.retirement || !job.retirement->requested || !job.retirement->receipt || job.retirement->receipt->ready());
    }
    bool execution_intent(Job& job,SqliteError& error){
        auto& record=*job.retirement;
        if(!record.execution_intent)record.execution_intent=job.database->request_execution_intent_accepted(*record.writer,error);
        if(!record.execution_intent)return false;
        if (job.writer && job.waiting->profile && job.profile_writer_granted == Clock::time_point{})
            job.profile_writer_granted = Clock::now();
        switch(record.execution_intent->poll()){
        case SqlitePool::ExecutionIntent::Progress::Ready:
            if (job.writer && job.waiting->profile && job.profile_writer_ready == Clock::time_point{})
                job.profile_writer_ready = Clock::now();
            return true;
        case SqlitePool::ExecutionIntent::Progress::Draining:error={5,"writer execution is draining reads"};return false;
        case SqlitePool::ExecutionIntent::Progress::Closed:error={21,"database closed before writer execution"};return false;
        case SqlitePool::ExecutionIntent::Progress::Unusable:error={21,"database has no usable connection"};return false;
        }
        std::terminate();
    }
    void dispatch(){
        for(auto* next=first_waiting_;next;){
            auto& job=*next;
            next=job.waiting_next;
            const auto id=job.result.id;
            if(job.cancelled){fail(job,9,"native database operation cancelled");job.result.failure=Failure::Cancelled;continue;}
            try{
            auto& request=*job.waiting;SqliteError error;
            if(job.operation==Operation::Begin && job.database->status().closing){fail(job,21,"database closed before begin");continue;}
            if(job.parked){
                const auto elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-*job.parked);
                if(elapsed<std::min(job.remaining,std::chrono::nanoseconds(std::chrono::milliseconds(1))))continue;
                job.remaining-=std::min(job.remaining,elapsed);request.busy_budget_exhausted=job.remaining.count()==0;job.parked.reset();
            }
            if(job.admission_retry_at){
                if(Clock::now()<*job.admission_retry_at)continue;
                clear_admission_retry(job);
            }
            if(job.transaction){
                auto& state=*job.transaction;auto* serial=transaction_entry(job.transaction);
                if(!serial)std::terminate();if(serial->reserved && serial->reserved!=id)continue;
                if(state.status==DatabaseTransactionState::Status::Done){fail(job,21,"transaction has ended");continue;}
                if(!request.lease){
                    if(state.in_flight)continue;
                    if(!state.lease){retire(state);fail(job,21,"transaction has no lease");continue;}
                    if(job.operation==Operation::Commit && !execution_intent(job,error)){
                        if(error.code==5) { if(admission_wait_expired(job))fail(job,5,"SQLite pool admission timed out"); continue; }
                        fail(job,error.code,error.message);continue;
                    }
                    request.lease=std::move(state.lease);
                    serial->reserved=id;
                }
            }else if(job.database && !request.lease){
                if(job.writer){
                    if(!job.retirement->writer)job.retirement->writer=job.database->request_writer_accepted(error);
                    if(!job.retirement->writer){fail(job,error.code,error.message);continue;}
                    // BEGIN is the write-lock boundary for an explicit
                    // transaction. Establish the execution intent before
                    // binding the lease so rollback-journal readers are
                    // drained before BEGIN IMMEDIATE reaches SQLite.
                    if(!execution_intent(job,error)){
                        if(error.code==5) { if(admission_wait_expired(job))fail(job,5,"SQLite pool admission timed out"); continue; }
                        fail(job,error.code,error.message);continue;
                    }
                    request.lease=job.database->acquire_writer_accepted(*job.retirement->writer,error);
                }else request.lease=job.database->acquire_accepted(error);
                if(!request.lease){
                    const auto status=job.database->status();
                    if(error.retryable_admission || (error.code==5 && (status.leased || status.cleanup_pending || status.writer_reserved || status.writer_execution_pending || job.writer))) {
                        if(admission_wait_expired(job))fail(job,5,"SQLite pool admission timed out");
                        continue;
                    }
                    fail(job,error.code,error.message);continue;
                }
                job.admission_started.reset();
                clear_admission_retry(job);
            }
            request.classify_writes=job.operation==Operation::Query && !job.transaction && !job.writer;
            if(request.lease){
                auto& receipt=job.retirement ? job.retirement->receipt : job.reader_receipt;
                if(!receipt)receipt=request.lease->retirement_receipt();
                if(!job.budget_initialized){job.remaining=std::chrono::milliseconds(request.lease->busy_timeout_milliseconds());job.budget_initialized=true;}
                request.busy_budget_exhausted=job.remaining.count()==0;
            }
            if (vj::runtime::runtime_diagnostic_config().http_profile_set) {
                request.profile = true;
                request.profile_acquired = Clock::now();
            }
            if(!queue_->submit(request,error)){
                if(job.transaction && request.lease){job.transaction->lease=std::move(request.lease);job.transaction->in_flight=false;}
                if(error.code==5) { if(admission_wait_expired(job))fail(job,5,"SQLite worker admission timed out"); continue; }
                fail(job,error.code,error.message);continue;
            }
            if(job.transaction)job.transaction->in_flight=true;
            clear_waiting(job);
            }catch(...){
                job.result.error.code=7;job.result.error.message.clear();job.result.failure=Failure::Publication;clear_waiting(job);
                if(job.transaction){retire(*job.transaction);if(auto* entry=transaction_entry(job.transaction))entry->reserved=0;}finish(job);
            }
        }
    }
    void accept(SqliteWorkerQueue::Completion completion,Clock::time_point coordinator_drain_started,
            Clock::time_point owner_drain_started,HostLoop::DrainContext drain_context){
        auto* found=find_job(completion.id);if(!found)std::terminate();auto& job=*found;
        const auto owner_accepted=completion.profile_worker_finished!=Clock::time_point{}?Clock::now():Clock::time_point{};
        if(completion.parked_read && !job.cancelled){
            // Observe owner-accepted waiting, never the worker's borrowed lease.
            // One record per job bounds diagnostics across repeated busy retries.
            if(!job.park_observed && vj::runtime::startup_trace_process_enabled()){
                vj::runtime::startup_trace_process_metric("cpp.database.operation.parked",completion.id);
                job.park_observed=true;
            }
            if(job.transaction)job.transaction->in_flight=false;
            job.parked=completion.parked_at;job.waiting=std::move(completion.parked_read);link_waiting(job);return;
        }
        if(completion.deferred_write && !job.cancelled){
            auto retirement=std::make_shared<DatabaseTransactionRetirement>();
            retirements_.push_back({retirement,job.database});
            job.retirement=std::move(retirement);
            job.reader_receipt.reset();
            job.writer=true;job.waiting=std::move(completion.deferred_write);link_waiting(job);return;
        }
        completion.parked_read.reset();completion.deferred_write.reset();
        job.result.cancelled=job.cancelled;
        job.result.profile_submitted=completion.profile_submitted;
        job.result.profile_acquired=completion.profile_acquired;
        job.result.profile_worker_started=completion.profile_worker_started;
        job.result.profile_worker_finished=completion.profile_worker_finished;
        job.result.profile_completion_published=completion.profile_completion_published;
        job.result.profile_coordinator_drain_started=coordinator_drain_started;
        job.result.profile_owner_drain_started=owner_drain_started;
        job.result.profile_owner_accepted=owner_accepted;
        job.result.profile_drain_origin=drain_context.origin;
        job.result.profile_handler_entered=drain_context.handler_entered;
        job.result.profile_native_wake_callback_entered=drain_context.native_wake_callback_entered;
        job.result.profile_native_wake_blocker_type=drain_context.native_wake_blocker_type;
        job.result.profile_native_wake_signal_started=drain_context.native_wake_signal_started;
        job.result.profile_native_wake_signal_returned=drain_context.native_wake_signal_returned;
        job.result.profile_native_wake_generation=drain_context.native_wake_generation;
        // Keep the trailing samples and emit them after native work stops.
        const auto operation_index = static_cast<unsigned>(job.operation);
        if (completion.profile_worker_finished != Clock::time_point{} && http_profile_) {
            const auto ms = [](Clock::time_point start, Clock::time_point end) {
                return start != Clock::time_point{} && end != Clock::time_point{}
                    ? std::chrono::duration<double, std::milli>(end - start).count() : 0.0;
            };
            const char* wake_blocker = "none";
            switch (job.result.profile_native_wake_blocker_type) {
            case 0: wake_blocker = "socket"; break;
            case 1: wake_blocker = "shutdown"; break;
            case 2: wake_blocker = "semi_socket"; break;
            case 3: wake_blocker = "callback"; break;
            default: break;
            }
            const char* drain_origin = "non_wake";
            switch (job.result.profile_drain_origin) {
            case HostLoop::DrainOrigin::WakeHandler: drain_origin = "wake_handler"; break;
            case HostLoop::DrainOrigin::PostHandler: drain_origin = "post_handler"; break;
            case HostLoop::DrainOrigin::NonWake: break;
            }
            auto& window = (*http_profile_)[operation_index];
            window.samples[window.next] = {drain_origin, wake_blocker, job.result.profile_native_wake_generation, {
                ms(job.result.profile_completion_published, job.result.profile_native_wake_signal_started),
                ms(job.result.profile_native_wake_signal_started, job.result.profile_native_wake_signal_returned),
                ms(job.result.profile_native_wake_signal_returned, job.result.profile_native_wake_callback_entered),
                ms(completion.profile_submitted, completion.profile_worker_started),
                ms(completion.profile_acquired, completion.profile_worker_started),
                ms(completion.profile_worker_started, completion.profile_worker_finished),
                ms(completion.profile_worker_finished, owner_accepted),
                ms(completion.profile_submitted, job.profile_writer_granted),
                ms(job.profile_writer_granted, job.profile_writer_ready)},
                completion.profile_acquired, completion.profile_worker_started};
            window.next = (window.next + 1) % window.samples.size();
            if (window.size < window.samples.size()) ++window.size;
        }
        if(job.cancelled){completion.lease.reset();job.cancelled_pool=std::move(completion.pool);if(job.cancelled_pool)job.cancelled_pool->begin_close(SqlitePool::OutcomeOwner::Registry);job.result.error={9,"native database operation cancelled"};job.result.failure=Failure::Cancelled;}
        else{
            job.result.error=std::move(completion.error);if(job.result.error.code)job.result.failure=Failure::Worker;
            job.result.rows=std::move(completion.rows);job.result.affected=completion.affected;
            job.result.pool=std::move(completion.pool);
            if(job.operation==Operation::Begin && !job.result.error.code){
                if(job.database->status().closing){job.result.error={21,"database closed during begin"};job.result.failure=Failure::Admission;}
                else if(!completion.transaction_active){job.result.error={21,"native begin did not establish a transaction"};job.result.failure=Failure::Publication;}
                else{
                    auto state=std::make_shared<DatabaseTransactionState>();state->database=job.database;state->owner=owner_;
                    state->lease=std::move(completion.lease);state->retirement=job.retirement;
                    prune_transactions();transactions_.push_back({state,0});job.result.transaction=std::move(state);
                }
            }
        }
        bool released_pool_lease = false;
        if(job.transaction){
            auto& state=*job.transaction;state.in_flight=false;
            if(auto* entry=transaction_entry(job.transaction))entry->reserved=0;
            if(!job.cancelled && (job.result.failure==Failure::None || job.result.failure==Failure::Worker) && completion.transaction_active &&
                job.operation!=Operation::Commit && job.operation!=Operation::Rollback && state.status!=DatabaseTransactionState::Status::Done)
                state.lease=std::move(completion.lease);
            else{released_pool_lease=static_cast<bool>(completion.lease);completion.lease.reset();retire(state);}
        }else{
            released_pool_lease=static_cast<bool>(completion.lease);
        }
        completion.lease.reset();
        if (released_pool_lease && job.database) retry_admission(*job.database);
        if(job.result.transaction)job.retirement.reset();
        finish(job);
    }
    void close_waiters(){
        if (close_jobs_ == 0) return;
        for(std::size_t i=0;i<close_jobs_;++i){
            auto& job=*close_order_[i];if(job.done)continue;
            try{
            bool active=false;
            for(const auto& slot:jobs_){
                const auto& pending=slot.entry;
                if(pending && !pending->close && !pending->done && pending->database==job.database){active=true;break;}
            }
            if(active)continue;
            for(auto& entry:transactions_)if(auto state=entry.state.lock();state && state->database==job.database && !state->in_flight)retire(*state);
            const auto status=job.database->status();if(status.leased || status.cleanup_pending)continue;
            if(!status.closed){job.database->begin_close();continue;}
            if(status.cleanup_error){job.result.error=*status.cleanup_error;job.result.failure=Failure::Cleanup;}
            job.database->acknowledge_cleanup_outcome();finish(job);
            }catch(...){job.result.error.code=7;job.result.error.message.clear();job.result.failure=Failure::Publication;finish(job);}
        }
    }
public:
    NativeDatabaseOperations(std::size_t workers=2,std::size_t capacity=256,std::size_t bytes=128*1024*1024,
        SqliteStorageConfig storage={},std::size_t connections=2,
        std::shared_ptr<SqliteWorkerQueue::ExecutionPool> shared_pool={})
        :workers_(workers),capacity_(capacity),budget_(bytes),connections_(connections),storage_(storage),shared_pool_(std::move(shared_pool)){
        if(!workers || !capacity || capacity>65536 || !bytes || connections<2 || connections>64)throw std::invalid_argument("invalid native database owner budgets");
        if (vj::runtime::runtime_diagnostic_config().http_profile_set)
            http_profile_ = std::make_unique<std::array<HttpProfileWindow, http_profile_operations_.size()>>();
        owner_=std::make_shared<DatabaseServiceOwner>(DatabaseServiceOwner{wake_.get(),this,retirement_requested,Wake::notify});
    }
    NativeDatabaseOperations(const NativeDatabaseOperations&)=delete;
    ~NativeDatabaseOperations(){shutdown();write_http_profile();}
    bool started() const noexcept{if(thread_!=std::this_thread::get_id())std::terminate();return bool(queue_);}
    bool set_wakeup(std::shared_ptr<NativeCompletionWake> wake,std::string& error){
        if(!owner(error))return false;std::lock_guard lock(wake_->mutex);wake_->target=std::move(wake);
        if(wake_->signaled.load(std::memory_order_acquire) && wake_->target)wake_->target->notify();return true;
    }
    std::optional<std::uint64_t> submit(Input input,std::string& error){
        if(!owner(error))return {};Busy guard(busy_);
        if((input.close?close_jobs_>=close_order_.size():job_count_-close_jobs_>=capacity_) ||
           next_>(UINT64_MAX>>job_slot_bits_)){error="native database job capacity exhausted";return {};}
        if (!input.batch.empty() && (input.operation != Operation::Execute || input.close ||
            input.transaction || !input.sql.empty() || !input.parameters.empty())) {
            error = "native batch requires a detached execute on a database";
            return {};
        }
        std::size_t bytes = 0;
        const auto charge = [&](std::size_t amount) {
            if (amount > budget_ - bytes_ - bytes) return false;
            bytes += amount;
            return true;
        };
        const auto charge_statement = [&](std::string_view sql, std::span<const SqliteValue> parameters) {
            if (!charge(sql.size()) || parameters.size() > (budget_ - bytes_ - bytes) / sizeof(SqliteValue))
                return false;
            if (!charge(parameters.size() * sizeof(SqliteValue))) return false;
            for (const auto& value : parameters)
                if (const auto* text = std::get_if<std::string>(&value); text && !charge(text->size()))
                    return false;
            return true;
        };
        if (!charge(input.filename.size()) || !charge_statement(input.sql.view(), input.parameters) ||
            input.batch.size() > (budget_ - bytes_ - bytes) / sizeof(SqliteWorkerQueue::WriteStep)) {
            error = "native database input byte budget exhausted";
            return {};
        }
        if (!charge(input.batch.size() * sizeof(SqliteWorkerQueue::WriteStep))) std::terminate();
        for (const auto& step : input.batch) {
            if (!charge_statement(step.sql, step.parameters)) {
                error = "native database input byte budget exhausted";
                return {};
            }
        }
        if(input.transaction){
            bool issued=transaction_entry(input.transaction)!=nullptr;
            if(!issued || !input.transaction->retirement || input.transaction->owner!=owner_ || input.transaction->status!=DatabaseTransactionState::Status::Active){error="native transaction is foreign or ended";return {};}
            input.database=input.transaction->database;
        }
        if(input.close && (!input.database || input.transaction)){error="close requires a database";return {};}
        if(input.operation==Operation::Open){
            if(input.close || input.database || input.transaction || input.filename.empty() || input.filename.find('\0')!=std::string::npos || !input.sql.empty() || !input.parameters.empty()){
                error="open requires one detached SQLite filename";return {};
            }
        }else if(!input.database || (!input.close && input.database->status().closing)){
            error="native database admission is closed or absent";return {};
        }
        if(!input.transaction && (input.operation==Operation::Commit || input.operation==Operation::Rollback)){
            error="transaction control requires its native state";return {};
        }
        if(static_cast<unsigned>(input.operation)>static_cast<unsigned>(Operation::Rollback) ||
            (input.operation!=Operation::Open && !input.filename.empty()) ||
            (input.transaction && (input.operation==Operation::Open || input.operation==Operation::Begin)) ||
            ((input.operation==Operation::Begin || input.operation==Operation::Commit || input.operation==Operation::Rollback || input.close) &&
             (!input.sql.empty() || !input.parameters.empty()))){error="native database operation/input contract differs";return {};}
        // Reserve a completion slot for every admitted job before publication.
        // Finishing a job must remain non-allocating, including error paths.
        const auto reserve_completion = [&](auto& completions) {
            if (completions.capacity() <= job_count_)
                completions.reserve(job_count_ + std::max(job_count_, std::size_t{1}));
        };
        reserve_completion(ready_jobs_);
        reserve_completion(deferred_jobs_);
        start();
        const auto index=free_job_==no_free_job_ ? jobs_.size() : free_job_;
        const auto id=(next_<<job_slot_bits_) | index;
        Job job{};job.operation=input.operation;job.close=input.close;job.bytes=bytes;job.result.id=id;
        job.result.owner_slot=input.owner_slot;
        job.database=std::move(input.database);job.transaction=std::move(input.transaction);
        job.writer=!job.transaction && (job.operation==Operation::Execute || job.operation==Operation::Begin);
        if(!job.close){
            if(job.transaction)job.retirement=job.transaction->retirement;
            else if(job.writer){
                job.retirement=std::make_shared<DatabaseTransactionRetirement>();
                if(job.writer && retirements_.size()==retirements_.capacity())
                    retirements_.reserve(retirements_.size()+std::max(retirements_.size(),std::size_t{1}));
            }
            job.waiting=SqliteWorkerQueue::Request{id,job.operation,{},std::move(input.sql),std::move(input.parameters),{},bool(job.transaction)};
            job.waiting->batch = std::move(input.batch);
            if (vj::runtime::runtime_diagnostic_config().http_profile_set) {
                job.waiting->profile = true;
                job.waiting->profile_submitted = Clock::now();
            }
            if(job.operation==Operation::Open){const auto count=input.filename==":memory:"?1:connections_;job.waiting->open=SqliteWorkerQueue::OpenOptions{std::move(input.filename),count,storage_,cleanup_.get()};}
        }
        if(job.database){std::erase_if(databases_,[](const auto& d){return d.expired();});
            bool seen=false;for(const auto& d:databases_)seen|=d.lock()==job.database;if(!seen)databases_.push_back(job.database);}
        if(index==jobs_.size())jobs_.emplace_back();
        else free_job_=jobs_[index].next_free;
        auto& admitted=jobs_[index].entry.emplace(std::move(job));
        ++job_count_;
        if(admitted.close)close_order_[close_jobs_++]=&admitted;
        if(admitted.waiting)link_waiting(admitted);
        if(admitted.writer && admitted.retirement)
            retirements_.push_back({admitted.retirement,admitted.database});
        bytes_+=bytes;
        ++next_;
        if(admitted.close)admitted.database->stop_admission();
        if(admitted.transaction && (admitted.operation==Operation::Commit || admitted.operation==Operation::Rollback))
            admitted.transaction->status=DatabaseTransactionState::Status::Finishing;
        dispatch();close_waiters();return id;
    }
    bool cancel(std::uint64_t id,std::string& error){
        if(!owner(error))return false;auto* job=find_job(id);if(!job){error="native database job is absent";return false;}
        if(job->done)return true;
        job->cancelled=true;job->result.cancelled=true;
        job->cancellation.store(true,std::memory_order_relaxed);
        if(vj::runtime::startup_trace_process_enabled())
            vj::runtime::startup_trace_process_metric("cpp.database.operation.cancelled",id);
        if(job->waiting){fail(*job,9,"native database operation cancelled");job->result.failure=Failure::Cancelled;}
        return drain(error);
    }
    bool drain(std::string& error,Clock::time_point coordinator_drain_started={},
            HostLoop::DrainContext drain_context={}){
        if(!owner(error))return false;Busy guard(busy_);if(!queue_)return true;
        // Observe publications that coalesced into the wake we are draining.
        wake_->signaled.exchange(false,std::memory_order_acq_rel);
        const auto owner_drain_started=vj::runtime::runtime_diagnostic_config().http_profile_set
            ? Clock::now() : Clock::time_point{};
        if(coordinator_drain_started==Clock::time_point{})coordinator_drain_started=owner_drain_started;
        while(auto completion=queue_->take_if_published()){
            const auto id=completion->id;
            try{accept(std::move(*completion),coordinator_drain_started,owner_drain_started,drain_context);}catch(...){
                auto* entry=find_job(id);if(!entry)std::terminate();auto& job=*entry;
                job.result.error.code=7;job.result.error.message.clear();job.result.failure=Failure::Publication;
                if(job.transaction){job.transaction->in_flight=false;retire(*job.transaction);if(auto* entry=transaction_entry(job.transaction))entry->reserved=0;}finish(job);
            }
        }collect_retirements();prune_transactions();close_waiters();collect_retirements();return true;
    }
    // Completion publication and native admission are separate ordinary loop phases.
    bool advance(std::string& error){
        if(!owner(error))return false;Busy guard(busy_);collect_retirements();dispatch();close_waiters();collect_retirements();return true;
    }
    bool poll(std::string& error){return drain(error) && advance(error);}
    std::optional<Outcome> take(std::string& error){
        if(!owner(error))return {};Busy guard(busy_);
        Job* selected = ready_jobs_.empty() ? nullptr : ready_jobs_.front();
        auto deferred = deferred_jobs_.end();
        for (auto it = deferred_jobs_.begin(); it != deferred_jobs_.end(); ++it) {
            if ((!selected || (*it)->result.id < selected->result.id) && ready(**it)) {
                selected = *it;
                deferred = it;
            }
        }
        if (!selected) return {};
        if (deferred == deferred_jobs_.end()) {
            std::pop_heap(ready_jobs_.begin(), ready_jobs_.end(), later_job);
            ready_jobs_.pop_back();
        } else {
            *deferred = deferred_jobs_.back();
            deferred_jobs_.pop_back();
        }
        auto result = std::move(selected->result);
        bytes_ -= selected->bytes;
        if(selected->close){
            const auto end=close_order_.begin()+close_jobs_;
            const auto position=std::find(close_order_.begin(),end,selected);
            if(position==end)std::terminate();
            std::move(position+1,end,position);
            close_order_[--close_jobs_]=nullptr;
        }
        erase_job(result.id);
        return result;
    }
    std::optional<Clock::time_point> deadline() const noexcept{
        if(thread_!=std::this_thread::get_id())std::terminate();
        std::optional<Clock::time_point> next;
        for(auto* waiting=first_waiting_;waiting;waiting=waiting->waiting_next){
            const auto& job=*waiting;
            if (job.parked) {
                const auto time = *job.parked + std::min(job.remaining,
                    std::chrono::nanoseconds(std::chrono::milliseconds(1)));
                if (!next || time < *next) next = time;
            }
            if (job.admission_retry_at && (!next || *job.admission_retry_at < *next))
                next = job.admission_retry_at;
        }
        return next;
    }
    std::size_t transaction_entries() const noexcept{if(thread_!=std::this_thread::get_id())std::terminate();return transactions_.size();}
    bool parked(std::uint64_t id) const noexcept{if(thread_!=std::this_thread::get_id())std::terminate();const auto* job=find_job(id);return job && job->parked.has_value();}
    bool pending() const noexcept{if(thread_!=std::this_thread::get_id())std::terminate();if(job_count_)return true;for(const auto& retirement:retirements_)if(retirement.record->requested)return true;return cleanup_ && cleanup_->pending_work();}
    void shutdown() noexcept{
        if(thread_!=std::this_thread::get_id() || busy_)std::terminate();if(stopped_)return;stopped_=true;
        for(auto& slot:jobs_)if(auto& job=slot.entry){job->cancelled=true;job->cancellation.store(true,std::memory_order_relaxed);clear_waiting(*job);}
        if(queue_){queue_->stop();while(auto completion=queue_->take()){
            auto* job=find_job(completion->id);if(job && job->transaction)job->transaction->in_flight=false;
        }}
        for(auto& entry:transactions_)if(auto state=entry.state.lock())retire(*state);
        ready_jobs_.clear();
        deferred_jobs_.clear();
        for(auto& slot:jobs_)if(auto& job=slot.entry){
            job->result.pool.reset();
            job->cancelled_pool.reset();
        }
        for(auto& weak:databases_)if(auto database=weak.lock())database->begin_close();
        if(cleanup_)cleanup_->stop();
        // Reader receipts belong to their jobs. Writer tickets and transaction
        // retirement can outlive the job that acquired them.
        for(const auto& slot:jobs_)if(const auto& job=slot.entry){
            if(job->reader_receipt)job->reader_receipt->wait();
        }
        jobs_.clear();
        job_count_=0;
        close_jobs_=0;
        for(const auto& retirement:retirements_){const auto& record=retirement.record;if(record->receipt)record->receipt->wait();record->execution_intent.reset();record->writer.reset();}retirements_.clear();
        owner_->loop=nullptr;owner_->context=nullptr;owner_->retire=nullptr;
        std::lock_guard lock(wake_->mutex);wake_->target.reset();
    }
};
}
