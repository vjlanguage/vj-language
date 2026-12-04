#include "vj/sqlite_connection.hpp"
#include "vj/utf8_scalars.hpp"
#include "sqlite3.h"
#include "sqlite_cost_profile.hpp"
#include <climits>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <cstring>
#if defined(__APPLE__) && defined(__aarch64__)
#include <sys/mount.h>
#include <sys/stat.h>
#endif
#include <mutex>
#include <list>
#include <unordered_map>
#include <type_traits>

namespace vj::engine::cpp {
namespace {
struct Finalize {
    SqliteCostProfile* profile = nullptr;
    void operator()(sqlite3_stmt* p) const noexcept {
        if (p) {
            SqliteCostProfile::Scope cost(profile, SqliteCostProfile::Phase::Finalize);
            sqlite3_finalize(p);
        }
    }
};
using Statement = std::unique_ptr<sqlite3_stmt, Finalize>;
bool fail(SqliteError& error, int code, std::string_view message) {
    error.code = code; error.message = message; return false;
}
bool sqlite_fail(sqlite3* db, SqliteError& error, int code) {
    return fail(error, code, db ? sqlite3_errmsg(db) : sqlite3_errstr(code));
}
bool next_sql_keyword(std::string_view sql, std::size_t& index, std::string_view& keyword) {
    for (;;) {
        while (index < sql.size() && static_cast<unsigned char>(sql[index]) <= ' ')
            ++index;
        if (sql.substr(index, 2) == "--") {
            const auto newline = sql.find('\n', index + 2);
            if (newline == std::string_view::npos) return false;
            index = newline + 1;
            continue;
        }
        if (sql.substr(index, 2) == "/*") {
            const auto end = sql.find("*/", index + 2);
            if (end == std::string_view::npos) return false;
            index = end + 2;
            continue;
        }
        break;
    }
    const auto start = index;
    while (index < sql.size()) {
        const auto byte = static_cast<unsigned char>(sql[index]);
        if (!((byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z'))) break;
        ++index;
    }
    if (index == start) return false;
    keyword = sql.substr(start, index - start);
    return true;
}
bool equals_sql_keyword(std::string_view actual, std::string_view expected) {
    if (actual.size() != expected.size()) return false;
    for (std::size_t index = 0; index < actual.size(); ++index) {
        auto left = static_cast<unsigned char>(actual[index]);
        auto right = static_cast<unsigned char>(expected[index]);
        if (left >= 'a' && left <= 'z') left -= 'a' - 'A';
        if (right >= 'a' && right <= 'z') right -= 'a' - 'A';
        if (left != right) return false;
    }
    return true;
}
bool is_alter_table_statement(std::string_view sql) {
    std::size_t index = 0;
    std::string_view verb;
    std::string_view object;
    return next_sql_keyword(sql, index, verb) && equals_sql_keyword(verb, "ALTER") &&
        next_sql_keyword(sql, index, object) && equals_sql_keyword(object, "TABLE");
}
class ScopedBool final {
public:
    ScopedBool(bool& target, bool value) noexcept : target_(target), previous_(target) {
        target_ = value;
    }
    ~ScopedBool() noexcept { target_ = previous_; }
    ScopedBool(const ScopedBool&) = delete;
    ScopedBool& operator=(const ScopedBool&) = delete;
private:
    bool& target_;
    bool previous_;
};
// Setup runs before the request authorizer. Each statement is fully consumed
// and finalized before the connection can be published.
bool setup_scalar(sqlite3* db, const char* sql, std::string& text, int& number,
    SqliteError& error) {
    sqlite3_stmt* raw = nullptr;
    int rc = sqlite3_prepare_v2(db, sql, -1, &raw, nullptr);
    Statement statement(raw);
    if (rc != SQLITE_OK) return sqlite_fail(db, error, rc);
    rc = sqlite3_step(raw);
    if (rc != SQLITE_ROW || sqlite3_column_count(raw) != 1)
        return fail(error, rc == SQLITE_ROW || rc == SQLITE_DONE ? SQLITE_ERROR : rc,
            "SQLite storage setup did not return one value");
    const auto* value = sqlite3_column_text(raw, 0);
    if (!value) return sqlite_fail(db, error, SQLITE_NOMEM);
    text.assign(reinterpret_cast<const char*>(value), sqlite3_column_bytes(raw, 0));
    number = sqlite3_column_int(raw, 0);
    rc = sqlite3_step(raw);
    return rc == SQLITE_DONE || sqlite_fail(db, error, rc);
}
struct StorageIdentity {
#if defined(__APPLE__) && defined(__aarch64__)
    dev_t device{};
    ino_t inode{};
#endif
};
bool qualified_local_storage(sqlite3* db, StorageIdentity& identity, SqliteError& error) {
#if defined(__APPLE__) && defined(__aarch64__)
    sqlite3_vfs* vfs = nullptr;
    const int rc = sqlite3_file_control(db, "main", SQLITE_FCNTL_VFS_POINTER, &vfs);
    if (rc != SQLITE_OK) return sqlite_fail(db, error, rc);
    if (!vfs || !vfs->zName || std::strcmp(vfs->zName, "unix") != 0)
        return fail(error, SQLITE_CANTOPEN, "WAL requires the qualified native Unix VFS");
    const char* path = sqlite3_db_filename(db, "main");
    struct stat file{};
    struct statfs filesystem{};
    if (!path || !*path || stat(path, &file) != 0 || statfs(path, &filesystem) != 0 ||
        !S_ISREG(file.st_mode) || !(filesystem.f_flags & MNT_LOCAL) ||
        std::strcmp(filesystem.f_fstypename, "apfs") != 0)
        return fail(error, SQLITE_CANTOPEN, "WAL requires a qualified local APFS database file");
    identity = {file.st_dev, file.st_ino};
    return true;
#else
    (void)db; (void)identity;
    return fail(error, SQLITE_CANTOPEN, "Local WAL storage is not qualified on this platform");
#endif
}
bool configure_storage(sqlite3* db, bool memory, SqliteStorageConfig config,
    SqliteEffectiveStorage& effective, SqliteError& error) {
    effective.ephemeral = memory;
    effective.profile = config.profile;
    if (const char* path = sqlite3_db_filename(db, "main")) effective.filename = path;
    const auto* policy = sqlite_storage_policy(config.profile);
    if (!policy) return fail(error, SQLITE_MISUSE, "Invalid SQLite storage profile");
    StorageIdentity before{};
    if (policy->requires_local_storage && !qualified_local_storage(db, before, error)) return false;
    std::string value;
    int number = 0;
    if (!setup_scalar(db, memory ? "PRAGMA journal_mode" : policy->setup_sql, value, number, error)) return false;
    const std::string_view expected = memory ? "memory" : policy->journal_mode;
    if (value != expected) return fail(error, SQLITE_ERROR, "SQLite refused the requested journal mode");
    effective.journal_mode = value;
    int rc = sqlite3_exec(db, "PRAGMA foreign_keys=ON", nullptr, nullptr, nullptr);
    if (rc != SQLITE_OK) return sqlite_fail(db, error, rc);
    if (!setup_scalar(db, "PRAGMA foreign_keys", value, number, error)) return false;
    if (number != 1) return fail(error, SQLITE_ERROR, "SQLite refused foreign-key enforcement");
    if (!memory) {
        if (!setup_scalar(db, "PRAGMA locking_mode=NORMAL", value, number, error)) return false;
        if (value != "normal") return fail(error, SQLITE_ERROR, "SQLite refused normal connection locking");
    }
    rc = sqlite3_exec(db, "PRAGMA synchronous=FULL", nullptr, nullptr, nullptr);
    if (rc != SQLITE_OK) return sqlite_fail(db, error, rc);
    if (!setup_scalar(db, "PRAGMA synchronous", value, number, error)) return false;
    if (number != 2) return fail(error, SQLITE_ERROR, "SQLite refused FULL synchronization");
    effective.synchronous = number;
    rc = sqlite3_wal_autocheckpoint(db, policy->autocheckpoint_pages);
    if (rc != SQLITE_OK) return sqlite_fail(db, error, rc);
    if (!setup_scalar(db, "PRAGMA wal_autocheckpoint", value, number, error)) return false;
    if (number != policy->autocheckpoint_pages) return fail(error, SQLITE_ERROR, "SQLite autocheckpoint verification failed");
    effective.autocheckpoint_pages = number;
    if (policy->requires_local_storage) {
        StorageIdentity after{};
        if (!qualified_local_storage(db, after, error)) return false;
#if defined(__APPLE__) && defined(__aarch64__)
        if (before.device != after.device || before.inode != after.inode)
            return fail(error, SQLITE_CANTOPEN, "SQLite storage identity changed during setup");
#endif
    }
    return true;
}

Statement compile(sqlite3* db, std::string_view sql,
    SqliteError& error, SqliteCostProfile* profile) {
    if (!db) { fail(error, SQLITE_MISUSE, "Database connection is closed"); return {}; }
    if (sql.empty() || sql.find('\0') != sql.npos || sql.size() > INT_MAX) {
        fail(error, SQLITE_MISUSE, "SQL must be nonempty, NUL-free, and within SQLite length limits"); return {};
    }
    sqlite3_stmt* raw = nullptr; const char* tail = nullptr;
    int code;
    {
        SqliteCostProfile::Scope cost(profile, SqliteCostProfile::Phase::Prepare);
        code = sqlite3_prepare_v2(db, sql.data(), static_cast<int>(sql.size()), &raw, &tail);
    }
    Statement statement(raw, Finalize{profile});
    if (code != SQLITE_OK) {
        sqlite_fail(db, error, code); error.phase = SqliteFailurePhase::Prepare; return {};
    }
    if (!statement) { fail(error, SQLITE_MISUSE, "SQL contains no statement"); return {}; }
    const char* end = sql.data() + sql.size();
    while (tail < end) {
        const char c = *tail;
        if (c==' ' || c=='\t' || c=='\r' || c=='\n' || c=='\f' || c=='\v' || c==';') { ++tail; continue; }
        if (end-tail >= 2 && tail[0]=='-' && tail[1]=='-') {
            tail += 2; while (tail < end && *tail!='\n') ++tail; continue;
        }
        if (end-tail >= 2 && tail[0]=='/' && tail[1]=='*') {
            tail += 2;
            while (end-tail >= 2 && !(tail[0]=='*' && tail[1]=='/')) ++tail;
            if (end-tail < 2) tail=end; else tail+=2;
            continue;
        }
        fail(error, SQLITE_MISUSE, "Only one SQL statement is accepted"); return {};
    }
    return statement;
}
bool bind(sqlite3* db, sqlite3_stmt* statement, std::span<const SqliteValue> parameters,
    SqliteError& error, SqliteCostProfile* profile) {
    if (parameters.size() != static_cast<std::size_t>(sqlite3_bind_parameter_count(statement))) {
        fail(error, SQLITE_RANGE, "SQL parameter count does not match supplied values"); return false;
    }
    SqliteCostProfile::Scope binding_cost(profile, SqliteCostProfile::Phase::Bind);
    for (std::size_t i=0; i<parameters.size(); ++i) {
        bool non_finite_float = false;
        const int rc = std::visit([&](const auto& value) -> int {
            using T = std::decay_t<decltype(value)>; const int index = static_cast<int>(i+1);
            if constexpr (std::is_same_v<T, std::monostate>) return sqlite3_bind_null(statement, index);
            else if constexpr (std::is_same_v<T, bool>) return sqlite3_bind_int(statement, index, value);
            else if constexpr (std::is_same_v<T, std::int64_t>) return sqlite3_bind_int64(statement, index, value);
            else if constexpr (std::is_same_v<T, double>) {
                if (!std::isfinite(value)) { non_finite_float = true; return SQLITE_MISMATCH; }
                return sqlite3_bind_double(statement, index, value);
            }
            else return sqlite3_bind_text64(statement, index, value.data(), value.size(), SQLITE_TRANSIENT, SQLITE_UTF8);
        }, parameters[i]);
        if (rc != SQLITE_OK) {
            if (non_finite_float)
                fail(error, SQLITE_MISMATCH, "SQLite parameters cannot contain non-finite floats");
            else sqlite_fail(db, error, rc);
            return false;
        }
    }
    return true;
}
}
// Only idle, reset, unbound programs reside in this owner. The connection
// mutex serializes borrowing and return; a lease cannot escape an operation.
class CompiledStatements final {
    struct Entry { std::string sql; Statement statement; std::size_t charge = 0; };
    using Entries = std::list<Entry>;
public:
    class Lease final {
    public:
        Lease(CompiledStatements& owner, Statement statement, Entries::iterator entry)
            : owner_(owner), statement_(std::move(statement)), entry_(entry) {}
        ~Lease() noexcept { (void)release(); }
        Lease(const Lease&) = delete;
        Lease& operator=(const Lease&) = delete;
        Lease(Lease&& other) noexcept
            : owner_(other.owner_), statement_(std::move(other.statement_)), entry_(other.entry_) {
            other.entry_ = other.owner_.entries_.end();
        }
        [[nodiscard]] sqlite3_stmt* get() const noexcept { return statement_.get(); }
        explicit operator bool() const noexcept { return bool(statement_); }
        int release() noexcept {
            if (!statement_) return SQLITE_OK;
            owner_.profile_->observe_statement(statement_.get());
            int code;
            {
                SqliteCostProfile::Scope cost(owner_.profile_, SqliteCostProfile::Phase::Reset);
                code = sqlite3_reset(statement_.get());
                const int clear = sqlite3_clear_bindings(statement_.get());
                if (code == SQLITE_OK) code = clear;
            }
            if (entry_ != owner_.entries_.end()) {
                if (code == SQLITE_OK) {
                    const int bytes = sqlite3_stmt_status(statement_.get(), SQLITE_STMTSTATUS_MEMUSED, 0);
                    const auto charge = entry_->sql.size() + static_cast<std::size_t>(bytes > 0 ? bytes : 0);
                    if (charge <= byte_limit) {
                        entry_->statement = std::move(statement_);
                        entry_->charge = charge;
                        owner_.retained_bytes_ += charge;
                        owner_.trim();
                        entry_ = owner_.entries_.end();
                        return code;
                    }
                }
                owner_.erase(entry_);
                entry_ = owner_.entries_.end();
            }
            statement_.reset();
            return code;
        }
    private:
        CompiledStatements& owner_;
        Statement statement_;
        Entries::iterator entry_;
    };
    explicit CompiledStatements(SqliteCostProfile& profile) : profile_(&profile) {}
    [[nodiscard]] Lease acquire(sqlite3* db, std::string_view sql, SqliteError& error) {
        if (db && !entries_.empty()) {
            auto front = entries_.begin();
            if (front->sql == sql) return borrow(front);
            if (const auto found = index_.find(sql); found != index_.end()) {
                auto entry = found->second;
                entries_.splice(front, entries_, entry);
                return borrow(entry);
            }
        }
        // Only exactly matching, previously validated text can hit the cache.
        // The compiler validates new text before an entry is published.
        auto statement = compile(db, sql, error, profile_);
        if (!statement) return Lease(*this, std::move(statement), entries_.end());
        const int bytes = sqlite3_stmt_status(statement.get(), SQLITE_STMTSTATUS_MEMUSED, 0);
        const auto charge = sql.size() + static_cast<std::size_t>(bytes > 0 ? bytes : 0);
        if (charge > byte_limit) return Lease(*this, std::move(statement), entries_.end());
        // Reserve ownership before execution. A failed allocation destroys the
        // still-owned statement; no entry is published without its index.
        entries_.push_front(Entry{std::string(sql), Statement(nullptr, Finalize{profile_}), 0});
        try {
            index_.emplace(std::string_view(entries_.front().sql), entries_.begin());
        } catch (...) {
            entries_.pop_front();
            throw;
        }
        return Lease(*this, std::move(statement), entries_.begin());
    }
    void clear() noexcept {
        index_.clear();
        entries_.clear();
        retained_bytes_ = 0;
    }
private:
    Lease borrow(Entries::iterator entry) noexcept {
        retained_bytes_ -= entry->charge;
        entry->charge = 0;
        return Lease(*this, std::move(entry->statement), entry);
    }
    // Initial general-purpose idle budgets; workload qualification determines
    // their performance. Oversized SQL still executes with operation ownership.
    static constexpr std::size_t entry_limit = 64;
    static constexpr std::size_t byte_limit = 2 * 1024 * 1024;
    void erase(Entries::iterator entry) noexcept {
        retained_bytes_ -= entry->charge;
        index_.erase(std::string_view(entry->sql));
        entries_.erase(entry);
    }
    void trim() noexcept {
        while (entries_.size() > entry_limit || retained_bytes_ > byte_limit)
            erase(std::prev(entries_.end()));
    }
    SqliteCostProfile* profile_;
    Entries entries_;
    std::unordered_map<std::string_view, Entries::iterator> index_;
    std::size_t retained_bytes_ = 0;
};
struct SqliteConnection::Impl { sqlite3* db = nullptr; std::mutex mutex; bool trusted_control=false;
    bool allow_internal_quick_check=false;
    Query::Impl* active_query = nullptr;
    // Keep the implementation state aligned with the public storage contract.
    // The open path installs the caller's budget immediately; these values are
    // also used when a cancellable scope is entered before the next install.
    int busy_timeout_milliseconds = SqliteStorageConfig::default_busy_timeout_milliseconds;
    int active_busy_timeout_milliseconds = SqliteStorageConfig::default_busy_timeout_milliseconds;
    const std::atomic<bool>* cancellation_requested = nullptr;
    std::uint64_t busy_sleep_milliseconds = 0;
    static int cancellable_busy(void* raw,int previous_calls) noexcept {
        auto& owner=*static_cast<Impl*>(raw);
        if(previous_calls==0)owner.busy_sleep_milliseconds=0;
        if(owner.cancellation_requested->load(std::memory_order_relaxed) ||
            owner.active_busy_timeout_milliseconds<=0)return 0;
        const auto budget=static_cast<std::uint64_t>(owner.active_busy_timeout_milliseconds);
        if(owner.busy_sleep_milliseconds>=budget)return 0;
        const auto delay=static_cast<int>(std::min<std::uint64_t>(
            budget-owner.busy_sleep_milliseconds,1+std::min(previous_calls,9)));
        const int slept=sqlite3_sleep(delay);
        owner.busy_sleep_milliseconds+=static_cast<unsigned>(std::max(delay,slept));
        return !owner.cancellation_requested->load(std::memory_order_relaxed);
    }
    int install_busy_policy(int timeout) noexcept {
        active_busy_timeout_milliseconds=timeout;busy_sleep_milliseconds=0;
        if(cancellation_requested && timeout>0)
            return sqlite3_busy_handler(db,cancellable_busy,this);
        return sqlite3_busy_timeout(db,timeout);
    }
    SqliteCostProfile cost;
    SqliteEffectiveStorage storage;
    CompiledStatements statements{cost};
    ~Impl() {
        SqliteCostProfile::Scope closing(&cost, SqliteCostProfile::Phase::Close);
        statements.clear();
        if (db) sqlite3_close_v2(db);
    }
};
SqliteConnection::SqliteConnection(std::shared_ptr<Impl> impl) : impl_(std::move(impl)) {}
SqliteConnection::~SqliteConnection() = default;

std::unique_ptr<SqliteRevisionObserver> SqliteRevisionObserver::open(std::string_view filename) {
    if (filename.empty() || filename == ":memory:" || filename.find('\0') != filename.npos)
        return {};
    const std::string path(filename);
    auto observer = std::unique_ptr<SqliteRevisionObserver>(new SqliteRevisionObserver);
    if (sqlite3_open_v2(path.c_str(), &observer->connection_,
            SQLITE_OPEN_READONLY | SQLITE_OPEN_NOMUTEX, nullptr) != SQLITE_OK ||
        sqlite3_prepare_v2(observer->connection_, "PRAGMA main.data_version", -1,
            &observer->statement_, nullptr) != SQLITE_OK)
        return {};
    return observer;
}

SqliteRevisionObserver::~SqliteRevisionObserver() {
    sqlite3_finalize(statement_);
    sqlite3_close(connection_);
}

std::optional<std::int64_t> SqliteRevisionObserver::read() noexcept {
    std::optional<std::int64_t> token;
    if (sqlite3_step(statement_) == SQLITE_ROW)
        token = sqlite3_column_int64(statement_, 0);
    if (sqlite3_reset(statement_) != SQLITE_OK)
        return std::nullopt;
    return token;
}

SqliteConnection::CancellationScope::CancellationScope(SqliteConnection& connection,
    const std::atomic<bool>* requested) {
    if (!requested) return;
    owner_ = connection.impl_;
    std::lock_guard lock(owner_->mutex);
    if (!owner_->db) { owner_.reset(); return; }
    if(owner_->cancellation_requested)throw std::logic_error("SQLite cancellation scope is already active");
    owner_->cancellation_requested=requested;
    if(owner_->install_busy_policy(owner_->busy_timeout_milliseconds)!=SQLITE_OK)std::terminate();
    sqlite3_progress_handler(owner_->db, 1000, [](void* context) {
        return static_cast<const std::atomic<bool>*>(context)->load(std::memory_order_relaxed) ? 1 : 0;
    }, const_cast<std::atomic<bool>*>(requested));
}
SqliteConnection::CancellationScope::~CancellationScope() {
    if (!owner_) return;
    std::lock_guard lock(owner_->mutex);
    if(owner_->db){
        sqlite3_progress_handler(owner_->db,0,nullptr,nullptr);
        owner_->cancellation_requested=nullptr;
        if(owner_->install_busy_policy(owner_->busy_timeout_milliseconds)!=SQLITE_OK)std::terminate();
    }
}

bool SqliteConnection::rollback_if_active(SqliteError& error) {
    error = {};
    const int code = rollback_if_active_code();
    return code == SQLITE_OK || fail(error, code, sqlite3_errstr(code));
}
int SqliteConnection::rollback_if_active_code() noexcept {
    std::lock_guard lock(impl_->mutex);
    if (!impl_->db) return SQLITE_MISUSE;
    if (impl_->active_query) return SQLITE_BUSY;
    if (sqlite3_get_autocommit(impl_->db)) return SQLITE_OK;
    impl_->trusted_control=true;
    const int code = sqlite3_exec(impl_->db, "ROLLBACK", nullptr, nullptr, nullptr);
    impl_->trusted_control=false;
    if (code != SQLITE_OK) return code;
    return sqlite3_get_autocommit(impl_->db) ? SQLITE_OK : SQLITE_ERROR;
}
std::unique_ptr<SqliteConnection> SqliteConnection::open(std::string_view filename,
    SqliteStorageConfig storage, SqliteError& error, const std::atomic<bool>* cancellation) {
    error = {};
    const bool memory = filename == ":memory:";
    if (filename.empty() || filename.find('\0') != filename.npos || storage.busy_timeout_milliseconds < 0 ||
        !sqlite_storage_policy(storage.profile) ||
        (memory && storage.profile == SqliteStorageProfile::WalFullLocal)) {
        fail(error, SQLITE_MISUSE, "Invalid SQLite filename, storage profile or busy timeout"); return {};
    }
    auto impl = std::make_shared<Impl>(); const std::string path(filename);
    impl->busy_timeout_milliseconds = storage.busy_timeout_milliseconds;
    const int rc = sqlite3_open_v2(path.c_str(), &impl->db,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_NOMUTEX, nullptr);
    if (rc != SQLITE_OK) { sqlite_fail(impl->db, error, rc); return {}; }
    int setup = sqlite3_extended_result_codes(impl->db, 1);
    impl->cancellation_requested = cancellation;
    if (setup == SQLITE_OK) setup = impl->install_busy_policy(storage.busy_timeout_milliseconds);
    if (setup != SQLITE_OK) { sqlite_fail(impl->db, error, setup); return {}; }
    if (!configure_storage(impl->db, memory, storage, impl->storage, error)) return {};
    if (cancellation) {
        impl->cancellation_requested = nullptr;
        setup = impl->install_busy_policy(storage.busy_timeout_milliseconds);
        if (setup != SQLITE_OK) { sqlite_fail(impl->db, error, setup); return {}; }
    }
    // Request SQL cannot change configuration or open another database file.
    setup = sqlite3_set_authorizer(impl->db, [](void* context, int action,
        const char* first, const char* second, const char*, const char*) -> int {
        const auto& owner = *static_cast<Impl*>(context);
        const bool read_only_check = owner.allow_internal_quick_check &&
            action == SQLITE_PRAGMA && first && second &&
            equals_sql_keyword(first, "quick_check");
        if ((action == SQLITE_PRAGMA && !read_only_check) || action==SQLITE_SAVEPOINT ||
            action==SQLITE_ATTACH || action==SQLITE_DETACH)
            return SQLITE_DENY;
        if(action==SQLITE_TRANSACTION && !static_cast<Impl*>(context)->trusted_control)return SQLITE_DENY;
        return SQLITE_OK;
    }, impl.get());
    if (setup != SQLITE_OK) { sqlite_fail(impl->db, error, setup); return {}; }
    return std::unique_ptr<SqliteConnection>(new SqliteConnection(std::move(impl)));
}
const SqliteEffectiveStorage& SqliteConnection::effective_storage() const noexcept {
    return impl_->storage;
}
int SqliteConnection::busy_timeout_milliseconds() const noexcept {
    return impl_->busy_timeout_milliseconds;
}

struct SqliteConnection::Query::Impl final : Query {
    // Owner comes first so statement destruction cannot outlive its cache owner.
    std::shared_ptr<SqliteConnection::Impl> owner;
    CompiledStatements::Lease statement;
    SqliteRows rows;
    enum class State { Ready, Complete, Failed, Consumed } state = State::Ready;
    bool read_only = false, owns_borrow = true;
    Impl(std::shared_ptr<SqliteConnection::Impl> connection, CompiledStatements::Lease borrowed) noexcept
        : owner(std::move(connection)), statement(std::move(borrowed)),
          read_only(sqlite3_stmt_readonly(statement.get()) != 0) {
        owner->active_query = this;
    }
    ~Impl() override {
        if (owns_borrow) {
            std::lock_guard lock(owner->mutex);
            release_locked();
        }
    }
};
SqliteConnection::Query::Query() = default;
SqliteConnection::Query::~Query() = default;
void SqliteConnection::Query::release_locked() noexcept {
    auto& query = static_cast<Impl&>(*this);
    if (!query.owns_borrow) return;
    if (query.owner->active_query != &query) std::terminate();
    (void)query.statement.release();
    query.owner->active_query = nullptr;
    query.owns_borrow = false;
}
SqliteConnection::Query::Progress SqliteConnection::Query::poll_locked(Wait wait, SqliteError& error) {
    auto& query = static_cast<Impl&>(*this);
    error = {};
    if (query.state == Impl::State::Complete) return Progress::Complete;
    if (query.state != Impl::State::Ready) {
        fail(error, SQLITE_MISUSE, "SQLite query is already terminal"); return Progress::Failed;
    }
    auto& owner = *query.owner;
    const bool yielding = wait == Wait::Yield && query.read_only && query.rows.empty() &&
        sqlite3_get_autocommit(owner.db);
    // Restore the configured native waiting policy before releasing the mutex.
    struct BusyPolicy {
        SqliteConnection::Impl& owner;
        bool changed;
        ~BusyPolicy() {
            if(changed && owner.install_busy_policy(owner.busy_timeout_milliseconds)!=SQLITE_OK)std::terminate();
        }
    } policy{owner,yielding};
    if(yielding && owner.install_busy_policy(0)!=SQLITE_OK)std::terminate();
    const auto rejected = [&] {
        query.state = Impl::State::Failed; release_locked(); return Progress::Failed;
    };
    for (;;) {
        int code;
        {
            SqliteCostProfile::Scope step_cost(&owner.cost, SqliteCostProfile::Phase::Step);
            code = sqlite3_step(query.statement.get());
        }
        if (code == SQLITE_BUSY && yielding && query.rows.empty() && sqlite3_get_autocommit(owner.db)) {
            sqlite_fail(owner.db, error, code); error.phase = SqliteFailurePhase::Step;
            return Progress::Busy;
        }
        if (code == SQLITE_DONE) {
            const int cleanup = query.statement.release();
            if (cleanup != SQLITE_OK) {
                sqlite_fail(owner.db, error, cleanup); error.phase = SqliteFailurePhase::Release;
                return rejected();
            }
            query.state = Impl::State::Complete;
            release_locked(); return Progress::Complete;
        }
        if (code != SQLITE_ROW) {
            sqlite_fail(owner.db, error, code); error.phase = SqliteFailurePhase::Step;
            return rejected();
        }
        SqliteCostProfile::Scope decode_cost(&owner.cost, SqliteCostProfile::Phase::Decode);
        std::vector<SqliteValue> row;
        const int columns = sqlite3_column_count(query.statement.get()); row.reserve(columns);
        for (int i=0; i<columns; ++i) {
            switch (sqlite3_column_type(query.statement.get(), i)) {
                case SQLITE_NULL: row.emplace_back(std::monostate{}); break;
                case SQLITE_INTEGER: row.emplace_back(static_cast<std::int64_t>(sqlite3_column_int64(query.statement.get(), i))); break;
                case SQLITE_FLOAT: row.emplace_back(sqlite3_column_double(query.statement.get(), i)); break;
                case SQLITE_TEXT: {
                    const auto* text = sqlite3_column_text(query.statement.get(), i);
                    const int length = sqlite3_column_bytes(query.statement.get(), i);
                    if (!text) { sqlite_fail(owner.db, error, SQLITE_NOMEM); return rejected(); }
                    const std::string_view value(reinterpret_cast<const char*>(text), static_cast<std::size_t>(length));
                    if (!valid_utf8(value)) {
                        fail(error, SQLITE_MISMATCH, "SQLite TEXT result is not valid UTF-8");
                        return rejected();
                    }
                    row.emplace_back(std::string(value)); break;
                }
                default: fail(error, SQLITE_MISMATCH, "SQLite BLOB has no public SqlValue alternative"); return rejected();
            }
        }
        query.rows.push_back(std::move(row));
        // Once rows exist, keep the original native wait/failure behavior.
        // A later BUSY cannot replay a partially decoded result.
        if (policy.changed) {
            if (owner.install_busy_policy(owner.busy_timeout_milliseconds) != SQLITE_OK)
                std::terminate();
            policy.changed = false;
        }
    }
}
SqliteConnection::Query::Progress SqliteConnection::Query::poll(Wait wait, SqliteError& error) {
    auto& query = static_cast<Impl&>(*this);
    std::lock_guard lock(query.owner->mutex);
    SqliteCostProfile::Scope cost(&query.owner->cost, SqliteCostProfile::Phase::Query);
    try { return poll_locked(wait, error); }
    catch (...) {
        query.state = Impl::State::Failed;
        release_locked();
        throw;
    }
}
std::optional<SqliteRows> SqliteConnection::Query::take_rows_locked(SqliteError& error) {
    auto& query = static_cast<Impl&>(*this);
    error = {};
    if (query.state != Impl::State::Complete) {
        fail(error, SQLITE_MISUSE, "SQLite query result is not available"); return std::nullopt;
    }
    query.state = Impl::State::Consumed;
    return std::move(query.rows);
}
std::optional<SqliteRows> SqliteConnection::Query::take_rows(SqliteError& error) {
    auto& query = static_cast<Impl&>(*this);
    std::lock_guard lock(query.owner->mutex);
    return take_rows_locked(error);
}
std::unique_ptr<SqliteConnection::Query> SqliteConnection::start_query_locked(std::string_view sql,
    std::span<const SqliteValue> parameters, SqliteError& error, bool writer_authorized, bool& needs_writer) {
    needs_writer = false; error = {};
    if (impl_->active_query) {
        fail(error, SQLITE_MISUSE, "SQLite connection has an owned query"); return {};
    }
    auto statement = [&] {
        ScopedBool internal_validation(impl_->allow_internal_quick_check, false);
        return impl_->statements.acquire(impl_->db, sql, error);
    }();
    if (!statement) return {};
    if (!bind(impl_->db, statement.get(), parameters, error, &impl_->cost)) {
        error.phase = SqliteFailurePhase::Bind; return {};
    }
    if (!writer_authorized && !sqlite3_stmt_readonly(statement.get())) {
        const int cleanup = statement.release();
        if (cleanup != SQLITE_OK) {
            sqlite_fail(impl_->db, error, cleanup); error.phase = SqliteFailurePhase::Release;
        } else needs_writer = true;
        return {};
    }
    // Allocation precedes the noexcept constructor that takes ownership
    // of the live statement and installs the connection's active borrow.
    return std::make_unique<Query::Impl>(impl_, std::move(statement));
}
std::unique_ptr<SqliteConnection::Query> SqliteConnection::start_query(std::string_view sql,
    std::span<const SqliteValue> parameters, SqliteError& error, bool writer_authorized, bool& needs_writer) {
    std::lock_guard lock(impl_->mutex);
    SqliteCostProfile::Scope cost(&impl_->cost, SqliteCostProfile::Phase::Query);
    return start_query_locked(sql, parameters, error, writer_authorized, needs_writer);
}
std::optional<SqliteRows> SqliteConnection::query(std::string_view sql,
    std::span<const SqliteValue> parameters, SqliteError& error) {
    bool needs_writer = false;
    return query_with_admission(sql, parameters, error, true, needs_writer);
}
std::optional<SqliteRows> SqliteConnection::query_with_admission(std::string_view sql,
    std::span<const SqliteValue> parameters, SqliteError& error, bool writer_authorized, bool& needs_writer) {
    std::lock_guard lock(impl_->mutex);
    SqliteCostProfile::Scope cost(&impl_->cost, SqliteCostProfile::Phase::Query);
    auto query = start_query_locked(sql, parameters, error, writer_authorized, needs_writer);
    if (!query) return std::nullopt;
    struct Discard {
        Query& query;
        ~Discard() { query.release_locked(); }
    } discard{*query};
    if (query->poll_locked(Query::Wait::Native, error) != Query::Progress::Complete) return std::nullopt;
    return query->take_rows_locked(error);
}
std::optional<std::int64_t> SqliteConnection::execute(std::string_view sql,
    std::span<const SqliteValue> parameters, SqliteError& error) {
    std::lock_guard lock(impl_->mutex); error = {};
    SqliteCostProfile::Scope total_cost(&impl_->cost, SqliteCostProfile::Phase::Execute);
    if (impl_->active_query) { fail(error, SQLITE_MISUSE, "SQLite connection has an owned query"); return std::nullopt; }
    auto statement = [&] {
        ScopedBool internal_validation(
            impl_->allow_internal_quick_check, is_alter_table_statement(sql));
        return impl_->statements.acquire(impl_->db, sql, error);
    }();
    if (!statement) return std::nullopt;
    if (!bind(impl_->db, statement.get(), parameters, error, &impl_->cost)) {
        error.phase = SqliteFailurePhase::Bind; return std::nullopt;
    }
    // SQLite exposes ALTER TABLE CHECK validation as an internal result
    // expression; it produces no application rows when stepped. Other
    // result-producing statements, especially DML RETURNING, belong to query.
    if (sqlite3_column_count(statement.get()) != 0 && !is_alter_table_statement(sql)) {
        fail(error, SQLITE_MISUSE, "Row-producing SQL requires query"); return std::nullopt;
    }
    const auto before = sqlite3_total_changes64(impl_->db);
    int rc;
    {
        SqliteCostProfile::Scope step_cost(&impl_->cost, SqliteCostProfile::Phase::Step);
        rc = sqlite3_step(statement.get());
    }
    if (rc != SQLITE_DONE) {
        sqlite_fail(impl_->db, error, rc); error.phase = SqliteFailurePhase::Step; return std::nullopt;
    }
    // changes64 is stale after DDL/transaction commands. Total changes detects
    // that case; the direct count excludes rows changed by triggers.
    const auto changed = sqlite3_total_changes64(impl_->db) == before ? 0 : sqlite3_changes64(impl_->db);
    const int cleanup = statement.release();
    if (cleanup != SQLITE_OK) {
        sqlite_fail(impl_->db, error, cleanup); error.phase = SqliteFailurePhase::Release; return std::nullopt;
    }
    return changed;
}
bool SqliteConnection::control(SqliteTransactionControl operation, SqliteError& error) {
    std::lock_guard lock(impl_->mutex);error={};
    if(!impl_->db)return fail(error,SQLITE_MISUSE,"Database connection is closed");
    if (impl_->active_query) return fail(error, SQLITE_MISUSE, "SQLite connection has an owned query");
    const bool active=!sqlite3_get_autocommit(impl_->db);
    const bool begin = operation==SqliteTransactionControl::Begin || operation==SqliteTransactionControl::BeginImmediate;
    if(begin==active)
        return fail(error,SQLITE_MISUSE,"SQLite transaction state mismatch");
    const char* sql=nullptr;
    if(!begin && operation!=SqliteTransactionControl::Commit &&
        operation!=SqliteTransactionControl::Rollback)return fail(error,SQLITE_MISUSE,"Invalid SQLite transaction control");
    switch(operation) {
    case SqliteTransactionControl::Begin:sql="BEGIN";break;
    case SqliteTransactionControl::BeginImmediate:sql="BEGIN IMMEDIATE";break;
    case SqliteTransactionControl::Commit:sql="COMMIT";break;
    case SqliteTransactionControl::Rollback:sql="ROLLBACK";break;
    }
    impl_->trusted_control=true;
    const int code=sqlite3_exec(impl_->db,sql,nullptr,nullptr,nullptr);
    impl_->trusted_control=false;
    if (code == SQLITE_OK) return true;
    sqlite_fail(impl_->db, error, code); error.phase = SqliteFailurePhase::Control;
    return false;
}
bool SqliteConnection::transaction_active() {
    std::lock_guard lock(impl_->mutex);
    return impl_->db && !sqlite3_get_autocommit(impl_->db);
}
SqliteCheckpointResult SqliteConnection::passive_checkpoint() noexcept {
    std::lock_guard lock(impl_->mutex);
    SqliteCheckpointResult result;
    if (!impl_->db || impl_->storage.profile != SqliteStorageProfile::WalFullLocal) return result;
    if (impl_->active_query) { result.code = SQLITE_BUSY; return result; }
    SqliteCostProfile::Scope closing(&impl_->cost, SqliteCostProfile::Phase::Close);
    impl_->statements.clear();
    result.attempted = true;
    result.code = sqlite3_wal_checkpoint_v2(impl_->db, "main", SQLITE_CHECKPOINT_PASSIVE,
        &result.log_frames, &result.checkpointed_frames);
    return result;
}
bool SqliteConnection::close(SqliteError& error) {
    error = {};
    const int code = close_code();
    return code == SQLITE_OK || fail(error, code, sqlite3_errstr(code));
}
int SqliteConnection::close_code() noexcept {
    std::lock_guard lock(impl_->mutex);
    if (!impl_->db) return SQLITE_OK;
    if (impl_->active_query) return SQLITE_BUSY;
    SqliteCostProfile::Scope closing(&impl_->cost, SqliteCostProfile::Phase::Close);
    impl_->statements.clear();
    const int rc = sqlite3_close(impl_->db);
    if (rc != SQLITE_OK) return rc;
    impl_->db = nullptr; return SQLITE_OK;
}
}
