/**
 * @file test_hot_reload.cpp
 * @brief Tests for VJ Hot Reload functionality
 */

#include <cstdint>
#include <sys/syslimits.h>
#include <cstdlib>
#include "../test.h"
#include "vj/vm.hpp"
#include "vj/hot_reload.hpp"
#include "vj/hot_reload_view.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <system_error>
#include <limits.h>
#include <utime.h>
#include <unistd.h>
#include <utility>

// ============================================================================
// Stubs for debug_server (not needed for hot reload unit tests)
// ============================================================================

void vj_debug_server_send_event(VjDebugServer* server, const char* event, VjJsonValue* body) {
    (void)server;
    (void)event;
    (void)body;
    // Stub - do nothing in tests
}

// ============================================================================
// Test Helpers
// ============================================================================

static const char* test_program_content = 
    "func main() {\n"
    "    print(\"Hello, World!\");\n"
    "}\n";

static const char* test_program_modified =
    "func main() {\n"
    "    print(\"Hello, Hot Reload!\");\n"
    "}\n";

static char test_file_path[256];
static char test_dir_path[256];

static void create_test_file(const char* content) {
    // Get temp directory
    const char* tmpdir = getenv("TMPDIR"); // NOLINT(concurrency-mt-unsafe): serial test harness boundary.
    if (!tmpdir) tmpdir = "/tmp";
    
    snprintf(test_dir_path, sizeof(test_dir_path), "%s/vj_hot_reload_test", tmpdir);
    snprintf(test_file_path, sizeof(test_file_path), "%s/test.vj", test_dir_path);
    
    std::error_code error;
    std::filesystem::create_directories(test_dir_path, error);
    
    // Write test file
    FILE* f = fopen(test_file_path, "w");
    if (f) {
        fputs(content, f);
        fclose(f);
    }
}

static void cleanup_test_file(void) {
    std::error_code error;
    std::filesystem::remove_all(test_dir_path, error);
}

static void modify_test_file(const char* content) {
    // Small delay to ensure file system detects change
    usleep(10000);  // 10ms
    
    FILE* f = fopen(test_file_path, "w");
    if (f) {
        fputs(content, f);
        fclose(f);
    }
    
    usleep(10000);  // 10ms
}

static void touch_test_file(void) {
    usleep(10000);  // 10ms
    struct utimbuf times;
    const time_t now = time(nullptr);
    times.actime = now;
    times.modtime = now;
    utime(test_file_path, &times);
    usleep(10000);  // 10ms
}

// ============================================================================
// File Watcher Tests
// ============================================================================

static int callback_count = 0;
static VjFileEvent last_event = VJ_FILE_EVENT_NONE;
static char last_path[256] = {};

static void test_file_callback(const VjFileChange* change, void* user_data) {
    (void)user_data;
    callback_count++;
    last_event = change->event;
    strncpy(last_path, change->path, sizeof(last_path) - 1);
}

TEST(test_file_watcher_create) {
    const char* extensions[] = {".vj"}; // NOLINT(misc-const-correctness): file-watcher ABI uses a pointer array.
    VjFileWatcherConfig const config = {.watch_paths = nullptr,
                                        .watch_path_count = 0,
                                        .extensions = extensions,
                                        .extension_count = 1,
                                        .recursive = false,
                                        .debounce_ms = 50,
                                        .callback = test_file_callback,
                                        .user_data = nullptr};

    VjFileWatcher* watcher = vj_file_watcher_create(&config);
    ASSERT(watcher != nullptr, "file watcher should be created");
    
    vj_file_watcher_destroy(watcher);
}

TEST(test_file_watcher_add_path) {
    create_test_file(test_program_content);

    const char* extensions[] = {".vj"}; // NOLINT(misc-const-correctness): file-watcher ABI uses a pointer array.
    VjFileWatcherConfig const config = {.watch_paths = nullptr,
                                        .watch_path_count = 0,
                                        .extensions = extensions,
                                        .extension_count = 1,
                                        .recursive = false,
                                        .debounce_ms = 50,
                                        .callback = test_file_callback,
                                        .user_data = nullptr};

    VjFileWatcher* watcher = vj_file_watcher_create(&config);
    ASSERT(watcher != nullptr, "file watcher should be created");
    
    bool result = vj_file_watcher_add_path(watcher, test_file_path);
    ASSERT(result == true, "adding path should succeed");
    
    // Adding same path again should succeed (already watching)
    result = vj_file_watcher_add_path(watcher, test_file_path);
    ASSERT(result == true, "adding same path should succeed");
    
    // Remove path
    result = vj_file_watcher_remove_path(watcher, test_file_path);
    ASSERT(result == true, "removing path should succeed");
    
    // Removing non-existent path should fail
    result = vj_file_watcher_remove_path(watcher, "/nonexistent/path.vj");
    ASSERT(result == false, "removing non-existent path should fail");
    
    vj_file_watcher_destroy(watcher);
    cleanup_test_file();
}

TEST(test_file_watcher_poll) {
    create_test_file(test_program_content);
    callback_count = 0;

    const char* extensions[] = {".vj"}; // NOLINT(misc-const-correctness): file-watcher ABI uses a pointer array.
    VjFileWatcherConfig const config = {.watch_paths = nullptr,
                                        .watch_path_count = 0,
                                        .extensions = extensions,
                                        .extension_count = 1,
                                        .recursive = false,
                                        .debounce_ms = 10,
                                        .callback = test_file_callback,
                                        .user_data = nullptr};

    VjFileWatcher* watcher = vj_file_watcher_create(&config);
    ASSERT(watcher != nullptr, "file watcher should be created");
    
    vj_file_watcher_add_path(watcher, test_file_path);
    
    // Initial poll should return 0 (no changes)
    int changes = vj_file_watcher_poll(watcher, 0);
    // Note: Changes might be 0 initially
    (void)changes;
    
    // Modify the file
    modify_test_file(test_program_modified);
    
    // Poll with timeout to allow detection
    usleep(100000);  // 100ms
    changes = vj_file_watcher_poll(watcher, 100);
    
    // Platform-specific: kqueue/inotify should detect the change
    // Windows polling might need longer delay
    (void)changes;
    
    vj_file_watcher_destroy(watcher);
    cleanup_test_file();
}

TEST(test_file_watcher_touch_detected) {
    create_test_file(test_program_content);
    callback_count = 0;
    last_event = VJ_FILE_EVENT_NONE;
    last_path[0] = '\0';

    const char* extensions[] = {".vj"}; // NOLINT(misc-const-correctness): file-watcher ABI uses a pointer array.
    VjFileWatcherConfig const config = {.watch_paths = nullptr,
                                        .watch_path_count = 0,
                                        .extensions = extensions,
                                        .extension_count = 1,
                                        .recursive = false,
                                        .debounce_ms = 10,
                                        .callback = test_file_callback,
                                        .user_data = nullptr};

    VjFileWatcher* watcher = vj_file_watcher_create(&config);
    ASSERT(watcher != nullptr, "file watcher should be created");
    ASSERT(vj_file_watcher_add_path(watcher, test_file_path) == true,
           "adding path should succeed");

    touch_test_file();
    const uint64_t deadline = ((uint64_t)time(nullptr) * 1000) + 1000;
    while (callback_count == 0 && (uint64_t)time(nullptr) * 1000 < deadline) {
        (void)vj_file_watcher_poll(watcher, 20);
        usleep(1000);
    }

    ASSERT(callback_count > 0, "touch should trigger at least one callback");
    ASSERT((last_event & VJ_FILE_EVENT_MODIFIED) != 0,
           "touch should be reported as a modified event");
    char expected_path[PATH_MAX] = {};
    ASSERT(realpath(test_file_path, expected_path) != nullptr,
           "watched file should have a canonical path");
    ASSERT(strcmp(last_path, expected_path) == 0,
           "touch callback should report the watched file path");

    vj_file_watcher_destroy(watcher);
    cleanup_test_file();
}

// ============================================================================
// Hot Reload Configuration Tests
// ============================================================================

TEST(test_hot_reload_default_config) {
    VjHotReloadConfig const config = vj_hot_reload_default_config();

    ASSERT(config.enabled == true, "enabled should be true by default");
    ASSERT(config.auto_reload == true, "auto_reload should be true by default");
    ASSERT(config.preserve_state == true, "preserve_state should be true by default");
    ASSERT(config.pause_on_error == true, "pause_on_error should be true by default");
    ASSERT(config.debounce_ms > 0, "debounce_ms should be positive");
}

TEST(test_hot_reload_create_destroy) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr, "VM should be created");
    
    VjHotReload* hr = vj_hot_reload_create(vm, nullptr);
    ASSERT(hr != nullptr, "hot reload should be created");
    
    ASSERT(vj_hot_reload_is_enabled(hr) == true, "hot reload should be enabled");
    
    vj_hot_reload_destroy(hr);
    vj_vm_destroy(vm);
}

TEST(test_hot_reload_create_with_config) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr, "VM should be created");
    
    VjHotReloadConfig config = vj_hot_reload_default_config();
    config.enabled = false;
    config.auto_reload = false;
    config.debounce_ms = 200;
    
    VjHotReload* hr = vj_hot_reload_create(vm, &config);
    ASSERT(hr != nullptr, "hot reload should be created with config");
    
    ASSERT(vj_hot_reload_is_enabled(hr) == false, "hot reload should be disabled per config");
    
    vj_hot_reload_destroy(hr);
    vj_vm_destroy(vm);
}

TEST(test_hot_reload_raii_guards) {
    VjFileWatcherConfig const watcher_config = {.watch_paths = nullptr,
                                                .watch_path_count = 0,
                                                .extensions = nullptr,
                                                .extension_count = 0,
                                                .recursive = false,
                                                .debounce_ms = 0,
                                                .callback = nullptr,
                                                .user_data = nullptr};
    {
        vj::FileWatcherGuard watcher(vj_file_watcher_create(&watcher_config));
        ASSERT(watcher.raw() != nullptr, "file watcher guard should own the created watcher");
        vj::FileWatcherGuard moved_watcher(std::move(watcher));
        ASSERT(watcher.raw() == nullptr && moved_watcher.raw() != nullptr,
               "file watcher ownership should move exactly once");
    }

    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr, "VM should be created for hot-reload guard test");
    if (!vm) return;
    {
        vj::HotReloadGuard hot_reload(vj_hot_reload_create(vm, nullptr));
        ASSERT(hot_reload.raw() != nullptr, "hot-reload guard should own the created runtime");
        vj::HotReloadGuard moved_hot_reload(std::move(hot_reload));
        ASSERT(hot_reload.raw() == nullptr && moved_hot_reload.raw() != nullptr,
               "hot-reload ownership should move exactly once");
    }
    vj_vm_destroy(vm);
}

TEST(test_hot_reload_enable_disable) {
    VjVM* vm = vj_vm_create();
    VjHotReload* hr = vj_hot_reload_create(vm, nullptr);
    
    ASSERT(vj_hot_reload_is_enabled(hr) == true, "should start enabled");
    
    vj_hot_reload_set_enabled(hr, false);
    ASSERT(vj_hot_reload_is_enabled(hr) == false, "should be disabled");
    
    vj_hot_reload_set_enabled(hr, true);
    ASSERT(vj_hot_reload_is_enabled(hr) == true, "should be enabled again");
    
    vj_hot_reload_destroy(hr);
    vj_vm_destroy(vm);
}

// ============================================================================
// State Preservation Tests
// ============================================================================

TEST(test_hot_reload_state_policy) {
    VjVM* vm = vj_vm_create();
    VjHotReload* hr = vj_hot_reload_create(vm, nullptr);
    
    // Default should be PRESERVE_GLOBALS
    ASSERT(vj_hot_reload_get_state_policy(hr) == VJ_STATE_PRESERVE_GLOBALS, 
           "default policy should be PRESERVE_GLOBALS");
    
    vj_hot_reload_set_state_policy(hr, VJ_STATE_PRESERVE_NONE);
    ASSERT(vj_hot_reload_get_state_policy(hr) == VJ_STATE_PRESERVE_NONE,
           "policy should be PRESERVE_NONE");
    
    vj_hot_reload_set_state_policy(hr, VJ_STATE_PRESERVE_ALL);
    ASSERT(vj_hot_reload_get_state_policy(hr) == VJ_STATE_PRESERVE_ALL,
           "policy should be PRESERVE_ALL");
    
    vj_hot_reload_destroy(hr);
    vj_vm_destroy(vm);
}

// ============================================================================
// Watch Program Tests
// ============================================================================

TEST(test_hot_reload_watch_program) {
    create_test_file(test_program_content);
    
    VjVM* vm = vj_vm_create();
    VjHotReload* hr = vj_hot_reload_create(vm, nullptr);

    bool const result = vj_hot_reload_watch_program(hr, test_file_path);
    ASSERT(result == true, "watching program should succeed");
    
    vj_hot_reload_destroy(hr);
    vj_vm_destroy(vm);
    cleanup_test_file();
}

TEST(test_hot_reload_add_remove_watch) {
    create_test_file(test_program_content);
    
    VjVM* vm = vj_vm_create();
    VjHotReload* hr = vj_hot_reload_create(vm, nullptr);
    
    bool result = vj_hot_reload_add_watch(hr, test_file_path);
    ASSERT(result == true, "adding watch should succeed");
    
    result = vj_hot_reload_remove_watch(hr, test_file_path);
    ASSERT(result == true, "removing watch should succeed");
    
    // Should fail for non-existent
    result = vj_hot_reload_remove_watch(hr, test_file_path);
    ASSERT(result == false, "removing non-existent watch should fail");
    
    vj_hot_reload_destroy(hr);
    vj_vm_destroy(vm);
    cleanup_test_file();
}

// ============================================================================
// Pending Changes Tests
// ============================================================================

TEST(test_hot_reload_pending_changes) {
    VjVM* vm = vj_vm_create();
    VjHotReload* hr = vj_hot_reload_create(vm, nullptr);
    
    // Initially no pending changes
    ASSERT(vj_hot_reload_has_pending_changes(hr) == false, 
           "should have no pending changes initially");
    
    size_t count = 0;
    const char* const* files = vj_hot_reload_get_pending_files(hr, &count);
    ASSERT(count == 0, "pending count should be 0");
    (void)files;
    
    // Clear pending (should be no-op)
    vj_hot_reload_clear_pending(hr);
    ASSERT(vj_hot_reload_has_pending_changes(hr) == false,
           "should still have no pending changes");
    
    vj_hot_reload_destroy(hr);
    vj_vm_destroy(vm);
}

static VjHotReloadStatus failing_owner_compile(
    VjVM* vm, const char* program_path, const char** changed_files, size_t count,
    void* user_data) {
    (void)vm;
    (void)program_path;
    (void)changed_files;
    (void)count;
    (void)user_data;
    return VJ_HOT_RELOAD_COMPILE_ERROR;
}

static int reload_notification_count = 0;
static VjHotReloadNotification last_reload_notification = {};

static void on_reload_notification(const VjHotReloadNotification* notification,
                                   void* user_data) {
    ASSERT(user_data == &reload_notification_count,
           "notification callback should receive its registered context");
    ASSERT(notification != nullptr, "reload notification should be present");
    reload_notification_count++;
    last_reload_notification = *notification;
}

TEST(test_hot_reload_notification_sink_reports_runtime_facts) {
    create_test_file(test_program_content);
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr, "VM should be created for notification test");

    VjHotReloadConfig config = vj_hot_reload_default_config();
    config.compile_callback = failing_owner_compile;
    VjHotReload* hr = vj_hot_reload_create(vm, &config);
    ASSERT(hr != nullptr, "hot reload should be created for notification test");
    ASSERT(vj_hot_reload_watch_program(hr, test_file_path), "program should be watched");

    reload_notification_count = 0;
    last_reload_notification = {};
    vj_hot_reload_set_notification_sink(hr, on_reload_notification,
                                        &reload_notification_count);
    ASSERT_EQ(vj_hot_reload_file(hr, test_file_path), VJ_HOT_RELOAD_COMPILE_ERROR,
              "owner compile failure should still be observable through the notification sink");
    ASSERT_EQ(reload_notification_count, 1,
              "reload completion should notify the registered runtime sink exactly once");
    ASSERT_EQ(last_reload_notification.struct_size, sizeof(VjHotReloadNotification),
              "notification must publish its fixed-layout size");
    ASSERT_EQ(last_reload_notification.status, VJ_HOT_RELOAD_COMPILE_ERROR,
              "notification should carry the reload status without a protocol object");

    vj_hot_reload_set_notification_sink(hr, nullptr, nullptr);
    ASSERT_EQ(vj_hot_reload_file(hr, test_file_path), VJ_HOT_RELOAD_COMPILE_ERROR,
              "clearing the notification sink must not change reload behavior");
    ASSERT_EQ(reload_notification_count, 1,
              "cleared notification sink must not receive callbacks");

    vj_hot_reload_destroy(hr);
    vj_vm_destroy(vm);
    cleanup_test_file();
}

TEST(test_hot_reload_owner_compile_failure_keeps_vm_alive) {
    create_test_file(test_program_content);
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr, "VM should be created for owner compile failure test");

    VjHotReloadConfig config = vj_hot_reload_default_config();
    config.compile_callback = failing_owner_compile;
    config.restart_on_change = false;
    VjHotReload* hr = vj_hot_reload_create(vm, &config);
    ASSERT(hr != nullptr, "hot reload should be created for owner compile failure test");
    ASSERT(vj_hot_reload_watch_program(hr, test_file_path), "program should be watched");

    VjHotReloadStatus const status = vj_hot_reload_file(hr, test_file_path);
    ASSERT_EQ(status, VJ_HOT_RELOAD_COMPILE_ERROR,
              "owner compile failure should be reported directly");
    ASSERT(!vj_vm_is_halt_requested(vm), "failed owner compile must not halt the VM");
    ASSERT(!vj_hot_reload_has_pending_changes(hr),
           "failed owner compile should consume the current event");

    VjHotReloadInfo info{};
    ASSERT(vj_hot_reload_get_last_info(hr, &info), "reload failure info should be available");
    ASSERT_EQ(info.status, VJ_HOT_RELOAD_COMPILE_ERROR,
              "reload info should preserve owner compile failure");
    vj_hot_reload_destroy(hr);
    vj_vm_destroy(vm);
    cleanup_test_file();
}

TEST(test_hot_reload_check_no_changes) {
    VjVM* vm = vj_vm_create();
    VjHotReload* hr = vj_hot_reload_create(vm, nullptr);

    VjHotReloadStatus const status = vj_hot_reload_check(hr);
    ASSERT(status == VJ_HOT_RELOAD_SUCCESS, "check with no changes should succeed");
    
    vj_hot_reload_destroy(hr);
    vj_vm_destroy(vm);
}

TEST(test_hot_reload_check_disabled) {
    VjVM* vm = vj_vm_create();
    VjHotReload* hr = vj_hot_reload_create(vm, nullptr);
    
    vj_hot_reload_set_enabled(hr, false);

    VjHotReloadStatus const status = vj_hot_reload_check(hr);
    ASSERT(status == VJ_HOT_RELOAD_DISABLED, "check when disabled should return DISABLED");
    
    vj_hot_reload_destroy(hr);
    vj_vm_destroy(vm);
}

// ============================================================================
// Reload Info Tests
// ============================================================================

TEST(test_hot_reload_get_last_info) {
    VjVM* vm = vj_vm_create();
    VjHotReload* hr = vj_hot_reload_create(vm, nullptr);
    
    VjHotReloadInfo info;
    bool const result = vj_hot_reload_get_last_info(hr, &info);
    ASSERT(result == true, "getting last info should succeed");
    
    // Initially, status should be unset/success
    // (no reload has happened yet)
    
    vj_hot_reload_destroy(hr);
    vj_vm_destroy(vm);
}

// ============================================================================
// Null Safety Tests
// ============================================================================

TEST(test_hot_reload_null_safety) {
    // All functions should handle nullptr gracefully
    ASSERT(vj_hot_reload_is_enabled(nullptr) == false, "is_enabled(nullptr) should return false");
    
    vj_hot_reload_set_enabled(nullptr, true);  // Should not crash
    
    ASSERT(vj_hot_reload_has_pending_changes(nullptr) == false, 
           "has_pending_changes(nullptr) should return false");
    
    size_t count = 99;
    const char* const* files = vj_hot_reload_get_pending_files(nullptr, &count);
    ASSERT(files == nullptr, "get_pending_files(nullptr) should return nullptr");
    ASSERT(count == 0, "count should be set to 0");
    
    VjHotReloadInfo info;
    ASSERT(vj_hot_reload_get_last_info(nullptr, &info) == false, 
           "get_last_info(nullptr) should return false");
    
    ASSERT(vj_hot_reload_get_state_policy(nullptr) == VJ_STATE_PRESERVE_NONE,
           "get_state_policy(nullptr) should return PRESERVE_NONE");
    
    vj_hot_reload_set_state_policy(nullptr, VJ_STATE_PRESERVE_ALL);  // Should not crash
    vj_hot_reload_clear_pending(nullptr);  // Should not crash
    vj_hot_reload_destroy(nullptr);  // Should not crash
}

TEST(test_file_watcher_null_safety) {
    ASSERT(vj_file_watcher_is_running(nullptr) == false, 
           "is_running(nullptr) should return false");
    ASSERT(vj_file_watcher_poll(nullptr, 0) == 0, 
           "poll(nullptr) should return 0");
    ASSERT(vj_file_watcher_add_path(nullptr, "/path") == false,
           "add_path(nullptr) should return false");
    ASSERT(vj_file_watcher_remove_path(nullptr, "/path") == false,
           "remove_path(nullptr) should return false");
    
    vj_file_watcher_stop(nullptr);  // Should not crash
    vj_file_watcher_destroy(nullptr);  // Should not crash
}

// ============================================================================
// Main
// ============================================================================

static void run_file_watcher_tests(void) {
    TEST_RUN(test_file_watcher_create);
    TEST_RUN(test_file_watcher_add_path);
    TEST_RUN(test_file_watcher_poll);
    TEST_RUN(test_file_watcher_touch_detected);
}

static void run_hot_reload_configuration_tests(void) {
    TEST_RUN(test_hot_reload_default_config);
    TEST_RUN(test_hot_reload_create_destroy);
    TEST_RUN(test_hot_reload_create_with_config);
    TEST_RUN(test_hot_reload_raii_guards);
    TEST_RUN(test_hot_reload_enable_disable);
}

static void run_state_preservation_tests(void) {
    TEST_RUN(test_hot_reload_state_policy);
}

static void run_watch_program_tests(void) {
    TEST_RUN(test_hot_reload_watch_program);
    TEST_RUN(test_hot_reload_add_remove_watch);
}

static void run_pending_change_tests(void) {
    TEST_RUN(test_hot_reload_pending_changes);
    TEST_RUN(test_hot_reload_owner_compile_failure_keeps_vm_alive);
    TEST_RUN(test_hot_reload_check_no_changes);
    TEST_RUN(test_hot_reload_check_disabled);
}

static void run_reload_info_tests(void) {
    TEST_RUN(test_hot_reload_get_last_info);
}

static void run_null_safety_tests(void) {
    TEST_RUN(test_hot_reload_null_safety);
    TEST_RUN(test_file_watcher_null_safety);
}

int main(void) {
    TEST_BEGIN();
    run_file_watcher_tests();
    run_hot_reload_configuration_tests();
    run_state_preservation_tests();
    run_watch_program_tests();
    run_pending_change_tests();
    run_reload_info_tests();
    run_null_safety_tests();
    
    TEST_END();
}
