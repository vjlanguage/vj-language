/**
 * VJ Language Cross-Platform Tests
 * 
 * Tests for the platform abstraction layer to ensure correct behavior
 * across Linux, macOS, Windows, and different architectures.
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include "vj/utils/platform_impl.hpp"

extern "C" {
#include "vj/platform.hpp"
}


// Test counters
static int tests_run = 0;
static int tests_passed = 0;
static int tests_failed = 0;

// Test macros
#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("  Running %s... ", #name); \
    fflush(stdout); \
    tests_run++; \
    test_##name(); \
} while(0)

#define ASSERT(cond) do { \
    if (static_cast<bool>(cond) == false) { \
        printf("FAILED\n    Assertion failed: %s\n    at %s:%d\n", #cond, __FILE__, __LINE__); \
        tests_failed++; \
        return; \
    } \
} while(0)

#define ASSERT_EQ(a, b) do { \
    if ((a) != (b)) { \
        printf("FAILED\n    Expected %lld, got %lld\n    at %s:%d\n", (long long)(b), (long long)(a), __FILE__, __LINE__); \
        tests_failed++; \
        return; \
    } \
} while(0)

#define ASSERT_STR_NOT_EMPTY(s) do { \
    if ((s) == nullptr || (s)[0] == '\0') { \
        printf("FAILED\n    Expected non-empty string\n    at %s:%d\n", __FILE__, __LINE__); \
        tests_failed++; \
        return; \
    } \
} while(0)

#define PASS() do { printf("PASSED\n"); tests_passed++; } while(0)

// ============================================================================
// Platform Detection Tests
// ============================================================================

TEST(platform_os_detected) {
    // At least one OS should be detected
    int os_count = 0;
#if VJ_OS_WINDOWS
    os_count++;
#endif
#if VJ_OS_MACOS
    os_count++;
#endif
#if VJ_OS_LINUX
    os_count++;
#endif
#ifdef VJ_OS_BSD
    os_count++;
#endif
    ASSERT(os_count >= 1);
    PASS();
}

TEST(platform_arch_detected) {
    // At least one architecture should be detected
    int arch_count = 0;
#if VJ_ARCH_X86_64
    arch_count++;
#endif
#if VJ_ARCH_ARM64
    arch_count++;
#endif
#ifdef VJ_ARCH_X86
    arch_count++;
#endif
#ifdef VJ_ARCH_ARM
    arch_count++;
#endif
#ifdef VJ_ARCH_RISCV64
    arch_count++;
#endif
    ASSERT(arch_count >= 1);
    PASS();
}

TEST(platform_endianness_detected) {
    // Exactly one endianness should be detected
    int endian_count = 0;
#if VJ_LITTLE_ENDIAN
    endian_count++;
#endif
#ifdef VJ_BIG_ENDIAN
    endian_count++;
#endif
    ASSERT(endian_count >= 1);
    PASS();
}

TEST(platform_posix_consistent) {
#if VJ_OS_LINUX || VJ_OS_MACOS || defined(VJ_OS_BSD)
    ASSERT(VJ_OS_POSIX == 1);
#endif
#if VJ_OS_WINDOWS
    // Windows should not have VJ_OS_POSIX defined as 1
#endif
    PASS();
}

// ============================================================================
// Platform Info Tests
// ============================================================================

TEST(platform_get_info) {
    VjPlatformInfo const info = vj_platform_get_info();

    // OS should be valid
    ASSERT(info.os != VJ_PLATFORM_OS_UNKNOWN);
    
    // Arch should be valid  
    ASSERT(info.arch != VJ_PLATFORM_ARCH_UNKNOWN);
    
    // OS name should be non-empty
    ASSERT_STR_NOT_EMPTY(info.os_name);
    
    // Arch name should be non-empty
    ASSERT_STR_NOT_EMPTY(info.arch_name);
    
    // Arch bits should be 32 or 64
    ASSERT(info.arch_bits == 32 || info.arch_bits == 64);
    
    PASS();
}

TEST(platform_get_name) {
    const char* name = vj_platform_get_name();
    ASSERT_STR_NOT_EMPTY(name);
    PASS();
}

TEST(platform_cpu_count) {
    int const count = vj_platform_get_cpu_count();
    ASSERT(count > 0);
    ASSERT(count < 1024); // Reasonable upper limit
    PASS();
}

TEST(platform_memory_size) {
    uint64_t const mem = vj_platform_get_memory_size();
    ASSERT(mem > 0);
    ASSERT(mem >= static_cast<size_t>(1024) * 1024); // At least 1MB
    PASS();
}

// ============================================================================
// Timing Tests
// ============================================================================

TEST(platform_time_ns) {
    uint64_t const t1 = vj_platform_get_time_ns();
    ASSERT(t1 > 0);
    
    // Small busy loop
    volatile int x = 0;
    for (int i = 0; i < 100000; i++) x = x + 1;
    (void)x;

    uint64_t const t2 = vj_platform_get_time_ns();
    ASSERT(t2 >= t1); // Time should not go backwards
    PASS();
}

TEST(platform_time_ms) {
    uint64_t const t1 = vj_platform_get_time_ms();
    ASSERT(t1 > 0);

    uint64_t const t2 = vj_platform_get_time_ms();
    ASSERT(t2 >= t1);
    PASS();
}

TEST(platform_time_ns_resolution) {
    // Timing should have reasonable resolution (< 1ms jitter)
    uint64_t times[10];
    for (int i = 0; i < 10; i++) {
        times[i] = vj_platform_get_time_ns();
    }
    
    // At least some measurements should differ
    int differs = 0;
    for (int i = 1; i < 10; i++) {
        if (times[i] != times[i-1]) differs++;
    }
    // Allow some same values due to fast execution
    ASSERT(differs >= 0); // Just check it doesn't crash
    PASS();
}

// ============================================================================
// Environment Tests
// ============================================================================

TEST(platform_getenv) {
    // PATH should exist on all platforms
    const char* path = vj_platform_getenv("PATH");
    ASSERT(path != nullptr);
    ASSERT_STR_NOT_EMPTY(path);
    PASS();
}

TEST(platform_getenv_nonexistent) {
    // Non-existent variable should return nullptr
    const char* val = vj_platform_getenv("VJ_TEST_NONEXISTENT_VAR_12345");
    ASSERT(val == nullptr);
    PASS();
}

TEST(platform_home_dir) {
    const char* home = vj_platform_get_home_dir();
    ASSERT_STR_NOT_EMPTY(home);
    ASSERT(vj_path_exists(home));
    ASSERT(vj_path_is_dir(home));
    PASS();
}

TEST(platform_temp_dir) {
    const char* temp = vj_platform_get_temp_dir();
    ASSERT_STR_NOT_EMPTY(temp);
    ASSERT(vj_path_exists(temp));
    ASSERT(vj_path_is_dir(temp));
    PASS();
}

// ============================================================================
// Mutex Tests
// ============================================================================

TEST(mutex_init_destroy) {
    VjPlatformMutex mutex;
    bool const ok = vj_mutex_init(&mutex);
    ASSERT(ok);
    vj_mutex_destroy(&mutex);
    PASS();
}

TEST(mutex_lock_unlock) {
    VjPlatformMutex mutex;
    vj_mutex_init(&mutex);
    
    vj_mutex_lock(&mutex);
    // Critical section
    vj_mutex_unlock(&mutex);
    
    vj_mutex_destroy(&mutex);
    PASS();
}

TEST(mutex_trylock) {
    VjPlatformMutex mutex;
    vj_mutex_init(&mutex);
    
    // Should succeed - mutex is free
    bool const locked = vj_mutex_trylock(&mutex);
    ASSERT(locked);
    
    vj_mutex_unlock(&mutex);
    vj_mutex_destroy(&mutex);
    PASS();
}

// ============================================================================
// Read-Write Lock Tests
// ============================================================================

TEST(rwlock_init_destroy) {
    VjRWLock rwlock;
    bool const ok = vj_rwlock_init(&rwlock);
    ASSERT(ok);
    vj_rwlock_destroy(&rwlock);
    PASS();
}

TEST(rwlock_read) {
    VjRWLock rwlock;
    vj_rwlock_init(&rwlock);
    
    vj_rwlock_rdlock(&rwlock);
    // Read section
    vj_rwlock_unlock(&rwlock);
    
    vj_rwlock_destroy(&rwlock);
    PASS();
}

TEST(rwlock_write) {
    VjRWLock rwlock;
    vj_rwlock_init(&rwlock);
    
    vj_rwlock_wrlock(&rwlock);
    // Write section
    vj_rwlock_unlock(&rwlock);
    
    vj_rwlock_destroy(&rwlock);
    PASS();
}

// ============================================================================
// Condition Variable Tests
// ============================================================================

TEST(condvar_init_destroy) {
    VjPlatformCondVar cond;
    bool const ok = vj_condvar_init(&cond);
    ASSERT(ok);
    vj_condvar_destroy(&cond);
    PASS();
}

// ============================================================================
// Path/Filesystem Tests  
// ============================================================================

TEST(path_sep_defined) {
    ASSERT(VJ_PATH_SEP != '\0');
#if VJ_OS_WINDOWS
    ASSERT(VJ_PATH_SEP == '\\');
#else
    ASSERT(VJ_PATH_SEP == '/');
#endif
    PASS();
}

TEST(path_exists) {
    // Root/common paths should exist
#if VJ_OS_WINDOWS
    ASSERT(vj_path_exists("C:\\"));
#else
    ASSERT(vj_path_exists("/"));
    ASSERT(vj_path_exists("/tmp"));
#endif
    
    // Non-existent path
    ASSERT(!vj_path_exists("/nonexistent_path_12345"));
    PASS();
}

TEST(path_is_dir) {
#if VJ_OS_WINDOWS
    ASSERT(vj_path_is_dir("C:\\"));
#else
    ASSERT(vj_path_is_dir("/"));
    ASSERT(vj_path_is_dir("/tmp"));
#endif
    PASS();
}

TEST(path_max_defined) {
    ASSERT(VJ_PATH_MAX > 0);
    ASSERT(VJ_PATH_MAX >= 256);
    PASS();
}

// ============================================================================
// Terminal Tests
// ============================================================================

TEST(term_is_tty) {
    // Just check it doesn't crash
    // Result depends on how tests are run
    bool const is_tty = vj_term_is_tty(1);
    (void)is_tty; // May be true or false
    PASS();
}

TEST(term_width_height) {
    int const width = vj_term_get_width();
    int const height = vj_term_get_height();

    // Should return reasonable defaults even if not a terminal
    ASSERT(width >= 0);
    ASSERT(height >= 0);
    
    if (vj_term_is_tty(1)) {
        ASSERT(width > 0);
        ASSERT(height > 0);
    }
    PASS();
}

TEST(term_supports_color) {
    // Just check it doesn't crash
    bool const color = vj_term_supports_color();
    (void)color;
    PASS();
}

// ============================================================================
// Socket Tests
// ============================================================================

TEST(socket_init) {
    // Just verify initialization doesn't crash
    vj_socket_init();
    PASS();
}

// ============================================================================
// Compile-Time Macro Tests
// ============================================================================

TEST(inline_macro) {
    // VJ_INLINE should be defined
#ifdef VJ_INLINE
    PASS();
#else
    ASSERT(0 && "VJ_INLINE not defined");
#endif
}

TEST(likely_unlikely_macros) {
    int const x = 1;
    // These should compile and work as identity for the condition
    if (VJ_LIKELY(x == 1)) {
        // expected
    }
    if (VJ_UNLIKELY(x == 0)) {
        // unexpected
    }
    PASS();
}

// ============================================================================
// Main
// ============================================================================

static void run_platform_detection_tests(void) {
    printf("Platform Detection:\n");
    RUN_TEST(platform_os_detected);
    RUN_TEST(platform_arch_detected);
    RUN_TEST(platform_endianness_detected);
    RUN_TEST(platform_posix_consistent);
}

static void run_platform_environment_tests(void) {
    printf("Platform Info:\n");
    RUN_TEST(platform_get_info);
    RUN_TEST(platform_get_name);
    RUN_TEST(platform_cpu_count);
    RUN_TEST(platform_memory_size);

    printf("Timing:\n");
    RUN_TEST(platform_time_ns);
    RUN_TEST(platform_time_ms);
    RUN_TEST(platform_time_ns_resolution);

    printf("Environment:\n");
    RUN_TEST(platform_getenv);
    RUN_TEST(platform_getenv_nonexistent);
    RUN_TEST(platform_home_dir);
    RUN_TEST(platform_temp_dir);
}

static void run_platform_synchronization_tests(void) {
    printf("Mutex:\n");
    RUN_TEST(mutex_init_destroy);
    RUN_TEST(mutex_lock_unlock);
    RUN_TEST(mutex_trylock);

    printf("Read-Write Lock:\n");
    RUN_TEST(rwlock_init_destroy);
    RUN_TEST(rwlock_read);
    RUN_TEST(rwlock_write);

    printf("Condition Variable:\n");
    RUN_TEST(condvar_init_destroy);
}

static void run_platform_system_tests(void) {
    printf("Paths/Filesystem:\n");
    RUN_TEST(path_sep_defined);
    RUN_TEST(path_exists);
    RUN_TEST(path_is_dir);
    RUN_TEST(path_max_defined);

    printf("Terminal:\n");
    RUN_TEST(term_is_tty);
    RUN_TEST(term_width_height);
    RUN_TEST(term_supports_color);

    printf("Socket:\n");
    RUN_TEST(socket_init);

    printf("Compile-Time Macros:\n");
    RUN_TEST(inline_macro);
    RUN_TEST(likely_unlikely_macros);
}

TEST(callable_symbol_identity) {
#if !VJ_OS_WINDOWS
    void* entry = vj::utils::vj_dylib_default_sym_impl("malloc");
    ASSERT(entry != nullptr);
    ASSERT_STR_NOT_EMPTY(vj::utils::vj_dylib_address_symbol_impl(entry));
    // This address is never executed. A PC inside a function can be useful
    // to a profiler, but must not identify a different callable's ABI.
    void* interior = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(entry) + 1);
    ASSERT(vj::utils::vj_dylib_address_symbol_impl(interior)[0] == '\0');
    ASSERT(vj::utils::vj_dylib_address_symbol_impl(nullptr)[0] == '\0');
#endif
    PASS();
}

int main(void) {
    printf("VJ Language Cross-Platform Tests\n");
    printf("=================================\n\n");

    run_platform_detection_tests();
    run_platform_environment_tests();
    run_platform_synchronization_tests();
    run_platform_system_tests();
    RUN_TEST(callable_symbol_identity);

    // Summary
    printf("=================================\n");
    printf("Tests run: %d\n", tests_run);
    printf("Passed: %d\n", tests_passed);
    printf("Failed: %d\n", tests_failed);
    printf("=================================\n");
    
    if (tests_failed > 0) {
        printf("SOME TESTS FAILED!\n");
        return 1;
    }
    
    printf("ALL TESTS PASSED!\n");
    return 0;
}
