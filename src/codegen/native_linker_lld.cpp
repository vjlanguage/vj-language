/**
 * @file native_linker_lld.cpp
 * @brief LLD Linker Integration Implementation
 */

#include <unistd.h>
#include <cstdint>
#include <vector>
#include <sys/types.h>
#include <limits.h>
#include "../utils/vj_alloc.hpp"
#include "vj/linker_lld.hpp"
#include "vj/native_codegen.hpp"
#include "vj/platform.hpp"
#include "vj/native_linker_impl.hpp"
#include "vj/linker_lld_impl.hpp"

#define native_linker_get_platform native_linker_get_platform_impl
#define native_linker_is_shared native_linker_is_shared_impl
#define native_linker_is_pie native_linker_is_pie_impl
#define native_linker_get_output_path native_linker_get_output_path_impl
#define native_linker_get_entry_point native_linker_get_entry_point_impl
#define native_linker_is_static native_linker_is_static_impl
#define native_linker_is_strip native_linker_is_strip_impl
#define native_linker_get_linker_script native_linker_get_linker_script_impl
#define native_linker_get_debug_info native_linker_get_debug_info_impl
#define native_linker_is_relro_full native_linker_is_relro_full_impl
#define native_linker_is_nx_enabled native_linker_is_nx_enabled_impl
#define native_linker_get_soname native_linker_get_soname_impl
#define native_linker_get_compat_version native_linker_get_compat_version_impl
#define native_linker_get_current_version native_linker_get_current_version_impl
#define native_linker_get_library_paths native_linker_get_library_paths_impl
#define native_linker_get_rpaths native_linker_get_rpaths_impl
#define native_linker_get_object_files native_linker_get_object_files_impl
#define native_linker_get_archives native_linker_get_archives_impl
#define native_linker_get_shared_libs native_linker_get_shared_libs_impl
#define native_linker_get_framework_paths native_linker_get_framework_paths_impl
#define native_linker_get_frameworks native_linker_get_frameworks_impl
#define native_linker_is_verbose native_linker_is_verbose_impl

#include <cstdio>
#include <cstdlib>
#include <cerrno>
#include <cstring>
#include <climits>
#include <limits.h>
#ifndef _WIN32
#include <unistd.h>
#include <sys/wait.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#else
#include <windows.h>
#endif
#define lld_config_init lld_config_init_impl
#define lld_detect_type lld_detect_type_impl
#define lld_find_executable lld_find_executable_impl
#define lld_link lld_link_impl
#define lld_parse_errors lld_parse_errors_impl
#define lld_free_errors lld_free_errors_impl
#define lld_type_name lld_type_name_impl
#define lld_is_available lld_is_available_impl

namespace vj::codegen {


// ============================================================================
// LLD Detection and Configuration
// ============================================================================

void lld_config_init(LLDConfig* config, LLDType type) {
    if (!config) return;
    
    memset(config, 0, sizeof(LLDConfig));
    config->type = type;
    config->lld_path = nullptr;  // Will auto-detect
    config->enable_lto = false;
    config->enable_thinlto = false;
    config->gc_sections = false;
    config->print_gc_sections = false;
    config->build_id = true;
    config->print_map = false;
    config->map_file = nullptr;
    config->thread_count = 0;  // Auto
}

LLDType lld_detect_type(const char* target_triple) {
    if (!target_triple) {
        // Detect from current platform
        #if defined(__linux__) || defined(__FreeBSD__) || defined(__OpenBSD__)
        return LLD_TYPE_ELF;
        #elif defined(__APPLE__)
        return LLD_TYPE_MACHO;
        #elif defined(_WIN32)
        return LLD_TYPE_COFF;
        #else
        return LLD_TYPE_ELF;  // Default to ELF
        #endif
    }
    
    // Parse target triple
    if (strstr(target_triple, "linux") || strstr(target_triple, "freebsd") || 
        strstr(target_triple, "openbsd") || strstr(target_triple, "elf")) {
        return LLD_TYPE_ELF;
    }
    if (strstr(target_triple, "darwin") || strstr(target_triple, "macos") ||
        strstr(target_triple, "ios") || strstr(target_triple, "macho")) {
        return LLD_TYPE_MACHO;
    }
    if (strstr(target_triple, "windows") || strstr(target_triple, "win32") ||
        strstr(target_triple, "mingw") || strstr(target_triple, "coff")) {
        return LLD_TYPE_COFF;
    }
    if (strstr(target_triple, "wasm")) {
        return LLD_TYPE_WASM;
    }

    return LLD_TYPE_ELF;  // Default
}

const char* lld_type_name(LLDType type) {
    switch (type) {
        case LLD_TYPE_ELF:   return "ELF (ld.lld)";
        case LLD_TYPE_MACHO: return "Mach-O (ld64.lld)";
        case LLD_TYPE_COFF:  return "COFF (lld-link)";
        case LLD_TYPE_WASM:  return "WASM (wasm-ld)";
        default:             return "Unknown";
    }
}

static bool file_exists(const char* path) {
    #ifdef _WIN32
    DWORD attrib = GetFileAttributesA(path);
    return (attrib != INVALID_FILE_ATTRIBUTES);
    #else
    return access(path, X_OK) == 0;
    #endif
}

static char* lld_bundle_executable_dir() {
#ifdef __APPLE__
    uint32_t size = PATH_MAX;
    char path[PATH_MAX];
    if (_NSGetExecutablePath(path, &size) != 0) return nullptr;
#elif defined(__linux__)
    char path[PATH_MAX];
    ssize_t length = readlink("/proc/self/exe", path, sizeof(path) - 1);
    if (length <= 0 || (size_t)length >= sizeof(path) - 1) return nullptr;
    path[length] = '\0';
#elif defined(_WIN32)
    char path[PATH_MAX];
    DWORD length = GetModuleFileNameA(nullptr, path, sizeof(path));
    if (length == 0 || length >= sizeof(path)) return nullptr;
    path[length] = '\0';
#else
    return nullptr;
#endif
    char* separator = strrchr(path, '/');
#ifdef _WIN32
    char* windows_separator = strrchr(path, '\\');
    if (!separator || (windows_separator && windows_separator > separator)) {
        separator = windows_separator;
    }
#endif
    if (!separator) return nullptr;
    *separator = '\0';
    return vj_heap_strdup(path);
}

static char* lld_find_bundled_executable(LLDType type) {
    const char* name = nullptr;
    switch (type) {
        case LLD_TYPE_ELF: name = "ld.lld"; break;
        case LLD_TYPE_MACHO: name = "ld64.lld"; break;
        case LLD_TYPE_COFF: name = "lld-link"; break;
        case LLD_TYPE_WASM: name = "wasm-ld"; break;
        default: return nullptr;
    }

    char* executable_dir = lld_bundle_executable_dir();
    if (!executable_dir) return nullptr;

    char version_path[PATH_MAX];
    snprintf(version_path, sizeof(version_path), "%s/../VERSION", executable_dir);
    if (access(version_path, R_OK) != 0) {
        vj_heap_free(executable_dir);
        return nullptr;
    }

    char linker_path[PATH_MAX];
    snprintf(linker_path, sizeof(linker_path), "%s/../libexec/vj-linker/bin/%s", executable_dir, name);
    vj_heap_free(executable_dir);
    return file_exists(linker_path) ? vj_heap_strdup(linker_path) : nullptr;
}

static const char* lld_macos_sdk_path() {
    static char discovered_sdk[PATH_MAX] = {};
    const char* configured_sdk = vj_platform_getenv("VJ_MACOS_SDK_ROOT");
    if (configured_sdk && access(configured_sdk, R_OK) == 0) return configured_sdk;
    configured_sdk = vj_platform_getenv("SDKROOT");
    if (configured_sdk && access(configured_sdk, R_OK) == 0) return configured_sdk;

    // Ask Apple's selected developer toolchain first.  The Command Line Tools
    // symlink and the full Xcode installation can point at different SDK
    // generations; choosing a hard-coded path first can feed a newer TAPI
    // schema to the bundled LLVM linker before it has a chance to use the
    // SDK selected by xcrun.  This is especially important for arm64e.x1
    // entries introduced after the LLVM version shipped with VJ.
    if (discovered_sdk[0] == '\0') {
        FILE* fp = popen("/usr/bin/xcrun --sdk macosx --show-sdk-path 2>/dev/null", "r"); // NOLINT(cert-env33-c): fixed system tool and arguments
        if (fp) {
            if (fgets(discovered_sdk, sizeof(discovered_sdk), fp)) {
                size_t const length = strlen(discovered_sdk);
                if (length > 0 && discovered_sdk[length - 1] == '\n') discovered_sdk[length - 1] = '\0';
            }
            pclose(fp);
        }
    }
    if (discovered_sdk[0] && access(discovered_sdk, R_OK) == 0) return discovered_sdk;

    // Keep deterministic fallbacks for clean hosts where xcrun is absent.
    static const char* standard_sdks[] = {
        "/Applications/Xcode.app/Contents/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk",
        "/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk",
    };
    for (const char* sdk : standard_sdks) {
        if (access(sdk, R_OK) == 0) return sdk;
    }
    return nullptr;
}

static const char* lld_bundled_sysroot_path() {
    static char sysroot_path[PATH_MAX] = {};
    if (sysroot_path[0] != '\0') return sysroot_path;

    char* executable_dir = lld_bundle_executable_dir();
    if (!executable_dir) return nullptr;
    char version_path[PATH_MAX];
    snprintf(version_path, sizeof(version_path), "%s/../VERSION", executable_dir);
    if (access(version_path, R_OK) == 0) {
        snprintf(sysroot_path, sizeof(sysroot_path),
                 "%s/../libexec/vj-linker/sysroot", executable_dir);
    }
    vj_heap_free(executable_dir);
    return sysroot_path[0] && access(sysroot_path, R_OK | X_OK) == 0 ? sysroot_path : nullptr;
}

static char* find_in_path(const char* name) {
    const char* path_env = vj_platform_getenv("PATH");
    if (!path_env) return nullptr;
    
    char* path_copy = vj_heap_strdup(path_env);
    char* save_ptr = nullptr;
    char const* dir = strtok_r(path_copy, ":", &save_ptr);

    while (dir) {
        char full_path[1024];
        snprintf(full_path, sizeof(full_path), "%s/%s", dir, name);
        
        if (file_exists(full_path)) {
            vj_heap_free(path_copy);
            return vj_heap_strdup(full_path);
        }
        
        dir = strtok_r(nullptr, ":", &save_ptr);
    }
    
    vj_heap_free(path_copy);
    return nullptr;
}

char* lld_find_executable(LLDType type) {
    char* bundled_path = lld_find_bundled_executable(type);
    if (bundled_path) return bundled_path;

    char* executable_dir = lld_bundle_executable_dir();
    if (executable_dir) {
        char version_path[PATH_MAX];
        snprintf(version_path, sizeof(version_path), "%s/../VERSION", executable_dir);
        vj_heap_free(executable_dir);
        if (access(version_path, R_OK) == 0) return nullptr;
    }

    // NOLINTNEXTLINE(misc-const-correctness): linker path slots are populated below.
    const char* names[] = {nullptr, nullptr, nullptr};
    // NOLINTNEXTLINE(misc-const-correctness): fallback path slots are populated below.
    const char* fallback_paths[] = {nullptr, nullptr, nullptr};

    switch (type) {
        case LLD_TYPE_ELF:
            names[0] = "ld.lld";
            names[1] = "lld";
            fallback_paths[0] = "/opt/homebrew/opt/llvm/bin/ld.lld";
            fallback_paths[1] = "/opt/homebrew/opt/llvm@18/bin/ld.lld";
            fallback_paths[2] = "/usr/local/opt/llvm/bin/ld.lld";
            break;
        case LLD_TYPE_MACHO:
            names[0] = "ld64.lld";
            names[1] = "ld.lld";
            fallback_paths[0] = "/opt/homebrew/opt/llvm/bin/ld64.lld";
            fallback_paths[1] = "/opt/homebrew/opt/llvm@18/bin/ld64.lld";
            fallback_paths[2] = "/usr/local/opt/llvm/bin/ld64.lld";
            break;
        case LLD_TYPE_COFF:
            names[0] = "lld-link";
            names[1] = "lld-link.exe";
            fallback_paths[0] = "/usr/local/bin/lld-link";
            break;
        case LLD_TYPE_WASM:
            names[0] = "wasm-ld";
            fallback_paths[0] = "/usr/local/bin/wasm-ld";
            break;
    }
    
    // Try names in PATH
    for (int i = 0; i < 3 && names[i]; i++) {
        char* path = find_in_path(names[i]);
        if (path) return path;
    }
    
    // Try fallback paths
    for (int i = 0; i < 3 && fallback_paths[i]; i++) {
        if (file_exists(fallback_paths[i])) {
            return vj_heap_strdup(fallback_paths[i]);
        }
    }
    
    return nullptr;
}

bool lld_is_available(LLDType type) {
    char* path = lld_find_executable(type);
    if (path) {
        vj_heap_free(path);
        return true;
    }
    return false;
}

// ============================================================================
// Command Building Helpers
// ============================================================================

struct ArgArray {
    std::vector<const char*> args;
};

static void arg_array_init(ArgArray* arr) {
    arr->args.reserve(32);
}

static void arg_array_add(ArgArray* arr, const char* arg) {
    arr->args.push_back(vj_heap_strdup(arg));
}

static void arg_array_free(ArgArray* arr) {
    for (const char* arg : arr->args) {
        vj_heap_free(const_cast<char*>(arg));
    }
    arr->args.clear();
}

// Forward declaration

extern NativePlatform native_linker_get_platform(NativeLinker* linker);

// ============================================================================
// ELF Linking (ld.lld)
// ============================================================================

static bool build_elf_command(NativeLinker* linker, const LLDConfig* config, // NOLINT(readability-function-size): complete ELF linker command construction is platform-specific and intentionally linear.
                               const char* lld_path, ArgArray* args) {
    arg_array_add(args, lld_path);

    const char* bundled_sysroot = lld_bundled_sysroot_path();
    if (bundled_sysroot && !native_linker_is_shared(linker)) {
        char library_path[PATH_MAX];
        snprintf(library_path, sizeof(library_path), "%s/lib", bundled_sysroot);
        arg_array_add(args, "-L");
        arg_array_add(args, library_path);

        const bool pie = native_linker_is_pie(linker);
        const char* startup_objects[] = {
            pie ? "Scrt1.o" : "crt1.o",
            "crti.o",
            pie ? "crtbeginS.o" : "crtbegin.o",
        };
        for (const char* object : startup_objects) {
            char object_path[PATH_MAX];
            snprintf(object_path, sizeof(object_path), "%s/lib/%s", bundled_sysroot, object);
            arg_array_add(args, object_path);
        }
    }
    
    // Output file
    const char* output = native_linker_get_output_path(linker);
    if (output) {
        arg_array_add(args, "-o");
        arg_array_add(args, output);
    }
    
    // Entry point
    const char* entry = native_linker_get_entry_point(linker);
    if (entry) {
        char entry_arg[256];
        snprintf(entry_arg, sizeof(entry_arg), "--entry=%s", entry);
        arg_array_add(args, entry_arg);
    }
    
    // Shared library
    if (native_linker_is_shared(linker)) {
        arg_array_add(args, "-shared");
    }

    // Native runtime dispatch resolves VJ function ABI metadata through
    // dlsym(RTLD_DEFAULT, ...). Keep the generated metadata visible from the
    // executable's dynamic symbol table so task/interface calls can recover
    // typed return categories at runtime.
    if (!native_linker_is_shared(linker)) {
        arg_array_add(args, "--export-dynamic");
    }
    
    // PIE (Position Independent Executable)
    if (native_linker_is_pie(linker)) {
        arg_array_add(args, "-pie");
    }
    
    // Static linking
    if (native_linker_is_static(linker)) {
        arg_array_add(args, "-static");
    }
    
    // Strip symbols
    if (native_linker_is_strip(linker)) {
        arg_array_add(args, "--strip-all");
    }
    
    // Build ID
    if (config->build_id) {
        arg_array_add(args, "--build-id");
    }
    
    // Garbage collection
    if (config->gc_sections) {
        arg_array_add(args, "--gc-sections");
        if (config->print_gc_sections) {
            arg_array_add(args, "--print-gc-sections");
        }
    }
    
    // Link map
    if (config->print_map && config->map_file) {
        char map_arg[512];
        snprintf(map_arg, sizeof(map_arg), "-Map=%s", config->map_file);
        arg_array_add(args, map_arg);
    }
    
    // Threading
    if (config->thread_count > 0) {
        char thread_arg[64];
        snprintf(thread_arg, sizeof(thread_arg), "--threads=%d", config->thread_count);
        arg_array_add(args, thread_arg);
    }
    
    // LTO
    if (config->enable_lto) {
        arg_array_add(args, "--lto-O2");
    } else if (config->enable_thinlto) {
        arg_array_add(args, "--thinlto-cache-dir=.thinlto-cache");
    }
    
    // Phase 5: Advanced Features for ELF
    
    // 5.3: Custom linker script
    const char* linker_script = native_linker_get_linker_script(linker);
    if (linker_script) {
        char script_arg[512];
        snprintf(script_arg, sizeof(script_arg), "-T%s", linker_script);
        arg_array_add(args, script_arg);
    }
    
    // 5.5: Debug info handling
    DebugInfoLevel const debug_level = native_linker_get_debug_info(linker);
    if (debug_level == DEBUG_INFO_NONE) {
        arg_array_add(args, "--strip-debug");
    } else if (debug_level == DEBUG_INFO_FULL) {
        // LLD preserves the DWARF sections emitted by the compiler. The
        // --gdwarf-* option belongs to compiler drivers, not ELF linkers.
    }
    
    // 5.6: Security features
    if (native_linker_is_relro_full(linker)) {
        arg_array_add(args, "-z");
        arg_array_add(args, "relro");
        arg_array_add(args, "-z");
        arg_array_add(args, "now");  // Full RELRO (bind now)
    }
    
    if (native_linker_is_nx_enabled(linker)) {
        arg_array_add(args, "-z");
        arg_array_add(args, "noexecstack");  // NX bit
    }
    
    // 5.7: Library versioning (soname for shared libraries)
    const char* soname = native_linker_get_soname(linker);
    if (soname && native_linker_is_shared(linker)) {
        char soname_arg[256];
        snprintf(soname_arg, sizeof(soname_arg), "-soname=%s", soname);
        arg_array_add(args, soname_arg);
    }
    
    // Dynamic linker (for non-static builds)
    if (!native_linker_is_static(linker)) {
        #ifdef __linux__
        NativePlatform platform = native_linker_get_platform(linker);
        bool is_aarch64 = platform == NATIVE_PLATFORM_LINUX_ARM64;
#if defined(__aarch64__)
        is_aarch64 = is_aarch64 || platform == NATIVE_PLATFORM_HOST;
#endif
#if defined(VJ_NATIVE_LINUX_MUSL)
        arg_array_add(args, is_aarch64
            ? "--dynamic-linker=/lib/ld-musl-aarch64.so.1"
            : "--dynamic-linker=/lib/ld-musl-x86_64.so.1");
#else
        arg_array_add(args, is_aarch64
            ? "--dynamic-linker=/lib/ld-linux-aarch64.so.1"
            : "--dynamic-linker=/lib64/ld-linux-x86-64.so.2");
#endif
        #endif
    }
    
    // Library paths (-L)
    size_t lib_path_count = 0;
    const char* const* lib_paths = native_linker_get_library_paths(linker, &lib_path_count);
    for (size_t i = 0; i < lib_path_count; i++) {
        char lib_path_arg[512];
        snprintf(lib_path_arg, sizeof(lib_path_arg), "-L%s", lib_paths[i]);
        arg_array_add(args, lib_path_arg);
    }
    
    // RPATH
    size_t rpath_count = 0;
    const char* const* rpaths = native_linker_get_rpaths(linker, &rpath_count);
    for (size_t i = 0; i < rpath_count; i++) {
        char rpath_arg[512];
        snprintf(rpath_arg, sizeof(rpath_arg), "-rpath=%s", rpaths[i]);
        arg_array_add(args, rpath_arg);
    }
    
    // Object files
    size_t obj_count = 0;
    const char* const* objects = native_linker_get_object_files(linker, &obj_count);
    for (size_t i = 0; i < obj_count; i++) {
        arg_array_add(args, objects[i]);
    }
    
    // Archives (.a files)
    size_t archive_count = 0;
    const char* const* archives = native_linker_get_archives(linker, &archive_count);
    for (size_t i = 0; i < archive_count; i++) {
        arg_array_add(args, archives[i]);
    }

    if (bundled_sysroot) {
        const char* bundled_vj_archives[] = {
            "libsodium.a",
            "libcmark-gfm-extensions.a",
            "libcmark-gfm.a",
            "libzstd.a",
        };
        for (const char* archive : bundled_vj_archives) {
            char archive_path[PATH_MAX];
            snprintf(archive_path, sizeof(archive_path), "%s/lib/%s", bundled_sysroot, archive);
            arg_array_add(args, archive_path);
        }
    }
    
    // Shared libraries. Portable Linux builds resolve VJ-owned link inputs
    // directly from the bundled sysroot rather than the user's development
    // machine. The resulting executable still uses the baseline system ABI.
    size_t shared_count = 0;
    const char* const* shared_libs = native_linker_get_shared_libs(linker, &shared_count);
    for (size_t i = 0; i < shared_count; i++) {
        if (bundled_sysroot) {
            const char* extension =
                (strcmp(shared_libs[i], "c++") == 0 || strcmp(shared_libs[i], "stdc++") == 0)
                    ? ".a"
                    : ".so";
            char library_path[PATH_MAX];
            snprintf(library_path, sizeof(library_path), "%s/lib/lib%s%s",
                     bundled_sysroot, shared_libs[i], extension);
            arg_array_add(args, library_path);
            continue;
        }
        char lib_arg[256];
        snprintf(lib_arg, sizeof(lib_arg), "-l%s", shared_libs[i]);
        arg_array_add(args, lib_arg);
    }

    if (bundled_sysroot && !native_linker_is_shared(linker)) {
        const char* compiler_runtime_archives[] = {
            "libc++abi.a",
            "libunwind.a",
            "libgcc.a",
            "libgcc_eh.a",
#if !defined(VJ_NATIVE_LINUX_MUSL)
            "libc_nonshared.a",
#endif
        };
        for (const char* archive : compiler_runtime_archives) {
            char archive_path[PATH_MAX];
            snprintf(archive_path, sizeof(archive_path), "%s/lib/%s", bundled_sysroot, archive);
            arg_array_add(args, archive_path);
        }

        const char* end_objects[] = {
            native_linker_is_pie(linker) ? "crtendS.o" : "crtend.o",
            "crtn.o",
        };
        for (const char* object : end_objects) {
            char object_path[PATH_MAX];
            snprintf(object_path, sizeof(object_path), "%s/lib/%s", bundled_sysroot, object);
            arg_array_add(args, object_path);
        }
    }
    
    return true;
}

// ============================================================================
// Mach-O Linking (ld64.lld)
// ============================================================================

static bool build_macho_command(NativeLinker* linker, const LLDConfig* config, // NOLINT(readability-function-size): complete Mach-O linker command construction is platform-specific and intentionally linear.
                                 const char* lld_path, ArgArray* args) {
    arg_array_add(args, lld_path);
    arg_array_add(args, "-flavor");
    arg_array_add(args, "darwin");

    // Architecture - required by ld64.lld
    NativePlatform const plat = native_linker_get_platform(linker);
    if (plat == NATIVE_PLATFORM_MACOS_ARM64) { // NOLINT(bugprone-branch-clone): runtime and host architecture paths are distinct
        arg_array_add(args, "-arch");
        arg_array_add(args, "arm64");
    } else if (plat == NATIVE_PLATFORM_MACOS_X64) {
        arg_array_add(args, "-arch");
        arg_array_add(args, "x86_64");
    } else {
        // HOST: detect from compiler
#ifdef __aarch64__
        arg_array_add(args, "-arch");
        arg_array_add(args, "arm64");
#elif defined(__x86_64__)
        arg_array_add(args, "-arch");
        arg_array_add(args, "x86_64");
#endif
    }

    // Output file
    const char* output = native_linker_get_output_path(linker);
    if (output) {
        arg_array_add(args, "-o");
        arg_array_add(args, output);
    }
    
    // Entry point
    const char* entry = native_linker_get_entry_point(linker);
    if (entry) {
        arg_array_add(args, "-e");
        arg_array_add(args, entry);
    }
    
    // Shared library (dylib)
    if (native_linker_is_shared(linker)) {
        arg_array_add(args, "-dylib");
    }

    // Native runtime dispatch resolves generated VJ ABI metadata through
    // dlsym(RTLD_DEFAULT, ...). Export it from executable targets so typed
    // task and interface results can be boxed after relocation.
    if (!native_linker_is_shared(linker)) {
        arg_array_add(args, "-export_dynamic");
    }
    
    // PIE
    if (native_linker_is_pie(linker)) {
        arg_array_add(args, "-pie");
    }
    
    // Strip symbols
    if (native_linker_is_strip(linker)) {
        arg_array_add(args, "-dead_strip");
        arg_array_add(args, "-x");
    }
    
    // Garbage collection (dead stripping on macOS)
    if (config->gc_sections) {
        arg_array_add(args, "-dead_strip");
    }
    
    // Link map
    if (config->print_map && config->map_file) {
        arg_array_add(args, "-map");
        arg_array_add(args, config->map_file);
    }
    
    // Phase 5: Advanced Features for Mach-O
    
    // 5.5: Debug info handling
    DebugInfoLevel const debug_level = native_linker_get_debug_info(linker);
    if (debug_level == DEBUG_INFO_NONE) {
        arg_array_add(args, "-S");  // Strip debug symbols
    }
    // Split debug info (.dSYM) is handled post-link with dsymutil
    
    // 5.7: Library versioning (macOS dylib versions)
    const char* compat_ver = native_linker_get_compat_version(linker);
    const char* current_ver = native_linker_get_current_version(linker);
    if (compat_ver && native_linker_is_shared(linker)) {
        arg_array_add(args, "-compatibility_version");
        arg_array_add(args, compat_ver);
    }
    if (current_ver && native_linker_is_shared(linker)) {
        arg_array_add(args, "-current_version");
        arg_array_add(args, current_ver);
    }
    
    // 5.8: Framework support
    size_t framework_path_count = 0;
    const char* const* framework_paths =
        native_linker_get_framework_paths(linker, &framework_path_count);
    for (size_t i = 0; i < framework_path_count; i++) {
        arg_array_add(args, "-F");
        arg_array_add(args, framework_paths[i]);
    }
    
    size_t framework_count = 0;
    const char* const* frameworks = native_linker_get_frameworks(linker, &framework_count);
    for (size_t i = 0; i < framework_count; i++) {
        arg_array_add(args, "-framework");
        arg_array_add(args, frameworks[i]);
    }
    
    // macOS SDK and platform
    // arm64 requires macOS 11.0+; x86_64 supports 10.15+
    bool const is_arm64 = (plat == NATIVE_PLATFORM_MACOS_ARM64)
#ifdef __aarch64__
                          || (plat == NATIVE_PLATFORM_HOST)
#endif
        ;
    const char* macos_min_ver = is_arm64 ? "11.0.0" : "10.15.0";
    arg_array_add(args, "-platform_version");
    arg_array_add(args, "macos");
    arg_array_add(args, macos_min_ver);
    arg_array_add(args, macos_min_ver);
    
    // Library paths
    size_t lib_path_count = 0;
    const char* const* lib_paths = native_linker_get_library_paths(linker, &lib_path_count);
    for (size_t i = 0; i < lib_path_count; i++) {
        arg_array_add(args, "-L");
        arg_array_add(args, lib_paths[i]);
    }
    
    // RPATH
    size_t rpath_count = 0;
    const char* const* rpaths = native_linker_get_rpaths(linker, &rpath_count);
    for (size_t i = 0; i < rpath_count; i++) {
        arg_array_add(args, "-rpath");
        arg_array_add(args, rpaths[i]);
    }
    
    // Object files
    size_t obj_count = 0;
    const char* const* objects = native_linker_get_object_files(linker, &obj_count);
    for (size_t i = 0; i < obj_count; i++) {
        arg_array_add(args, objects[i]);
    }
    
    // Archives
    size_t archive_count = 0;
    const char* const* archives = native_linker_get_archives(linker, &archive_count);
    for (size_t i = 0; i < archive_count; i++) {
        arg_array_add(args, archives[i]);
    }

    // The native-link archive references these VJ-owned static dependencies.
    // Formal bundles resolve them from the private linker sysroot, never a
    // package manager or global developer installation on the host.
    const char* bundled_sysroot = lld_bundled_sysroot_path();
    if (bundled_sysroot) {
        const char* bundled_vj_archives[] = {
            "libsodium.a",
            "libcmark-gfm-extensions.a",
            "libcmark-gfm.a",
            "libzstd.a",
        };
        for (const char* archive : bundled_vj_archives) {
            char archive_path[PATH_MAX];
            snprintf(archive_path, sizeof(archive_path), "%s/lib/%s", bundled_sysroot, archive);
            arg_array_add(args, archive_path);
        }
    }

    // Shared libraries (ld64.lld expects -lname as a single argument)
    size_t shared_count = 0;
    const char* const* shared_libs = native_linker_get_shared_libs(linker, &shared_count);
    for (size_t i = 0; i < shared_count; i++) {
        char lib_arg[64];
        snprintf(lib_arg, sizeof(lib_arg), "-l%s", shared_libs[i]);
        arg_array_add(args, lib_arg);
    }
    
    // macOS SDK root is the only external native-link input accepted by a
    // portable VJ release. Resolve it without PATH so clean environments work.
    if (const char* sdk = lld_macos_sdk_path()) {
        arg_array_add(args, "-syslibroot");
        arg_array_add(args, sdk);
        // ld64.lld does not consistently derive the SDK library search path
        // from -syslibroot when invoked directly (unlike Apple's ld64
        // driver). Keep the platform link contract explicit so libc++,
        // libSystem, and the SDK's ABI stubs resolve for standalone images.
        char sdk_lib[PATH_MAX];
        snprintf(sdk_lib, sizeof(sdk_lib), "%s/usr/lib", sdk);
        arg_array_add(args, "-L");
        arg_array_add(args, sdk_lib);
    }

    // System libraries (required on macOS)
    arg_array_add(args, "-lSystem");
    
    return true;
}

// ============================================================================
// WASM Linking (wasm-ld)
// ============================================================================

static bool build_wasm_command(NativeLinker* linker, const LLDConfig* config,
                                const char* lld_path, ArgArray* args) {
    arg_array_add(args, lld_path);

    // Output file
    const char* output = native_linker_get_output_path(linker);
    if (output) {
        arg_array_add(args, "-o");
        arg_array_add(args, output);
    }

    // No entry point — we export individual functions
    // Use --no-entry so wasm-ld doesn't require a _start symbol
    arg_array_add(args, "--no-entry");

    // Allow undefined symbols that the host environment provides
    arg_array_add(args, "--allow-undefined");

    // WASM exports: prefer explicit --export=<name> over --export-dynamic.
    // Explicit exports + --gc-sections strips unreachable functions (e.g. main)
    // which avoids the i64/i32 type mismatch bug in WASM codegen.
    size_t wasm_export_count = 0;
    const char* const* wasm_exports = native_linker_get_wasm_exports(linker, &wasm_export_count);
    if (wasm_export_count > 0) {
        for (size_t i = 0; i < wasm_export_count; i++) {
            char export_arg[256];
            snprintf(export_arg, sizeof(export_arg), "--export=%s", wasm_exports[i]);
            arg_array_add(args, export_arg);
        }
    } else {
        // Fall back: export everything (may include broken main)
        arg_array_add(args, "--export-dynamic");
    }

    // Strip debug info if requested
    if (native_linker_is_strip(linker)) {
        arg_array_add(args, "--strip-all");
    }

    // Garbage collection — remove unused sections to reduce .wasm size
    // Always enable for WASM to strip unreachable functions (e.g. main)
    arg_array_add(args, "--gc-sections");
    if (config->gc_sections && config->print_gc_sections) {
        arg_array_add(args, "--print-gc-sections");
    }

    // LTO
    if (config->enable_lto) {
        arg_array_add(args, "--lto-O2");
    }

    // Link map
    if (config->print_map && config->map_file) {
        char map_arg[512];
        snprintf(map_arg, sizeof(map_arg), "-Map=%s", config->map_file);
        arg_array_add(args, map_arg);
    }

    // Threading (wasm-ld supports --threads)
    if (config->thread_count > 0) {
        char thread_arg[64];
        snprintf(thread_arg, sizeof(thread_arg), "--threads=%d", config->thread_count);
        arg_array_add(args, thread_arg);
    }

    // Library paths (-L)
    size_t lib_path_count = 0;
    const char* const* lib_paths = native_linker_get_library_paths(linker, &lib_path_count);
    for (size_t i = 0; i < lib_path_count; i++) {
        char lib_path_arg[512];
        snprintf(lib_path_arg, sizeof(lib_path_arg), "-L%s", lib_paths[i]);
        arg_array_add(args, lib_path_arg);
    }

    // Object files
    size_t obj_count = 0;
    const char* const* objects = native_linker_get_object_files(linker, &obj_count);
    for (size_t i = 0; i < obj_count; i++) {
        arg_array_add(args, objects[i]);
    }

    // Archives (.a files)
    size_t archive_count = 0;
    const char* const* archives = native_linker_get_archives(linker, &archive_count);
    for (size_t i = 0; i < archive_count; i++) {
        arg_array_add(args, archives[i]);
    }

    return true;
}

// ============================================================================
// COFF Linking (lld-link)
// ============================================================================

static bool build_coff_command(NativeLinker* linker, const LLDConfig* config,
                                const char* lld_path, ArgArray* args) {
    arg_array_add(args, lld_path);
    
    // Output file
    const char* output = native_linker_get_output_path(linker);
    if (output) {
        char out_arg[512];
        snprintf(out_arg, sizeof(out_arg), "/OUT:%s", output);
        arg_array_add(args, out_arg);
    }
    
    // Entry point
    const char* entry = native_linker_get_entry_point(linker);
    if (entry) {
        char entry_arg[256];
        snprintf(entry_arg, sizeof(entry_arg), "/ENTRY:%s", entry);
        arg_array_add(args, entry_arg);
    }
    
    // DLL
    if (native_linker_is_shared(linker)) {
        arg_array_add(args, "/DLL");
    }
    
    // Strip debug info
    if (native_linker_is_strip(linker)) {
        arg_array_add(args, "/DEBUG:NONE");
    }
    
    // Garbage collection
    if (config->gc_sections) {
        arg_array_add(args, "/OPT:REF");
        arg_array_add(args, "/OPT:ICF");
    }
    
    // Link map
    if (config->print_map && config->map_file) {
        char map_arg[512];
        snprintf(map_arg, sizeof(map_arg), "/MAP:%s", config->map_file);
        arg_array_add(args, map_arg);
    }
    
    // Phase 5: Advanced Features for COFF/PE
    
    // 5.5: Debug info handling
    DebugInfoLevel const debug_level = native_linker_get_debug_info(linker);
    if (debug_level == DEBUG_INFO_FULL) {
        arg_array_add(args, "/DEBUG:FULL");
    } else if (debug_level == DEBUG_INFO_NONE) {
        arg_array_add(args, "/DEBUG:NONE");
    }
    // PDB generation is automatic with /DEBUG:FULL
    
    // 5.6: Security features (DEP/NX on Windows)
    if (native_linker_is_nx_enabled(linker)) {
        arg_array_add(args, "/NXCOMPAT");  // Data Execution Prevention
    }
    
    // ASLR (PIE equivalent on Windows)
    if (native_linker_is_pie(linker)) {
        arg_array_add(args, "/DYNAMICBASE");  // ASLR
        arg_array_add(args, "/HIGHENTROPYVA");  // 64-bit ASLR
    }
    
    // Library paths
    size_t lib_path_count = 0;
    const char* const* lib_paths = native_linker_get_library_paths(linker, &lib_path_count);
    for (size_t i = 0; i < lib_path_count; i++) {
        char lib_path_arg[512];
        snprintf(lib_path_arg, sizeof(lib_path_arg), "/LIBPATH:%s", lib_paths[i]);
        arg_array_add(args, lib_path_arg);
    }
    
    // Object files
    size_t obj_count = 0;
    const char* const* objects = native_linker_get_object_files(linker, &obj_count);
    for (size_t i = 0; i < obj_count; i++) {
        arg_array_add(args, objects[i]);
    }
    
    // Archives (.lib files)
    size_t archive_count = 0;
    const char* const* archives = native_linker_get_archives(linker, &archive_count);
    for (size_t i = 0; i < archive_count; i++) {
        arg_array_add(args, archives[i]);
    }
    
    // Import libraries
    size_t shared_count = 0;
    const char* const* shared_libs = native_linker_get_shared_libs(linker, &shared_count);
    for (size_t i = 0; i < shared_count; i++) {
        char lib_arg[256];
        snprintf(lib_arg, sizeof(lib_arg), "%s.lib", shared_libs[i]);
        arg_array_add(args, lib_arg);
    }
    
    return true;
}

// ============================================================================
// Process Execution
// ============================================================================

static bool execute_lld(ArgArray* args, char** stdout_out, char** stderr_out) {
#ifdef _WIN32
    /* Build a quoted command line from the arg array. */
    char cmd[32768];
    size_t pos = 0;
        for (size_t i = 0; i < args->args.size() && pos < sizeof(cmd) - 4; i++) {
        if (i > 0) cmd[pos++] = ' ';
        cmd[pos++] = '"';
        for (const char* p = args->args[i]; *p && pos < sizeof(cmd) - 4; p++) {
            if (*p == '"') cmd[pos++] = '\\';
            cmd[pos++] = *p;
        }
        cmd[pos++] = '"';
    }
    cmd[pos] = '\0';

    SECURITY_ATTRIBUTES sa;
    memset(&sa, 0, sizeof(sa));
    sa.nLength              = sizeof(SECURITY_ATTRIBUTES);
    sa.bInheritHandle       = TRUE;

    HANDLE hStdoutRd, hStdoutWr, hStderrRd, hStderrWr;
    if (!CreatePipe(&hStdoutRd, &hStdoutWr, &sa, 0)) return false;
    SetHandleInformation(hStdoutRd, HANDLE_FLAG_INHERIT, 0);
    if (!CreatePipe(&hStderrRd, &hStderrWr, &sa, 0)) {
        CloseHandle(hStdoutRd); CloseHandle(hStdoutWr); return false;
    }
    SetHandleInformation(hStderrRd, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOA si;
    memset(&si, 0, sizeof(si));
    si.cb          = sizeof(si);
    si.dwFlags     = STARTF_USESTDHANDLES;
    si.hStdOutput  = hStdoutWr;
    si.hStdError   = hStderrWr;
    si.hStdInput   = INVALID_HANDLE_VALUE;

    PROCESS_INFORMATION pi;
    memset(&pi, 0, sizeof(pi));

    BOOL ok = CreateProcessA(nullptr, cmd, nullptr, nullptr, TRUE,
                             CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(hStdoutWr);
    CloseHandle(hStderrWr);
    if (!ok) {
        CloseHandle(hStdoutRd); CloseHandle(hStderrRd);
        return false;
    }

    char stdout_buf[8192] = {};
    char stderr_buf[8192] = {};
    DWORD stdout_len = 0, stderr_len = 0;
    ReadFile(hStdoutRd, stdout_buf, sizeof(stdout_buf) - 1, &stdout_len, nullptr);
    ReadFile(hStderrRd, stderr_buf, sizeof(stderr_buf) - 1, &stderr_len, nullptr);
    CloseHandle(hStdoutRd);
    CloseHandle(hStderrRd);

    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD exit_code = 0;
    GetExitCodeProcess(pi.hProcess, &exit_code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    if (stdout_out && stdout_len > 0) {
        stdout_buf[stdout_len] = '\0';
        *stdout_out = vj_heap_strdup(stdout_buf);
    }
    if (stderr_out && stderr_len > 0) {
        stderr_buf[stderr_len] = '\0';
        *stderr_out = vj_heap_strdup(stderr_buf);
    }

    return exit_code == 0;
#else
    /*
     * Capture both streams through one pipe.  Reading stdout and stderr
     * sequentially can deadlock when LLD fills stderr, and the old fixed
     * 8 KiB read silently discarded the actual linker error after warning
     * floods.  LLD diagnostics are textual and stream ordering is more
     * valuable here than keeping the two channels separate.
     */
    int output_pipe[2];
    if (pipe(output_pipe) != 0) {
        return false;
    }

    pid_t const pid = fork();
    if (pid < 0) {
        close(output_pipe[0]);
        close(output_pipe[1]);
        return false;
    }

    if (pid == 0) {
        /* Child process */
        close(output_pipe[0]);
        dup2(output_pipe[1], STDOUT_FILENO);
        dup2(output_pipe[1], STDERR_FILENO);
        close(output_pipe[1]);

        char** argv = (char**)vj_heap_alloc((args->args.size() + 1) * sizeof(char*));
        for (size_t i = 0; i < args->args.size(); i++) {
            argv[i] = const_cast<char*>(args->args[i]);
        }
        argv[args->args.size()] = nullptr;

        execvp(argv[0], argv);
        _exit(127);
    }

    /* Parent process */
    close(output_pipe[1]);

    size_t output_capacity = 8192;
    size_t output_length = 0;
    char* output = (char*)vj_heap_alloc(output_capacity);
    if (output) {
        char buffer[4096];
        for (;;) {
            ssize_t const read_length = read(output_pipe[0], buffer, sizeof(buffer));
            if (read_length <= 0) break;
            size_t const required = output_length + (size_t)read_length + 1;
            if (required > output_capacity) {
                size_t next_capacity = output_capacity;
                while (next_capacity < required) next_capacity *= 2;
                char* expanded = (char*)vj_heap_realloc(output, next_capacity);
                if (!expanded) {
                    vj_heap_free(output);
                    output = nullptr;
                    while (read(output_pipe[0], buffer, sizeof(buffer)) > 0) {
                    }
                    break;
                }
                output = expanded;
                output_capacity = next_capacity;
            }
            memcpy(output + output_length, buffer, (size_t)read_length);
            output_length += (size_t)read_length;
        }
        if (output) output[output_length] = '\0';
    }
    close(output_pipe[0]);

    int status;
    waitpid(pid, &status, 0);

    if (output && output_length > 0) {
        if (stderr_out) {
            *stderr_out = output;
            output = nullptr;
        } else if (stdout_out) {
            *stdout_out = output;
            output = nullptr;
        }
    }
    vj_heap_free(output);

    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
}

// ============================================================================
// Main LLD Link Function
// ============================================================================

bool lld_link(NativeLinker* linker, const LLDConfig* config, char** error) {
    if (!linker || !config) {
        if (error) *error = vj_heap_strdup("Invalid arguments");
        return false;
    }
    
    // Find LLD executable
    char* lld_path = config->lld_path ? vj_heap_strdup(config->lld_path) :lld_find_executable(config->type);
    if (!lld_path) {
        if (error) {
            char msg[256];
            snprintf(msg, sizeof(msg), "LLD not found: %s", lld_type_name(config->type));
            *error = vj_heap_strdup(msg);
        }
        return false;
    }
    
    // Build command arguments
    ArgArray args;
    arg_array_init(&args);
    
    bool build_ok = false;
    switch (config->type) {
        case LLD_TYPE_ELF:
            build_ok = build_elf_command(linker, config, lld_path, &args);
            break;
        case LLD_TYPE_MACHO:
            build_ok = build_macho_command(linker, config, lld_path, &args);
            break;
        case LLD_TYPE_COFF:
            build_ok = build_coff_command(linker, config, lld_path, &args);
            break;
        case LLD_TYPE_WASM:
            build_ok = build_wasm_command(linker, config, lld_path, &args);
            break;
    }
    
    if (!build_ok) {
        if (error) *error = vj_heap_strdup("Failed to build LLD command");
        vj_heap_free(lld_path);
        arg_array_free(&args);
        return false;
    }
    
    // Print command if verbose
    if (native_linker_is_verbose(linker)) {
        printf("[LLD] Linking with %s\n", lld_type_name(config->type));
        printf("[LLD] Command:");
        for (size_t i = 0; i < args.args.size(); i++) {
            printf(" %s", args.args[i]);
        }
        printf("\n");
    }
    
    // Execute LLD
    char* stdout_output = nullptr;
    char* stderr_output = nullptr;
    bool const success = execute_lld(&args, &stdout_output, &stderr_output);

    // Handle output
    if (native_linker_is_verbose(linker)) {
        if (stdout_output && strlen(stdout_output) > 0) {
            printf("[LLD stdout] %s\n", stdout_output);
        }
        if (stderr_output && strlen(stderr_output) > 0) {
            printf("[LLD stderr] %s\n", stderr_output);
        }
    }
    
    if (!success && error) {
        if (stderr_output && strlen(stderr_output) > 0) {
            *error = vj_heap_strdup(stderr_output);
        } else {
            *error = vj_heap_strdup("LLD linking failed");
        }
    }
    
    // Cleanup
    vj_heap_free(lld_path);
    vj_heap_free(stdout_output);
    vj_heap_free(stderr_output);
    arg_array_free(&args);
    
    return success;
}

// ============================================================================
// Error Parsing
// ============================================================================

/* ---------------------------------------------------------------------------
 * lld_parse_errors — parse LLD/wasm-ld/ld64.lld diagnostic output into a
 * structured array of LLDError entries.
 *
 * LLD flavours all emit diagnostics in one of these forms:
 *
 *   <flavor>: error:   <message>
 *   <flavor>: warning: <message>
 *
 * A "referenced by" continuation looks like:
 *   >>> referenced by <file>(<symbol>)
 *   >>> referenced by <file>:<line>
 *
 * Undefined-symbol errors carry the symbol name inline:
 *   ld.lld: error: undefined symbol: <sym>
 *
 * Errors mentioning a specific file:
 *   ld.lld: error: cannot open <path>: ...
 *   ld64.lld: error: <path>: No such file
 *
 * We allocate a dynamic array and fill one LLDError per "error:" line.
 * The last "referenced by" source file/line for each error is stored in
 * the .file / .line fields.  Continuation lines for the same error are
 * appended to the .message with a newline separator.
 * --------------------------------------------------------------------------- */
bool lld_parse_errors(const char* stderr_output, LLDError** errors, size_t* error_count) { // NOLINT(readability-function-size): linker diagnostics are parsed in one stateful pass with ownership cleanup.
    if (!stderr_output || !errors || !error_count) return false;

    /* Work on a mutable copy so we can strtok / mutate safely. */
    char* buf = vj_heap_strdup(stderr_output);
    if (!buf) return false;

    size_t cap  = 8;
    size_t cnt  = 0;
    LLDError* arr = (LLDError*)vj_heap_alloc(cap * sizeof(LLDError));
    if (!arr) { vj_heap_free(buf); return false; }

    /* -----------------------------------------------------------------------
     * Helper: grow the array if needed.
     * ----------------------------------------------------------------------- */
#define ENSURE_CAP() do { \
        if (cnt >= cap) { \
            cap *= 2; \
            LLDError* tmp = (LLDError*)vj_heap_realloc(arr, cap * sizeof(LLDError)); \
            if (!tmp) { goto oom; } \
            arr = tmp; \
        } \
    } while (0)

    /* -----------------------------------------------------------------------
     * Walk the output line by line.
     * ----------------------------------------------------------------------- */
    char* saveptr = nullptr;
    char* line    = strtok_r(buf, "\n", &saveptr);

    while (line) {
        /* Skip leading whitespace / blank lines. */
        while (*line == ' ' || *line == '\t') line++;
        if (*line == '\0') { line = strtok_r(nullptr, "\n", &saveptr); continue; }

        /* Detect "<flavor>: error: <msg>" or "<flavor>: warning: <msg>".
         * The flavor is anything before the first ": error:" / ": warning:". */
        char const* err_tag = strstr(line, ": error: ");
        char const* warn_tag = strstr(line, ": warning: ");
        char const* tag = nullptr;
        bool  is_error = false;

        if (err_tag && (!warn_tag || err_tag < warn_tag)) {
            tag = err_tag; is_error = true;
        } else if (warn_tag) {
            tag = warn_tag; is_error = false;
        }

        if (tag) {
            /* Advance past ": error: " or ": warning: " */
            const char* msg_start = tag + (is_error ? 9 /* ": error: " */ : 11 /* ": warning: " */);

            ENSURE_CAP();
            LLDError* e = &arr[cnt++];
            e->message = vj_heap_strdup(msg_start);
            e->symbol  = nullptr;
            e->file    = nullptr;
            e->line    = 0;

            /* Extract symbol name from "undefined symbol: <sym>" */
            const char* undef_prefix = "undefined symbol: ";
            const char* undef_pos    = strstr(msg_start, undef_prefix);
            if (undef_pos) {
                const char* sym_start = undef_pos + strlen(undef_prefix);
                /* Symbol name runs to end of line or first whitespace */
                size_t const sym_len = strcspn(sym_start, " \t\r\n");
                if (sym_len > 0) {
                    e->symbol = (char*)vj_heap_alloc(sym_len + 1);
                    if (e->symbol) {
                        memcpy(e->symbol, sym_start, sym_len);
                        e->symbol[sym_len] = '\0';
                    }
                }
            }

            /* Extract file name from messages that start with a path.
             * Patterns: "cannot open <path>:" or "<path>: No such file". */
            if (!e->symbol) {
                const char* open_prefix = "cannot open ";
                const char* open_pos    = strstr(msg_start, open_prefix);
                if (open_pos) {
                    const char* path_start = open_pos + strlen(open_prefix);
                    size_t const plen = strcspn(path_start, ": \t\r\n");
                    if (plen > 0) {
                        e->file = (char*)vj_heap_alloc(plen + 1);
                        if (e->file) {
                            memcpy(e->file, path_start, plen);
                            e->file[plen] = '\0';
                        }
                    }
                }
            }

            line = strtok_r(nullptr, "\n", &saveptr);
            continue;
        }

        /* Detect ">>> referenced by <file>:<line>" continuation.
         * Associate with the last recorded error. */
        if (strncmp(line, ">>>", 3) == 0 && cnt > 0) {
            LLDError* e = &arr[cnt - 1];
            const char* ref_by = strstr(line, "referenced by ");
            if (ref_by) {
                const char* src = ref_by + strlen("referenced by ");
                /* Strip trailing parenthesised symbol e.g. "foo.o(bar)" */
                const char* paren = strchr(src, '(');
                const char* colon = strrchr(src, ':');

                /* Extract line number after the last colon if it's numeric */
                if (colon && colon[1] >= '0' && colon[1] <= '9') {
                    errno = 0;
                    char* end = nullptr;
                    long const parsed_lineno = strtol(colon + 1, &end, 10);
                    bool const valid_suffix =
                        (end != nullptr) && (((paren == nullptr) && *end == '\0') ||
                                             ((paren != nullptr) && end == paren));
                    if (errno != ERANGE && valid_suffix && parsed_lineno > 0 &&
                        parsed_lineno <= INT_MAX && !e->line) {
                        e->line = static_cast<int>(parsed_lineno);
                    }
                    size_t const flen = (size_t)(colon - src);
                    if (!e->file && flen > 0) {
                        e->file = (char*)vj_heap_alloc(flen + 1);
                        if (e->file) { memcpy(e->file, src, flen); e->file[flen] = '\0'; }
                    }
                } else if (paren && !e->file) {
                    size_t const flen = (size_t)(paren - src);
                    if (flen > 0) {
                        e->file = (char*)vj_heap_alloc(flen + 1);
                        if (e->file) { memcpy(e->file, src, flen); e->file[flen] = '\0'; }
                    }
                } else if (!e->file) {
                    /* Plain file name with no line info */
                    size_t const flen = strcspn(src, " \t\r\n");
                    if (flen > 0) {
                        e->file = (char*)vj_heap_alloc(flen + 1);
                        if (e->file) { memcpy(e->file, src, flen); e->file[flen] = '\0'; }
                    }
                }

                /* Append continuation text to message */
                if (e->message) {
                    size_t const old_len = strlen(e->message);
                    size_t const add_len = strlen(line) + 2; /* '\n' + '\0' */
                    char*  new_msg  = (char*)vj_heap_realloc(e->message, old_len + add_len);
                    if (new_msg) {
                        new_msg[old_len]     = '\n';
                        memcpy(new_msg + old_len + 1, line, add_len - 2);
                        new_msg[old_len + add_len - 1] = '\0';
                        e->message = new_msg;
                    }
                }
            }

            line = strtok_r(nullptr, "\n", &saveptr);
            continue;
        }

        /* Any other non-empty line that doesn't look like a diagnostic:
         * attach it as a note to the last error if one exists. */
        if (cnt > 0) {
            LLDError* e = &arr[cnt - 1];
            if (e->message) {
                size_t const old_len = strlen(e->message);
                size_t const add_len = strlen(line) + 2;
                char*  new_msg = (char*)vj_heap_realloc(e->message, old_len + add_len);
                if (new_msg) {
                    new_msg[old_len]     = '\n';
                    memcpy(new_msg + old_len + 1, line, add_len - 2);
                    new_msg[old_len + add_len - 1] = '\0';
                    e->message = new_msg;
                }
            }
        }

        line = strtok_r(nullptr, "\n", &saveptr);
    }

#undef ENSURE_CAP

    vj_heap_free(buf);

    /* If no structured errors were identified fall back to a single catch-all. */
    if (cnt == 0) {
        arr[0].message = vj_heap_strdup(stderr_output);
        arr[0].symbol  = nullptr;
        arr[0].file    = nullptr;
        arr[0].line    = 0;
        cnt = 1;
    }

    *errors      = arr;
    *error_count = cnt;
    return true;

oom:
    /* Clean up on allocation failure */
    for (size_t i = 0; i < cnt; i++) {
        vj_heap_free(arr[i].message);
        vj_heap_free(arr[i].symbol);
        vj_heap_free(arr[i].file);
    }
    vj_heap_free(arr);
    vj_heap_free(buf);
    return false;
}

void lld_free_errors(LLDError* errors, size_t count) {
    if (!errors) return;
    
    for (size_t i = 0; i < count; i++) {
        vj_heap_free(errors[i].message);
        vj_heap_free(errors[i].symbol);
        vj_heap_free(errors[i].file);
    }
    vj_heap_free(errors);
}

} // namespace vj::codegen
