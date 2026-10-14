/**
 * VJ Language Integration Test Suite
 * 
 * Tests the complete compilation pipeline from source to execution.
 */

#ifndef VJ_INTEGRATION_TEST_H
#define VJ_INTEGRATION_TEST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ============================================================================
// Test Case Definition
// ============================================================================

typedef enum {
    EXPECT_SUCCESS,         // Compile and run successfully
    EXPECT_COMPILE_ERROR,   // Should fail to compile
    EXPECT_RUNTIME_ERROR,   // Should fail at runtime
    EXPECT_OUTPUT,          // Should produce specific output
    EXPECT_EXIT_CODE        // Should exit with specific code
} IntegrationExpect;

typedef struct {
    const char* name;
    const char* source;         // VJ source code
    const char* source_file;    // Or path to source file
    IntegrationExpect expect;
    const char* expected_output;
    int expected_exit_code;
    const char* expected_error;
    const char** args;          // Command line arguments
    size_t arg_count;
    const char* stdin_input;    // Input to provide on stdin
    int timeout_ms;             // Timeout in milliseconds
} IntegrationTest;

// ============================================================================
// Test Results
// ============================================================================

typedef struct {
    bool passed;
    const char* failure_reason;
    char* actual_output;
    char* actual_error;
    int actual_exit_code;
    int compile_time_ms;
    int run_time_ms;
} IntegrationResult;

// ============================================================================
// Test Runner
// ============================================================================

/**
 * Initialize integration test system
 */
bool integration_init(void);

/**
 * Shutdown integration test system
 */
void integration_shutdown(void);

/**
 * Run a single integration test
 */
IntegrationResult integration_run_test(const IntegrationTest* test);

/**
 * Run all integration tests in a directory
 */
typedef struct {
    size_t total;
    size_t passed;
    size_t failed;
    size_t skipped;
    IntegrationResult* results;
} IntegrationSuiteResult;

IntegrationSuiteResult integration_run_directory(const char* dir);

/**
 * Free result resources
 */
void integration_result_free(IntegrationResult* result);
void integration_suite_result_free(IntegrationSuiteResult* result);

// ============================================================================
// Test Discovery
// ============================================================================

/**
 * Discover tests from .vj files with special comments
 * 
 * File format:
 * // TEST: test_name
 * // EXPECT: success|compile_error|runtime_error|output
 * // OUTPUT: expected output (for EXPECT: output)
 * // EXIT: 0 (for EXPECT: exit_code)
 * // ERROR: expected error message (for EXPECT: compile_error|runtime_error)
 * 
 * <source code>
 */
IntegrationTest* integration_discover_test(const char* filepath);

// ============================================================================
// Compilation Helpers
// ============================================================================

typedef struct {
    bool success;
    char* ir_output;
    char* wasm_output;
    uint8_t* bytecode;
    size_t bytecode_size;
    char* error_message;
    void* arena;  /* Arena* — kept alive until compile result is freed */
} CompileResult;

/**
 * Compile VJ source to bytecode
 */
CompileResult integration_compile(const char* source, const char* filename);

/**
 * Free compile result
 */
void integration_compile_result_free(CompileResult* result);

// ============================================================================
// Execution Helpers
// ============================================================================

typedef struct {
    bool success;
    int exit_code;
    char* stdout_output;
    char* stderr_output;
    int run_time_ms;
} ExecResult;

/**
 * Execute compiled bytecode
 */
ExecResult integration_execute(
    const void* bytecode, 
    size_t bytecode_size,
    const char** args,
    size_t arg_count,
    const char* stdin_input,
    int timeout_ms
);

/**
 * Free exec result
 */
void integration_exec_result_free(ExecResult* result);

#endif // VJ_INTEGRATION_TEST_H
