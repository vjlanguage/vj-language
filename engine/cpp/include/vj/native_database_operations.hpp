#pragma once
#include "vj/database_resource.hpp"
#include "vj/sqlite_worker_queue.hpp"
#include "vj/runtime/startup_trace_impl.hpp"
#include "vj/runtime/diagnostic_config.hpp"
#include <map>

namespace vj::engine::cpp {
// Native scheduling and physical ownership, independent of managed Task/value storage.
class NativeDatabaseOperations final {
public:
    using Operation=SqliteWorkerQueue::Operation;
    using Clock=std::chrono::steady_clock;
    struct Input{
        Operation operation=Operation::Query;
        bool close=false;
        std::string filename,sql;
        std::vector<SqliteValue> parameters;
        std::shared_ptr<DatabaseResource> database;
        std::shared_ptr<DatabaseTransactionState> transaction;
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
        Clock::time_point profile_submitted{}, profile_acquired{}, profile_worker_started{}, profile_worker_finished{};
    };
private:
    struct Wake{
        std::mutex mutex;
        std::shared_ptr<NativeCompletionWake> target;
        static void notify(void* opaque) noexcept{
            auto& self=*static_cast<Wake*>(opaque);std::lock_guard lock(self.mutex);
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
        std::optional<SqliteWorkerQueue::Request> waiting;
        std::optional<Clock::time_point> parked;
        std::chrono::nanoseconds remaining{};
        Outcome result;
        std::shared_ptr<std::atomic<bool>> cancellation;
        std::unique_ptr<SqlitePool> cancelled_pool;
    };
    std::shared_ptr<Wake> wake_=std::make_shared<Wake>();
    std::shared_ptr<DatabaseServiceOwner> owner_;
    std::unique_ptr<SqliteCleanupQueue> cleanup_;
    std::unique_ptr<SqliteWorkerQueue> queue_;
    std::map<std::uint64_t,Job> jobs_;
    std::vector<std::weak_ptr<DatabaseResource>> databases_;
    struct TransactionEntry{std::weak_ptr<DatabaseTransactionState> state;std::uint64_t reserved=0;};
    std::vector<TransactionEntry> transactions_;
    TransactionEntry* transaction_entry(const std::shared_ptr<DatabaseTransactionState>& state){
        for(auto& entry:transactions_)if(entry.state.lock()==state)return &entry;
        return nullptr;
    }
    void prune_transactions(){std::erase_if(transactions_,[](const auto& entry){return entry.state.expired();});}
    std::vector<std::shared_ptr<DatabaseTransactionRetirement>> retirements_;
    std::uint64_t next_=1;
    std::size_t workers_,capacity_,budget_,bytes_=0,connections_;
    std::uint32_t http_profile_samples_=0;
    SqliteStorageConfig storage_;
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
        auto queue=std::make_unique<SqliteWorkerQueue>(workers_,capacity_,Wake::notify,wake_.get());
        cleanup_=std::move(cleanup);queue_=std::move(queue);
    }
    void retire(DatabaseTransactionState& state) noexcept{
        state.status=DatabaseTransactionState::Status::Done;state.lease.reset();
        if(state.retirement)state.retirement->requested=true;
    }
    void finish(Job& job) noexcept{
        if(job.retirement && !job.transaction)job.retirement->requested=true;
        job.done=true;
    }
    void fail(Job& job,int code,std::string_view message){
        job.result.error={code,std::string(message)};job.result.failure=Failure::Admission;
        if(job.waiting)job.waiting.reset();
        if(job.transaction){retire(*job.transaction);if(auto* entry=transaction_entry(job.transaction))entry->reserved=0;}
        finish(job);
    }
    void collect_retirements(){
        std::erase_if(retirements_,[](const auto& record){
            if(!record->requested || (record->receipt && !record->receipt->ready()))return false;
            record->execution_intent.reset();record->writer.reset();return true;
        });
    }
    bool ready(const Job& job) const{
        return job.done && (!job.cancelled_pool || job.cancelled_pool->status().closed) && (!job.retirement || !job.retirement->requested || !job.retirement->receipt || job.retirement->receipt->ready());
    }
    bool execution_intent(Job& job,SqliteError& error){
        auto& record=*job.retirement;
        if(!record.execution_intent)record.execution_intent=job.database->request_execution_intent_accepted(*record.writer,error);
        if(!record.execution_intent)return false;
        switch(record.execution_intent->poll()){
        case SqlitePool::ExecutionIntent::Progress::Ready:return true;
        case SqlitePool::ExecutionIntent::Progress::Draining:error={5,"writer execution is draining reads"};return false;
        case SqlitePool::ExecutionIntent::Progress::Closed:error={21,"database closed before writer execution"};return false;
        case SqlitePool::ExecutionIntent::Progress::Unusable:error={21,"database has no usable connection"};return false;
        }
        std::terminate();
    }
    void dispatch(){
        for(auto& [id,job]:jobs_){
            (void)id;if(job.done || job.close || !job.waiting)continue;
            if(job.cancelled){fail(job,9,"native database operation cancelled");job.result.failure=Failure::Cancelled;continue;}
            try{
            auto& request=*job.waiting;SqliteError error;
            if(job.operation==Operation::Begin && job.database->status().closing){fail(job,21,"database closed before begin");continue;}
            if(job.parked){
                const auto elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-*job.parked);
                if(elapsed<std::min(job.remaining,std::chrono::nanoseconds(std::chrono::milliseconds(1))))continue;
                job.remaining-=std::min(job.remaining,elapsed);request.busy_budget_exhausted=job.remaining.count()==0;job.parked.reset();
            }
            if(job.transaction){
                auto& state=*job.transaction;auto* serial=transaction_entry(job.transaction);
                if(!serial)std::terminate();if(serial->reserved && serial->reserved!=id)continue;
                if(state.status==DatabaseTransactionState::Status::Done){fail(job,21,"transaction has ended");continue;}
                if(!request.lease){
                    if(state.in_flight)continue;
                    if(!state.lease){retire(state);fail(job,21,"transaction has no lease");continue;}
                    if(job.operation==Operation::Commit && !execution_intent(job,error)){
                        if(error.code==5)continue;fail(job,error.code,error.message);continue;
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
                        if(error.code==5)continue;fail(job,error.code,error.message);continue;
                    }
                    request.lease=job.database->acquire_writer_accepted(*job.retirement->writer,error);
                }else request.lease=job.database->acquire_accepted(error);
                if(!request.lease){
                    const auto status=job.database->status();
                    if(error.code==5 && (status.leased || status.cleanup_pending || status.writer_reserved || status.writer_execution_pending || job.writer))continue;
                    fail(job,error.code,error.message);continue;
                }
            }
            request.classify_writes=job.operation==Operation::Query && !job.transaction && !job.writer;
            if(request.lease){
                if(!job.retirement->receipt)job.retirement->receipt=request.lease->retirement_receipt();
                if(!job.budget_initialized){job.remaining=std::chrono::milliseconds(request.lease->busy_timeout_milliseconds());job.budget_initialized=true;}
                request.busy_budget_exhausted=job.remaining.count()==0;
            }
            if (vj::runtime::runtime_diagnostic_config().http_profile_set) {
                request.profile = true;
                request.profile_acquired = Clock::now();
            }
            if(!queue_->submit(request,error)){
                if(job.transaction && request.lease){job.transaction->lease=std::move(request.lease);job.transaction->in_flight=false;}
                if(error.code==5)continue;fail(job,error.code,error.message);continue;
            }
            if(job.transaction)job.transaction->in_flight=true;
            job.waiting.reset();
            }catch(...){
                job.result.error.code=7;job.result.error.message.clear();job.result.failure=Failure::Publication;job.waiting.reset();
                if(job.transaction){retire(*job.transaction);if(auto* entry=transaction_entry(job.transaction))entry->reserved=0;}finish(job);
            }
        }
    }
    void accept(SqliteWorkerQueue::Completion completion){
        auto found=jobs_.find(completion.id);if(found==jobs_.end())std::terminate();auto& job=found->second;
        if(completion.parked_read && !job.cancelled){
            // Observe owner-accepted waiting, never the worker's borrowed lease.
            // One record per job bounds diagnostics across repeated busy retries.
            if(!job.park_observed && vj::runtime::startup_trace_process_enabled()){
                vj::runtime::startup_trace_process_metric("cpp.database.operation.parked",completion.id);
                job.park_observed=true;
            }
            if(job.transaction)job.transaction->in_flight=false;
            job.parked=completion.parked_at;job.waiting=std::move(completion.parked_read);return;
        }
        if(completion.deferred_write && !job.cancelled){
            job.writer=true;job.retirement->receipt.reset();job.waiting=std::move(completion.deferred_write);return;
        }
        completion.parked_read.reset();completion.deferred_write.reset();
        job.result.cancelled=job.cancelled;
        job.result.profile_submitted=completion.profile_submitted;
        job.result.profile_acquired=completion.profile_acquired;
        job.result.profile_worker_started=completion.profile_worker_started;
        job.result.profile_worker_finished=completion.profile_worker_finished;
        // Keep per-operation diagnostics bounded. Aggregate phase data is
        // written by the component cost profile; an unbounded stderr stream
        // can backpressure the host loop and perturb HTTP lifecycle behavior.
        if (job.operation == Operation::Query &&
            completion.profile_worker_finished != Clock::time_point{} &&
            vj::runtime::runtime_diagnostic_config().http_profile_set &&
            http_profile_samples_ < 128) {
            ++http_profile_samples_;
            const auto ms = [](Clock::time_point start, Clock::time_point end) {
                return start != Clock::time_point{} && end != Clock::time_point{}
                    ? std::chrono::duration<double, std::milli>(end - start).count() : 0.0;
            };
            std::fprintf(stderr, "[VJ_HTTP_PROFILE] component_db_async owner=query queue_ms=%.3f acquire_ms=%.3f worker_ms=%.3f owner_after_ms=%.3f\n",
                ms(completion.profile_submitted, completion.profile_worker_started),
                ms(completion.profile_acquired, completion.profile_worker_started),
                ms(completion.profile_worker_started, completion.profile_worker_finished),
                ms(completion.profile_worker_finished, Clock::now()));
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
        if(job.transaction){
            auto& state=*job.transaction;state.in_flight=false;
            if(auto* entry=transaction_entry(job.transaction))entry->reserved=0;
            if(!job.cancelled && (job.result.failure==Failure::None || job.result.failure==Failure::Worker) && completion.transaction_active &&
                job.operation!=Operation::Commit && job.operation!=Operation::Rollback && state.status!=DatabaseTransactionState::Status::Done)
                state.lease=std::move(completion.lease);
            else{completion.lease.reset();retire(state);}
        }
        completion.lease.reset();
        if(job.result.transaction)job.retirement.reset();
        finish(job);
    }
    void close_waiters(){
        for(auto& [id,job]:jobs_){
            (void)id;if(!job.close || job.done)continue;
            try{
            bool active=false;
            for(const auto& [other,pending]:jobs_){(void)other;if(!pending.close && !pending.done && pending.database==job.database){active=true;break;}}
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
        SqliteStorageConfig storage={},std::size_t connections=2)
        :workers_(workers),capacity_(capacity),budget_(bytes),connections_(connections),storage_(storage){
        if(!workers || !capacity || !bytes || connections<2 || connections>64)throw std::invalid_argument("invalid native database owner budgets");
        owner_=std::make_shared<DatabaseServiceOwner>(DatabaseServiceOwner{wake_.get(),this,retirement_requested,Wake::notify});
    }
    NativeDatabaseOperations(const NativeDatabaseOperations&)=delete;
    ~NativeDatabaseOperations(){shutdown();}
    bool started() const noexcept{if(thread_!=std::this_thread::get_id())std::terminate();return bool(queue_);}
    bool set_wakeup(std::shared_ptr<NativeCompletionWake> wake,std::string& error){
        if(!owner(error))return false;std::lock_guard lock(wake_->mutex);wake_->target=std::move(wake);return true;
    }
    std::optional<std::uint64_t> submit(Input input,std::string& error){
        if(!owner(error))return {};Busy guard(busy_);
        std::size_t closes=0;for(const auto& [id,job]:jobs_){(void)id;closes+=job.close;}
        if((input.close?closes>=64:jobs_.size()-closes>=capacity_) || next_==UINT64_MAX){error="native database job capacity exhausted";return {};}
        std::size_t bytes=input.filename.size();
        if(input.sql.size()>budget_-bytes_ || bytes>budget_-bytes_-input.sql.size()){error="native database input byte budget exhausted";return {};}
        bytes+=input.sql.size();const auto available=budget_-bytes_-bytes;
        if(input.parameters.size()>available/sizeof(SqliteValue)){error="native database input byte budget exhausted";return {};}
        bytes+=input.parameters.size()*sizeof(SqliteValue);
        for(const auto& value:input.parameters)if(const auto* text=std::get_if<std::string>(&value)){
            if(text->size()>budget_-bytes_-bytes){error="native database input byte budget exhausted";return {};}bytes+=text->size();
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
        start();Job job{};job.operation=input.operation;job.close=input.close;job.bytes=bytes;job.result.id=next_;
        job.database=std::move(input.database);job.transaction=std::move(input.transaction);
        job.writer=!job.transaction && (job.operation==Operation::Execute || job.operation==Operation::Begin);
        if(!job.close){
            job.cancellation=std::make_shared<std::atomic<bool>>(false);
            if(job.transaction)job.retirement=job.transaction->retirement;
            else if(job.database){job.retirement=std::make_shared<DatabaseTransactionRetirement>();retirements_.reserve(retirements_.size()+1);}
            job.waiting=SqliteWorkerQueue::Request{next_,job.operation,{},std::move(input.sql),std::move(input.parameters),{},bool(job.transaction),false,false,false,false,job.cancellation};
            if (vj::runtime::runtime_diagnostic_config().http_profile_set) {
                job.waiting->profile = true;
                job.waiting->profile_submitted = Clock::now();
            }
            if(job.operation==Operation::Open){const auto count=input.filename==":memory:"?1:connections_;job.waiting->open=SqliteWorkerQueue::OpenOptions{std::move(input.filename),count,storage_,cleanup_.get()};}
        }
        if(job.database){std::erase_if(databases_,[](const auto& d){return d.expired();});
            bool seen=false;for(const auto& d:databases_)seen|=d.lock()==job.database;if(!seen)databases_.push_back(job.database);}
        auto [position,inserted]=jobs_.emplace(next_,std::move(job));if(!inserted)std::terminate();
        if(position->second.retirement && !position->second.transaction)retirements_.push_back(position->second.retirement);bytes_+=bytes;
        const auto id=next_++;
        if(position->second.close)position->second.database->stop_admission();
        if(position->second.transaction && (position->second.operation==Operation::Commit || position->second.operation==Operation::Rollback))
            position->second.transaction->status=DatabaseTransactionState::Status::Finishing;
        dispatch();close_waiters();return id;
    }
    bool cancel(std::uint64_t id,std::string& error){
        if(!owner(error))return false;auto it=jobs_.find(id);if(it==jobs_.end()){error="native database job is absent";return false;}
        if(it->second.done)return true;
        it->second.cancelled=true;it->second.result.cancelled=true;
        if(it->second.cancellation)it->second.cancellation->store(true,std::memory_order_relaxed);
        if(vj::runtime::startup_trace_process_enabled())
            vj::runtime::startup_trace_process_metric("cpp.database.operation.cancelled",id);
        if(it->second.waiting){fail(it->second,9,"native database operation cancelled");it->second.result.failure=Failure::Cancelled;}
        return drain(error);
    }
    bool drain(std::string& error){
        if(!owner(error))return false;Busy guard(busy_);if(!queue_)return true;
        while(auto completion=queue_->take()){
            const auto id=completion->id;
            try{accept(std::move(*completion));}catch(...){
                auto& job=jobs_.at(id);job.result.error.code=7;job.result.error.message.clear();job.result.failure=Failure::Publication;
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
        for(auto it=jobs_.begin();it!=jobs_.end();++it)if(ready(it->second)){
            auto result=std::move(it->second.result);bytes_-=it->second.bytes;jobs_.erase(it);return result;
        }
        return {};
    }
    std::optional<Clock::time_point> deadline() const noexcept{
        if(thread_!=std::this_thread::get_id())std::terminate();std::optional<Clock::time_point> next;
        for(const auto& [id,job]:jobs_){(void)id;if(job.parked){auto time=*job.parked+std::min(job.remaining,std::chrono::nanoseconds(std::chrono::milliseconds(1)));if(!next || time<*next)next=time;}}
        return next;
    }
    std::size_t transaction_entries() const noexcept{if(thread_!=std::this_thread::get_id())std::terminate();return transactions_.size();}
    bool parked(std::uint64_t id) const noexcept{if(thread_!=std::this_thread::get_id())std::terminate();auto it=jobs_.find(id);return it!=jobs_.end() && it->second.parked.has_value();}
    bool pending() const noexcept{if(thread_!=std::this_thread::get_id())std::terminate();if(!jobs_.empty())return true;for(const auto& record:retirements_)if(record->requested)return true;return cleanup_ && cleanup_->pending_work();}
    void shutdown() noexcept{
        if(thread_!=std::this_thread::get_id() || busy_)std::terminate();if(stopped_)return;stopped_=true;
        for(auto& [id,job]:jobs_){(void)id;job.cancelled=true;if(job.cancellation)job.cancellation->store(true,std::memory_order_relaxed);job.waiting.reset();}
        if(queue_){queue_->stop();while(auto completion=queue_->take()){
            auto it=jobs_.find(completion->id);if(it!=jobs_.end() && it->second.transaction)it->second.transaction->in_flight=false;
        }}
        for(auto& entry:transactions_)if(auto state=entry.state.lock())retire(*state);
        jobs_.clear();
        for(auto& weak:databases_)if(auto database=weak.lock())database->begin_close();
        if(cleanup_)cleanup_->stop();for(const auto& record:retirements_){if(record->receipt)record->receipt->wait();record->execution_intent.reset();record->writer.reset();}retirements_.clear();
        owner_->loop=nullptr;owner_->context=nullptr;owner_->retire=nullptr;
        std::lock_guard lock(wake_->mutex);wake_->target.reset();
    }
};
}
