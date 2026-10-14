#include "vj/sqlite_pool.hpp"
#include "vj/sqlite_worker_queue.hpp"
#include <cassert>
#include <chrono>
#include <filesystem>
#include <cstdlib>
#include <new>
#include <thread>
#include <atomic>
#include <mutex>
#include <condition_variable>
#include "sqlite3.h"

using namespace vj::engine::cpp;
using namespace std::chrono_literals;

static thread_local bool fail_allocation = false;
void* operator new(std::size_t size) {
    if (fail_allocation) { fail_allocation = false; throw std::bad_alloc(); }
    if (auto* pointer = std::malloc(size ? size : 1)) return pointer;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* pointer) noexcept { std::free(pointer); }
void operator delete[](void* pointer) noexcept { std::free(pointer); }
void operator delete(void* pointer, std::size_t) noexcept { std::free(pointer); }
void operator delete[](void* pointer, std::size_t) noexcept { std::free(pointer); }

static void allocation_failure() {
    SqliteCleanupQueue cleanup;
    SqliteError error;
    auto pool = SqlitePool::open(":memory:", 1, {}, cleanup, error); assert(pool);
    fail_allocation = true;
    bool rejected = false;
    try { (void)pool->request_writer(error); }
    catch (const std::bad_alloc&) { rejected = true; }
    assert(rejected && !pool->status().writer_reserved);
    auto ticket = pool->request_writer(error); assert(ticket);
    fail_allocation = true; rejected = false;
    try { (void)pool->request_execution_intent(*ticket, error); }
    catch (const std::bad_alloc&) { rejected = true; }
    assert(rejected && !ticket->observation_granted());
    fail_allocation = true; rejected = false;
    try { (void)pool->try_acquire_writer(*ticket, error); }
    catch (const std::bad_alloc&) { rejected = true; }
    assert(rejected && pool->status().writer_reserved && pool->status().leased == 0);
    assert(!pool->try_acquire(error) && error.code == 5);
    auto lease = pool->try_acquire_writer(*ticket, error); assert(lease);
    lease.reset(); ticket.reset();
    pool.reset(); cleanup.stop();
}

static void fifo_and_retirement() {
    SqliteCleanupQueue cleanup;
    SqliteError error;
    auto pool = SqlitePool::open(":memory:", 1, {}, cleanup, error);
    auto foreign = SqlitePool::open(":memory:", 1, {}, cleanup, error);
    assert(pool && foreign);
    auto reader = pool->try_acquire(error); assert(reader);
    const auto reader_identity = reader->observation_identity();
    assert(reader_identity.slot == 0 && reader_identity.generation != 0);
    auto first = pool->request_writer(error);
    auto cancelled = pool->request_writer(error);
    auto last = pool->request_writer(error);
    assert(first && cancelled && last);
    assert(!pool->try_acquire_writer(*last, error) && error.code == 5);
    assert(!last->observation_granted());
    assert(!foreign->try_acquire_writer(*first, error) && error.code == 21);
    assert(!pool->try_acquire_writer(*first, error) && error.code == 5);
    assert(first->observation_granted());
    assert(pool->status().writer_reserved);
    cancelled.reset();
    reader.reset();
    assert(!pool->try_acquire(error) && error.code == 5);
    auto lease = pool->try_acquire_writer(*first, error); assert(lease);
    const auto first_identity = lease->observation_identity();
    assert(first_identity.slot == reader_identity.slot && first_identity.generation > reader_identity.generation);
    assert(!pool->try_acquire_writer(*first, error) && error.code == 21);
    assert(lease->control(SqliteTransactionControl::Begin, error));
    assert(!lease->execute("invalid SQL", {}, error));
    assert(lease->transaction_active());
    auto receipt = lease->retirement_receipt();
    lease.reset();
    assert(!pool->try_acquire_writer(*last, error) && error.code == 5);
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    while (!receipt.ready()) {
        assert(std::chrono::steady_clock::now() < deadline);
        std::this_thread::sleep_for(1ms);
    }
    first.reset();
    lease = pool->try_acquire_writer(*last, error); assert(lease);
    const auto last_identity = lease->observation_identity();
    assert(last_identity.slot == first_identity.slot && last_identity.generation > first_identity.generation);
    assert(receipt.ready()); // A later generation cannot revoke old retirement.
    assert(lease->control(SqliteTransactionControl::Begin, error));
    assert(lease->control(SqliteTransactionControl::Rollback, error));
    lease.reset(); last.reset();
    reader = pool->try_acquire(error); assert(reader); reader.reset();
    auto closed = pool->request_writer(error); assert(closed);
    pool->begin_close(SqlitePool::OutcomeOwner::Registry);
    assert(!pool->try_acquire_writer(*closed, error) && error.code == 21);
    assert(!pool->request_writer(error) && error.code == 21);
    closed.reset();
    pool.reset(); foreign.reset(); cleanup.stop();
}

static void concurrent_read_slot() {
    const auto path = std::filesystem::temp_directory_path() /
        ("vj-writer-admission-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".db");
    SqliteCleanupQueue cleanup;
    SqliteError error;
    auto pool = SqlitePool::open(path.string(), 2, {}, cleanup, error); assert(pool);
    auto preferred = pool->try_acquire(error, SqlitePool::Admission::Continuation); assert(preferred);
    preferred.reset();
    auto writer = pool->request_writer(error); assert(writer);
    // A spare connection permits ordinary reads, but not a queue bypass while
    // a writer reservation exists. Eligibility is checked by locked admission.
    assert(!pool->try_acquire(error, SqlitePool::Admission::Continuation) && error.code == 5);
    assert(pool->status().leased == 0);
    auto reader = pool->try_acquire(error); assert(reader);
    assert(!pool->try_acquire(error) && error.code == 5);
    auto lease = pool->try_acquire_writer(*writer, error); assert(lease);
    reader.reset();
    reader = pool->try_acquire(error); assert(reader);
    assert(reader->query("SELECT 42", {}, error));
    lease.reset(); writer.reset(); reader.reset();
    pool.reset(); cleanup.stop();
    std::filesystem::remove(path);
}

static void classified_returning() {
    SqliteCleanupQueue cleanup;
    SqliteError error;
    auto pool = SqlitePool::open(":memory:", 1, {}, cleanup, error); assert(pool);
    auto lease = pool->try_acquire(error); assert(lease);
    assert(lease->execute("CREATE TABLE data(n INTEGER)", {}, error));
    lease.reset();
    SqliteWorkerQueue queue(1, 4);
    SqliteWorkerQueue::Request probe{1, SqliteWorkerQueue::Operation::Query,
        pool->try_acquire(error), "INSERT INTO data VALUES(?) RETURNING n", {std::int64_t{42}}};
    probe.classify_writes = true;
    assert(queue.submit(probe, error));
    auto result = queue.wait_take(5s);
    assert(result && !result->error.code && result->deferred_write && !result->lease && !result->rows);
    assert(pool->status().leased == 0);
    lease = pool->try_acquire(error); assert(lease);
    auto rows = lease->query("SELECT COUNT(*) FROM data", {}, error);
    assert(rows && std::get<std::int64_t>(rows->at(0).at(0)) == 0);
    lease.reset();
    auto writer = pool->request_writer(error); assert(writer);
    auto resumed = std::move(*result->deferred_write);
    assert(!resumed.classify_writes && resumed.sql == "INSERT INTO data VALUES(?) RETURNING n");
    resumed.lease = pool->try_acquire_writer(*writer, error); assert(resumed.lease);
    assert(queue.submit(resumed, error));
    result = queue.wait_take(5s);
    assert(result && !result->deferred_write && !result->error.code && result->rows);
    assert(std::get<std::int64_t>(result->rows->at(0).at(0)) == 42);
    result.reset(); writer.reset();
    SqliteWorkerQueue::Request read{2, SqliteWorkerQueue::Operation::Query,
        pool->try_acquire(error), "SELECT COUNT(*) FROM data", {}};
    read.classify_writes = true;
    assert(queue.submit(read, error));
    result = queue.wait_take(5s);
    assert(result && !result->deferred_write && !result->error.code);
    assert(std::get<std::int64_t>(result->rows->at(0).at(0)) == 1);
    result.reset(); queue.stop(); pool.reset(); cleanup.stop();
}

struct RollbackInterruption final {
    static inline RollbackInterruption* installed = nullptr;
    std::atomic<bool> armed{false};
    static int extension(sqlite3* db, char**, const sqlite3_api_routines*) {
        assert(installed);
        sqlite3_progress_handler(db, 1, [](void* context) {
            return static_cast<RollbackInterruption*>(context)->armed.load() ? 1 : 0;
        }, installed);
        return SQLITE_OK;
    }
    RollbackInterruption() {
        assert(!installed); installed = this;
        assert(sqlite3_auto_extension(reinterpret_cast<void(*)()>(extension)) == SQLITE_OK);
    }
    ~RollbackInterruption() {
        assert(sqlite3_cancel_auto_extension(reinterpret_cast<void(*)()>(extension)) == 1);
        installed = nullptr;
    }
};

static void failed_slot_is_terminal() {
    RollbackInterruption interruption;
    SqliteCleanupQueue cleanup;
    SqliteError error;
    auto pool = SqlitePool::open(":memory:", 1, {}, cleanup, error); assert(pool);
    auto reader = pool->try_acquire(error); assert(reader);
    assert(reader->control(SqliteTransactionControl::Begin, error));
    auto writer = pool->request_writer(error); assert(writer);
    assert(!pool->try_acquire_writer(*writer, error) && error.code == SQLITE_BUSY);
    const auto receipt = reader->retirement_receipt();
    interruption.armed = true;
    reader.reset();
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    while (!receipt.ready()) {
        assert(std::chrono::steady_clock::now() < deadline);
        std::this_thread::yield();
    }
    assert(pool->status().cleanup_error && pool->status().cleanup_error->code == SQLITE_INTERRUPT);
    assert(!pool->try_acquire_writer(*writer, error) && error.code == SQLITE_MISUSE);
    writer.reset();
    assert(!pool->try_acquire(error) && error.code == SQLITE_MISUSE);
    pool->begin_close(SqlitePool::OutcomeOwner::CloseTask);
    while (!pool->status().closed) {
        assert(std::chrono::steady_clock::now() < deadline);
        std::this_thread::yield();
    }
    pool->acknowledge_cleanup_outcome();
    pool.reset(); cleanup.stop();
    assert(!cleanup.outcome().first_error);
}


static void parked_read_ownership() {
    using Progress = SqliteConnection::Query::Progress;
    const auto path = std::filesystem::temp_directory_path() /
        ("vj-parked-read-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".db");
    SqliteCleanupQueue cleanup;
    SqliteError error;
    auto pool = SqlitePool::open(path.string(), 2, {}, cleanup, error); assert(pool);
    auto reader = pool->try_acquire(error); assert(reader);
    assert(reader->execute("CREATE TABLE data(n INTEGER)", {}, error));
    assert(reader->execute("INSERT INTO data VALUES(42)", {}, error));
    assert(reader->query("SELECT n FROM data", {}, error));
    sqlite3* external = nullptr;
    assert(sqlite3_open(path.string().c_str(), &external) == SQLITE_OK);
    assert(sqlite3_exec(external, "BEGIN EXCLUSIVE", nullptr, nullptr, nullptr) == SQLITE_OK);
    bool needs_writer = false;
    std::optional<SqliteRows> rows;
    assert(reader->start_query("SELECT n FROM data", {}, error, false, needs_writer));
    assert(reader->poll_query(error, rows) == Progress::Busy && !rows);
    // A parked read owns its frame and slot. Another healthy slot may admit
    // a bounded read; SQLite still arbitrates any database lock at execution.
    const auto parked_identity = reader->observation_identity();
    assert(pool->status().read_handoff_pending && pool->status().available == 1);
    assert(pool->status().parked_readers == 1 && pool->status().executing_readers == 0 &&
        pool->status().retiring_readers == 0);
    auto continuation = pool->try_acquire(error, SqlitePool::Admission::Continuation);
    assert(continuation && continuation->observation_identity().slot != parked_identity.slot);
    assert(reader->has_query());
    assert(reader->observation_identity().generation == parked_identity.generation);
    continuation.reset();
    auto next = pool->request_writer(error); assert(next);
    assert(!pool->try_acquire_writer(*next, error) && error.code == SQLITE_BUSY);
    assert(!pool->try_acquire(error) && error.code == SQLITE_BUSY);
    assert(sqlite3_exec(external, "ROLLBACK", nullptr, nullptr, nullptr) == SQLITE_OK);
    assert(reader->poll_query(error, rows) == Progress::Complete);
    assert(rows && rows->size() == 1 && std::get<std::int64_t>(rows->at(0).at(0)) == 42);
    // A finished read lease need not retire before a new writer binds elsewhere.
    auto writer = pool->try_acquire_writer(*next, error); assert(writer);
    assert(writer->control(SqliteTransactionControl::Begin, error));
    reader.reset(); reader = pool->try_acquire(error); assert(reader);
    assert(reader->query("SELECT n FROM data", {}, error));
    assert(writer->control(SqliteTransactionControl::Rollback, error));
    writer.reset(); next.reset(); reader.reset();
    assert(sqlite3_exec(external, "BEGIN EXCLUSIVE", nullptr, nullptr, nullptr) == SQLITE_OK);
    reader = pool->try_acquire(error); assert(reader);
    assert(reader->start_query("SELECT n FROM data", {}, error, true, needs_writer));
    assert(reader->poll_query(error, rows) == Progress::Busy);
    const auto cancelled = reader->retirement_receipt();
    reader.reset(); // Statement discard transfers to the native cleanup owner.
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    while (!cancelled.ready()) {
        assert(std::chrono::steady_clock::now() < deadline); std::this_thread::yield();
    }
    assert(pool->status().available == 2 && !pool->status().cleanup_error);
    assert(sqlite3_exec(external, "ROLLBACK", nullptr, nullptr, nullptr) == SQLITE_OK);
    reader = pool->try_acquire(error); assert(reader);
    assert(reader->query("SELECT n FROM data", {}, error)); reader.reset();
    assert(sqlite3_exec(external, "BEGIN EXCLUSIVE", nullptr, nullptr, nullptr) == SQLITE_OK);
    reader = pool->try_acquire(error); assert(reader);
    assert(reader->start_query("SELECT n FROM data", {}, error, true, needs_writer));
    assert(reader->poll_query(error, rows) == Progress::Busy);
    pool->begin_close(SqlitePool::OutcomeOwner::CloseTask); reader.reset();
    while (!pool->status().closed) {
        assert(std::chrono::steady_clock::now() < deadline); std::this_thread::yield();
    }
    pool->acknowledge_cleanup_outcome();
    assert(sqlite3_exec(external, "ROLLBACK", nullptr, nullptr, nullptr) == SQLITE_OK);
    assert(sqlite3_close(external) == SQLITE_OK);
    pool.reset(); cleanup.stop();
    std::filesystem::remove(path);
}

struct ReadPollPause final {
    static inline ReadPollPause* installed = nullptr;
    std::mutex mutex;
    std::condition_variable changed;
    bool entered = false, resume = false;
    static int extension(sqlite3* db, char**, const sqlite3_api_routines*) {
        return sqlite3_create_function(db, "pause_read", 0, SQLITE_UTF8, installed,
            [](sqlite3_context* context, int, sqlite3_value**) {
                auto& self = *static_cast<ReadPollPause*>(sqlite3_user_data(context));
                std::unique_lock lock(self.mutex);
                self.entered = true; self.changed.notify_all();
                assert(self.changed.wait_for(lock, 5s, [&] { return self.resume; }));
                sqlite3_result_int64(context, 42);
            }, nullptr, nullptr);
    }
    ReadPollPause() {
        assert(!installed); installed = this;
        assert(sqlite3_auto_extension(reinterpret_cast<void(*)()>(extension)) == SQLITE_OK);
    }
    ~ReadPollPause() {
        assert(sqlite3_cancel_auto_extension(reinterpret_cast<void(*)()>(extension)) == 1);
        installed = nullptr;
    }
};

static void read_poll_publication(unsigned pathway = 0, SqliteStorageProfile profile = SqliteStorageProfile::RollbackFull) {
    ReadPollPause pause;
    const auto path = std::filesystem::temp_directory_path() /
        ("vj-read-poll-publication-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".db");
    SqliteCleanupQueue cleanup;
    SqliteError error;
    auto pool = SqlitePool::open(path.string(), 3, {profile}, cleanup, error); assert(pool);
    auto reader = pool->try_acquire(error); assert(reader);
    bool needs_writer = false;
    if (!pathway) assert(reader->start_query("SELECT pause_read()", {}, error, false, needs_writer));
    std::optional<SqliteRows> rows;
    std::thread worker([&] {
        if (pathway == 1) rows = reader->query("SELECT pause_read()", {}, error);
        else if (pathway == 2) rows = reader->query_with_admission("SELECT pause_read()", {}, error, false, needs_writer);
        else assert(reader->poll_query(error, rows) == SqliteConnection::Query::Progress::Complete);
    });
    {
        std::unique_lock lock(pause.mutex);
        assert(pause.changed.wait_for(lock, 5s, [&] { return pause.entered; }));
    }
    assert(pool->status().executing_readers == 1 && pool->status().parked_readers == 0);
    SqliteError admission_error;
    auto writer = pool->request_writer(admission_error); assert(writer);
    // A normal read poll owns one slot, not a database-wide admission barrier.
    // SQLite permits a writer on another connection while the read computes.
    auto lease = pool->try_acquire_writer(*writer, admission_error); assert(lease);
    assert(lease->control(SqliteTransactionControl::Begin, admission_error));
    auto intent = pool->request_execution_intent(*writer, admission_error); assert(intent);
    const bool rollback = profile != SqliteStorageProfile::WalFullLocal;
    assert(intent->poll() == (rollback ? SqlitePool::ExecutionIntent::Progress::Draining : SqlitePool::ExecutionIntent::Progress::Ready));
    auto spare = pool->try_acquire(admission_error);
    assert(rollback ? !spare && admission_error.code == SQLITE_BUSY : bool(spare));
    spare.reset();
    {
        std::lock_guard lock(pause.mutex); pause.resume = true; pause.changed.notify_all();
    }
    worker.join();
    assert(rows && std::get<std::int64_t>(rows->at(0).at(0)) == 42);
    assert(intent->poll() == SqlitePool::ExecutionIntent::Progress::Ready);
    assert(lease->control(SqliteTransactionControl::Rollback, admission_error));
    intent.reset(); lease.reset(); writer.reset(); reader.reset();
    pool.reset(); cleanup.stop();
    std::filesystem::remove(path);
}

static void read_poll_allocation_failure() {
    const auto path = std::filesystem::temp_directory_path() /
        ("vj-read-poll-allocation-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".db");
    SqliteCleanupQueue cleanup;
    SqliteError error;
    auto pool = SqlitePool::open(path.string(), 2, {}, cleanup, error); assert(pool);
    auto reader = pool->try_acquire(error); assert(reader);
    bool needs_writer = false;
    assert(reader->start_query("SELECT 42", {}, error, false, needs_writer));
    std::optional<SqliteRows> rows;
    fail_allocation = true;
    bool rejected = false;
    try { (void)reader->poll_query(error, rows); }
    catch (const std::bad_alloc&) { rejected = true; }
    assert(rejected && !rows);
    assert(pool->status().retiring_readers == 1 && pool->status().parked_readers == 0);
    auto writer = pool->request_writer(error); assert(writer);
    assert(!pool->try_acquire_writer(*writer, error) && error.code == SQLITE_BUSY);
    auto intent = pool->request_execution_intent(*writer, error); assert(intent);
    assert(intent->poll() == SqlitePool::ExecutionIntent::Progress::Draining);
    const auto receipt = reader->retirement_receipt();
    reader.reset();
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    while (!receipt.ready()) {
        assert(std::chrono::steady_clock::now() < deadline); std::this_thread::yield();
    }
    assert(intent->poll() == SqlitePool::ExecutionIntent::Progress::Ready);
    auto lease = pool->try_acquire_writer(*writer, error); assert(lease);
    intent.reset(); lease.reset(); writer.reset(); pool.reset(); cleanup.stop();
    std::filesystem::remove(path);
}

static void worker_parked_read() {
    const auto path = std::filesystem::temp_directory_path() /
        ("vj-worker-park-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".db");
    SqliteCleanupQueue cleanup;
    SqliteError error;
    auto pool = SqlitePool::open(path.string(), 1, {}, cleanup, error); assert(pool);
    auto lease = pool->try_acquire(error); assert(lease);
    assert(lease->execute("CREATE TABLE data(n INTEGER)", {}, error));
    assert(lease->execute("INSERT INTO data VALUES(42)", {}, error));
    assert(lease->query("SELECT n FROM data", {}, error));
    const auto identity = lease->observation_identity();
    sqlite3* external = nullptr;
    assert(sqlite3_open(path.c_str(), &external) == SQLITE_OK);
    assert(sqlite3_exec(external, "BEGIN EXCLUSIVE", nullptr, nullptr, nullptr) == SQLITE_OK);
    SqliteWorkerQueue queue(1, 4);
    SqliteWorkerQueue::Request request{1, SqliteWorkerQueue::Operation::Query,
        std::move(lease), "SELECT n FROM data", {}};
    assert(queue.submit(request, error));
    auto completion = queue.wait_take(5s);
    assert(completion && completion->parked_read && !completion->lease && !completion->rows);
    auto resumed = std::move(*completion->parked_read);
    assert(resumed.lease && resumed.lease->has_query());
    const auto resumed_identity = resumed.lease->observation_identity();
    assert(resumed_identity.slot == identity.slot && resumed_identity.generation == identity.generation);
    assert(sqlite3_exec(external, "ROLLBACK", nullptr, nullptr, nullptr) == SQLITE_OK);
    assert(queue.submit(resumed, error));
    completion = queue.wait_take(5s);
    assert(completion && !completion->parked_read && !completion->error.code && completion->rows);
    assert(std::get<std::int64_t>(completion->rows->at(0).at(0)) == 42);
    completion.reset(); queue.stop();
    assert(sqlite3_close(external) == SQLITE_OK);
    pool.reset(); cleanup.stop(); std::filesystem::remove(path);
}

static void execution_intent_parked_reader() {
    const auto path = std::filesystem::temp_directory_path() /
        ("vj-execution-intent-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".db");
    SqliteCleanupQueue cleanup; SqliteError error;
    auto pool = SqlitePool::open(path.string(), 3, {}, cleanup, error); assert(pool);
    auto reader = pool->try_acquire(error); assert(reader);
    assert(reader->execute("CREATE TABLE data(n INTEGER)", {}, error));
    assert(reader->execute("INSERT INTO data VALUES(42)", {}, error));
    sqlite3* external = nullptr;
    assert(sqlite3_open(path.c_str(), &external) == SQLITE_OK);
    assert(sqlite3_exec(external, "BEGIN EXCLUSIVE", nullptr, nullptr, nullptr) == SQLITE_OK);
    bool needs_writer = false; std::optional<SqliteRows> rows;
    assert(reader->start_query("SELECT n FROM data", {}, error, false, needs_writer));
    assert(reader->poll_query(error, rows) == SqliteConnection::Query::Progress::Busy);
    const auto identity = reader->observation_identity();
    auto later_reader = pool->try_acquire(error); assert(later_reader);
    auto first = pool->request_writer(error); auto second = pool->request_writer(error);
    assert(first && second);
    assert(!pool->request_execution_intent(*second, error) && error.code == SQLITE_BUSY);
    auto intent = pool->request_execution_intent(*first, error); assert(intent);
    assert(intent->poll() == SqlitePool::ExecutionIntent::Progress::Ready);
    assert(!pool->try_acquire(error) && error.code == SQLITE_BUSY);
    assert(!pool->request_execution_intent(*second, error) && error.code == SQLITE_BUSY);
    bool admission_wait = false;
    assert(!later_reader->start_query("SELECT n FROM data", {}, error, false, needs_writer, &admission_wait));
    assert(admission_wait && error.code == SQLITE_BUSY && !later_reader->has_query());
    auto writer = pool->try_acquire_writer(*first, error); assert(writer);
    assert(sqlite3_exec(external, "ROLLBACK", nullptr, nullptr, nullptr) == SQLITE_OK);
    assert(!reader->query("SELECT n FROM data", {}, error) && error.code == SQLITE_BUSY);
    assert(!reader->query_with_admission("SELECT n FROM data", {}, error, false, needs_writer) &&
        error.code == SQLITE_BUSY && !needs_writer);
    assert(reader->poll_query(error, rows) == SqliteConnection::Query::Progress::Busy);
    assert(reader->has_query() && reader->observation_identity().generation == identity.generation);
    assert(writer->execute("UPDATE data SET n=43", {}, error) == 1);
    writer.reset(); intent.reset(); first.reset();
    assert(reader->poll_query(error, rows) == SqliteConnection::Query::Progress::Complete);
    assert(rows && std::get<std::int64_t>(rows->at(0).at(0)) == 43);
    assert(later_reader->start_query("SELECT n FROM data", {}, error, false, needs_writer, &admission_wait));
    assert(!admission_wait);
    assert(later_reader->poll_query(error, rows) == SqliteConnection::Query::Progress::Complete);
    assert(rows && std::get<std::int64_t>(rows->at(0).at(0)) == 43);
    later_reader.reset(); reader.reset();
    intent = pool->request_execution_intent(*second, error); assert(intent);
    assert(intent->poll() == SqlitePool::ExecutionIntent::Progress::Ready);
    pool->begin_close(SqlitePool::OutcomeOwner::CloseTask);
    assert(intent->poll() == SqlitePool::ExecutionIntent::Progress::Closed);
    intent.reset(); second.reset();
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    while (!pool->status().closed) { assert(std::chrono::steady_clock::now() < deadline); std::this_thread::yield(); }
    pool->acknowledge_cleanup_outcome();
    assert(sqlite3_close(external) == SQLITE_OK);
    pool.reset(); cleanup.stop(); std::filesystem::remove(path);
}

static void execution_intent_connection_budget() {
    const auto path = std::filesystem::temp_directory_path() /
        ("vj-intent-connections-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".db");
    SqliteCleanupQueue cleanup; SqliteError error;
    auto pool = SqlitePool::open(path.string(), 2, {}, cleanup, error); assert(pool);
    auto first = pool->try_acquire(error); auto second = pool->try_acquire(error); assert(first && second);
    auto ticket = pool->request_writer(error); assert(ticket);
    auto intent = pool->request_execution_intent(*ticket, error); assert(intent);
    assert(intent->poll() == SqlitePool::ExecutionIntent::Progress::Draining);
    // Old connection owners must finish; Ready would park both and prevent binding.
    assert(first->query("SELECT 42", {}, error));
    assert(second->query("SELECT 43", {}, error));
    assert(intent->poll() == SqlitePool::ExecutionIntent::Progress::Draining);
    first.reset();
    assert(intent->poll() == SqlitePool::ExecutionIntent::Progress::Ready);
    auto writer = pool->try_acquire_writer(*ticket, error); assert(writer);
    assert(!second->query("SELECT 44", {}, error) && error.code == SQLITE_BUSY);
    writer.reset(); intent.reset(); ticket.reset();
    assert(second->query("SELECT 44", {}, error)); second.reset();
    pool.reset(); cleanup.stop(); std::filesystem::remove(path);
}

int main() {
    execution_intent_connection_budget();
    execution_intent_parked_reader();
    worker_parked_read();
    allocation_failure();
    fifo_and_retirement();
    concurrent_read_slot();
    classified_returning();
    failed_slot_is_terminal();
    parked_read_ownership();
    read_poll_publication();
    read_poll_publication(1);
    read_poll_publication(2);
    read_poll_publication(0, SqliteStorageProfile::RollbackPersistFull);
    read_poll_publication(0, SqliteStorageProfile::WalFullLocal);
    read_poll_allocation_failure();
}
