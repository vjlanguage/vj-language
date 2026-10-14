// Native Linker Implementation for VJ Language
// Provides comprehensive linking functionality with multiple backends

#include <cstdint>
#ifndef _WIN32
#include <unistd.h>
#include <sys/wait.h>
#endif
#include "../utils/vj_alloc.hpp"
#include "vj/arena.hpp"
#include "vj/hashtable.hpp"
#include "vj/linker_lld.hpp"
#include "vj/native_codegen.hpp"
#include "vj/platform.hpp"

#include "vj/native_linker_impl.hpp"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <new>
#include <string>
#include <utility>
#include <vector>
#ifdef _WIN32
#include <process.h>
#include <windows.h>
#endif
#ifdef __APPLE__
#include <mach-o/dyld.h>
#include <fcntl.h>
#include <unistd.h>
#elif defined(__linux__)
#include <fcntl.h>
#include <unistd.h>
#endif
static const char* native_linker_executable_dir(void) {
#ifdef __APPLE__
    static char buf[4096];
    uint32_t size = sizeof(buf);
    if (_NSGetExecutablePath(buf, &size) == 0) {
        char* slash = strrchr(buf, '/');
        if (slash) { *slash = '\0'; return buf; }
    }
#elif defined(__linux__)
    static char buf[4096];
    ssize_t len = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (len > 0) {
        buf[len] = '\0';
        char* slash = strrchr(buf, '/');
        if (slash) { *slash = '\0'; return buf; }
    }
#endif
    return nullptr;
}

static bool native_linker_is_portable_bundle(void) {
    const char* exec_dir = native_linker_executable_dir();
    if (!exec_dir) {
        return false;
    }
    char version_path[4096];
    snprintf(version_path, sizeof(version_path), "%s/../VERSION", exec_dir);
#ifdef _WIN32
    return GetFileAttributesA(version_path) != INVALID_FILE_ATTRIBUTES;
#else
    return access(version_path, R_OK) == 0;
#endif
}

static bool native_linker_directory_exists(const char* path) {
#ifdef _WIN32
    return (path != nullptr) && GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
#else
    return (path != nullptr) && access(path, R_OK | X_OK) == 0;
#endif
}

static bool native_linker_tool_available(const char* tool) {
    if (tool == nullptr || *tool == '\0') return false;
#ifdef _WIN32
    return _spawnlp(_P_WAIT, tool, tool, "--version", static_cast<char*>(nullptr)) == 0;
#else
    auto const child = fork();
    if (child < 0) return false;
    if (child == 0) {
        execlp(tool, tool, "--version", static_cast<char*>(nullptr));
        _exit(127);
    }
    int status = 1;
    return waitpid(child, &status, 0) >= 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
}

static bool native_zig_driver_available(const char* tool) {
    if (tool == nullptr || *tool == '\0') return false;
#ifdef _WIN32
    return _spawnlp(_P_WAIT, tool, tool, "version", static_cast<char*>(nullptr)) == 0;
#else
    auto const child = fork();
    if (child < 0) return false;
    if (child == 0) {
        int const null_fd = open("/dev/null", O_WRONLY);
        if (null_fd >= 0) {
            dup2(null_fd, STDOUT_FILENO);
            dup2(null_fd, STDERR_FILENO);
            close(null_fd);
        }
        execlp(tool, tool, "version", static_cast<char*>(nullptr));
        _exit(127);
    }
    int status = 1;
    return waitpid(child, &status, 0) >= 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
}

static bool native_linker_uses_zig_driver(const char* tool) {
    const char* zig = vj_platform_getenv("VJ_ZIG");
    return tool != nullptr && zig != nullptr && *zig != '\0' && strcmp(tool, zig) == 0;
}

static const char* native_linker_macos_sdk_path(void) {
#ifdef __APPLE__
    static char sdk_path[4096];
#endif
    const char* explicit_sdk = vj_platform_getenv("VJ_MACOS_SDK_ROOT");
    if (native_linker_directory_exists(explicit_sdk)) {
        return explicit_sdk;
    }

    static const char* known_sdk_paths[] = {
        "/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk",
        "/Applications/Xcode.app/Contents/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk",
    };
    for (const char* candidate : known_sdk_paths) {
        if (native_linker_directory_exists(candidate)) {
            return candidate;
        }
    }

#ifdef __APPLE__
    FILE* xcrun = popen("/usr/bin/xcrun --sdk macosx --show-sdk-path 2>/dev/null", "r"); // NOLINT(cert-env33-c): fixed system tool and arguments
    if (!xcrun) {
        return nullptr;
    }
    if (fgets(sdk_path, sizeof(sdk_path), xcrun)) {
        sdk_path[strcspn(sdk_path, "\r\n")] = '\0';
    }
    int const status = pclose(xcrun);
    if (status == 0 && native_linker_directory_exists(sdk_path)) {
        return sdk_path;
    }
#endif
    return nullptr;
}


// ============================================================================
// Internal Structures
// ============================================================================

struct LinkerSymbol {
    const char* name;
    bool defined;
    const char* source_file;
};

struct NativeLinker {
    NativePlatform platform;
    Arena* arena;
    
    // Inputs
    std::vector<const char*> object_files;
    
    std::vector<const char*> archives;
    
    std::vector<const char*> shared_libs;
    
    std::vector<const char*> library_paths;
    
    // Options
    char* output_path;
    char* entry_symbol;
    bool is_shared;
    bool is_static;
    bool is_pie;
    bool strip_symbols;
    bool verbose;
    
    std::vector<const char*> rpaths;
    
    // Phase 5: Advanced Features
    
    // 5.1: Link-Time Optimization
    LTOMode lto_mode;
    
    // 5.2: Incremental linking
    bool incremental;
    char* cache_dir;
    
    // 5.3: Custom linker scripts
    char* linker_script;
    
    // 5.4: Dead code elimination
    bool gc_sections;
    bool print_gc_stats;
    
    // 5.5: Debug info handling
    DebugInfoLevel debug_info;
    bool split_debug;
    int dwarf_version;
    
    // 5.6: Security features
    bool stack_protector;
    bool relro_full;
    bool nx_enabled;
    bool fortify;
    
    // 5.7: Library versioning
    char* soname;
    char* compat_version;
    char* current_version;
    
    // 5.8: Framework support (macOS)
    std::vector<const char*> frameworks;
    std::vector<const char*> framework_paths;
    
    // 5.9: Universal binaries (macOS)
    std::vector<const char*> architectures;
    bool create_universal;
    
    // WASM exports (explicit --export=<name> for wasm-ld)
    std::vector<const char*> wasm_exports;

    // Symbol tracking (future use)
    HashTable* symbols;
    HashTable* undefined;
    
    // Error handling
    std::vector<const char*> errors;
};

#define native_linker_create native_linker_create_impl
#define native_linker_destroy native_linker_destroy_impl
#define native_linker_add_object native_linker_add_object_impl
#define native_linker_add_archive native_linker_add_archive_impl
#define native_linker_add_shared_lib native_linker_add_shared_lib_impl
#define native_linker_add_library_path native_linker_add_library_path_impl
#define native_linker_set_output native_linker_set_output_impl
#define native_linker_set_entry native_linker_set_entry_impl
#define native_linker_set_shared native_linker_set_shared_impl
#define native_linker_set_pie native_linker_set_pie_impl
#define native_linker_set_static native_linker_set_static_impl
#define native_linker_add_rpath native_linker_add_rpath_impl
#define native_linker_set_verbose native_linker_set_verbose_impl
#define native_linker_set_strip native_linker_set_strip_impl
#define native_linker_set_lto native_linker_set_lto_impl
#define native_linker_set_incremental native_linker_set_incremental_impl
#define native_linker_set_cache_dir native_linker_set_cache_dir_impl
#define native_linker_set_linker_script native_linker_set_linker_script_impl
#define native_linker_set_gc_sections native_linker_set_gc_sections_impl
#define native_linker_set_print_gc_stats native_linker_set_print_gc_stats_impl
#define native_linker_set_debug_info native_linker_set_debug_info_impl
#define native_linker_set_split_debug native_linker_set_split_debug_impl
#define native_linker_set_dwarf_version native_linker_set_dwarf_version_impl
#define native_linker_set_stack_protector native_linker_set_stack_protector_impl
#define native_linker_set_relro native_linker_set_relro_impl
#define native_linker_set_nx native_linker_set_nx_impl
#define native_linker_set_fortify native_linker_set_fortify_impl
#define native_linker_set_soname native_linker_set_soname_impl
#define native_linker_set_compatibility_version native_linker_set_compatibility_version_impl
#define native_linker_set_current_version native_linker_set_current_version_impl
#define native_linker_add_framework native_linker_add_framework_impl
#define native_linker_add_framework_path native_linker_add_framework_path_impl
#define native_linker_add_architecture native_linker_add_architecture_impl
#define native_linker_set_create_universal native_linker_set_create_universal_impl
#define native_linker_get_platform native_linker_get_platform_impl
#define native_linker_link native_linker_link_impl
#define native_linker_get_object_files native_linker_get_object_files_impl
#define native_linker_get_archives native_linker_get_archives_impl
#define native_linker_get_shared_libs native_linker_get_shared_libs_impl
#define native_linker_get_library_paths native_linker_get_library_paths_impl
#define native_linker_get_rpaths native_linker_get_rpaths_impl
#define native_linker_get_output_path native_linker_get_output_path_impl
#define native_linker_get_entry_point native_linker_get_entry_point_impl
#define native_linker_is_shared native_linker_is_shared_impl
#define native_linker_is_static native_linker_is_static_impl
#define native_linker_is_pie native_linker_is_pie_impl
#define native_linker_is_verbose native_linker_is_verbose_impl
#define native_linker_is_strip native_linker_is_strip_impl
#define native_linker_get_linker_script native_linker_get_linker_script_impl
#define native_linker_get_cache_dir native_linker_get_cache_dir_impl
#define native_linker_get_soname native_linker_get_soname_impl
#define native_linker_get_compat_version native_linker_get_compat_version_impl
#define native_linker_get_current_version native_linker_get_current_version_impl
#define native_linker_get_frameworks native_linker_get_frameworks_impl
#define native_linker_get_framework_paths native_linker_get_framework_paths_impl
#define native_linker_get_architectures native_linker_get_architectures_impl
#define native_linker_get_lto_mode native_linker_get_lto_mode_impl
#define native_linker_get_debug_info native_linker_get_debug_info_impl
#define native_linker_get_dwarf_version native_linker_get_dwarf_version_impl
#define native_linker_is_incremental native_linker_is_incremental_impl
#define native_linker_is_gc_sections native_linker_is_gc_sections_impl
#define native_linker_is_print_gc_stats native_linker_is_print_gc_stats_impl
#define native_linker_is_split_debug native_linker_is_split_debug_impl
#define native_linker_is_stack_protector native_linker_is_stack_protector_impl
#define native_linker_is_relro_full native_linker_is_relro_full_impl
#define native_linker_is_nx_enabled native_linker_is_nx_enabled_impl
#define native_linker_is_fortify native_linker_is_fortify_impl
#define native_linker_is_create_universal native_linker_is_create_universal_impl
#define native_linker_add_wasm_export native_linker_add_wasm_export_impl
#define native_linker_get_wasm_exports native_linker_get_wasm_exports_impl
#define native_linker_add_error native_linker_add_error_impl

namespace vj::codegen {

// ============================================================================
// Helper Functions
// ============================================================================

static void linker_add_error(NativeLinker* linker, const char* error) {
    if (!linker) return;

    linker->errors.push_back(vj_heap_strdup(error));
}

static void ensure_capacity(void*** array, size_t* capacity, size_t required, size_t elem_size) {
    if (required >= *capacity) {
        size_t new_cap = *capacity == 0 ? 8 : *capacity * 2;
        while (new_cap <= required) new_cap *= 2;
        
        void* new_array = vj_heap_realloc(reinterpret_cast<void*>(*array), new_cap * elem_size);
        if (new_array) {
            *array = static_cast<void**>(new_array);
            *capacity = new_cap;
        }
    }
}

// ============================================================================
// NativeLinker API Implementation
// ============================================================================

NativeLinker* native_linker_create(NativePlatform platform) {
    NativeLinker* linker = new (std::nothrow) NativeLinker();
    if (!linker) return nullptr;
    
    linker->platform = platform;
    linker->arena = arena_create(4096);
    
    // Initialize hash tables for symbol tracking
    linker->symbols = hashtable_create(256);
    linker->undefined = hashtable_create(64);
    
    // Set defaults
    linker->output_path = vj_heap_strdup("a.out");
    linker->entry_symbol = nullptr;
    linker->is_shared = false;
    linker->is_static = false;
    linker->is_pie = false;
    linker->strip_symbols = false;
    linker->verbose = false;
    
    // Phase 5 defaults
    linker->lto_mode = LTO_MODE_OFF;
    linker->incremental = false;
    linker->cache_dir = nullptr;
    linker->linker_script = nullptr;
    linker->gc_sections = false;
    linker->print_gc_stats = false;
    linker->debug_info = DEBUG_INFO_FULL;
    linker->split_debug = false;
    linker->dwarf_version = 4; // DWARF 4 is widely supported
    linker->stack_protector = false;
    linker->relro_full = false;
    linker->nx_enabled = true; // Enable NX by default for security
    linker->fortify = false;
    linker->soname = nullptr;
    linker->compat_version = nullptr;
    linker->current_version = nullptr;
    linker->create_universal = false;
    
    return linker;
}

void native_linker_destroy(NativeLinker* linker) {
    if (!linker) return;
    
    // Free arrays
    for (size_t i = 0; i < linker->object_files.size(); i++) {
        vj_heap_free(const_cast<char*>(linker->object_files[i]));
    }
    
    for (const char* archive : linker->archives) {
        vj_heap_free(const_cast<char*>(archive));
    }
    
    for (const char* shared_lib : linker->shared_libs) {
        vj_heap_free(const_cast<char*>(shared_lib));
    }
    
    for (const char* library_path : linker->library_paths) {
        vj_heap_free(const_cast<char*>(library_path));
    }
    for (const char* rpath : linker->rpaths) {
        vj_heap_free(const_cast<char*>(rpath));
    }
    
    // Free options
    vj_heap_free(linker->output_path);
    vj_heap_free(linker->entry_symbol);
    
    // Free Phase 5 options
    vj_heap_free(linker->cache_dir);
    vj_heap_free(linker->linker_script);
    vj_heap_free(linker->soname);
    vj_heap_free(linker->compat_version);
    vj_heap_free(linker->current_version);
    
    for (const char* framework : linker->frameworks) {
        vj_heap_free(const_cast<char*>(framework));
    }
    
    for (const char* framework_path : linker->framework_paths) {
        vj_heap_free(const_cast<char*>(framework_path));
    }
    
    for (const char* architecture : linker->architectures) {
        vj_heap_free(const_cast<char*>(architecture));
    }
    
    // Free WASM exports
    for (const char* wasm_export : linker->wasm_exports) {
        vj_heap_free(const_cast<char*>(wasm_export));
    }
    
    // Free errors
    for (const char* error : linker->errors) {
        vj_heap_free(const_cast<char*>(error));
    }
    
    // Free hash tables and arena
    hashtable_destroy(linker->symbols);
    hashtable_destroy(linker->undefined);
    arena_destroy(linker->arena);
    
    delete linker;
}

void native_linker_add_object(NativeLinker* linker, const char* path) {
    if (!linker || !path) return;
    
    linker->object_files.push_back(vj_heap_strdup(path));
    
    if (linker->verbose) {
        printf("[LINK] Add object: %s\n", path);
    }
}

void native_linker_add_archive(NativeLinker* linker, const char* path) {
    if (!linker || !path) return;
    
    linker->archives.push_back(vj_heap_strdup(path));
    
    if (linker->verbose) {
        printf("[LINK] Add archive: %s\n", path);
    }
}

void native_linker_add_shared_lib(NativeLinker* linker, const char* name) {
    if (!linker || !name) return;
    
    linker->shared_libs.push_back(vj_heap_strdup(name));
    
    if (linker->verbose) {
        printf("[LINK] Add library: %s\n", name);
    }
}

void native_linker_add_library_path(NativeLinker* linker, const char* path) {
    if (!linker || !path) return;
    
    linker->library_paths.push_back(vj_heap_strdup(path));
    
    if (linker->verbose) {
        printf("[LINK] Add library path: %s\n", path);
    }
}

void native_linker_set_output(NativeLinker* linker, const char* path) {
    if (!linker || !path) return;
    
    vj_heap_free(linker->output_path);
    linker->output_path = vj_heap_strdup(path);
    
    if (linker->verbose) {
        printf("[LINK] Set output: %s\n", path);
    }
}

void native_linker_set_entry(NativeLinker* linker, const char* symbol) {
    if (!linker || !symbol) return;
    
    vj_heap_free(linker->entry_symbol);
    linker->entry_symbol = vj_heap_strdup(symbol);
    
    if (linker->verbose) {
        printf("[LINK] Set entry point: %s\n", symbol);
    }
}

void native_linker_set_shared(NativeLinker* linker, bool shared) {
    if (!linker) return;
    linker->is_shared = shared;
}

void native_linker_set_pie(NativeLinker* linker, bool pie) {
    if (!linker) return;
    linker->is_pie = pie;
}

void native_linker_set_static(NativeLinker* linker, bool static_link) {
    if (!linker) return;
    linker->is_static = static_link;
}

void native_linker_add_rpath(NativeLinker* linker, const char* path) {
    if (!linker || !path) return;
    
    linker->rpaths.push_back(vj_heap_strdup(path));
    
    if (linker->verbose) {
        printf("[LINK] Add rpath: %s\n", path);
    }
}

void native_linker_set_verbose(NativeLinker* linker, bool verbose) {
    if (!linker) return;
    linker->verbose = verbose;
}

void native_linker_set_strip(NativeLinker* linker, bool strip) {
    if (!linker) return;
    linker->strip_symbols = strip;
}

// ============================================================================
// Phase 5: Advanced Feature Setters
// ============================================================================

// 5.1: Link-Time Optimization
void native_linker_set_lto(NativeLinker* linker, LTOMode mode) {
    if (!linker) return;
    linker->lto_mode = mode;
    if (linker->verbose) {
        const char* mode_str = "off";
        if (mode == LTO_MODE_FULL) {
            mode_str = "full";
        } else if (mode == LTO_MODE_THIN) {
            mode_str = "thin";
        }
        printf("[LINK] Set LTO mode: %s\n", mode_str);
    }
}

// 5.2: Incremental linking
void native_linker_set_incremental(NativeLinker* linker, bool incremental) {
    if (!linker) return;
    linker->incremental = incremental;
    if (linker->verbose) {
        printf("[LINK] Incremental linking: %s\n", incremental ? "enabled" : "disabled");
    }
}

void native_linker_set_cache_dir(NativeLinker* linker, const char* dir) {
    if (!linker || !dir) return;
    vj_heap_free(linker->cache_dir);
    linker->cache_dir = vj_heap_strdup(dir);
    if (linker->verbose) {
        printf("[LINK] Set cache directory: %s\n", dir);
    }
}

// 5.3: Custom linker scripts
void native_linker_set_linker_script(NativeLinker* linker, const char* script_path) {
    if (!linker || !script_path) return;
    vj_heap_free(linker->linker_script);
    linker->linker_script = vj_heap_strdup(script_path);
    if (linker->verbose) {
        printf("[LINK] Set linker script: %s\n", script_path);
    }
}

// 5.4: Dead code elimination
void native_linker_set_gc_sections(NativeLinker* linker, bool enable) {
    if (!linker) return;
    linker->gc_sections = enable;
    if (linker->verbose) {
        printf("[LINK] Dead code elimination: %s\n", enable ? "enabled" : "disabled");
    }
}

void native_linker_set_print_gc_stats(NativeLinker* linker, bool enable) {
    if (!linker) return;
    linker->print_gc_stats = enable;
    if (linker->verbose) {
        printf("[LINK] Print GC statistics: %s\n", enable ? "enabled" : "disabled");
    }
}

// 5.5: Debug info handling
void native_linker_set_debug_info(NativeLinker* linker, DebugInfoLevel level) {
    if (!linker) return;
    linker->debug_info = level;
    if (linker->verbose) {
        const char* level_str = "none";
        if (level == DEBUG_INFO_FULL) {
            level_str = "full";
        } else if (level == DEBUG_INFO_LINE) {
            level_str = "line-only";
        }
        printf("[LINK] Debug info level: %s\n", level_str);
    }
}

void native_linker_set_split_debug(NativeLinker* linker, bool enable) {
    if (!linker) return;
    linker->split_debug = enable;
    if (linker->verbose) {
        printf("[LINK] Split debug info (.dSYM/.pdb): %s\n", enable ? "enabled" : "disabled");
    }
}

void native_linker_set_dwarf_version(NativeLinker* linker, int version) {
    if (!linker) return;
    if (version < 2 || version > 5) version = 4; // Valid range: 2-5
    linker->dwarf_version = version;
    if (linker->verbose) {
        printf("[LINK] DWARF version: %d\n", version);
    }
}

// 5.6: Security features
void native_linker_set_stack_protector(NativeLinker* linker, bool enable) {
    if (!linker) return;
    linker->stack_protector = enable;
    if (linker->verbose) {
        printf("[LINK] Stack protector: %s\n", enable ? "enabled" : "disabled");
    }
}

void native_linker_set_relro(NativeLinker* linker, bool full) {
    if (!linker) return;
    linker->relro_full = full;
    if (linker->verbose) {
        printf("[LINK] RELRO: %s\n", full ? "full (now)" : "partial (lazy)");
    }
}

void native_linker_set_nx(NativeLinker* linker, bool enable) {
    if (!linker) return;
    linker->nx_enabled = enable;
    if (linker->verbose) {
        printf("[LINK] NX/DEP: %s\n", enable ? "enabled" : "disabled");
    }
}

void native_linker_set_fortify(NativeLinker* linker, bool enable) {
    if (!linker) return;
    linker->fortify = enable;
    if (linker->verbose) {
        printf("[LINK] _FORTIFY_SOURCE: %s\n", enable ? "enabled" : "disabled");
    }
}

// 5.7: Library versioning
void native_linker_set_soname(NativeLinker* linker, const char* soname) {
    if (!linker || !soname) return;
    vj_heap_free(linker->soname);
    linker->soname = vj_heap_strdup(soname);
    if (linker->verbose) {
        printf("[LINK] Set soname: %s\n", soname);
    }
}

void native_linker_set_compatibility_version(NativeLinker* linker, const char* version) {
    if (!linker || !version) return;
    vj_heap_free(linker->compat_version);
    linker->compat_version = vj_heap_strdup(version);
    if (linker->verbose) {
        printf("[LINK] Set compatibility version: %s\n", version);
    }
}

void native_linker_set_current_version(NativeLinker* linker, const char* version) {
    if (!linker || !version) return;
    vj_heap_free(linker->current_version);
    linker->current_version = vj_heap_strdup(version);
    if (linker->verbose) {
        printf("[LINK] Set current version: %s\n", version);
    }
}

// 5.8: Framework support (macOS)
void native_linker_add_framework(NativeLinker* linker, const char* name) {
    if (!linker || !name) return;
    
    linker->frameworks.push_back(vj_heap_strdup(name));
    
    if (linker->verbose) {
        printf("[LINK] Add framework: %s\n", name);
    }
}

void native_linker_add_framework_path(NativeLinker* linker, const char* path) {
    if (!linker || !path) return;
    
    linker->framework_paths.push_back(vj_heap_strdup(path));
    
    if (linker->verbose) {
        printf("[LINK] Add framework path: %s\n", path);
    }
}

// 5.9: Universal binaries (macOS)
void native_linker_add_architecture(NativeLinker* linker, const char* arch) {
    if (!linker || !arch) return;
    
    linker->architectures.push_back(vj_heap_strdup(arch));
    
    if (linker->verbose) {
        printf("[LINK] Add architecture: %s\n", arch);
    }
}

void native_linker_set_create_universal(NativeLinker* linker, bool enable) {
    if (!linker) return;
    linker->create_universal = enable;
    if (linker->verbose) {
        printf("[LINK] Create universal binary: %s\n", enable ? "enabled" : "disabled");
    }
}

// ============================================================================
// Platform Detection
// ============================================================================

static bool platform_is_macos(NativePlatform p) {
    if (p == NATIVE_PLATFORM_MACOS_X64 || p == NATIVE_PLATFORM_MACOS_ARM64) return true;
#ifdef __APPLE__
    if (p == NATIVE_PLATFORM_HOST) return true;
#endif
    return false;
}

static bool platform_is_linux(NativePlatform p) {
#ifdef __linux__
    return p == NATIVE_PLATFORM_LINUX_X64 || p == NATIVE_PLATFORM_LINUX_ARM64 ||
           p == NATIVE_PLATFORM_HOST;
#else
    return p == NATIVE_PLATFORM_LINUX_X64 || p == NATIVE_PLATFORM_LINUX_ARM64;
#endif
}

NativePlatform native_linker_get_platform(NativeLinker* linker) {
    return linker ? linker->platform : NATIVE_PLATFORM_HOST;
}

static bool is_cross_compile(NativePlatform platform) {
    if (platform == NATIVE_PLATFORM_HOST) return false;
#if defined(__APPLE__) && defined(__aarch64__)
    return platform != NATIVE_PLATFORM_MACOS_ARM64;
#elif defined(__APPLE__) && defined(__x86_64__)
    return platform != NATIVE_PLATFORM_MACOS_X64;
#elif defined(__linux__) && defined(__aarch64__)
    return platform != NATIVE_PLATFORM_LINUX_ARM64;
#elif defined(__linux__) && defined(__x86_64__)
    return platform != NATIVE_PLATFORM_LINUX_X64;
#elif defined(_WIN32) && defined(_M_X64)
    return platform != NATIVE_PLATFORM_WINDOWS_X64;
#else
    return true;
#endif
}

// Forward declaration
static bool link_with_system_linker(NativeLinker* linker, char** error_out);

// ============================================================================
// Main Linking Function
// ============================================================================

bool native_linker_link(NativeLinker* linker, char** error_out) { // NOLINT(readability-function-size): target linker setup, invocation, and cleanup form one resource-safe transaction.
    if (!linker) {
        if (error_out) *error_out = vj_heap_strdup("Linker is nullptr");
        return false;
    }
    
    // Validate inputs
    if (linker->object_files.empty() && linker->archives.empty()) {
        linker_add_error(linker, "No input files specified");
        if (error_out) *error_out = vj_heap_strdup("No input files specified");
        return false;
    }
    
    if (!linker->output_path) {
        linker_add_error(linker, "No output path specified");
        if (error_out) *error_out = vj_heap_strdup("No output path specified");
        return false;
    }
    
    if (linker->verbose) {
        printf("[LINK] Starting link for platform: %d\n", linker->platform);
        printf("[LINK] Objects: %zu, Archives: %zu, Libraries: %zu\n",
               linker->object_files.size(), linker->archives.size(), linker->shared_libs.size());
    }
    
    const bool portable_bundle = native_linker_is_portable_bundle();

    // Check if user wants to force system linker. A formal VJ bundle must
    // remain hermetic: its native build path is always the bundled LLD.
    const char* use_system = vj_platform_getenv("VJ_USE_SYSTEM_LINKER");
    bool const force_system =
        !portable_bundle && ((use_system != nullptr) && strcmp(use_system, "1") == 0);

    if (portable_bundle && platform_is_macos(linker->platform) &&
        !native_linker_macos_sdk_path()) {
        const char* message =
            "portable VJ native build requires the Apple macOS SDK. Install Apple Command Line Tools with "
            "'xcode-select --install', or set VJ_MACOS_SDK_ROOT to an installed macOS SDK.";
        linker_add_error(linker, message);
        if (error_out) *error_out = vj_heap_strdup(message);
        return false;
    }

    bool result = false;
    
    // Try LLD first (unless forced to use system linker). Apple SDK text
    // stubs can be newer than the bundled LLVM's ld64.lld (for example SDKs
    // introducing architectures unknown to LLVM 18). On macOS the system
    // compiler driver is therefore the authoritative fallback even for a
    // portable VJ bundle; it consumes the same explicitly selected SDK.
    if (!force_system) {
        // Detect appropriate LLD type based on the TARGET platform, not the
        // host platform. lld_detect_type(nullptr) would always return MACHO on
        // macOS even when cross-compiling to Linux/Windows.
        const char* target_hint = nullptr;
        switch (linker->platform) {
            case NATIVE_PLATFORM_LINUX_X64:
            case NATIVE_PLATFORM_LINUX_ARM64:
                target_hint = "linux"; break;
            case NATIVE_PLATFORM_MACOS_X64:
            case NATIVE_PLATFORM_MACOS_ARM64:
                target_hint = "macos"; break;
            case NATIVE_PLATFORM_WINDOWS_X64:
                target_hint = "windows"; break;
            case NATIVE_PLATFORM_WASM:
                target_hint = "wasm"; break;
            default: target_hint = nullptr; break; /* HOST: auto-detect */
        }
        LLDType const lld_type = lld_detect_type(target_hint);

        if (lld_is_available(lld_type)) {
            if (linker->verbose) {
                printf("[LINK] Using LLD backend: %s\n", lld_type_name(lld_type));
            }
            
            // Configure LLD
            LLDConfig config;
            lld_config_init(&config, lld_type);
            char map_file[512] = {};
            
            // Phase 5: Apply advanced features
            
            // 5.1: LTO
            config.enable_lto = (linker->lto_mode == LTO_MODE_FULL);
            config.enable_thinlto = (linker->lto_mode == LTO_MODE_THIN);
            
            // 5.4: Dead code elimination
            config.gc_sections = linker->gc_sections;
            config.print_gc_sections = linker->print_gc_stats;
            
            // Build ID for reproducibility
            config.build_id = true;
            
            // Threading
            config.thread_count = 0; // Auto-detect
            
            // 5.2: Incremental linking (use cache dir for ThinLTO)
            if (linker->incremental && linker->cache_dir && linker->lto_mode == LTO_MODE_THIN) {
                // ThinLTO cache will be handled in lld_link
                if (linker->verbose) {
                    printf("[LINK] Using incremental linking with cache: %s\n", linker->cache_dir);
                }
            }
            
            // Enable map file if verbose or if dead code stats requested
            if (linker->verbose || linker->print_gc_stats) {
                config.print_map = true;
                snprintf(map_file, sizeof(map_file), "%s.map", linker->output_path);
                config.map_file = map_file;
            }
            
            // Try linking with LLD
            char* lld_error = nullptr;
            result = lld_link(linker, &config, &lld_error);
            
            if (!result) {
                if (linker->verbose) {
                    printf("[LINK] LLD linking failed: %s\n", lld_error ? lld_error : "unknown error");
                    if (!portable_bundle) {
                        printf("[LINK] Falling back to system linker\n");
                    }
                }
                
                const bool can_use_macos_system_linker =
                    portable_bundle && platform_is_macos(linker->platform);
                if (portable_bundle && !can_use_macos_system_linker) {
                    if (lld_error) {
                        linker_add_error(linker, lld_error);
                        if (error_out) *error_out = vj_heap_strdup(lld_error);
                        vj_heap_free(lld_error);
                    } else {
                        const char* message = "bundled LLD failed to link the native program";
                        linker_add_error(linker, message);
                        if (error_out) *error_out = vj_heap_strdup(message);
                    }
                } else {
                    if (lld_error) {
                        linker_add_error(linker, lld_error);
                        vj_heap_free(lld_error);
                    }
                    if (can_use_macos_system_linker && linker->verbose) {
                        printf("[LINK] Falling back to the Apple system linker for the selected SDK\n");
                    }
                    result = link_with_system_linker(linker, error_out);
                }
            }
        } else {
            if (portable_bundle) {
                const char* message = "portable VJ distribution is incomplete: missing bundled LLD";
                linker_add_error(linker, message);
                if (error_out) *error_out = vj_heap_strdup(message);
            } else {
                if (linker->verbose) {
                    printf("[LINK] LLD not available, using system linker\n");
                }
                result = link_with_system_linker(linker, error_out);
            }
        }
    } else {
        if (linker->verbose) {
            printf("[LINK] Using system linker (forced by VJ_USE_SYSTEM_LINKER)\n");
        }
        result = link_with_system_linker(linker, error_out);
    }
    
    if (result && linker->verbose) {
        printf("[LINK] Successfully created: %s\n", linker->output_path);
    }
    
    return result;
}

void native_linker_free_error_impl(char* error) {
    vj_heap_free(error);
}

// ============================================================================
// System Linker Backend
// ============================================================================

static const char* find_system_linker(NativeLinker* linker, bool cross) {
    // A portable bundle still uses the host's Apple driver for macOS final
    // links. Apple's SDK TAPI files are versioned with Xcode and may contain
    // architectures that the bundled LLVM ld64.lld does not understand.
    if (native_linker_is_portable_bundle() &&
        !(linker && platform_is_macos(linker->platform))) {
        return nullptr;
    }
    if (cross) {
        if (native_linker_tool_available("ld.lld")) {
            return "ld.lld";
        }
    }

    NativePlatform const platform = linker ? linker->platform : NATIVE_PLATFORM_HOST;
    switch (platform) {
        case NATIVE_PLATFORM_LINUX_X64:
        case NATIVE_PLATFORM_LINUX_ARM64:
            // Try clang first, then gcc
            if (native_linker_tool_available("clang")) return "clang";
            if (native_linker_tool_available("gcc")) return "gcc";
            return "cc";
            
        case NATIVE_PLATFORM_MACOS_X64:
        case NATIVE_PLATFORM_MACOS_ARM64:
            // Do not inherit a Homebrew LLVM driver here: it may select the
            // bundled/older ld64.lld and cannot parse the current Xcode SDK's
            // TAPI stubs. The Apple driver selects the matching ld64 and SDK.
            if (access("/usr/bin/clang++", X_OK) == 0) return "/usr/bin/clang++";
            if (native_linker_tool_available("clang++")) return "clang++";
            return "/usr/bin/clang";
            
        case NATIVE_PLATFORM_WINDOWS_X64:
            return "cl.exe";  // MSVC

        case NATIVE_PLATFORM_HOST:
        {
#ifdef __APPLE__
            if (native_linker_tool_available("clang++")) {
                return "clang++";
            }
            return "clang";
#elif defined(__linux__)
            const char* zig = vj_platform_getenv("VJ_ZIG");
            if (zig != nullptr && *zig != '\0' && native_zig_driver_available(zig)) {
                return zig;
            }
            if (native_linker_tool_available("clang++-18")) {
                return "clang++-18";
            }
            if (native_linker_tool_available("clang++")) {
                return "clang++";
            }
            if (native_linker_tool_available("clang")) {
                return "clang";
            }
            if (native_linker_tool_available("gcc")) {
                return "gcc";
            }
            return "cc";
#else
            return "cc";
#endif
        }
            
        default:
            return "cc";
    }
}

static void build_linker_command(NativeLinker* linker, char* cmd, size_t cap,
                                 const char* cc) {
    // Start with compiler/linker
    snprintf(cmd, cap, "%s", cc);
    if (native_linker_uses_zig_driver(cc)) {
        strncat(cmd, " c++", cap - strlen(cmd) - 1);
    }
    
    // Output file
    strncat(cmd, " -o ", cap - strlen(cmd) - 1);
    strncat(cmd, linker->output_path, cap - strlen(cmd) - 1);
    
    // Add all object files
    for (size_t i = 0; i < linker->object_files.size(); i++) {
        strncat(cmd, " ", cap - strlen(cmd) - 1);
        strncat(cmd, linker->object_files[i], cap - strlen(cmd) - 1);
    }
    
    // Add all archives directly
    for (size_t i = 0; i < linker->archives.size(); i++) {
        strncat(cmd, " ", cap - strlen(cmd) - 1);
        strncat(cmd, linker->archives[i], cap - strlen(cmd) - 1);
    }
    
    if (native_linker_is_portable_bundle() && platform_is_macos(linker->platform)) {
        const char* sdk_path = native_linker_macos_sdk_path();
        if (sdk_path) {
            strncat(cmd, " -isysroot \"", cap - strlen(cmd) - 1);
            strncat(cmd, sdk_path, cap - strlen(cmd) - 1);
            strncat(cmd, "\"", cap - strlen(cmd) - 1);
            strncat(cmd, " -L\"", cap - strlen(cmd) - 1);
            strncat(cmd, sdk_path, cap - strlen(cmd) - 1);
            strncat(cmd, "/usr/lib\"", cap - strlen(cmd) - 1);
        }
    }
    
    // Shared library flag
    if (linker->is_shared) {
        strncat(cmd, " -shared", cap - strlen(cmd) - 1);
    }
    
    // PIE flag
    if (linker->is_pie) {
        strncat(cmd, " -pie", cap - strlen(cmd) - 1);
    } else if (!linker->is_shared && platform_is_linux(linker->platform)) {
        // Linux requires explicit -no-pie when not building PIE
        strncat(cmd, " -no-pie", cap - strlen(cmd) - 1);
    }
    // Native named dispatch resolves generated VJ functions through
    // dlsym(RTLD_DEFAULT, ...). Export the executable's symbols when using
    // the system linker, matching the bundled LLD --export-dynamic path.
    if (!linker->is_shared && platform_is_linux(linker->platform)) {
        strncat(cmd, " -rdynamic", cap - strlen(cmd) - 1);
    }
    
    // Static linking flag
    if (linker->is_static) {
        strncat(cmd, " -static", cap - strlen(cmd) - 1);
    }
    
    // Strip symbols
    if (linker->strip_symbols) {
        if (platform_is_macos(linker->platform)) {
            strncat(cmd, " -Wl,-dead_strip", cap - strlen(cmd) - 1);
        } else {
            strncat(cmd, " -Wl,--strip-all", cap - strlen(cmd) - 1);
        }
    }
    
    // Entry point
    if (linker->entry_symbol) {
        if (linker->platform == NATIVE_PLATFORM_MACOS_X64 || 
            linker->platform == NATIVE_PLATFORM_MACOS_ARM64) {
            strncat(cmd, " -Wl,-e,_", cap - strlen(cmd) - 1);
            strncat(cmd, linker->entry_symbol, cap - strlen(cmd) - 1);
        } else {
            strncat(cmd, " -Wl,-e,", cap - strlen(cmd) - 1);
            strncat(cmd, linker->entry_symbol, cap - strlen(cmd) - 1);
        }
    }
    
    // Library paths
    for (size_t i = 0; i < linker->library_paths.size(); i++) {
        strncat(cmd, " -L", cap - strlen(cmd) - 1);
        strncat(cmd, linker->library_paths[i], cap - strlen(cmd) - 1);
    }
    
    // RPATHs
    for (size_t i = 0; i < linker->rpaths.size(); i++) {
        strncat(cmd, " -Wl,-rpath,", cap - strlen(cmd) - 1);
        strncat(cmd, linker->rpaths[i], cap - strlen(cmd) - 1);
    }
    
    // Libraries
    for (size_t i = 0; i < linker->shared_libs.size(); i++) {
        strncat(cmd, " -l", cap - strlen(cmd) - 1);
        strncat(cmd, linker->shared_libs[i], cap - strlen(cmd) - 1);
    }
    
    // Standard libraries (math library commonly needed)
    if (!linker->is_static) {
        strncat(cmd, " -lm", cap - strlen(cmd) - 1);
    }
}

static void build_linker_arguments(NativeLinker* linker, const char* cc,
                                   std::vector<std::string>* arguments) {
    arguments->emplace_back(cc);
    if (native_linker_uses_zig_driver(cc)) {
        arguments->emplace_back("c++");
    }
    arguments->emplace_back("-o");
    arguments->emplace_back(linker->output_path);
    for (size_t i = 0; i < linker->object_files.size(); ++i) {
        arguments->emplace_back(linker->object_files[i]);
    }
    for (size_t i = 0; i < linker->archives.size(); ++i) {
        arguments->emplace_back(linker->archives[i]);
    }

    if (native_linker_is_portable_bundle() && platform_is_macos(linker->platform)) {
        const char* sdk_path = native_linker_macos_sdk_path();
        if (sdk_path) {
            arguments->emplace_back("-isysroot");
            arguments->emplace_back(sdk_path);
            arguments->emplace_back(std::string("-L") + sdk_path + "/usr/lib");
        }
    }
    if (linker->is_shared) arguments->emplace_back("-shared");
    if (linker->is_pie) {
        arguments->emplace_back("-pie");
    } else if (!linker->is_shared && platform_is_linux(linker->platform)) {
        arguments->emplace_back("-no-pie");
    }
    if (!linker->is_shared && platform_is_linux(linker->platform)) {
        // Keep system-linker output consistent with native_linker_lld.cpp:
        // named dispatch uses dlsym(RTLD_DEFAULT) for generated functions.
        arguments->emplace_back("-rdynamic");
    }
    if (linker->is_static) arguments->emplace_back("-static");
    if (linker->strip_symbols) {
        arguments->emplace_back(platform_is_macos(linker->platform)
                                    ? "-Wl,-dead_strip"
                                    : "-Wl,--strip-all");
    }
    if (linker->entry_symbol) {
        std::string entry = platform_is_macos(linker->platform) ? "-Wl,-e,_" : "-Wl,-e,";
        entry += linker->entry_symbol;
        arguments->push_back(std::move(entry));
    }
    for (size_t i = 0; i < linker->library_paths.size(); ++i) {
        arguments->push_back(std::string("-L") + linker->library_paths[i]);
    }
    for (size_t i = 0; i < linker->rpaths.size(); ++i) {
        arguments->push_back(std::string("-Wl,-rpath,") + linker->rpaths[i]);
    }
    for (size_t i = 0; i < linker->shared_libs.size(); ++i) {
        arguments->push_back(std::string("-l") + linker->shared_libs[i]);
    }
    if (!linker->is_static) arguments->emplace_back("-lm");
}

static int run_linker_arguments(const std::vector<std::string>& arguments,
                                char* output, size_t output_size) {
    std::vector<char*> argv;
    argv.reserve(arguments.size() + 1);
    for (const std::string& argument : arguments) {
        argv.push_back(const_cast<char*>(argument.c_str()));
    }
    argv.push_back(nullptr);

#ifdef _WIN32
    int const status = _spawnvp(_P_WAIT, argv[0], argv.data());
    if (output_size > 0) output[0] = '\0';
    return status;
#else
    int output_pipe[2];
    if (pipe(output_pipe) != 0) return -1;
    auto const child = fork();
    if (child < 0) {
        close(output_pipe[0]);
        close(output_pipe[1]);
        return -1;
    }
    if (child == 0) {
        close(output_pipe[0]);
        if (dup2(output_pipe[1], STDOUT_FILENO) < 0 ||
            dup2(output_pipe[1], STDERR_FILENO) < 0) {
            _exit(127);
        }
        close(output_pipe[1]);
        execvp(argv[0], argv.data());
        _exit(127);
    }
    close(output_pipe[1]);
    const size_t output_capacity = output_size > 0 ? output_size - 1 : 0;
    size_t output_length = 0;
    char chunk[8192];
    for (;;) {
        auto const count = read(output_pipe[0], chunk, sizeof(chunk));
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) break;

        // The child must be drained through EOF even after diagnostics exceed
        // our bounded buffer. Closing a full pipe early delivers SIGPIPE to
        // verbose compiler drivers and turns a successful link into failure.
        // Retain the tail because linker errors are normally emitted last.
        if (output_capacity == 0) continue;
        size_t const incoming = static_cast<size_t>(count);
        if (incoming >= output_capacity) {
            memcpy(output, chunk + incoming - output_capacity, output_capacity);
            output_length = output_capacity;
            continue;
        }
        if (output_length + incoming > output_capacity) {
            size_t const discard = output_length + incoming - output_capacity;
            memmove(output, output + discard, output_length - discard);
            output_length -= discard;
        }
        memcpy(output + output_length, chunk, incoming);
        output_length += incoming;
    }
    if (output_size > 0) output[output_length] = '\0';
    close(output_pipe[0]);

    int status = 1;
    if (waitpid(child, &status, 0) < 0) return -1;
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    if (WIFSIGNALED(status)) return 128 + WTERMSIG(status);
    return status;
#endif
}

static bool parse_linker_errors(const char* stderr_output, NativeLinker* linker) {
    if (!stderr_output || !linker) return false;
    
    // Simple error parsing - look for common patterns
    char* line = vj_heap_strdup(stderr_output);
    char* saveptr = nullptr;
    char* token = strtok_r(line, "\n", &saveptr);
    
    bool found_errors = false;
    while (token) {
        bool const is_link_error = strstr(token, "undefined reference") != nullptr ||
                                   strstr(token, "Undefined symbols") != nullptr ||
                                   strstr(token, "unresolved external") != nullptr;
        bool const is_file_error = strstr(token, "cannot find") != nullptr ||
                                   strstr(token, "No such file") != nullptr;
        bool const is_generic_error = strstr(token, "error:") != nullptr ||
                                      strstr(token, "ERROR:") != nullptr;
        if (is_link_error || is_file_error || is_generic_error) {
            linker_add_error(linker, token);
            found_errors = true;
        }
        
        token = strtok_r(nullptr, "\n", &saveptr);
    }
    
    vj_heap_free(line);
    return found_errors;
}

static bool link_with_system_linker(NativeLinker* linker, char** error_out) {
    bool const cross = is_cross_compile(linker->platform);
    const char* cc = find_system_linker(linker, cross);
    if (!cc) {
        const char* err = "portable VJ distribution is incomplete: missing bundled LLD";
        linker_add_error(linker, err);
        if (error_out) *error_out = vj_heap_strdup(err);
        return false;
    }
    
    std::vector<std::string> arguments;
    arguments.reserve(8 + linker->object_files.size() + linker->archives.size() +
                     linker->library_paths.size() + linker->rpaths.size() +
                     linker->shared_libs.size());
    build_linker_arguments(linker, cc, &arguments);

    if (linker->verbose) {
        size_t const cap = 65536;
        char* command = static_cast<char*>(vj_heap_alloc(cap));
        if (command) {
            build_linker_command(linker, command, cap, cc);
            printf("[LINK] Command: %s\n", command);
            vj_heap_free(command);
        }
    }

    char link_output[65536] = "";
    int const rc = run_linker_arguments(arguments, link_output, sizeof(link_output));
    size_t const link_output_len = strlen(link_output);

    if (rc != 0) {
        char msg[512];
        snprintf(msg, sizeof(msg),
                 "Linker failed with exit code %d%s",
                 rc,
                 cross ? " (cross-compiling)" : "");

        linker_add_error(linker, msg);
        if (link_output_len > 0) {
            parse_linker_errors(link_output, linker);
            if (linker->verbose) {
                fputs(link_output, stderr);
            }
        }

        if (error_out) {
            size_t total_len = strlen(msg) + link_output_len + 2;
            for (const char* error : linker->errors) {
                if (error) {
                    total_len += strlen(error) + 2;
                }
            }

            char* full_error = (char*)vj_heap_alloc(total_len + 1);
            if (full_error) {
                size_t pos = 0;
                pos += (size_t)snprintf(full_error + pos, total_len + 1 - pos, "%s", msg);
                if (link_output_len > 0) {
                    pos += (size_t)snprintf(full_error + pos, total_len + 1 - pos, "\n%s",
                                            link_output);
                }
                if (!linker->errors.empty()) {
                    pos += (size_t)snprintf(full_error + pos, total_len + 1 - pos, "\nErrors:\n");
                    for (const char* error : linker->errors) {
                        if (!error) {
                            continue;
                        }
                        pos += (size_t)snprintf(full_error + pos, total_len + 1 - pos, "  %s\n",
                                                error);
                    }
                }
                *error_out = full_error;
            } else {
                *error_out = vj_heap_strdup(msg);
            }
        }
        return false;
    }
    
    return true;
}

// ============================================================================
// Accessor Functions for Symbol Resolution
// ============================================================================

HashTable* native_linker_get_symbol_table(NativeLinker* linker) {
    return linker ? linker->symbols : nullptr;
}

HashTable* native_linker_get_undefined_table(NativeLinker* linker) {
    return linker ? linker->undefined : nullptr;
}

void native_linker_add_error(NativeLinker* linker, const char* error) {
    if (linker) {
        linker_add_error(linker, error);
    }
}

// ============================================================================
// Accessor Functions for LLD Backend
// ============================================================================

const char** native_linker_get_object_files(NativeLinker* linker, size_t* count) {
    if (count) *count = linker ? linker->object_files.size() : 0;
    return linker && !linker->object_files.empty()
               ? linker->object_files.data()
               : nullptr;
}

const char** native_linker_get_archives(NativeLinker* linker, size_t* count) {
    if (count) *count = linker ? linker->archives.size() : 0;
    return linker && !linker->archives.empty() ? linker->archives.data() : nullptr;
}

const char** native_linker_get_shared_libs(NativeLinker* linker, size_t* count) {
    if (count) *count = linker ? linker->shared_libs.size() : 0;
    return linker && !linker->shared_libs.empty() ? linker->shared_libs.data() : nullptr;
}

const char** native_linker_get_library_paths(NativeLinker* linker, size_t* count) {
    if (count) *count = linker ? linker->library_paths.size() : 0;
    return linker && !linker->library_paths.empty() ? linker->library_paths.data() : nullptr;
}

const char** native_linker_get_rpaths(NativeLinker* linker, size_t* count) {
    if (count) *count = linker ? linker->rpaths.size() : 0;
    return linker && !linker->rpaths.empty() ? linker->rpaths.data() : nullptr;
}

const char* native_linker_get_output_path(NativeLinker* linker) {
    return linker ? linker->output_path : nullptr;
}

const char* native_linker_get_entry_point(NativeLinker* linker) {
    return linker ? linker->entry_symbol : nullptr;
}

bool native_linker_is_shared(NativeLinker* linker) {
    return (linker != nullptr) && linker->is_shared;
}

bool native_linker_is_static(NativeLinker* linker) {
    return (linker != nullptr) && linker->is_static;
}

bool native_linker_is_pie(NativeLinker* linker) {
    return (linker != nullptr) && linker->is_pie;
}

bool native_linker_is_verbose(NativeLinker* linker) {
    return (linker != nullptr) && linker->verbose;
}

bool native_linker_is_strip(NativeLinker* linker) {
    return (linker != nullptr) && linker->strip_symbols;
}

// Phase 5: Advanced Feature Accessors
const char* native_linker_get_linker_script(NativeLinker* linker) {
    return linker ? linker->linker_script : nullptr;
}

const char* native_linker_get_cache_dir(NativeLinker* linker) {
    return linker ? linker->cache_dir : nullptr;
}

const char* native_linker_get_soname(NativeLinker* linker) {
    return linker ? linker->soname : nullptr;
}

const char* native_linker_get_compat_version(NativeLinker* linker) {
    return linker ? linker->compat_version : nullptr;
}

const char* native_linker_get_current_version(NativeLinker* linker) {
    return linker ? linker->current_version : nullptr;
}

const char** native_linker_get_frameworks(NativeLinker* linker, size_t* count) {
    if (count) *count = linker ? linker->frameworks.size() : 0;
    return linker && !linker->frameworks.empty() ? linker->frameworks.data() : nullptr;
}

const char** native_linker_get_framework_paths(NativeLinker* linker, size_t* count) {
    if (count) *count = linker ? linker->framework_paths.size() : 0;
    return linker && !linker->framework_paths.empty() ? linker->framework_paths.data() : nullptr;
}

const char** native_linker_get_architectures(NativeLinker* linker, size_t* count) {
    if (count) *count = linker ? linker->architectures.size() : 0;
    return linker && !linker->architectures.empty() ? linker->architectures.data() : nullptr;
}

LTOMode native_linker_get_lto_mode(NativeLinker* linker) {
    return linker ? linker->lto_mode : LTO_MODE_OFF;
}

DebugInfoLevel native_linker_get_debug_info(NativeLinker* linker) {
    return linker ? linker->debug_info : DEBUG_INFO_FULL;
}

int native_linker_get_dwarf_version(NativeLinker* linker) {
    return linker ? linker->dwarf_version : 4;
}

bool native_linker_is_incremental(NativeLinker* linker) {
    return (linker != nullptr) && linker->incremental;
}

bool native_linker_is_gc_sections(NativeLinker* linker) {
    return (linker != nullptr) && linker->gc_sections;
}

bool native_linker_is_print_gc_stats(NativeLinker* linker) {
    return (linker != nullptr) && linker->print_gc_stats;
}

bool native_linker_is_split_debug(NativeLinker* linker) {
    return (linker != nullptr) && linker->split_debug;
}

bool native_linker_is_stack_protector(NativeLinker* linker) {
    return (linker != nullptr) && linker->stack_protector;
}

bool native_linker_is_relro_full(NativeLinker* linker) {
    return (linker != nullptr) && linker->relro_full;
}

bool native_linker_is_nx_enabled(NativeLinker* linker) {
    return (linker != nullptr) && linker->nx_enabled;
}

bool native_linker_is_fortify(NativeLinker* linker) {
    return (linker != nullptr) && linker->fortify;
}

bool native_linker_is_create_universal(NativeLinker* linker) {
    return (linker != nullptr) && linker->create_universal;
}

// WASM export management
void native_linker_add_wasm_export(NativeLinker* linker, const char* name) {
    if (!linker || !name) return;
    linker->wasm_exports.push_back(vj_heap_strdup(name));
}

const char** native_linker_get_wasm_exports(NativeLinker* linker, size_t* count) {
    if (count) *count = linker ? linker->wasm_exports.size() : 0;
    return linker && !linker->wasm_exports.empty() ? linker->wasm_exports.data() : nullptr;
}

}  // namespace vj::codegen
