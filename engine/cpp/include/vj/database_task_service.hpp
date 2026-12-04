#pragma once
#include "vj/database_resource.hpp"
#include "vj/task_observation.hpp"
#include "vj/native_continuation.hpp"
#include "vj/sql_value_codec.hpp"
#include "vj/sqlite_worker_queue.hpp"
#include "vj/host_loop.hpp"
#include "vj/component_scalar_cfg_abi.h"
#include <array>
#include <algorithm>
#include <bit>
#include <cstdio>
#include <functional>
#include <limits>
#include <map>
#include <type_traits>

namespace vj::engine::cpp {
// One checked binding and admission owner covers statements and pinned leases.
class DatabaseTaskService final {
    using I=VJCompilerHostIdentity;
    using Operation=SqliteWorkerQueue::Operation;
    using Transaction=DatabaseTransactionState;
    using Outcome=DatabaseTaskTimeline::Outcome;
    enum class Kind { Database, Rows, NullableRows, Integer, NullableInteger, Transaction, Unit };
    struct Binding {Kind kind;std::uint32_t identity,layout; bool operator==(const Binding&) const = default;};
    struct Job {
        I operation;VjValue task{};std::size_t bytes=0;
        std::shared_ptr<DatabaseResource> database;
        std::shared_ptr<Transaction> transaction;
        std::shared_ptr<NativeAdmissionTurn> turn, pending_turn;
        std::optional<SqliteWorkerQueue::Request> waiting;
        std::shared_ptr<DatabaseTransactionRetirement> retirement;
        DatabaseTaskTimeline::Row timing{};
        bool writable_query = false;
        std::unique_ptr<CancellationWorkLease> read_work;
        std::optional<SqlitePool::RetirementReceipt> read_receipt;
        bool read_cleanup_pending = false;
        std::optional<std::chrono::steady_clock::time_point> read_parked_at;
        std::chrono::nanoseconds read_wait_remaining{};
        bool read_wait_for_admission = false;
        std::optional<std::chrono::steady_clock::time_point> admission_started;
        std::optional<std::chrono::steady_clock::time_point> admission_retry_at;
    };
    using Jobs=std::map<std::uint64_t,Job>;
    static std::size_t checked_file_connections(std::size_t count) {
        if(count<2 || count>64)throw std::invalid_argument("Database file connection budget must be between two and 64");
        return count;
    }
public:
    DatabaseTaskService(HostLoop& loop,void* scheduler,ValueStore& values,
        std::uint32_t database_identity,std::uint32_t database_layout,
        std::function<void()> pump,std::size_t workers=2,std::size_t capacity=256,
        std::size_t byte_budget=128*1024*1024,SqliteStorageConfig storage={},
        std::size_t file_connections=2)
        :loop_(loop),scheduler_(scheduler),values_(values),pump_(std::move(pump)),
         capacity_(capacity),byte_budget_(byte_budget),pool_connections_(checked_file_connections(file_connections)),storage_(storage),owner_(std::make_shared<DatabaseServiceOwner>(DatabaseServiceOwner{&loop,this,[](void* service,DatabaseTransactionRetirement& record) noexcept {
             static_cast<DatabaseTaskService*>(service)->request_retirement(record);},[](void* loop) noexcept {static_cast<HostLoop*>(loop)->wake();}})),
         cleanup_([](void* loop) noexcept {static_cast<HostLoop*>(loop)->wake();},&loop),
         queue_(workers,capacity,[](void* loop) noexcept {static_cast<HostLoop*>(loop)->wake();},&loop) {
        if(database_identity || database_layout)bind(I::DbOpen,database_identity,database_layout);
        loop_.watch(this,[this]{completion_episode();});
        try {
            cancellation_=subscribe_scheduler_cancellation(scheduler_,[](void* service) noexcept {
                auto& owner=*static_cast<DatabaseTaskService*>(service);
                owner.expire_continuations();
                for(auto& [id,job]:owner.jobs_) { (void)id; revoke_turns(job); }
                try { owner.retire_closing_transactions(); }
                catch (...) { owner.record_failure("Database cancellation notification failed"); }
                owner.loop_.wake();
            },this);
        } catch (...) { loop_.unwatch(this);throw; }
    }
    ~DatabaseTaskService() { shutdown(); }
    void shutdown() noexcept {
        if (stopped_) return;
        stopped_ = true;
        expire_continuations();
        for(auto& [id,job]:jobs_) { (void)id; revoke_turns(job); }
        cancellation_.reset();
        queue_.stop();drain(false);
        for(auto& weak:transactions_)if(auto state=weak.lock())retire(*state);
        for (auto job=jobs_.begin();job!=jobs_.end();) {
            auto current=job++;finish(current,"Database service shutdown",Outcome::Shutdown);
        }
        cleanup_.stop();
        while(!jobs_.empty()) {
            if(jobs_.begin()->second.read_receipt)jobs_.begin()->second.read_receipt->wait();
            finish(jobs_.begin());
        }
        collect_retirements();
        owner_->retire=nullptr;owner_->context=nullptr;
        const auto cleanup = cleanup_.outcome();
        if (cleanup.first_error) {
            char reason[128]{};
            std::snprintf(reason,sizeof(reason),"Unobserved SQLite cleanup failure: %d",cleanup.first_error);
            record_diagnostic(reason); record_failure(reason);
        }
        owner_->loop=nullptr;
        loop_.unwatch(this);
    }
    DatabaseTaskService(const DatabaseTaskService&)=delete;
    DatabaseTaskService& operator=(const DatabaseTaskService&)=delete;
    const char* failure() const noexcept {return failure_;}
    const char* diagnostic() const noexcept {return diagnostic_;}
    std::uint64_t continuation_admissions() const { loop_.check_owner();return continuation_admissions_; }
    std::size_t parked_reads() const {
        loop_.check_owner();std::size_t count=0;
        for(const auto& [id,state]:jobs_) {
            (void)id;if(state.read_parked_at && !state.read_cleanup_pending)++count;
        }
        return count;
    }
    struct CompletionBinding { I operation; std::uint32_t identity, layout = 0; };
    // Serialized owner-thread lease. The service and its loop must outlive it;
    // shutdown retires the service and forbids any later lease publication.
    class PreparedBindings final {
        friend class DatabaseTaskService;
        DatabaseTaskService& owner_;
        std::array<std::optional<Binding>,13> additions_{};
        std::optional<SqlValueCodec> codec_;
        bool committed_ = false;
        explicit PreparedBindings(DatabaseTaskService& owner) : owner_(owner) { owner_.preparing_ = true; }
    public:
        PreparedBindings(const PreparedBindings&) = delete;
        ~PreparedBindings() {
            owner_.loop_.check_owner();
            if (!committed_) owner_.preparing_ = false;
        }
        void commit() noexcept {
            owner_.loop_.check_owner();
            if (committed_) return;
            if (owner_.stopped_ || !owner_.preparing_) std::terminate();
            for (std::size_t index = 0; index < additions_.size(); ++index)
                if (additions_[index]) owner_.bindings_[index] = additions_[index];
            static_assert(std::is_nothrow_move_assignable_v<std::optional<SqlValueCodec>>);
            if (codec_) owner_.codec_ = std::move(codec_);
            owner_.preparing_ = false; committed_ = true;
        }
    };
    [[nodiscard]] std::unique_ptr<PreparedBindings> prepare_bindings(
        std::span<const CompletionBinding> bindings, std::optional<SqlValueCodec> codec, std::string& error) {
        loop_.check_owner(); error.clear();
        if (stopped_ || preparing_ || !jobs_.empty()) {
            error = "database binding preparation requires its idle live service"; return nullptr;
        }
        try {
            auto result = std::unique_ptr<PreparedBindings>(new PreparedBindings(*this));
            for (const auto& entry : bindings) {
                const auto slot = index(entry.operation); const auto kind = kind_for(entry.operation);
                if (!slot || !entry.identity || ((kind == Kind::Database || kind == Kind::Transaction) != bool(entry.layout))) {
                    error = "invalid database completion binding"; return nullptr;
                }
                const Binding candidate{kind,entry.identity,entry.layout};
                if ((bindings_[*slot] && *bindings_[*slot] != candidate) ||
                    (result->additions_[*slot] && *result->additions_[*slot] != candidate)) {
                    error = "database completion identity cannot replace an accepted or candidate binding"; return nullptr;
                }
                if (!bindings_[*slot]) result->additions_[*slot] = candidate;
            }
            if (codec) {
                if (!codec->belongs_to(values_)) { error = "database codec belongs to a different value owner"; return nullptr; }
                result->codec_ = codec_ ? codec_->extend(*codec, error) : codec;
                if (!result->codec_) return nullptr;
            }
            return result;
        } catch (const std::bad_alloc&) { error = "database binding preparation allocation failed"; return nullptr; }
    }
    void bind(I operation,std::uint32_t identity,std::uint32_t layout=0) {
        const CompletionBinding binding{operation,identity,layout}; std::string error;
        auto prepared = prepare_bindings({&binding,1}, std::nullopt, error);
        if (!prepared) throw std::invalid_argument(error);
        prepared->commit();
    }
    void bind_codec(SqlValueCodec codec) {
        std::string error;
        auto prepared = prepare_bindings({}, std::move(codec), error);
        if (!prepared) throw std::invalid_argument(error);
        prepared->commit();
    }
    bool submit(I operation,std::uint32_t result_identity,std::span<const VjValue> arguments,
        VjValue& output,std::string& error) {
        loop_.check_owner();error.clear();
        if (stopped_ || preparing_) {error="Database service is stopped or preparing bindings";return false;}
        if(*failure_) {error=failure_;return false;}
        const auto slot=index(operation);const auto* contract=vj_compiler_host_contract(operation);
        if(!slot || !bindings_[*slot] || !contract || contract->module!=vj_db_host_module ||
            result_identity!=static_cast<std::uint32_t>(contract->result) || arguments.size()!=contract->arity) {
            error="Database checked host signature/binding mismatch";return false;
        }
        std::size_t close_jobs = 0;
        for (const auto& [id,pending] : jobs_) { (void)id; close_jobs += pending.operation==I::DbClose; }
        if ((operation==I::DbClose ? close_jobs>=64 : jobs_.size()-close_jobs>=capacity_) ||
            next_==std::numeric_limits<std::uint64_t>::max()) {
            error="Database Task admission capacity exhausted";return false;
        }
        Job job{};job.operation=operation;
        if(operation==I::DbOpen) {
            auto url=values_.string_view(arguments[0],error);if(!url)return false;
            if(!url->starts_with("sqlite:") || url->size()==7 || url->find('\0')!=std::string_view::npos) {
                error="Database URL must name a nonempty SQLite database without NUL";return false;
            }
            const auto filename=url->substr(7);
            if(filename.size()>byte_budget_-admitted_bytes_) {error="Database Task byte budget exhausted";return false;}
            job.bytes=filename.size();
            job.waiting=SqliteWorkerQueue::Request{next_,Operation::Open,{},{},{},
                SqliteWorkerQueue::OpenOptions{std::string(filename),
                    filename==":memory:" ? 1 : pool_connections_,storage_,&cleanup_}};
        } else {
            const bool transaction=transaction_operation(operation);
            if(transaction) {
                job.transaction=database_transaction(values_,arguments[0],error);if(!job.transaction)return false;
                if(job.transaction->owner!=owner_ || job.transaction->status!=Transaction::Status::Active) {
                    error="Transaction is foreign or no longer admits operations";return false;
                }
                job.database=job.transaction->database;
            } else {
                job.database=database_resource(values_,arguments[0],error);if(!job.database)return false;
            }
            if(job.database->status().closing && operation!=I::DbClose) {error="SQLite pool admission is closed";return false;}
            if(operation!=I::DbClose) {
                Operation native=operation==I::DbBegin?Operation::Begin:
                    operation==I::DbCommit?Operation::Commit:operation==I::DbRollback?Operation::Rollback:
                    query_operation(operation)?Operation::Query:Operation::Execute;
                job.waiting=SqliteWorkerQueue::Request{next_,native,{},{},{},{},transaction};
                if(arguments.size()==3) {
                    if(!codec_) {error="Database statement codec is absent";return false;}
                    auto sql=values_.string_view(arguments[1],error);if(!sql)return false;
                    const auto available=byte_budget_-admitted_bytes_;
                    if(sql->size()>available) {error="Database Task byte budget exhausted";return false;}
                    auto parameters=codec_->detach_parameters(values_,arguments[2],error,available-sql->size());
                    if(!parameters)return false;
                    job.bytes=sql->size()+parameters->size()*sizeof(SqliteValue);
                    for(const auto& parameter:*parameters)if(const auto* text=std::get_if<std::string>(&parameter))job.bytes+=text->size();
                    job.waiting->sql=std::string(*sql);job.waiting->parameters=std::move(*parameters);
                }
            }
        }
        const auto database=job.database;const auto transaction=job.transaction;
        const auto admitted_id = next_;
        if(!admit(std::move(job),output,error))return false;
        if(timeline_.enabled()) {
            const auto accepted=jobs_.find(admitted_id);
            if(accepted!=jobs_.end())observe_admission(accepted->second);
        }
        const auto accepted=jobs_.find(admitted_id);
        if(accepted!=jobs_.end() && operation!=I::DbOpen && operation!=I::DbClose &&
            (accepted->second.transaction || writer_operation(accepted->second))) {
            auto turn=current_native_continuation(scheduler_);
            if(turn && turn->reserve_tracking(owner_,database,admitted_id))accepted->second.pending_turn=std::move(turn);
        }
        if(terminal(operation))transaction->status=Transaction::Status::Finishing;
        if(operation==I::DbClose) {
            database->stop_admission();
            for(auto& [id,accepted]:jobs_) {
                (void)id;if(accepted.database==database)revoke_turns(accepted);
            }
            for(auto& turn:episode_credits_)
                if(turn->belongs_to(owner_,database))turn->expire();
        }
        if(episode_active_) prefer_continuation(admitted_id);
        else dispatch_waiting();
        settle_close_waiters();return true;
    }
private:
    static void revoke_turns(Job& job) noexcept {
        if(job.turn)job.turn->expire();
        if(job.pending_turn)job.pending_turn->expire();
    }
    void observe_admission(Job& job) noexcept {
        if(!timeline_.enabled())return;
        const auto observed=observe_current_native_admission(scheduler_);
        job.timing.admission_episode=episode_active_;
        job.timing.admission_turn=observed.id;
        job.timing.admission_phase=static_cast<unsigned>(observed.phase);
        job.timing.admission_deadline_remaining=observed.deadline_remaining_ns;
        job.timing.admission_occupancy_remaining=observed.occupancy_remaining_ns;
    }
    void expire_continuations() noexcept {
        for(auto& credit:episode_credits_)credit->expire_unclaimed();
        episode_credits_.clear();
    }
    void completion_episode() {
        expire_continuations();episode_active_=true;
        struct Episode {
            DatabaseTaskService& service;
            bool completed=false;
            ~Episode() {
                service.expire_continuations();service.episode_active_=false;
                if(completed && !service.stopped_) {
                    service.dispatch_waiting();service.settle_close_waiters();
                }
            }
        } episode{*this};
        drain(true);pump_();episode.completed=true;
    }
    std::shared_ptr<NativeAdmissionTurn> prepare_completion_turn(Job& job,std::uint64_t id,bool fresh_read) noexcept {
        if(!episode_active_ || !job.database)return {};
        std::shared_ptr<NativeAdmissionTurn> credit;
        try {
            if(timeline_.enabled() && job.turn) {
                const auto observed=job.turn->observe();
                job.timing.completion_turn=observed.id;
                job.timing.completion_phase=static_cast<unsigned>(observed.phase);
                job.timing.completion_deadline_remaining=observed.deadline_remaining_ns;
                job.timing.completion_occupancy_remaining=observed.occupancy_remaining_ns;
            }
            if(job.database->status().closing) { revoke_turns(job);return {}; }
            if(job.turn) {
                credit=job.turn;
                if(!credit->complete(NativeAdmissionTurn::Clock::now(),id))return {};
            } else if(fresh_read && job.read_receipt && job.read_receipt->ready())
                credit=std::make_shared<NativeAdmissionTurn>(owner_,job.database,job.timing.id);
            else return {};
            episode_credits_.push_back(credit);
            return credit;
        } catch(...) {
            if(credit)credit->expire();
            return {}; // Optional continuity never changes the native result.
        }
    }
    void prefer_continuation(std::uint64_t id) noexcept {
        try {
            auto found=jobs_.find(id);
            if(found==jobs_.end())return;
            auto& job=found->second;
            if(!job.database || job.transaction || !query_operation(job.operation) || writer_operation(job) ||
                !job.waiting || job.waiting->lease)return;
            auto credit=current_native_continuation(scheduler_);
            using Decision=DatabaseTaskTimeline::ContinuationDecision;
            if(!credit || !credit->matches(owner_,job.database)) {
                if(timeline_.enabled())job.timing.admission_decision=static_cast<unsigned>(Decision::NoCredit)+1;
                timeline_.observe_continuation(Decision::NoCredit);return;
            }
            struct OptionalGrant {
                std::shared_ptr<NativeAdmissionTurn> turn;
                bool accepted=false;
                ~OptionalGrant() { if(!accepted)turn->expire(); }
            } grant{credit};
            const auto status=job.database->status();
            if(timeline_.enabled()) {
                job.timing.pool_sampled=true;
                job.timing.pool_available=status.available;
                job.timing.pool_leased=status.leased;
                job.timing.pool_cleanup_pending=status.cleanup_pending;
                job.timing.pool_block_mask=(status.closing?1u:0u) | (status.writer_reserved?2u:0u) |
                    (status.read_handoff_pending?4u:0u) | (status.cleanup_pending?8u:0u) | (!status.available?16u:0u);
            }
            if(status.closing || status.writer_reserved || !status.available) {
                if(timeline_.enabled())job.timing.admission_decision=static_cast<unsigned>(Decision::PoolBlocked)+1;
                timeline_.observe_continuation(Decision::PoolBlocked);return;
            }
            std::uint64_t head=0;
            for(const auto& [other_id,other]:jobs_) {
                if(other_id==id || other.database!=job.database || !other.waiting || other.waiting->lease )continue;
                // Preserve even an older writer whose FIFO ticket is not yet published.
                if(other_id<id && (writer_operation(other) || other.transaction)) {
                    if(timeline_.enabled())job.timing.admission_decision=static_cast<unsigned>(Decision::QueueBlocked)+1;
                    timeline_.observe_continuation(Decision::QueueBlocked);return;
                }
                if(!head)head=other_id;
            }
            if(!continuation_fairness_.permits(job.database,head,credit)) {
                if(timeline_.enabled())job.timing.admission_decision=static_cast<unsigned>(Decision::FairnessBlocked)+1;
                timeline_.observe_continuation(Decision::FairnessBlocked);return;
            }
            const auto database=job.database;
            auto reservation=continuation_fairness_.prepare(database,head,credit);
            const auto grant_time=NativeAdmissionTurn::Clock::now();
            if(!credit->available(grant_time)) {
                if(timeline_.enabled())job.timing.admission_decision=static_cast<unsigned>(Decision::NoCredit)+1;
                timeline_.observe_continuation(Decision::NoCredit);return;
            }
            if(timeline_.enabled())job.timing.admission_decision=static_cast<unsigned>(Decision::GrantRejected)+1;
            if(dispatch_waiting(id)) {
                reservation.commit();
                ++continuation_admissions_;
                if(!credit->consume(owner_,database,grant_time,id))std::terminate();
                job.turn=credit;
                grant.accepted=true;
                if(timeline_.enabled())job.timing.admission_decision=static_cast<unsigned>(Decision::Granted)+1;
                timeline_.observe_continuation(Decision::Granted);
            } else timeline_.observe_continuation(Decision::GrantRejected);
        } catch(...) {
            if(timeline_.enabled()) {
                const auto retained=jobs_.find(id);
                if(retained!=jobs_.end())retained->second.timing.admission_decision=
                    static_cast<unsigned>(DatabaseTaskTimeline::ContinuationDecision::Failure)+1;
            }
            timeline_.observe_continuation(DatabaseTaskTimeline::ContinuationDecision::Failure);
            /* Preference is optional; normal episode-end dispatch still runs. */
        }
    }
    static std::optional<std::size_t> index(I operation) noexcept {
        if(operation==I::DbQueryTransactionOrNull)return 12;
        const auto value=static_cast<std::uint32_t>(operation);
        const auto first=static_cast<std::uint32_t>(I::DbOpen),last=static_cast<std::uint32_t>(I::DbRollback);
        if(value<first || value>last)return std::nullopt;
        return value-first;
    }
    static bool query_operation(I op) noexcept {return op==I::DbQuery || op==I::DbQueryOrNull || op==I::DbQueryTransaction || op==I::DbQueryTransactionOrNull;}
    static bool terminal(I op) noexcept {return op==I::DbCommit || op==I::DbRollback;}
    static bool transaction_operation(I op) noexcept {
        return terminal(op) || op==I::DbQueryTransaction || op==I::DbQueryTransactionOrNull || op==I::DbExecuteTransaction || op==I::DbExecuteTransactionOrNull;
    }
    static Kind kind_for(I op) noexcept {
        if(op==I::DbOpen)return Kind::Database;
        if(op==I::DbBegin)return Kind::Transaction;
        if(op==I::DbClose || terminal(op))return Kind::Unit;
        if(op==I::DbQueryOrNull || op==I::DbQueryTransactionOrNull)return Kind::NullableRows;
        if(query_operation(op))return Kind::Rows;
        if(op==I::DbExecuteOrNull || op==I::DbExecuteTransactionOrNull)return Kind::NullableInteger;
        return Kind::Integer;
    }
    static bool writer_operation(const Job& job) noexcept {
        return job.writable_query || job.operation == I::DbBegin ||
            job.operation == I::DbExecute || job.operation == I::DbExecuteOrNull;
    }
    bool admission_wait_expired(Job& job) const noexcept {
        const auto now=std::chrono::steady_clock::now();
        if(!job.admission_started)job.admission_started=now;
        const bool expired=now-*job.admission_started>=std::chrono::milliseconds(storage_.busy_timeout_milliseconds);
        if(!expired)job.admission_retry_at=now+std::chrono::milliseconds(1);
        return expired;
    }
    void retain_retirement(Job& job, std::string& error) {
        if (job.retirement) return;
        auto record = std::make_shared<DatabaseTransactionRetirement>();
        record->work = retain_task_cancellation_work(scheduler_, job.task, error);
        if (!record->work) throw std::runtime_error(error);
        retirements_.push_back(record);
        job.retirement = std::move(record);
        identify_retirement(job);
    }
    void identify_retirement(Job& job) noexcept {
        if (!timeline_.enabled() || !job.retirement || job.retirement->observation.available() || !job.timing.id) return;
        job.retirement->observation = timeline_.accepted_identity(job.timing);
        if (job.database) job.retirement->observed_pool = job.database->observation_identity();
        job.retirement->observed_operation = static_cast<std::uint32_t>(job.operation);
        timeline_.admit_retirement();
    }
    static std::uint32_t scalar(Kind kind) noexcept {
        if(kind==Kind::Unit)return VJ_CPP_SCALAR_VOID;
        if(kind==Kind::Integer)return VJ_CPP_SCALAR_INT;
        if(kind==Kind::NullableInteger || kind==Kind::NullableRows)return VJ_CPP_SCALAR_NULLABLE_HANDLE;
        return VJ_CPP_SCALAR_HANDLE;
    }
    const Binding& binding(I op) const {return *bindings_[*index(op)];}
    bool admit(Job job,VjValue& output,std::string& error) {
        const auto& type=binding(job.operation);
        std::optional<DatabaseStatementRegistry::Reservation> statement;
        if (timeline_.enabled() && job.waiting &&
            (job.waiting->operation == Operation::Query || job.waiting->operation == Operation::Execute)) {
            auto candidate = timeline_.prepare_statement(job.waiting->sql.view());
            if (!candidate) { error="Database SQL observation admission failed"; return false; }
            statement.emplace(std::move(*candidate));
        }
        auto [position,inserted]=jobs_.emplace(next_,std::move(job));
        if(!inserted) {error="Database job identity collision";return false;}
        char message[512]{};
        if(vj_cpp_task_scheduler_create_external_task(scheduler_,scalar(type.kind),type.identity,
            &position->second.task,message,sizeof(message))!=VJ_STATUS_OK) {
            jobs_.erase(position);error=message;return false;
        }
        try {
            if(writer_operation(position->second)) retain_retirement(position->second, error);
            if(query_operation(position->second.operation) && !position->second.transaction) {
                position->second.read_work=retain_task_cancellation_work(scheduler_,position->second.task,error);
                if(!position->second.read_work)throw std::runtime_error("Database read cancellation retention failed");
            }
            loop_.retain_work();
        }
        catch(...) {
            if(position->second.retirement) {
                position->second.retirement->requested=true;
                collect_retirements();
            }
            reject(position->second.task,"Database work retention failed");jobs_.erase(position);throw;
        }
        timeline_.admit(position->second.timing,next_,static_cast<std::uint32_t>(position->second.operation));
        if (statement) {
            position->second.timing.statement_id = statement->commit();
            position->second.timing.parameter_count = position->second.waiting->parameters.size();
        }
        if (timeline_.enabled()) {
            auto& state = position->second;
            state.timing.origin = task_observation_key(scheduler_, state.task);
            if (state.database) state.timing.pool = state.database->observation_identity();
            if (state.transaction) state.timing.transaction = state.transaction->observation;
            identify_retirement(state);
        }
        admitted_bytes_+=position->second.bytes;output=position->second.task;++next_;return true;
    }
    void request_retirement(DatabaseTransactionRetirement& record) noexcept {
        if(!record.work)return;
        if (!record.requested) timeline_.stamp(record.cleanup_requested);
        record.requested=true;
        if(!record.loop_retained) {
            try {loop_.retain_work();record.loop_retained=true;}
            catch (...) {record_failure("Database cleanup work retention failed");}
        }
        loop_.wake();
    }
    void collect_retirements() noexcept {
        for(auto& record:retirements_) {
            if(!record->requested || (record->receipt && !record->receipt->ready()))continue;
            const auto retired = timeline_.enabled() ? DatabaseTaskTimeline::monotonic() : 0;
            record->execution_intent.reset();
            record->writer.reset();
            if (record->observation.available()) timeline_.retire_owner(*record, retired);
            record->work.reset();
            if(record->loop_retained) {record->loop_retained=false;loop_.release_work();}
        }
        std::erase_if(retirements_,[](const auto& record){return !record->work;});
    }
    static void retire(Transaction& state) noexcept {
        state.status=Transaction::Status::Done;
        state.lease.reset();
        if(!state.in_flight && state.retirement && state.owner && state.owner->retire)
            state.owner->retire(state.owner->context,*state.retirement);
        if(state.owner && state.owner->loop){if(!state.owner->wake)std::terminate();state.owner->wake(state.owner->loop);}
    }
    void finish(Jobs::iterator job,const char* reason=nullptr,Outcome outcome=Outcome::ServiceRejected) noexcept {
        if(reason || !job->second.timing.published)revoke_turns(job->second);
        if(reason) {job->second.timing.outcome=outcome;record_diagnostic(reason);job->second.timing.settlement_ok=reject(job->second.task,reason);}
        if (!job->second.timing.settlement_end) timeline_.stamp(job->second.timing.settlement_end);
        job->second.waiting.reset();
        if(job->second.read_parked_at) {
            const auto wait=std::chrono::steady_clock::now()-*job->second.read_parked_at;
            job->second.timing.parked_ns+=static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::nanoseconds>(wait).count());
        }
        job->second.read_parked_at.reset();
        job->second.read_wait_for_admission = false;
        if(job->second.read_receipt && !job->second.read_receipt->ready()) {
            job->second.read_cleanup_pending=true;
            return;
        }
        timeline_.retire(job->second.timing);
        if (job->second.operation==I::DbClose && reason) {
            bool another=false;
            for (const auto& [id,other] : jobs_) {
                if (id!=job->first && other.operation==I::DbClose && other.database==job->second.database) {
                    another=true; break;
                }
            }
            if (!another) job->second.database->abandon_close_observer();
        }
        if(job->second.retirement && job->second.retirement->work)
            request_retirement(*job->second.retirement);
        admitted_bytes_-=job->second.bytes;jobs_.erase(job);loop_.release_work();
    }
    void retire_closing_transactions() {
        for (auto& weak : transactions_) if (auto transaction = weak.lock()) {
            if (transaction->status==Transaction::Status::Done || transaction->in_flight) continue;
            bool pending=false;
            for (const auto& [id,job] : jobs_) {
                (void)id; if (job.transaction==transaction) { pending=true; break; }
            }
            if (!pending && (transaction->database->status().closing ||
                (transaction->retirement && transaction->retirement->work && transaction->retirement->work->cancellation_requested()))) retire(*transaction);
        }
    }
    bool dispatch_waiting(std::optional<std::uint64_t> preferred={}) noexcept {
        bool preferred_accepted=false;
        try { retire_closing_transactions(); }
        catch (...) { record_failure("Database transaction drain inspection failed"); }
        std::erase_if(transactions_,[](const auto& state){return state.expired();});
        bool visited=false;
        for(auto job=preferred?jobs_.find(*preferred):jobs_.begin();job!=jobs_.end();) {
            if(preferred && visited)break;
            visited=true;
            auto current=job++;auto& state=current->second;
            if(state.read_cleanup_pending) {
                if(!state.read_receipt || state.read_receipt->ready())finish(current);
                continue;
            }
            if(!state.waiting)continue;
            try {
                SqliteError error;auto& request=*state.waiting;
                std::uint32_t outcome=VJ_CPP_TASK_PENDING;
                VjValue ignored{};char message[512]{};
                const bool valid=vj_cpp_task_scheduler_observe_task(scheduler_,state.task,
                    &outcome,&ignored,message,sizeof(message))==VJ_STATUS_OK;
                if(!valid || outcome!=VJ_CPP_TASK_PENDING || scheduler_task_cancellation_requested(scheduler_,state.task)) {
                    if(!valid)record_failure(message);
                    if(state.transaction)retire(*state.transaction);
                    finish(current,"Database observer terminal before native admission",Outcome::Shutdown);
                    continue;
                }
                if(state.operation==I::DbBegin && state.database->status().closing) {
                    finish(current,"Database closed before transaction begin",Outcome::CloseRejected);continue;
                }
                if(state.read_parked_at) {
                    const auto elapsed=std::chrono::steady_clock::now()-*state.read_parked_at;
                    if (state.read_wait_for_admission) {
                        if (elapsed < std::chrono::milliseconds(1)) continue;
                        state.read_parked_at.reset();
                        state.read_wait_for_admission = false;
                    } else {
                    const auto wait=std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed);
                    if(wait<std::min(state.read_wait_remaining,std::chrono::nanoseconds(std::chrono::milliseconds(1))))continue;
                    state.timing.parked_ns+=static_cast<std::uint64_t>(wait.count());
                    state.read_wait_remaining-=std::min(state.read_wait_remaining,wait);
                    request.busy_budget_exhausted=state.read_wait_remaining.count()==0;
                    state.read_parked_at.reset();
                    }
                }
                if(state.admission_retry_at) {
                    if(std::chrono::steady_clock::now()<*state.admission_retry_at)continue;
                    state.admission_retry_at.reset();
                }
                if(state.transaction) {
                    auto& transaction=*state.transaction;
                    if(transaction.status==Transaction::Status::Done) {finish(current,"Transaction has ended",Outcome::TransactionRetired);continue;}
                    if(transaction.in_flight)continue;
                    if(!transaction.lease) {retire(transaction);finish(current,"Transaction has no connection lease",Outcome::NoLease);continue;}
                    if (state.operation == I::DbCommit) {
                        auto& retirement = transaction.retirement;
                        if (!retirement || !retirement->writer) throw std::runtime_error("Transaction writer owner missing");
                        if (!retirement->execution_intent)
                            retirement->execution_intent = state.database->request_execution_intent_accepted(*retirement->writer, error);
                        if (!retirement->execution_intent) {
                            if (error.code == 5) {
                                if(admission_wait_expired(state))finish(current,"SQLite writer admission timed out",Outcome::NoLease);
                                continue;
                            }
                            retire(transaction); finish(current,error.message.c_str(),Outcome::NoLease); continue;
                        }
                        const auto intent = retirement->execution_intent->poll();
                        if (intent == SqlitePool::ExecutionIntent::Progress::Draining) continue;
                        if (intent == SqlitePool::ExecutionIntent::Progress::Unusable) {
                            retire(transaction); finish(current,"SQLite pool has no usable connection",Outcome::NoLease); continue;
                        }
                        if (intent == SqlitePool::ExecutionIntent::Progress::Closed) {
                            retire(transaction); finish(current,"Database closed before commit execution",Outcome::CloseRejected); continue;
                        }
                    }
                    request.lease=std::move(transaction.lease);
                } else if(state.database && !request.lease) {
                    if (writer_operation(state)) {
                        if (!state.retirement || !state.retirement->work)
                            throw std::runtime_error("Database writer retirement owner missing");
                        if (!state.retirement->writer) {
                            state.retirement->writer = state.database->request_writer_accepted(error);
                            if (!state.retirement->writer) {
                                finish(current, error.message.c_str(), Outcome::NoLease); continue;
                            }
                            timeline_.stamp(state.retirement->writer_requested);
                        }
                        if (state.operation != I::DbBegin) {
                            if (!state.retirement->execution_intent)
                                state.retirement->execution_intent = state.database->request_execution_intent_accepted(*state.retirement->writer, error);
                            if (!state.retirement->execution_intent) {
                                if (error.code == 5) {
                                    if(admission_wait_expired(state))finish(current,"SQLite writer admission timed out",Outcome::NoLease);
                                    continue;
                                }
                                finish(current,error.message.c_str(),Outcome::NoLease); continue;
                            }
                            const auto intent = state.retirement->execution_intent->poll();
                            if (intent == SqlitePool::ExecutionIntent::Progress::Draining) continue;
                            if (intent == SqlitePool::ExecutionIntent::Progress::Unusable) {
                                finish(current,"SQLite pool has no usable connection",Outcome::NoLease); continue;
                            }
                            if (intent == SqlitePool::ExecutionIntent::Progress::Closed) {
                                finish(current,"Database closed before writer execution",Outcome::CloseRejected); continue;
                            }
                        }
                        request.lease = state.database->acquire_writer_accepted(*state.retirement->writer, error);
                        if (timeline_.enabled() && !state.retirement->writer_granted &&
                            state.retirement->writer->observation_granted())
                            timeline_.stamp(state.retirement->writer_granted);
                    } else request.lease=state.database->acquire_accepted(error,
                        preferred ? SqlitePool::Admission::Continuation : SqlitePool::Admission::Ordinary);
                    if(!request.lease) {
                        // A preference rejection only declines the bypass. Its
                        // blocker may retire before a second status snapshot.
                        if(preferred && error.code==5) {
                            if(admission_wait_expired(state))finish(current,"SQLite pool admission timed out",Outcome::NoLease);
                            continue;
                        }
                        const auto status=state.database->status();
                        if(error.retryable_admission || (error.code==5 && (status.leased!=0 || status.cleanup_pending!=0 ||
                            status.writer_reserved || status.writer_execution_pending || writer_operation(state)))) {
                            if(admission_wait_expired(state))finish(current,"SQLite pool admission timed out",Outcome::NoLease);
                            continue;
                        }
                        finish(current,status.cleanup_error?status.cleanup_error->message.c_str():
                            error.message.empty()?"SQLite pool has no usable connection":error.message.c_str(),Outcome::NoLease);continue;
                    }
                    state.admission_started.reset();
                    state.admission_retry_at.reset();
                }
                request.classify_writes = query_operation(state.operation) && !state.transaction && !writer_operation(state);
                if(state.read_work && request.lease && !state.read_receipt) {
                    state.read_receipt=request.lease->retirement_receipt();
                    state.read_wait_remaining=std::chrono::milliseconds(request.lease->busy_timeout_milliseconds());
                    request.busy_budget_exhausted=state.read_wait_remaining.count()==0;
                }
                if(state.retirement && request.lease)
                    state.retirement->receipt=request.lease->retirement_receipt();
                if (timeline_.enabled() && request.lease) {
                    const auto identity = request.lease->observation_identity();
                    state.timing.lease_slot = identity.slot;
                    state.timing.lease_generation = identity.generation;
                    if (state.retirement && !state.retirement->lease_bound) {
                        timeline_.stamp(state.retirement->lease_bound);
                        state.retirement->lease_slot = identity.slot;
                        state.retirement->lease_generation = identity.generation;
                    }
                }
                if(state.pending_turn && !state.pending_turn->tracking_live(current->first)) {
                    state.pending_turn->expire();state.pending_turn.reset();
                }
                request.observe_timing=timeline_.enabled();
                request.account_turn=preferred.has_value() || static_cast<bool>(state.turn) || static_cast<bool>(state.pending_turn);
                std::uint64_t submitted=0;timeline_.stamp(submitted);
                if(!queue_.submit(request,error)) {
                    if(!state.timing.worker.start)state.timing.submit_attempt=submitted;
                    if(state.transaction) {
                        state.transaction->lease=std::move(request.lease);
                        if(terminal(state.operation))retire(*state.transaction);
                    }
                    finish(current,"Database worker admission rejected",Outcome::QueueRejected);continue;
                }
                if(state.pending_turn) {
                    if(state.pending_turn->accept_tracking(current->first))state.turn=std::move(state.pending_turn);
                    else { state.pending_turn->expire();state.pending_turn.reset(); }
                }
                state.timing.submit_attempt=submitted;
                state.timing.queue_accepted=true;
                if(state.transaction)state.transaction->in_flight=true;
                state.waiting.reset();
                preferred_accepted=preferred.has_value();
            } catch(...) {
                if(state.transaction)retire(*state.transaction);
                finish(current,"Database native dispatch failed",Outcome::DispatchFailed);
            }
        }
        try {
            bool parked=false;
            for(const auto& [id,state]:jobs_) {
                (void)id;if((state.read_parked_at && !state.read_cleanup_pending) || state.admission_retry_at) {parked=true;break;}
            }
            if(parked)loop_.arm_wakeup(this,std::chrono::milliseconds(1));
            else loop_.cancel_wakeup(this);
        } catch(...) {
            record_failure("Database retry wakeup admission failed");
            for(auto job=jobs_.begin();job!=jobs_.end();) {
                auto current=job++;
                if(current->second.read_parked_at || current->second.admission_retry_at)
                    finish(current,"Database retry wakeup admission failed",Outcome::DispatchFailed);
            }
        }
        return preferred_accepted;
    }
    void settle_close_waiters() noexcept {
        for(auto job=jobs_.begin();job!=jobs_.end();) {
            auto current=job++;if(current->second.operation!=I::DbClose)continue;
            bool pending=false;
            for(const auto& [id,other]:jobs_) {
                (void)id;
                if(other.operation!=I::DbClose && other.database==current->second.database) {pending=true;break;}
            }
            if(pending)continue;
            try {
                current->second.database->begin_close();
                const auto state=current->second.database->status();
                if (!state.closed) continue;
                if (state.cleanup_error) {
                    record_diagnostic(state.cleanup_error->message.c_str());
                    current->second.timing.outcome=Outcome::CloseRejected;
                    current->second.timing.settlement_ok=reject(current->second.task,state.cleanup_error->message.c_str());
                    if (current->second.timing.settlement_ok) current->second.database->acknowledge_cleanup_outcome();
                    else current->second.database->abandon_close_observer();
                    finish(current); continue;
                }
                if (state.leased) { finish(current,"SQLite close found an untracked lease",Outcome::CloseRejected);continue; }
                char message[512]{};
                if(vj_cpp_task_scheduler_settle_external_task(scheduler_,current->second.task,
                    {VJ_VALUE_NULL,0,0},message,sizeof(message))!=VJ_STATUS_OK) {
                    record_failure(message);finish(current,"Database close publication failed",Outcome::PublicationFailed);continue;
                }
                current->second.database->acknowledge_cleanup_outcome();
                current->second.timing.published=true;finish(current);
            } catch(...) {finish(current,"Database close status inspection failed",Outcome::CloseRejected);}
        }
    }
    bool reject(VjValue task,const char* reason) noexcept {
        char message[512]{};
        const bool ok=vj_cpp_task_scheduler_reject_external_task(scheduler_,task,reason,message,sizeof(message))==VJ_STATUS_OK;
        if(!ok)record_failure(message);
        return ok;
    }
    void drain(bool publish) noexcept {
        while(auto completion=queue_.take()) {
            auto job=jobs_.find(completion->id);if(job==jobs_.end())std::terminate();
            auto& state=job->second;const auto& type=binding(state.operation);
            if(state.turn)state.turn->charge(completion->turn_occupancy,completion->id);
            if(state.turn && completion->error.code!=0) { state.turn->expire();state.turn.reset(); }
            state.timing.worker=completion->timing;
            if(timeline_.enabled()) {
                ++state.timing.native_attempt_count;
                state.timing.native_active_wall_ns+=completion->timing.end-completion->timing.start;
                state.timing.native_active_cpu_ns+=completion->timing.cpu;
            }
            state.timing.worker_error=completion->error.code;
            state.timing.worker_error_phase=static_cast<unsigned>(completion->error.phase);
            timeline_.stamp(state.timing.taken);
            bool settled=false;std::shared_ptr<Transaction> begun;
            std::uint32_t observer_outcome=VJ_CPP_TASK_PENDING;
            VjValue ignored{};char observer_error[512]{};
            const bool observer_live=vj_cpp_task_scheduler_observe_task(scheduler_,state.task,
                &observer_outcome,&ignored,observer_error,sizeof(observer_error))==VJ_STATUS_OK;
            if(!observer_live)record_failure(observer_error);
            // A cancelled observer cannot receive a newly minted native capability.
            const bool deliver=publish && observer_live && observer_outcome==VJ_CPP_TASK_PENDING;
            if(completion->parked_read) {
                state.read_parked_at=completion->parked_at;
                state.read_wait_for_admission=completion->parked_for_admission;
                if(deliver && !scheduler_task_cancellation_requested(scheduler_,state.task)) {
                    state.waiting=std::move(completion->parked_read);
                } else {
                    completion->parked_read.reset();
                    finish(job,"Database observer terminal during read wait",Outcome::Shutdown);
                }
                continue;
            }
            if (completion->deferred_write) {
                state.timing.classification_lease_slot = state.timing.lease_slot;
                state.timing.classification_lease_generation = state.timing.lease_generation;
                state.timing.classification = completion->timing;
                state.timing.classification_submit = state.timing.submit_attempt;
                if (deliver && !scheduler_task_cancellation_requested(scheduler_,state.task)) {
                    try {
                        std::string error;
                        retain_retirement(state, error);
                        state.writable_query = true;
                        state.read_work.reset();state.read_receipt.reset();
                        state.waiting = std::move(completion->deferred_write);
                    } catch (...) {
                        finish(job,"Database classified-write retention failed",Outcome::PublicationFailed);
                    }
                } else finish(job,"Database observer terminal after statement classification",Outcome::Shutdown);
                continue;
            }
            const bool fresh_read=completion->error.code==0 && query_operation(state.operation) &&
                !state.transaction && !writer_operation(state) && completion->rows;
            if(deliver && fresh_read)completion->lease.reset();
            const bool nullable=type.kind==Kind::NullableRows || type.kind==Kind::NullableInteger;
            bool closing_begin=false,inspection_failed=false;
            try {if(deliver && type.kind==Kind::Transaction && state.database)closing_begin=state.database->status().closing;}
            catch(...) {inspection_failed=true;record_failure("Database completion status inspection failed");}
            if(deliver && !closing_begin && !inspection_failed && (completion->error.code==0 || nullable)) {
                try {
                    std::string error;std::optional<VjValue> carrier;
                    if(completion->error.code!=0)carrier=VjValue{VJ_VALUE_NULL,0,0};
                    else if(type.kind==Kind::Database && completion->pool) {
                        for (const auto& storage : completion->pool->effective_storage()) {
                            std::fprintf(stderr,
                                "SQLite storage: profile=%s journal=%s synchronous=%d autocheckpoint=%d ephemeral=%d\n",
                                sqlite_storage_policy(storage.profile)->name.data(),
                                storage.journal_mode.c_str(), storage.synchronous,
                                storage.autocheckpoint_pages, int(storage.ephemeral));
                        }
                        auto resource=std::make_shared<DatabaseResource>(std::move(completion->pool),
                            timeline_.accepted_identity(state.timing));
                        carrier=values_.make_native_record(type.layout,std::array{VjValue{VJ_VALUE_INT,0,0}},std::move(resource),error);
                    } else if(type.kind==Kind::Transaction && completion->transaction_active && state.database) {
                        if(!state.retirement)throw std::runtime_error("Transaction retirement owner missing");
                        begun=std::make_shared<Transaction>(state.retirement->observation);begun->database=state.database;begun->owner=owner_;
                        begun->retirement=state.retirement;
                        begun->lease=std::move(completion->lease);transactions_.push_back(begun);
                        auto resource=std::make_shared<DatabaseTransactionResource>(begun);
                        carrier=values_.make_native_record(type.layout,std::array{VjValue{VJ_VALUE_INT,0,0}},std::move(resource),error);
                    } else if((type.kind==Kind::Rows || type.kind==Kind::NullableRows) && completion->rows && codec_)
                        carrier=codec_->publish_rows(values_,*completion->rows,error);
                    else if((type.kind==Kind::Integer || type.kind==Kind::NullableInteger) && completion->affected) {
                        const VjValue integer{VJ_VALUE_INT,0,std::bit_cast<std::uint64_t>(*completion->affected)};
                        carrier=type.kind==Kind::Integer?std::optional<VjValue>(integer):values_.make_optional_scalar(ValueKind::Int,integer,error);
                    } else if(type.kind==Kind::Unit && completion->affected)carrier=VjValue{VJ_VALUE_NULL,0,0};
                    else error="Database worker result contract mismatch";
                    if(carrier) {
                        char message[512]{};
                        const auto turn=completion->error.code==0 ?
                            prepare_completion_turn(state,completion->id,fresh_read) : std::shared_ptr<NativeAdmissionTurn>{};
                        bool offered=false;
                        settled=settle_native_task_with_turn(scheduler_,state.task,*carrier,turn,&offered,message,sizeof(message))==VJ_STATUS_OK;
                        if(turn) {
                            if(offered) {
                                if(timeline_.enabled())state.timing.offered_turn=turn->observe().id;
                                timeline_.observe_continuation(DatabaseTaskTimeline::ContinuationDecision::Offered);
                            } else {
                                turn->expire();
                                timeline_.observe_continuation(DatabaseTaskTimeline::ContinuationDecision::NoWaiter);
                            }
                        }
                        if (settled && type.kind == Kind::Database)
                            state.timing.pool = timeline_.accepted_identity(state.timing);
                        if (settled && begun) state.timing.transaction = begun->observation;
                        if(!settled)record_failure(message);
                    } else record_failure(error.c_str());
                } catch(...) {record_failure("Database result publication failed");}
            }
            if(begun && !settled)retire(*begun);
            if(state.transaction) {
                state.transaction->in_flight=false;
                if(publish && settled && !terminal(state.operation) && completion->transaction_active &&
                    state.transaction->status!=Transaction::Status::Done &&
                    (!state.transaction->retirement || !state.transaction->retirement->work ||
                     !state.transaction->retirement->work->cancellation_requested()))
                    state.transaction->lease=std::move(completion->lease);
                else {completion->lease.reset();retire(*state.transaction);}
            }
            if(!settled) {
                const char* reason=!publish?"Database service shutdown":!deliver?"Database observer already terminal":closing_begin?"Database closed during transaction begin":completion->error.code?
                    (completion->error.message.empty()?"SQLite operation failed":completion->error.message.c_str()):"Database result publication failed";
                state.timing.outcome=!publish?Outcome::Shutdown:!deliver?Outcome::Shutdown:closing_begin?Outcome::CloseRejected:
                    completion->error.code?Outcome::WorkerRejected:Outcome::PublicationFailed;
                if(deliver)record_diagnostic(reason);state.timing.settlement_ok=reject(state.task,reason);
            }
            state.timing.published=settled;
            timeline_.stamp(state.timing.settlement_end);
            completion->lease.reset();
            if(begun && settled)state.retirement.reset();
            finish(job);
        }
        collect_retirements();
        if(publish && !episode_active_) {dispatch_waiting();settle_close_waiters();}
    }
    void record_diagnostic(const char* message) noexcept {
        if(!diagnostic_[0])std::snprintf(diagnostic_,sizeof(diagnostic_),"%s",message&&*message?message:"Database Task failed");
    }
    void record_failure(const char* message) noexcept {
        if(!failure_[0])std::snprintf(failure_,sizeof(failure_),"%s",message&&*message?message:"Database Task settlement failed");
    }
    std::uint64_t continuation_admissions_=0;
    bool episode_active_=false;
    std::vector<std::shared_ptr<NativeAdmissionTurn>> episode_credits_;
    NativeAdmissionFairness continuation_fairness_;
    HostLoop& loop_;void* scheduler_;ValueStore& values_;std::function<void()> pump_;
    std::size_t capacity_,byte_budget_,admitted_bytes_=0;std::uint64_t next_=1;
    const std::size_t pool_connections_;
    const SqliteStorageConfig storage_;
    std::shared_ptr<DatabaseServiceOwner> owner_;
    Jobs jobs_;std::optional<SqlValueCodec> codec_;
    std::array<std::optional<Binding>,13> bindings_{};
    std::vector<std::weak_ptr<Transaction>> transactions_;
    std::vector<std::shared_ptr<DatabaseTransactionRetirement>> retirements_;
    std::unique_ptr<CancellationSubscription> cancellation_;
    bool stopped_ = false, preparing_ = false;
    char failure_[512]{},diagnostic_[512]{};
    DatabaseTaskTimeline timeline_;
    SqliteCleanupQueue cleanup_;
    SqliteWorkerQueue queue_;
};
}
