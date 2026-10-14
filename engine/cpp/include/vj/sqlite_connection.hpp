#ifndef VJ_CPP_SQLITE_CONNECTION_HPP
#define VJ_CPP_SQLITE_CONNECTION_HPP

#include "vj/sqlite_storage_policy.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace vj::engine::cpp {
using SqliteValue = std::variant<std::monostate, bool, std::int64_t, double, std::string>;
using SqliteRows = std::vector<std::vector<SqliteValue>>;
enum class SqliteTransactionControl { Begin, BeginImmediate, Commit, Rollback };
// The exact failing native boundary; unknown includes validation and owner errors.
enum class SqliteFailurePhase : unsigned { Unknown, Prepare, Bind, Step, Release, Control };
struct SqliteError {
    int code = 0;
    std::string message;
    SqliteFailurePhase phase = SqliteFailurePhase::Unknown;
};
struct SqliteStorageConfig {
    SqliteStorageProfile profile = SqliteStorageProfile::RollbackFull;
    int busy_timeout_milliseconds = 100;
};
struct SqliteEffectiveStorage {
    bool ephemeral = false;
    SqliteStorageProfile profile = SqliteStorageProfile::RollbackFull;
    std::string filename;
    std::string journal_mode;
    int synchronous = 0;
    int autocheckpoint_pages = 0;
};

struct SqliteCheckpointResult {
    bool attempted = false;
    int code = 0;
    int log_frames = -1;
    int checkpointed_frames = -1;
    bool pending() const noexcept {
        return attempted && ((code & 0xff) == 5 ||
            (code == 0 && log_frames > checkpointed_frames));
    }
};
struct SqliteCleanupResult {
    int rollback_code = 0;
    SqliteCheckpointResult checkpoint;
    int native_close_code = 0;
    int native_close_retry_code = 0;
};

// Connection methods serialize SQLite access. Results own every returned byte.
// Pool leases and source capability ownership belong to the database service.
class SqliteConnection final {
public:
    class Query final {
    public:
        enum class Wait { Native, Yield };
        enum class Progress { Complete, Busy, Failed };
        ~Query();
        Query(const Query&) = delete;
        Query& operator=(const Query&) = delete;
        // One executor at a time. No mutex or CPU clock scope spans a yield.
        Progress poll(Wait wait, SqliteError& error);
        std::optional<SqliteRows> take_rows(SqliteError& error);
    private:
        friend class SqliteConnection;
        struct Impl;
        Query();
        Progress poll_locked(Wait wait, SqliteError& error);
        void release_locked() noexcept;
        std::optional<SqliteRows> take_rows_locked(SqliteError& error);
        std::unique_ptr<Impl> impl_;
    };
    static std::unique_ptr<SqliteConnection> open(std::string_view filename,
        SqliteStorageConfig storage, SqliteError& error);
    ~SqliteConnection();
    SqliteConnection(const SqliteConnection&) = delete;
    SqliteConnection& operator=(const SqliteConnection&) = delete;
    std::optional<SqliteRows> query(std::string_view sql,
        std::span<const SqliteValue> parameters, SqliteError& error);
    // A writable statement without authority is prepared/validated but not stepped.
    // The caller resumes its detached recipe after asynchronous writer admission.
    std::optional<SqliteRows> query_with_admission(std::string_view sql,
        std::span<const SqliteValue> parameters, SqliteError& error,
        bool writer_authorized, bool& needs_writer);
    // Owns the exact statement and bindings until completion or native discard.
    // A live query keeps the native connection alive and rejects conflicting APIs.
    std::unique_ptr<Query> start_query(std::string_view sql,
        std::span<const SqliteValue> parameters, SqliteError& error,
        bool writer_authorized, bool& needs_writer);
    std::optional<std::int64_t> execute(std::string_view sql,
        std::span<const SqliteValue> parameters, SqliteError& error);
    bool control(SqliteTransactionControl operation, SqliteError& error);
    bool transaction_active();
    const SqliteEffectiveStorage& effective_storage() const noexcept;
    int busy_timeout_milliseconds() const noexcept;
    bool close(SqliteError& error);
    // Restore transaction isolation before a connection changes lease owners.
    bool rollback_if_active(SqliteError& error);
    // Cleanup owners retain codes without allocating C++ error strings.
    int rollback_if_active_code() noexcept;
    int close_code() noexcept;
    // Used by the cleanup owner after accepted operations and rollback retire.
    SqliteCheckpointResult passive_checkpoint() noexcept;
private:
    struct Impl;
    std::unique_ptr<Query> start_query_locked(std::string_view sql,
        std::span<const SqliteValue> parameters, SqliteError& error,
        bool writer_authorized, bool& needs_writer);
    explicit SqliteConnection(std::shared_ptr<Impl> impl);
    std::shared_ptr<Impl> impl_;
};
}
#endif
