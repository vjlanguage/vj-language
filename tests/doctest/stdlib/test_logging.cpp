/**
 * @file test_logging.cpp
 * @brief Tests for VJ Logging Library
 */

#include <ctime>
#include <cstdint>
#include "doctest/doctest.h"
#include "vj/logging.hpp"

#include <cstring>
#include <cstdio>
#include <unistd.h>

// ============================================================================
// Logger Creation Tests
// ============================================================================

TEST_CASE("logger create") {
    VjLogger* logger = vj_logger_create("test");
    REQUIRE_MESSAGE((logger != nullptr), "Logger should be created");
    REQUIRE_MESSAGE((strcmp(vj_logger_get_name(logger), "test") == 0), "Name should match");
    
    vj_logger_free(logger);
}

TEST_CASE("logger default level") {
    VjLogger* logger = vj_logger_create("test");
    REQUIRE_MESSAGE((vj_logger_get_level(logger) == VJ_LOG_INFO), "Default level should be INFO");
    
    vj_logger_free(logger);
}

TEST_CASE("logger set level") {
    VjLogger* logger = vj_logger_create("test");
    
    vj_logger_set_level(logger, VJ_LOG_DEBUG);
    REQUIRE_MESSAGE((vj_logger_get_level(logger) == VJ_LOG_DEBUG), "Level should be DEBUG");
    
    vj_logger_set_level(logger, VJ_LOG_ERROR);
    REQUIRE_MESSAGE((vj_logger_get_level(logger) == VJ_LOG_ERROR), "Level should be ERROR");
    
    vj_logger_free(logger);
}

TEST_CASE("logger is enabled") {
    VjLogger* logger = vj_logger_create("test");
    vj_logger_set_level(logger, VJ_LOG_WARN);
    
    REQUIRE_MESSAGE((!vj_logger_is_enabled(logger, VJ_LOG_DEBUG)), "DEBUG should be disabled");
    REQUIRE_MESSAGE((!vj_logger_is_enabled(logger, VJ_LOG_INFO)), "INFO should be disabled");
    REQUIRE_MESSAGE((vj_logger_is_enabled(logger, VJ_LOG_WARN)), "WARN should be enabled");
    REQUIRE_MESSAGE((vj_logger_is_enabled(logger, VJ_LOG_ERROR)), "ERROR should be enabled");
    REQUIRE_MESSAGE((vj_logger_is_enabled(logger, VJ_LOG_FATAL)), "FATAL should be enabled");
    
    vj_logger_free(logger);
}

// ============================================================================
// Handler Tests
// ============================================================================

TEST_CASE("handler console") {
    VjLogHandler* handler = vj_log_handler_console(false);
    REQUIRE_MESSAGE((handler != nullptr), "Console handler should be created");
    REQUIRE_MESSAGE((strcmp(handler->name, "console") == 0), "Name should be console");
    
    vj_log_handler_free(handler);
}

TEST_CASE("handler console colors") {
    VjLogHandler* handler = vj_log_handler_console(true);
    REQUIRE_MESSAGE((handler != nullptr), "Console handler with colors should be created");
    
    vj_log_handler_free(handler);
}

TEST_CASE("handler file") {
    const char* filepath = "/tmp/test_vj_log.txt";
    
    VjLogHandler* handler = vj_log_handler_file(filepath, false);
    REQUIRE_MESSAGE((handler != nullptr), "File handler should be created");
    REQUIRE_MESSAGE((strcmp(handler->name, "file") == 0), "Name should be file");
    
    vj_log_handler_free(handler);
    
    // Verify file was created
    FILE* f = fopen(filepath, "r");
    REQUIRE_MESSAGE((f != nullptr), "Log file should exist");
    fclose(f);
    unlink(filepath);
    
}

TEST_CASE("handler rotating file") {
    const char* filepath = "/tmp/test_vj_rotating.log";
    
    VjLogHandler* handler = vj_log_handler_rotating_file(filepath, 1024, 3);
    REQUIRE_MESSAGE((handler != nullptr), "Rotating file handler should be created");
    
    vj_log_handler_free(handler);
    unlink(filepath);
    
}

TEST_CASE("handler null") {
    VjLogHandler* handler = vj_log_handler_null();
    REQUIRE_MESSAGE((handler != nullptr), "Null handler should be created");
    
    vj_log_handler_free(handler);
}

static int callback_count = 0;
static void test_callback(VjLogHandler* handler, const VjLogRecord* record) {
    (void)handler;
    (void)record;
    callback_count++;
}

TEST_CASE("handler callback") {
    callback_count = 0;
    
    VjLogHandler* handler = vj_log_handler_callback(test_callback, nullptr);
    REQUIRE_MESSAGE((handler != nullptr), "Callback handler should be created");
    
    // Simulate a call
    VjLogRecord record = {};
    record.level = VJ_LOG_INFO;
    record.message = "test";
    handler->handle(handler, &record);
    
    REQUIRE_MESSAGE((callback_count == 1), "Callback should be called once");
    
    vj_log_handler_free(handler);
}

TEST_CASE("handler set level") {
    VjLogHandler* handler = vj_log_handler_console(false);
    
    vj_log_handler_set_level(handler, VJ_LOG_ERROR);
    REQUIRE_MESSAGE((handler->level == VJ_LOG_ERROR), "Handler level should be ERROR");
    
    vj_log_handler_free(handler);
}

// ============================================================================
// Formatter Tests
// ============================================================================

TEST_CASE("formatter simple") {
    VjLogFormatter* fmt = vj_log_formatter_simple();
    REQUIRE_MESSAGE((fmt != nullptr), "Simple formatter should be created");
    REQUIRE_MESSAGE((fmt->format != nullptr), "Format function should be set");
    
    VjLogRecord record = {};
    record.level = VJ_LOG_INFO;
    record.message = "test message";
    
    char buffer[256];
    int const len = fmt->format(&record, buffer, sizeof(buffer));
    REQUIRE_MESSAGE((len > 0), "Format should produce output");
    REQUIRE_MESSAGE((strstr(buffer, "INFO") != nullptr), "Should contain level");
    REQUIRE_MESSAGE((strstr(buffer, "test message") != nullptr), "Should contain message");
    
    vj_log_formatter_free(fmt);
}

TEST_CASE("formatter detailed") {
    VjLogFormatter* fmt = vj_log_formatter_detailed();
    REQUIRE_MESSAGE((fmt != nullptr), "Detailed formatter should be created");
    
    VjLogRecord record = {};
    record.level = VJ_LOG_WARN;
    record.logger_name = "mylogger";
    record.message = "warning message";
    record.file = "test.c";
    record.line = 42;
    vj_log_timestamp(&record.timestamp);
    
    char buffer[512];
    int const len = fmt->format(&record, buffer, sizeof(buffer));
    REQUIRE_MESSAGE((len > 0), "Format should produce output");
    REQUIRE_MESSAGE((strstr(buffer, "WARN") != nullptr), "Should contain level");
    REQUIRE_MESSAGE((strstr(buffer, "mylogger") != nullptr), "Should contain logger name");
    REQUIRE_MESSAGE((strstr(buffer, "test.c") != nullptr), "Should contain file");
    
    vj_log_formatter_free(fmt);
}

TEST_CASE("formatter json") {
    VjLogFormatter* fmt = vj_log_formatter_json();
    REQUIRE_MESSAGE((fmt != nullptr), "JSON formatter should be created");
    
    VjLogRecord record = {};
    record.level = VJ_LOG_ERROR;
    record.logger_name = "json_test";
    record.message = "error occurred";
    record.thread_id = 12345;
    vj_log_timestamp(&record.timestamp);
    
    char buffer[512];
    int const len = fmt->format(&record, buffer, sizeof(buffer));
    REQUIRE_MESSAGE((len > 0), "Format should produce output");
    REQUIRE_MESSAGE((strstr(buffer, "\"level\":\"ERROR\"") != nullptr), "Should have level field");
    REQUIRE_MESSAGE((strstr(buffer, "\"logger\":\"json_test\"") != nullptr), "Should have logger field");
    REQUIRE_MESSAGE((strstr(buffer, "\"message\":\"error occurred\"") != nullptr), "Should have message field");
    
    vj_log_formatter_free(fmt);
}

TEST_CASE("formatter pattern") {
    VjLogFormatter* fmt = vj_log_formatter_pattern("%d [%l] %m");
    REQUIRE_MESSAGE((fmt != nullptr), "Pattern formatter should be created");
    
    vj_log_formatter_free(fmt);
}

// ============================================================================
// Logger with Handlers Tests
// ============================================================================

TEST_CASE("logger add handler") {
    VjLogger* logger = vj_logger_create("test");
    VjLogHandler* handler = vj_log_handler_null();
    
    REQUIRE_MESSAGE((vj_logger_handler_count(logger) == 0), "Should have 0 handlers initially");
    
    vj_logger_add_handler(logger, handler);
    REQUIRE_MESSAGE((vj_logger_handler_count(logger) == 1), "Should have 1 handler");
    
    vj_logger_free(logger);
}

TEST_CASE("logger multiple handlers") {
    VjLogger* logger = vj_logger_create("test");
    
    vj_logger_add_handler(logger, vj_log_handler_null());
    vj_logger_add_handler(logger, vj_log_handler_null());
    vj_logger_add_handler(logger, vj_log_handler_null());
    
    REQUIRE_MESSAGE((vj_logger_handler_count(logger) == 3), "Should have 3 handlers");
    
    vj_logger_free(logger);
}

TEST_CASE("logger remove handler") {
    VjLogger* logger = vj_logger_create("test");
    VjLogHandler* handler = vj_log_handler_null();
    
    vj_logger_add_handler(logger, handler);
    REQUIRE_MESSAGE((vj_logger_handler_count(logger) == 1), "Should have 1 handler");
    
    vj_logger_remove_handler(logger, handler);
    REQUIRE_MESSAGE((vj_logger_handler_count(logger) == 0), "Should have 0 handlers");
    
    vj_log_handler_free(handler);
    vj_logger_free(logger);
}

// ============================================================================
// Logging Tests
// ============================================================================

static char last_log_message[256] = {};
static VjLogLevel last_log_level = VJ_LOG_OFF;

static void capture_callback(VjLogHandler* handler, const VjLogRecord* record) {
    (void)handler;
    strncpy(last_log_message, record->message, sizeof(last_log_message) - 1);
    last_log_level = record->level;
}

TEST_CASE("log basic") {
    last_log_message[0] = '\0';
    last_log_level = VJ_LOG_OFF;
    
    VjLogger* logger = vj_logger_create("test");
    vj_logger_set_level(logger, VJ_LOG_DEBUG);
    vj_logger_add_handler(logger, vj_log_handler_callback(capture_callback, nullptr));
    
    vj_logger_info(logger, "Hello %s", "World");
    
    REQUIRE_MESSAGE((strcmp(last_log_message, "Hello World") == 0), "Message should match");
    REQUIRE_MESSAGE((last_log_level == VJ_LOG_INFO), "Level should be INFO");
    
    vj_logger_free(logger);
}

TEST_CASE("log levels") {
    last_log_message[0] = '\0';
    
    VjLogger* logger = vj_logger_create("test");
    vj_logger_set_level(logger, VJ_LOG_TRACE);
    vj_logger_add_handler(logger, vj_log_handler_callback(capture_callback, nullptr));
    
    vj_logger_trace(logger, "trace");
    REQUIRE_MESSAGE((last_log_level == VJ_LOG_TRACE), "Should log TRACE");
    
    vj_logger_debug(logger, "debug");
    REQUIRE_MESSAGE((last_log_level == VJ_LOG_DEBUG), "Should log DEBUG");
    
    vj_logger_info(logger, "info");
    REQUIRE_MESSAGE((last_log_level == VJ_LOG_INFO), "Should log INFO");
    
    vj_logger_warn(logger, "warn");
    REQUIRE_MESSAGE((last_log_level == VJ_LOG_WARN), "Should log WARN");
    
    vj_logger_error(logger, "error");
    REQUIRE_MESSAGE((last_log_level == VJ_LOG_ERROR), "Should log ERROR");
    
    vj_logger_fatal(logger, "fatal");
    REQUIRE_MESSAGE((last_log_level == VJ_LOG_FATAL), "Should log FATAL");
    
    vj_logger_free(logger);
}

TEST_CASE("log filtering") {
    last_log_message[0] = '\0';
    last_log_level = VJ_LOG_OFF;
    
    VjLogger* logger = vj_logger_create("test");
    vj_logger_set_level(logger, VJ_LOG_WARN);
    vj_logger_add_handler(logger, vj_log_handler_callback(capture_callback, nullptr));
    
    // These should be filtered
    vj_logger_debug(logger, "debug");
    REQUIRE_MESSAGE((last_log_level == VJ_LOG_OFF), "DEBUG should be filtered");
    
    vj_logger_info(logger, "info");
    REQUIRE_MESSAGE((last_log_level == VJ_LOG_OFF), "INFO should be filtered");
    
    // These should pass
    vj_logger_warn(logger, "warn");
    REQUIRE_MESSAGE((last_log_level == VJ_LOG_WARN), "WARN should pass");
    
    vj_logger_error(logger, "error");
    REQUIRE_MESSAGE((last_log_level == VJ_LOG_ERROR), "ERROR should pass");
    
    vj_logger_free(logger);
}

TEST_CASE("log to file") {
    const char* filepath = "/tmp/test_vj_log_output.txt";
    
    VjLogger* logger = vj_logger_create("test");
    vj_logger_set_level(logger, VJ_LOG_DEBUG);
    vj_logger_add_handler(logger, vj_log_handler_file(filepath, false));
    
    vj_logger_info(logger, "Test message to file");
    vj_logger_flush(logger);
    vj_logger_free(logger);
    
    // Verify file contents
    FILE* f = fopen(filepath, "r");
    REQUIRE_MESSAGE((f != nullptr), "Log file should exist");
    
    char buffer[512];
    fread(buffer, 1, sizeof(buffer), f);
    fclose(f);
    
    REQUIRE_MESSAGE((strstr(buffer, "Test message to file") != nullptr), "File should contain message");
    
    unlink(filepath);
}

// ============================================================================
// Context Tests
// ============================================================================

TEST_CASE("logger context") {
    VjLogger* logger = vj_logger_create("test");
    
    int my_context = 42;
    vj_logger_set_context(logger, &my_context);

    int const* ctx = (int*)vj_logger_get_context(logger);
    REQUIRE_MESSAGE((ctx == &my_context), "Context should be set");
    REQUIRE_MESSAGE((*ctx == 42), "Context value should be correct");
    
    vj_logger_free(logger);
}

// ============================================================================
// Utility Function Tests
// ============================================================================

TEST_CASE("level name") {
    REQUIRE_MESSAGE((strcmp(vj_log_level_name(VJ_LOG_TRACE), "TRACE") == 0), "TRACE name");
    REQUIRE_MESSAGE((strcmp(vj_log_level_name(VJ_LOG_DEBUG), "DEBUG") == 0), "DEBUG name");
    REQUIRE_MESSAGE((strcmp(vj_log_level_name(VJ_LOG_INFO), "INFO") == 0), "INFO name");
    REQUIRE_MESSAGE((strcmp(vj_log_level_name(VJ_LOG_WARN), "WARN") == 0), "WARN name");
    REQUIRE_MESSAGE((strcmp(vj_log_level_name(VJ_LOG_ERROR), "ERROR") == 0), "ERROR name");
    REQUIRE_MESSAGE((strcmp(vj_log_level_name(VJ_LOG_FATAL), "FATAL") == 0), "FATAL name");
    
}

TEST_CASE("level parse") {
    REQUIRE_MESSAGE((vj_log_level_parse("TRACE") == VJ_LOG_TRACE), "Parse TRACE");
    REQUIRE_MESSAGE((vj_log_level_parse("DEBUG") == VJ_LOG_DEBUG), "Parse DEBUG");
    REQUIRE_MESSAGE((vj_log_level_parse("INFO") == VJ_LOG_INFO), "Parse INFO");
    REQUIRE_MESSAGE((vj_log_level_parse("WARN") == VJ_LOG_WARN), "Parse WARN");
    REQUIRE_MESSAGE((vj_log_level_parse("WARNING") == VJ_LOG_WARN), "Parse WARNING");
    REQUIRE_MESSAGE((vj_log_level_parse("ERROR") == VJ_LOG_ERROR), "Parse ERROR");
    REQUIRE_MESSAGE((vj_log_level_parse("FATAL") == VJ_LOG_FATAL), "Parse FATAL");
    REQUIRE_MESSAGE((vj_log_level_parse("unknown") == VJ_LOG_INFO), "Unknown defaults to INFO");
    
}

TEST_CASE("level parse case insensitive") {
    REQUIRE_MESSAGE((vj_log_level_parse("debug") == VJ_LOG_DEBUG), "Parse lowercase debug");
    REQUIRE_MESSAGE((vj_log_level_parse("Debug") == VJ_LOG_DEBUG), "Parse mixed Debug");
    REQUIRE_MESSAGE((vj_log_level_parse("ERROR") == VJ_LOG_ERROR), "Parse uppercase ERROR");
    
}

TEST_CASE("timestamp") {
    struct timespec ts1;
    struct timespec ts2;
    vj_log_timestamp(&ts1);
    vj_log_timestamp(&ts2);
    
    // ts2 should be >= ts1
    REQUIRE_MESSAGE((ts2.tv_sec >= ts1.tv_sec), "Second timestamp should be >= first");
    
}

TEST_CASE("thread id") {
    uint64_t const tid1 = vj_log_thread_id();
    uint64_t const tid2 = vj_log_thread_id();

    REQUIRE_MESSAGE((tid1 == tid2), "Thread ID should be consistent");
    REQUIRE_MESSAGE((tid1 != 0), "Thread ID should not be 0");
    
}

// ============================================================================
// Global Logger Tests
// ============================================================================

TEST_CASE("root logger") {
    VjLogger* root = vj_logger_root();
    REQUIRE_MESSAGE((root != nullptr), "Root logger should exist");
    REQUIRE_MESSAGE((strcmp(vj_logger_get_name(root), "root") == 0), "Root name should be root");
    
    // Calling again should return same instance
    VjLogger const* root2 = vj_logger_root();
    REQUIRE_MESSAGE((root == root2), "Should return same instance");
    
}

TEST_CASE("get logger") {
    VjLogger const* logger1 = vj_logger_get("mylogger");
    REQUIRE_MESSAGE((logger1 != nullptr), "Logger should be created");

    VjLogger const* logger2 = vj_logger_get("mylogger");
    REQUIRE_MESSAGE((logger1 == logger2), "Should return same instance");

    VjLogger const* logger3 = vj_logger_get("other");
    REQUIRE_MESSAGE((logger3 != logger1), "Different name should create new logger");
    
}

// ============================================================================
// Null Safety Tests
// ============================================================================

TEST_CASE("null safety") {
    // These should not crash
    vj_logger_free(nullptr);
    vj_logger_set_level(nullptr, VJ_LOG_DEBUG);
    vj_logger_add_handler(nullptr, nullptr);
    vj_logger_remove_handler(nullptr, nullptr);
    vj_logger_flush(nullptr);
    vj_log(nullptr, VJ_LOG_INFO, nullptr, 0, nullptr, "test");
    vj_logger_info(nullptr, "test");
    
    REQUIRE_MESSAGE((vj_logger_get_name(nullptr) == nullptr), "nullptr logger name should be nullptr");
    REQUIRE_MESSAGE((vj_logger_get_level(nullptr) == VJ_LOG_OFF), "nullptr logger level should be OFF");
    REQUIRE_MESSAGE((!vj_logger_is_enabled(nullptr, VJ_LOG_INFO)), "nullptr logger should not be enabled");
    REQUIRE_MESSAGE((vj_logger_handler_count(nullptr) == 0), "nullptr logger handler count should be 0");
    REQUIRE_MESSAGE((vj_logger_get_context(nullptr) == nullptr), "nullptr logger context should be nullptr");
    
    vj_log_handler_free(nullptr);
    vj_log_handler_set_level(nullptr, VJ_LOG_DEBUG);
    vj_log_handler_set_formatter(nullptr, nullptr);
    vj_log_formatter_free(nullptr);
    
}

struct LoggerShutdown {
    ~LoggerShutdown() { vj_logger_shutdown(); }
};

static LoggerShutdown logger_shutdown;
