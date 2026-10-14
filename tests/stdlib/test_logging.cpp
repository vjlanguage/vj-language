/**
 * @file test_logging.cpp
 * @brief Tests for VJ Logging Library
 */

#include <ctime>
#include <cstdint>
#include "test.h"
#include "vj/logging.hpp"

#include <cstring>
#include <cstdio>
#include <unistd.h>

// ============================================================================
// Logger Creation Tests
// ============================================================================

TEST(test_logger_create) {
    VjLogger* logger = vj_logger_create("test");
    ASSERT(logger != nullptr, "Logger should be created");
    ASSERT_STR_EQ(vj_logger_get_name(logger), "test", "Name should match");
    
    vj_logger_free(logger);
    TEST_PASS();
}

TEST(test_logger_default_level) {
    VjLogger* logger = vj_logger_create("test");
    ASSERT(vj_logger_get_level(logger) == VJ_LOG_INFO, "Default level should be INFO");
    
    vj_logger_free(logger);
    TEST_PASS();
}

TEST(test_logger_set_level) {
    VjLogger* logger = vj_logger_create("test");
    
    vj_logger_set_level(logger, VJ_LOG_DEBUG);
    ASSERT(vj_logger_get_level(logger) == VJ_LOG_DEBUG, "Level should be DEBUG");
    
    vj_logger_set_level(logger, VJ_LOG_ERROR);
    ASSERT(vj_logger_get_level(logger) == VJ_LOG_ERROR, "Level should be ERROR");
    
    vj_logger_free(logger);
    TEST_PASS();
}

TEST(test_logger_is_enabled) {
    VjLogger* logger = vj_logger_create("test");
    vj_logger_set_level(logger, VJ_LOG_WARN);
    
    ASSERT(!vj_logger_is_enabled(logger, VJ_LOG_DEBUG), "DEBUG should be disabled");
    ASSERT(!vj_logger_is_enabled(logger, VJ_LOG_INFO), "INFO should be disabled");
    ASSERT(vj_logger_is_enabled(logger, VJ_LOG_WARN), "WARN should be enabled");
    ASSERT(vj_logger_is_enabled(logger, VJ_LOG_ERROR), "ERROR should be enabled");
    ASSERT(vj_logger_is_enabled(logger, VJ_LOG_FATAL), "FATAL should be enabled");
    
    vj_logger_free(logger);
    TEST_PASS();
}

// ============================================================================
// Handler Tests
// ============================================================================

TEST(test_handler_console) {
    VjLogHandler* handler = vj_log_handler_console(false);
    ASSERT(handler != nullptr, "Console handler should be created");
    ASSERT(strcmp(handler->name, "console") == 0, "Name should be console");
    
    vj_log_handler_free(handler);
    TEST_PASS();
}

TEST(test_handler_console_colors) {
    VjLogHandler* handler = vj_log_handler_console(true);
    ASSERT(handler != nullptr, "Console handler with colors should be created");
    
    vj_log_handler_free(handler);
    TEST_PASS();
}

TEST(test_handler_file) {
    const char* filepath = "/tmp/test_vj_log.txt";
    
    VjLogHandler* handler = vj_log_handler_file(filepath, false);
    ASSERT(handler != nullptr, "File handler should be created");
    ASSERT(strcmp(handler->name, "file") == 0, "Name should be file");
    
    vj_log_handler_free(handler);
    
    // Verify file was created
    FILE* f = fopen(filepath, "r");
    ASSERT(f != nullptr, "Log file should exist");
    fclose(f);
    unlink(filepath);
    
    TEST_PASS();
}

TEST(test_handler_rotating_file) {
    const char* filepath = "/tmp/test_vj_rotating.log";
    
    VjLogHandler* handler = vj_log_handler_rotating_file(filepath, 1024, 3);
    ASSERT(handler != nullptr, "Rotating file handler should be created");
    
    vj_log_handler_free(handler);
    unlink(filepath);
    
    TEST_PASS();
}

TEST(test_handler_null) {
    VjLogHandler* handler = vj_log_handler_null();
    ASSERT(handler != nullptr, "Null handler should be created");
    
    vj_log_handler_free(handler);
    TEST_PASS();
}

static int callback_count = 0;
static void test_callback(VjLogHandler* handler, const VjLogRecord* record) {
    (void)handler;
    (void)record;
    callback_count++;
}

TEST(test_handler_callback) {
    callback_count = 0;
    
    VjLogHandler* handler = vj_log_handler_callback(test_callback, nullptr);
    ASSERT(handler != nullptr, "Callback handler should be created");
    
    // Simulate a call
    VjLogRecord record = {};
    record.level = VJ_LOG_INFO;
    record.message = "test";
    handler->handle(handler, &record);
    
    ASSERT(callback_count == 1, "Callback should be called once");
    
    vj_log_handler_free(handler);
    TEST_PASS();
}

TEST(test_handler_set_level) {
    VjLogHandler* handler = vj_log_handler_console(false);
    
    vj_log_handler_set_level(handler, VJ_LOG_ERROR);
    ASSERT(handler->level == VJ_LOG_ERROR, "Handler level should be ERROR");
    
    vj_log_handler_free(handler);
    TEST_PASS();
}

// ============================================================================
// Formatter Tests
// ============================================================================

TEST(test_formatter_simple) {
    VjLogFormatter* fmt = vj_log_formatter_simple();
    ASSERT(fmt != nullptr, "Simple formatter should be created");
    ASSERT(fmt->format != nullptr, "Format function should be set");
    
    VjLogRecord record = {};
    record.level = VJ_LOG_INFO;
    record.message = "test message";
    
    char buffer[256];
    int const len = fmt->format(&record, buffer, sizeof(buffer));
    ASSERT(len > 0, "Format should produce output");
    ASSERT(strstr(buffer, "INFO") != nullptr, "Should contain level");
    ASSERT(strstr(buffer, "test message") != nullptr, "Should contain message");
    
    vj_log_formatter_free(fmt);
    TEST_PASS();
}

TEST(test_formatter_detailed) {
    VjLogFormatter* fmt = vj_log_formatter_detailed();
    ASSERT(fmt != nullptr, "Detailed formatter should be created");
    
    VjLogRecord record = {};
    record.level = VJ_LOG_WARN;
    record.logger_name = "mylogger";
    record.message = "warning message";
    record.file = "test.c";
    record.line = 42;
    vj_log_timestamp(&record.timestamp);
    
    char buffer[512];
    int const len = fmt->format(&record, buffer, sizeof(buffer));
    ASSERT(len > 0, "Format should produce output");
    ASSERT(strstr(buffer, "WARN") != nullptr, "Should contain level");
    ASSERT(strstr(buffer, "mylogger") != nullptr, "Should contain logger name");
    ASSERT(strstr(buffer, "test.c") != nullptr, "Should contain file");
    
    vj_log_formatter_free(fmt);
    TEST_PASS();
}

TEST(test_formatter_json) {
    VjLogFormatter* fmt = vj_log_formatter_json();
    ASSERT(fmt != nullptr, "JSON formatter should be created");
    
    VjLogRecord record = {};
    record.level = VJ_LOG_ERROR;
    record.logger_name = "json_test";
    record.message = "error occurred";
    record.thread_id = 12345;
    vj_log_timestamp(&record.timestamp);
    
    char buffer[512];
    int const len = fmt->format(&record, buffer, sizeof(buffer));
    ASSERT(len > 0, "Format should produce output");
    ASSERT(strstr(buffer, "\"level\":\"ERROR\"") != nullptr, "Should have level field");
    ASSERT(strstr(buffer, "\"logger\":\"json_test\"") != nullptr, "Should have logger field");
    ASSERT(strstr(buffer, "\"message\":\"error occurred\"") != nullptr, "Should have message field");
    
    vj_log_formatter_free(fmt);
    TEST_PASS();
}

TEST(test_formatter_pattern) {
    VjLogFormatter* fmt = vj_log_formatter_pattern("%d [%l] %m");
    ASSERT(fmt != nullptr, "Pattern formatter should be created");
    
    vj_log_formatter_free(fmt);
    TEST_PASS();
}

// ============================================================================
// Logger with Handlers Tests
// ============================================================================

TEST(test_logger_add_handler) {
    VjLogger* logger = vj_logger_create("test");
    VjLogHandler* handler = vj_log_handler_null();
    
    ASSERT(vj_logger_handler_count(logger) == 0, "Should have 0 handlers initially");
    
    vj_logger_add_handler(logger, handler);
    ASSERT(vj_logger_handler_count(logger) == 1, "Should have 1 handler");
    
    vj_logger_free(logger);
    TEST_PASS();
}

TEST(test_logger_multiple_handlers) {
    VjLogger* logger = vj_logger_create("test");
    
    vj_logger_add_handler(logger, vj_log_handler_null());
    vj_logger_add_handler(logger, vj_log_handler_null());
    vj_logger_add_handler(logger, vj_log_handler_null());
    
    ASSERT(vj_logger_handler_count(logger) == 3, "Should have 3 handlers");
    
    vj_logger_free(logger);
    TEST_PASS();
}

TEST(test_logger_remove_handler) {
    VjLogger* logger = vj_logger_create("test");
    VjLogHandler* handler = vj_log_handler_null();
    
    vj_logger_add_handler(logger, handler);
    ASSERT(vj_logger_handler_count(logger) == 1, "Should have 1 handler");
    
    vj_logger_remove_handler(logger, handler);
    ASSERT(vj_logger_handler_count(logger) == 0, "Should have 0 handlers");
    
    vj_log_handler_free(handler);
    vj_logger_free(logger);
    TEST_PASS();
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

TEST(test_log_basic) {
    last_log_message[0] = '\0';
    last_log_level = VJ_LOG_OFF;
    
    VjLogger* logger = vj_logger_create("test");
    vj_logger_set_level(logger, VJ_LOG_DEBUG);
    vj_logger_add_handler(logger, vj_log_handler_callback(capture_callback, nullptr));
    
    vj_logger_info(logger, "Hello %s", "World");
    
    ASSERT(strcmp(last_log_message, "Hello World") == 0, "Message should match");
    ASSERT(last_log_level == VJ_LOG_INFO, "Level should be INFO");
    
    vj_logger_free(logger);
    TEST_PASS();
}

TEST(test_log_levels) {
    last_log_message[0] = '\0';
    
    VjLogger* logger = vj_logger_create("test");
    vj_logger_set_level(logger, VJ_LOG_TRACE);
    vj_logger_add_handler(logger, vj_log_handler_callback(capture_callback, nullptr));
    
    vj_logger_trace(logger, "trace");
    ASSERT(last_log_level == VJ_LOG_TRACE, "Should log TRACE");
    
    vj_logger_debug(logger, "debug");
    ASSERT(last_log_level == VJ_LOG_DEBUG, "Should log DEBUG");
    
    vj_logger_info(logger, "info");
    ASSERT(last_log_level == VJ_LOG_INFO, "Should log INFO");
    
    vj_logger_warn(logger, "warn");
    ASSERT(last_log_level == VJ_LOG_WARN, "Should log WARN");
    
    vj_logger_error(logger, "error");
    ASSERT(last_log_level == VJ_LOG_ERROR, "Should log ERROR");
    
    vj_logger_fatal(logger, "fatal");
    ASSERT(last_log_level == VJ_LOG_FATAL, "Should log FATAL");
    
    vj_logger_free(logger);
    TEST_PASS();
}

TEST(test_log_filtering) {
    last_log_message[0] = '\0';
    last_log_level = VJ_LOG_OFF;
    
    VjLogger* logger = vj_logger_create("test");
    vj_logger_set_level(logger, VJ_LOG_WARN);
    vj_logger_add_handler(logger, vj_log_handler_callback(capture_callback, nullptr));
    
    // These should be filtered
    vj_logger_debug(logger, "debug");
    ASSERT(last_log_level == VJ_LOG_OFF, "DEBUG should be filtered");
    
    vj_logger_info(logger, "info");
    ASSERT(last_log_level == VJ_LOG_OFF, "INFO should be filtered");
    
    // These should pass
    vj_logger_warn(logger, "warn");
    ASSERT(last_log_level == VJ_LOG_WARN, "WARN should pass");
    
    vj_logger_error(logger, "error");
    ASSERT(last_log_level == VJ_LOG_ERROR, "ERROR should pass");
    
    vj_logger_free(logger);
    TEST_PASS();
}

TEST(test_log_to_file) {
    const char* filepath = "/tmp/test_vj_log_output.txt";
    
    VjLogger* logger = vj_logger_create("test");
    vj_logger_set_level(logger, VJ_LOG_DEBUG);
    vj_logger_add_handler(logger, vj_log_handler_file(filepath, false));
    
    vj_logger_info(logger, "Test message to file");
    vj_logger_flush(logger);
    vj_logger_free(logger);
    
    // Verify file contents
    FILE* f = fopen(filepath, "r");
    ASSERT(f != nullptr, "Log file should exist");
    
    char buffer[512];
    fread(buffer, 1, sizeof(buffer), f);
    fclose(f);
    
    ASSERT(strstr(buffer, "Test message to file") != nullptr, "File should contain message");
    
    unlink(filepath);
    TEST_PASS();
}

// ============================================================================
// Context Tests
// ============================================================================

TEST(test_logger_context) {
    VjLogger* logger = vj_logger_create("test");
    
    int my_context = 42;
    vj_logger_set_context(logger, &my_context);

    int const* ctx = (int*)vj_logger_get_context(logger);
    ASSERT(ctx == &my_context, "Context should be set");
    ASSERT(*ctx == 42, "Context value should be correct");
    
    vj_logger_free(logger);
    TEST_PASS();
}

// ============================================================================
// Utility Function Tests
// ============================================================================

TEST(test_level_name) {
    ASSERT_STR_EQ(vj_log_level_name(VJ_LOG_TRACE), "TRACE", "TRACE name");
    ASSERT_STR_EQ(vj_log_level_name(VJ_LOG_DEBUG), "DEBUG", "DEBUG name");
    ASSERT_STR_EQ(vj_log_level_name(VJ_LOG_INFO), "INFO", "INFO name");
    ASSERT_STR_EQ(vj_log_level_name(VJ_LOG_WARN), "WARN", "WARN name");
    ASSERT_STR_EQ(vj_log_level_name(VJ_LOG_ERROR), "ERROR", "ERROR name");
    ASSERT_STR_EQ(vj_log_level_name(VJ_LOG_FATAL), "FATAL", "FATAL name");
    
    TEST_PASS();
}

TEST(test_level_parse) {
    ASSERT(vj_log_level_parse("TRACE") == VJ_LOG_TRACE, "Parse TRACE");
    ASSERT(vj_log_level_parse("DEBUG") == VJ_LOG_DEBUG, "Parse DEBUG");
    ASSERT(vj_log_level_parse("INFO") == VJ_LOG_INFO, "Parse INFO");
    ASSERT(vj_log_level_parse("WARN") == VJ_LOG_WARN, "Parse WARN");
    ASSERT(vj_log_level_parse("WARNING") == VJ_LOG_WARN, "Parse WARNING");
    ASSERT(vj_log_level_parse("ERROR") == VJ_LOG_ERROR, "Parse ERROR");
    ASSERT(vj_log_level_parse("FATAL") == VJ_LOG_FATAL, "Parse FATAL");
    ASSERT(vj_log_level_parse("unknown") == VJ_LOG_INFO, "Unknown defaults to INFO");
    
    TEST_PASS();
}

TEST(test_level_parse_case_insensitive) {
    ASSERT(vj_log_level_parse("debug") == VJ_LOG_DEBUG, "Parse lowercase debug");
    ASSERT(vj_log_level_parse("Debug") == VJ_LOG_DEBUG, "Parse mixed Debug");
    ASSERT(vj_log_level_parse("ERROR") == VJ_LOG_ERROR, "Parse uppercase ERROR");
    
    TEST_PASS();
}

TEST(test_timestamp) {
    struct timespec ts1;
    struct timespec ts2;
    vj_log_timestamp(&ts1);
    vj_log_timestamp(&ts2);
    
    // ts2 should be >= ts1
    ASSERT(ts2.tv_sec >= ts1.tv_sec, "Second timestamp should be >= first");
    
    TEST_PASS();
}

TEST(test_thread_id) {
    uint64_t const tid1 = vj_log_thread_id();
    uint64_t const tid2 = vj_log_thread_id();

    ASSERT(tid1 == tid2, "Thread ID should be consistent");
    ASSERT(tid1 != 0, "Thread ID should not be 0");
    
    TEST_PASS();
}

// ============================================================================
// Global Logger Tests
// ============================================================================

TEST(test_root_logger) {
    VjLogger* root = vj_logger_root();
    ASSERT(root != nullptr, "Root logger should exist");
    ASSERT_STR_EQ(vj_logger_get_name(root), "root", "Root name should be root");
    
    // Calling again should return same instance
    VjLogger const* root2 = vj_logger_root();
    ASSERT(root == root2, "Should return same instance");
    
    TEST_PASS();
}

TEST(test_get_logger) {
    VjLogger const* logger1 = vj_logger_get("mylogger");
    ASSERT(logger1 != nullptr, "Logger should be created");

    VjLogger const* logger2 = vj_logger_get("mylogger");
    ASSERT(logger1 == logger2, "Should return same instance");

    VjLogger const* logger3 = vj_logger_get("other");
    ASSERT(logger3 != logger1, "Different name should create new logger");
    
    TEST_PASS();
}

// ============================================================================
// Null Safety Tests
// ============================================================================

TEST(test_null_safety) {
    // These should not crash
    vj_logger_free(nullptr);
    vj_logger_set_level(nullptr, VJ_LOG_DEBUG);
    vj_logger_add_handler(nullptr, nullptr);
    vj_logger_remove_handler(nullptr, nullptr);
    vj_logger_flush(nullptr);
    vj_log(nullptr, VJ_LOG_INFO, nullptr, 0, nullptr, "test");
    vj_logger_info(nullptr, "test");
    
    ASSERT(vj_logger_get_name(nullptr) == nullptr, "nullptr logger name should be nullptr");
    ASSERT(vj_logger_get_level(nullptr) == VJ_LOG_OFF, "nullptr logger level should be OFF");
    ASSERT(!vj_logger_is_enabled(nullptr, VJ_LOG_INFO), "nullptr logger should not be enabled");
    ASSERT(vj_logger_handler_count(nullptr) == 0, "nullptr logger handler count should be 0");
    ASSERT(vj_logger_get_context(nullptr) == nullptr, "nullptr logger context should be nullptr");
    
    vj_log_handler_free(nullptr);
    vj_log_handler_set_level(nullptr, VJ_LOG_DEBUG);
    vj_log_handler_set_formatter(nullptr, nullptr);
    vj_log_formatter_free(nullptr);
    
    TEST_PASS();
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    TEST_SUITE_BEGIN("VJ Logging Library Tests")
    
    // Logger creation
    RUN_TEST(test_logger_create);
    RUN_TEST(test_logger_default_level);
    RUN_TEST(test_logger_set_level);
    RUN_TEST(test_logger_is_enabled);
    
    // Handlers
    RUN_TEST(test_handler_console);
    RUN_TEST(test_handler_console_colors);
    RUN_TEST(test_handler_file);
    RUN_TEST(test_handler_rotating_file);
    RUN_TEST(test_handler_null);
    RUN_TEST(test_handler_callback);
    RUN_TEST(test_handler_set_level);
    
    // Formatters
    RUN_TEST(test_formatter_simple);
    RUN_TEST(test_formatter_detailed);
    RUN_TEST(test_formatter_json);
    RUN_TEST(test_formatter_pattern);
    
    // Logger with handlers
    RUN_TEST(test_logger_add_handler);
    RUN_TEST(test_logger_multiple_handlers);
    RUN_TEST(test_logger_remove_handler);
    
    // Logging
    RUN_TEST(test_log_basic);
    RUN_TEST(test_log_levels);
    RUN_TEST(test_log_filtering);
    RUN_TEST(test_log_to_file);
    
    // Context
    RUN_TEST(test_logger_context);
    
    // Utility functions
    RUN_TEST(test_level_name);
    RUN_TEST(test_level_parse);
    RUN_TEST(test_level_parse_case_insensitive);
    RUN_TEST(test_timestamp);
    RUN_TEST(test_thread_id);
    
    // Global loggers
    RUN_TEST(test_root_logger);
    RUN_TEST(test_get_logger);
    
    // Null safety
    RUN_TEST(test_null_safety);
    
    // Cleanup global state
    vj_logger_shutdown();
    
    TEST_SUITE_END()
}
