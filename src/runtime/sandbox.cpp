/**
 * VJ Language Sandbox Implementation
 * 
 * Capability-based sandboxing for secure code execution.
 */

#include "vj/runtime/sandbox_impl.hpp"

#include "../utils/vj_alloc.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <stdint.h>

#ifndef _WIN32
#include <fnmatch.h>
#endif

#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#include <sys/resource.h>
#endif

namespace vj::runtime::detail {

struct SandboxState {
    VjSandboxPolicy policy;
    VjSandboxStats stats;
    VjViolationHandler* violation_handler;
    void* violation_user_data;
    bool is_active;
    
#ifndef _WIN32
    // pthread types are supplied by the platform SDK's public pthread API.
    // NOLINTNEXTLINE(misc-include-cleaner)
    pthread_mutex_t lock;
#else
    CRITICAL_SECTION lock;
#endif
};

#ifdef _WIN32
static __declspec(thread) SandboxState* tls_current_sandbox = nullptr;
#else
static __thread SandboxState* tls_current_sandbox = nullptr;
#endif

// ============================================================================
// Helper Functions
// ============================================================================

const char* violation_type_name_state(VjViolationType type);
void sandbox_destroy_state(SandboxState* sandbox);
void sandbox_policy_free_state(VjSandboxPolicy* policy);
VjSandboxPolicy sandbox_policy_default_state(void);
bool sandbox_path_matches_state(const char* pattern, const char* path);
bool sandbox_host_matches_state(const char* pattern, const char* host);

static void sandbox_lock(SandboxState* sandbox) {
#ifndef _WIN32
    pthread_mutex_lock(&sandbox->lock);
#else
    EnterCriticalSection(&sandbox->lock);
#endif
}

static void sandbox_unlock(SandboxState* sandbox) {
#ifndef _WIN32
    pthread_mutex_unlock(&sandbox->lock);
#else
    LeaveCriticalSection(&sandbox->lock);
#endif
}

static void report_violation(
    SandboxState* sandbox,
    VjViolationType type,
    const char* details
) {
    sandbox_lock(sandbox);
    
    switch (type) {
        case VJ_VIOLATION_FS_READ:
        case VJ_VIOLATION_FS_WRITE:
        case VJ_VIOLATION_FS_CREATE:
        case VJ_VIOLATION_FS_DELETE:
        case VJ_VIOLATION_FS_EXEC:
            if (type == VJ_VIOLATION_FS_READ) {
                sandbox->stats.fs_read_violations++;
            } else {
                sandbox->stats.fs_write_violations++;
            }
            break;
        case VJ_VIOLATION_NET_CONNECT:
        case VJ_VIOLATION_NET_LISTEN:
            sandbox->stats.net_violations++;
            break;
        case VJ_VIOLATION_PROC_SPAWN:
            sandbox->stats.proc_violations++;
            break;
        case VJ_VIOLATION_MEMORY_LIMIT:
        case VJ_VIOLATION_CPU_LIMIT:
        case VJ_VIOLATION_FILE_LIMIT:
            sandbox->stats.resource_violations++;
            break;
        default:
            break;
    }
    sandbox->stats.total_violations++;
    
    sandbox_unlock(sandbox);
    
    if (sandbox->policy.log_violations) {
        fprintf(stderr, "[SANDBOX] Violation: %s - %s\n",
                violation_type_name_state(type), details ? details : "");
    }
    
    if (sandbox->violation_handler) {
        sandbox->violation_handler(reinterpret_cast<VjSandbox*>(sandbox), type, details,
                                   sandbox->violation_user_data);
    }
}

// ============================================================================
// Policy Functions
// ============================================================================

VjSandboxPolicy sandbox_policy_default_state(void) {
    VjSandboxPolicy policy = {};
    policy.capabilities = VJ_CAP_NONE;
    policy.log_violations = true;
    policy.strict_mode = false;
    
    // Reasonable defaults for limits
    policy.limits.max_memory = (size_t)256 * 1024 * 1024;     // 256 MB
    policy.limits.max_stack = (size_t)8 * 1024 * 1024;        // 8 MB
    policy.limits.max_cpu_time_ms = 30000;            // 30 seconds
    policy.limits.max_wall_time_ms = 60000;           // 60 seconds
    policy.limits.max_open_files = 64;
    policy.limits.max_file_size = (size_t)10 * 1024 * 1024;   // 10 MB
    policy.limits.max_processes = 0;                   // No child processes
    policy.limits.max_threads = 4;
    
    return policy;
}

VjSandboxPolicy sandbox_policy_permissive_state(void) {
    VjSandboxPolicy policy = sandbox_policy_default_state();
    policy.capabilities = VJ_CAP_ALL;
    policy.limits.max_memory = 0;  // Unlimited
    policy.limits.max_cpu_time_ms = 0;
    policy.limits.max_wall_time_ms = 0;
    policy.limits.max_open_files = 1024;
    policy.limits.max_file_size = 0;
    policy.limits.max_processes = 100;
    policy.limits.max_threads = 100;
    return policy;
}

VjSandboxPolicy sandbox_policy_minimal_state(void) {
    VjSandboxPolicy policy = sandbox_policy_default_state();
    policy.capabilities = VJ_CAP_FS_READ | VJ_CAP_SYS_TIME | VJ_CAP_SYS_RANDOM;
    policy.strict_mode = true;
    policy.limits.max_memory = (size_t)64 * 1024 * 1024;      // 64 MB
    policy.limits.max_cpu_time_ms = 5000;             // 5 seconds
    policy.limits.max_open_files = 16;
    policy.limits.max_threads = 1;
    return policy;
}

bool sandbox_policy_add_path_state(
    VjSandboxPolicy* policy,
    const char* path,
    uint32_t allowed,
    uint32_t denied
) {
    if (!policy || !path) return false;

    size_t const new_count = policy->path_perm_count + 1;
    VjPathPermission* new_perms = static_cast<VjPathPermission*>(vj_heap_realloc(
        policy->path_perms,
        new_count * sizeof(VjPathPermission)
    ));
    if (!new_perms) return false;
    
    policy->path_perms = new_perms;
    VjPathPermission* perm = &policy->path_perms[policy->path_perm_count];
    perm->path = vj_heap_strdup(path);
    perm->allowed = allowed;
    perm->denied = denied;
    policy->path_perm_count = new_count;
    
    return true;
}

bool sandbox_policy_add_net_state(
    VjSandboxPolicy* policy,
    const char* host,
    uint16_t port_min,
    uint16_t port_max,
    bool allow_connect,
    bool allow_listen
) {
    if (!policy || !host) return false;

    size_t const new_count = policy->net_perm_count + 1;
    VjNetPermission* new_perms = static_cast<VjNetPermission*>(vj_heap_realloc(
        policy->net_perms,
        new_count * sizeof(VjNetPermission)
    ));
    if (!new_perms) return false;
    
    policy->net_perms = new_perms;
    VjNetPermission* perm = &policy->net_perms[policy->net_perm_count];
    perm->host = vj_heap_strdup(host);
    perm->port_min = port_min;
    perm->port_max = port_max == 0 ? port_min : port_max;
    perm->allow_connect = allow_connect;
    perm->allow_listen = allow_listen;
    policy->net_perm_count = new_count;
    
    return true;
}

bool sandbox_policy_add_env_state(VjSandboxPolicy* policy, const char* var_name) {
    if (!policy || !var_name) return false;

    size_t const new_count = policy->allowed_env_count + 1;
    char** new_vars = static_cast<char**>(vj_heap_realloc(
        reinterpret_cast<void*>(policy->allowed_env_vars),
        new_count * sizeof(char*)
    ));
    if (!new_vars) return false;
    
    policy->allowed_env_vars = new_vars;
    policy->allowed_env_vars[policy->allowed_env_count] = vj_heap_strdup(var_name);
    policy->allowed_env_count = new_count;
    
    return true;
}

void sandbox_policy_free_state(VjSandboxPolicy* policy) {
    if (!policy) return;
    
    for (size_t i = 0; policy->path_perms && i < policy->path_perm_count; i++) {
        vj_heap_free(policy->path_perms[i].path);
    }
    vj_heap_free(policy->path_perms);
    
    for (size_t i = 0; policy->net_perms && i < policy->net_perm_count; i++) {
        vj_heap_free(policy->net_perms[i].host);
    }
    vj_heap_free(policy->net_perms);
    
    for (size_t i = 0; policy->allowed_env_vars && i < policy->allowed_env_count; i++) {
        vj_heap_free(policy->allowed_env_vars[i]);
    }
    vj_heap_free(reinterpret_cast<void*>(policy->allowed_env_vars));
    
    memset(policy, 0, sizeof(*policy));
}

// ============================================================================
// Sandbox Functions
// ============================================================================

SandboxState* sandbox_create_state(const VjSandboxPolicy* policy) {
    SandboxState* sandbox = static_cast<SandboxState*>(vj_heap_calloc(1, sizeof(SandboxState)));
    if (!sandbox) return nullptr;
    
    // Deep copy the policy
    sandbox->policy = *policy;
    
    // Copy path permissions
    if (policy->path_perm_count > 0) {
        sandbox->policy.path_perms = static_cast<VjPathPermission*>(vj_heap_alloc(
            policy->path_perm_count * sizeof(VjPathPermission)
        ));
        if (!sandbox->policy.path_perms) {
            vj_heap_free(sandbox);
            return nullptr;
        }
        for (size_t i = 0; i < policy->path_perm_count; i++) {
            sandbox->policy.path_perms[i].path = vj_heap_strdup(policy->path_perms[i].path); // NOLINT(clang-analyzer-security.ArrayBound): allocation uses path_perm_count elements.
            sandbox->policy.path_perms[i].allowed = policy->path_perms[i].allowed;
            sandbox->policy.path_perms[i].denied = policy->path_perms[i].denied;
        }
    }
    
    // Copy net permissions
    if (policy->net_perm_count > 0) {
        sandbox->policy.net_perms = static_cast<VjNetPermission*>(vj_heap_alloc(
            policy->net_perm_count * sizeof(VjNetPermission)
        ));
        if (!sandbox->policy.net_perms) {
            sandbox_destroy_state(sandbox);
            return nullptr;
        }
        for (size_t i = 0; i < policy->net_perm_count; i++) {
            sandbox->policy.net_perms[i] = policy->net_perms[i]; // NOLINT(clang-analyzer-security.ArrayBound): allocation uses net_perm_count elements.
            sandbox->policy.net_perms[i].host = vj_heap_strdup(policy->net_perms[i].host);
        }
    }
    
    // Copy env vars
    if (policy->allowed_env_count > 0) {
        sandbox->policy.allowed_env_vars = static_cast<char**>(vj_heap_alloc(
            policy->allowed_env_count * sizeof(char*)
        ));
        if (!sandbox->policy.allowed_env_vars) {
            sandbox_destroy_state(sandbox);
            return nullptr;
        }
        for (size_t i = 0; i < policy->allowed_env_count; i++) {
            sandbox->policy.allowed_env_vars[i] = vj_heap_strdup(policy->allowed_env_vars[i]); // NOLINT(clang-analyzer-security.ArrayBound): allocation uses allowed_env_count elements.
        }
    }
    
#ifndef _WIN32
    pthread_mutex_init(&sandbox->lock, nullptr);
#else
    InitializeCriticalSection(&sandbox->lock);
#endif
    
    return sandbox;
}

void sandbox_destroy_state(SandboxState* sandbox) {
    if (!sandbox) return;
    
    if (tls_current_sandbox == sandbox) {
        tls_current_sandbox = nullptr;
    }
    
    sandbox_policy_free_state(&sandbox->policy);
    
#ifndef _WIN32
    pthread_mutex_destroy(&sandbox->lock);
#else
    DeleteCriticalSection(&sandbox->lock);
#endif
    
    vj_heap_free(sandbox);
}

void sandbox_set_violation_handler_state(
    SandboxState* sandbox,
    VjViolationHandler* handler,
    void* user_data
) {
    if (!sandbox) return;
    sandbox->violation_handler = handler;
    sandbox->violation_user_data = user_data;
}

bool sandbox_check_cap_state(SandboxState* sandbox, VjCapability cap) {
    if (!sandbox) return true;  // No sandbox = allowed
    if ((sandbox->policy.capabilities & cap) != 0) return true;
    VjViolationType type;
    switch (cap) {
        case VJ_CAP_FS_READ: type = VJ_VIOLATION_FS_READ; break;
        case VJ_CAP_FS_WRITE: type = VJ_VIOLATION_FS_WRITE; break;
        case VJ_CAP_FS_CREATE: type = VJ_VIOLATION_FS_CREATE; break;
        case VJ_CAP_FS_DELETE: type = VJ_VIOLATION_FS_DELETE; break;
        case VJ_CAP_FS_EXEC: type = VJ_VIOLATION_FS_EXEC; break;
        case VJ_CAP_NET_CONNECT: type = VJ_VIOLATION_NET_CONNECT; break;
        case VJ_CAP_NET_LISTEN: type = VJ_VIOLATION_NET_LISTEN; break;
        case VJ_CAP_PROC_SPAWN: type = VJ_VIOLATION_PROC_SPAWN; break;
        case VJ_CAP_FFI: type = VJ_VIOLATION_FFI; break;
        default: type = VJ_VIOLATION_CAPABILITY_DENIED; break;
    }
    report_violation(sandbox, type, "capability denied");
    return false;
}

bool sandbox_check_file_state(SandboxState* sandbox, const char* path, VjCapability access) {
    if (!sandbox || !path) return true;
    
    // Check global capability first
    if (!(sandbox->policy.capabilities & access)) {
        VjViolationType vtype;
        switch (access) {
            case VJ_CAP_FS_READ:   vtype = VJ_VIOLATION_FS_READ; break;
            case VJ_CAP_FS_WRITE:  vtype = VJ_VIOLATION_FS_WRITE; break;
            case VJ_CAP_FS_CREATE: vtype = VJ_VIOLATION_FS_CREATE; break;
            case VJ_CAP_FS_DELETE: vtype = VJ_VIOLATION_FS_DELETE; break;
            case VJ_CAP_FS_EXEC:   vtype = VJ_VIOLATION_FS_EXEC; break;
            default:               vtype = VJ_VIOLATION_FS_READ; break;
        }
        report_violation(sandbox, vtype, path);
        return false;
    }
    
    // Check path-specific permissions
    for (size_t i = 0; i < sandbox->policy.path_perm_count; i++) {
        VjPathPermission const* perm = &sandbox->policy.path_perms[i];
        if (sandbox_path_matches_state(perm->path, path)) {
            // Check if explicitly denied
            if (perm->denied & access) {
                report_violation(sandbox, VJ_VIOLATION_FS_READ, path);
                return false;
            }
            // Check if explicitly allowed
            if (perm->allowed & access) {
                return true;
            }
        }
    }
    
    return true;
}

bool sandbox_check_net_state(SandboxState* sandbox, const char* host, uint16_t port, bool is_connect) {
    if (!sandbox || !host) return true;

    VjCapability const cap = is_connect ? VJ_CAP_NET_CONNECT : VJ_CAP_NET_LISTEN;

    // Check global capability
    if (!(sandbox->policy.capabilities & cap)) {
        char details[256];
        snprintf(details, sizeof(details), "%s:%d (%s)", 
                 host, port, is_connect ? "connect" : "listen");
        report_violation(sandbox, 
                        is_connect ? VJ_VIOLATION_NET_CONNECT : VJ_VIOLATION_NET_LISTEN,
                        details);
        return false;
    }
    
    // Check net-specific permissions
    for (size_t i = 0; i < sandbox->policy.net_perm_count; i++) {
        VjNetPermission const* perm = &sandbox->policy.net_perms[i];
        if (sandbox_host_matches_state(perm->host, host)) {
            // Check port range
            if (port >= perm->port_min && port <= perm->port_max) {
                if (is_connect && perm->allow_connect) return true;
                if (!is_connect && perm->allow_listen) return true;
            }
        }
    }
    
    // No explicit permission found - use global setting
    return true;
}

bool sandbox_check_spawn_state(SandboxState* sandbox, const char* command) {
    if (!sandbox) return true;
    
    if (!(sandbox->policy.capabilities & VJ_CAP_PROC_SPAWN)) {
        report_violation(sandbox, VJ_VIOLATION_PROC_SPAWN, command);
        return false;
    }
    
    return true;
}

bool sandbox_check_alloc_state(SandboxState* sandbox, size_t size) {
    if (!sandbox) return true;
    
    if (sandbox->policy.limits.max_memory == 0) return true;
    
    sandbox_lock(sandbox);
    
    if (sandbox->stats.current_memory + size > sandbox->policy.limits.max_memory) {
        sandbox_unlock(sandbox);
        char details[64];
        snprintf(details, sizeof(details), "requested %zu bytes, limit %zu",
                 size, sandbox->policy.limits.max_memory);
        report_violation(sandbox, VJ_VIOLATION_MEMORY_LIMIT, details);
        return false;
    }
    
    sandbox->stats.current_memory += size;
    sandbox->stats.peak_memory =
        std::max(sandbox->stats.current_memory, sandbox->stats.peak_memory);

    sandbox_unlock(sandbox);
    return true;
}

void sandbox_release_alloc_state(SandboxState* sandbox, size_t size) {
    if (!sandbox) return;
    
    sandbox_lock(sandbox);
    if (size <= sandbox->stats.current_memory) {
        sandbox->stats.current_memory -= size;
    } else {
        sandbox->stats.current_memory = 0;
    }
    sandbox_unlock(sandbox);
}

bool sandbox_track_fd_open_state(SandboxState* sandbox) {
    if (!sandbox) return true;
    
    sandbox_lock(sandbox);
    
    if (sandbox->policy.limits.max_open_files > 0 &&
        sandbox->stats.open_files >= sandbox->policy.limits.max_open_files) {
        sandbox_unlock(sandbox);
        report_violation(sandbox, VJ_VIOLATION_FILE_LIMIT, "too many open files");
        return false;
    }
    
    sandbox->stats.open_files++;
    sandbox_unlock(sandbox);
    return true;
}

void sandbox_track_fd_close_state(SandboxState* sandbox) {
    if (!sandbox) return;
    
    sandbox_lock(sandbox);
    if (sandbox->stats.open_files > 0) {
        sandbox->stats.open_files--;
    }
    sandbox_unlock(sandbox);
}

VjSandboxStats sandbox_get_stats_state(SandboxState* sandbox) {
    VjSandboxStats stats = {};
    if (!sandbox) return stats;
    
    sandbox_lock(sandbox);
    stats = sandbox->stats;
    sandbox_unlock(sandbox);
    
    return stats;
}

void sandbox_reset_stats_state(SandboxState* sandbox) {
    if (!sandbox) return;
    
    sandbox_lock(sandbox);
    memset(&sandbox->stats, 0, sizeof(sandbox->stats));
    sandbox_unlock(sandbox);
}

bool sandbox_enter_state(SandboxState* sandbox) {
    if (!sandbox) return false;
    
    tls_current_sandbox = sandbox;
    sandbox->is_active = true;
    
#ifndef _WIN32
    // Apply resource limits on Unix
    struct rlimit limit;
    
    if (sandbox->policy.limits.max_memory > 0) {
        limit.rlim_cur = sandbox->policy.limits.max_memory;
        limit.rlim_max = sandbox->policy.limits.max_memory;
        setrlimit(RLIMIT_AS, &limit);
    }
    
    if (sandbox->policy.limits.max_stack > 0) {
        limit.rlim_cur = sandbox->policy.limits.max_stack;
        limit.rlim_max = sandbox->policy.limits.max_stack;
        setrlimit(RLIMIT_STACK, &limit);
    }
    
    if (sandbox->policy.limits.max_cpu_time_ms > 0) {
        limit.rlim_cur = (sandbox->policy.limits.max_cpu_time_ms + 999) / 1000;
        limit.rlim_max = limit.rlim_cur;
        setrlimit(RLIMIT_CPU, &limit);
    }
    
    if (sandbox->policy.limits.max_open_files > 0) {
        limit.rlim_cur = sandbox->policy.limits.max_open_files;
        limit.rlim_max = sandbox->policy.limits.max_open_files;
        setrlimit(RLIMIT_NOFILE, &limit);
    }
    
    if (sandbox->policy.limits.max_file_size > 0) {
        limit.rlim_cur = sandbox->policy.limits.max_file_size;
        limit.rlim_max = sandbox->policy.limits.max_file_size;
        setrlimit(RLIMIT_FSIZE, &limit);
    }
    
    if (sandbox->policy.limits.max_processes > 0) {
        limit.rlim_cur = sandbox->policy.limits.max_processes;
        limit.rlim_max = sandbox->policy.limits.max_processes;
        setrlimit(RLIMIT_NPROC, &limit);
    }
#endif
    
    return true;
}

bool sandbox_is_active_state(SandboxState* sandbox) {
    if (!sandbox) return false;
    return sandbox->is_active;
}

SandboxState* sandbox_current_state(void) {
    return tls_current_sandbox;
}

// ============================================================================
// Utility Functions
// ============================================================================

bool sandbox_path_matches_state(const char* pattern, const char* path) {
    if (!pattern || !path) return false;

#ifndef _WIN32
    if (std::strstr(pattern, "**") == nullptr) {
        return fnmatch(pattern, path, FNM_PATHNAME) == 0;
    }
#endif

    const char* p = pattern;
    const char* s = path;

    while (*p && *s) {
        if (*p == '*') {
            if (*(p + 1) == '*') {
                // ** matches across path separators.
                p += 2;
                if (*p == '\0') return true;
                while (*s) {
                    if (sandbox_path_matches_state(p, s)) return true;
                    s++;
                }
                return false;
            } else {
                // * matches one path component.
                p++;
                while (*s && *s != '/' 
#ifdef _WIN32
                       && *s != '\\'
#endif
                ) {
                    if (sandbox_path_matches_state(p, s)) return true;
                    s++;
                }
                continue;
            }
        } else if (*p == '?') {
            if (*s == '/'
#ifdef _WIN32
                || *s == '\\'
#endif
            ) return false;
            p++;
            s++;
#ifndef _WIN32
        } else if (*p == '[') {
            const char* const class_start = p + 1;
            const char* cursor = class_start;
            bool const negate = *cursor == '!' || *cursor == '^';
            if (negate) cursor++;

            bool matched = false;
            for (; *cursor && *cursor != ']'; cursor++) {
                if (cursor[1] == '-' && cursor[2] && cursor[2] != ']') {
                    matched |= static_cast<unsigned char>(*s) >= static_cast<unsigned char>(cursor[0]) &&
                               static_cast<unsigned char>(*s) <= static_cast<unsigned char>(cursor[2]);
                    cursor += 2;
                } else {
                    matched |= *cursor == *s;
                }
            }
            if (*cursor != ']') {
                if (*p != *s) return false;
                p++;
                s++;
            } else {
                if (*s == '/' || (matched == negate)) return false;
                p = cursor + 1;
                s++;
            }
#endif
        } else {
            if (*p != *s) return false;
            p++;
            s++;
        }
    }
    
    while (*p == '*') p++;
    return *p == '\0' && *s == '\0';
}

bool sandbox_host_matches_state(const char* pattern, const char* host) {
    if (!pattern || !host) return false;
    
    // Exact match
    if (strcmp(pattern, host) == 0) return true;
    
    // Wildcard match (*.example.com matches sub.example.com)
    if (pattern[0] == '*' && pattern[1] == '.') {
        const char* suffix = pattern + 1;  // .example.com
        size_t const suffix_len = strlen(suffix);
        size_t const host_len = strlen(host);

        if (host_len > suffix_len) {
            return strcmp(host + host_len - suffix_len, suffix) == 0;
        }
    }
    
    return false;
}

const char* capability_name_state(VjCapability cap) {
    switch (cap) {
        case VJ_CAP_FS_READ:       return "fs:read";
        case VJ_CAP_FS_WRITE:      return "fs:write";
        case VJ_CAP_FS_CREATE:     return "fs:create";
        case VJ_CAP_FS_DELETE:     return "fs:delete";
        case VJ_CAP_FS_EXEC:       return "fs:exec";
        case VJ_CAP_NET_CONNECT:   return "net:connect";
        case VJ_CAP_NET_LISTEN:    return "net:listen";
        case VJ_CAP_NET_DNS:       return "net:dns";
        case VJ_CAP_PROC_SPAWN:    return "proc:spawn";
        case VJ_CAP_PROC_SIGNAL:   return "proc:signal";
        case VJ_CAP_PROC_ENV:      return "proc:env";
        case VJ_CAP_SYS_TIME:      return "sys:time";
        case VJ_CAP_SYS_RANDOM:    return "sys:random";
        case VJ_CAP_SYS_INFO:      return "sys:info";
        case VJ_CAP_RES_UNLIMITED: return "res:unlimited";
        case VJ_CAP_FFI:           return "ffi";
        default:                   return "unknown";
    }
}

const char* violation_type_name_state(VjViolationType type) {
    switch (type) {
        case VJ_VIOLATION_FS_READ:      return "file read denied";
        case VJ_VIOLATION_FS_WRITE:     return "file write denied";
        case VJ_VIOLATION_FS_CREATE:    return "file create denied";
        case VJ_VIOLATION_FS_DELETE:    return "file delete denied";
        case VJ_VIOLATION_FS_EXEC:      return "file exec denied";
        case VJ_VIOLATION_NET_CONNECT:  return "network connect denied";
        case VJ_VIOLATION_NET_LISTEN:   return "network listen denied";
        case VJ_VIOLATION_PROC_SPAWN:   return "process spawn denied";
        case VJ_VIOLATION_MEMORY_LIMIT: return "memory limit exceeded";
        case VJ_VIOLATION_CPU_LIMIT:    return "CPU time limit exceeded";
        case VJ_VIOLATION_FILE_LIMIT:   return "file descriptor limit exceeded";
        case VJ_VIOLATION_FFI:          return "FFI access denied";
        case VJ_VIOLATION_CAPABILITY_DENIED: return "capability denied";
        default:                        return "unknown violation";
    }
}

// NOLINTEND(misc-use-anonymous-namespace)

}  // namespace vj::runtime::detail

namespace vj::runtime {
VjSandboxPolicy sandbox_policy_default_impl(void) {
    return detail::sandbox_policy_default_state();
}

VjSandboxPolicy sandbox_policy_permissive_impl(void) {
    return detail::sandbox_policy_permissive_state();
}

VjSandboxPolicy sandbox_policy_minimal_impl(void) {
    return detail::sandbox_policy_minimal_state();
}

bool sandbox_policy_add_path_impl(VjSandboxPolicy* policy, const char* path, uint32_t allowed, uint32_t denied) {
    return detail::sandbox_policy_add_path_state(policy, path, allowed, denied);
}

bool sandbox_policy_add_net_impl(VjSandboxPolicy* policy, const char* host, uint16_t port_min, uint16_t port_max, bool allow_connect, bool allow_listen) {
    return detail::sandbox_policy_add_net_state(policy, host, port_min, port_max, allow_connect, allow_listen);
}

bool sandbox_policy_add_env_impl(VjSandboxPolicy* policy, const char* var_name) {
    return detail::sandbox_policy_add_env_state(policy, var_name);
}

void sandbox_policy_free_impl(VjSandboxPolicy* policy) {
    detail::sandbox_policy_free_state(policy);
}

VjSandbox* sandbox_create_impl(const VjSandboxPolicy* policy) {
    return reinterpret_cast<VjSandbox*>(detail::sandbox_create_state(policy));
}

void sandbox_destroy_impl(VjSandbox* sandbox) {
    detail::sandbox_destroy_state(reinterpret_cast<detail::SandboxState*>(sandbox));
}

void sandbox_set_violation_handler_impl(VjSandbox* sandbox, VjViolationHandler* handler, void* user_data) {
    detail::sandbox_set_violation_handler_state(reinterpret_cast<detail::SandboxState*>(sandbox), handler, user_data);
}

bool sandbox_check_cap_impl(VjSandbox* sandbox, VjCapability cap) {
    return detail::sandbox_check_cap_state(reinterpret_cast<detail::SandboxState*>(sandbox), cap);
}

bool sandbox_check_file_impl(VjSandbox* sandbox, const char* path, VjCapability access) {
    return detail::sandbox_check_file_state(reinterpret_cast<detail::SandboxState*>(sandbox), path, access);
}

bool sandbox_check_net_impl(VjSandbox* sandbox, const char* host, uint16_t port, bool is_connect) {
    return detail::sandbox_check_net_state(reinterpret_cast<detail::SandboxState*>(sandbox), host, port, is_connect);
}

bool sandbox_check_spawn_impl(VjSandbox* sandbox, const char* command) {
    return detail::sandbox_check_spawn_state(reinterpret_cast<detail::SandboxState*>(sandbox), command);
}

bool sandbox_check_alloc_impl(VjSandbox* sandbox, size_t size) {
    return detail::sandbox_check_alloc_state(reinterpret_cast<detail::SandboxState*>(sandbox), size);
}

void sandbox_release_alloc_impl(VjSandbox* sandbox, size_t size) {
    detail::sandbox_release_alloc_state(reinterpret_cast<detail::SandboxState*>(sandbox), size);
}

bool sandbox_track_fd_open_impl(VjSandbox* sandbox) {
    return detail::sandbox_track_fd_open_state(reinterpret_cast<detail::SandboxState*>(sandbox));
}

void sandbox_track_fd_close_impl(VjSandbox* sandbox) {
    detail::sandbox_track_fd_close_state(reinterpret_cast<detail::SandboxState*>(sandbox));
}

VjSandboxStats sandbox_get_stats_impl(VjSandbox* sandbox) {
    return detail::sandbox_get_stats_state(reinterpret_cast<detail::SandboxState*>(sandbox));
}

void sandbox_reset_stats_impl(VjSandbox* sandbox) {
    detail::sandbox_reset_stats_state(reinterpret_cast<detail::SandboxState*>(sandbox));
}

bool sandbox_enter_impl(VjSandbox* sandbox) {
    return detail::sandbox_enter_state(reinterpret_cast<detail::SandboxState*>(sandbox));
}

bool sandbox_is_active_impl(VjSandbox* sandbox) {
    return detail::sandbox_is_active_state(reinterpret_cast<detail::SandboxState*>(sandbox));
}

VjSandbox* sandbox_current_impl(void) {
    return reinterpret_cast<VjSandbox*>(detail::sandbox_current_state());
}

bool sandbox_path_matches_impl(const char* pattern, const char* path) {
    return detail::sandbox_path_matches_state(pattern, path);
}

bool sandbox_host_matches_impl(const char* pattern, const char* host) {
    return detail::sandbox_host_matches_state(pattern, host);
}

const char* capability_name_impl(VjCapability cap) {
    return detail::capability_name_state(cap);
}

const char* violation_type_name_impl(VjViolationType type) {
    return detail::violation_type_name_state(type);
}

}  // namespace vj::runtime
