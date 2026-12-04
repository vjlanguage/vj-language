#include "doctest/doctest.h"
#include "vj/sqlite_worker_queue.hpp"
#include <cassert>
#include <atomic>
#include <cstdlib>
#include <new>
#include <set>
#include <filesystem>

static std::atomic<bool> fail_next_allocation{false};
void* operator new(std::size_t size) {
    if (fail_next_allocation.exchange(false)) throw std::bad_alloc();
    if (auto* pointer = std::malloc(size ? size : 1)) return pointer;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* pointer) noexcept { std::free(pointer); }
void operator delete[](void* pointer) noexcept { std::free(pointer); }
void operator delete(void* pointer, std::size_t) noexcept { std::free(pointer); }
void operator delete[](void* pointer, std::size_t) noexcept { std::free(pointer); }

using namespace vj::engine::cpp;
using namespace std::chrono_literals;

static void writer_intent_query_preparation() {
    const auto path = std::filesystem::temp_directory_path() /
        ("vj-worker-intent-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".db");
    SqliteCleanupQueue cleanup; SqliteError error;
    auto pool = SqlitePool::open(path.string(), 3, {}, cleanup, error); REQUIRE((pool));
    auto first = pool->try_acquire(error);
    auto second = pool->try_acquire(error);
    auto reader = pool->try_acquire(error); REQUIRE((reader));
    REQUIRE((first && second && pool->effective_storage().size() == 2));
    first.reset(); second.reset();
    const auto identity = reader->observation_identity();
    auto ticket = pool->request_writer(error); REQUIRE((ticket));
    auto intent = pool->request_execution_intent(*ticket, error); REQUIRE((intent));
    REQUIRE((intent->poll() == SqlitePool::ExecutionIntent::Progress::Ready));
    auto writer = pool->try_acquire_writer(*ticket, error); REQUIRE((writer));
    REQUIRE((writer->execute("CREATE TABLE data(n INTEGER)", {}, error)));
    REQUIRE((writer->execute("INSERT INTO data VALUES(42)", {}, error)));
    SqliteWorkerQueue queue(1, 4);
    SqliteWorkerQueue::Request request{200, SqliteWorkerQueue::Operation::Query,
        std::move(reader), "SELECT n FROM data", {}};
    request.classify_writes = true;
    REQUIRE((queue.submit(request, error)));
    auto parked = queue.wait_take(5s); REQUIRE((parked && parked->parked_read && !parked->error.code));
    REQUIRE((pool->effective_storage().size() == 2));
    auto resumed = std::move(*parked->parked_read);
    REQUIRE((resumed.lease && !resumed.lease->has_query()));
    REQUIRE((resumed.lease->observation_identity().generation == identity.generation));
    writer.reset(); intent.reset(); ticket.reset();
    REQUIRE((queue.submit(resumed, error)));
    auto completed = queue.wait_take(5s);
    REQUIRE((completed && !completed->parked_read && !completed->error.code && completed->rows));
    REQUIRE((std::get<std::int64_t>(completed->rows->at(0).at(0)) == 42));
    REQUIRE((pool->effective_storage().size() == 3));
    completed.reset(); parked.reset(); queue.stop(); pool.reset(); cleanup.stop();
    std::filesystem::remove(path);
}

TEST_CASE("SQLite worker materializes leased slots and retires unopened leases") {
    const auto path = std::filesystem::temp_directory_path() /
        ("vj-worker-lazy-slots-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".db");
    SqliteCleanupQueue cleanup;
    SqliteError error;
    auto pool = SqlitePool::open(path.string(), 4, {}, cleanup, error);
    REQUIRE((pool && pool->status().available == 4 && pool->effective_storage().size() == 2));
    auto first = pool->try_acquire(error);
    auto second = pool->try_acquire(error);
    auto third = pool->try_acquire(error);
    auto unopened = pool->try_acquire(error);
    REQUIRE((first && second && third && unopened && pool->effective_storage().size() == 2));
    SqliteWorkerQueue queue(1, 1);
    SqliteWorkerQueue::Request job{1, SqliteWorkerQueue::Operation::Query,
        std::move(third), "SELECT 42", {}};
    REQUIRE((queue.submit(job, error)));
    auto completion = queue.wait_take(5s);
    REQUIRE((completion && !completion->error.code && completion->rows));
    CHECK((std::get<std::int64_t>(completion->rows->at(0).at(0)) == 42));
    CHECK((pool->effective_storage().size() == 3));
    auto unopened_receipt = unopened->retirement_receipt();
    pool->begin_close(SqlitePool::OutcomeOwner::Registry);
    first.reset(); second.reset(); completion.reset();
    CHECK_FALSE((unopened_receipt.ready()));
    unopened.reset();
    CHECK((unopened_receipt.ready()));
    queue.stop(); pool.reset(); cleanup.stop();
    std::filesystem::remove(path);
}

TEST_CASE("SQLite worker queue preserves admission and transaction ownership") {
    writer_intent_query_preparation();
    SqliteCleanupQueue cleanup;
    SqliteError error;
    auto pool = SqlitePool::open(":memory:", 1, {SqliteStorageProfile::RollbackFull, 100}, cleanup, error); REQUIRE((pool));
    auto other = SqlitePool::open(":memory:", 1, {SqliteStorageProfile::RollbackFull, 100}, cleanup, error); REQUIRE((other));
    SqliteWorkerQueue queue(2, 1);
    SqliteWorkerQueue::Request request{1, SqliteWorkerQueue::Operation::Query,
        pool->try_acquire(error), "SELECT ?", {std::string("a\0b", 3)}};
#if !defined(_WIN32)
    request.observe_timing = true;
    const auto observed_submit = DatabaseTaskTimeline::monotonic();
#endif
    REQUIRE((queue.submit(request, error) && !request.lease));
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    while (!queue.pending_results()) {
        REQUIRE((std::chrono::steady_clock::now() < deadline));
        std::this_thread::sleep_for(1ms);
    }
    // Undrained completions consume the same finite admission budget.
    SqliteWorkerQueue::Request rejected{2, SqliteWorkerQueue::Operation::Query,
        other->try_acquire(error), "SELECT 42", {}};
    REQUIRE((!queue.submit(rejected, error) && rejected.lease && rejected.sql == "SELECT 42"));
    auto completion = queue.take(); REQUIRE((completion && completion->id == 1));
    REQUIRE((completion->lease && !completion->error.code));
#if !defined(_WIN32)
    REQUIRE((completion->timing.start >= observed_submit));
    REQUIRE((completion->timing.end >= completion->timing.start));
    REQUIRE((completion->timing.end <= DatabaseTaskTimeline::monotonic()));
#endif
    REQUIRE((std::get<std::string>(completion->rows->at(0).at(0)) == std::string("a\0b", 3)));
    REQUIRE((completion->turn_occupancy.count() == 0));
    rejected.account_turn = true;
    REQUIRE((queue.submit(rejected, error)));
    auto next = queue.wait_take(5s); REQUIRE((next && next->id == 2 && !next->error.code));
    REQUIRE((std::get<std::int64_t>(next->rows->at(0).at(0)) == 42));
    REQUIRE((next->timing.start == 0 && next->timing.end == 0 && next->timing.cpu == 0));
    REQUIRE((next->turn_occupancy.count() > 0)); // Budget accounting does not enable tracing.
    next.reset();
    // The returned lease pins a transaction to the same connection across jobs.
    const auto execute = [&](std::uint64_t id, const char* sql, bool success) {
        SqliteWorkerQueue::Request job{id, SqliteWorkerQueue::Operation::Execute,
            std::move(completion->lease), sql, {}};
        REQUIRE((queue.submit(job, error)));
        completion = queue.wait_take(5s); REQUIRE((completion && completion->id == id));
        REQUIRE(((completion->error.code == 0) == success && completion->lease));
    };
    execute(3, "CREATE TABLE data(n INTEGER)", true);
    const auto control=[&](std::uint64_t id,SqliteWorkerQueue::Operation operation) {
        SqliteWorkerQueue::Request job{id,operation,std::move(completion->lease),{},{},{},operation!=SqliteWorkerQueue::Operation::Begin};
        REQUIRE((queue.submit(job,error)));completion=queue.wait_take(5s);
        REQUIRE((completion && completion->id==id && !completion->error.code && completion->lease));
    };
    control(4,SqliteWorkerQueue::Operation::Begin);
    REQUIRE((completion->transaction_active));
    execute(5, "INSERT INTO data VALUES(42)", true);
    execute(6, "invalid SQL", false);
    control(7,SqliteWorkerQueue::Operation::Rollback);
    REQUIRE((!completion->transaction_active));
    SqliteWorkerQueue::Request final{8, SqliteWorkerQueue::Operation::Query,
        std::move(completion->lease), "SELECT COUNT(*) FROM data", {}};
#if !defined(_WIN32)
    final.observe_timing = true;
#endif
    REQUIRE((queue.submit(final, error)));
    queue.stop();
    completion = queue.take(); REQUIRE((completion && completion->id == 8));
#if !defined(_WIN32)
    REQUIRE((completion->timing.start && completion->timing.end >= completion->timing.start));
#endif
    REQUIRE((std::get<std::int64_t>(completion->rows->at(0).at(0)) == 0));
    completion.reset();
    final.lease = pool->try_acquire(error); REQUIRE((final.lease));
    REQUIRE((!queue.submit(final, error) && final.lease));
    final.lease.reset();
    queue.stop();
    bool rejected_size = false;
    try { SqliteWorkerQueue invalid(1, 0); }
    catch (const std::invalid_argument&) { rejected_size = true; }
    REQUIRE((rejected_size));

    {
        SqliteWorkerQueue concurrent(2, 3);
        std::vector<std::unique_ptr<SqlitePool>> pools;
        for (int i = 0; i < 4; ++i) {
            pools.push_back(SqlitePool::open(":memory:", 1, {SqliteStorageProfile::RollbackFull, 100}, cleanup, error)); REQUIRE((pools.back()));
            SqliteWorkerQueue::Request job{static_cast<std::uint64_t>(i),
                SqliteWorkerQueue::Operation::Query, pools.back()->try_acquire(error), "SELECT 42", {}};
            if (i < 3) REQUIRE((concurrent.submit(job, error)));
            else REQUIRE((!concurrent.submit(job, error) && job.lease));
        }
        concurrent.stop();
        std::set<std::uint64_t> ids;
        for (int i = 0; i < 3; ++i) {
            auto result = concurrent.take(); REQUIRE((result && !result->error.code));
            REQUIRE((ids.insert(result->id).second));
            REQUIRE((std::get<std::int64_t>(result->rows->at(0).at(0)) == 42));
        }
        REQUIRE((!concurrent.take()));
        for (const auto& owner : pools) REQUIRE((owner->status().leased == 0));
    }
    {
        SqliteWorkerQueue failure(1, 1);
        SqliteWorkerQueue::Request ready{98, SqliteWorkerQueue::Operation::Query,
            pool->try_acquire(error), "SELECT 1", {}};
        REQUIRE((ready.lease && failure.submit(ready, error)));
        auto initialized = failure.wait_take(5s);
        REQUIRE((initialized && !initialized->error.code));
        initialized.reset();
        SqliteWorkerQueue::Request job{99, SqliteWorkerQueue::Operation::Query,
            pool->try_acquire(error), "SELECT 'detached text larger than the inline string capacity'", {}};
        REQUIRE((job.lease));
        // Request rings are preallocated; the worker's row allocation fails.
        fail_next_allocation = true;
        REQUIRE((failure.submit(job, error)));
        auto result = failure.wait_take(5s);
        REQUIRE((result && result->id == 99 && result->error.code == 7));
        REQUIRE((result->lease && !result->rows && !fail_next_allocation.load()));
        fail_next_allocation = false;
    }
    {
        SqliteWorkerQueue opens(1, 1);
        SqliteWorkerQueue::Request job{100, SqliteWorkerQueue::Operation::Open,
            {}, {}, {}, SqliteWorkerQueue::OpenOptions{":memory:", 1, {SqliteStorageProfile::RollbackFull, 100}, &cleanup}};
        REQUIRE((opens.submit(job, error)));
        auto opened = opens.wait_take(5s);
        REQUIRE((opened && opened->id == 100 && !opened->error.code && opened->pool));
        REQUIRE((!opened->lease && !opened->rows && !opened->affected));
        auto lease = opened->pool->try_acquire(error); REQUIRE((lease));
        auto rows = lease->query("SELECT 42", {}, error);
        REQUIRE((rows && std::get<std::int64_t>(rows->at(0).at(0)) == 42));
        SqliteWorkerQueue::Request malformed{101, SqliteWorkerQueue::Operation::Open,
            std::move(lease), {}, {}, SqliteWorkerQueue::OpenOptions{":memory:", 1, {SqliteStorageProfile::RollbackFull, 100}, &cleanup}};
        REQUIRE((!opens.submit(malformed, error) && malformed.lease && malformed.open));
        malformed.lease.reset();
        SqliteWorkerQueue::Request invalid{102, SqliteWorkerQueue::Operation::Open,
            {}, {}, {}, SqliteWorkerQueue::OpenOptions{":memory:", 2, {SqliteStorageProfile::RollbackFull, 100}, &cleanup}};
        REQUIRE((opens.submit(invalid, error)));
        auto failed = opens.wait_take(5s);
        REQUIRE((failed && failed->id == 102 && failed->error.code && !failed->pool));
        SqliteWorkerQueue::Request recovery{103, SqliteWorkerQueue::Operation::Open,
            {}, {}, {}, SqliteWorkerQueue::OpenOptions{":memory:", 1, {SqliteStorageProfile::RollbackFull, 100}, &cleanup}};
        REQUIRE((opens.submit(recovery, error)));
        opens.stop();
        auto recovered = opens.take();
        REQUIRE((recovered && recovered->id == 103 && recovered->pool && !recovered->error.code));
    }

}
