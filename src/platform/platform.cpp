/**
 * VJ Language Platform Implementation
 * 
 * Cross-platform implementations for OS-specific functionality.
 */

#include <cstdint>
#include <ctime>
#include "../utils/vj_alloc.hpp"
#include "vj/utils/platform_impl.hpp"
#include "vj/utils/raii_guards.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <climits>
#include <cerrno>
#include <atomic>

// =============================================================================
// Platform-Specific Headers
// =============================================================================

#ifdef VJ_OS_WINDOWS
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
    #include <bcrypt.h>
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #include <shlobj.h>
    #include <io.h>
    #include <direct.h>
    #include <psapi.h>
    #pragma comment(lib, "ws2_32.lib")
    #pragma comment(lib, "psapi.lib")
#else
    #include <unistd.h>
    #include <sys/stat.h>
    #include <sys/socket.h>
    #include <fcntl.h>
    #include <dlfcn.h>
    #include <pwd.h>
    #include <pthread.h>
    #include <sys/ioctl.h>
#endif

#ifdef VJ_OS_MACOS
    #include <mach/mach_init.h>
    #include <mach/kern_return.h>
    #include <mach/message.h>
    #include <mach/mach_time.h>
    #include <mach-o/dyld.h>
    #include <sys/sysctl.h>
    #include <mach/task.h>
#endif

#ifdef VJ_OS_LINUX
    #include <sys/sysinfo.h>
    #include <linux/limits.h>
    #include <sys/resource.h>
#endif

namespace vj::utils {

namespace {
std::atomic<uint64_t> g_environment_generation{0};
}

// =============================================================================
// Platform Info
// =============================================================================

VjPlatformInfo vj_platform_get_info_impl(void) {
    VjPlatformInfo info = {};
    
#ifdef VJ_OS_WINDOWS
    info.os = VJ_PLATFORM_OS_WINDOWS;
    info.os_name = "Windows";
    info.is_posix = false;
#elif defined(VJ_OS_MACOS)
    info.os = VJ_PLATFORM_OS_MACOS;
    info.os_name = "macOS";
    info.is_posix = true;
#elif defined(VJ_OS_LINUX)
    info.os = VJ_PLATFORM_OS_LINUX;
    info.os_name = "Linux";
    info.is_posix = true;
#elif defined(VJ_OS_FREEBSD)
    info.os = VJ_PLATFORM_OS_FREEBSD;
    info.os_name = "FreeBSD";
    info.is_posix = true;
#else
    info.os = VJ_PLATFORM_OS_UNKNOWN;
    info.os_name = "Unknown";
    info.is_posix = false;
#endif

#ifdef VJ_ARCH_X86_64
    info.arch = VJ_PLATFORM_ARCH_X86_64;
    info.arch_name = "x86_64";
    info.arch_bits = 64;
#elif defined(VJ_ARCH_X86)
    info.arch = VJ_PLATFORM_ARCH_X86;
    info.arch_name = "x86";
    info.arch_bits = 32;
#elif defined(VJ_ARCH_ARM64)
    info.arch = VJ_PLATFORM_ARCH_ARM64;
    info.arch_name = "aarch64";
    info.arch_bits = 64;
#elif defined(VJ_ARCH_ARM)
    info.arch = VJ_PLATFORM_ARCH_ARM;
    info.arch_name = "arm";
    info.arch_bits = 32;
#else
    info.arch = VJ_PLATFORM_ARCH_UNKNOWN;
    info.arch_name = "unknown";
    info.arch_bits = sizeof(void*) * 8;
#endif

#ifdef VJ_LITTLE_ENDIAN
    info.is_little_endian = true;
#else
    info.is_little_endian = false;
#endif

    return info;
}

static char s_platform_name[64] = {};

const char* vj_platform_get_name_impl(void) {
    if (s_platform_name[0] == '\0') {
        VjPlatformInfo const info = vj_platform_get_info_impl();
        snprintf(s_platform_name, sizeof(s_platform_name), 
                 "%s %s", info.os_name, info.arch_name);
    }
    return s_platform_name;
}

// =============================================================================
// System Information
// =============================================================================

int vj_platform_get_cpu_count_impl(void) {
#ifdef VJ_OS_WINDOWS
    SYSTEM_INFO sysinfo;
    GetSystemInfo(&sysinfo);
    return (int)sysinfo.dwNumberOfProcessors;
#elif defined(VJ_OS_MACOS)
    int count;
    size_t size = sizeof(count);
    if (sysctlbyname("hw.ncpu", &count, &size, nullptr, 0) == 0) {
        return count;
    }
    return 1;
#elif defined(VJ_OS_LINUX) || defined(VJ_OS_BSD)
    long nprocs = sysconf(_SC_NPROCESSORS_ONLN);
    return nprocs > 0 ? (int)nprocs : 1;
#else
    return 1;
#endif
}

uint64_t vj_platform_get_memory_size_impl(void) {
#ifdef VJ_OS_WINDOWS
    MEMORYSTATUSEX status;
    status.dwLength = sizeof(status);
    if (GlobalMemoryStatusEx(&status)) {
        return status.ullTotalPhys;
    }
    return 0;
#elif defined(VJ_OS_MACOS)
    int64_t size;
    size_t len = sizeof(size);
    if (sysctlbyname("hw.memsize", &size, &len, nullptr, 0) == 0) {
        return (uint64_t)size;
    }
    return 0;
#elif defined(VJ_OS_LINUX)
    struct sysinfo info;
    if (sysinfo(&info) == 0) {
        return (uint64_t)info.totalram * info.mem_unit;
    }
    return 0;
#else
    long pages = sysconf(_SC_PHYS_PAGES);
    long page_size = sysconf(_SC_PAGE_SIZE);
    if (pages > 0 && page_size > 0) {
        return (uint64_t)pages * (uint64_t)page_size;
    }
    return 0;
#endif
}

uint64_t vj_platform_get_current_rss_impl(void) {
#ifdef VJ_OS_WINDOWS
    PROCESS_MEMORY_COUNTERS pmc;
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        return (uint64_t)pmc.WorkingSetSize;
    }
    return 0;
#elif defined(VJ_OS_MACOS)
    struct mach_task_basic_info info;
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO,
                  (task_info_t)&info, &count) == KERN_SUCCESS) {
        return (uint64_t)info.resident_size;
    }
    return 0;
#elif defined(VJ_OS_LINUX)
    long rss = 0;
    vj::utils::FileHandle fp("/proc/self/statm", "r");
    if (fp) {
        if (fscanf(fp.get(), "%*s%ld", &rss) == 1) {
            long page_size = sysconf(_SC_PAGESIZE);
            return (uint64_t)rss * (uint64_t)page_size;
        }
    }
    // Fallback to getrusage
    struct rusage usage;
    if (getrusage(RUSAGE_SELF, &usage) == 0) {
        return (uint64_t)usage.ru_maxrss * 1024ULL; // Linux uses KB
    }
    return 0;
#else
    struct rusage usage;
    if (getrusage(RUSAGE_SELF, &usage) == 0) {
        return (uint64_t)usage.ru_maxrss; // BSD/macOS uses bytes
    }
    return 0;
#endif
}

uint32_t vj_platform_get_pid_impl(void) {
#ifdef VJ_OS_WINDOWS
    return (uint32_t)GetCurrentProcessId();
#else
    return (uint32_t)getpid();
#endif
}

// =============================================================================
// Time Functions
// =============================================================================

uint64_t vj_platform_get_time_ns_impl(void) {
#ifdef VJ_OS_WINDOWS
    static LARGE_INTEGER frequency = {};
    static bool initialized = false;
    
    if (!initialized) {
        QueryPerformanceFrequency(&frequency);
        initialized = true;
    }
    
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    
    // Convert to nanoseconds
    return (uint64_t)(counter.QuadPart * 1000000000LL / frequency.QuadPart);
#elif defined(VJ_OS_MACOS)
    static mach_timebase_info_data_t timebase = {};
    static bool initialized = false;
    
    if (!initialized) {
        mach_timebase_info(&timebase);
        initialized = true;
    }

    uint64_t const time = mach_absolute_time();
    return time * timebase.numer / timebase.denom;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
#endif
}

uint64_t vj_platform_get_time_ms_impl(void) {
    return vj_platform_get_time_ns_impl() / 1000000ULL;
}

void vj_platform_sleep_ms_impl(uint32_t ms) {
#ifdef VJ_OS_WINDOWS
    Sleep(ms);
#else
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, nullptr);
#endif
}

// =============================================================================
// Environment
// =============================================================================

const char* vj_platform_getenv_impl(const char* name) {
    // The platform boundary centralizes process-environment access. Callers
    // use this wrapper so the portability/thread-safety policy stays local.
    return getenv(name); // NOLINT(concurrency-mt-unsafe)
}

bool vj_platform_setenv_impl(const char* name, const char* value) {
#ifdef VJ_OS_WINDOWS
    char buf[4096];
    snprintf(buf, sizeof(buf), "%s=%s", name, value);
    const bool success = _putenv(buf) == 0;
#else
    const bool success = setenv(name, value, 1) == 0; // NOLINT(concurrency-mt-unsafe)
#endif
    if (success) g_environment_generation.fetch_add(1, std::memory_order_relaxed);
    return success;
}

uint64_t vj_platform_environment_generation_impl(void) {
    return g_environment_generation.load(std::memory_order_relaxed);
}

static char s_home_dir[VJ_PATH_MAX] = {};

const char* vj_platform_get_home_dir_impl(void) {
    if (s_home_dir[0] != '\0') return s_home_dir;
    
#ifdef VJ_OS_WINDOWS
    const char* home = getenv("USERPROFILE");
    if (home) {
        strncpy(s_home_dir, home, sizeof(s_home_dir) - 1);
        return s_home_dir;
    }
    
    // Fallback to HOMEDRIVE + HOMEPATH
    const char* drive = getenv("HOMEDRIVE");
    const char* path = getenv("HOMEPATH");
    if (drive && path) {
        snprintf(s_home_dir, sizeof(s_home_dir), "%s%s", drive, path);
        return s_home_dir;
    }
#else
    const char* home = vj_platform_getenv_impl("HOME");
    if (home) {
        strncpy(s_home_dir, home, sizeof(s_home_dir) - 1);
        return s_home_dir;
    }
    
    // Fallback to passwd entry
    struct passwd passwd_entry = {};
    struct passwd* passwd_result = nullptr;
    char passwd_buffer[16384];
    if (getpwuid_r(getuid(), &passwd_entry, passwd_buffer, sizeof(passwd_buffer),
                   &passwd_result) == 0 &&
        passwd_result && passwd_result->pw_dir) {
        strncpy(s_home_dir, passwd_result->pw_dir, sizeof(s_home_dir) - 1);
        return s_home_dir;
    }
#endif
    
    return ".";
}

static char s_temp_dir[VJ_PATH_MAX] = {};

const char* vj_platform_get_temp_dir_impl(void) {
    if (s_temp_dir[0] != '\0') return s_temp_dir;
    
#ifdef VJ_OS_WINDOWS
    DWORD len = GetTempPathA(sizeof(s_temp_dir), s_temp_dir);
    if (len > 0 && len < sizeof(s_temp_dir)) {
        // Remove trailing backslash
        if (s_temp_dir[len - 1] == '\\') {
            s_temp_dir[len - 1] = '\0';
        }
        return s_temp_dir;
    }
#else
    const char* tmp = vj_platform_getenv_impl("TMPDIR");
    if (!tmp) tmp = vj_platform_getenv_impl("TMP");
    if (!tmp) tmp = vj_platform_getenv_impl("TEMP");
    if (!tmp) tmp = "/tmp";
    
    strncpy(s_temp_dir, tmp, sizeof(s_temp_dir) - 1);
    
    // Remove trailing slash
    size_t const len = strlen(s_temp_dir);
    if (len > 1 && s_temp_dir[len - 1] == '/') {
        s_temp_dir[len - 1] = '\0';
    }
    return s_temp_dir;
#endif
    
    return "/tmp";
}

static char s_exe_path[VJ_PATH_MAX] = {};

const char* vj_platform_get_exe_path_impl(void) {
    if (s_exe_path[0] != '\0') return s_exe_path;
    
#ifdef VJ_OS_WINDOWS
    DWORD len = GetModuleFileNameA(nullptr, s_exe_path, sizeof(s_exe_path));
    if (len > 0 && len < sizeof(s_exe_path)) {
        return s_exe_path;
    }
#elif defined(VJ_OS_MACOS)
    uint32_t size = sizeof(s_exe_path);
    if (_NSGetExecutablePath(s_exe_path, &size) == 0) {
        // Resolve symlinks
        char resolved[VJ_PATH_MAX];
        if (realpath(s_exe_path, resolved)) {
            strncpy(s_exe_path, resolved, sizeof(s_exe_path) - 1);
        }
        return s_exe_path;
    }
#elif defined(VJ_OS_LINUX)
    ssize_t len = readlink("/proc/self/exe", s_exe_path, sizeof(s_exe_path) - 1);
    if (len > 0) {
        s_exe_path[len] = '\0';
        return s_exe_path;
    }
#elif defined(VJ_OS_FREEBSD)
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PATHNAME, -1};
    size_t size = sizeof(s_exe_path);
    if (sysctl(mib, 4, s_exe_path, &size, nullptr, 0) == 0) {
        return s_exe_path;
    }
#endif
    
    return nullptr;
}

// =============================================================================
// Mutex Implementation
// =============================================================================

#ifdef VJ_OS_WINDOWS

bool vj_mutex_init_impl(VjPlatformMutex* mutex) {
    CRITICAL_SECTION* cs = static_cast<CRITICAL_SECTION*>(vj_heap_alloc(sizeof(CRITICAL_SECTION)));
    if (!cs) return false;
    InitializeCriticalSection(cs);
    *mutex = cs;
    return true;
}

void vj_mutex_destroy_impl(VjPlatformMutex* mutex) {
    if (mutex && *mutex) {
        DeleteCriticalSection((CRITICAL_SECTION*)*mutex);
        vj_heap_free(*mutex);
        *mutex = nullptr;
    }
}

void vj_mutex_lock_impl(VjPlatformMutex* mutex) {
    if (mutex && *mutex) {
        EnterCriticalSection((CRITICAL_SECTION*)*mutex);
    }
}

bool vj_mutex_trylock_impl(VjPlatformMutex* mutex) {
    if (mutex && *mutex) {
        return TryEnterCriticalSection((CRITICAL_SECTION*)*mutex) != 0;
    }
    return false;
}

void vj_mutex_unlock_impl(VjPlatformMutex* mutex) {
    if (mutex && *mutex) {
        LeaveCriticalSection((CRITICAL_SECTION*)*mutex);
    }
}

bool vj_rwlock_init_impl(VjRWLock* lock) {
    SRWLOCK* rw = static_cast<SRWLOCK*>(vj_heap_alloc(sizeof(SRWLOCK)));
    if (!rw) return false;
    InitializeSRWLock(rw);
    *lock = rw;
    return true;
}

void vj_rwlock_destroy_impl(VjRWLock* lock) {
    if (lock && *lock) {
        vj_heap_free(*lock);
        *lock = nullptr;
    }
}

void vj_rwlock_rdlock_impl(VjRWLock* lock) {
    if (lock && *lock) {
        AcquireSRWLockShared((SRWLOCK*)*lock);
    }
}

void vj_rwlock_wrlock_impl(VjRWLock* lock) {
    if (lock && *lock) {
        AcquireSRWLockExclusive((SRWLOCK*)*lock);
    }
}

void vj_rwlock_unlock_impl(VjRWLock* lock) {
    // Note: SRWLock doesn't distinguish between read/write unlock
    // Caller must track whether read or write lock was held
    if (lock && *lock) {
        ReleaseSRWLockExclusive((SRWLOCK*)*lock);
    }
}

bool vj_condvar_init_impl(VjPlatformCondVar* cv) {
    CONDITION_VARIABLE* cond = static_cast<CONDITION_VARIABLE*>(vj_heap_alloc(sizeof(CONDITION_VARIABLE)));
    if (!cond) return false;
    InitializeConditionVariable(cond);
    *cv = cond;
    return true;
}

void vj_condvar_destroy_impl(VjPlatformCondVar* cv) {
    if (cv && *cv) {
        vj_heap_free(*cv);
        *cv = nullptr;
    }
}

void vj_condvar_wait_impl(VjPlatformCondVar* cv, VjPlatformMutex* mutex) {
    if (cv && *cv && mutex && *mutex) {
        SleepConditionVariableCS((CONDITION_VARIABLE*)*cv, 
                                  (CRITICAL_SECTION*)*mutex, INFINITE);
    }
}

bool vj_condvar_timedwait_impl(VjPlatformCondVar* cv, VjPlatformMutex* mutex, uint32_t timeout_ms) {
    if (cv && *cv && mutex && *mutex) {
        return SleepConditionVariableCS((CONDITION_VARIABLE*)*cv,
                                        (CRITICAL_SECTION*)*mutex,
                                        timeout_ms) != 0;
    }
    return false;
}

void vj_condvar_signal_impl(VjPlatformCondVar* cv) {
    if (cv && *cv) {
        WakeConditionVariable((CONDITION_VARIABLE*)*cv);
    }
}

void vj_condvar_broadcast_impl(VjPlatformCondVar* cv) {
    if (cv && *cv) {
        WakeAllConditionVariable((CONDITION_VARIABLE*)*cv);
    }
}

#else // POSIX

bool vj_mutex_init_impl(VjPlatformMutex* mutex) {
    return pthread_mutex_init(mutex, nullptr) == 0;
}

void vj_mutex_destroy_impl(VjPlatformMutex* mutex) {
    if (mutex) pthread_mutex_destroy(mutex);
}

void vj_mutex_lock_impl(VjPlatformMutex* mutex) {
    if (mutex) pthread_mutex_lock(mutex);
}

bool vj_mutex_trylock_impl(VjPlatformMutex* mutex) {
    return (mutex != nullptr) && pthread_mutex_trylock(mutex) == 0;
}

void vj_mutex_unlock_impl(VjPlatformMutex* mutex) {
    if (mutex) pthread_mutex_unlock(mutex);
}

bool vj_rwlock_init_impl(VjRWLock* lock) {
    return pthread_rwlock_init(lock, nullptr) == 0;
}

void vj_rwlock_destroy_impl(VjRWLock* lock) {
    if (lock) pthread_rwlock_destroy(lock);
}

void vj_rwlock_rdlock_impl(VjRWLock* lock) {
    if (lock) pthread_rwlock_rdlock(lock);
}

void vj_rwlock_wrlock_impl(VjRWLock* lock) {
    if (lock) pthread_rwlock_wrlock(lock);
}

void vj_rwlock_unlock_impl(VjRWLock* lock) {
    if (lock) pthread_rwlock_unlock(lock);
}

bool vj_condvar_init_impl(VjPlatformCondVar* cv) {
    return pthread_cond_init(cv, nullptr) == 0;
}

void vj_condvar_destroy_impl(VjPlatformCondVar* cv) {
    if (cv) pthread_cond_destroy(cv);
}

void vj_condvar_wait_impl(VjPlatformCondVar* cv, VjPlatformMutex* mutex) {
    if (cv && mutex) pthread_cond_wait(cv, mutex);
}

bool vj_condvar_timedwait_impl(VjPlatformCondVar* cv, VjPlatformMutex* mutex, uint32_t timeout_ms) {
    if (!cv || !mutex) return false;
    
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += timeout_ms / 1000;
    ts.tv_nsec += (timeout_ms % 1000) * 1000000L;
    if (ts.tv_nsec >= 1000000000L) {
        ts.tv_sec++;
        ts.tv_nsec -= 1000000000L;
    }
    
    return pthread_cond_timedwait(cv, mutex, &ts) == 0;
}

void vj_condvar_signal_impl(VjPlatformCondVar* cv) {
    if (cv) pthread_cond_signal(cv);
}

void vj_condvar_broadcast_impl(VjPlatformCondVar* cv) {
    if (cv) pthread_cond_broadcast(cv);
}

#endif

// =============================================================================
// Dynamic Library Implementation
// =============================================================================

#ifdef VJ_OS_WINDOWS

VjDylib vj_dylib_open_impl(const char* path) {
    return (VjDylib)LoadLibraryA(path);
}

void vj_dylib_close_impl(VjDylib lib) {
    if (lib) FreeLibrary((HMODULE)lib);
}

void* vj_dylib_sym_impl(VjDylib lib, const char* name) {
    if (!lib) return nullptr;
    return (void*)GetProcAddress((HMODULE)lib, name);
}

void* vj_dylib_default_sym_impl(const char* name) {
    if (!name) return nullptr;
    return (void*)GetProcAddress(GetModuleHandleA(nullptr), name);
}

bool vj_dylib_address_is_symbol_impl(const void* /*address*/) {
    return false;
}

const char* vj_dylib_address_symbol_impl(const void* /*address*/) {
    return "";
}

static char s_dylib_error[256] = {};

const char* vj_dylib_error_impl(void) {
    DWORD err = GetLastError();
    if (err == 0) return nullptr;
    
    FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                   nullptr, err, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
                   s_dylib_error, sizeof(s_dylib_error), nullptr);
    return s_dylib_error;
}

#else // POSIX

VjDylib vj_dylib_open_impl(const char* path) {
    return dlopen(path, RTLD_NOW | RTLD_LOCAL);
}

void vj_dylib_close_impl(VjDylib lib) {
    if (lib) dlclose(lib);
}

void* vj_dylib_sym_impl(VjDylib lib, const char* name) {
    if (!lib) return nullptr;
    return dlsym(lib, name);
}

void* vj_dylib_default_sym_impl(const char* name) {
    if (!name) return nullptr;
    return dlsym(RTLD_DEFAULT, name);
}

bool vj_dylib_address_is_symbol_impl(const void* address) {
    if (!address) return false;
    Dl_info info;
    return dladdr(address, &info) != 0 && info.dli_saddr != nullptr;
}

const char* vj_dylib_address_symbol_impl(const void* address) {
    if (!address) return "";
    Dl_info info;
    // dladdr also describes interior PCs and hidden functions using a nearby
    // visible symbol. Only an exact entry identifies a callable's ABI.
    if (dladdr(address, &info) == 0 || info.dli_saddr != address ||
        !info.dli_sname || !info.dli_sname[0]) return "";
    return info.dli_sname;
}

const char* vj_dylib_error_impl(void) {
    return dlerror(); // NOLINT(concurrency-mt-unsafe): POSIX defines this state per thread.
}

#endif

// =============================================================================
// Socket Implementation
// =============================================================================

#ifdef VJ_OS_WINDOWS

static bool s_winsock_initialized = false;

bool vj_socket_init_impl(void) {
    if (s_winsock_initialized) return true;
    
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        return false;
    }
    s_winsock_initialized = true;
    return true;
}

void vj_socket_cleanup_impl(void) {
    if (s_winsock_initialized) {
        WSACleanup();
        s_winsock_initialized = false;
    }
}

VjSocket vj_socket_create_impl(int domain, int type, int protocol) {
    vj_socket_init_impl();
    SOCKET sock = socket(domain, type, protocol);
    return sock == INVALID_SOCKET ? VJ_INVALID_SOCKET : (VjSocket)sock;
}

void vj_socket_close_impl(VjSocket sock) {
    if (sock != VJ_INVALID_SOCKET) {
        closesocket((SOCKET)sock);
    }
}

bool vj_socket_set_nonblocking_impl(VjSocket sock, bool nonblocking) {
    u_long mode = nonblocking ? 1 : 0;
    return ioctlsocket((SOCKET)sock, FIONBIO, &mode) == 0;
}

bool vj_socket_set_reuseaddr_impl(VjSocket sock, bool reuse) {
    int opt = reuse ? 1 : 0;
    return setsockopt((SOCKET)sock, SOL_SOCKET, SO_REUSEADDR, 
                      (const char*)&opt, sizeof(opt)) == 0;
}

int vj_socket_error_impl(void) {
    return WSAGetLastError();
}

#else // POSIX

bool vj_socket_init_impl(void) {
    // No-op on POSIX
    return true;
}

void vj_socket_cleanup_impl(void) {
    // No-op on POSIX
}

VjSocket vj_socket_create_impl(int domain, int type, int protocol) {
    return socket(domain, type, protocol);
}

void vj_socket_close_impl(VjSocket sock) {
    if (sock != VJ_INVALID_SOCKET) {
        close(sock);
    }
}

bool vj_socket_set_nonblocking_impl(VjSocket sock, bool nonblocking) {
    int flags = fcntl(sock, F_GETFL, 0);
    if (flags == -1) return false;
    
    if (nonblocking) {
        flags |= O_NONBLOCK;
    } else {
        flags &= ~O_NONBLOCK;
    }
    
    return fcntl(sock, F_SETFL, flags) != -1;
}

bool vj_socket_set_reuseaddr_impl(VjSocket sock, bool reuse) {
    int opt = reuse ? 1 : 0;
    return setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == 0;
}

int vj_socket_error_impl(void) {
    return errno;
}

#endif

// =============================================================================
// File System Implementation
// =============================================================================

#ifndef VJ_PLATFORM_EXCLUDE_FILESYSTEM

bool vj_path_exists_impl(const char* path) {
    if (!path) return false;
    
#ifdef VJ_OS_WINDOWS
    DWORD attr = GetFileAttributesA(path);
    return attr != INVALID_FILE_ATTRIBUTES;
#else
    struct stat st;
    return stat(path, &st) == 0;
#endif
}

bool vj_path_is_file_impl(const char* path) {
    if (!path) return false;
    
#ifdef VJ_OS_WINDOWS
    DWORD attr = GetFileAttributesA(path);
    return attr != INVALID_FILE_ATTRIBUTES && 
           !(attr & FILE_ATTRIBUTE_DIRECTORY);
#else
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
#endif
}

bool vj_path_is_dir_impl(const char* path) {
    if (!path) return false;
    
#ifdef VJ_OS_WINDOWS
    DWORD attr = GetFileAttributesA(path);
    return attr != INVALID_FILE_ATTRIBUTES && 
           (attr & FILE_ATTRIBUTE_DIRECTORY);
#else
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
#endif
}

bool vj_path_mkdir_impl(const char* path) {
    if (!path) return false;
    
#ifdef VJ_OS_WINDOWS
    return CreateDirectoryA(path, nullptr) != 0 || 
           GetLastError() == ERROR_ALREADY_EXISTS;
#else
    return mkdir(path, 0755) == 0 || errno == EEXIST;
#endif
}

bool vj_path_mkdir_recursive_impl(const char* path) {
    if (!path || !*path) return false;
    
    char* p = vj_heap_strdup(path);
    if (!p) return false;
    
    bool result = true;
    size_t const len = strlen(p);

    // Remove trailing separator
    if (p[len - 1] == VJ_PATH_SEP) {
        p[len - 1] = '\0';
    }
    
    for (char* s = p + 1; *s; s++) {
        if (*s == VJ_PATH_SEP) {
            *s = '\0';
            if (!vj_path_exists_impl(p)) {
                if (!vj_path_mkdir_impl(p)) {
                    result = false;
                    break;
                }
            }
            *s = VJ_PATH_SEP;
        }
    }
    
    if (result && !vj_path_exists_impl(p)) {
        result = vj_path_mkdir_impl(p);
    }
    
    vj_heap_free(p);
    return result;
}

bool vj_path_remove_impl(const char* path) {
    if (!path) return false;
    
#ifdef VJ_OS_WINDOWS
    if (vj_path_is_dir_impl(path)) {
        return RemoveDirectoryA(path) != 0;
    } else {
        return DeleteFileA(path) != 0;
    }
#else
    if (vj_path_is_dir_impl(path)) {
        return rmdir(path) == 0;
    }
    return unlink(path) == 0;

#endif
}

char* vj_platform_path_normalize_impl(const char* path) {
    if (!path) return nullptr;

    size_t const len = strlen(path);
    char* result = static_cast<char*>(vj_heap_alloc(len + 1));
    if (!result) return nullptr;
    
    size_t j = 0;
    for (size_t i = 0; i < len; i++) {
        char c = path[i];
        
        // Convert separators
#ifdef VJ_OS_WINDOWS
        if (c == '/') c = '\\';
#else
        if (c == '\\') c = '/';
#endif
        
        // Skip duplicate separators
        if (c == VJ_PATH_SEP && j > 0 && result[j-1] == VJ_PATH_SEP) {
            continue;
        }
        
        result[j++] = c;
    }
    
    // Remove trailing separator (unless it's root)
    if (j > 1 && result[j-1] == VJ_PATH_SEP) {
        j--;
    }
    
    result[j] = '\0';
    return result;
}

char* vj_platform_path_join_impl(const char* base, const char* name) {
    if (!base && !name) return nullptr;
    if (!base) return vj_heap_strdup(name);
    if (!name) return vj_heap_strdup(base);

    size_t const base_len = strlen(base);
    size_t const name_len = strlen(name);

    // Allocate space for base + sep + name + null
    char* result = static_cast<char*>(vj_heap_alloc(base_len + name_len + 2));
    if (!result) return nullptr;
    
    memcpy(result, base, base_len + 1);
    
    // Add separator if needed
    if (base_len > 0 && base[base_len - 1] != VJ_PATH_SEP && 
        name[0] != VJ_PATH_SEP) {
        result[base_len] = VJ_PATH_SEP;
        memcpy(result + base_len + 1, name, name_len + 1);
    } else {
        memcpy(result + base_len, name, name_len + 1);
    }
    
    return result;
}

char* vj_platform_path_dirname_impl(const char* path) {
    if (!path || !*path) return vj_heap_strdup(".");
    
    size_t len = strlen(path);
    char* result = vj_heap_strdup(path);
    if (!result) return nullptr;
    
    // Remove trailing separators
    while (len > 1 && result[len - 1] == VJ_PATH_SEP) {
        result[--len] = '\0';
    }
    
    // Find last separator
    char* last = strrchr(result, VJ_PATH_SEP);
    if (!last) {
        vj_heap_free(result);
        return vj_heap_strdup(".");
    }
    
    // Handle root
    if (last == result) {
        result[1] = '\0';
    } else {
        *last = '\0';
    }
    
    return result;
}

const char* vj_platform_path_basename_impl(const char* path) {
    if (!path || !*path) return ".";
    
    size_t len = strlen(path);
    
    // Skip trailing separators
    while (len > 1 && path[len - 1] == VJ_PATH_SEP) {
        len--;
    }
    
    // Find last separator
    for (size_t i = len; i > 0; i--) {
        if (path[i - 1] == VJ_PATH_SEP) {
            return &path[i];
        }
    }
    
    return path;
}

const char* vj_platform_path_extension_impl(const char* path) {
    if (!path) return nullptr;
    
    const char* base = vj_platform_path_basename_impl(path);
    const char* dot = strrchr(base, '.');
    
    // No extension, or hidden file (starts with dot)
    if (!dot || dot == base) return nullptr;
    
    return dot;
}

#endif

// =============================================================================
// Terminal Implementation
// =============================================================================

bool vj_term_is_tty_impl(int fd) {
#ifdef VJ_OS_WINDOWS
    return _isatty(fd) != 0;
#else
    return isatty(fd) != 0;
#endif
}

bool vj_term_supports_color_impl(void) {
    // Check if stdout is a TTY
    if (!vj_term_is_tty_impl(1)) return false;
    
#ifdef VJ_OS_WINDOWS
    // Check for Windows 10 VT support or ConEmu/etc
    const char* term = vj_platform_getenv_impl("TERM");
    const char* wt = vj_platform_getenv_impl("WT_SESSION");  // Windows Terminal
    const char* conemu = vj_platform_getenv_impl("ConEmuANSI");
    
    if (term && (strcmp(term, "xterm") == 0 || 
                 strcmp(term, "xterm-256color") == 0)) {
        return true;
    }
    if (wt || (conemu && strcmp(conemu, "ON") == 0)) {
        return true;
    }
    
    // Try to enable VT processing
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (GetConsoleMode(hOut, &mode)) {
        mode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
        if (SetConsoleMode(hOut, mode)) {
            return true;
        }
    }
    return false;
#else
    const char* term = vj_platform_getenv_impl("TERM");
    if (!term) return false;
    
    // Check for color-capable terminals
    if (strstr(term, "color") || strstr(term, "256") ||
        strcmp(term, "xterm") == 0 || strcmp(term, "linux") == 0 ||
        strcmp(term, "screen") == 0 || strcmp(term, "tmux") == 0) {
        return true;
    }
    
    // Also check COLORTERM
    const char* colorterm = vj_platform_getenv_impl("COLORTERM");
    return colorterm != nullptr;
#endif
}

int vj_term_get_width_impl(void) {
#ifdef VJ_OS_WINDOWS
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &csbi)) {
        return csbi.srWindow.Right - csbi.srWindow.Left + 1;
    }
    return 80;
#else
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) {
        return ws.ws_col;
    }
    
    // Fallback to environment variable
    const char* cols = vj_platform_getenv_impl("COLUMNS");
    if (cols) {
        char* end = nullptr;
        errno = 0;
        long const parsed = std::strtol(cols, &end, 10);
        if (end != cols && *end == '\0' && errno != ERANGE && parsed > 0 &&
            parsed <= INT_MAX) {
            return static_cast<int>(parsed);
        }
    }
    
    return 80;
#endif
}

int vj_term_get_height_impl(void) {
#ifdef VJ_OS_WINDOWS
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &csbi)) {
        return csbi.srWindow.Bottom - csbi.srWindow.Top + 1;
    }
    return 24;
#else
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_row > 0) {
        return ws.ws_row;
    }
    
    // Fallback to environment variable
    const char* lines = vj_platform_getenv_impl("LINES");
    if (lines) {
        char* end = nullptr;
        errno = 0;
        long const parsed = std::strtol(lines, &end, 10);
        if (end != lines && *end == '\0' && errno != ERANGE && parsed > 0 &&
            parsed <= INT_MAX) {
            return static_cast<int>(parsed);
        }
    }
    
    return 24;
#endif
}

}  // namespace vj::utils
