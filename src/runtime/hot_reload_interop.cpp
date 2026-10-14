/**
 * @file hot_reload_interop.cpp
 * @brief C ABI bridge for hot-reload runtime.
 */

#include "vj/runtime/hot_reload_impl.hpp"

#include "vj/hot_reload.hpp"
#include "vj/json.hpp"

VjFileWatcher* vj_file_watcher_create(const VjFileWatcherConfig* config) {
    return vj::runtime::file_watcher_create_impl(config);
}

void vj_file_watcher_destroy(VjFileWatcher* watcher) {
    vj::runtime::file_watcher_destroy_impl(watcher);
}

bool vj_file_watcher_start(VjFileWatcher* watcher) {
    return vj::runtime::file_watcher_start_impl(watcher);
}

void vj_file_watcher_stop(VjFileWatcher* watcher) {
    vj::runtime::file_watcher_stop_impl(watcher);
}

bool vj_file_watcher_is_running(const VjFileWatcher* watcher) {
    return vj::runtime::file_watcher_is_running_impl(watcher);
}

int vj_file_watcher_poll(VjFileWatcher* watcher, uint32_t timeout_ms) {
    return vj::runtime::file_watcher_poll_impl(watcher, timeout_ms);
}

bool vj_file_watcher_add_path(VjFileWatcher* watcher, const char* path) {
    return vj::runtime::file_watcher_add_path_impl(watcher, path);
}

bool vj_file_watcher_remove_path(VjFileWatcher* watcher, const char* path) {
    return vj::runtime::file_watcher_remove_path_impl(watcher, path);
}

VjHotReloadConfig vj_hot_reload_default_config(void) {
    return vj::runtime::hot_reload_default_config_impl();
}

VjHotReload* vj_hot_reload_create(VjVM* vm, const VjHotReloadConfig* config) {
    return vj::runtime::hot_reload_create_impl(vm, config);
}

void vj_hot_reload_set_poll_hook(VjHotReloadPollHook* hook, void* user_data) {
    vj::runtime::hot_reload_set_poll_hook_impl(hook, user_data);
}

void vj_hot_reload_clear_poll_hook(void) {
    vj::runtime::hot_reload_clear_poll_hook_impl();
}

bool vj_hot_reload_should_restart(const VjHotReload* hr) {
    return vj::runtime::hot_reload_should_restart_impl(hr);
}

void vj_hot_reload_clear_restart(VjHotReload* hr) {
    vj::runtime::hot_reload_clear_restart_impl(hr);
}

void vj_hot_reload_destroy(VjHotReload* hr) {
    vj::runtime::hot_reload_destroy_impl(hr);
}

void vj_hot_reload_set_enabled(VjHotReload* hr, bool enabled) {
    vj::runtime::hot_reload_set_enabled_impl(hr, enabled);
}

bool vj_hot_reload_is_enabled(const VjHotReload* hr) {
    return vj::runtime::hot_reload_is_enabled_impl(hr);
}

bool vj_hot_reload_watch_program(VjHotReload* hr, const char* program_path) {
    return vj::runtime::hot_reload_watch_program_impl(hr, program_path);
}

bool vj_hot_reload_add_watch(VjHotReload* hr, const char* path) {
    return vj::runtime::hot_reload_add_watch_impl(hr, path);
}

bool vj_hot_reload_remove_watch(VjHotReload* hr, const char* path) {
    return vj::runtime::hot_reload_remove_watch_impl(hr, path);
}

VjHotReloadStatus vj_hot_reload_check(VjHotReload* hr) {
    return vj::runtime::hot_reload_check_impl(hr);
}

VjHotReloadStatus vj_hot_reload_trigger(VjHotReload* hr) {
    return vj::runtime::hot_reload_trigger_impl(hr);
}

VjHotReloadStatus vj_hot_reload_file(VjHotReload* hr, const char* file_path) {
    return vj::runtime::hot_reload_file_impl(hr, file_path);
}

bool vj_hot_reload_get_last_info(const VjHotReload* hr, VjHotReloadInfo* info) {
    return vj::runtime::hot_reload_get_last_info_impl(hr, info);
}

bool vj_hot_reload_has_pending_changes(const VjHotReload* hr) {
    return vj::runtime::hot_reload_has_pending_changes_impl(hr);
}

const char** vj_hot_reload_get_pending_files(const VjHotReload* hr, size_t* count) {
    return vj::runtime::hot_reload_get_pending_files_impl(hr, count);
}

void vj_hot_reload_clear_pending(VjHotReload* hr) {
    vj::runtime::hot_reload_clear_pending_impl(hr);
}

void vj_hot_reload_set_notification_sink(
    VjHotReload* hr,
    VjHotReloadNotificationCallback* callback,
    void* user_data) {
    vj::runtime::hot_reload_set_notification_sink_impl(hr, callback, user_data);
}

bool vj_hot_reload_attach_debug_server(VjHotReload* hr, VjDebugServer* server) {
    return vj::runtime::hot_reload_attach_debug_server_impl(hr, server);
}

void vj_hot_reload_detach_debug_server(VjHotReload* hr) {
    vj::runtime::hot_reload_detach_debug_server_impl(hr);
}

VjJsonValue* vj_hot_reload_handle_request(VjHotReload* hr, VjJsonValue* request) {
    return vj::runtime::hot_reload_handle_request_impl(hr, request);
}

void vj_hot_reload_set_state_policy(VjHotReload* hr, VjStatePreservePolicy policy) {
    vj::runtime::hot_reload_set_state_policy_impl(hr, policy);
}

VjStatePreservePolicy vj_hot_reload_get_state_policy(const VjHotReload* hr) {
    return vj::runtime::hot_reload_get_state_policy_impl(hr);
}
