/**
 * Tests for debug logging utilities
 */

#include <cstdio>
#define VJ_DEBUG_ENABLED 1
#include "test.h"
#include "vj/debug.hpp"

#include <cstring>


// Test initialization
static void test_debug_init(void) {
    vj_debug_init();
    VJDebugConfig const* config = vj_debug_get_config();
    TEST_ASSERT(config != nullptr, "Config should not be nullptr");
    TEST_ASSERT(config->output != nullptr, "Output should be set");
    // Note: use_colors might be false if NO_COLOR is set or not a tty
    // So we only check that the config is accessible
}

// Test log level setting
static void test_debug_set_level(void) {
    vj_debug_init();
    
    vj_debug_set_level(VJ_LOG_WARN);
    TEST_ASSERT(vj_debug_get_level() == VJ_LOG_WARN, "Level should be WARN");
    
    vj_debug_set_level(VJ_LOG_DEBUG);
    TEST_ASSERT(vj_debug_get_level() == VJ_LOG_DEBUG, "Level should be DEBUG");
    
    vj_debug_set_level(VJ_LOG_OFF);
    TEST_ASSERT(vj_debug_get_level() == VJ_LOG_OFF, "Level should be OFF");
    
    // Reset
    vj_debug_set_level(VJ_LOG_DEBUG);
}

// Test log level enabled check
static void test_debug_is_enabled(void) {
    vj_debug_init();
    
    vj_debug_set_level(VJ_LOG_WARN);
    TEST_ASSERT(vj_debug_is_enabled(VJ_LOG_TRACE) == false, "TRACE should be disabled");
    TEST_ASSERT(vj_debug_is_enabled(VJ_LOG_DEBUG) == false, "DEBUG should be disabled");
    TEST_ASSERT(vj_debug_is_enabled(VJ_LOG_INFO) == false, "INFO should be disabled");
    TEST_ASSERT(vj_debug_is_enabled(VJ_LOG_WARN) == true, "WARN should be enabled");
    TEST_ASSERT(vj_debug_is_enabled(VJ_LOG_ERROR) == true, "ERROR should be enabled");
    TEST_ASSERT(vj_debug_is_enabled(VJ_LOG_FATAL) == true, "FATAL should be enabled");
    
    // Reset
    vj_debug_set_level(VJ_LOG_DEBUG);
}

// Test level names
static void test_debug_level_name(void) {
    TEST_ASSERT(strcmp(vj_debug_level_name(VJ_LOG_TRACE), "TRACE") == 0, "TRACE name");
    TEST_ASSERT(strcmp(vj_debug_level_name(VJ_LOG_DEBUG), "DEBUG") == 0, "DEBUG name");
    TEST_ASSERT(strcmp(vj_debug_level_name(VJ_LOG_INFO), "INFO") == 0, "INFO name");
    TEST_ASSERT(strcmp(vj_debug_level_name(VJ_LOG_WARN), "WARN") == 0, "WARN name");
    TEST_ASSERT(strcmp(vj_debug_level_name(VJ_LOG_ERROR), "ERROR") == 0, "ERROR name");
    TEST_ASSERT(strcmp(vj_debug_level_name(VJ_LOG_FATAL), "FATAL") == 0, "FATAL name");
}

// Test color setting
static void test_debug_set_colors(void) {
    vj_debug_init();
    VJDebugConfig const* config = vj_debug_get_config();

    vj_debug_set_colors(false);
    TEST_ASSERT(config->use_colors == false, "Colors should be disabled");
    
    vj_debug_set_colors(true);
    TEST_ASSERT(config->use_colors == true, "Colors should be enabled");
}

// Test timestamp setting
static void test_debug_set_timestamp(void) {
    vj_debug_init();
    VJDebugConfig const* config = vj_debug_get_config();

    vj_debug_set_timestamp(false);
    TEST_ASSERT(config->show_timestamp == false, "Timestamp should be disabled");
    
    vj_debug_set_timestamp(true);
    TEST_ASSERT(config->show_timestamp == true, "Timestamp should be enabled");
}

// Test location setting
static void test_debug_set_location(void) {
    vj_debug_init();
    VJDebugConfig const* config = vj_debug_get_config();

    vj_debug_set_location(false);
    TEST_ASSERT(config->show_location == false, "Location should be disabled");
    
    vj_debug_set_location(true);
    TEST_ASSERT(config->show_location == true, "Location should be enabled");
}

// Test prefix setting
static void test_debug_set_prefix(void) {
    vj_debug_init();
    VJDebugConfig const* config = vj_debug_get_config();

    vj_debug_set_prefix("TEST");
    TEST_ASSERT(config->prefix != nullptr, "Prefix should be set");
    TEST_ASSERT(strcmp(config->prefix, "TEST") == 0, "Prefix should be TEST");
    
    vj_debug_set_prefix(nullptr);
    TEST_ASSERT(config->prefix == nullptr, "Prefix should be nullptr");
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
    TEST_ASSERT(config->output == stdout, "Output should be stdout");
    
    vj_debug_set_output(nullptr);
    TEST_ASSERT(config->output == stderr, "nullptr should default to stderr");
    
    vj_debug_set_output(original);
}

// Test shutdown
static void test_debug_shutdown(void) {
    vj_debug_init();
    vj_debug_shutdown();
    
    // Should be able to reinitialize
    vj_debug_init();
    VJDebugConfig const* config = vj_debug_get_config();
    TEST_ASSERT(config != nullptr, "Should reinitialize");
}

static void run_debug_initialization_tests(void) {
    TEST_RUN(test_debug_init);
    TEST_RUN(test_debug_set_level);
    TEST_RUN(test_debug_is_enabled);
    TEST_RUN(test_debug_level_name);
}

static void run_debug_configuration_tests(void) {
    TEST_RUN(test_debug_set_colors);
    TEST_RUN(test_debug_set_timestamp);
    TEST_RUN(test_debug_set_location);
    TEST_RUN(test_debug_set_prefix);
}

static void run_debug_output_tests(void) {
    TEST_RUN(test_debug_log_macros);
    TEST_RUN(test_debug_set_output);
    TEST_RUN(test_debug_shutdown);
}

int main(void) {
    TEST_BEGIN();

    run_debug_initialization_tests();
    run_debug_configuration_tests();
    run_debug_output_tests();
    
    TEST_END();
}
