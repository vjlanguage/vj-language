#pragma once
/**
 * @file logging_view.hpp
 * @brief C++20 read-only views over public logging records.
 */

#include "vj/logging.hpp"

#include <cstdint>
#include <functional>
#include <string_view>
#include <type_traits>
#include <utility>

namespace vj {

enum class LogLevel : int {
    Trace = VJ_LOG_TRACE,
    Debug = VJ_LOG_DEBUG,
    Info = VJ_LOG_INFO,
    Warn = VJ_LOG_WARN,
    Error = VJ_LOG_ERROR,
    Fatal = VJ_LOG_FATAL,
    Off = VJ_LOG_OFF,
};

class LogRecordView {
   public:
    explicit LogRecordView(const VjLogRecord* record) noexcept : record_(record) {}

    [[nodiscard]] explicit operator bool() const noexcept { return record_ != nullptr; }
    [[nodiscard]] LogLevel level() const noexcept {
        return record_ ? static_cast<LogLevel>(record_->level) : LogLevel::Off;
    }
    [[nodiscard]] std::string_view logger_name() const noexcept {
        return record_ && record_->logger_name ? std::string_view(record_->logger_name)
                                               : std::string_view{};
    }
    [[nodiscard]] std::string_view message() const noexcept {
        return record_ && record_->message ? std::string_view(record_->message)
                                           : std::string_view{};
    }
    [[nodiscard]] std::string_view file() const noexcept {
        return record_ && record_->file ? std::string_view(record_->file)
                                        : std::string_view{};
    }
    [[nodiscard]] int line() const noexcept { return record_ ? record_->line : 0; }
    [[nodiscard]] uint64_t thread_id() const noexcept { return record_ ? record_->thread_id : 0; }
    [[nodiscard]] const VjLogRecord* raw() const noexcept { return record_; }

   private:
    const VjLogRecord* record_;
};

/** Non-owning typed adapter for a callback-backed log handler. */
class LogHandlerCallback {
   public:
    using Function = std::function<void(LogRecordView)>;

    explicit LogHandlerCallback(Function function) : function_(std::move(function)) {}

    [[nodiscard]] VjLogHandlerFunc* c_function() const noexcept { return &bridge; }
    [[nodiscard]] void* user_data() const noexcept { return const_cast<LogHandlerCallback*>(this); }
    [[nodiscard]] explicit operator bool() const noexcept { return static_cast<bool>(function_); }

   private:
    static void bridge(VjLogHandler* handler, const VjLogRecord* record) {
        auto* callback = static_cast<LogHandlerCallback*>(handler->user_data);
        callback->function_(LogRecordView(record));
    }

    Function function_;
};

/** Non-owning typed adapter for a custom log formatter. */
class LogFormatterCallback {
   public:
    using Function = std::function<int(LogRecordView, char*, size_t)>;

    explicit LogFormatterCallback(Function function) : function_(std::move(function)) {}

    [[nodiscard]] VjLogFormatterFunc* c_function() const noexcept { return &bridge; }
    [[nodiscard]] void* user_data() const noexcept {
        return const_cast<LogFormatterCallback*>(this);
    }
    [[nodiscard]] explicit operator bool() const noexcept { return static_cast<bool>(function_); }

   private:
    static int bridge(const VjLogRecord* record, char* buffer, size_t size) {
        auto* callback = static_cast<LogFormatterCallback*>(record->context);
        return callback->function_(LogRecordView(record), buffer, size);
    }

    Function function_;
};

/** Move-only owner for a standalone log handler. */
class LogHandlerGuard final {
   public:
    explicit LogHandlerGuard(VjLogHandler* handler = nullptr) noexcept : handler_(handler) {}
    ~LogHandlerGuard() noexcept { reset(); }

    LogHandlerGuard(const LogHandlerGuard&) = delete;
    LogHandlerGuard& operator=(const LogHandlerGuard&) = delete;
    LogHandlerGuard(LogHandlerGuard&& other) noexcept : handler_(other.release()) {}
    LogHandlerGuard& operator=(LogHandlerGuard&& other) noexcept {
        if (this != &other) {
            reset(other.release());
        }
        return *this;
    }

    [[nodiscard]] VjLogHandler* raw() const noexcept { return handler_; }
    [[nodiscard]] VjLogHandler* release() noexcept {
        VjLogHandler* result = handler_;
        handler_ = nullptr;
        return result;
    }
    void reset(VjLogHandler* handler = nullptr) noexcept {
        if (handler_) vj_log_handler_free(handler_);
        handler_ = handler;
    }

   private:
    VjLogHandler* handler_;
};

/** Move-only owner for a standalone log formatter. */
class LogFormatterGuard final {
   public:
    explicit LogFormatterGuard(VjLogFormatter* formatter = nullptr) noexcept
        : formatter_(formatter) {}
    ~LogFormatterGuard() noexcept { reset(); }

    LogFormatterGuard(const LogFormatterGuard&) = delete;
    LogFormatterGuard& operator=(const LogFormatterGuard&) = delete;
    LogFormatterGuard(LogFormatterGuard&& other) noexcept : formatter_(other.release()) {}
    LogFormatterGuard& operator=(LogFormatterGuard&& other) noexcept {
        if (this != &other) {
            reset(other.release());
        }
        return *this;
    }

    [[nodiscard]] VjLogFormatter* raw() const noexcept { return formatter_; }
    [[nodiscard]] VjLogFormatter* release() noexcept {
        VjLogFormatter* result = formatter_;
        formatter_ = nullptr;
        return result;
    }
    void reset(VjLogFormatter* formatter = nullptr) noexcept {
        if (formatter_) vj_log_formatter_free(formatter_);
        formatter_ = formatter;
    }

   private:
    VjLogFormatter* formatter_;
};

/** Move-only owner for a logger instance. */
class LoggerGuard final {
   public:
    explicit LoggerGuard(VjLogger* logger = nullptr) noexcept : logger_(logger) {}
    ~LoggerGuard() noexcept { reset(); }

    LoggerGuard(const LoggerGuard&) = delete;
    LoggerGuard& operator=(const LoggerGuard&) = delete;
    LoggerGuard(LoggerGuard&& other) noexcept : logger_(other.release()) {}
    LoggerGuard& operator=(LoggerGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] VjLogger* raw() const noexcept { return logger_; }
    [[nodiscard]] VjLogger* release() noexcept {
        VjLogger* result = logger_;
        logger_ = nullptr;
        return result;
    }
    void reset(VjLogger* logger = nullptr) noexcept {
        if (logger_) vj_logger_free(logger_);
        logger_ = logger;
    }

   private:
    VjLogger* logger_;
};

static_assert(!std::is_copy_constructible_v<LogHandlerGuard>);
static_assert(std::is_move_constructible_v<LogHandlerGuard>);
static_assert(!std::is_copy_constructible_v<LogFormatterGuard>);
static_assert(std::is_move_constructible_v<LogFormatterGuard>);
static_assert(!std::is_copy_constructible_v<LoggerGuard>);
static_assert(std::is_move_constructible_v<LoggerGuard>);

}  // namespace vj
