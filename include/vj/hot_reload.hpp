/**
 * @file hot_reload.h
 * @brief Hot Reload Support for VJ Language
 * 
 * Provides hot reload functionality for the VJ runtime and debug server.
 * This module enables:
 * - File system watching for source file changes
 * - Incremental recompilation of changed modules
 * - Safe code swapping while preserving runtime state
 * - Debug session continuity during reloads
 * 
 * Platform Support:
 * - macOS: Uses kqueue + EVFILT_VNODE
 * - Linux: Uses inotify
 * - Windows: Uses ReadDirectoryChangesW
 */

#ifndef VJ_HOT_RELOAD_HPP
#define VJ_HOT_RELOAD_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "vj/platform.hpp"

// ============================================================================
// Forward Declarations
// ============================================================================

struct VjVM;
struct VjDebugServer;
struct VjHotReload;
struct VjFileWatcher;
using VjHotReloadPollHook = void(void* user_data);

// ============================================================================
// File Watcher Events
// ============================================================================

/**
 * @brief Types of file system events
 */
enum VjFileEvent {
    VJ_FILE_EVENT_NONE = 0,
    VJ_FILE_EVENT_MODIFIED = 1 << 0,  // File content modified
    VJ_FILE_EVENT_CREATED  = 1 << 1,  // File created
    VJ_FILE_EVENT_DELETED  = 1 << 2,  // File deleted
    VJ_FILE_EVENT_RENAMED  = 1 << 3,  // File renamed
    VJ_FILE_EVENT_ALL      = 0x0F     // All events
};

/**
 * @brief File change notification
 */
struct VjFileChange {
    const char* path;           // Absolute path to the file
    VjFileEvent event;          // Type of event
    uint64_t timestamp;         // Time of change (milliseconds since epoch)
};

/**
 * @brief Callback for file change notifications
 * 
 * @param change Information about the file change
 * @param user_data User-provided context pointer
 */
using VjFileChangeCallback = void(const VjFileChange* change, void* user_data);

// ============================================================================
// File Watcher API
// ============================================================================

/**
 * @brief File watcher configuration
 */
struct VjFileWatcherConfig {
    const char** watch_paths;      // Paths to watch (files or directories)
    size_t watch_path_count;       // Number of paths
    const char** extensions;       // File extensions to filter (e.g., ".vj")
    size_t extension_count;        // Number of extensions (0 = watch all)
    bool recursive;                // Watch subdirectories recursively
    uint32_t debounce_ms;          // Debounce interval in milliseconds
    VjFileChangeCallback* callback; // Callback for changes
    void* user_data;               // User data for callback
};

/**
 * @brief Create a new file watcher
 * 
 * @param config Watcher configuration
 * @return New watcher instance or NULL on failure
 */
VjFileWatcher* vj_file_watcher_create(const VjFileWatcherConfig* config);

/**
 * @brief Destroy a file watcher
 * 
 * @param watcher Watcher to destroy
 */
void vj_file_watcher_destroy(VjFileWatcher* watcher);

/**
 * @brief Start watching for file changes
 * 
 * This function starts the watcher in a background thread.
 * 
 * @param watcher The watcher
 * @return true on success
 */
bool vj_file_watcher_start(VjFileWatcher* watcher);

/**
 * @brief Stop watching for file changes
 * 
 * @param watcher The watcher
 */
void vj_file_watcher_stop(VjFileWatcher* watcher);

/**
 * @brief Check if the watcher is running
 * 
 * @param watcher The watcher
 * @return true if running
 */
bool vj_file_watcher_is_running(const VjFileWatcher* watcher);

/**
 * @brief Poll for file changes (non-blocking)
 * 
 * Use this for single-threaded applications instead of start/stop.
 * 
 * @param watcher The watcher
 * @param timeout_ms Maximum time to wait (0 = no wait)
 * @return Number of changes detected
 */
int vj_file_watcher_poll(VjFileWatcher* watcher, uint32_t timeout_ms);

/**
 * @brief Add a path to watch
 * 
 * @param watcher The watcher
 * @param path Path to watch
 * @return true on success
 */
bool vj_file_watcher_add_path(VjFileWatcher* watcher, const char* path);

/**
 * @brief Remove a path from watching
 * 
 * @param watcher The watcher
 * @param path Path to stop watching
 * @return true if path was being watched
 */
bool vj_file_watcher_remove_path(VjFileWatcher* watcher, const char* path);

// ============================================================================
// Hot Reload Status
// ============================================================================

/**
 * @brief Hot reload status codes
 */
enum VjHotReloadStatus {
    VJ_HOT_RELOAD_SUCCESS,           // Reload completed successfully
    VJ_HOT_RELOAD_PENDING,           // Changes detected, reload pending
    VJ_HOT_RELOAD_IN_PROGRESS,       // Reload in progress
    VJ_HOT_RELOAD_COMPILE_ERROR,     // Compilation error in changed file
    VJ_HOT_RELOAD_TYPE_ERROR,        // Type mismatch prevents safe reload
    VJ_HOT_RELOAD_STATE_CONFLICT,    // Cannot preserve state during reload
    VJ_HOT_RELOAD_DISABLED,          // Hot reload is disabled
    VJ_HOT_RELOAD_ERROR              // General error
};

/**
 * @brief Detailed information about a reload operation
 */
struct VjHotReloadInfo {
    VjHotReloadStatus status;       // Current status
    const char* message;            // Status message
    const char** changed_files;     // List of changed files
    size_t changed_file_count;      // Number of changed files
    const char** reloaded_modules;  // List of reloaded modules
    size_t reloaded_module_count;   // Number of reloaded modules
    const char** error_files;       // Files with errors
    size_t error_count;             // Number of error files
    uint64_t reload_time_ms;        // Time taken to reload
};

// A reload notification is a runtime fact, not a debugger protocol message.
// The callback receives this fixed-layout value synchronously and must not
// retain pointers supplied by the owning VjHotReload instance.
struct VjHotReloadNotification {
    uint32_t struct_size;
    uint32_t status;
    uint64_t reloaded_module_count;
    uint64_t error_count;
    uint64_t reload_time_ms;
};

using VjHotReloadNotificationCallback = void(
    const VjHotReloadNotification* notification,
    void* user_data);

// ============================================================================
// Hot Reload Callbacks
// ============================================================================

/**
 * @brief Callback before a reload starts
 * 
 * Return false to cancel the reload.
 * 
 * @param hr Hot reload instance
 * @param changed_files Files that changed
 * @param count Number of changed files
 * @param user_data User context
 * @return true to proceed with reload, false to cancel
 */
using VjHotReloadPreCallback = bool(VjHotReload* hr,
                                    const char** changed_files,
                                    size_t count,
                                    void* user_data);

/**
 * @brief Callback after a reload completes
 * 
 * @param hr Hot reload instance
 * @param info Reload information
 * @param user_data User context
 */
using VjHotReloadPostCallback = void(VjHotReload* hr,
                                     const VjHotReloadInfo* info,
                                     void* user_data);

/**
 * Compile and publish a watched generation using the owning runtime's
 * compiler pipeline. The callback runs on the VM/polling thread and must
 * leave the old VM state intact when it returns an error.
 */
using VjHotReloadCompileCallback = VjHotReloadStatus(
    VjVM* vm, const char* program_path, const char** changed_files, size_t count,
    void* user_data);

// ============================================================================
// Hot Reload Configuration
// ============================================================================

/**
 * @brief Hot reload configuration options
 */
struct VjHotReloadConfig {
    bool enabled;                    // Enable hot reload
    bool auto_reload;                // Automatically reload on file change
    bool restart_on_change;          // Stop and restart the owning run loop on change
    bool preserve_state;             // Try to preserve global state
    bool pause_on_error;             // Pause execution on reload error
    uint32_t debounce_ms;            // Debounce interval (default: 100ms)
    const char** watch_paths;        // Additional paths to watch
    size_t watch_path_count;         // Number of watch paths
    VjHotReloadPreCallback* pre_callback;   // Pre-reload callback
    VjHotReloadCompileCallback* compile_callback; // Owner-provided compiler/publisher
    VjHotReloadPostCallback* post_callback; // Post-reload callback
    void* callback_user_data;        // User data for callbacks
};

/**
 * @brief Get default hot reload configuration
 */
VjHotReloadConfig vj_hot_reload_default_config(void);

// ============================================================================
// Hot Reload API
// ============================================================================

/**
 * @brief Create a hot reload manager
 * 
 * @param vm The VM instance to manage
 * @param config Configuration options (NULL for defaults)
 * @return New hot reload instance or NULL on failure
 */
VjHotReload* vj_hot_reload_create(VjVM* vm, const VjHotReloadConfig* config);

/**
 * @brief Destroy a hot reload manager
 * 
 * @param hr Hot reload instance to destroy
 */
void vj_hot_reload_destroy(VjHotReload* hr);

/**
 * @brief Register a same-thread poll hook for environments that own the event loop.
 *
 * The registered hook is invoked by runtime polling sites such as HTTP server
 * request pumps, allowing hot reload to run on the VM thread instead of a
 * background watcher thread.
 */
void vj_hot_reload_set_poll_hook(VjHotReloadPollHook* hook, void* user_data);

/**
 * @brief Clear the active poll hook.
 */
void vj_hot_reload_clear_poll_hook(void);

/**
 * @brief Invoke the active poll hook, if any.
 */
void vj_hot_reload_pump_poll_hook(void);

/**
 * @brief Check whether the owner should restart after the latest change.
 */
bool vj_hot_reload_should_restart(const VjHotReload* hr);

/**
 * @brief Clear the pending restart request.
 */
void vj_hot_reload_clear_restart(VjHotReload* hr);

/**
 * @brief Enable or disable hot reload
 * 
 * @param hr Hot reload instance
 * @param enabled Whether to enable
 */
void vj_hot_reload_set_enabled(VjHotReload* hr, bool enabled);

/**
 * @brief Check if hot reload is enabled
 * 
 * @param hr Hot reload instance
 * @return true if enabled
 */
bool vj_hot_reload_is_enabled(const VjHotReload* hr);

/**
 * @brief Start watching files for the given program
 * 
 * @param hr Hot reload instance
 * @param program_path Main program file path
 * @return true on success
 */
bool vj_hot_reload_watch_program(VjHotReload* hr, const char* program_path);

/**
 * @brief Add an additional file or directory to watch
 * 
 * @param hr Hot reload instance
 * @param path Path to watch
 * @return true on success
 */
bool vj_hot_reload_add_watch(VjHotReload* hr, const char* path);

/**
 * @brief Remove a file or directory from watching
 * 
 * @param hr Hot reload instance
 * @param path Path to stop watching
 * @return true if path was being watched
 */
bool vj_hot_reload_remove_watch(VjHotReload* hr, const char* path);

/**
 * @brief Check for pending changes and reload if necessary
 * 
 * This should be called periodically (e.g., in the debug loop).
 * 
 * @param hr Hot reload instance
 * @return Current status
 */
VJ_API VjHotReloadStatus vj_hot_reload_check(VjHotReload* hr);

/**
 * @brief Manually trigger a reload
 * 
 * Forces recompilation and reload of all watched files.
 * 
 * @param hr Hot reload instance
 * @return Reload status
 */
VjHotReloadStatus vj_hot_reload_trigger(VjHotReload* hr);

/**
 * @brief Reload a specific file
 * 
 * @param hr Hot reload instance
 * @param file_path Path to the file to reload
 * @return Reload status
 */
VjHotReloadStatus vj_hot_reload_file(VjHotReload* hr, const char* file_path);

/**
 * @brief Get information about the last reload
 * 
 * @param hr Hot reload instance
 * @param info Output parameter for reload info
 * @return true if info was available
 */
bool vj_hot_reload_get_last_info(const VjHotReload* hr, VjHotReloadInfo* info);

/**
 * @brief Check if there are pending changes
 * 
 * @param hr Hot reload instance
 * @return true if changes are pending
 */
bool vj_hot_reload_has_pending_changes(const VjHotReload* hr);

/**
 * @brief Get the list of pending changed files
 * 
 * @param hr Hot reload instance
 * @param count Output parameter for count
 * @return Array of file paths (valid until next check/reload)
 */
const char** vj_hot_reload_get_pending_files(const VjHotReload* hr, size_t* count);

/**
 * @brief Clear pending changes without reloading
 * 
 * @param hr Hot reload instance
 */
void vj_hot_reload_clear_pending(VjHotReload* hr);

/**
 * @brief Register the runtime notification sink for reload completion.
 *
 * The sink keeps protocol presentation outside the hot-reload runtime. Passing
 * NULL clears the sink. The callback runs on the thread performing reload.
 */
void vj_hot_reload_set_notification_sink(
    VjHotReload* hr,
    VjHotReloadNotificationCallback* callback,
    void* user_data);

// ============================================================================
// Legacy Debug Server Integration
// ============================================================================

/**
 * @brief Attach hot reload to a debug server
 * 
 * This legacy adapter remains ABI-compatible for existing in-process callers.
 * New diagnostic backends must use vj_hot_reload_set_notification_sink so
 * protocol objects never enter the hot-reload runtime.
 * 
 * @param hr Hot reload instance
 * @param server Debug server to attach to
 * @return true on success
 */
bool vj_hot_reload_attach_debug_server(VjHotReload* hr, VjDebugServer* server);

/**
 * @brief Detach hot reload from debug server
 * 
 * @param hr Hot reload instance
 */
void vj_hot_reload_detach_debug_server(VjHotReload* hr);

/**
 * @brief Handle hot reload DAP request
 * 
 * Processes custom "hotReload" requests from the debug client.
 * 
 * @param hr Hot reload instance
 * @param request Request arguments (JSON)
 * @return Response JSON (caller must free)
 */
struct VjJsonValue* vj_hot_reload_handle_request(VjHotReload* hr, 
                                                   struct VjJsonValue* request);

// ============================================================================
// State Preservation
// ============================================================================

/**
 * @brief State preservation policy
 */
enum VjStatePreservePolicy {
    VJ_STATE_PRESERVE_NONE,      // Don't preserve any state
    VJ_STATE_PRESERVE_GLOBALS,   // Preserve global variables
    VJ_STATE_PRESERVE_ALL,       // Preserve all state (experimental)
};

/**
 * @brief Set state preservation policy
 * 
 * @param hr Hot reload instance
 * @param policy State preservation policy
 */
void vj_hot_reload_set_state_policy(VjHotReload* hr, VjStatePreservePolicy policy);

/**
 * @brief Get current state preservation policy
 * 
 * @param hr Hot reload instance
 * @return Current policy
 */
VjStatePreservePolicy vj_hot_reload_get_state_policy(const VjHotReload* hr);

#endif /* VJ_HOT_RELOAD_H */
