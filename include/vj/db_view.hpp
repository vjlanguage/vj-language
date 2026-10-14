#pragma once

/**
 * @file db_view.hpp
 * @brief C++20 views and ownership contracts for the database ABI.
 */

#include "vj/db.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>
#include <utility>

namespace vj {

enum class DbType : int {
    sqlite = VJ_DB_SQLITE,
    postgres = VJ_DB_POSTGRES,
    mysql = VJ_DB_MYSQL,
    unknown = VJ_DB_UNKNOWN,
};

enum class DbValueType : int {
    null_value = VJ_DB_TYPE_NULL,
    integer = VJ_DB_TYPE_INT,
    floating = VJ_DB_TYPE_FLOAT,
    string = VJ_DB_TYPE_STRING,
    blob = VJ_DB_TYPE_BLOB,
    boolean = VJ_DB_TYPE_BOOL,
};

enum class DbIsolation : int {
    default_level = VJ_DB_ISOLATION_DEFAULT,
    read_uncommitted = VJ_DB_ISOLATION_READ_UNCOMMITTED,
    read_committed = VJ_DB_ISOLATION_READ_COMMITTED,
    repeatable_read = VJ_DB_ISOLATION_REPEATABLE_READ,
    serializable = VJ_DB_ISOLATION_SERIALIZABLE,
};

template <typename T, void (*Destroy)(T*)>
class DbHandleGuard {
   public:
    explicit DbHandleGuard(T* handle = nullptr) noexcept : handle_(handle) {}
    ~DbHandleGuard() noexcept { reset(); }

    DbHandleGuard(const DbHandleGuard&) = delete;
    DbHandleGuard& operator=(const DbHandleGuard&) = delete;
    DbHandleGuard(DbHandleGuard&& other) noexcept : handle_(other.release()) {}

    DbHandleGuard& operator=(DbHandleGuard&& other) noexcept {
        if (this != &other) {
            reset();
            handle_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return handle_ != nullptr; }
    [[nodiscard]] T* get() const noexcept { return handle_; }
    [[nodiscard]] T* release() noexcept { return std::exchange(handle_, nullptr); }

    void reset(T* handle = nullptr) noexcept {
        if (handle_ != nullptr) {
            Destroy(handle_);
        }
        handle_ = handle;
    }

   private:
    T* handle_;
};

class DbConnectionView {
   public:
    explicit DbConnectionView(const VjDbConnection* connection) noexcept : connection_(connection) {}
    [[nodiscard]] explicit operator bool() const noexcept { return connection_ != nullptr; }
    [[nodiscard]] const VjDbConnection* get() const noexcept { return connection_; }
    [[nodiscard]] bool connected() const noexcept {
        return connection_ && connection_->driver != nullptr;
    }
    [[nodiscard]] const char* error() const noexcept {
        return connection_ ? vj_db_error(const_cast<VjDbConnection*>(connection_)) : nullptr;
    }

   private:
    const VjDbConnection* connection_;
};

/** Read-only typed view over a parsed connection-info record. */
class DbConnectionInfoView final {
   public:
    explicit DbConnectionInfoView(const VjDbConnectionInfo* info) noexcept : info_(info) {}

    [[nodiscard]] explicit operator bool() const noexcept { return info_ != nullptr; }
    [[nodiscard]] DbType type() const noexcept {
        return info_ ? static_cast<DbType>(info_->type) : DbType::unknown;
    }
    [[nodiscard]] int port() const noexcept { return info_ ? info_->port : 0; }
    [[nodiscard]] std::string_view host() const noexcept { return text(info_ ? info_->host : nullptr); }
    [[nodiscard]] std::string_view database() const noexcept {
        return text(info_ ? info_->database : nullptr);
    }
    [[nodiscard]] std::string_view username() const noexcept {
        return text(info_ ? info_->username : nullptr);
    }
    [[nodiscard]] std::string_view options() const noexcept {
        return text(info_ ? info_->options : nullptr);
    }
    [[nodiscard]] const VjDbConnectionInfo* raw() const noexcept { return info_; }

   private:
    static std::string_view text(const char* value) noexcept {
        return value ? std::string_view(value) : std::string_view{};
    }

    const VjDbConnectionInfo* info_;
};

/** Typed read-only facade over the database driver dispatch table. */
class DbDriverView final {
   public:
    explicit DbDriverView(const VjDbDriver* driver) noexcept : driver_(driver) {}

    [[nodiscard]] explicit operator bool() const noexcept { return driver_ != nullptr; }
    [[nodiscard]] std::string_view name() const noexcept {
        return driver_ && driver_->name ? std::string_view(driver_->name) : std::string_view{};
    }
    [[nodiscard]] DbType type() const noexcept {
        return driver_ ? static_cast<DbType>(driver_->type) : DbType::unknown;
    }
    [[nodiscard]] bool ping(VjDbConnection* connection) const noexcept {
        return driver_ && driver_->ping && driver_->ping(connection);
    }
    [[nodiscard]] std::string_view error(VjDbConnection* connection) const noexcept {
        if (!driver_ || !driver_->error) return {};
        const char* value = driver_->error(connection);
        return value ? std::string_view(value) : std::string_view{};
    }
    [[nodiscard]] VjDbStatement* prepare(VjDbConnection* connection,
                                          const char* sql) const noexcept {
        return driver_ && driver_->prepare ? driver_->prepare(connection, sql) : nullptr;
    }
    [[nodiscard]] int64_t execute(VjDbStatement* statement) const noexcept {
        return driver_ && driver_->execute ? driver_->execute(statement) : -1;
    }
    [[nodiscard]] VjDbResult* query(VjDbStatement* statement) const noexcept {
        return driver_ && driver_->query ? driver_->query(statement) : nullptr;
    }
    [[nodiscard]] bool next(VjDbResult* result) const noexcept {
        return driver_ && driver_->next && driver_->next(result);
    }
    [[nodiscard]] DbValueType column_type(VjDbResult* result, int index) const noexcept {
        return driver_ && driver_->column_type
                   ? static_cast<DbValueType>(driver_->column_type(result, index))
                   : DbValueType::null_value;
    }
    [[nodiscard]] const VjDbDriver* raw() const noexcept { return driver_; }

   private:
    const VjDbDriver* driver_;
};

class DbResultView {
   public:
    explicit DbResultView(VjDbResult* result) noexcept : result_(result) {}
    [[nodiscard]] explicit operator bool() const noexcept { return result_ != nullptr; }
    [[nodiscard]] VjDbResult* get() const noexcept { return result_; }
    [[nodiscard]] int column_count() const noexcept {
        return result_ ? vj_db_column_count(result_) : 0;
    }
    [[nodiscard]] DbValueType column_type(int index) const noexcept {
        return result_ ? static_cast<DbValueType>(vj_db_column_type(result_, index))
                       : DbValueType::null_value;
    }
    [[nodiscard]] bool next() const noexcept { return result_ && vj_db_next(result_); }

   private:
    VjDbResult* result_;
};

class DbValueView {
   public:
    explicit DbValueView(const VjDbValue* value) noexcept : value_(value) {}
    [[nodiscard]] explicit operator bool() const noexcept { return value_ != nullptr; }
    [[nodiscard]] const VjDbValue* get() const noexcept { return value_; }
    [[nodiscard]] DbValueType type() const noexcept {
        return value_ ? static_cast<DbValueType>(value_->type) : DbValueType::null_value;
    }
    [[nodiscard]] int64_t integer() const noexcept { return value_ ? value_->int_val : 0; }
    [[nodiscard]] double floating() const noexcept { return value_ ? value_->float_val : 0.0; }
    [[nodiscard]] bool boolean() const noexcept { return value_ && value_->bool_val; }

   private:
    const VjDbValue* value_;
};

class DbValueGuard {
   public:
    explicit DbValueGuard(VjDbValue value = {}) noexcept : value_(value) {}
    ~DbValueGuard() noexcept { reset(); }

    DbValueGuard(const DbValueGuard&) = delete;
    DbValueGuard& operator=(const DbValueGuard&) = delete;
    DbValueGuard(DbValueGuard&& other) noexcept : value_(other.value_) { other.value_ = {}; }

    DbValueGuard& operator=(DbValueGuard&& other) noexcept {
        if (this != &other) {
            reset();
            value_ = other.value_;
            other.value_ = {};
        }
        return *this;
    }

    [[nodiscard]] DbValueView view() const noexcept { return DbValueView(&value_); }
    [[nodiscard]] VjDbValue* raw() noexcept { return &value_; }
    void reset(VjDbValue value = {}) noexcept {
        vj_db_value_free(&value_);
        value_ = value;
    }

   private:
    VjDbValue value_;
};

using DbConnectionGuard = DbHandleGuard<VjDbConnection, &vj_db_close>;
using DbStatementGuard = DbHandleGuard<VjDbStatement, &vj_db_statement_free>;
using DbResultGuard = DbHandleGuard<VjDbResult, &vj_db_result_free>;
using DbPoolGuard = DbHandleGuard<VjDbPool, &vj_db_pool_destroy>;
using DbConnectionInfoGuard = DbHandleGuard<VjDbConnectionInfo, &vj_db_connection_info_free>;

static_assert(!std::is_copy_constructible_v<DbConnectionGuard>);
static_assert(std::is_move_constructible_v<DbConnectionGuard>);
static_assert(!std::is_copy_constructible_v<DbStatementGuard>);
static_assert(!std::is_copy_constructible_v<DbResultGuard>);
static_assert(!std::is_copy_constructible_v<DbPoolGuard>);
static_assert(!std::is_copy_constructible_v<DbValueGuard>);
static_assert(std::is_move_constructible_v<DbValueGuard>);
static_assert(std::is_trivially_copyable_v<DbConnectionView>);
static_assert(std::is_trivially_copyable_v<DbResultView>);
static_assert(std::is_trivially_copyable_v<DbValueView>);
static_assert(std::is_trivially_copyable_v<DbConnectionInfoView>);
static_assert(std::is_trivially_copyable_v<DbDriverView>);

}  // namespace vj
