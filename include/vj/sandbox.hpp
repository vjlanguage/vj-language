/**
 * VJ Language Sandbox Module
 * 
 * Provides capability-based sandboxing to restrict code execution.
 * Supports restricting file I/O, network access, process spawning,
 * memory limits, and CPU time limits.
 */

#ifndef VJ_SANDBOX_HPP
#define VJ_SANDBOX_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ============================================================================
// Sandbox Capability Flags
// ============================================================================

enum VjCapability {
    // File system capabilities
    VJ_CAP_FS_READ       = 1 << 0,   // Read files
    VJ_CAP_FS_WRITE      = 1 << 1,   // Write files
    VJ_CAP_FS_CREATE     = 1 << 2,   // Create new files
    VJ_CAP_FS_DELETE     = 1 << 3,   // Delete files
    VJ_CAP_FS_EXEC       = 1 << 4,   // Execute files
    
    // Network capabilities
    VJ_CAP_NET_CONNECT   = 1 << 5,   // Outbound connections
    VJ_CAP_NET_LISTEN    = 1 << 6,   // Listen for connections
    VJ_CAP_NET_DNS       = 1 << 7,   // DNS lookups
    
    // Process capabilities
    VJ_CAP_PROC_SPAWN    = 1 << 8,   // Spawn child processes
    VJ_CAP_PROC_SIGNAL   = 1 << 9,   // Send signals
    VJ_CAP_PROC_ENV      = 1 << 10,  // Access environment variables
    
    // System capabilities
    VJ_CAP_SYS_TIME      = 1 << 11,  // Access system time
    VJ_CAP_SYS_RANDOM    = 1 << 12,  // Access random number generator
    VJ_CAP_SYS_INFO      = 1 << 13,  // Access system info (hostname, etc.)
    
    // Resource capabilities
    VJ_CAP_RES_UNLIMITED = 1 << 14,  // No resource limits
    
    // FFI capabilities
    VJ_CAP_FFI           = 1 << 15,  // Foreign function interface
    
    // Convenience combinations
    VJ_CAP_NONE          = 0,
    VJ_CAP_FS_ALL        = VJ_CAP_FS_READ | VJ_CAP_FS_WRITE | VJ_CAP_FS_CREATE | 
                           VJ_CAP_FS_DELETE | VJ_CAP_FS_EXEC,
    VJ_CAP_NET_ALL       = VJ_CAP_NET_CONNECT | VJ_CAP_NET_LISTEN | VJ_CAP_NET_DNS,
    VJ_CAP_PROC_ALL      = VJ_CAP_PROC_SPAWN | VJ_CAP_PROC_SIGNAL | VJ_CAP_PROC_ENV,
    VJ_CAP_SYS_ALL       = VJ_CAP_SYS_TIME | VJ_CAP_SYS_RANDOM | VJ_CAP_SYS_INFO,
};
/* VJ_CAP_ALL is defined as a macro to avoid the C23-only extension of enum
 * values exceeding the range of int (C11 §6.7.2.2). */
#define VJ_CAP_ALL ((uint32_t)0xFFFFFFFFu)

// ============================================================================
// Path Permission
// ============================================================================

struct VjPathPermission {
    char* path;           // Path pattern (supports glob: *, **)
    uint32_t allowed;     // Allowed capabilities for this path
    uint32_t denied;      // Denied capabilities for this path
};

// ============================================================================
// Network Permission
// ============================================================================

struct VjNetPermission {
    char* host;           // Host pattern (supports wildcard: *.example.com)
    uint16_t port_min;    // Minimum port (0 = any)
    uint16_t port_max;    // Maximum port (0 = same as min, 65535 = any)
    bool allow_connect;   // Allow outbound connections
    bool allow_listen;    // Allow listening
};

// ============================================================================
// Resource Limits
// ============================================================================

struct VjResourceLimits {
    size_t max_memory;        // Maximum memory in bytes (0 = unlimited)
    size_t max_stack;         // Maximum stack size in bytes
    uint64_t max_cpu_time_ms; // Maximum CPU time in milliseconds (0 = unlimited)
    uint64_t max_wall_time_ms;// Maximum wall clock time in milliseconds
    size_t max_open_files;    // Maximum open file descriptors
    size_t max_file_size;     // Maximum file size for writes
    size_t max_processes;     // Maximum child processes
    size_t max_threads;       // Maximum threads
};

// ============================================================================
// Sandbox Policy
// ============================================================================

struct VjSandboxPolicy {
    uint32_t capabilities;            // Global capability flags
    
    VjPathPermission* path_perms;     // Path-specific permissions
    size_t path_perm_count;
    
    VjNetPermission* net_perms;       // Network-specific permissions
    size_t net_perm_count;
    
    VjResourceLimits limits;          // Resource limits
    
    char** allowed_env_vars;          // Allowed environment variables (NULL = none)
    size_t allowed_env_count;
    
    bool log_violations;              // Log security violations
    bool strict_mode;                 // Fail on any violation (vs. just deny)
};

// ============================================================================
// Sandbox Context
// ============================================================================

struct VjSandbox;

struct VjSandboxStats {
    uint64_t fs_read_violations;
    uint64_t fs_write_violations;
    uint64_t net_violations;
    uint64_t proc_violations;
    uint64_t resource_violations;
    uint64_t total_violations;
    
    size_t current_memory;
    size_t peak_memory;
    uint64_t cpu_time_used_ms;
    size_t open_files;
};

// ============================================================================
// Violation Handler
// ============================================================================

enum VjViolationType {
    VJ_VIOLATION_FS_READ,
    VJ_VIOLATION_FS_WRITE,
    VJ_VIOLATION_FS_CREATE,
    VJ_VIOLATION_FS_DELETE,
    VJ_VIOLATION_FS_EXEC,
    VJ_VIOLATION_NET_CONNECT,
    VJ_VIOLATION_NET_LISTEN,
    VJ_VIOLATION_PROC_SPAWN,
    VJ_VIOLATION_MEMORY_LIMIT,
    VJ_VIOLATION_CPU_LIMIT,
    VJ_VIOLATION_FILE_LIMIT,
    VJ_VIOLATION_FFI,
    VJ_VIOLATION_CAPABILITY_DENIED,
};

using VjViolationHandler = void(
    VjSandbox* sandbox,
    VjViolationType type,
    const char* details,
    void* user_data
);

// ============================================================================
// API Functions
// ============================================================================

/**
 * Create a default sandbox policy with no capabilities.
 */
VjSandboxPolicy vj_sandbox_policy_default(void);

/**
 * Create a permissive sandbox policy (for development).
 */
VjSandboxPolicy vj_sandbox_policy_permissive(void);

/**
 * Create a minimal sandbox policy (read-only, no network).
 */
VjSandboxPolicy vj_sandbox_policy_minimal(void);

/**
 * Add a path permission to the policy.
 */
bool vj_sandbox_policy_add_path(
    VjSandboxPolicy* policy,
    const char* path,
    uint32_t allowed,
    uint32_t denied
);

/**
 * Add a network permission to the policy.
 */
bool vj_sandbox_policy_add_net(
    VjSandboxPolicy* policy,
    const char* host,
    uint16_t port_min,
    uint16_t port_max,
    bool allow_connect,
    bool allow_listen
);

/**
 * Add an allowed environment variable.
 */
bool vj_sandbox_policy_add_env(VjSandboxPolicy* policy, const char* var_name);

/**
 * Free policy resources.
 */
void vj_sandbox_policy_free(VjSandboxPolicy* policy);

/**
 * Create a new sandbox with the given policy.
 */
VjSandbox* vj_sandbox_create(const VjSandboxPolicy* policy);

/**
 * Destroy a sandbox.
 */
void vj_sandbox_destroy(VjSandbox* sandbox);

/**
 * Set violation handler.
 */
void vj_sandbox_set_violation_handler(
    VjSandbox* sandbox,
    VjViolationHandler* handler,
    void* user_data
);

/**
 * Check if a capability is allowed.
 */
bool vj_sandbox_check_cap(VjSandbox* sandbox, VjCapability cap);

/**
 * Check if file access is allowed.
 */
bool vj_sandbox_check_file(VjSandbox* sandbox, const char* path, VjCapability access);

/**
 * Check if network access is allowed.
 */
bool vj_sandbox_check_net(VjSandbox* sandbox, const char* host, uint16_t port, bool is_connect);

/**
 * Check if process spawning is allowed.
 */
bool vj_sandbox_check_spawn(VjSandbox* sandbox, const char* command);

/**
 * Check and allocate memory (respects limits).
 */
bool vj_sandbox_check_alloc(VjSandbox* sandbox, size_t size);

/**
 * Release memory allocation tracking.
 */
void vj_sandbox_release_alloc(VjSandbox* sandbox, size_t size);

/**
 * Track file descriptor opening.
 */
bool vj_sandbox_track_fd_open(VjSandbox* sandbox);

/**
 * Track file descriptor closing.
 */
void vj_sandbox_track_fd_close(VjSandbox* sandbox);

/**
 * Get sandbox statistics.
 */
VjSandboxStats vj_sandbox_get_stats(VjSandbox* sandbox);

/**
 * Reset sandbox statistics.
 */
void vj_sandbox_reset_stats(VjSandbox* sandbox);

/**
 * Enter sandbox (apply OS-level restrictions if available).
 * Returns false if sandbox could not be fully applied.
 */
bool vj_sandbox_enter(VjSandbox* sandbox);

/**
 * Check if currently in sandbox.
 */
bool vj_sandbox_is_active(VjSandbox* sandbox);

/**
 * Get the current thread's sandbox (if any).
 */
VjSandbox* vj_sandbox_current(void);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * Match a path against a glob pattern.
 */
bool vj_sandbox_path_matches(const char* pattern, const char* path);

/**
 * Match a host against a pattern.
 */
bool vj_sandbox_host_matches(const char* pattern, const char* host);

/**
 * Get capability name as string.
 */
const char* vj_capability_name(VjCapability cap);

/**
 * Get violation type name as string.
 */
const char* vj_violation_type_name(VjViolationType type);


#endif // VJ_SANDBOX_H
