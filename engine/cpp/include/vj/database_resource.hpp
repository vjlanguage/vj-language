#ifndef VJ_CPP_DATABASE_RESOURCE_HPP
#define VJ_CPP_DATABASE_RESOURCE_HPP

#include "vj/sqlite_pool.hpp"
#include "vj/cancellation_work.hpp"
#include "vj/native_completion_inbox.hpp"
#include "vj/value_store.hpp"
#include "vj/compiler_host_contract.hpp"
#include "vj/database_observation_key.hpp"
#include <stdexcept>

namespace vj::engine::cpp {
// Source copies share one pool owner. Leases keep the pool's connection state
// alive independently; closing admission never destroys a leased connection.
class DatabaseResource final : public NativeResource {
public:
    explicit DatabaseResource(std::unique_ptr<SqlitePool> pool, DatabaseObservationKey observation = {})
        : pool_(std::move(pool)), observation_(observation) {
        if (!pool_) throw std::invalid_argument("Database resource requires an open pool");
    }
    DatabaseObservationKey observation_identity() const noexcept { return observation_; }
    std::uint32_t kind() const noexcept override {
        return static_cast<std::uint32_t>(VJCompilerHostType::DbDatabase);
    }
    std::unique_ptr<SqlitePool::Lease> acquire(SqliteError& error) {
        if (closing_) { error = {21,"SQLite database admission is closed"}; return {}; }
        return pool_->try_acquire(error);
    }
    std::unique_ptr<SqlitePool::Lease> acquire_accepted(SqliteError& error,
        SqlitePool::Admission admission = SqlitePool::Admission::Ordinary) {
        return pool_->try_acquire(error, admission);
    }
    std::unique_ptr<SqlitePool::WriterTicket> request_writer_accepted(SqliteError& error) {
        return pool_->request_writer(error);
    }
    std::unique_ptr<SqlitePool::ExecutionIntent> request_execution_intent_accepted(SqlitePool::WriterTicket& ticket, SqliteError& error) {
        return pool_->request_execution_intent(ticket, error);
    }
    std::unique_ptr<SqlitePool::Lease> acquire_writer_accepted(SqlitePool::WriterTicket& ticket, SqliteError& error) {
        return pool_->try_acquire_writer(ticket, error);
    }
    bool owns_lease(const SqlitePool::Lease& lease) const noexcept { return pool_->owns_lease(lease); }
    std::optional<std::int64_t> observe_revision() noexcept {
        return closing_ ? std::nullopt : pool_->observe_revision();
    }
    void stop_admission() noexcept { closing_ = true; }
    void begin_close() noexcept { closing_ = true; pool_->begin_close(SqlitePool::OutcomeOwner::CloseTask); }
    void acknowledge_cleanup_outcome() noexcept { pool_->acknowledge_cleanup_outcome(); }
    void abandon_close_observer() noexcept { pool_->abandon_close_observer(); }
    std::vector<SqliteCleanupResult> cleanup_results() const { return pool_->cleanup_results(); }
    SqlitePool::Status status() const {
        auto result = pool_->status(); result.closing |= closing_; return result;
    }
private:
    std::unique_ptr<SqlitePool> pool_;
    const DatabaseObservationKey observation_;
    bool closing_ = false;
};

// Native capabilities may outlive their service; the owner clears this borrowed
// loop pointer before unregistering. State lifetime is execution-thread owned.
struct DatabaseTransactionRetirement;
struct DatabaseServiceOwner final {
    void* loop=nullptr;
    void* context=nullptr;
    void (*retire)(void*, DatabaseTransactionRetirement&) noexcept=nullptr;
    void (*wake)(void*) noexcept=nullptr;
};
// Service ownership survives capability collection until the cleanup receipt is
// ready. Only the execution owner consumes the receipt and releases work.
struct DatabaseTransactionRetirement final {
    std::unique_ptr<CancellationWorkLease> work;
    std::optional<SqlitePool::RetirementReceipt> receipt;
    std::unique_ptr<SqlitePool::WriterTicket> writer;
    std::unique_ptr<SqlitePool::ExecutionIntent> execution_intent;
    bool requested=false, loop_retained=false;
    DatabaseObservationKey observation{};
    DatabaseObservationKey observed_pool{};
    std::uint32_t observed_operation = 0;
    std::uint64_t writer_requested = 0, writer_granted = 0, lease_bound = 0;
    std::uint64_t lease_slot = 0, lease_generation = 0, cleanup_requested = 0;
};
// One execution-owner state moves its exclusive lease to one worker at a time.
struct DatabaseTransactionState final {
    explicit DatabaseTransactionState(DatabaseObservationKey identity = {}) : observation(identity) {}
    const DatabaseObservationKey observation;
    enum class Status { Active, Finishing, Done };
    std::shared_ptr<DatabaseResource> database;
    std::shared_ptr<DatabaseServiceOwner> owner;
    std::unique_ptr<SqlitePool::Lease> lease;
    Status status=Status::Active;
    bool in_flight=false;
    std::shared_ptr<DatabaseTransactionRetirement> retirement;
    ~DatabaseTransactionState() {
        lease.reset();
        if(retirement && owner && owner->retire)
            owner->retire(owner->context,*retirement);
        if(owner && owner->loop){if(!owner->wake)std::terminate();owner->wake(owner->loop);}
    }
};
class DatabaseTransactionResource final : public NativeResource {
public:
    explicit DatabaseTransactionResource(std::shared_ptr<DatabaseTransactionState> state):state_(std::move(state)) {
        if(!state_)throw std::invalid_argument("Transaction resource requires state");
    }
    std::uint32_t kind() const noexcept override {return static_cast<std::uint32_t>(VJCompilerHostType::DbTransaction);}
    const auto& state() const noexcept {return state_;}
private:
    std::shared_ptr<DatabaseTransactionState> state_;
};
inline std::shared_ptr<DatabaseTransactionState> database_transaction(
    ValueStore& values,VjValue value,std::string& error) {
    auto resource=values.native_resource(value,static_cast<std::uint32_t>(VJCompilerHostType::DbTransaction),error);
    if(!resource)return {};
    auto transaction=std::dynamic_pointer_cast<DatabaseTransactionResource>(resource);
    if(!transaction) {error="Database transaction resource mismatch";return {};}
    return transaction->state();
}

inline std::shared_ptr<DatabaseResource> database_resource(
    ValueStore& values, VjValue value, std::string& error) {
    auto native = values.native_resource(value,
        static_cast<std::uint32_t>(VJCompilerHostType::DbDatabase), error);
    if (!native) return {};
    auto pool = std::dynamic_pointer_cast<DatabaseResource>(native);
    if (!pool) error = "C++ database native resource type mismatch";
    return pool;
}
} // namespace vj::engine::cpp
#endif
