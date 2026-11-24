/**
 * Tests for debug logging utilities
 */

#include <cstdio>
#define VJ_DEBUG_ENABLED 1
#include "doctest/doctest.h"
#include "vj/debug.hpp"

#include <cstring>


// Test initialization
static void test_debug_init(void) {
    vj_debug_init();
    VJDebugConfig const* config = vj_debug_get_config();
    REQUIRE_MESSAGE((config != nullptr), "Config should not be nullptr");
    REQUIRE_MESSAGE((config->output != nullptr), "Output should be set");
    // Note: use_colors might be false if NO_COLOR is set or not a tty
    // So we only check that the config is accessible
}

// Test log level setting
static void test_debug_set_level(void) {
    vj_debug_init();
    
    vj_debug_set_level(VJ_LOG_WARN);
    REQUIRE_MESSAGE((vj_debug_get_level() == VJ_LOG_WARN), "Level should be WARN");
    
    vj_debug_set_level(VJ_LOG_DEBUG);
    REQUIRE_MESSAGE((vj_debug_get_level() == VJ_LOG_DEBUG), "Level should be DEBUG");
    
    vj_debug_set_level(VJ_LOG_OFF);
    REQUIRE_MESSAGE((vj_debug_get_level() == VJ_LOG_OFF), "Level should be OFF");
    
    // Reset
    vj_debug_set_level(VJ_LOG_DEBUG);
}

// Test log level enabled check
static void test_debug_is_enabled(void) {
    vj_debug_init();
    
    vj_debug_set_level(VJ_LOG_WARN);
    REQUIRE_MESSAGE((vj_debug_is_enabled(VJ_LOG_TRACE) == false), "TRACE should be disabled");
    REQUIRE_MESSAGE((vj_debug_is_enabled(VJ_LOG_DEBUG) == false), "DEBUG should be disabled");
    REQUIRE_MESSAGE((vj_debug_is_enabled(VJ_LOG_INFO) == false), "INFO should be disabled");
    REQUIRE_MESSAGE((vj_debug_is_enabled(VJ_LOG_WARN) == true), "WARN should be enabled");
    REQUIRE_MESSAGE((vj_debug_is_enabled(VJ_LOG_ERROR) == true), "ERROR should be enabled");
    REQUIRE_MESSAGE((vj_debug_is_enabled(VJ_LOG_FATAL) == true), "FATAL should be enabled");
    
    // Reset
    vj_debug_set_level(VJ_LOG_DEBUG);
}

// Test level names
static void test_debug_level_name(void) {
    REQUIRE_MESSAGE((strcmp(vj_debug_level_name(VJ_LOG_TRACE), "TRACE") == 0), "TRACE name");
    REQUIRE_MESSAGE((strcmp(vj_debug_level_name(VJ_LOG_DEBUG), "DEBUG") == 0), "DEBUG name");
    REQUIRE_MESSAGE((strcmp(vj_debug_level_name(VJ_LOG_INFO), "INFO") == 0), "INFO name");
    REQUIRE_MESSAGE((strcmp(vj_debug_level_name(VJ_LOG_WARN), "WARN") == 0), "WARN name");
    REQUIRE_MESSAGE((strcmp(vj_debug_level_name(VJ_LOG_ERROR), "ERROR") == 0), "ERROR name");
    REQUIRE_MESSAGE((strcmp(vj_debug_level_name(VJ_LOG_FATAL), "FATAL") == 0), "FATAL name");
}

// Test color setting
static void test_debug_set_colors(void) {
    vj_debug_init();
    VJDebugConfig const* config = vj_debug_get_config();

    vj_debug_set_colors(false);
    REQUIRE_MESSAGE((config->use_colors == false), "Colors should be disabled");
    
    vj_debug_set_colors(true);
    REQUIRE_MESSAGE((config->use_colors == true), "Colors should be enabled");
}

// Test timestamp setting
static void test_debug_set_timestamp(void) {
    vj_debug_init();
    VJDebugConfig const* config = vj_debug_get_config();

    vj_debug_set_timestamp(false);
    REQUIRE_MESSAGE((config->show_timestamp == false), "Timestamp should be disabled");
    
    vj_debug_set_timestamp(true);
    REQUIRE_MESSAGE((config->show_timestamp == true), "Timestamp should be enabled");
}

// Test location setting
static void test_debug_set_location(void) {
    vj_debug_init();
    VJDebugConfig const* config = vj_debug_get_config();

    vj_debug_set_location(false);
    REQUIRE_MESSAGE((config->show_location == false), "Location should be disabled");
    
    vj_debug_set_location(true);
    REQUIRE_MESSAGE((config->show_location == true), "Location should be enabled");
}

// Test prefix setting
static void test_debug_set_prefix(void) {
    vj_debug_init();
    VJDebugConfig const* config = vj_debug_get_config();

    vj_debug_set_prefix("TEST");
    REQUIRE_MESSAGE((config->prefix != nullptr), "Prefix should be set");
    REQUIRE_MESSAGE((strcmp(config->prefix, "TEST") == 0), "Prefix should be TEST");
    
    vj_debug_set_prefix(nullptr);
    REQUIRE_MESSAGE((config->prefix == nullptr), "Prefix should be nullptr");
}

// Test log macros don't crash
static void test_debug_log_macros(void) {
    vj_debug_init();
    vj_debug_set_level(VJ_LOG_TRACE);
    
    // These should not crash
    VJ_TRACE("Trace message: %d", 1);
    VJ_DEBUG("Debug message: %s", "test");
    VJ_INFO("Info message: %.2f", 3.14);
    VJ_WARN("Warning message");
    VJ_ERROR("Error message");
    // Don't test VJ_FATAL as it exits
    
    // Conditional logging
    VJ_LOG_IF(true, VJ_LOG_INFO, "Conditional true");
    VJ_LOG_IF(false, VJ_LOG_INFO, "Conditional false - should not print");
    VJ_DEBUG_IF(1 > 0, "Debug conditional");
    
    // Reset
    vj_debug_set_level(VJ_LOG_DEBUG);
}

// Test output stream setting
static void test_debug_set_output(void) {
    vj_debug_init();
    VJDebugConfig const* config = vj_debug_get_config();

    FILE* original = config->output;
    
    vj_debug_set_output(stdout);
    REQUIRE_MESSAGE((config->output == stdout), "Output should be stdout");
    
    vj_debug_set_output(nullptr);
    REQUIRE_MESSAGE((config->output == stderr), "nullptr should default to stderr");
    
    vj_debug_set_output(original);
}

// Test shutdown
static void test_debug_shutdown(void) {
    vj_debug_init();
    vj_debug_shutdown();
    
    // Should be able to reinitialize
    vj_debug_init();
    VJDebugConfig const* config = vj_debug_get_config();
    REQUIRE_MESSAGE((config != nullptr), "Should reinitialize");
}

TEST_CASE("debug initialization") {
    test_debug_init();
}

TEST_CASE("debug level configuration") {
    test_debug_set_level();
}

TEST_CASE("debug enabled levels") {
    test_debug_is_enabled();
}

TEST_CASE("debug level names") {
    test_debug_level_name();
}

TEST_CASE("debug color configuration") {
    test_debug_set_colors();
}

TEST_CASE("debug timestamp configuration") {
    test_debug_set_timestamp();
}

TEST_CASE("debug location configuration") {
    test_debug_set_location();
}

TEST_CASE("debug prefix configuration") {
    test_debug_set_prefix();
}

TEST_CASE("debug logging macros") {
    test_debug_log_macros();
}

TEST_CASE("debug output stream") {
    test_debug_set_output();
}

TEST_CASE("debug shutdown and reinitialization") {
    test_debug_shutdown();
}

