#include "vj/sqlite_connection.hpp"
#include "vj/sqlite_pool.hpp"
#include "sqlite3.h"
#include <array>
#include <cassert>
#include <limits>
#include <filesystem>
#include <random>
#include <thread>
#include <atomic>
#include <cstdlib>
#include <fstream>
#if !defined(_WIN32)
#include <sys/stat.h>
#endif
#include "sqlite_native_close_failure_fixture.hpp"
#include "sqlite_checkpoint_failure_fixture.hpp"

static std::atomic<bool> count_cleanup_allocations{false};
static std::atomic<std::size_t> cleanup_allocations{0};
// Track C++ allocations only; SQLite reports failures through its native codes.
void* operator new(std::size_t size) {
    if (count_cleanup_allocations.load()) ++cleanup_allocations;
    if (auto* pointer = std::malloc(size ? size : 1)) return pointer;
    std::abort();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* pointer) noexcept { std::free(pointer); }
void operator delete[](void* pointer) noexcept { std::free(pointer); }
void operator delete(void* pointer, std::size_t) noexcept { std::free(pointer); }
void operator delete[](void* pointer, std::size_t) noexcept { std::free(pointer); }

template<class Operation>
static void without_cpp_allocation(Operation operation) {
    cleanup_allocations = 0;
    count_cleanup_allocations = true;
    operation();
    count_cleanup_allocations = false;
    assert(cleanup_allocations == 0);
}

template<class Predicate>
static void wait_native(Predicate predicate) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!predicate()) {
        assert(std::chrono::steady_clock::now() < deadline);
        std::this_thread::yield();
    }
}

static void test_busy_failure_boundary() {
    using namespace vj::engine::cpp;
    const auto path = std::filesystem::temp_directory_path() /
        ("vj-busy-phase-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".db");
    SqliteError error;
    auto reader = SqliteConnection::open(path.string(), {SqliteStorageProfile::RollbackFull, 0}, error);
    assert(reader);
    assert(reader->execute("CREATE TABLE data(n INTEGER)", {}, error));
    assert(reader->execute("INSERT INTO data VALUES(42)", {}, error));
    assert(reader->query("SELECT n FROM data", {}, error));
    auto observer = SqliteRevisionObserver::open(path.string());
    assert(observer);
    const auto initial_revision = observer->read();
    assert(initial_revision);
    sqlite3* writer = nullptr;
    assert(sqlite3_open(path.string().c_str(), &writer) == SQLITE_OK);
    assert(sqlite3_exec(writer, "BEGIN EXCLUSIVE", nullptr, nullptr, nullptr) == SQLITE_OK);
    assert(!observer->read());
    // Cached and uncached SQL can both compile against the already-loaded schema.
    assert(!reader->query("SELECT n FROM data", {}, error));
    assert(error.code == SQLITE_BUSY && error.phase == SqliteFailurePhase::Step);
    assert(!reader->query("SELECT n + 1 FROM data", {}, error));
    assert(error.code == SQLITE_BUSY && error.phase == SqliteFailurePhase::Step);
    assert(sqlite3_exec(writer, "ROLLBACK", nullptr, nullptr, nullptr) == SQLITE_OK);
    assert(observer->read() == initial_revision);
    assert(sqlite3_exec(writer, "UPDATE data SET n=43", nullptr, nullptr, nullptr) == SQLITE_OK);
    const auto committed_revision = observer->read();
    assert(committed_revision && committed_revision != initial_revision);
    assert(sqlite3_close(writer) == SQLITE_OK);
    assert(reader->query("SELECT n FROM data", {}, error));
    assert(error.code == SQLITE_OK && error.phase == SqliteFailurePhase::Unknown);
    assert(!reader->query("SELECT FROM data", {}, error));
    assert(error.code == SQLITE_ERROR && error.phase == SqliteFailurePhase::Prepare);
    assert(!reader->query("SELECT ?", {}, error));
    assert(error.code == SQLITE_RANGE && error.phase == SqliteFailurePhase::Bind);
    assert(reader->close(error)); reader.reset();
    observer.reset();
    std::filesystem::remove(path);
}

static void test_owned_query_resume() {
    using namespace vj::engine::cpp;
    using Query = SqliteConnection::Query;
    const auto path = std::filesystem::temp_directory_path() /
        ("vj-owned-query-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".db");
    SqliteError error;
    auto reader = SqliteConnection::open(path.string(), {}, error); assert(reader);
    assert(reader->execute("CREATE TABLE data(n INTEGER)", {}, error));
    assert(reader->execute("INSERT INTO data VALUES(42)", {}, error));
    assert(reader->query("SELECT n FROM data", {}, error));
    sqlite3* writer = nullptr;
    assert(sqlite3_open(path.string().c_str(), &writer) == SQLITE_OK);
    assert(sqlite3_exec(writer, "BEGIN EXCLUSIVE", nullptr, nullptr, nullptr) == SQLITE_OK);
    bool needs_writer = false;
    auto query = reader->start_query("SELECT n FROM data WHERE n > ?",
        std::array<SqliteValue, 1>{std::int64_t{0}}, error, false, needs_writer);
    assert(query && !needs_writer);
    assert(query->poll(Query::Wait::Yield, error) == Query::Progress::Busy);
    assert(error.code == SQLITE_BUSY && error.phase == SqliteFailurePhase::Step);
    assert(!reader->close(error) && error.code == SQLITE_BUSY);
    assert(!reader->execute("DELETE FROM data", {}, error));
    assert(!reader->start_query("SELECT 1", {}, error, true, needs_writer));
    assert(sqlite3_exec(writer, "ROLLBACK", nullptr, nullptr, nullptr) == SQLITE_OK);
    // Native ownership can resume on a different worker without a held mutex.
    std::thread worker([&] {
        assert(query->poll(Query::Wait::Yield, error) == Query::Progress::Complete);
    });
    worker.join();
    auto rows = query->take_rows(error);
    assert(rows && rows->size() == 1 && std::get<std::int64_t>(rows->at(0).at(0)) == 42);
    assert(!query->take_rows(error) && error.code == SQLITE_MISUSE);
    query.reset();
    query = reader->start_query("INSERT INTO data VALUES(43) RETURNING n", {}, error, false, needs_writer);
    assert(!query && needs_writer && !error.code);
    rows = reader->query("SELECT COUNT(*) FROM data", {}, error);
    assert(rows && std::get<std::int64_t>(rows->at(0).at(0)) == 1);
    assert(sqlite3_exec(writer, "BEGIN EXCLUSIVE", nullptr, nullptr, nullptr) == SQLITE_OK);
    query = reader->start_query("SELECT n FROM data", {}, error, true, needs_writer); assert(query);
    assert(query->poll(Query::Wait::Yield, error) == Query::Progress::Busy);
    query.reset(); // Discard before the connection can be closed or reused.
    assert(sqlite3_exec(writer, "ROLLBACK", nullptr, nullptr, nullptr) == SQLITE_OK);
    assert(sqlite3_close(writer) == SQLITE_OK);
    query = reader->start_query("SELECT n FROM data", {}, error, true, needs_writer); assert(query);
    reader.reset(); // The owned query retains the exact native connection.
    assert(query->poll(Query::Wait::Yield, error) == Query::Progress::Complete);
    rows = query->take_rows(error); assert(rows && rows->size() == 1);
    query.reset();
    std::filesystem::remove(path);
}

static void test_native_close_outcomes() {
    using namespace vj::engine::cpp;
    for (int mode = 0; mode != 3; ++mode) {
        NativeCloseFailure fixture;
        fixture.pause = mode == 2;
        SqliteCleanupQueue cleanup;
        SqliteError error;
        auto pool = SqlitePool::open(":memory:", 1, {}, cleanup, error); assert(pool);
        pool->begin_close(SqlitePool::OutcomeOwner::CloseTask);
        if (fixture.pause) {
            std::unique_lock lock(fixture.mutex);
            assert(fixture.changed.wait_for(lock, std::chrono::seconds(5), [&] { return fixture.entered; }));
            assert(!pool->status().closed);
            pool->abandon_close_observer();
            fixture.resume = true; fixture.changed.notify_all();
        }
        wait_native([&] { return pool->status().closed; });
        assert(pool->status().cleanup_error->code == SQLITE_BUSY);
        const auto results = pool->cleanup_results(); assert(results.size() == 1);
        assert(!results[0].checkpoint.attempted && results[0].rollback_code == SQLITE_OK);
        assert(results[0].native_close_code == SQLITE_BUSY && results[0].native_close_retry_code == SQLITE_OK);
        if (mode == 0) pool->acknowledge_cleanup_outcome();
        else pool->abandon_close_observer();
        pool.reset(); cleanup.stop();
        assert(fixture.closes == 2 && fixture.close_thread != std::this_thread::get_id());
        assert(cleanup.reserved() == 0);
        assert(cleanup.outcome().first_error == (mode == 0 ? 0 : SQLITE_BUSY));
        assert(cleanup.outcome().failed_records == (mode == 0 ? 0 : 1));
    }
}

static void test_persistent_journal(const std::filesystem::path& folder) {
    using namespace vj::engine::cpp;
    const auto path = folder / "persistent.sqlite";
    const auto journal = std::filesystem::path(path.string() + "-journal");
    SqliteError error;
    const SqliteStorageConfig config{SqliteStorageProfile::RollbackPersistFull, 1};
    auto writer = SqliteConnection::open(path.string(), config, error); assert(writer);
    const auto& storage = writer->effective_storage();
    assert(storage.profile == config.profile && storage.journal_mode == "persist");
    assert(storage.synchronous == 2 && storage.autocheckpoint_pages == 0 && !storage.ephemeral);
    assert(writer->execute("CREATE TABLE saved(n INTEGER UNIQUE)", {}, error) == 0);
    assert(writer->execute("INSERT INTO saved VALUES(0)", {}, error) == 1);
    assert(std::filesystem::exists(journal));
#if !defined(_WIN32)
    struct stat original{};
    assert(stat(journal.c_str(), &original) == 0);
#endif
    for (int n = 1; n <= 20; ++n) {
        assert(writer->execute("UPDATE saved SET n=n+1", {}, error) == 1);
        std::array<char, 8> header{};
        std::ifstream file(journal, std::ios::binary);
        assert(file.read(header.data(), header.size()));
        for (char byte : header) assert(byte == 0);
#if !defined(_WIN32)
        struct stat current{};
        assert(stat(journal.c_str(), &current) == 0);
        assert(current.st_dev == original.st_dev && current.st_ino == original.st_ino);
#endif
    }
    auto reader = SqliteConnection::open(path.string(), config, error); assert(reader);
    assert(reader->control(SqliteTransactionControl::Begin, error));
    assert(std::get<std::int64_t>(reader->query("SELECT n FROM saved", {}, error)->at(0).at(0)) == 20);
    assert(!writer->execute("UPDATE saved SET n=999", {}, error) && (error.code & 0xff) == 5);
    assert(reader->control(SqliteTransactionControl::Rollback, error));
    assert(writer->execute("UPDATE saved SET n=21", {}, error) == 1);
    assert(std::get<std::int64_t>(reader->query("SELECT n FROM saved", {}, error)->at(0).at(0)) == 21);
    assert(!writer->execute("PRAGMA journal_mode=OFF", {}, error));
    assert(!writer->execute("ATTACH DATABASE ':memory:' AS extra", {}, error));
    assert(writer->control(SqliteTransactionControl::Begin, error));
    assert(writer->execute("UPDATE saved SET n=999", {}, error) == 1);
    assert(writer->close(error));
    assert(reader->close(error));
    writer = SqliteConnection::open(path.string(), config, error); assert(writer);
    assert(std::get<std::int64_t>(writer->query("SELECT n FROM saved", {}, error)->at(0).at(0)) == 21);
    assert(writer->close(error));
    // A normal DELETE connection may remove the retained journal. A subsequent
    // PERSIST owner must reopen it correctly instead of retaining a stale fd.
    writer = SqliteConnection::open(path.string(), {SqliteStorageProfile::RollbackFull, 1}, error);
    assert(writer && writer->execute("UPDATE saved SET n=22", {}, error) == 1);
    assert(!std::filesystem::exists(journal) && writer->close(error));
    writer = SqliteConnection::open(path.string(), config, error); assert(writer);
    assert(writer->execute("UPDATE saved SET n=23", {}, error) == 1);
    assert(std::filesystem::exists(journal) && writer->close(error));
    auto memory = SqliteConnection::open(":memory:", config, error); assert(memory);
    assert(memory->effective_storage().ephemeral && memory->effective_storage().journal_mode == "memory");
    assert(memory->close(error));
}

static void test_pool(const std::filesystem::path& path) {
    vj::engine::cpp::SqliteCleanupQueue cleanup;
    using namespace vj::engine::cpp;
    SqliteError error;
    assert(!SqlitePool::open(":memory:", 2, {SqliteStorageProfile::RollbackFull, 100}, cleanup, error));
    assert(!SqlitePool::open(":memory:", 0, {SqliteStorageProfile::RollbackFull, 100}, cleanup, error));
    assert(!SqlitePool::open(":memory:", 65, {SqliteStorageProfile::RollbackFull, 100}, cleanup, error));
    auto memory = SqlitePool::open(":memory:", 1, {SqliteStorageProfile::RollbackFull, 100}, cleanup, error); assert(memory);
    const auto memory_storage = memory->effective_storage();
    assert(memory_storage.size() == 1 && memory_storage[0].ephemeral);
    assert(memory_storage[0].journal_mode == "memory" && memory_storage[0].synchronous == 2);
    auto first = memory->try_acquire(error); assert(first);
    assert(!memory->try_acquire(error) && error.code == 5);
    assert(first->execute("CREATE TABLE data(n INTEGER UNIQUE)", {}, error) == 0);
    assert(first->control(SqliteTransactionControl::Begin, error));
    assert(first->execute("INSERT INTO data VALUES(42)", {}, error) == 1);
    const auto rollback_receipt = first->retirement_receipt();
    assert(!rollback_receipt.ready());
    without_cpp_allocation([&] { first.reset(); });
    wait_native([&] { return rollback_receipt.ready(); });
    assert(memory->status().available == 1);
    first = memory->try_acquire(error); assert(first);
    assert(rollback_receipt.ready());
    assert(!first->retirement_receipt().ready());
    assert(std::get<std::int64_t>(first->query("SELECT COUNT(*) FROM data", {}, error)->at(0).at(0)) == 0);
    assert(first->control(SqliteTransactionControl::Begin, error));
    assert(first->execute("INSERT INTO data VALUES(42)", {}, error) == 1);
    assert(first->control(SqliteTransactionControl::Commit, error));
    first.reset();
    wait_native([&] { return memory->status().available == 1; });
    first = memory->try_acquire(error); assert(first);
    assert(std::get<std::int64_t>(first->query("SELECT n FROM data", {}, error)->at(0).at(0)) == 42);
    assert(first->control(SqliteTransactionControl::Begin, error));
    assert(first->execute("INSERT INTO data VALUES(43)", {}, error) == 1);
    assert(!first->execute("INSERT OR ROLLBACK INTO data VALUES(42)", {}, error));
    without_cpp_allocation([&] { first.reset(); });
    wait_native([&] { return memory->status().available == 1; });
    first = memory->try_acquire(error); assert(first);
    assert(std::get<std::int64_t>(first->query("SELECT COUNT(*) FROM data", {}, error)->at(0).at(0)) == 1);
    without_cpp_allocation([&] { memory->begin_close(SqlitePool::OutcomeOwner::Registry); });
    assert(memory->status().closing && memory->status().leased == 1);
    assert(!memory->try_acquire(error));
    // Closing admission cannot invalidate an operation's outstanding lease.
    assert(first->query("SELECT 1", {}, error));
    without_cpp_allocation([&] { first.reset(); });
    wait_native([&] { return memory->status().closed; });
    const auto closed = memory->status();
    assert(closed.leased == 0 && closed.available == 0 && !closed.cleanup_error);
    memory->begin_close(SqlitePool::OutcomeOwner::Registry);

    auto pool = SqlitePool::open(path.string(), 4, {SqliteStorageProfile::RollbackFull, 1000}, cleanup, error); assert(pool);
    auto lease = pool->try_acquire(error); assert(lease);
    assert(lease->execute("CREATE TABLE counter(n INTEGER)", {}, error) == 0);
    assert(lease->execute("INSERT INTO counter VALUES(0)", {}, error) == 1);
    lease.reset();
    std::array<std::thread, 4> workers;
    for (auto& worker : workers) worker = std::thread([&] {
        SqliteError local;
        auto owned = pool->try_acquire(local); assert(owned);
        for (int i = 0; i < 100; ++i)
            assert(owned->execute("UPDATE counter SET n=n+1", {}, local) == 1);
    });
    for (auto& worker : workers) worker.join();
    assert(pool->status().leased == 0 && pool->status().available == 4);
    lease = pool->try_acquire(error); assert(lease);
    assert(std::get<std::int64_t>(lease->query("SELECT n FROM counter", {}, error)->at(0).at(0)) == 400);
    assert(lease->control(SqliteTransactionControl::Begin, error));
    assert(lease->execute("UPDATE counter SET n=999", {}, error) == 1);
    without_cpp_allocation([&] { pool.reset(); });
    // Shared state keeps the connection alive after its public pool owner dies.
    assert(std::get<std::int64_t>(lease->query("SELECT n FROM counter", {}, error)->at(0).at(0)) == 999);
    const auto close_receipt = lease->retirement_receipt();
    assert(!close_receipt.ready());
    without_cpp_allocation([&] { lease.reset(); });
    cleanup.stop();
    assert(close_receipt.ready());
    auto reopened = SqliteConnection::open(path.string(), {SqliteStorageProfile::RollbackFull, 100}, error); assert(reopened);
    assert(std::get<std::int64_t>(reopened->query("SELECT n FROM counter", {}, error)->at(0).at(0)) == 400);
}

static void test_reservation_ownership(const std::filesystem::path& folder) {
    using namespace vj::engine::cpp;
    SqliteCleanupQueue cleanup;
    SqliteError error;
    auto failed = SqlitePool::open(folder.string(),1,{SqliteStorageProfile::RollbackFull,100},cleanup,error);
    assert(!failed && error.code!=0);
    wait_native([&] { return cleanup.reserved()==0; });
    std::vector<std::unique_ptr<SqlitePool>> owners;
    for (unsigned i=0;i<64;++i) {
        auto pool=SqlitePool::open(":memory:",1,{SqliteStorageProfile::RollbackFull,100},cleanup,error);
        assert(pool);owners.push_back(std::move(pool));
    }
    const auto unused=folder/"unadmitted.sqlite";
    auto overflow=SqlitePool::open(unused.string(),1,{SqliteStorageProfile::RollbackFull,100},cleanup,error);
    assert(!overflow && error.code==5 && !std::filesystem::exists(unused));
    owners.clear();
    wait_native([&] { return cleanup.reserved()==0; });
    assert(cleanup.outcome().first_error==0);
}

static void test_compiled_statement_lifetime() {
    using namespace vj::engine::cpp;
    SqliteError error;
    auto db = SqliteConnection::open(":memory:", {SqliteStorageProfile::RollbackFull, 100}, error); assert(db);
    const auto read = [&](const SqliteValue& value) {
        std::array<SqliteValue, 1> parameter{value};
        return db->query("SELECT ?", parameter, error);
    };
    assert(std::get<std::int64_t>(read(std::int64_t{7})->at(0).at(0)) == 7);
    assert(!db->query("SELECT ?", {}, error) && error.code == 25);
    assert(std::get<std::string>(read(std::string("different"))->at(0).at(0)) == "different");
    assert(std::holds_alternative<std::monostate>(read(std::monostate{})->at(0).at(0)));
    assert(std::get<double>(read(2.5)->at(0).at(0)) == 2.5);

    assert(db->execute("CREATE TABLE changing(a INTEGER UNIQUE)", {}, error) == 0);
    const std::array<SqliteValue, 1> first{std::int64_t{1}}, second{std::int64_t{2}};
    assert(db->execute("INSERT INTO changing VALUES(?)", first, error) == 1);
    assert(!db->execute("INSERT INTO changing VALUES(?)", first, error));
    assert(db->execute("INSERT INTO changing VALUES(?)", second, error) == 1);
    auto original = db->query("SELECT * FROM changing ORDER BY a", {}, error);
    assert(original && original->size() == 2 && original->at(0).size() == 1);
    assert(db->execute("ALTER TABLE changing ADD COLUMN b TEXT DEFAULT 'new'", {}, error) == 0);
    auto changed = db->query("SELECT * FROM changing ORDER BY a", {}, error);
    assert(changed && changed->at(0).size() == 2);
    assert(std::get<std::string>(changed->at(0).at(1)) == "new");
    assert(db->execute("DROP TABLE changing", {}, error) == 0);
    assert(!db->query("SELECT * FROM changing ORDER BY a", {}, error));
    assert(db->execute("CREATE TABLE changing(a INTEGER, b TEXT)", {}, error) == 0);
    assert(db->execute("INSERT INTO changing VALUES(3,'fresh')", {}, error) == 1);
    changed = db->query("SELECT * FROM changing ORDER BY a", {}, error);
    assert(changed && std::get<std::int64_t>(changed->at(0).at(0)) == 3);
    assert(std::get<std::int64_t>(original->at(0).at(0)) == 1);

    // Idle eviction and oversized programs preserve ordinary query behavior.
    for (int i = 0; i < 130; ++i) {
        auto row = db->query("SELECT " + std::to_string(i), {}, error);
        assert(row && std::get<std::int64_t>(row->at(0).at(0)) == i);
    }
    assert(std::get<std::int64_t>(read(std::int64_t{99})->at(0).at(0)) == 99);
    const std::string oversized = "SELECT 5 /*" + std::string(2 * 1024 * 1024, 'x') + "*/";
    for (int i = 0; i < 2; ++i)
        assert(std::get<std::int64_t>(db->query(oversized, {}, error)->at(0).at(0)) == 5);
    without_cpp_allocation([&] { assert(db->close_code() == 0); });
    without_cpp_allocation([&] { db.reset(); });
}

static void test_checkpoint_write_failure(const std::filesystem::path& folder) {
#if defined(__APPLE__) && defined(__aarch64__)
    using namespace vj::engine::cpp;
    for (unsigned mode = 0; mode != 2; ++mode) {
        const auto filename = (folder / ("checkpointFault" + std::to_string(mode) + ".sqlite")).string();
        {
            CheckpointWriteFailure fixture;
            SqliteCleanupQueue cleanup;
            SqliteError error;
            auto pool = SqlitePool::open(filename, 1,
                {SqliteStorageProfile::WalFullLocal,100}, cleanup, error); assert(pool);
            const auto storage = pool->effective_storage();
            assert(storage.size() == 1 && storage[0].profile == SqliteStorageProfile::WalFullLocal);
            assert(storage[0].journal_mode == "wal" && storage[0].synchronous == 2 && storage[0].autocheckpoint_pages == 1000);
            auto lease = pool->try_acquire(error); assert(lease);
            assert(lease->execute("CREATE TABLE saved(n INTEGER)", {}, error) == 0);
            assert(lease->execute("INSERT INTO saved VALUES(42)", {}, error) == 1);
            lease.reset(); fixture.arm(filename.c_str());
            pool->begin_close(SqlitePool::OutcomeOwner::CloseTask);
            wait_native([&] { return pool->status().closed; });
            assert(pool->effective_storage().empty());
            assert(storage[0].journal_mode == "wal");
            const auto result = pool->cleanup_results(); assert(result.size() == 1);
            assert(pool->status().cleanup_error && pool->status().cleanup_error->code == SQLITE_IOERR_WRITE);
            assert(result[0].checkpoint.attempted && result[0].checkpoint.code == SQLITE_IOERR_WRITE);
            assert(result[0].rollback_code == SQLITE_OK && result[0].native_close_code == SQLITE_OK);
            assert(result[0].native_close_retry_code == SQLITE_OK);
            assert(fixture.failures == 1 && fixture.classification_failures == 0);
            assert(fixture.failure_thread != std::this_thread::get_id());
            if (mode == 0) pool->acknowledge_cleanup_outcome();
            else { pool->abandon_close_observer(); pool->abandon_close_observer(); }
            pool.reset(); cleanup.stop();
            assert(cleanup.reserved() == 0);
            assert(cleanup.outcome().first_error == (mode ? SQLITE_IOERR_WRITE : SQLITE_OK));
            assert(cleanup.outcome().failed_records == mode);
        }
        SqliteError error;
        auto reopened = SqliteConnection::open(filename,
            {SqliteStorageProfile::WalFullLocal,100}, error); assert(reopened);
        auto rows = reopened->query("SELECT n FROM saved", {}, error);
        assert(rows && rows->size() == 1 && std::get<std::int64_t>(rows->at(0).at(0)) == 42);
        // SQLite's direct integrity interface is trusted test verification;
        // request SQL still cannot execute PRAGMA.
        assert(reopened->close(error)); reopened.reset();
        sqlite3* raw = nullptr;
        assert(sqlite3_open(filename.c_str(), &raw) == SQLITE_OK);
        sqlite3_stmt* integrity = nullptr;
        assert(sqlite3_prepare_v2(raw, "PRAGMA integrity_check", -1, &integrity, nullptr) == SQLITE_OK);
        assert(sqlite3_step(integrity) == SQLITE_ROW);
        assert(std::string_view(reinterpret_cast<const char*>(sqlite3_column_text(integrity,0))) == "ok");
        assert(sqlite3_step(integrity) == SQLITE_DONE && sqlite3_finalize(integrity) == SQLITE_OK);
        assert(sqlite3_close(raw) == SQLITE_OK);
    }
#else
    (void)folder;
#endif
}

static void test_pool_close_checkpoint(const std::filesystem::path& folder) {
#if defined(__APPLE__) && defined(__aarch64__)
    using namespace vj::engine::cpp;
    SqliteCleanupQueue cleanup;
    SqliteError error;
    const auto filename = (folder / "poolWal.sqlite").string();
    auto pool = SqlitePool::open(filename, 1, {SqliteStorageProfile::WalFullLocal,100}, cleanup, error); assert(pool);
    auto lease = pool->try_acquire(error); assert(lease);
    assert(lease->execute("CREATE TABLE saved(n INTEGER)", {}, error) == 0);
    assert(lease->execute("INSERT INTO saved VALUES(7)", {}, error) == 1);
    auto reader = SqliteConnection::open(filename, {SqliteStorageProfile::WalFullLocal,100}, error); assert(reader);
    assert(reader->control(SqliteTransactionControl::Begin, error));
    assert(std::get<std::int64_t>(reader->query("SELECT COUNT(*) FROM saved", {}, error)->at(0).at(0)) == 1);
    assert(lease->execute("INSERT INTO saved VALUES(8)", {}, error) == 1);
    lease.reset();
    pool->begin_close(SqlitePool::OutcomeOwner::CloseTask);
    wait_native([&] { return pool->status().closed; });
    assert(!pool->status().cleanup_error);
    const auto result = pool->cleanup_results(); assert(result.size() == 1);
    assert(result[0].checkpoint.attempted && result[0].checkpoint.code == SQLITE_OK);
    assert(result[0].checkpoint.log_frames > result[0].checkpoint.checkpointed_frames);
    assert(result[0].checkpoint.checkpointed_frames >= 0 && result[0].checkpoint.pending());
    assert(result[0].rollback_code == SQLITE_OK && result[0].native_close_code == SQLITE_OK);
    pool->acknowledge_cleanup_outcome(); pool.reset(); cleanup.stop();
    // Closing one capability does not invalidate an independent read snapshot.
    assert(std::get<std::int64_t>(reader->query("SELECT COUNT(*) FROM saved", {}, error)->at(0).at(0)) == 1);
    assert(reader->control(SqliteTransactionControl::Rollback, error));
    assert(std::get<std::int64_t>(reader->query("SELECT COUNT(*) FROM saved", {}, error)->at(0).at(0)) == 2);
    assert(reader->close(error)); reader.reset();
    auto reopened = SqliteConnection::open(filename, {SqliteStorageProfile::WalFullLocal,100}, error); assert(reopened);
    const auto rows = reopened->query("SELECT n FROM saved ORDER BY n", {}, error); assert(rows && rows->size() == 2);
    assert(std::get<std::int64_t>(rows->at(0).at(0)) == 7 && std::get<std::int64_t>(rows->at(1).at(0)) == 8);
    assert(reopened->close(error));
    SqliteCleanupQueue complete_cleanup;
    auto complete = SqlitePool::open((folder / "completeWal.sqlite").string(), 1,
        {SqliteStorageProfile::WalFullLocal,100}, complete_cleanup, error); assert(complete);
    auto writer = complete->try_acquire(error); assert(writer);
    assert(writer->execute("CREATE TABLE saved(n INTEGER)", {}, error) == 0);
    assert(writer->execute("INSERT INTO saved VALUES(42)", {}, error) == 1);
    writer.reset(); complete->begin_close(SqlitePool::OutcomeOwner::CloseTask);
    wait_native([&] { return complete->status().closed; });
    const auto finished = complete->cleanup_results(); assert(finished.size() == 1);
    assert(!complete->status().cleanup_error && finished[0].checkpoint.attempted);
    assert(finished[0].checkpoint.code == SQLITE_OK && finished[0].checkpoint.log_frames > 0);
    assert(finished[0].checkpoint.log_frames == finished[0].checkpoint.checkpointed_frames);
    assert(!finished[0].checkpoint.pending() && finished[0].native_close_code == SQLITE_OK);
    complete->acknowledge_cleanup_outcome(); complete.reset(); complete_cleanup.stop();
    reopened = SqliteConnection::open((folder / "completeWal.sqlite").string(),
        {SqliteStorageProfile::WalFullLocal,100}, error); assert(reopened);
    assert(std::get<std::int64_t>(reopened->query("SELECT n FROM saved", {}, error)->at(0).at(0)) == 42);
    assert(reopened->close(error));
#else
    (void)folder;
#endif
}

int main() {
    test_owned_query_resume();
    test_busy_failure_boundary();
    test_native_close_outcomes();
    test_compiled_statement_lifetime();
    using namespace vj::engine::cpp;
    SqliteError error;
    auto db = SqliteConnection::open(":memory:", {SqliteStorageProfile::RollbackFull, 100}, error); assert(db);
    assert(db->effective_storage().ephemeral);
    assert(db->effective_storage().journal_mode == "memory");
    assert(db->effective_storage().synchronous == 2);
    assert(db->effective_storage().autocheckpoint_pages == 0);
    assert(!db->execute("ATTACH DATABASE ':memory:' AS other", {}, error) && error.code == 23);
    assert(!db->execute("DETACH DATABASE other", {}, error) && error.code == 23);
    assert(db->execute("CREATE TABLE data (id INTEGER PRIMARY KEY, text TEXT, number INTEGER UNIQUE)", {}, error) == 0);
    const std::array<SqliteValue,2> params{std::string("a\0b",3), std::numeric_limits<std::int64_t>::max()};
    assert(db->execute("INSERT INTO data(text,number) VALUES (?,?)", params, error) == 1);
    auto rows = db->query("SELECT text,number,NULL,1.25 FROM data; -- comment", {}, error);
    assert(rows && rows->size()==1 && (*rows)[0].size()==4);
    assert(std::get<std::string>((*rows)[0][0])==std::string("a\0b",3));
    assert(std::get<std::int64_t>((*rows)[0][1])==std::numeric_limits<std::int64_t>::max());
    assert(std::holds_alternative<std::monostate>((*rows)[0][2]));
    assert(std::get<double>((*rows)[0][3])==1.25);
    assert(!db->execute("INSERT INTO data(text,number) VALUES (?,?)", params, error));
    assert(error.code != 0);
    assert(!db->query("SELECT ?", {}, error));
    assert(!db->execute("DELETE FROM data; SELECT 1", {}, error));
    assert(!db->execute("DELETE FROM data; invalid", {}, error));
    assert(!db->query("SELECT 1; PRAGMA foreign_keys=OFF", {}, error));
    assert(!db->query("PRAGMA foreign_keys=OFF; SELECT 1", {}, error));
    assert(!db->query("PRAGMA foreign_keys=OFF", {}, error));
    assert(db->query("SELECT 1; /* trailing ; comment */ -- final comment", {}, error));
    assert(db->execute("CREATE TRIGGER counter_trigger AFTER INSERT ON data BEGIN SELECT 1; SELECT 2; END", {}, error)==0);
    assert(!db->execute("DELETE FROM data RETURNING id", {}, error));
    assert(std::get<std::int64_t>(db->query("SELECT COUNT(*) FROM data", {}, error)->at(0).at(0))==1);
    assert(db->query("SELECT 1", {}, error));
    assert(!db->query(std::string("SELECT 1\0; DELETE FROM data",26), {}, error));
    assert(db->query("SELECT 1", {}, error));
    assert(!db->query("SELECT x'00ff'", {}, error));
    assert(!db->query("-- empty", {}, error));
    for(const char* control:{"BEGIN","COMMIT","ROLLBACK","SAVEPOINT nested"})
        assert(!db->execute(control,{},error));
    assert(!db->transaction_active());
    assert(db->control(SqliteTransactionControl::Begin, error));
    assert(db->execute("DELETE FROM data", {}, error)==1);
    assert(db->control(SqliteTransactionControl::Rollback, error));
    assert(std::get<std::int64_t>(db->query("SELECT COUNT(*) FROM data", {}, error)->at(0).at(0))==1);
    assert(db->control(SqliteTransactionControl::Begin, error));
    assert(db->execute("DELETE FROM data", {}, error)==1);
    assert(db->control(SqliteTransactionControl::Commit, error));
    std::array<SqliteValue,1> boolean{true};
    assert(std::get<std::int64_t>(db->query("SELECT ?",boolean,error)->at(0).at(0))==1);
    auto returned = db->query("INSERT INTO data(text,number) VALUES ('returning',42) RETURNING number",{},error);
    assert(returned && std::get<std::int64_t>(returned->at(0).at(0))==42);
    assert(db->execute("CREATE TABLE counter (n INTEGER)", {}, error)==0);
    assert(db->execute("INSERT INTO counter VALUES(0)", {}, error)==1);
    std::array<std::thread,4> workers;
    for(auto& worker: workers) worker=std::thread([&] {
        SqliteError local; for(int i=0;i<100;++i) assert(db->execute("UPDATE counter SET n=n+1",{},local)==1);
    });
    for(auto& worker: workers) worker.join();
    assert(std::get<std::int64_t>(db->query("SELECT n FROM counter",{},error)->at(0).at(0))==400);
    assert(db->close(error)); assert(db->close(error));
    without_cpp_allocation([&] {
        assert(db->rollback_if_active_code() == 21);
        assert(db->close_code() == 0);
    });
    assert(!db->query("SELECT 1",{},error));
    assert(std::get<std::string>((*rows)[0][0])==std::string("a\0b",3));
    assert(!SqliteConnection::open(std::string("bad\0path",8),{SqliteStorageProfile::RollbackFull, 0},error));
    assert(!SqliteConnection::open(":memory:",{SqliteStorageProfile::RollbackFull, -1},error));
    // Closing a live transaction must roll it back in the real database file.
    std::filesystem::path folder;
    std::random_device random;
    do { folder = std::filesystem::temp_directory_path() / ("vj-sqlite-test-"+std::to_string(random())); }
    while (!std::filesystem::create_directory(folder));
    struct Cleanup { std::filesystem::path path; ~Cleanup(){ std::error_code ignored; std::filesystem::remove_all(path,ignored); } } cleanup{folder};
    test_reservation_ownership(folder);
    test_pool(folder / "pool.sqlite");
    test_persistent_journal(folder);
    test_pool_close_checkpoint(folder);
    test_checkpoint_write_failure(folder);
    auto isolated = SqliteConnection::open(":memory:", {SqliteStorageProfile::RollbackFull,100}, error);
    assert(isolated);
    const std::array<SqliteValue,1> destination{(folder/"forbidden.sqlite").string()};
    assert(!isolated->execute("ATTACH DATABASE ? AS extra", destination, error));
    assert(!std::filesystem::exists(folder/"forbidden.sqlite"));
    assert(!isolated->execute("VACUUM INTO ?", destination, error));
    assert(!std::filesystem::exists(folder/"forbidden.sqlite"));
    assert(isolated->close(error));
    assert(!SqliteConnection::open(folder.string(), {SqliteStorageProfile::WalFullLocal,100}, error));
    assert(!SqliteConnection::open(":memory:", {SqliteStorageProfile::WalFullLocal,100}, error));
    assert(!SqliteConnection::open(":memory:", {static_cast<SqliteStorageProfile>(99),100}, error));
    auto wal = SqliteConnection::open((folder/"wal.sqlite").string(),
        {SqliteStorageProfile::WalFullLocal,100}, error);
#if defined(__APPLE__) && defined(__aarch64__)
    assert(wal);
    assert(wal->effective_storage().journal_mode == "wal");
    assert(wal->effective_storage().synchronous == 2);
    assert(wal->effective_storage().autocheckpoint_pages == 1000);
    assert(!wal->effective_storage().ephemeral && !wal->effective_storage().filename.empty());
    assert(wal->execute("CREATE TABLE saved(n INTEGER)",{},error)==0);
    assert(wal->execute("INSERT INTO saved VALUES(7)",{},error)==1);
    auto independent = SqliteConnection::open((folder/"wal.sqlite").string(),
        {SqliteStorageProfile::WalFullLocal,100}, error); assert(independent);
    assert(independent->control(SqliteTransactionControl::Begin,error));
    assert(std::get<std::int64_t>(independent->query("SELECT COUNT(*) FROM saved",{},error)->at(0).at(0))==1);
    assert(wal->execute("INSERT INTO saved VALUES(8)",{},error)==1);
    assert(std::get<std::int64_t>(independent->query("SELECT COUNT(*) FROM saved",{},error)->at(0).at(0))==1);
    assert(independent->control(SqliteTransactionControl::Commit,error));
    assert(std::get<std::int64_t>(independent->query("SELECT COUNT(*) FROM saved",{},error)->at(0).at(0))==2);
    assert(independent->close(error));
    assert(wal->close(error));
    wal = SqliteConnection::open((folder/"wal.sqlite").string(),
        {SqliteStorageProfile::WalFullLocal,100}, error); assert(wal);
    auto persisted = wal->query("SELECT n FROM saved ORDER BY n",{},error);
    assert(persisted && persisted->size()==2 && persisted->at(0).size()==1 && persisted->at(1).size()==1);
    assert(std::get<std::int64_t>(persisted->at(0).at(0))==7);
    assert(std::get<std::int64_t>(persisted->at(1).at(0))==8);
    assert(wal->close(error));
#else
    assert(!wal && error.code == 14);
#endif
    auto disk = SqliteConnection::open((folder/"rollback.sqlite").string(),{SqliteStorageProfile::RollbackFull, 100},error); assert(disk);
    assert(disk->effective_storage().journal_mode == "delete");
    assert(disk->effective_storage().synchronous == 2);
    assert(disk->effective_storage().autocheckpoint_pages == 0);
    assert(disk->execute("CREATE TABLE saved(n INTEGER)",{},error)==0);
    assert(disk->control(SqliteTransactionControl::Begin, error));
    assert(disk->execute("INSERT INTO saved VALUES(1)",{},error)==1);
    assert(disk->close(error));
    disk = SqliteConnection::open((folder/"rollback.sqlite").string(),{SqliteStorageProfile::RollbackFull, 100},error); assert(disk);
    assert(std::get<std::int64_t>(disk->query("SELECT COUNT(*) FROM saved",{},error)->at(0).at(0))==0);
    assert(disk->close(error));
}
