/**
 * @file test_common.h
 * @brief Cross-platform test utilities
 * 
 * Provides timeout mechanism that works on both POSIX and Windows.
 * On POSIX: Uses SIGALRM and alarm()
 * On Windows: Timeouts are disabled (tests run without timeout)
 */

#ifndef VJ_TEST_COMMON_H
#define VJ_TEST_COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <setjmp.h>

// ============================================================================
// Platform Detection
// ============================================================================

#ifdef _WIN32
    #define VJ_PLATFORM_WINDOWS 1
#else
    #define VJ_PLATFORM_POSIX 1
    #include <unistd.h>
#endif

// ============================================================================
// Cross-Platform Timeout Support
// ============================================================================

#ifdef VJ_PLATFORM_POSIX

// POSIX implementation - full timeout support
#define VJ_SETUP_TIMEOUT_VARS() \
    static jmp_buf vj_test_jmp_buf; \
    static volatile sig_atomic_t vj_test_timed_out = 0

#define VJ_TIMEOUT_HANDLER_FUNC(handler_name) \
    static void handler_name(int sig) { \
        (void)sig; \
        vj_test_timed_out = 1; \
        longjmp(vj_test_jmp_buf, 1); \
    }

#define VJ_SETUP_TIMEOUT(seconds, handler_name) \
    do { \
        vj_test_timed_out = 0; \
        signal(SIGALRM, handler_name); \
        alarm(seconds); \
    } while(0)

#define VJ_CANCEL_TIMEOUT() \
    do { \
        alarm(0); \
        signal(SIGALRM, SIG_DFL); \
    } while(0)

#define VJ_SETJMP_TIMEOUT() setjmp(vj_test_jmp_buf)

#else // Windows

// Windows implementation - no timeout support
#define VJ_SETUP_TIMEOUT_VARS() \
    static jmp_buf vj_test_jmp_buf; \
    static volatile int vj_test_timed_out = 0

#define VJ_TIMEOUT_HANDLER_FUNC(handler_name) \
    static void handler_name(int sig) { (void)sig; }

#define VJ_SETUP_TIMEOUT(seconds, handler_name) \
    do { (void)handler_name; (void)(seconds); vj_test_timed_out = 0; } while(0)

#define VJ_CANCEL_TIMEOUT() do {} while(0)

#define VJ_SETJMP_TIMEOUT() 0

#endif // Platform

// ============================================================================
// Common Test Macros
// ============================================================================

/**
 * Simple RUN_TEST macro without timeout (for tests that don't need it)
 */
#define VJ_RUN_TEST_SIMPLE(name, passed_counter, failed_counter) \
    do { \
        printf("Running test_%s...\n", #name); \
        test_##name(); \
        printf("  ✓ test_%s passed\n", #name); \
        (passed_counter)++; \
    } while(0)

/**
 * RUN_TEST macro with cross-platform timeout support
 * Requires VJ_SETUP_TIMEOUT_VARS() and VJ_TIMEOUT_HANDLER_FUNC() to be defined
 */
#define VJ_RUN_TEST_WITH_TIMEOUT(name, timeout_secs, handler, passed_counter, failed_counter) \
    do { \
        printf("Running test_%s...\n", #name); \
        vj_test_timed_out = 0; \
        VJ_SETUP_TIMEOUT(timeout_secs, handler); \
        if (VJ_SETJMP_TIMEOUT() == 0) { \
            test_##name(); \
            VJ_CANCEL_TIMEOUT(); \
            if (vj_test_timed_out) { \
                printf("  ✗ test_%s TIMEOUT\n", #name); \
                (failed_counter)++; \
            } else { \
                printf("  ✓ test_%s passed\n", #name); \
                (passed_counter)++; \
            } \
        } else { \
            VJ_CANCEL_TIMEOUT(); \
            printf("  ✗ test_%s TIMEOUT\n", #name); \
            (failed_counter)++; \
        } \
    } while(0)

#endif // VJ_TEST_COMMON_H
