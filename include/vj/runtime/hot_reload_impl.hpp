#pragma once
/**
 * @file hot_reload_impl.hpp
 * @brief C++20 hot-reload implementation hooks.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "vj/hot_reload.hpp"

struct VjJsonValue;
struct VjVM;

namespace vj::runtime {

VjFileWatcher* file_watcher_create_impl(const VjFileWatcherConfig* config);
void file_watcher_destroy_impl(VjFileWatcher* watcher);
bool file_watcher_start_impl(VjFileWatcher* watcher);
void file_watcher_stop_impl(VjFileWatcher* watcher);
bool file_watcher_is_running_impl(const VjFileWatcher* watcher);
int file_watcher_poll_impl(VjFileWatcher* watcher, uint32_t timeout_ms);
bool file_watcher_add_path_impl(VjFileWatcher* watcher, const char* path);
bool file_watcher_remove_path_impl(VjFileWatcher* watcher, const char* path);

VjHotReloadConfig hot_reload_default_config_impl(void);
VjHotReload* hot_reload_create_impl(VjVM* vm, const VjHotReloadConfig* config);
void hot_reload_set_poll_hook_impl(VjHotReloadPollHook* hook, void* user_data);
void hot_reload_clear_poll_hook_impl(void);
bool hot_reload_should_restart_impl(const VjHotReload* hr);
void hot_reload_clear_restart_impl(VjHotReload* hr);
void hot_reload_destroy_impl(VjHotReload* hr);
void hot_reload_set_enabled_impl(VjHotReload* hr, bool enabled);
bool hot_reload_is_enabled_impl(const VjHotReload* hr);
bool hot_reload_watch_program_impl(VjHotReload* hr, const char* program_path);
bool hot_reload_add_watch_impl(VjHotReload* hr, const char* path);
bool hot_reload_remove_watch_impl(VjHotReload* hr, const char* path);
VjHotReloadStatus hot_reload_check_impl(VjHotReload* hr);
VjHotReloadStatus hot_reload_trigger_impl(VjHotReload* hr);
VjHotReloadStatus hot_reload_file_impl(VjHotReload* hr, const char* file_path);
bool hot_reload_get_last_info_impl(const VjHotReload* hr, VjHotReloadInfo* info);
bool hot_reload_has_pending_changes_impl(const VjHotReload* hr);
const char** hot_reload_get_pending_files_impl(const VjHotReload* hr, size_t* count);
void hot_reload_clear_pending_impl(VjHotReload* hr);
void hot_reload_set_notification_sink_impl(
    VjHotReload* hr,
    VjHotReloadNotificationCallback* callback,
    void* user_data);
bool hot_reload_attach_debug_server_impl(VjHotReload* hr, VjDebugServer* server);
void hot_reload_detach_debug_server_impl(VjHotReload* hr);
VjJsonValue* hot_reload_handle_request_impl(VjHotReload* hr, VjJsonValue* request);
void hot_reload_set_state_policy_impl(VjHotReload* hr, VjStatePreservePolicy policy);
VjStatePreservePolicy hot_reload_get_state_policy_impl(const VjHotReload* hr);

}  // namespace vj::runtime
