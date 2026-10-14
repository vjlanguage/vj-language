/**
 * @file hot_reload.cpp
 * @brief Hot Reload Implementation for VJ Language
 * 
 * Implements file watching and hot reload functionality for the VJ runtime.
 * 
 * Platform-specific implementations:
 * - macOS: kqueue with EVFILT_VNODE
 * - Linux: inotify
 * - Windows: ReadDirectoryChangesW (via polling)
 */

#include "../utils/vj_alloc.hpp"
#include "vj/runtime/hot_reload_impl.hpp"
#include "vj/runtime/hot_reload_hook_impl.hpp"

#include "vj/hot_reload.hpp"
#include "vj/vm.hpp"
#include "vj/debug_server.hpp"
#include "vj/preprocessor.hpp"
#include "vj/bytecode.hpp"
#include "vj/arena.hpp"
#include "vj/json.hpp"
#include "vj/module.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/ir.hpp"
#include "vj/ir_builder.hpp"
#include "vj/platform.hpp"
#include "vj/optimizer.hpp"
#include "vj/type.hpp"
#include "vj/ast.hpp"
#include "vj/grammar.hpp"
#include "vj/parser/parser_session.hpp"
#include "vj/scope.hpp"
#include "vj/symbol_table.hpp"


#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <time.h>
#include <stdlib.h>
#include <cerrno>
#include <cstddef>
#include <cstdint>

// Platform detection
#ifdef __APPLE__
#define VJ_PLATFORM_MACOS 1
#include <sys/event.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <pthread.h>
#elif defined(__linux__)
    #define VJ_PLATFORM_LINUX 1
    #include <sys/inotify.h>
    #include <unistd.h>
    #include <sys/stat.h>
    #include <poll.h>
    #include <pthread.h>
#elif defined(_WIN32)
    #define VJ_PLATFORM_WINDOWS 1
    #include <windows.h>
#else
    #error "Unsupported platform for hot reload"
#endif
// ============================================================================
// Constants
// ============================================================================

#define MAX_WATCH_PATHS 256
#define MAX_PENDING_CHANGES 64
#define DEFAULT_DEBOUNCE_MS 100
#define MAX_PATH_LENGTH 4096
static constexpr size_t HOT_RELOAD_DEFAULT_ARENA_BLOCK_SIZE = (size_t)16 * 1024 * 1024;
static constexpr size_t HOT_RELOAD_DEFAULT_ARENA_REBUILD_THRESHOLD =
    (size_t)128 * 1024 * 1024;

// ============================================================================
// File Watcher Structure
// ============================================================================

struct WatchedPath {
    char* path;                 // Path being watched
    int fd;                     // File descriptor (kqueue/inotify)
    bool is_directory;          // Is this a directory?
    uint64_t last_modified;     // Last modification time
};

struct VjFileWatcher {
    VjFileWatcherConfig config;
    
    // Watched paths
    WatchedPath* paths;
    size_t path_count;
    size_t path_capacity;
    
    // Platform-specific handles
#if VJ_PLATFORM_MACOS
    int kqueue_fd;
#elif VJ_PLATFORM_LINUX
    int inotify_fd;
#elif VJ_PLATFORM_WINDOWS
    HANDLE* dir_handles;
    size_t handle_count;
#endif
    
    // Threading
    bool running;
    bool thread_started;
#ifndef _WIN32
    // pthread types are supplied by the platform SDK's public pthread API.
    // NOLINTNEXTLINE(misc-include-cleaner)
    pthread_t watch_thread;
    // NOLINTNEXTLINE(misc-include-cleaner)
    pthread_mutex_t mutex;
#else
    HANDLE watch_thread;
    CRITICAL_SECTION mutex;
#endif
    
    // Pending changes (debounced)
    VjFileChange* pending_changes;
    size_t pending_count;
    size_t pending_capacity;
    uint64_t last_change_time;
};

// ============================================================================
// Hot Reload Structure
// ============================================================================

struct VjHotReload {
    VjVM* vm;
    VjHotReloadNotificationCallback* notification_callback;
    void* notification_user_data;
    VjHotReloadConfig config;
    VjFileWatcher* watcher;
    
    // State
    bool enabled;
    VjStatePreservePolicy state_policy;
    
    // Pending changes
    char** pending_files;
    size_t pending_file_count;
    size_t pending_file_capacity;
    
    // Last reload info
    VjHotReloadInfo last_info;
    char** last_changed_files;
    size_t last_changed_count;
    char** last_reloaded_modules;
    size_t last_reloaded_count;
    char** last_error_files;
    size_t last_error_count;
    
    // Main program
    char* program_path;
    char* program_dir;
    
    // Compilation arena
    Arena* arena;
    size_t arena_block_size;
    size_t arena_rebuild_threshold;

    // Restart mode
    bool restart_requested;
};

namespace vj::runtime {

namespace {

static bool file_watcher_reserve_pending(VjFileWatcher* watcher, size_t required) {
    if (!watcher) {
        return false;
    }
    if (required <= watcher->pending_capacity) {
        return true;
    }

    size_t next_capacity = watcher->pending_capacity > 0 ? watcher->pending_capacity : 64;
    while (next_capacity < required) {
        if (next_capacity > SIZE_MAX / 2) {
            return false;
        }
        next_capacity *= 2;
    }

    VjFileChange* next_changes = (VjFileChange*)vj_heap_realloc(
        watcher->pending_changes, next_capacity * sizeof(VjFileChange));
    if (!next_changes) {
        return false;
    }
    memset(next_changes + watcher->pending_capacity, 0,
           (next_capacity - watcher->pending_capacity) * sizeof(VjFileChange));
    watcher->pending_changes = next_changes;
    watcher->pending_capacity = next_capacity;
    return true;
}

static bool hot_reload_reserve_pending_files(VjHotReload* hr, size_t required) {
    if (!hr) {
        return false;
    }
    if (required <= hr->pending_file_capacity) {
        return true;
    }

    size_t next_capacity = hr->pending_file_capacity > 0 ? hr->pending_file_capacity : 64;
    while (next_capacity < required) {
        if (next_capacity > SIZE_MAX / 2) {
            return false;
        }
        next_capacity *= 2;
    }

    char** next_files = static_cast<char**>(
        vj_heap_realloc(reinterpret_cast<void*>(hr->pending_files),
                        next_capacity * sizeof(char*)));
    if (!next_files) {
        return false;
    }
    memset(reinterpret_cast<void*>(next_files + hr->pending_file_capacity), 0,
           (next_capacity - hr->pending_file_capacity) * sizeof(char*));
    hr->pending_files = next_files;
    hr->pending_file_capacity = next_capacity;
    return true;
}

// ============================================================================
// Utility Functions
// ============================================================================

static bool is_directory(const char* path);

static uint64_t get_current_time_ms(void) {
#ifdef _WIN32
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER uli;
    uli.LowPart = ft.dwLowDateTime;
    uli.HighPart = ft.dwHighDateTime;
    return (uli.QuadPart / 10000) - 11644473600000ULL;
#else
    struct timespec ts;
    // POSIX realtime clock API is selected by the platform C library.
    // NOLINTNEXTLINE(misc-include-cleaner)
    clock_gettime(CLOCK_REALTIME, &ts);
    return ((uint64_t)ts.tv_sec * 1000) + ((uint64_t)ts.tv_nsec / 1000000);
#endif
}

static char* duplicate_string(const char* str) {
    if (!str) return nullptr;
    size_t const len = strlen(str);
    char* dup = (char*)vj_heap_alloc(len + 1);
    if (dup) {
        memcpy(dup, str, len + 1);
    }
    return dup;
}

static bool has_extension(const char* path, const char* ext) {
    if (!path || !ext) return false;
    size_t const path_len = strlen(path);
    size_t const ext_len = strlen(ext);
    if (path_len < ext_len) return false;
    return strcmp(path + path_len - ext_len, ext) == 0;
}

static bool matches_extensions(const char* path, const char** extensions, size_t count) {
    if (count == 0) return true;  // No filter = match all
    for (size_t i = 0; i < count; i++) {
        if (has_extension(path, extensions[i])) {
            return true;
        }
    }
    return false;
}

static size_t parse_env_size_mb(const char* env_name, size_t default_bytes, size_t min_bytes) {
    const char* raw = vj_platform_getenv(env_name);
    if (!raw || raw[0] == '\0') {
        return default_bytes;
    }

    char* end = nullptr;
    unsigned long long const mb = strtoull(raw, &end, 10);
    if (end == raw || (end && *end != '\0')) {
        return default_bytes;
    }

    size_t const bytes = (size_t)mb * 1024ULL * 1024ULL;
    if (bytes < min_bytes) {
        return min_bytes;
    }
    return bytes;
}

static double bytes_to_mb(size_t bytes) {
    return (double)bytes / (1024.0 * 1024.0);
}

static Arena* hot_reload_create_compilation_arena(size_t block_size) {
    return arena_create(block_size > 0 ? block_size : HOT_RELOAD_DEFAULT_ARENA_BLOCK_SIZE);
}

static size_t hot_reload_collect_effective_changes(VjHotReload* hr, char*** out_files) {
    if (!hr || !out_files || hr->pending_file_count == 0) {
        if (out_files) {
            *out_files = nullptr;
        }
        return 0;
    }

    bool has_file_path = false;
    for (size_t i = 0; i < hr->pending_file_count; i++) {
        const char* path = hr->pending_files[i];
        if (path && !is_directory(path)) {
            has_file_path = true;
            break;
        }
    }

    char** files = (char**)vj_heap_calloc(hr->pending_file_count, sizeof(char*));
    if (!files) {
        *out_files = nullptr;
        return 0;
    }

    size_t count = 0;
    for (size_t i = 0; i < hr->pending_file_count; i++) {
        const char* path = hr->pending_files[i];
        if (!path || path[0] == '\0') {
            continue;
        }
        if (has_file_path && is_directory(path)) {
            continue;
        }

        bool duplicate = false;
        for (size_t j = 0; j < count; j++) {
            if (files[j] && strcmp(files[j], path) == 0) {
                duplicate = true;
                break;
            }
        }
        if (duplicate) {
            continue;
        }

        files[count] = duplicate_string(path);
        if (!files[count]) {
            continue;
        }
        count++;
    }

    if (count == 0) {
        for (size_t i = 0; i < hr->pending_file_count; i++) {
            const char* path = hr->pending_files[i];
            if (!path || path[0] == '\0') {
                continue;
            }
            files[count] = duplicate_string(path);
            if (!files[count]) {
                continue;
            }
            count++;
            break;
        }
    }

    *out_files = files;
    return count;
}

static void hot_reload_maybe_rebuild_arena(VjHotReload* hr) {
    if (!hr || !hr->arena) {
        return;
    }

    const size_t allocated = arena_total_allocated(hr->arena);
    const size_t used = arena_total_used(hr->arena);
    printf("[hot-reload] arena used=%.2fMB allocated=%.2fMB block=%.2fMB threshold=%.2fMB\n",
           bytes_to_mb(used), bytes_to_mb(allocated), bytes_to_mb(hr->arena_block_size),
           bytes_to_mb(hr->arena_rebuild_threshold));

    if (allocated <= hr->arena_rebuild_threshold) {
        return;
    }

    Arena* replacement = hot_reload_create_compilation_arena(hr->arena_block_size);
    if (!replacement) {
        fprintf(stderr,
                "[hot-reload] arena rebuild skipped: failed to allocate fresh arena block %.2fMB\n",
                bytes_to_mb(hr->arena_block_size));
        return;
    }

    arena_destroy(hr->arena);
    hr->arena = replacement;
    printf("[hot-reload] arena rebuilt after crossing threshold; reset allocated back to %.2fMB\n",
           bytes_to_mb(hr->arena_block_size));
}

static void register_preprocessor_macros_as_builtins(SemanticAnalyzer* analyzer,
                                                     TypeContext* type_ctx,
                                                     const char* file_path,
                                                     Preprocessor* pp) {
    if (!analyzer || !type_ctx || !pp) {
        return;
    }

    Type* any_type = type_any(type_ctx);
    for (size_t m = 0; m < pp->macro_capacity; m++) {
        if (!pp->macros[m] || !pp->macros[m]->name) {
            continue;
        }

        SourceLocation const macro_loc =
            source_location_create(file_path, pp->macros[m]->line, 1, 0);
        Symbol* macro_symbol = symbol_table_define(
            analyzer->symbol_table, pp->macros[m]->name,
            pp->macros[m]->is_function_like ? SYMBOL_FUNCTION : SYMBOL_VARIABLE,
            SYMBOL_FLAG_BUILTIN | SYMBOL_FLAG_EXPORTED, macro_loc);
        if (!macro_symbol) {
            continue;
        }

        symbol_mark_initialized(macro_symbol);
        if (pp->macros[m]->is_function_like) {
            Type* func_type = type_function(type_ctx, nullptr, 0, any_type, true);
            symbol_set_type(macro_symbol, func_type);
        } else {
            symbol_set_type(macro_symbol, any_type);
        }
    }
}

static BCModule* hot_reload_compile_entry_program(Arena* arena, const char* file_path) {
    if (!arena || !file_path) {
        return nullptr;
    }

    FILE* file = fopen(file_path, "rb");
    if (!file) {
        return nullptr;
    }

    fseek(file, 0, SEEK_END);
    long const size = ftell(file);
    fseek(file, 0, SEEK_SET);
    if (size < 0) {
        fclose(file);
        return nullptr;
    }

    char* source = (char*)arena_alloc(arena, (size_t)size + 1);
    if (!source) {
        fclose(file);
        return nullptr;
    }

    size_t const bytes_read = fread(source, 1, (size_t)size, file);
    source[bytes_read] = '\0';
    fclose(file);

    Preprocessor* pp = preprocessor_create(arena);
    if (pp) {
        preprocessor_add_predefined_macros(pp, file_path);
    }

    vj::parser::ParserSession* parser_session =
        vj::parser::ParserSession::create(source, arena, pp);
    ASTProgram* ast = parser_session ? parser_session->parse_program() : nullptr;
    if (!parser_session || !ast || parser_session->has_errors()) {
        return nullptr;
    }

    TypeContext* type_ctx = (TypeContext*)arena_alloc(arena, sizeof(TypeContext));
    if (!type_ctx || !type_context_init(type_ctx, arena)) {
        return nullptr;
    }

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, type_ctx, arena);
    if (!analyzer) {
        return nullptr;
    }
    analyzer->source_path = file_path;
    semantic_register_builtins(analyzer);
    register_preprocessor_macros_as_builtins(analyzer, type_ctx, file_path, pp);

    if (!semantic_analyze(analyzer, ast) || semantic_analyzer_error_count(analyzer) > 0) {
        return nullptr;
    }

    IRBuilder* builder = ir_builder_create(file_path);
    if (!builder) {
        return nullptr;
    }

    if (!ir_builder_build_program(builder, ast, analyzer->symbol_table, analyzer->module_loader)) {
        ir_builder_destroy(builder);
        return nullptr;
    }

    IRModule* ir_module = ir_builder_get_module(builder);
    if (!ir_module) {
        ir_builder_destroy(builder);
        return nullptr;
    }

    VjOptimizerConfig const opt_config = vj_optimizer_default_config();
    VjOptimizer* opt = vj_optimizer_create(&opt_config);
    if (opt) {
        vj_optimizer_run_ir_module(opt, ir_module);
        vj_optimizer_destroy(opt);
    }

    BCModule* module = bc_emit_module(ir_module);
    ir_builder_destroy(builder);
    if (module) {
        module->source_file = duplicate_string(file_path);
    }
    return module;
}

static char* get_directory(const char* path) {
    if (!path) return nullptr;
    char* dir = duplicate_string(path);
    if (!dir) return nullptr;
    
    // Find last separator
    char* last_sep = strrchr(dir, '/');
#ifdef _WIN32
    char* last_back = strrchr(dir, '\\');
    if (last_back > last_sep) last_sep = last_back;
#endif
    
    if (last_sep) {
        *last_sep = '\0';
    } else {
        dir[0] = '.';
        dir[1] = '\0';
    }
    return dir;
}

static char* canonicalize_watch_path(const char* path) {
    if (!path || path[0] == '\0') {
        return nullptr;
    }

#ifdef _WIN32
    char full_path[MAX_PATH_LENGTH];
    DWORD length = GetFullPathNameA(path, MAX_PATH_LENGTH, full_path, nullptr);
    if (length > 0 && length < MAX_PATH_LENGTH) {
        return duplicate_string(full_path);
    }
    return duplicate_string(path);
#else
    char resolved[MAX_PATH_LENGTH];
    // POSIX path-resolution API is selected by the platform C library.
    // NOLINTNEXTLINE(misc-include-cleaner)
    if (realpath(path, resolved)) {
        return duplicate_string(resolved);
    }

    if (path[0] == '/') {
        return duplicate_string(path);
    }

    char cwd[MAX_PATH_LENGTH];
    if (!getcwd(cwd, sizeof(cwd))) {
        return duplicate_string(path);
    }

    char full_path[MAX_PATH_LENGTH];
    int const written = snprintf(full_path, sizeof(full_path), "%s/%s", cwd, path);
    if (written <= 0 || (size_t)written >= sizeof(full_path)) {
        return duplicate_string(path);
    }
    return duplicate_string(full_path);
#endif
}

static uint64_t get_file_mtime(const char* path) {
#ifdef _WIN32
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (GetFileAttributesExA(path, GetFileExInfoStandard, &data)) {
        ULARGE_INTEGER uli;
        uli.LowPart = data.ftLastWriteTime.dwLowDateTime;
        uli.HighPart = data.ftLastWriteTime.dwHighDateTime;
        return (uli.QuadPart / 10000) - 11644473600000ULL;
    }
    return 0;
#else
    struct stat st;
    if (stat(path, &st) == 0) {
        return (uint64_t)st.st_mtime * 1000;
    }
    return 0;
#endif
}

static bool is_directory(const char* path) {
#ifdef _WIN32
    DWORD attrs = GetFileAttributesA(path);
    return (attrs != INVALID_FILE_ATTRIBUTES) && (attrs & FILE_ATTRIBUTE_DIRECTORY);
#else
    struct stat st;
    if (stat(path, &st) == 0) {
        return S_ISDIR(st.st_mode);
    }
    return false;
#endif
}

// ============================================================================
// Platform-Specific File Watcher Implementation
// ============================================================================

static VjFileEvent file_event_or(VjFileEvent current, VjFileEvent added) {
    // VjFileEvent is a public bitmask enum; valid values include combinations
    // of its flags even though C enum declarations list only named members.
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
    return static_cast<VjFileEvent>(
        static_cast<unsigned>(current) | static_cast<unsigned>(added));
}

#if VJ_PLATFORM_MACOS

static bool init_watcher_platform(VjFileWatcher* watcher) {
    watcher->kqueue_fd = kqueue();
    return watcher->kqueue_fd >= 0;
}

static void cleanup_watcher_platform(VjFileWatcher* watcher) {
    if (watcher->kqueue_fd >= 0) {
        close(watcher->kqueue_fd);
        watcher->kqueue_fd = -1;
    }
}

static bool add_watch_path_platform(VjFileWatcher* watcher, WatchedPath* wp) {
    // O_EVTONLY is macOS-specific, use O_RDONLY as fallback
#ifdef O_EVTONLY
    // POSIX file-open API is selected by the platform C library.
    // NOLINTNEXTLINE(misc-include-cleaner)
    wp->fd = open(wp->path, O_RDONLY | O_EVTONLY);
#else
    wp->fd = open(wp->path, O_RDONLY);
#endif
    if (wp->fd < 0) {
        return false;
    }
    
    struct kevent change;
    EV_SET(&change, wp->fd, EVFILT_VNODE,
           EV_ADD | EV_ENABLE | EV_CLEAR,
           NOTE_WRITE | NOTE_DELETE | NOTE_RENAME | NOTE_EXTEND | NOTE_ATTRIB,
           0, wp);
    
    if (kevent(watcher->kqueue_fd, &change, 1, nullptr, 0, nullptr) < 0) {
        close(wp->fd);
        wp->fd = -1;
        return false;
    }
    
    return true;
}

static void remove_watch_path_platform(VjFileWatcher* watcher, WatchedPath* wp) {
    (void)watcher;
    if (!wp) return;
    if (wp->fd >= 0) {
        close(wp->fd);
        wp->fd = -1;
    }
}

static int poll_events_platform(VjFileWatcher* watcher, uint32_t timeout_ms) {
    struct timespec timeout;
    timeout.tv_sec = timeout_ms / 1000;
    timeout.tv_nsec = static_cast<long>(timeout_ms % 1000U) * 1000000L;
    
    struct kevent events[16];
    // Always pass a timeout (use 0 for non-blocking poll)
    int const n = kevent(watcher->kqueue_fd, nullptr, 0, events, 16, &timeout);

    if (n <= 0) return 0;
    
    int change_count = 0;
    uint64_t const now = get_current_time_ms();

    for (int i = 0; i < n; i++) {
        WatchedPath const* wp = (WatchedPath*)events[i].udata;
        if (!wp) continue;
        
        // Determine event type
        VjFileEvent event = VJ_FILE_EVENT_NONE;
        if (events[i].fflags & (NOTE_WRITE | NOTE_EXTEND | NOTE_ATTRIB)) {
            event = file_event_or(event, VJ_FILE_EVENT_MODIFIED);
        }
        if (events[i].fflags & NOTE_DELETE) {
            event = file_event_or(event, VJ_FILE_EVENT_DELETED);
        }
        if (events[i].fflags & NOTE_RENAME) {
            event = file_event_or(event, VJ_FILE_EVENT_RENAMED);
        }
        
        if (event != VJ_FILE_EVENT_NONE) {
            // Check extension filter
            if (matches_extensions(wp->path, 
                                   watcher->config.extensions, 
                                   watcher->config.extension_count)) {
                // Add to pending changes
                if (file_watcher_reserve_pending(watcher, watcher->pending_count + 1)) {
                    VjFileChange* change = &watcher->pending_changes[watcher->pending_count++];
                    change->path = wp->path;
                    change->event = event;
                    change->timestamp = now;
                    change_count++;
                }
            }
        }
    }
    
    watcher->last_change_time = now;
    return change_count;
}

#elif VJ_PLATFORM_LINUX

static bool init_watcher_platform(VjFileWatcher* watcher) {
    watcher->inotify_fd = inotify_init1(IN_NONBLOCK);
    if (watcher->inotify_fd < 0) {
        return false;
    }
    return true;
}

static void cleanup_watcher_platform(VjFileWatcher* watcher) {
    if (watcher->inotify_fd >= 0) {
        close(watcher->inotify_fd);
        watcher->inotify_fd = -1;
    }
}

static bool add_watch_path_platform(VjFileWatcher* watcher, WatchedPath* wp) {
    uint32_t mask = IN_MODIFY | IN_ATTRIB | IN_CREATE | IN_DELETE | IN_MOVE;
    wp->fd = inotify_add_watch(watcher->inotify_fd, wp->path, mask);
    if (wp->fd < 0) {
        return false;
    }
    return true;
}

static void remove_watch_path_platform(VjFileWatcher* watcher, WatchedPath* wp) {
    if (wp->fd >= 0) {
        inotify_rm_watch(watcher->inotify_fd, wp->fd);
        wp->fd = -1;
    }
}

static int poll_events_platform(VjFileWatcher* watcher, uint32_t timeout_ms) {
    struct pollfd pfd;
    pfd.fd = watcher->inotify_fd;
    pfd.events = POLLIN;
    
    int ret = poll(&pfd, 1, (int)timeout_ms);
    if (ret <= 0) return 0;
    
    char buffer[4096];
    ssize_t len = read(watcher->inotify_fd, buffer, sizeof(buffer));
    if (len <= 0) return 0;
    
    int change_count = 0;
    uint64_t now = get_current_time_ms();
    
    char* ptr = buffer;
    while (ptr < buffer + len) {
        struct inotify_event* event = (struct inotify_event*)ptr;
        
        // Find the watched path
        WatchedPath* wp = nullptr;
        for (size_t i = 0; i < watcher->path_count; i++) {
            if (watcher->paths[i].fd == event->wd) {
                wp = &watcher->paths[i];
                break;
            }
        }
        
        if (wp) {
            VjFileEvent file_event = VJ_FILE_EVENT_NONE;
            if (event->mask & (IN_MODIFY | IN_ATTRIB)) {
                file_event = file_event_or(file_event, VJ_FILE_EVENT_MODIFIED);
            }
            if (event->mask & IN_CREATE) file_event = file_event_or(file_event, VJ_FILE_EVENT_CREATED);
            if (event->mask & IN_DELETE) file_event = file_event_or(file_event, VJ_FILE_EVENT_DELETED);
            if (event->mask & (IN_MOVE_SELF | IN_MOVED_TO | IN_MOVED_FROM)) {
                file_event = file_event_or(file_event, VJ_FILE_EVENT_RENAMED);
            }
            
            // Build full path for directory watches
            char full_path[MAX_PATH_LENGTH];
            if (event->len > 0 && wp->is_directory) {
                snprintf(full_path, sizeof(full_path), "%s/%s", wp->path, event->name);
            } else {
                strncpy(full_path, wp->path, sizeof(full_path) - 1);
                full_path[sizeof(full_path) - 1] = '\0';
            }
            
            if (matches_extensions(full_path,
                                   watcher->config.extensions,
                                   watcher->config.extension_count)) {
                if (file_watcher_reserve_pending(watcher, watcher->pending_count + 1)) {
                    VjFileChange* change = &watcher->pending_changes[watcher->pending_count++];
                    // Need to duplicate path for inotify since event->name is temporary
                    change->path = duplicate_string(full_path);
                    change->event = file_event;
                    change->timestamp = now;
                    change_count++;
                }
            }
        }
        
        ptr += sizeof(struct inotify_event) + event->len;
    }
    
    watcher->last_change_time = now;
    return change_count;
}

#elif VJ_PLATFORM_WINDOWS

static bool init_watcher_platform(VjFileWatcher* watcher) {
    watcher->dir_handles = nullptr;
    watcher->handle_count = 0;
    return true;
}

static void cleanup_watcher_platform(VjFileWatcher* watcher) {
    if (watcher->dir_handles) {
        for (size_t i = 0; i < watcher->handle_count; i++) {
            if (watcher->dir_handles[i] != INVALID_HANDLE_VALUE) {
                CloseHandle(watcher->dir_handles[i]);
            }
        }
        vj_heap_free(watcher->dir_handles);
        watcher->dir_handles = nullptr;
    }
}

static bool add_watch_path_platform(VjFileWatcher* watcher, WatchedPath* wp) {
    // Windows uses polling approach - just track the file
    wp->fd = 0;  // Not used
    wp->last_modified = get_file_mtime(wp->path);
    return true;
}

static void remove_watch_path_platform(VjFileWatcher* watcher, WatchedPath* wp) {
    (void)watcher;
    wp->fd = -1;
}

static int poll_events_platform(VjFileWatcher* watcher, uint32_t timeout_ms) {
    (void)timeout_ms;
    
    int change_count = 0;
    uint64_t now = get_current_time_ms();
    
    // Simple polling approach for Windows
    for (size_t i = 0; i < watcher->path_count; i++) {
        WatchedPath* wp = &watcher->paths[i];
        uint64_t mtime = get_file_mtime(wp->path);
        
        // File timestamps are not guaranteed to be monotonic: tools such as
        // touch can truncate them to whole seconds. Any change must trigger a
        // reload, including a timestamp that moves backwards or stays within
        // the same coarse filesystem tick.
        if (mtime != wp->last_modified) {
            wp->last_modified = mtime;
            
            if (matches_extensions(wp->path,
                                   watcher->config.extensions,
                                   watcher->config.extension_count)) {
                if (file_watcher_reserve_pending(watcher, watcher->pending_count + 1)) {
                    VjFileChange* change = &watcher->pending_changes[watcher->pending_count++];
                    change->path = wp->path;
                    change->event = VJ_FILE_EVENT_MODIFIED;
                    change->timestamp = now;
                    change_count++;
                }
            }
        }
    }
    
    if (change_count > 0) {
        watcher->last_change_time = now;
    }
    
    return change_count;
}

#endif

}  // namespace

// ============================================================================
// File Watcher Implementation
// ============================================================================

VjFileWatcher* file_watcher_create_impl(const VjFileWatcherConfig* config) {
    if (!config) return nullptr;
    
    VjFileWatcher* watcher = (VjFileWatcher*)vj_heap_calloc(1, sizeof(VjFileWatcher));
    if (!watcher) return nullptr;
    
    // Copy configuration
    watcher->config = *config;
    watcher->config.debounce_ms = config->debounce_ms > 0 ? config->debounce_ms : DEFAULT_DEBOUNCE_MS;
    
    // Copy extension filters
    if (config->extensions && config->extension_count > 0) {
        watcher->config.extensions = (const char**)vj_heap_alloc(config->extension_count * sizeof(char*));
        if (!watcher->config.extensions) {
            vj_heap_free(watcher);
            return nullptr;
        }
        for (size_t i = 0; i < config->extension_count; i++) {
            ((char**)watcher->config.extensions)[i] = duplicate_string(config->extensions[i]);
        }
    }
    
    // Initialize path storage
    watcher->path_capacity = MAX_WATCH_PATHS;
    watcher->paths = (WatchedPath*)vj_heap_calloc(watcher->path_capacity, sizeof(WatchedPath));
    if (!watcher->paths) {
        file_watcher_destroy_impl(watcher);
        return nullptr;
    }
    
    // Initialize pending changes
    watcher->pending_capacity = MAX_PENDING_CHANGES;
    watcher->pending_changes = (VjFileChange*)vj_heap_calloc(watcher->pending_capacity, sizeof(VjFileChange));
    if (!watcher->pending_changes) {
        file_watcher_destroy_impl(watcher);
        return nullptr;
    }
    
    // Initialize platform-specific resources
    if (!init_watcher_platform(watcher)) {
        file_watcher_destroy_impl(watcher);
        return nullptr;
    }
    
    // Initialize mutex
#ifndef _WIN32
    pthread_mutex_init(&watcher->mutex, nullptr);
#else
    InitializeCriticalSection(&watcher->mutex);
#endif
    
    // Add initial watch paths
    if (config->watch_paths && config->watch_path_count > 0) {
        for (size_t i = 0; i < config->watch_path_count; i++) {
            file_watcher_add_path_impl(watcher, config->watch_paths[i]);
        }
    }
    
    return watcher;
}

void file_watcher_destroy_impl(VjFileWatcher* watcher) {
    if (!watcher) return;
    
    file_watcher_stop_impl(watcher);
    
    // Clean up watched paths
    if (watcher->paths) {
        for (size_t i = 0; i < watcher->path_count; i++) {
            remove_watch_path_platform(watcher, &watcher->paths[i]);
            vj_heap_free(watcher->paths[i].path);
        }
    }
    vj_heap_free(watcher->paths);
    
    // Clean up extensions
    if (watcher->config.extensions) {
        for (size_t i = 0; i < watcher->config.extension_count; i++) {
            vj_heap_free((char*)watcher->config.extensions[i]);
        }
        vj_heap_free((char**)watcher->config.extensions);
    }
    
    // Clean up pending changes
#if VJ_PLATFORM_LINUX
    // Linux duplicates paths for inotify
    for (size_t i = 0; i < watcher->pending_count; i++) {
        vj_heap_free((char*)watcher->pending_changes[i].path);
    }
#endif
    vj_heap_free(watcher->pending_changes);
    
    // Clean up platform resources
    cleanup_watcher_platform(watcher);
    
    // Clean up mutex
#ifndef _WIN32
    pthread_mutex_destroy(&watcher->mutex);
#else
    DeleteCriticalSection(&watcher->mutex);
#endif
    
    vj_heap_free(watcher);
}

static void* watch_thread_func(void* arg) {
    VjFileWatcher* watcher = (VjFileWatcher*)arg;
    
    while (watcher->running) {
        int const changes = poll_events_platform(watcher, 100);

        if (changes > 0) {
            uint64_t const now = get_current_time_ms();

            // Check debounce
            if (now - watcher->last_change_time >= watcher->config.debounce_ms) {
                // Fire callbacks
                if (watcher->config.callback) {
#ifndef _WIN32
                    pthread_mutex_lock(&watcher->mutex);
#else
                    EnterCriticalSection(&watcher->mutex);
#endif
                    for (size_t i = 0; i < watcher->pending_count; i++) {
                        watcher->config.callback(&watcher->pending_changes[i], 
                                                 watcher->config.user_data);
                    }
                    
                    // Clear pending changes
#if VJ_PLATFORM_LINUX
                    for (size_t i = 0; i < watcher->pending_count; i++) {
                        vj_heap_free((char*)watcher->pending_changes[i].path);
                    }
#endif
                    watcher->pending_count = 0;
                    
#ifndef _WIN32
                    pthread_mutex_unlock(&watcher->mutex);
#else
                    LeaveCriticalSection(&watcher->mutex);
#endif
                }
            }
        }
    }
    
    return nullptr;
}

bool file_watcher_start_impl(VjFileWatcher* watcher) {
    if (!watcher || watcher->running) return false;
    
    watcher->running = true;
    
#ifndef _WIN32
    if (pthread_create(&watcher->watch_thread, nullptr, watch_thread_func, watcher) != 0) {
        watcher->running = false;
        return false;
    }
#else
    watcher->watch_thread = CreateThread(nullptr, 0, 
                                          (LPTHREAD_START_ROUTINE)watch_thread_func, 
                                          watcher, 0, nullptr);
    if (watcher->watch_thread == nullptr) {
        watcher->running = false;
        return false;
    }
#endif
    
    watcher->thread_started = true;
    return true;
}

void file_watcher_stop_impl(VjFileWatcher* watcher) {
    if (!watcher || !watcher->running) return;
    
    watcher->running = false;
    
    if (watcher->thread_started) {
#ifndef _WIN32
        pthread_join(watcher->watch_thread, nullptr);
#else
        WaitForSingleObject(watcher->watch_thread, INFINITE);
        CloseHandle(watcher->watch_thread);
#endif
        watcher->thread_started = false;
    }
}

bool file_watcher_is_running_impl(const VjFileWatcher* watcher) {
    return (watcher != nullptr) && watcher->running;
}

int file_watcher_poll_impl(VjFileWatcher* watcher, uint32_t timeout_ms) {
    if (!watcher) return 0;

    int const changes = poll_events_platform(watcher, timeout_ms);

    // Check debounce and fire callbacks
    if (watcher->pending_count > 0) {
        uint64_t const now = get_current_time_ms();
        if (now - watcher->last_change_time >= watcher->config.debounce_ms) {
            if (watcher->config.callback) {
                for (size_t i = 0; i < watcher->pending_count; i++) {
                    watcher->config.callback(&watcher->pending_changes[i],
                                             watcher->config.user_data);
                }
            }
            
            // Clear pending
#if VJ_PLATFORM_LINUX
            for (size_t i = 0; i < watcher->pending_count; i++) {
                vj_heap_free((char*)watcher->pending_changes[i].path);
            }
#endif
            int const result = (int)watcher->pending_count;
            watcher->pending_count = 0;
            return result;
        }
    }
    
    return changes;
}

bool file_watcher_add_path_impl(VjFileWatcher* watcher, const char* path) {
    if (!watcher || !path || watcher->path_count >= watcher->path_capacity) {
        return false;
    }

    char* canonical_path = canonicalize_watch_path(path);
    if (!canonical_path) {
        return false;
    }
    
    // Check if already watching
    for (size_t i = 0; i < watcher->path_count; i++) {
        if (strcmp(watcher->paths[i].path, canonical_path) == 0) {
            vj_heap_free(canonical_path);
            return true;  // Already watching
        }
    }
    
    WatchedPath* wp = &watcher->paths[watcher->path_count];
    wp->path = canonical_path;
    
    wp->is_directory = is_directory(wp->path);
    wp->last_modified = get_file_mtime(wp->path);
    
    if (!add_watch_path_platform(watcher, wp)) {
        vj_heap_free(wp->path);
        return false;
    }
    
    watcher->path_count++;
    return true;
}

bool file_watcher_remove_path_impl(VjFileWatcher* watcher, const char* path) {
    if (!watcher || !path) return false;

    char* canonical_path = canonicalize_watch_path(path);
    if (!canonical_path) {
        return false;
    }
    
    for (size_t i = 0; i < watcher->path_count; i++) {
        if (strcmp(watcher->paths[i].path, canonical_path) == 0) {
            remove_watch_path_platform(watcher, &watcher->paths[i]);
            vj_heap_free(watcher->paths[i].path);
            
            // Shift remaining paths
            memmove(&watcher->paths[i], &watcher->paths[i + 1],
                    (watcher->path_count - i - 1) * sizeof(WatchedPath));
            watcher->path_count--;
            vj_heap_free(canonical_path);
            return true;
        }
    }

    vj_heap_free(canonical_path);
    
    return false;
}

// ============================================================================
// Hot Reload Configuration
// ============================================================================

VjHotReloadConfig hot_reload_default_config_impl(void) {
    VjHotReloadConfig config = {
        .enabled = true,
        .auto_reload = true,
        .restart_on_change = false,
        .preserve_state = true,
        .pause_on_error = true,
        .debounce_ms = DEFAULT_DEBOUNCE_MS,
        .watch_paths = nullptr,
        .watch_path_count = 0,
        .pre_callback = nullptr,
        .compile_callback = nullptr,
        .post_callback = nullptr,
        .callback_user_data = nullptr
    };
    return config;
}

// ============================================================================
// Hot Reload Implementation
// ============================================================================

static void hot_reload_file_change_callback(const VjFileChange* change, void* user_data);

VjHotReload* hot_reload_create_impl(VjVM* vm, const VjHotReloadConfig* config) {
    if (!vm) return nullptr;
    
    VjHotReload* hr = (VjHotReload*)vj_heap_calloc(1, sizeof(VjHotReload));
    if (!hr) return nullptr;
    
    hr->vm = vm;
    hr->config = config ? *config : hot_reload_default_config_impl();
    hr->enabled = hr->config.enabled;
    hr->state_policy = VJ_STATE_PRESERVE_GLOBALS;
    hr->arena_block_size =
        parse_env_size_mb("VJ_HOT_RELOAD_ARENA_BLOCK_MB", HOT_RELOAD_DEFAULT_ARENA_BLOCK_SIZE,
                          (size_t)1024 * 1024);
    hr->arena_rebuild_threshold =
        parse_env_size_mb("VJ_HOT_RELOAD_ARENA_REBUILD_MB",
                          HOT_RELOAD_DEFAULT_ARENA_REBUILD_THRESHOLD, hr->arena_block_size);
    
    // Initialize pending files storage
    hr->pending_file_capacity = MAX_PENDING_CHANGES;
    hr->pending_files = (char**)vj_heap_calloc(hr->pending_file_capacity, sizeof(char*));
    if (!hr->pending_files) {
        hot_reload_destroy_impl(hr);
        return nullptr;
    }
    
    // Create compilation arena
    hr->arena = hot_reload_create_compilation_arena(hr->arena_block_size);
    if (!hr->arena) {
        hot_reload_destroy_impl(hr);
        return nullptr;
    }
    
    // Create file watcher with VJ extension filter
    const char* extensions[] = {".vj"}; // NOLINT(misc-const-correctness): C ABI extension slots.
    VjFileWatcherConfig const watcher_config = {.watch_paths = nullptr,
                                                .watch_path_count = 0,
                                                .extensions = extensions,
                                                .extension_count = 1,
                                                .recursive = true,
                                                .debounce_ms = hr->config.debounce_ms,
                                                .callback = hot_reload_file_change_callback,
                                                .user_data = hr};

    hr->watcher = file_watcher_create_impl(&watcher_config);
    if (!hr->watcher) {
        hot_reload_destroy_impl(hr);
        return nullptr;
    }
    
    return hr;
}

void hot_reload_set_poll_hook_impl(VjHotReloadPollHook* hook, void* user_data) {
    hot_reload_runtime_set_poll_hook_impl(hook, user_data);
}

void hot_reload_clear_poll_hook_impl(void) {
    hot_reload_runtime_clear_poll_hook_impl();
}

bool hot_reload_should_restart_impl(const VjHotReload* hr) {
    return hr ? hr->restart_requested : false;
}

void hot_reload_clear_restart_impl(VjHotReload* hr) {
    if (hr) {
        hr->restart_requested = false;
    }
}

void hot_reload_destroy_impl(VjHotReload* hr) {
    if (!hr) return;
    
    if (hr->watcher) {
        file_watcher_stop_impl(hr->watcher);
        file_watcher_destroy_impl(hr->watcher);
    }
    
    // Free pending files
    if (hr->pending_files) {
        for (size_t i = 0; i < hr->pending_file_count; i++) {
            vj_heap_free(hr->pending_files[i]);
        }
    }
    vj_heap_free(hr->pending_files);
    
    // Free last info arrays
    for (size_t i = 0; i < hr->last_changed_count; i++) {
        vj_heap_free(hr->last_changed_files[i]);
    }
    vj_heap_free(hr->last_changed_files);
    
    for (size_t i = 0; i < hr->last_reloaded_count; i++) {
        vj_heap_free(hr->last_reloaded_modules[i]);
    }
    vj_heap_free(hr->last_reloaded_modules);
    
    for (size_t i = 0; i < hr->last_error_count; i++) {
        vj_heap_free(hr->last_error_files[i]);
    }
    vj_heap_free(hr->last_error_files);
    
    vj_heap_free(hr->program_path);
    vj_heap_free(hr->program_dir);
    
    if (hr->arena) {
        arena_destroy(hr->arena);
    }
    
    vj_heap_free(hr);
}

void hot_reload_set_enabled_impl(VjHotReload* hr, bool enabled) {
    if (hr) {
        hr->enabled = enabled;
    }
}

bool hot_reload_is_enabled_impl(const VjHotReload* hr) {
    return (hr != nullptr) && hr->enabled;
}

static void hot_reload_file_change_callback(const VjFileChange* change, void* user_data) {
    VjHotReload* hr = (VjHotReload*)user_data;
    if (!hr || !hr->enabled) return;

    char* canonical_path = canonicalize_watch_path(change->path);
    if (!canonical_path) {
        return;
    }
    
    // Check if already in pending list
    for (size_t i = 0; i < hr->pending_file_count; i++) {
        if (strcmp(hr->pending_files[i], canonical_path) == 0) {
            vj_heap_free(canonical_path);
            return;  // Already pending
        }
    }
    
    // Add to pending list
    if (hot_reload_reserve_pending_files(hr, hr->pending_file_count + 1)) {
        hr->pending_files[hr->pending_file_count++] = canonical_path;
        return;
    }

    vj_heap_free(canonical_path);
}

bool hot_reload_watch_program_impl(VjHotReload* hr, const char* program_path) {
    if (!hr || !program_path) return false;

    char* canonical_program_path = canonicalize_watch_path(program_path);
    if (!canonical_program_path) {
        return false;
    }
    
    // Store program info
    vj_heap_free(hr->program_path);
    hr->program_path = canonical_program_path;
    
    vj_heap_free(hr->program_dir);
    hr->program_dir = get_directory(hr->program_path);
    
    // Watch the program file
    return file_watcher_add_path_impl(hr->watcher, hr->program_path);
}

bool hot_reload_add_watch_impl(VjHotReload* hr, const char* path) {
    if (!hr || !path) return false;
    return file_watcher_add_path_impl(hr->watcher, path);
}

bool hot_reload_remove_watch_impl(VjHotReload* hr, const char* path) {
    if (!hr || !path) return false;
    return file_watcher_remove_path_impl(hr->watcher, path);
}

static VjHotReloadStatus perform_reload(VjHotReload* hr) { // NOLINT(readability-function-size): hot-reload validation, swap, and rollback form one atomic lifecycle transaction.
    if (!hr || hr->pending_file_count == 0) {
        return VJ_HOT_RELOAD_SUCCESS;
    }

    uint64_t const start_time = get_current_time_ms();

    // Pre-reload callback
    if (hr->config.pre_callback) {
        if (!hr->config.pre_callback(hr, 
                                      (const char**)hr->pending_files, 
                                      hr->pending_file_count,
                                      hr->config.callback_user_data)) {
            hot_reload_clear_pending_impl(hr);
            return VJ_HOT_RELOAD_DISABLED;
        }
    }

    // Free old last info
    for (size_t i = 0; i < hr->last_changed_count; i++) {
        vj_heap_free(hr->last_changed_files[i]);
    }
    for (size_t i = 0; i < hr->last_reloaded_count; i++) {
        vj_heap_free(hr->last_reloaded_modules[i]);
    }
    for (size_t i = 0; i < hr->last_error_count; i++) {
        vj_heap_free(hr->last_error_files[i]);
    }
    hr->last_changed_count = 0;
    hr->last_reloaded_count = 0;
    hr->last_error_count = 0;

    if (hr->config.restart_on_change) {
        hr->restart_requested = true;
        char** effective_files = nullptr;
        size_t effective_count = hot_reload_collect_effective_changes(hr, &effective_files);
        if (effective_count == 0) {
            effective_count = hr->pending_file_count;
            effective_files = vj_heap_realloc(effective_files, effective_count * sizeof(char*));
            for (size_t i = 0; i < hr->pending_file_count; i++) {
                effective_files[i] = duplicate_string(hr->pending_files[i]);
            }
        }
        vj_heap_free(hr->last_changed_files);
        hr->last_changed_files = effective_files;
        hr->last_changed_count = effective_count;
        for (size_t i = 0; i < hr->pending_file_count; i++) {
            vj_heap_free(hr->pending_files[i]);
        }
        hr->pending_file_count = 0;
        hr->last_info.status = VJ_HOT_RELOAD_SUCCESS;
        hr->last_info.message = "Restart requested";
        hr->last_info.changed_files = (const char**)hr->last_changed_files;
        hr->last_info.changed_file_count = hr->last_changed_count;
        hr->last_info.reloaded_modules = nullptr;
        hr->last_info.reloaded_module_count = 0;
        hr->last_info.error_files = nullptr;
        hr->last_info.error_count = 0;
        hr->last_info.reload_time_ms = get_current_time_ms() - start_time;
        if (hr->config.post_callback) {
            hr->config.post_callback(hr, &hr->last_info, hr->config.callback_user_data);
        }
        vj_vm_request_halt(hr->vm);
        return VJ_HOT_RELOAD_SUCCESS;
    }

    if (hr->config.compile_callback) {
        hr->last_changed_files =
            vj_heap_realloc(hr->last_changed_files, hr->pending_file_count * sizeof(char*));
        hr->last_changed_count = hr->pending_file_count;
        hr->last_reloaded_modules = (char**)vj_heap_calloc(
            hr->pending_file_count > 0 ? hr->pending_file_count : 1, sizeof(char*));
        hr->last_error_files = (char**)vj_heap_calloc(
            hr->pending_file_count > 0 ? hr->pending_file_count : 1, sizeof(char*));
        for (size_t i = 0; i < hr->pending_file_count; i++) {
            hr->last_changed_files[i] = duplicate_string(hr->pending_files[i]);
        }

        const VjHotReloadStatus status = hr->config.compile_callback(
            hr->vm, hr->program_path, (const char**)hr->pending_files,
            hr->pending_file_count, hr->config.callback_user_data);
        if (status == VJ_HOT_RELOAD_SUCCESS) {
            hr->last_reloaded_modules[hr->last_reloaded_count++] =
                duplicate_string(hr->program_path ? hr->program_path : "(program)");
        } else {
            for (size_t i = 0; i < hr->pending_file_count; i++) {
                hr->last_error_files[hr->last_error_count++] =
                    duplicate_string(hr->pending_files[i]);
            }
        }

        for (size_t i = 0; i < hr->pending_file_count; i++) {
            vj_heap_free(hr->pending_files[i]);
        }
        hr->pending_file_count = 0;
        hr->last_info.status = status;
        hr->last_info.message = status == VJ_HOT_RELOAD_SUCCESS
            ? "Owner compiler reload completed"
            : "Owner compiler reload failed";
        hr->last_info.changed_files = (const char**)hr->last_changed_files;
        hr->last_info.changed_file_count = hr->last_changed_count;
        hr->last_info.reloaded_modules = (const char**)hr->last_reloaded_modules;
        hr->last_info.reloaded_module_count = hr->last_reloaded_count;
        hr->last_info.error_files = (const char**)hr->last_error_files;
        hr->last_info.error_count = hr->last_error_count;
        hr->last_info.reload_time_ms = get_current_time_ms() - start_time;
        if (hr->config.post_callback) {
            hr->config.post_callback(hr, &hr->last_info, hr->config.callback_user_data);
        }
        return status;
    }

    // Reset arena for this reload
    arena_reset(hr->arena);
    
    // Copy pending files to changed files
    hr->last_changed_files =
        vj_heap_realloc(hr->last_changed_files, hr->pending_file_count * sizeof(char*));
    hr->last_changed_count = hr->pending_file_count;
    for (size_t i = 0; i < hr->pending_file_count; i++) {
        hr->last_changed_files[i] = duplicate_string(hr->pending_files[i]);
    }
    
    // Allocate for reloaded modules and errors
    hr->last_reloaded_modules = (char**)vj_heap_calloc(hr->pending_file_count, sizeof(char*));
    hr->last_error_files = (char**)vj_heap_calloc(hr->pending_file_count, sizeof(char*));
    
    VjHotReloadStatus status = VJ_HOT_RELOAD_SUCCESS;

    BCModule* module = hot_reload_compile_entry_program(hr->arena, hr->program_path);
    if (!module) {
        for (size_t i = 0; i < hr->pending_file_count; i++) {
            hr->last_error_files[hr->last_error_count++] = duplicate_string(hr->pending_files[i]);
        }
        status = VJ_HOT_RELOAD_COMPILE_ERROR;
    } else {
        VjResult const result = vj_vm_load_module(hr->vm, module);
        if (result != VJ_RESULT_OK) {
            for (size_t i = 0; i < hr->pending_file_count; i++) {
                hr->last_error_files[hr->last_error_count++] =
                    duplicate_string(hr->pending_files[i]);
            }
            bc_module_destroy(module);
            status = VJ_HOT_RELOAD_ERROR;
        } else {
            hr->last_reloaded_modules[hr->last_reloaded_count++] =
                duplicate_string(hr->program_path ? hr->program_path : "(program)");
        }
    }
    
    // Clear pending files
    for (size_t i = 0; i < hr->pending_file_count; i++) {
        vj_heap_free(hr->pending_files[i]);
    }
    hr->pending_file_count = 0;

    uint64_t const end_time = get_current_time_ms();

    // Update last info
    hr->last_info.status = status;
    hr->last_info.message = status == VJ_HOT_RELOAD_SUCCESS ? "Reload completed" : "Reload failed";
    hr->last_info.changed_files = (const char**)hr->last_changed_files;
    hr->last_info.changed_file_count = hr->last_changed_count;
    hr->last_info.reloaded_modules = (const char**)hr->last_reloaded_modules;
    hr->last_info.reloaded_module_count = hr->last_reloaded_count;
    hr->last_info.error_files = (const char**)hr->last_error_files;
    hr->last_info.error_count = hr->last_error_count;
    hr->last_info.reload_time_ms = end_time - start_time;
    
    // Post-reload callback
    if (hr->config.post_callback) {
        hr->config.post_callback(hr, &hr->last_info, hr->config.callback_user_data);
    }
    
    if (hr->notification_callback) {
        VjHotReloadNotification notification = {};
        notification.struct_size = sizeof(notification);
        notification.status = (uint32_t)status;
        notification.reloaded_module_count = hr->last_reloaded_count;
        notification.error_count = hr->last_error_count;
        notification.reload_time_ms = hr->last_info.reload_time_ms;
        hr->notification_callback(&notification, hr->notification_user_data);
    }

    hot_reload_maybe_rebuild_arena(hr);
    
    return status;
}

VjHotReloadStatus hot_reload_check_impl(VjHotReload* hr) {
    if (!hr) return VJ_HOT_RELOAD_DISABLED;
    if (!hr->enabled) return VJ_HOT_RELOAD_DISABLED;
    
    // Poll for file changes
    file_watcher_poll_impl(hr->watcher, 0);
    
    // Check if we have pending changes
    if (hr->pending_file_count > 0) {
        if (hr->config.auto_reload) {
            return perform_reload(hr);
        }
        return VJ_HOT_RELOAD_PENDING;
    }
    
    return VJ_HOT_RELOAD_SUCCESS;
}

VjHotReloadStatus hot_reload_trigger_impl(VjHotReload* hr) {
    if (!hr) return VJ_HOT_RELOAD_DISABLED;
    
    // Add main program to pending if not already
    if (hr->program_path) {
        bool found = false;
        for (size_t i = 0; i < hr->pending_file_count; i++) {
            if (strcmp(hr->pending_files[i], hr->program_path) == 0) {
                found = true;
                break;
            }
        }
        if (!found && hot_reload_reserve_pending_files(hr, hr->pending_file_count + 1)) {
            hr->pending_files[hr->pending_file_count++] = duplicate_string(hr->program_path);
        }
    }
    
    return perform_reload(hr);
}

VjHotReloadStatus hot_reload_file_impl(VjHotReload* hr, const char* file_path) {
    if (!hr || !file_path) return VJ_HOT_RELOAD_ERROR;
    
    // Clear pending and add just this file
    for (size_t i = 0; i < hr->pending_file_count; i++) {
        vj_heap_free(hr->pending_files[i]);
    }
    hr->pending_file_count = 0;
    
    char* canonical_path = canonicalize_watch_path(file_path);
    if (!canonical_path) {
        return VJ_HOT_RELOAD_ERROR;
    }
    hr->pending_files[hr->pending_file_count++] = canonical_path;
    
    return perform_reload(hr);
}

bool hot_reload_get_last_info_impl(const VjHotReload* hr, VjHotReloadInfo* info) {
    if (!hr || !info) return false;
    *info = hr->last_info;
    return true;
}

bool hot_reload_has_pending_changes_impl(const VjHotReload* hr) {
    return (hr != nullptr) && hr->pending_file_count > 0;
}

const char** hot_reload_get_pending_files_impl(const VjHotReload* hr, size_t* count) {
    if (!hr) {
        if (count) *count = 0;
        return nullptr;
    }
    if (count) *count = hr->pending_file_count;
    return (const char**)hr->pending_files;
}

void hot_reload_clear_pending_impl(VjHotReload* hr) {
    if (!hr) return;
    
    for (size_t i = 0; i < hr->pending_file_count; i++) {
        vj_heap_free(hr->pending_files[i]);
    }
    hr->pending_file_count = 0;
}

// ============================================================================
// Debug Server Integration
// ============================================================================

void hot_reload_set_notification_sink_impl(
    VjHotReload* hr,
    VjHotReloadNotificationCallback* callback,
    void* user_data) {
    if (!hr) return;
    hr->notification_callback = callback;
    hr->notification_user_data = callback ? user_data : nullptr;
}

static void legacy_debug_server_notification(
    const VjHotReloadNotification* notification,
    void* user_data) {
    VjDebugServer* server = static_cast<VjDebugServer*>(user_data);
    if (!notification || !server) return;

    VjJsonValue* body = vj_json_object();
    vj_json_object_set(body, "status", vj_json_string(
        notification->status == VJ_HOT_RELOAD_SUCCESS ? "success" : "error"));
    vj_json_object_set(body, "reloadedModules",
                       vj_json_number((double)notification->reloaded_module_count));
    vj_json_object_set(body, "errors", vj_json_number((double)notification->error_count));
    vj_json_object_set(body, "timeMs", vj_json_number((double)notification->reload_time_ms));
    vj_debug_server_send_event(server, "hotReload", body);
    vj_json_free(body);
}

bool hot_reload_attach_debug_server_impl(VjHotReload* hr, VjDebugServer* server) {
    if (!hr || !server) return false;
    hot_reload_set_notification_sink_impl(hr, legacy_debug_server_notification, server);
    return true;
}

void hot_reload_detach_debug_server_impl(VjHotReload* hr) {
    hot_reload_set_notification_sink_impl(hr, nullptr, nullptr);
}

VjJsonValue* hot_reload_handle_request_impl(VjHotReload* hr, VjJsonValue* request) {
    if (!hr || !request) return nullptr;
    
    VjJsonValue* response = vj_json_object();

    VjJsonValue const* command = vj_json_object_get(request, "command");
    const char* cmd_str = command ? vj_json_get_string(command) : nullptr;
    
    if (!cmd_str) {
        vj_json_object_set(response, "success", vj_json_bool(false));
        vj_json_object_set(response, "message", vj_json_string("Missing command"));
        return response;
    }
    
    if (strcmp(cmd_str, "status") == 0) {
        // Get hot reload status
        vj_json_object_set(response, "success", vj_json_bool(true));
        vj_json_object_set(response, "enabled", vj_json_bool(hr->enabled));
        vj_json_object_set(response, "pendingChanges", 
                          vj_json_number((double)hr->pending_file_count));
        
    } else if (strcmp(cmd_str, "enable") == 0) {
        hot_reload_set_enabled_impl(hr, true);
        vj_json_object_set(response, "success", vj_json_bool(true));
        
    } else if (strcmp(cmd_str, "disable") == 0) {
        hot_reload_set_enabled_impl(hr, false);
        vj_json_object_set(response, "success", vj_json_bool(true));
        
    } else if (strcmp(cmd_str, "reload") == 0) {
        VjHotReloadStatus const status = hot_reload_trigger_impl(hr);
        vj_json_object_set(response, "success", 
                          vj_json_bool(status == VJ_HOT_RELOAD_SUCCESS));
        vj_json_object_set(response, "status", 
                          vj_json_number((double)status));
        
    } else if (strcmp(cmd_str, "reloadFile") == 0) {
        VjJsonValue const* args = vj_json_object_get(request, "arguments");
        VjJsonValue const* path = args ? vj_json_object_get(args, "path") : nullptr;
        const char* file_path = path ? vj_json_get_string(path) : nullptr;
        
        if (file_path) {
            VjHotReloadStatus const status = hot_reload_file_impl(hr, file_path);
            vj_json_object_set(response, "success", 
                              vj_json_bool(status == VJ_HOT_RELOAD_SUCCESS));
        } else {
            vj_json_object_set(response, "success", vj_json_bool(false));
            vj_json_object_set(response, "message", vj_json_string("Missing path"));
        }
        
    } else {
        vj_json_object_set(response, "success", vj_json_bool(false));
        vj_json_object_set(response, "message", vj_json_string("Unknown command"));
    }
    
    return response;
}

// ============================================================================
// State Preservation
// ============================================================================

void hot_reload_set_state_policy_impl(VjHotReload* hr, VjStatePreservePolicy policy) {
    if (hr) {
        hr->state_policy = policy;
    }
}

VjStatePreservePolicy hot_reload_get_state_policy_impl(const VjHotReload* hr) {
    return hr ? hr->state_policy : VJ_STATE_PRESERVE_NONE;
}

}  // namespace vj::runtime
