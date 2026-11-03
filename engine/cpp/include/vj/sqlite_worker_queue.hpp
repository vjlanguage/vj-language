#ifndef VJ_CPP_SQLITE_WORKER_QUEUE_HPP
#define VJ_CPP_SQLITE_WORKER_QUEUE_HPP

#include "vj/sqlite_pool.hpp"
#include "vj/native_worker_queue.hpp"
#include "vj/database_task_timeline.hpp"

namespace vj::engine::cpp {

class SqliteWorkerQueue final {
public:
    enum class Operation { Query, Execute, Open, Begin, Commit, Rollback };
    struct OpenOptions {
        std::string filename;
        std::size_t connections = 1;
        SqliteStorageConfig storage{};
        SqliteCleanupQueue* cleanup = nullptr;
    };
    struct Request {
        std::uint64_t id;
        Operation operation;
        std::unique_ptr<SqlitePool::Lease> lease;
        std::string sql;
        std::vector<SqliteValue> parameters;
        std::optional<OpenOptions> open = std::nullopt;
        bool transaction = false;
        bool observe_timing = false;
        bool classify_writes = false;
        bool busy_budget_exhausted = false;
        bool account_turn = false;
        std::shared_ptr<std::atomic<bool>> cancellation;
        bool profile = false;
        std::chrono::steady_clock::time_point profile_submitted{};
        std::chrono::steady_clock::time_point profile_acquired{};
    };
    struct Completion {
        std::uint64_t id;
        std::unique_ptr<SqlitePool::Lease> lease;
        std::optional<SqliteRows> rows;
        std::optional<std::int64_t> affected;
        SqliteError error;
        std::unique_ptr<SqlitePool> pool;
        bool transaction_active = false;
        DatabaseWorkerTiming timing{};
        std::optional<Request> deferred_write;
        std::optional<Request> parked_read;
        bool parked_for_admission = false;
        std::chrono::steady_clock::time_point parked_at{};
        std::chrono::nanoseconds turn_occupancy{};
        std::chrono::steady_clock::time_point profile_submitted{};
        std::chrono::steady_clock::time_point profile_acquired{};
        std::chrono::steady_clock::time_point profile_worker_started{};
        std::chrono::steady_clock::time_point profile_worker_finished{};
    };
    SqliteWorkerQueue(std::size_t workers, std::size_t capacity,
        void (*notify)(void*) noexcept = nullptr, void* context = nullptr)
        : queue_(workers, capacity, notify, context) {}
    bool submit(Request& request, SqliteError& error) {
        error = {};
        const bool valid_open = request.operation == Operation::Open && request.open &&
            !request.lease && request.sql.empty() && request.parameters.empty() &&
            request.open->cleanup && request.open->connections > 0 && request.open->connections <= 64 &&
            request.open->storage.busy_timeout_milliseconds >= 0;
        const bool statement = request.operation==Operation::Query || request.operation==Operation::Execute;
        const bool control = request.operation==Operation::Begin || request.operation==Operation::Commit || request.operation==Operation::Rollback;
        const bool valid_sql = (statement || (control && request.sql.empty() && request.parameters.empty())) &&
            request.lease && !request.open;
        if ((!valid_open && !valid_sql) || !queue_.submit(request)) {
            error = {5, "SQLite worker admission rejected"}; return false;
        }
        return true;
    }
    auto take() { return queue_.take(); }
    auto wait_take(std::chrono::milliseconds timeout) { return queue_.wait_take(timeout); }
    auto pending_results() { return queue_.pending_results(); }
    void stop() noexcept { queue_.stop(); }
private:
    struct Perform {
        Completion operator()(Request&& request) const noexcept {
            Completion result{};
            result.id=request.id;result.lease=std::move(request.lease);
            result.profile_submitted = request.profile_submitted;
            result.profile_acquired = request.profile_acquired;
            if (request.profile) result.profile_worker_started = std::chrono::steady_clock::now();
            const bool account_turn = request.account_turn;
            const auto turn_start = account_turn ? std::chrono::steady_clock::now() :
                std::chrono::steady_clock::time_point{};
            if (request.observe_timing) result.timing.start = DatabaseTaskTimeline::monotonic();
            const auto cpu_start = request.observe_timing ? DatabaseTaskTimeline::thread_cpu() : 0;
            bool needs_writer = false;
            // Request may move into a parked/deferred completion. Keep the
            // callback token alive independently until the scope is removed.
            const auto cancellation = request.cancellation;
            try {
                auto scope = result.lease ? result.lease->cancellation_scope(cancellation.get()) :
                    SqliteConnection::CancellationScope{};
                if (cancellation && cancellation->load(std::memory_order_relaxed))
                    result.error = {9, "native database operation cancelled"};
                else if (request.operation == Operation::Open)
                    result.pool = SqlitePool::open(request.open->filename,
                    request.open->connections, request.open->storage, *request.open->cleanup, result.error);
                else if(request.transaction && !result.lease->transaction_active())
                    result.error={21,"SQLite transaction is no longer active"};
                else if (request.operation == Operation::Query) {
                    bool admission_wait = false;
                    if (result.lease->has_query() || result.lease->start_query(request.sql,
                        request.parameters, result.error, !request.classify_writes, needs_writer, &admission_wait)) {
                        const auto progress = result.lease->poll_query(result.error, result.rows);
                        if (progress == SqliteConnection::Query::Progress::Busy && !request.busy_budget_exhausted) {
                            request.lease = std::move(result.lease);
                            result.parked_at = std::chrono::steady_clock::now();
                            result.parked_read.emplace(std::move(request));
                        }
                    }
                    if (admission_wait) {
                        result.error = {};
                        request.lease = std::move(result.lease);
                        result.parked_for_admission = true;
                        result.parked_at = std::chrono::steady_clock::now();
                        result.parked_read.emplace(std::move(request));
                    }
                }
                else if(request.operation==Operation::Execute)
                    result.affected = result.lease->execute(request.sql, request.parameters, result.error);
                else {
                    const auto operation=request.operation==Operation::Begin?SqliteTransactionControl::BeginImmediate:
                        request.operation==Operation::Commit?SqliteTransactionControl::Commit:SqliteTransactionControl::Rollback;
                    if(result.lease->control(operation,result.error))result.affected=0;
                }
            } catch (const std::bad_alloc&) {
                result.error.code = 7; result.error.message.clear();
            } catch (...) {
                result.error.code = 1; result.error.message.clear();
            }
            // The callback must be gone before lease retirement can begin.
            if (needs_writer) {
                result.lease.reset();
                request.classify_writes = false;
                result.deferred_write.emplace(std::move(request));
            }
            try { if(result.lease)result.transaction_active=result.lease->transaction_active(); }
            catch(...) {result.error.code=1;result.error.message.clear();}
            if (request.observe_timing) {
                const auto cpu_end = DatabaseTaskTimeline::thread_cpu();
                if (cpu_end < cpu_start) DatabaseTaskTimeline::invalid("worker CPU clock decreased");
                result.timing.cpu = cpu_end - cpu_start;
                result.timing.end = DatabaseTaskTimeline::monotonic();
            }
            if (account_turn) result.turn_occupancy = std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - turn_start);
            if (request.profile) result.profile_worker_finished = std::chrono::steady_clock::now();
            return result;
        }
    };
    NativeWorkerQueue<Request,Completion,Perform> queue_;
};
} // namespace vj::engine::cpp
#endif
