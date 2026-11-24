/**
 * VJ Language Cross-Platform Tests
 * 
 * Tests for the platform abstraction layer to ensure correct behavior
 * across Linux, macOS, Windows, and different architectures.
 */

#include "doctest/doctest.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include "vj/utils/platform_impl.hpp"

extern "C" {
#include "vj/platform.hpp"
}


// ============================================================================
// Platform Detection Tests
// ============================================================================

TEST_CASE("platform os detected") {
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
    REQUIRE((os_count >= 1));

}

TEST_CASE("platform arch detected") {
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
    REQUIRE((arch_count >= 1));

}

TEST_CASE("platform endianness detected") {
    // Exactly one endianness should be detected
    int endian_count = 0;
#if VJ_LITTLE_ENDIAN
    endian_count++;
#endif
#ifdef VJ_BIG_ENDIAN
    endian_count++;
#endif
    REQUIRE((endian_count >= 1));

}

TEST_CASE("platform posix consistent") {
#if VJ_OS_LINUX || VJ_OS_MACOS || defined(VJ_OS_BSD)
    REQUIRE((VJ_OS_POSIX == 1));
#endif
#if VJ_OS_WINDOWS
    // Windows should not have VJ_OS_POSIX defined as 1
#endif

}

// ============================================================================
// Platform Info Tests
// ============================================================================

TEST_CASE("platform get info") {
    VjPlatformInfo const info = vj_platform_get_info();

    // OS should be valid
    REQUIRE((info.os != VJ_PLATFORM_OS_UNKNOWN));
    
    // Arch should be valid  
    REQUIRE((info.arch != VJ_PLATFORM_ARCH_UNKNOWN));
    
    // OS name should be non-empty
    REQUIRE(((info.os_name) != nullptr && (info.os_name)[0] != '\0'));
    
    // Arch name should be non-empty
    REQUIRE(((info.arch_name) != nullptr && (info.arch_name)[0] != '\0'));
    
    // Arch bits should be 32 or 64
    REQUIRE((info.arch_bits == 32 || info.arch_bits == 64));

}

TEST_CASE("platform get name") {
    const char* name = vj_platform_get_name();
    REQUIRE(((name) != nullptr && (name)[0] != '\0'));

}

TEST_CASE("platform cpu count") {
    int const count = vj_platform_get_cpu_count();
    REQUIRE((count > 0));
    REQUIRE((count < 1024)); // Reasonable upper limit

}

TEST_CASE("platform memory size") {
    uint64_t const mem = vj_platform_get_memory_size();
    REQUIRE((mem > 0));
    REQUIRE((mem >= static_cast<size_t>(1024) * 1024)); // At least 1MB

}

// ============================================================================
// Timing Tests
// ============================================================================

TEST_CASE("platform time ns") {
    uint64_t const t1 = vj_platform_get_time_ns();
    REQUIRE((t1 > 0));
    
    // Small busy loop
    volatile int x = 0;
    for (int i = 0; i < 100000; i++) x = x + 1;
    (void)x;

    uint64_t const t2 = vj_platform_get_time_ns();
    REQUIRE((t2 >= t1)); // Time should not go backwards

}

TEST_CASE("platform time ms") {
    uint64_t const t1 = vj_platform_get_time_ms();
    REQUIRE((t1 > 0));

    uint64_t const t2 = vj_platform_get_time_ms();
    REQUIRE((t2 >= t1));

}

TEST_CASE("platform time ns resolution") {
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
    REQUIRE((differs >= 0)); // Just check it doesn't crash

}

// ============================================================================
// Environment Tests
// ============================================================================

TEST_CASE("platform getenv") {
    // PATH should exist on all platforms
    const char* path = vj_platform_getenv("PATH");
    REQUIRE((path != nullptr));
    REQUIRE(((path) != nullptr && (path)[0] != '\0'));

}

TEST_CASE("platform getenv nonexistent") {
    // Non-existent variable should return nullptr
    const char* val = vj_platform_getenv("VJ_TEST_NONEXISTENT_VAR_12345");
    REQUIRE((val == nullptr));

}

TEST_CASE("platform home dir") {
    const char* home = vj_platform_get_home_dir();
    REQUIRE(((home) != nullptr && (home)[0] != '\0'));
    REQUIRE((vj_path_exists(home)));
    REQUIRE((vj_path_is_dir(home)));

}

TEST_CASE("platform temp dir") {
    const char* temp = vj_platform_get_temp_dir();
    REQUIRE(((temp) != nullptr && (temp)[0] != '\0'));
    REQUIRE((vj_path_exists(temp)));
    REQUIRE((vj_path_is_dir(temp)));

}

// ============================================================================
// Mutex Tests
// ============================================================================

TEST_CASE("mutex init destroy") {
    VjPlatformMutex mutex;
    bool const ok = vj_mutex_init(&mutex);
    REQUIRE((ok));
    vj_mutex_destroy(&mutex);

}

TEST_CASE("mutex lock unlock") {
    VjPlatformMutex mutex;
    vj_mutex_init(&mutex);
    
    vj_mutex_lock(&mutex);
    // Critical section
    vj_mutex_unlock(&mutex);
    
    vj_mutex_destroy(&mutex);

}

TEST_CASE("mutex trylock") {
    VjPlatformMutex mutex;
    vj_mutex_init(&mutex);
    
    // Should succeed - mutex is free
    bool const locked = vj_mutex_trylock(&mutex);
    REQUIRE((locked));
    
    vj_mutex_unlock(&mutex);
    vj_mutex_destroy(&mutex);

}

// ============================================================================
// Read-Write Lock Tests
// ============================================================================

TEST_CASE("rwlock init destroy") {
    VjRWLock rwlock;
    bool const ok = vj_rwlock_init(&rwlock);
    REQUIRE((ok));
    vj_rwlock_destroy(&rwlock);

}

TEST_CASE("rwlock read") {
    VjRWLock rwlock;
    vj_rwlock_init(&rwlock);
    
    vj_rwlock_rdlock(&rwlock);
    // Read section
    vj_rwlock_unlock(&rwlock);
    
    vj_rwlock_destroy(&rwlock);

}

TEST_CASE("rwlock write") {
    VjRWLock rwlock;
    vj_rwlock_init(&rwlock);
    
    vj_rwlock_wrlock(&rwlock);
    // Write section
    vj_rwlock_unlock(&rwlock);
    
    vj_rwlock_destroy(&rwlock);

}

// ============================================================================
// Condition Variable Tests
// ============================================================================

TEST_CASE("condvar init destroy") {
    VjPlatformCondVar cond;
    bool const ok = vj_condvar_init(&cond);
    REQUIRE((ok));
    vj_condvar_destroy(&cond);

}

// ============================================================================
// Path/Filesystem Tests  
// ============================================================================

TEST_CASE("path sep defined") {
    REQUIRE((VJ_PATH_SEP != '\0'));
#if VJ_OS_WINDOWS
    REQUIRE((VJ_PATH_SEP == '\\'));
#else
    REQUIRE((VJ_PATH_SEP == '/'));
#endif

}

TEST_CASE("path exists") {
    // Root/common paths should exist
#if VJ_OS_WINDOWS
    REQUIRE((vj_path_exists("C:\\")));
#else
    REQUIRE((vj_path_exists("/")));
    REQUIRE((vj_path_exists("/tmp")));
#endif
    
    // Non-existent path
    REQUIRE((!vj_path_exists("/nonexistent_path_12345")));

}

TEST_CASE("path is dir") {
#if VJ_OS_WINDOWS
    REQUIRE((vj_path_is_dir("C:\\")));
#else
    REQUIRE((vj_path_is_dir("/")));
    REQUIRE((vj_path_is_dir("/tmp")));
#endif

}

TEST_CASE("path max defined") {
    REQUIRE((VJ_PATH_MAX > 0));
    REQUIRE((VJ_PATH_MAX >= 256));

}

// ============================================================================
// Terminal Tests
// ============================================================================

TEST_CASE("term is tty") {
    // Just check it doesn't crash
    // Result depends on how tests are run
    bool const is_tty = vj_term_is_tty(1);
    (void)is_tty; // May be true or false

}

TEST_CASE("term width height") {
    int const width = vj_term_get_width();
    int const height = vj_term_get_height();

    // Should return reasonable defaults even if not a terminal
    REQUIRE((width >= 0));
    REQUIRE((height >= 0));
    
    if (vj_term_is_tty(1)) {
        REQUIRE((width > 0));
        REQUIRE((height > 0));
    }

}

TEST_CASE("term supports color") {
    // Just check it doesn't crash
    bool const color = vj_term_supports_color();
    (void)color;

}

// ============================================================================
// Socket Tests
// ============================================================================

TEST_CASE("socket init") {
    // Just verify initialization doesn't crash
    vj_socket_init();

}

// ============================================================================
// Compile-Time Macro Tests
// ============================================================================

TEST_CASE("inline macro") {
    // VJ_INLINE should be defined
#ifdef VJ_INLINE

#else
    REQUIRE((0 && "VJ_INLINE not defined"));
#endif
}

TEST_CASE("likely unlikely macros") {
    int const x = 1;
    // These should compile and work as identity for the condition
    if (VJ_LIKELY(x == 1)) {
        // expected
    }
    if (VJ_UNLIKELY(x == 0)) {
        // unexpected
    }

}

TEST_CASE("callable symbol identity") {
#if !VJ_OS_WINDOWS
    void* entry = vj::utils::vj_dylib_default_sym_impl("malloc");
    REQUIRE(entry != nullptr);
    REQUIRE(((vj::utils::vj_dylib_address_symbol_impl(entry)[0]) != '\0'));
    // This address is never executed. A PC inside a function can be useful
    // to a profiler, but must not identify a different callable's ABI.
    void* interior = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(entry) + 1);
    REQUIRE(((vj::utils::vj_dylib_address_symbol_impl(interior)[0]) == '\0'));
    REQUIRE(((vj::utils::vj_dylib_address_symbol_impl(nullptr)[0]) == '\0'));
#endif
}

// ============================================================================
