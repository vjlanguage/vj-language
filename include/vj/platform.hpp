/**
 * VJ Language Platform Abstraction Layer
 * 
 * Provides unified cross-platform support for:
 * - OS detection (Windows, macOS, Linux, BSD, etc.)
 * - Architecture detection (x86_64, aarch64, arm, etc.)
 * - Path handling (separators, max length)
 * - Threading primitives (mutex, thread-local storage)
 * - Time functions (high-resolution timing)
 * - Dynamic library loading
 * - Socket networking
 * - File system operations
 * - Terminal/console handling
 */

#ifndef VJ_PLATFORM_HPP
#define VJ_PLATFORM_HPP

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

// =============================================================================
// Platform Detection
// =============================================================================

// Operating System Detection
#if defined(_WIN32) || defined(_WIN64) || defined(__CYGWIN__)
    #define VJ_OS_WINDOWS 1
    #define VJ_OS_NAME "Windows"
#elif defined(__APPLE__) && defined(__MACH__)
    #include <TargetConditionals.h>
    #if TARGET_OS_MAC
        #define VJ_OS_MACOS 1
        #define VJ_OS_NAME "macOS"
    #elif TARGET_OS_IPHONE
        #define VJ_OS_IOS 1
        #define VJ_OS_NAME "iOS"
    #endif
    #define VJ_OS_APPLE 1
#elif defined(__linux__)
    #define VJ_OS_LINUX 1
    #define VJ_OS_NAME "Linux"
#elif defined(__FreeBSD__)
    #define VJ_OS_FREEBSD 1
    #define VJ_OS_BSD 1
    #define VJ_OS_NAME "FreeBSD"
#elif defined(__OpenBSD__)
    #define VJ_OS_OPENBSD 1
    #define VJ_OS_BSD 1
    #define VJ_OS_NAME "OpenBSD"
#elif defined(__NetBSD__)
    #define VJ_OS_NETBSD 1
    #define VJ_OS_BSD 1
    #define VJ_OS_NAME "NetBSD"
#elif defined(__unix__)
    #define VJ_OS_UNIX 1
    #define VJ_OS_NAME "Unix"
#else
    #define VJ_OS_UNKNOWN 1
    #define VJ_OS_NAME "Unknown"
#endif

// POSIX-like systems (includes macOS, Linux, BSD)
#if defined(VJ_OS_MACOS) || defined(VJ_OS_LINUX) || defined(VJ_OS_BSD) || defined(VJ_OS_UNIX)
    #define VJ_OS_POSIX 1
#endif

// Architecture Detection
#if defined(__x86_64__) || defined(_M_X64) || defined(__amd64__)
    #define VJ_ARCH_X86_64 1
    #define VJ_ARCH_NAME "x86_64"
    #define VJ_ARCH_BITS 64
#elif defined(__i386__) || defined(_M_IX86) || defined(__i686__)
    #define VJ_ARCH_X86 1
    #define VJ_ARCH_NAME "x86"
    #define VJ_ARCH_BITS 32
#elif defined(__aarch64__) || defined(_M_ARM64)
    #define VJ_ARCH_ARM64 1
    #define VJ_ARCH_NAME "aarch64"
    #define VJ_ARCH_BITS 64
#elif defined(__arm__) || defined(_M_ARM)
    #define VJ_ARCH_ARM 1
    #define VJ_ARCH_NAME "arm"
    #define VJ_ARCH_BITS 32
#elif defined(__riscv)
    #if __riscv_xlen == 64
        #define VJ_ARCH_RISCV64 1
        #define VJ_ARCH_NAME "riscv64"
        #define VJ_ARCH_BITS 64
    #else
        #define VJ_ARCH_RISCV32 1
        #define VJ_ARCH_NAME "riscv32"
        #define VJ_ARCH_BITS 32
    #endif
#elif defined(__wasm32__) || defined(__wasm__)
    #define VJ_ARCH_WASM 1
    #define VJ_ARCH_NAME "wasm32"
    #define VJ_ARCH_BITS 32
#else
    #define VJ_ARCH_UNKNOWN 1
    #define VJ_ARCH_NAME "unknown"
    #define VJ_ARCH_BITS 0
#endif

// Endianness Detection
#if defined(__BYTE_ORDER__) && defined(__ORDER_BIG_ENDIAN__)
    #if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
        #define VJ_BIG_ENDIAN 1
    #else
        #define VJ_LITTLE_ENDIAN 1
    #endif
#elif defined(VJ_OS_WINDOWS)
    #define VJ_LITTLE_ENDIAN 1  // Windows is always little-endian
#else
    #define VJ_LITTLE_ENDIAN 1  // Assume little-endian
#endif

// Compiler Detection
#if defined(__clang__)
    #define VJ_COMPILER_CLANG 1
    #define VJ_COMPILER_NAME "Clang"
#elif defined(__GNUC__)
    #define VJ_COMPILER_GCC 1
    #define VJ_COMPILER_NAME "GCC"
#elif defined(_MSC_VER)
    #define VJ_COMPILER_MSVC 1
    #define VJ_COMPILER_NAME "MSVC"
#elif defined(__INTEL_COMPILER)
    #define VJ_COMPILER_ICC 1
    #define VJ_COMPILER_NAME "ICC"
#else
    #define VJ_COMPILER_UNKNOWN 1
    #define VJ_COMPILER_NAME "Unknown"
#endif

// =============================================================================
// Path Handling
// =============================================================================

#ifdef VJ_OS_WINDOWS
    #define VJ_PATH_SEP '\\'
    #define VJ_PATH_SEP_STR "\\"
    #define VJ_PATH_LIST_SEP ';'
    #define VJ_PATH_MAX 260
    #define VJ_LINE_END "\r\n"
#else
    #define VJ_PATH_SEP '/'
    #define VJ_PATH_SEP_STR "/"
    #define VJ_PATH_LIST_SEP ':'
    #define VJ_PATH_MAX 4096
    #define VJ_LINE_END "\n"
#endif

// =============================================================================
// Thread-Local Storage
// =============================================================================

#ifdef VJ_OS_WINDOWS
    #define VJ_THREAD_LOCAL __declspec(thread)
#elif defined(VJ_COMPILER_GCC) || defined(VJ_COMPILER_CLANG)
    #define VJ_THREAD_LOCAL __thread
#elif __STDC_VERSION__ >= 201112L
    #define VJ_THREAD_LOCAL _Thread_local
#else
    #define VJ_THREAD_LOCAL
    #warning "Thread-local storage not supported on this platform"
#endif

// =============================================================================
// Function Attributes
// =============================================================================

// Force inline
#ifdef VJ_COMPILER_MSVC
    #define VJ_INLINE __forceinline
    #define VJ_NOINLINE __declspec(noinline)
#elif defined(VJ_COMPILER_GCC) || defined(VJ_COMPILER_CLANG)
    #define VJ_INLINE __attribute__((always_inline)) inline
    #define VJ_NOINLINE __attribute__((noinline))
#else
    #define VJ_INLINE inline
    #define VJ_NOINLINE
#endif

// JIT entry points are generated after the C++ compilation unit has been
// instrumented. Function sanitizer metadata cannot be emitted into those
// runtime-generated entry mappings, so the explicit ABI boundary must opt out
// of only the indirect-call check while retaining the rest of the sanitizer
// coverage in the surrounding VM code.
#if defined(VJ_COMPILER_GCC) || defined(VJ_COMPILER_CLANG)
    #define VJ_JIT_ENTRY_NO_SANITIZE_FUNCTION __attribute__((no_sanitize("function")))
#else
    #define VJ_JIT_ENTRY_NO_SANITIZE_FUNCTION
#endif

// Export/Import for shared libraries
#ifdef VJ_OS_WINDOWS
    #ifdef VJ_BUILD_DLL
        #define VJ_API __declspec(dllexport)
    #elif defined(VJ_USE_DLL)
        #define VJ_API __declspec(dllimport)
    #else
        #define VJ_API
    #endif
#else
    #if defined(VJ_COMPILER_GCC) || defined(VJ_COMPILER_CLANG)
        #define VJ_API __attribute__((visibility("default")))
    #else
        #define VJ_API
    #endif
#endif

// Unused parameter/variable
#define VJ_UNUSED(x) (void)(x)

// Likely/unlikely branch hints
#if defined(VJ_COMPILER_GCC) || defined(VJ_COMPILER_CLANG)
    #define VJ_LIKELY(x)   __builtin_expect(!!(x), 1)
    #define VJ_UNLIKELY(x) __builtin_expect(!!(x), 0)
#else
    #define VJ_LIKELY(x)   (x)
    #define VJ_UNLIKELY(x) (x)
#endif

// =============================================================================
// Platform Info Types
// =============================================================================

enum VjPlatformOS {
    VJ_PLATFORM_OS_UNKNOWN = 0,
    VJ_PLATFORM_OS_WINDOWS,
    VJ_PLATFORM_OS_MACOS,
    VJ_PLATFORM_OS_LINUX,
    VJ_PLATFORM_OS_FREEBSD,
    VJ_PLATFORM_OS_OPENBSD,
    VJ_PLATFORM_OS_NETBSD,
    VJ_PLATFORM_OS_IOS,
    VJ_PLATFORM_OS_ANDROID
};

enum VjPlatformArch {
    VJ_PLATFORM_ARCH_UNKNOWN = 0,
    VJ_PLATFORM_ARCH_X86,
    VJ_PLATFORM_ARCH_X86_64,
    VJ_PLATFORM_ARCH_ARM,
    VJ_PLATFORM_ARCH_ARM64,
    VJ_PLATFORM_ARCH_RISCV32,
    VJ_PLATFORM_ARCH_RISCV64,
    VJ_PLATFORM_ARCH_WASM
};

struct VjPlatformInfo {
    VjPlatformOS os;
    VjPlatformArch arch;
    const char* os_name;
    const char* arch_name;
    int arch_bits;
    bool is_posix;
    bool is_little_endian;
};

// =============================================================================
// Mutex/Lock Abstraction
// =============================================================================

#ifdef VJ_OS_WINDOWS
    typedef void* VjPlatformMutex;       // CRITICAL_SECTION*
    typedef void* VjRWLock;      // SRWLOCK*
    typedef void* VjPlatformCondVar;     // CONDITION_VARIABLE*
#else
    #include <pthread.h>
    typedef pthread_mutex_t VjPlatformMutex;
    typedef pthread_rwlock_t VjRWLock;
    typedef pthread_cond_t VjPlatformCondVar;
#endif

// =============================================================================
// Dynamic Library Abstraction
// =============================================================================

#ifdef VJ_OS_WINDOWS
    typedef void* VjDylib;       // HMODULE
    #define VJ_DYLIB_EXT ".dll"
#elif defined(VJ_OS_MACOS)
    typedef void* VjDylib;
    #define VJ_DYLIB_EXT ".dylib"
#else
    typedef void* VjDylib;
    #define VJ_DYLIB_EXT ".so"
#endif

// =============================================================================
// Socket Abstraction
// =============================================================================

#ifdef VJ_OS_WINDOWS
    typedef uintptr_t VjSocket;
    #define VJ_INVALID_SOCKET ((VjSocket)(~0))
#else
    typedef int VjSocket;
    #define VJ_INVALID_SOCKET (-1)
#endif

// =============================================================================
// Platform Functions
// =============================================================================

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Get platform information at runtime
 */
VJ_API VjPlatformInfo vj_platform_get_info(void);

/**
 * Get platform name string (e.g., "macOS x86_64")
 */
VJ_API const char* vj_platform_get_name(void);

/**
 * Get number of CPU cores
 */
VJ_API int vj_platform_get_cpu_count(void);

/**
 * Get system memory size in bytes
 */
VJ_API uint64_t vj_platform_get_memory_size(void);

/**
 * Get current process RSS (Resident Set Size) in bytes
 * Returns the physical memory currently used by this process
 */
VJ_API uint64_t vj_platform_get_current_rss(void);

/**
 * Get current process ID
 */
VJ_API uint32_t vj_platform_get_pid(void);

/**
 * Get high-resolution time in nanoseconds
 */
VJ_API uint64_t vj_platform_get_time_ns(void);

/**
 * Get monotonic time in milliseconds (for elapsed time)
 */
VJ_API uint64_t vj_platform_get_time_ms(void);

/**
 * Sleep for specified milliseconds
 */
VJ_API void vj_platform_sleep_ms(uint32_t ms);

/**
 * Get environment variable
 */
VJ_API const char* vj_platform_getenv(const char* name);

/**
 * Set environment variable
 */
VJ_API bool vj_platform_setenv(const char* name, const char* value);

/**
 * Return the monotonic generation of mutations made through the platform
 * environment boundary.
 */
VJ_API uint64_t vj_platform_environment_generation(void);

/**
 * Get home directory path
 */
VJ_API const char* vj_platform_get_home_dir(void);

/**
 * Get temp directory path
 */
VJ_API const char* vj_platform_get_temp_dir(void);

/**
 * Get executable path
 */
VJ_API const char* vj_platform_get_exe_path(void);

// =============================================================================
// Mutex Functions
// =============================================================================

VJ_API bool vj_mutex_init(VjPlatformMutex* mutex);
VJ_API void vj_mutex_destroy(VjPlatformMutex* mutex);
VJ_API void vj_mutex_lock(VjPlatformMutex* mutex);
VJ_API bool vj_mutex_trylock(VjPlatformMutex* mutex);
VJ_API void vj_mutex_unlock(VjPlatformMutex* mutex);

VJ_API bool vj_rwlock_init(VjRWLock* lock);
VJ_API void vj_rwlock_destroy(VjRWLock* lock);
VJ_API void vj_rwlock_rdlock(VjRWLock* lock);
VJ_API void vj_rwlock_wrlock(VjRWLock* lock);
VJ_API void vj_rwlock_unlock(VjRWLock* lock);

VJ_API bool vj_condvar_init(VjPlatformCondVar* cv);
VJ_API void vj_condvar_destroy(VjPlatformCondVar* cv);
VJ_API void vj_condvar_wait(VjPlatformCondVar* cv, VjPlatformMutex* mutex);
VJ_API bool vj_condvar_timedwait(VjPlatformCondVar* cv, VjPlatformMutex* mutex, uint32_t timeout_ms);
VJ_API void vj_condvar_signal(VjPlatformCondVar* cv);
VJ_API void vj_condvar_broadcast(VjPlatformCondVar* cv);

// =============================================================================
// Dynamic Library Functions
// =============================================================================

VJ_API VjDylib vj_dylib_open(const char* path);
VJ_API void vj_dylib_close(VjDylib lib);
VJ_API void* vj_dylib_sym(VjDylib lib, const char* name);
VJ_API const char* vj_dylib_error(void);

// =============================================================================
// Socket Functions
// =============================================================================

VJ_API bool vj_socket_init(void);
VJ_API void vj_socket_cleanup(void);
VJ_API VjSocket vj_socket_create(int domain, int type, int protocol);
VJ_API void vj_socket_close(VjSocket sock);
VJ_API bool vj_socket_set_nonblocking(VjSocket sock, bool nonblocking);
VJ_API bool vj_socket_set_reuseaddr(VjSocket sock, bool reuse);
VJ_API int vj_socket_error(void);

// =============================================================================
// File System Functions  
// =============================================================================

VJ_API bool vj_path_exists(const char* path);
VJ_API bool vj_path_is_file(const char* path);
VJ_API bool vj_path_is_dir(const char* path);
VJ_API bool vj_path_mkdir(const char* path);
VJ_API bool vj_path_mkdir_recursive(const char* path);
VJ_API bool vj_path_remove(const char* path);
VJ_API char* vj_platform_path_normalize(const char* path);
VJ_API char* vj_platform_path_join(const char* base, const char* name);
VJ_API char* vj_platform_path_dirname(const char* path);
VJ_API const char* vj_platform_path_basename(const char* path);
VJ_API const char* vj_platform_path_extension(const char* path);

// =============================================================================
// Terminal/Console Functions
// =============================================================================

VJ_API bool vj_term_is_tty(int fd);
VJ_API bool vj_term_supports_color(void);
VJ_API int vj_term_get_width(void);
VJ_API int vj_term_get_height(void);

#ifdef __cplusplus
}
#endif

#endif /* VJ_PLATFORM_H */
