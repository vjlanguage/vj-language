// Native Code Generation Pipeline for VJ Language
// Bridges IR -> LLVM backend -> Linking

#include <sys/unistd.h>
#include <algorithm>
#include <vector>
#include <string>
#include "../utils/vj_alloc.hpp"
#include "vj/scope.hpp"
#include "vj/workflow.hpp"
#include "vj/workflow_compiler.hpp"
#include "vj/parser/parser_session.hpp"
#include "vj/ir_builder.hpp"
#include "vj/ir_view.hpp"
#include "vj/lambda_opt.hpp"
#include "vj/inline.hpp"
#include "vj/ir.hpp"
#include "vj/bytecode.hpp"
#include "vj/native_codegen.hpp"
#include "vj/llvm_backend.hpp"
#include "vj/types.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/symbol_table.hpp"
#include "vj/arena.hpp"
#include "vj/preprocessor.hpp"
#include "vj/type.hpp"
#include "vj/platform.hpp"

#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <ctime>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#else
#include <unistd.h>
#endif
#include <atomic>
#include <thread>
#include <cstdint>
#include <cctype>
#ifdef _WIN32
#include <process.h>
#else
#include <sys/wait.h>
#endif

#ifdef __APPLE__
#include <mach-o/dyld.h>
static const char* get_executable_dir(void) {
    static char buf[4096];
    uint32_t size = sizeof(buf);
    if (_NSGetExecutablePath(buf, &size) == 0) {
        char* slash = strrchr(buf, '/');
        if (slash) { *slash = '\0'; return buf; }
    }
    return nullptr;
}
#elif defined(__linux__)
static const char* get_executable_dir(void) {
    static char buf[4096];
    ssize_t len = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (len > 0) {
        buf[len] = '\0';
        char* slash = strrchr(buf, '/');
        if (slash) { *slash = '\0'; return buf; }
    }
    return nullptr;
}
#else
static const char* get_executable_dir(void) { return nullptr; }
#endif

static bool native_is_portable_bundle(void) {
    const char* exec_dir = get_executable_dir();
    if (!exec_dir) {
        return false;
    }
    char version_path[4096];
    snprintf(version_path, sizeof(version_path), "%s/../VERSION", exec_dir);
    return access(version_path, R_OK) == 0;
}

static const char* get_source_root(void) {
    static char root[4096];
    const char* const artifact_root = std::getenv("VJ_ARTIFACT_ROOT");
    if (artifact_root) {
        // A local artifact lives below <checkout>/zig-out/targets/<target>/
        // <configuration>. When a test launches it from a temporary cwd,
        // derive the checkout from that authenticated artifact namespace
        // instead of making vendor resolution depend on the caller's cwd.
        const char* const marker = std::strstr(artifact_root, "/zig-out/targets/");
        if (marker && marker > artifact_root) {
            const size_t length = static_cast<size_t>(marker - artifact_root);
            if (length < sizeof(root)) {
                std::memcpy(root, artifact_root, length);
                root[length] = '\0';
                if (access(root, R_OK) == 0) return root;
            }
        }
    }
    const char* executable_dir = get_executable_dir();
    if (!executable_dir) return nullptr;
    snprintf(root, sizeof(root), "%s/../..", executable_dir);
    return access(root, R_OK) == 0 ? root : nullptr;
}

static bool native_resolve_bundle_library(const char* library, char* out, size_t out_size) {
    const char* exec_dir = get_executable_dir();
    if (!exec_dir || !library) {
        return false;
    }
    snprintf(out, out_size, "%s/../lib/%s", exec_dir, library);
    return access(out, R_OK) == 0;
}

struct NativeCompiler {
    NativeCompileOptions opts;
    CrossCompileConfig cross;
    bool has_cross;
};

static int native_mkdir(const char* path) {
#ifdef _WIN32
    return _mkdir(path);
#else
    return mkdir(path, 0755);
#endif
}

static double now_ms(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (static_cast<double>(ts.tv_sec) * 1000.0) +
           (static_cast<double>(ts.tv_nsec) / 1000000.0);
}

static bool native_pipeline_trace_enabled(void) {
    const char* value = vj_platform_getenv("VJ_NATIVE_PIPELINE_TRACE");
    return (value != nullptr) && value[0] != '\0' && strcmp(value, "0") != 0;
}

static void native_pipeline_trace(const char* stage, const char* detail) {
    if (!native_pipeline_trace_enabled()) return;
    const char* trace_path = vj_platform_getenv("VJ_NATIVE_PIPELINE_TRACE_FILE");
    FILE* output = trace_path && trace_path[0] != '\0' ? fopen(trace_path, "a") : stderr;
    if (!output) output = stderr;
    fprintf(output, "[vj native] %s: %s\n", stage, detail ? detail : "");
    fflush(output);
    if (output != stderr) fclose(output);
}

static bool native_feedback_requested(const NativeCompileOptions* opts) {
    if (opts && opts->native_feedback) return true;
    const char* value = std::getenv("VJ_NATIVE_FEEDBACK");
    return value && std::strcmp(value, "1") == 0;
}

NativeCompiler* native_compiler_create(void) {
    NativeCompiler* c = (NativeCompiler*)vj_heap_calloc(1, sizeof(NativeCompiler));
    c->opts = native_compiler_default_options();
    return c;
}

void native_compiler_destroy(NativeCompiler* compiler) {
    vj_heap_free(compiler);
}

NativeCompileOptions native_compiler_default_options(void) {
    NativeCompileOptions o = {};
    o.platform = NATIVE_PLATFORM_HOST;
    o.opt_level = 2;
    o.output_type = NATIVE_OUTPUT_OBJECT;
    o.output_path = "out.o";
    o.link_vj_runtime = false;
    o.native_feedback = false;
    o.job_count = 0;
    o.startup_initializer_symbols = nullptr;
    o.startup_initializer_symbol_count = 0;
    o.metadata_profile = BC_METADATA_PROFILE_STANDARD;
    return o;
}

NativeCompileOptions native_compiler_release_options(void) {
    NativeCompileOptions o = native_compiler_default_options();
    o.opt_level = 3;
    o.opt_size = false;
    o.enable_lto = true;
    o.debug_info = false;
    o.strip_symbols = true;
    o.output_type = NATIVE_OUTPUT_EXECUTABLE;
    o.output_path = "a.out";
    o.link_vj_runtime = true;
    return o;
}

NativeCompileOptions native_compiler_debug_options(void) {
    NativeCompileOptions o = native_compiler_default_options();
    o.opt_level = 0;
    o.debug_info = true;
    o.strip_symbols = false;
    o.output_type = NATIVE_OUTPUT_EXECUTABLE;
    o.output_path = "a.out";
    o.link_vj_runtime = true;
    return o;
}

void native_compiler_set_options(NativeCompiler* compiler, const NativeCompileOptions* opts) {
    compiler->opts = *opts;
}

void native_compiler_set_cross_config(NativeCompiler* compiler, const CrossCompileConfig* config) {
    compiler->cross = *config; compiler->has_cross = true;
}

static LLVMBackendConfig to_llvm_config(const NativeCompileOptions* opts) {
    LLVMBackendConfig c = llvm_backend_default_config();
    
    // Target - set architecture and platform-specific target triple
    switch (opts->platform) {
        case NATIVE_PLATFORM_LINUX_X64:
            c = llvm_backend_config_for_target(LLVM_TARGET_X86_64);
#if defined(VJ_NATIVE_LINUX_MUSL)
            c.target_triple = "x86_64-unknown-linux-musl";
#else
            c.target_triple = "x86_64-unknown-linux-gnu";
#endif
            break;
        case NATIVE_PLATFORM_MACOS_X64:
            c = llvm_backend_config_for_target(LLVM_TARGET_X86_64);
            c.target_triple = "x86_64-apple-macosx10.15.0";
            c.target_cpu = "core2";
            break;
        case NATIVE_PLATFORM_WINDOWS_X64:
            c = llvm_backend_config_for_target(LLVM_TARGET_X86_64);
            c.target_triple = "x86_64-pc-windows-msvc";
            break;
        case NATIVE_PLATFORM_LINUX_ARM64:
            c = llvm_backend_config_for_target(LLVM_TARGET_AARCH64);
#if defined(VJ_NATIVE_LINUX_MUSL)
            c.target_triple = "aarch64-unknown-linux-musl";
#else
            c.target_triple = "aarch64-unknown-linux-gnu";
#endif
            break;
        case NATIVE_PLATFORM_MACOS_ARM64:
            c = llvm_backend_config_for_target(LLVM_TARGET_AARCH64);
            c.target_triple = "aarch64-apple-macosx11.0.0";
            c.target_cpu = "apple-a14";
            break;
        case NATIVE_PLATFORM_WASM:
            c = llvm_backend_config_for_target(LLVM_TARGET_WASM32);
            c.target_triple = "wasm32-unknown-wasi";
            // Position-independent code is required for WASM
            c.reloc_model = VJ_RELOC_PIC;
            break;
        case NATIVE_PLATFORM_HOST:
        default:
#if defined(__APPLE__) && (defined(__aarch64__) || defined(__arm64__))
            c = llvm_backend_config_for_target(LLVM_TARGET_AARCH64);
            c.target_triple = "aarch64-apple-macosx11.0.0";
            c.target_cpu = "apple-a14";
#elif defined(__APPLE__) && defined(__x86_64__)
            c = llvm_backend_config_for_target(LLVM_TARGET_X86_64);
            c.target_triple = "x86_64-apple-macosx10.15.0";
            c.target_cpu = "core2";
#elif defined(__linux__) && (defined(__aarch64__) || defined(__arm64__))
            c = llvm_backend_config_for_target(LLVM_TARGET_AARCH64);
#if defined(VJ_NATIVE_LINUX_MUSL)
            c.target_triple = "aarch64-unknown-linux-musl";
#else
            c.target_triple = "aarch64-unknown-linux-gnu";
#endif
#elif defined(__linux__) && defined(__x86_64__)
            c = llvm_backend_config_for_target(LLVM_TARGET_X86_64);
#if defined(VJ_NATIVE_LINUX_MUSL)
            c.target_triple = "x86_64-unknown-linux-musl";
#else
            c.target_triple = "x86_64-unknown-linux-gnu";
#endif
#else
            c = llvm_backend_config_for_target(LLVM_TARGET_HOST);
            c.target_triple = nullptr; // Auto-detect
#endif
            break;
    }
    
    // Allow override of CPU and features
    c.target_cpu = opts->target_cpu ? opts->target_cpu : c.target_cpu;
    c.target_features = opts->target_features ? opts->target_features : c.target_features;

    // Opt level
    switch (opts->opt_level) {
        case 0: c.opt_level = LLVM_OPT_NONE; break;
        case 1: c.opt_level = LLVM_OPT_LESS; break;
        case 2: c.opt_level = LLVM_OPT_DEFAULT; break;
        case 3: c.opt_level = LLVM_OPT_AGGRESSIVE; break;
        default: c.opt_level = LLVM_OPT_DEFAULT; break;
    }
    
    c.enable_lto = opts->enable_lto;
    c.enable_debug_info = opts->debug_info;
    c.enable_native_feedback = opts->native_feedback ||
                               (std::getenv("VJ_NATIVE_FEEDBACK") != nullptr &&
                                std::strcmp(std::getenv("VJ_NATIVE_FEEDBACK"), "1") == 0);
    c.enable_vectorization = !opts->opt_size;
    c.enable_unroll_loops = !opts->opt_size;
    c.enable_runtime_abi = opts->link_vj_runtime;
    c.emit_exact_instruction_ticks = opts->exact_instruction_budget;
    c.retain_l5_worker_wire_abi = opts->retain_l5_worker_wire_abi;
    c.startup_initializer_symbols = opts->startup_initializer_symbols;
    c.startup_initializer_symbol_count = opts->startup_initializer_symbol_count;
    
    // Relocation + code model
    c.reloc_model = opts->pic ? VJ_RELOC_PIC : VJ_RELOC_DEFAULT;
    c.code_model = VJ_CODE_MODEL_DEFAULT;
    
    // Output type
    switch (opts->output_type) {
        case NATIVE_OUTPUT_ASSEMBLY: c.output_type = LLVM_OUTPUT_ASSEMBLY; break;
        case NATIVE_OUTPUT_OBJECT: c.output_type = LLVM_OUTPUT_OBJECT; break;
        case NATIVE_OUTPUT_LLVM_IR: c.output_type = LLVM_OUTPUT_LLVM_IR; break;
        case NATIVE_OUTPUT_LLVM_BC: c.output_type = LLVM_OUTPUT_LLVM_BC; break;
        default: c.output_type = LLVM_OUTPUT_OBJECT; break;
    }
    c.output_path = opts->output_path;
    c.emit_workflow_main = opts->output_type == NATIVE_OUTPUT_EXECUTABLE;
    return c;
}

static void append_diag(NativeCompileResult* r, const char* msg) {
    size_t const n = r->diagnostics.message_count;
    r->diagnostics.messages = vj_heap_realloc(r->diagnostics.messages, (n + 1) * sizeof(char*));
    r->diagnostics.messages[n] = vj_heap_strdup(msg);
    r->diagnostics.message_count++;
}

static bool native_resolve_artifact_library(const char* name, char* out, size_t out_size) {
    const char* root = std::getenv("VJ_ARTIFACT_ROOT");
    if (!root || !name) {
        return false;
    }
    // The build system owns this namespace. Never fall back to a checkout
    // relative shared product directory that may belong to a different target
    // or configuration.
    if (!std::strstr(root, "/zig-out/targets/") && !std::strstr(root, "\\zig-out\\targets\\")) {
        return false;
    }
    snprintf(out, out_size, "%s/lib/%s", root, name);
    return access(out, R_OK) == 0;
}

// Determine if a target platform is not the current host

// Enhanced link step using NativeLinker API
static bool native_resolve_net_backend_archive(char* out, size_t out_size) {
    if (native_is_portable_bundle()) {
        const char* exec_dir = get_executable_dir();
        if (!exec_dir) return false;
        snprintf(out, out_size, "%s/../libexec/vj-linker/sysroot/lib/libnet_backend.a", exec_dir);
        return access(out, R_OK) == 0;
    }

    // Prefer the artifact-local linker inputs. A release binary can be
    // launched from the repository root, where an unrelated product namespace
    // must never be discovered implicitly.
    const char* exec_dir = get_executable_dir();
    if (exec_dir) {
        snprintf(out, out_size, "%s/../lib/libnet_backend.a", exec_dir);
        if (access(out, R_OK) == 0) {
            return true;
        }
    }

    return native_resolve_artifact_library("libnet_backend.a", out, out_size);
}

static int native_effective_job_count(int job_count) {
    if (job_count > 0) {
        return job_count;
    }
    unsigned int const hw = std::thread::hardware_concurrency();
    return hw == 0 ? 4 : (int)hw;
}

static bool native_resolve_vj_native_link_archive(char* out, size_t out_size) {
    if (native_is_portable_bundle()) {
        return native_resolve_bundle_library("libvj_native_link.a", out, out_size);
    }

    const char* exec_dir = get_executable_dir();
    if (exec_dir) {
        snprintf(out, out_size, "%s/../lib/libvj_native_link.a", exec_dir);
        if (access(out, R_OK) == 0) {
            return true;
        }
    }

    return native_resolve_artifact_library("libvj_native_link.a", out, out_size);
}

static const char* native_vj_native_link_shared_name(NativePlatform platform) {
    if (platform == NATIVE_PLATFORM_MACOS_X64 || platform == NATIVE_PLATFORM_MACOS_ARM64
#ifdef __APPLE__
        || platform == NATIVE_PLATFORM_HOST
#endif
    ) {
        return "libvj_native_link_shared.dylib";
    }
    return "libvj_native_link_shared.so";
}

static bool native_resolve_vj_native_link_shared(NativePlatform platform, char* out,
                                                 size_t out_size) {
    const char* const name = native_vj_native_link_shared_name(platform);
    if (native_is_portable_bundle()) {
        return native_resolve_bundle_library(name, out, out_size);
    }

    const char* exec_dir = get_executable_dir();
    if (exec_dir) {
        snprintf(out, out_size, "%s/../lib/%s", exec_dir, name);
        if (access(out, R_OK) == 0) {
            return true;
        }
    }

    return native_resolve_artifact_library(name, out, out_size);
}

static bool native_resolve_vj_raylib_archive(char* out, size_t out_size) {
    if (native_is_portable_bundle()) {
        return native_resolve_bundle_library("libvj_raylib.a", out, out_size);
    }

    const char* exec_dir = get_executable_dir();
    if (exec_dir) {
        snprintf(out, out_size, "%s/../lib/libvj_raylib.a", exec_dir);
        if (access(out, R_OK) == 0) {
            return true;
        }
    }

    return native_resolve_artifact_library("libvj_raylib.a", out, out_size);
}

static bool native_resolve_vj_libuv_archive(char* out, size_t out_size) {
    if (native_is_portable_bundle()) {
        return native_resolve_bundle_library("libvj_libuv.a", out, out_size);
    }

    const char* exec_dir = get_executable_dir();
    if (exec_dir) {
        snprintf(out, out_size, "%s/../lib/libvj_libuv.a", exec_dir);
        if (access(out, R_OK) == 0) {
            return true;
        }
    }

    return native_resolve_artifact_library("libvj_libuv.a", out, out_size);
}

static bool native_resolve_vj_caf_archive(char* out, size_t out_size) {
    if (native_is_portable_bundle()) {
        return native_resolve_bundle_library("libcaf_core.a", out, out_size);
    }

    const char* exec_dir = get_executable_dir();
    if (exec_dir) {
        snprintf(out, out_size, "%s/../lib/libcaf_core.a", exec_dir);
        if (access(out, R_OK) == 0) {
            return true;
        }
    }

    return native_resolve_artifact_library("libcaf_core.a", out, out_size);
}

static const char* native_release_vendor_target(NativePlatform platform) {
    switch (platform) {
        case NATIVE_PLATFORM_LINUX_X64: return "linux-x86_64";
        case NATIVE_PLATFORM_LINUX_ARM64: return "linux-aarch64";
        case NATIVE_PLATFORM_MACOS_X64: return "macos-x86_64";
        case NATIVE_PLATFORM_MACOS_ARM64: return "macos-aarch64"; // NOLINT(bugprone-branch-clone): explicit host/platform mapping
        case NATIVE_PLATFORM_HOST:
#if defined(__APPLE__) && defined(__aarch64__)
            return "macos-aarch64";
#elif defined(__APPLE__) && defined(__x86_64__)
            return "macos-x86_64";
#elif defined(__linux__) && defined(__aarch64__)
            return "linux-aarch64";
#elif defined(__linux__) && defined(__x86_64__)
            return "linux-x86_64";
#else
            return nullptr;
#endif
        default: return nullptr;
    }
}

static bool native_resolve_release_vendor_archive(NativePlatform platform,
                                                  const char* relative_path,
                                                  char* out, size_t out_size) {
    const char* target = native_release_vendor_target(platform);
    if (!target || !relative_path) return false;

    // Generated release inputs live in the artifact namespace used by the
    // current build. Prefer that exact target/configuration over checkout
    // relative cache state so native builds consume the archives just staged
    // by the release vendor-archive lane.
    const char* artifact_root = std::getenv("VJ_ARTIFACT_ROOT");
    if (artifact_root &&
        (std::strstr(artifact_root, "/zig-out/targets/") ||
         std::strstr(artifact_root, "\\zig-out\\targets\\"))) {
        snprintf(out, out_size, "%s/vendor/%s/%s", artifact_root, target, relative_path);
        if (access(out, R_OK) == 0) return true;
        // Local Zig builds keep target-matched third-party archives under
        // `deps/`, while release bundles stage the same inputs under
        // `vendor/<target>/`. Both are owned by the selected artifact root;
        // accept the local layout without weakening the target match.
        snprintf(out, out_size, "%s/deps/%s", artifact_root, relative_path);
        if (access(out, R_OK) == 0) return true;
    }

    // The CLI can be invoked directly without exporting VJ_ARTIFACT_ROOT.
    // Resolve the same target-owned vendor namespace from its installed
    // executable location instead of falling back to an unrelated checkout
    // or stale cache namespace.
    const char* exec_dir = get_executable_dir();
    if (exec_dir) {
        snprintf(out, out_size, "%s/../vendor/%s/%s", exec_dir, target, relative_path);
        if (access(out, R_OK) == 0) return true;
    }

    // A checkout may already contain the target-owned release archives used
    // by local native smoke builds. Resolve them from the current project
    // directory before falling back to the generated cache namespace.
    char cwd[4096] = {};
    if (getcwd(cwd, sizeof(cwd)) != nullptr) {
        snprintf(out, out_size, "%s/src/vendor/release-targets/%s/%s", cwd, target,
                 relative_path);
        if (access(out, R_OK) == 0) return true;
    }

    const char* root = get_source_root();
    if (root) {
        snprintf(out, out_size, "%s/src/vendor/release-targets/%s/%s", root, target,
                 relative_path);
        if (access(out, R_OK) == 0) return true;
        snprintf(out, out_size, "%s/.zig-cache/vj-release-targets/%s/%s", root, target,
                 relative_path);
        if (access(out, R_OK) == 0) return true;
    }
    snprintf(out, out_size, ".zig-cache/vj-release-targets/%s/%s", target, relative_path);
    return access(out, R_OK) == 0;
}

bool native_resolve_vj_stdlib_native_object(char* out, size_t out_size) {
    if (native_is_portable_bundle()) {
        return native_resolve_bundle_library("libvj_stdlib_native.o", out, out_size);
    }

    const char* exec_dir = get_executable_dir();
    if (exec_dir) {
        snprintf(out, out_size, "%s/../lib/libvj_stdlib_native.o", exec_dir);
        if (access(out, R_OK) == 0) {
            return true;
        }
    }

    return native_resolve_artifact_library("libvj_stdlib_native.o", out, out_size);
}

#include <errno.h>

static bool native_ensure_parent_dir(const char* file_path) {
    char dir[4096];
    snprintf(dir, sizeof(dir), "%s", file_path);
    char* slash = strrchr(dir, '/');
    if (!slash) {
        return true;
    }
    *slash = '\0';
    if (dir[0] == '\0') {
        return true;
    }

    char build[4096];
    size_t blen = 0;
    for (size_t i = 0; dir[i] != '\0'; i++) {
        if (dir[i] == '/' && blen > 0) {
            build[blen] = '\0';
            if (native_mkdir(build) != 0 && errno != EEXIST) {
                return false;
            }
        }
        if (blen + 1 < sizeof(build)) {
            build[blen++] = dir[i];
            build[blen] = '\0';
        }
    }
    return native_mkdir(build) == 0 || errno == EEXIST;
}

static bool native_copy_file(const char* src, const char* dst) {
    FILE* in = fopen(src, "rb");
    if (!in) {
        return false;
    }
    if (!native_ensure_parent_dir(dst)) {
        fclose(in);
        return false;
    }
    FILE* out = fopen(dst, "wb");
    if (!out) {
        fclose(in);
        return false;
    }
    char buf[65536];
    size_t n;
    bool ok = true;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) {
            ok = false;
            break;
        }
    }
    fclose(in);
    fclose(out);
    return ok;
}

static bool native_cache_object_path(const char* cache_dir, const char* fingerprint,
                                     LLVMOutputType output_type, NativeOutputType native_output, char* out,
                                     size_t out_size) {
    if (!cache_dir || !fingerprint || fingerprint[0] == '\0') {
        return false;
    }
    const char* format = nullptr;
    switch (output_type) {
        case LLVM_OUTPUT_OBJECT: format = "object"; break;
        case LLVM_OUTPUT_ASSEMBLY: format = "assembly"; break;
        case LLVM_OUTPUT_LLVM_IR: format = "llvm-ir"; break;
        case LLVM_OUTPUT_LLVM_BC: format = "llvm-bc"; break;
        default: return false;
    }
    // Name the actual LLVM emission, including bitcode used by LTO links.
    // Never read legacy .o keys, which could contain any of these formats.
    // The requested link mode also controls process-entry emission. An object
    // emitted for inspection is not necessarily an executable link unit.
    // Bump the native object cache namespace when the emitted ABI/linkage
    // contract changes. Reusing an object compiled before split-TU startup
    // symbols became externally visible can produce a valid-looking object
    // with the wrong cross-TU linkage.
    int const written = snprintf(out, out_size, "%s/native/objects/v2-%s.%s.%d",
                                 cache_dir, fingerprint, format, static_cast<int>(native_output));
    return written > 0 && static_cast<size_t>(written) < out_size;
}

static bool native_try_load_cached_object(const NativeCompileOptions* opts,
                                          LLVMOutputType output_type, const char* dest_path) {
    if (native_feedback_requested(opts)) return false;
    if (!opts || !opts->incremental_cache_dir || !opts->cache_fingerprint) {
        return false;
    }
    char cached[4096];
    if (!native_cache_object_path(opts->incremental_cache_dir, opts->cache_fingerprint, output_type,
                                  opts->output_type, cached,
                                  sizeof(cached))) {
        return false;
    }
    if (access(cached, R_OK) != 0) {
        return false;
    }
    return native_copy_file(cached, dest_path);
}

static void native_save_cached_object(const NativeCompileOptions* opts,
                                      LLVMOutputType output_type, const char* src_path) {
    if (native_feedback_requested(opts)) return;
    if (!opts || !opts->incremental_cache_dir || !opts->cache_fingerprint) {
        return;
    }
    char cached[4096];
    if (!native_cache_object_path(opts->incremental_cache_dir, opts->cache_fingerprint, output_type,
                                  opts->output_type, cached,
                                  sizeof(cached))) {
        return;
    }
    native_copy_file(src_path, cached);
}

static bool native_cache_artifact_path(const NativeCompileOptions* opts, char* out,
                                       size_t out_size) {
    if (!opts || !opts->incremental_cache_dir || !opts->cache_fingerprint ||
        opts->cache_fingerprint[0] == '\0' || !out || out_size == 0) {
        return false;
    }
    snprintf(out, out_size, "%s/native/artifacts/%s", opts->incremental_cache_dir,
             opts->cache_fingerprint);
    return true;
}

static bool native_try_load_cached_artifact(const NativeCompileOptions* opts,
                                            const char* dest_path) {
    if (native_feedback_requested(opts)) return false;
    if (!opts || opts->output_type != NATIVE_OUTPUT_EXECUTABLE ||
        opts->metadata_sidecar_path || !dest_path) {
        return false;
    }
    char cached[4096];
    if (!native_cache_artifact_path(opts, cached, sizeof(cached)) || access(cached, R_OK) != 0) {
        return false;
    }
    return native_copy_file(cached, dest_path);
}

static void native_save_cached_artifact(const NativeCompileOptions* opts, const char* src_path) {
    if (native_feedback_requested(opts)) return;
    if (!opts || opts->output_type != NATIVE_OUTPUT_EXECUTABLE ||
        opts->metadata_sidecar_path || !src_path) {
        return;
    }
    char cached[4096];
    if (native_cache_artifact_path(opts, cached, sizeof(cached))) {
        (void)native_copy_file(src_path, cached);
    }
}

namespace {

struct RuntimeSourceSpec {
    const char* path;
    const char* suffix;
    bool is_cpp;
};

struct RuntimeCompileCtx {
    const char* base_out;
    const char* rt_triple;
    const char* compile_flags;
    const char* san_flag;
    char** runtime_objs;
    size_t* runtime_obj_count;
    size_t runtime_obj_capacity;
};

} // namespace

static void native_append_flag_tokens(std::vector<std::string>* args, const char* flags) {
    if (!args || !flags) {
        return;
    }
    const char* cursor = flags;
    while (*cursor) {
        while (*cursor && std::isspace(static_cast<unsigned char>(*cursor))) {
            ++cursor;
        }
        const char* start = cursor;
        while (*cursor && !std::isspace(static_cast<unsigned char>(*cursor))) {
            ++cursor;
        }
        if (start != cursor) {
            args->emplace_back(start, static_cast<size_t>(cursor - start));
        }
    }
}

static bool native_run_process(const std::vector<std::string>& args) {
    if (args.empty()) {
        return false;
    }
#ifdef _WIN32
    std::vector<const char*> argv;
    argv.reserve(args.size() + 1);
    for (const std::string& arg : args) {
        argv.push_back(arg.c_str());
    }
    argv.push_back(nullptr);
    return _spawnvp(_P_WAIT, argv[0], argv.data()) == 0;
#else
    auto const child = fork();
    if (child < 0) {
        return false;
    }
    if (child == 0) {
        std::vector<char*> argv;
        argv.reserve(args.size() + 1);
        for (const std::string& arg : args) {
            argv.push_back(const_cast<char*>(arg.c_str()));
        }
        argv.push_back(nullptr);
        execvp(argv[0], argv.data());
        _exit(127);
    }
    int status = 0;
    if (waitpid(child, &status, 0) < 0) {
        return false;
    }
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
}

static bool compile_one_runtime_source(RuntimeCompileCtx* ctx, const RuntimeSourceSpec& spec,
                                       char** out_path_out) {
    if (!ctx || !spec.path || access(spec.path, R_OK) != 0) {
        return false;
    }
    if (*ctx->runtime_obj_count >= ctx->runtime_obj_capacity) {
        return false;
    }

    size_t const out_len = strlen(ctx->base_out) + strlen(spec.suffix) + 1;
    char* out_path = (char*)vj_heap_alloc(out_len);
    if (!out_path) {
        return false;
    }
    snprintf(out_path, out_len, "%s%s", ctx->base_out, spec.suffix);

    const char* configured_tool =
        vj_platform_getenv(spec.is_cpp ? "VJ_CXX" : "VJ_CC");
    const char* const* tool_candidates = nullptr;
    size_t tool_candidate_count = 0;
    if (spec.is_cpp) {
        static const char* const candidates[] = {
            "/usr/bin/c++", "/usr/bin/clang++", "/usr/local/bin/c++",
            "/usr/local/bin/clang++", "c++", "clang++",
        };
        tool_candidates = candidates;
        tool_candidate_count = sizeof(candidates) / sizeof(candidates[0]);
    } else {
        static const char* const candidates[] = {
            "/usr/bin/cc", "/usr/bin/clang", "/usr/local/bin/cc",
            "/usr/local/bin/clang", "cc", "clang",
        };
        tool_candidates = candidates;
        tool_candidate_count = sizeof(candidates) / sizeof(candidates[0]);
    }
    std::string compile_tool;
    if (configured_tool && configured_tool[0] != '\0' &&
        access(configured_tool, X_OK) == 0) {
        compile_tool = configured_tool;
    } else {
        for (size_t i = 0; i < tool_candidate_count; i++) {
            const char* candidate = tool_candidates[i];
            if (candidate[0] == '/' && access(candidate, X_OK) != 0) continue;
            compile_tool = candidate;
            break;
        }
    }
    if (compile_tool.empty()) {
        unlink(out_path);
        vj_heap_free(out_path);
        return false;
    }
    const char* clang_tool = spec.is_cpp ? "clang++" : "clang";
    bool compile_ok = false;
    std::vector<std::string> compile_args;
    compile_args.emplace_back(ctx->rt_triple ? clang_tool : compile_tool);
    if (access("/usr/bin/as", X_OK) == 0) {
        // Compiler drivers resolve their assembler through PATH. Formal
        // clean-host smoke intentionally removes PATH, so pin the standard
        // system tool directory without changing the user's environment.
        compile_args.emplace_back("-B/usr/bin");
    }
    if (ctx->rt_triple) {
        compile_args.emplace_back("--target=");
        compile_args.back() += ctx->rt_triple;
    }
    char include_root[4096] = "";
    char source_root[4096] = "";
    const char* executable_dir = get_executable_dir();
    if (executable_dir) {
        // Release bundles keep headers beside bin/; source-checkout builds
        // keep them two levels above the installed executable namespace.
        snprintf(include_root, sizeof(include_root), "%s/../include", executable_dir);
        snprintf(source_root, sizeof(source_root), "%s/../src", executable_dir);
        if (access(include_root, R_OK) != 0) {
            snprintf(include_root, sizeof(include_root), "%s/../../include", executable_dir);
        }
        if (access(source_root, R_OK) != 0) {
            snprintf(source_root, sizeof(source_root), "%s/../../src", executable_dir);
        }
    }
    if (include_root[0] != '\0' && access(include_root, R_OK) == 0) {
        std::string include_flag = "-I";
        include_flag += include_root;
        compile_args.emplace_back(std::move(include_flag));
    } else {
        compile_args.emplace_back("-Iinclude");
    }
    if (source_root[0] != '\0' && access(source_root, R_OK) == 0) {
        std::string source_flag = "-I";
        source_flag += source_root;
        compile_args.emplace_back(std::move(source_flag));
    } else {
        compile_args.emplace_back("-Isrc");
    }
    native_append_flag_tokens(&compile_args, ctx->compile_flags);
    native_append_flag_tokens(&compile_args, ctx->san_flag);
    compile_args.emplace_back(spec.is_cpp ? "-std=c++20" : "-std=c11");
    compile_args.emplace_back("-c");
    compile_args.emplace_back("-o");
    compile_args.emplace_back(out_path);
    compile_args.emplace_back(spec.path);
    compile_ok = native_run_process(compile_args);

    if (!compile_ok) {
        unlink(out_path);
        vj_heap_free(out_path);
        return false;
    }

    if (out_path_out) {
        *out_path_out = out_path;
    }
    return true;
}

static bool compile_runtime_sources_parallel(RuntimeCompileCtx* ctx,
                                             const RuntimeSourceSpec* specs, size_t spec_count,
                                             int job_count) {
    if (!ctx || !specs || spec_count == 0) {
        return true;
    }

    std::vector<char*> out_paths(spec_count, nullptr);
    int workers = native_effective_job_count(job_count);
    workers = std::min(workers, (int)spec_count);

    if (workers <= 1) {
        for (size_t i = 0; i < spec_count; i++) {
            if (!compile_one_runtime_source(ctx, specs[i], &out_paths[i])) {
                for (size_t j = 0; j < spec_count; j++) {
                    if (out_paths[j]) {
                        unlink(out_paths[j]);
                        vj_heap_free(out_paths[j]);
                    }
                }
                return false;
            }
        }
        for (size_t i = 0; i < spec_count; i++) {
            if (*ctx->runtime_obj_count < ctx->runtime_obj_capacity) {
                ctx->runtime_objs[(*ctx->runtime_obj_count)++] = out_paths[i];
            }
        }
        return true;
    }

    std::atomic<size_t> next_job{0};
    std::atomic<bool> failed{false};
    std::vector<std::thread> threads;
    threads.reserve((size_t)workers);

    for (int t = 0; t < workers; t++) {
        threads.emplace_back([&]() {
            while (!failed.load()) {
                size_t const idx = next_job.fetch_add(1);
                if (idx >= spec_count) {
                    return;
                }
                if (!compile_one_runtime_source(ctx, specs[idx], &out_paths[idx])) {
                    failed.store(true);
                    return;
                }
            }
        });
    }

    for (auto& th : threads) {
        th.join();
    }

    if (failed.load()) {
        for (size_t i = 0; i < spec_count; i++) {
            if (out_paths[i]) {
                unlink(out_paths[i]);
                vj_heap_free(out_paths[i]);
            }
        }
        return false;
    }

    for (size_t i = 0; i < spec_count; i++) {
        if (*ctx->runtime_obj_count < ctx->runtime_obj_capacity) {
            ctx->runtime_objs[(*ctx->runtime_obj_count)++] = out_paths[i];
        }
    }
    return true;
}

static bool write_native_introspection_registration_source(const char* path,
                                                           const BCModule* module) {
    if (!path || !module || !module->metadata || module->metadata_size == 0) return false;
    FILE* file = fopen(path, "wb");
    if (!file) return false;
    fprintf(file,
            "#include <stddef.h>\n"
            "#include <stdint.h>\n"
            "extern \"C\" bool vj_metadata_register_artifact(const uint8_t* data, "
            "size_t size);\n"
            "extern \"C\" void vj_register_linked_introspection_metadata(void) {\n"
            "    static const unsigned char metadata[] = {");
    for (size_t index = 0; index < module->metadata_size; ++index) {
        if (index % 16 == 0) fputs("\n        ", file);
        fprintf(file, "0x%02x", module->metadata[index]);
        if (index + 1 < module->metadata_size) fputs(", ", file);
    }
    fprintf(file,
            "\n    };\n"
            "    (void)vj_metadata_register_artifact(metadata, sizeof(metadata));\n"
            "}\n");
    bool const ok = ferror(file) == 0 && fclose(file) == 0;
    if (!ok) unlink(path);
    return ok;
}

static bool write_native_metadata_sidecar(const char* path, const BCModule* module) {
    if (!path || !module || !module->metadata || module->metadata_size == 0) return false;
    FILE* file = fopen(path, "wb");
    if (!file) return false;
    bool const ok = fwrite(module->metadata, 1, module->metadata_size, file) == module->metadata_size;
    if (fclose(file) != 0) return false;
    return ok;
}

static bool link_with_native_linker(const NativeCompileOptions* opts, const char* obj_path, // NOLINT(readability-function-size): native linker setup and teardown form one resource-safe transaction.
                                    char** runtime_objs, size_t runtime_obj_count,
                                    const char* runtime_archive, bool include_graphics,
                                    char** err) {
    // Create linker for target platform
    NativeLinker* linker = native_linker_create(opts->platform);
    if (!linker) {
        *err = vj_heap_strdup("Failed to create native linker");
        return false;
    }
    
    // Configure linker
    native_linker_set_output(linker, opts->output_path);
    native_linker_set_shared(linker, opts->output_type == NATIVE_OUTPUT_SHARED_LIB);
    native_linker_set_pie(linker, opts->pie);
    native_linker_set_static(linker, opts->static_linking);
    native_linker_set_strip(linker, opts->strip_symbols);
    const char* const stdlib_path = opts->prebuilt_stdlib_object;
    const size_t stdlib_path_len = stdlib_path ? strlen(stdlib_path) : 0;
    const bool use_bitcode_lto = opts->enable_lto && stdlib_path_len > 3 &&
                                 strcmp(stdlib_path + stdlib_path_len - 3, ".bc") == 0;
    native_linker_set_lto(linker, use_bitcode_lto ? LTO_MODE_FULL : LTO_MODE_OFF);

    char runtime_shared_path[4096] = "";
    const bool use_shared_runtime =
        opts->link_vj_runtime && vj_platform_getenv("VJ_NATIVE_SHARED_RUNTIME") != nullptr &&
        native_resolve_vj_native_link_shared(opts->platform, runtime_shared_path,
                                             sizeof(runtime_shared_path));
    
    if (opts->entry_point) {
        native_linker_set_entry(linker, opts->entry_point);
    }
    
    // Pass WASM exports if specified
    if (opts->wasm_exports) {
        for (size_t i = 0; i < opts->wasm_export_count; i++) {
            native_linker_add_wasm_export(linker, opts->wasm_exports[i]);
        }
    }
    
    // Determine if we should be verbose (could add to options)
    bool const verbose = vj_platform_getenv("VJ_VERBOSE") != nullptr;
    native_linker_set_verbose(linker, verbose);
    
    // Add input object file
    native_linker_add_object(linker, obj_path);
    if (stdlib_path && stdlib_path[0] != '\0' && access(stdlib_path, R_OK) == 0) {
        native_linker_add_object(linker, stdlib_path);
    }
    
    // Add VJ runtime if available
    if (!use_shared_runtime && runtime_archive && runtime_archive[0] != '\0') {
        native_linker_add_archive(linker, runtime_archive);
    }
    if (use_shared_runtime) {
        char shared_dir[4096] = "";
        snprintf(shared_dir, sizeof(shared_dir), "%s", runtime_shared_path);
        char* const last_slash = strrchr(shared_dir, '/');
        if (last_slash) {
            *last_slash = '\0';
            native_linker_add_library_path(linker, shared_dir);
            native_linker_add_shared_lib(linker, "vj_native_link_shared");
            const bool shared_target_is_macos =
                opts->platform == NATIVE_PLATFORM_MACOS_X64 ||
                opts->platform == NATIVE_PLATFORM_MACOS_ARM64
#ifdef __APPLE__
                || opts->platform == NATIVE_PLATFORM_HOST
#endif
                ;
            native_linker_add_rpath(linker, native_is_portable_bundle()
                                               ? (shared_target_is_macos ? "@loader_path/../lib"
                                                                         : "$ORIGIN/../lib")
                                               : shared_dir);
        }
    }
    if (opts->link_vj_runtime) {
        // HOST-001: optional runtime archives are only part of a runtime-linked
        // artifact. Pure scalar native expressions must not inherit unrelated
        // device, timer, or actor archives from the host installation.
        if (include_graphics) {
            char raylib_archive_path[4096] = "";
            if (native_resolve_vj_raylib_archive(raylib_archive_path, sizeof(raylib_archive_path))) {
                native_linker_add_archive(linker, raylib_archive_path);
            }
        }
        char libuv_archive_path[4096] = "";
        if (native_resolve_vj_libuv_archive(libuv_archive_path, sizeof(libuv_archive_path))) {
            native_linker_add_archive(linker, libuv_archive_path);
        }
        // CAF is an optional mailbox backend. Do not add it to every native
        // executable: its static registration graph creates process-start
        // work even when the application never imports std/mailbox. A
        // mailbox-capable link must add this archive through its explicit
        // capability closure; the ordinary HTTP/runtime path stays CAF-free.
    }
    for (size_t i = 0; i < runtime_obj_count; i++) {
        if (runtime_objs[i]) {
            native_linker_add_object(linker, runtime_objs[i]);
        }
    }
    if (runtime_obj_count > 0 || (!use_shared_runtime && runtime_archive && runtime_archive[0] != '\0') ||
        use_shared_runtime) {
        if (!native_is_portable_bundle()) {
            char libsodium_archive[4096] = "";
            if (native_resolve_release_vendor_archive(opts->platform, "libsodium/lib/libsodium.a",
                                                      libsodium_archive, sizeof(libsodium_archive))) {
                native_linker_add_archive(linker, libsodium_archive);
            } else {
                *err = vj_heap_strdup("VJ native runtime is incomplete: missing target-matched libsodium archive");
                native_linker_destroy(linker);
                return false;
            }

            // `vj_native_markdown` lives in the runtime archive; retain the
            // extension-before-core order required by cmark-gfm static linking.
            char cmark_extensions[4096] = "";
            char cmark_core[4096] = "";
            if (!native_resolve_release_vendor_archive(opts->platform,
                                                       "cmark/lib/libcmark-gfm-extensions.a",
                                                       cmark_extensions, sizeof(cmark_extensions)) ||
                !native_resolve_release_vendor_archive(opts->platform,
                                                       "cmark/lib/libcmark-gfm.a",
                                                       cmark_core, sizeof(cmark_core))) {
                *err = vj_heap_strdup("VJ native runtime is incomplete: missing target-matched cmark-gfm archives");
                native_linker_destroy(linker);
                return false;
            }
            native_linker_add_archive(linker, cmark_extensions);
            native_linker_add_archive(linker, cmark_core);
        }
        char net_backend_archive[4096] = "";
        if (native_resolve_net_backend_archive(net_backend_archive, sizeof(net_backend_archive))) {
            native_linker_add_archive(linker, net_backend_archive);
            native_linker_add_shared_lib(linker, "z");
        }
        bool is_linux_target = opts->platform == NATIVE_PLATFORM_LINUX_X64 ||
                               opts->platform == NATIVE_PLATFORM_LINUX_ARM64;
#ifdef __linux__
        is_linux_target = is_linux_target || opts->platform == NATIVE_PLATFORM_HOST;
#endif
        native_linker_add_shared_lib(linker, "c++");
        if (is_linux_target) {
            native_linker_add_shared_lib(linker, "c");
            native_linker_add_shared_lib(linker, "pthread");
            native_linker_add_shared_lib(linker, "rt");
        }
        native_linker_add_shared_lib(linker, "m");
#ifndef _WIN32
        native_linker_add_shared_lib(linker, "dl");
#endif
        // raylib submodule (HOST-001) is linked via libvj_raylib.a.  Its
        // platform frameworks are optional: server/compiler artifacts must
        // not pay the dyld cost of GUI/audio frameworks when no raylib symbol
        // is referenced.  Graphics consumers request this closure explicitly.
        bool is_macos_target = opts->platform == NATIVE_PLATFORM_MACOS_X64 ||
                               opts->platform == NATIVE_PLATFORM_MACOS_ARM64;
#ifdef __APPLE__
        is_macos_target = is_macos_target || opts->platform == NATIVE_PLATFORM_HOST;
#endif
        if (include_graphics && is_macos_target) {
            native_linker_add_framework(linker, "OpenGL");
            native_linker_add_framework(linker, "Cocoa");
            native_linker_add_framework(linker, "IOKit");
            native_linker_add_framework(linker, "CoreVideo");
            native_linker_add_framework(linker, "CoreAudio");
            native_linker_add_framework(linker, "AudioToolbox");
            native_linker_add_framework(linker, "CoreFoundation");
            native_linker_add_framework(linker, "CoreGraphics");
            native_linker_add_framework(linker, "AppKit");
            native_linker_add_framework(linker, "Foundation");
            native_linker_add_shared_lib(linker, "objc");
        }
    }
    
    // Add library paths
    for (size_t i = 0; i < opts->library_path_count; i++) {
        native_linker_add_library_path(linker, opts->library_paths[i]);
    }
    
    // Add libraries
    for (size_t i = 0; i < opts->library_count; i++) {
        native_linker_add_shared_lib(linker, opts->libraries[i]);
    }
    
    // Add additional object files if specified
    for (size_t i = 0; i < opts->object_file_count; i++) {
        native_linker_add_object(linker, opts->object_files[i]);
    }
    
    // Perform linking
    bool const success = native_linker_link(linker, err);

    native_linker_destroy(linker);
    return success;
}

NativeCompileResult native_compile(NativeCompiler* compiler, IRModule* module) { // NOLINT(readability-function-size): LLVM/native compilation pipeline remains one ordered ownership transaction.
    NativeCompileResult r = {};
    r.success = false;
    double const t0 = now_ms();
    const char* const configured_output = compiler->opts.output_path;
    if (configured_output && native_try_load_cached_artifact(&compiler->opts, configured_output)) {
        native_pipeline_trace("artifact.cache.hit", configured_output);
        r.success = true;
        r.output_path = configured_output;
        r.stats.total_time_ms = now_ms() - t0;
        return r;
    }
    // Freeze the executable type graph only after closure lowering has made
    // its final changes to IR types and continuation spill layouts. Metadata
    // and LLVM operands must describe the same lowered module.
    for (IRFunction* function = module ? module->first_function : nullptr;
         function; function = function->next) {
        native_classify_stackless_candidate(function);
    }
    if (!native_closure_bind_lower(module)) {
        r.error_message = vj_heap_strdup("failed to lower captured closures for native codegen");
        return r;
    }
    for (IRFunction* function = module ? module->first_function : nullptr;
         function; function = function->next) {
        native_classify_stackless_candidate(function);
    }
    bool const embed_metadata = compiler->opts.output_type == NATIVE_OUTPUT_EXECUTABLE;
    BCModule* metadata_module = embed_metadata
                                    ? bc_emit_metadata_with_profile(
                                          module, compiler->opts.metadata_profile)
                                    : nullptr;
    bool const metadata_valid = metadata_module && metadata_module->metadata_size > 0 &&
                                bc_metadata_validate(metadata_module->metadata,
                                                     metadata_module->metadata_size);
    bool const metadata_registered = metadata_valid &&
                                     vj_metadata_register_artifact(
                                         metadata_module->metadata,
                                         metadata_module->metadata_size);
    if (embed_metadata && (!metadata_module || !metadata_valid || !metadata_registered)) {
        if (metadata_module) bc_module_destroy(metadata_module);
        r.error_message = vj_heap_strdup("failed to register native introspection metadata");
        return r;
    }
    if (embed_metadata && compiler->opts.metadata_sidecar_path &&
        !write_native_metadata_sidecar(compiler->opts.metadata_sidecar_path, metadata_module)) {
        bc_module_destroy(metadata_module);
        r.error_message = vj_heap_strdup("failed to write native introspection metadata sidecar");
        return r;
    }
    char metadata_source_path[4096] = "";
    bool metadata_source_compiled = false;
    if (embed_metadata) {
        const char* output = compiler->opts.output_path ? compiler->opts.output_path : "out";
        snprintf(metadata_source_path, sizeof(metadata_source_path),
                 "%s.introspection.cpp", output);
        if (!write_native_introspection_registration_source(metadata_source_path,
                                                            metadata_module)) {
            bc_module_destroy(metadata_module);
            r.error_message = vj_heap_strdup("failed to write native introspection metadata");
            return r;
        }
    }
    bc_module_destroy(metadata_module);
    native_pipeline_trace("start", compiler->opts.output_path ? compiler->opts.output_path : "<default output>");

    bool const needs_link = (compiler->opts.output_type == NATIVE_OUTPUT_EXECUTABLE ||
                             compiler->opts.output_type == NATIVE_OUTPUT_SHARED_LIB ||
                             compiler->opts.output_type == NATIVE_OUTPUT_STATIC_LIB);
    const char* const prebuilt_stdlib_path = compiler->opts.prebuilt_stdlib_object;
    const size_t prebuilt_stdlib_path_len = prebuilt_stdlib_path ? strlen(prebuilt_stdlib_path) : 0;
    const bool use_bitcode_lto = needs_link && compiler->opts.enable_lto &&
                                 prebuilt_stdlib_path_len > 3 &&
                                 strcmp(prebuilt_stdlib_path + prebuilt_stdlib_path_len - 3,
                                        ".bc") == 0;
    const char* base_out = compiler->opts.output_path ? compiler->opts.output_path : "out.o";
    char* obj_out = nullptr;
    if (needs_link) {
        size_t const len = strlen(base_out) + 8;
        obj_out = (char*)vj_heap_alloc(len);
        snprintf(obj_out, len, use_bitcode_lto ? "%s.tmp.bc" : "%s.tmp.o", base_out);
    } else {
        obj_out = vj_heap_strdup(base_out);
    }

    LLVMBackendConfig cfg = to_llvm_config(&compiler->opts);
    if (use_bitcode_lto) {
        cfg.output_type = LLVM_OUTPUT_LLVM_BC;
    }
    bool const llvm_cache_hit = native_try_load_cached_object(&compiler->opts, cfg.output_type, obj_out);
    LLVMBackend* be = nullptr;

    if (!llvm_cache_hit) {
        be = llvm_backend_create(&cfg);
        if (!be) {
            r.error_message = vj_heap_strdup("failed to init LLVM backend");
            vj_heap_free(obj_out);
            return r;
        }

        native_pipeline_trace("llvm.translate", "begin");
        double t1 = now_ms();
        if (!llvm_backend_translate_module(be, module)) {
            r.error_message = vj_heap_strdup(llvm_backend_get_error(be));
            llvm_backend_destroy(be);
            vj_heap_free(obj_out);
            return r;
        }
        r.stats.frontend_time_ms = now_ms() - t1;

        char* verify_error = nullptr;
        if (!llvm_backend_verify(be, &verify_error)) {
            r.error_message =
                verify_error ? vj_heap_strdup(verify_error) : vj_heap_strdup("LLVM verification failed");
            if (verify_error) {
                vj_heap_free(verify_error);
            }
            llvm_backend_destroy(be);
            vj_heap_free(obj_out);
            return r;
        }

        native_pipeline_trace("llvm.optimize", "begin");
        t1 = now_ms();
        if (!llvm_backend_optimize(be)) {
            r.error_message = vj_heap_strdup(llvm_backend_get_error(be));
            llvm_backend_destroy(be);
            vj_heap_free(obj_out);
            return r;
        }
        r.stats.opt_time_ms = now_ms() - t1;

        native_pipeline_trace("llvm.emit", "begin");
        t1 = now_ms();
        if (!llvm_backend_emit_code(be, obj_out)) {
            r.error_message = vj_heap_strdup(llvm_backend_get_error(be));
            vj_heap_free(obj_out);
            llvm_backend_destroy(be);
            return r;
        }
        r.stats.codegen_time_ms = now_ms() - t1;
        r.stats.instructions_after_opt = be->stats.instructions_generated;
        native_save_cached_object(&compiler->opts, cfg.output_type, obj_out);
    }

    if (be) {
        llvm_backend_destroy(be);
    }
    
    // Link if requested
    if (needs_link) {
        native_pipeline_trace("link", "begin");
        double const t1 = now_ms();
        char* err = nullptr;
        const bool portable_bundle = native_is_portable_bundle();
        
        // Locate VJ native runtime by walking up from cwd until we hit root.
        static char rt_walk_buf[4096];
        const char* rt_src = nullptr;
        if (!portable_bundle) {
            char cwd[4096];
            if (getcwd(cwd, sizeof(cwd))) {
                char dir[4096];
                snprintf(dir, sizeof(dir), "%s", cwd);
                while (rt_src == nullptr) {
                    snprintf(rt_walk_buf, sizeof(rt_walk_buf),
                             "%s/src/runtime/vj_native_runtime.cpp", dir);
                    if (access(rt_walk_buf, R_OK) == 0) {
                        rt_src = rt_walk_buf;
                        break;
                    }
                    // Stop at filesystem root
                    if (dir[0] == '/' && dir[1] == '\0') break;
                    // Go up one level
                    char* slash = strrchr(dir, '/');
                    if (!slash) break;
                    if (slash == dir) { dir[1] = '\0'; } // keep the leading /
                    else              { *slash = '\0'; }
                }
            }
        }
        // Also search relative to the vj executable (covers installed/arbitrary cwd)
        static char exec_rel_rt[4096];
        if (!portable_bundle && !rt_src) {
            const char* exec_dir = get_executable_dir();
            if (exec_dir) {
                snprintf(exec_rel_rt, sizeof(exec_rel_rt),
                         "%s/../../src/runtime/vj_native_runtime.cpp", exec_dir);
                if (access(exec_rel_rt, R_OK) == 0) rt_src = exec_rel_rt;
            }
        }
        
        // Compile runtime to object if found
        /* -fno-sanitize=all prevents UBSan/TSan instrumentation that produces
         * unresolvable __ubsan_* symbols at link time. */
        const char* san_flag = "-fno-sanitize=all";
        char* runtime_objs[128] = {nullptr};
        size_t runtime_obj_count = 0;
        char runtime_archive_path[4096] = "";
        const char* runtime_archive = nullptr;
        if (compiler->opts.link_vj_runtime &&
            native_resolve_vj_native_link_archive(runtime_archive_path, sizeof(runtime_archive_path))) {
            runtime_archive = runtime_archive_path;
        }
        if (compiler->opts.link_vj_runtime && portable_bundle && !runtime_archive) {
            r.error_message = vj_heap_strdup(
                "portable VJ distribution is incomplete: missing lib/libvj_native_link.a");
            r.stats.total_time_ms = now_ms() - t0;
            vj_heap_free(obj_out);
            return r;
        }
        if (rt_src && compiler->opts.link_vj_runtime && !runtime_archive) {
            // Determine the target triple for cross-compilation.
            const char* rt_triple  = nullptr;
            switch (compiler->opts.platform) {
                case NATIVE_PLATFORM_LINUX_X64:
                    rt_triple = "x86_64-unknown-linux-gnu"; break;
                case NATIVE_PLATFORM_LINUX_ARM64:
                    rt_triple = "aarch64-unknown-linux-gnu"; break;
                case NATIVE_PLATFORM_MACOS_X64:
                    rt_triple = "x86_64-apple-macosx10.15.0"; break;
                case NATIVE_PLATFORM_MACOS_ARM64:
                    rt_triple = "aarch64-apple-macosx11.0.0"; break;
                case NATIVE_PLATFORM_WINDOWS_X64:
                    rt_triple = "x86_64-pc-windows-msvc"; break;
                case NATIVE_PLATFORM_WASM:
                default:
                    // WASM doesn't use the VJ native runtime (no libc).
                    // Skip runtime compilation entirely, as with host fallback.
                    rt_triple = nullptr; break;
            }

            std::vector<std::string> runtime_path_storage;
            runtime_path_storage.reserve(128);
            const char* source_root = get_source_root();
            auto resolve_runtime_path = [&](const char* relative) -> const char* {
                if (!relative || relative[0] == '\0' || relative[0] == '/') return relative;
                runtime_path_storage.emplace_back(
                    source_root ? std::string(source_root) + "/" + relative : relative);
                return runtime_path_storage.back().c_str();
            };
            auto include_flag = [&](const char* relative) -> const char* {
                runtime_path_storage.emplace_back(
                    "-I" + (source_root ? std::string(source_root) + "/" + relative
                                         : std::string(relative)));
                return runtime_path_storage.back().c_str();
            };

            const RuntimeSourceSpec runtime_sources[] = {
                {rt_src, ".runtime.o", true},
                {resolve_runtime_path("src/workflow/ir/workflow_ir.cpp"), ".runtime_workflow_ir.o", true},
                {resolve_runtime_path("src/workflow/runtime/structured_runtime.cpp"), ".runtime_workflow_runtime.o", true},
                {resolve_runtime_path("src/workflow/runtime/workflow_native.cpp"), ".runtime_workflow_native.o", true},
                {resolve_runtime_path("src/runtime/vj_native_db.cpp"), ".runtime_db.o", true},
                {resolve_runtime_path("src/stdlib/json.cpp"), ".runtime_json.o", true},
                {resolve_runtime_path("src/stdlib/db.cpp"), ".runtime_db_core.o", true},
                {resolve_runtime_path("src/stdlib/db_sqlite.cpp"), ".runtime_db_sqlite.o", true},
                {resolve_runtime_path("src/vendor/sqlite/sqlite3.c"), ".runtime_sqlite3.o", false},
            };

            const char* runtime_include_flags = include_flag("src/vendor/sqlite");
            const char* utf8proc_flags = "";
            static char utf8proc_flag_buf[128] = "";
            const char* utf8proc_src = resolve_runtime_path("src/vendor/utf8proc/utf8proc.c");
            if (access(utf8proc_src, R_OK) == 0) {
                snprintf(utf8proc_flag_buf, sizeof utf8proc_flag_buf,
                         "-DVJ_USE_UTF8PROC=1 %s", include_flag("src/vendor/utf8proc"));
                utf8proc_flags = utf8proc_flag_buf;
            }

            const char* crypto_flags = "";
            static char crypto_flag_buf[512] = "";
            const char* libsodium_header = resolve_runtime_path(
                "src/vendor/libsodium/zig-out/include/sodium.h");
            const char* mbedtls_header = resolve_runtime_path("src/vendor/mbedtls/include/mbedtls/aes.h");
            bool const crypto_available =
                access(libsodium_header, R_OK) == 0 && access(mbedtls_header, R_OK) == 0;
            if (crypto_available) {
                snprintf(crypto_flag_buf, sizeof crypto_flag_buf,
                         "-DVJ_USE_LIBSODIUM=1 -DVJ_USE_MBEDTLS=1 "
                         "%s %s %s %s "
                         "-DMBEDTLS_CONFIG_FILE=\\\"vj_mbedtls_config.hpp\\\" "
                         "%s %s %s -DMUUID_BUILDING_MUUID=1",
                         include_flag("src/vendor/libsodium/zig-out/include"),
                         include_flag("src/vendor/mbedtls/include"),
                         include_flag("src/vendor/mbedtls/library"), include_flag("src/stdlib"),
                         include_flag("third_party/vendor/libbcrypt"),
                         include_flag("third_party/vendor/libbcrypt/crypt_blowfish"),
                         include_flag("third_party/vendor/modern-uuid/inc"));
                crypto_flags = crypto_flag_buf;
            }

            const char* markdown_flags = "";
            static char markdown_flag_buf[256] = "";
            const char* cmark_header = resolve_runtime_path("third_party/vendor/cmark-gfm/src/cmark-gfm.h");
            bool const markdown_available = access(cmark_header, R_OK) == 0;
            if (markdown_available) {
                snprintf(markdown_flag_buf, sizeof markdown_flag_buf,
                         "%s %s", include_flag("third_party/vendor/cmark-gfm/src"),
                         include_flag("third_party/vendor/cmark-gfm/extensions"));
                markdown_flags = markdown_flag_buf;
            }

            const char* net_flags = "";
            static char net_flag_buf[2048] = "";
            const char* libuv_header = resolve_runtime_path("third_party/vendor/libuv/include/uv.h");
            bool const net_available = access(libuv_header, R_OK) == 0;
            if (net_available) {
                snprintf(net_flag_buf, sizeof net_flag_buf,
                         "-DVJ_HAS_LIBUV=1 "
                         "%s %s %s %s",
                         include_flag("third_party/vendor/libuv/include"),
                         include_flag("third_party/vendor/libuv/src"),
                         include_flag("third_party/vendor/zlib"),
                         include_flag("src/vendor/yyjson/src"));
                net_flags = net_flag_buf;
                char net_backend_probe[4096] = "";
                if (!native_resolve_net_backend_archive(net_backend_probe, sizeof(net_backend_probe))) {
                    r.error_message = vj_heap_strdup(
                        "VJ native runtime is incomplete: missing libnet_backend.a. "
                        "Rebuild VJ itself before running vj build.");
                    r.stats.total_time_ms = now_ms() - t0;
                    vj_heap_free(obj_out);
                    return r;
                }
            }

            static char compile_flags_buf[1536] = "";
            snprintf(compile_flags_buf, sizeof compile_flags_buf, "%s %s %s %s %s -DVJ_NATIVE_REGEX_ABI",
                     runtime_include_flags, utf8proc_flags, crypto_flags, markdown_flags,
                     net_flags);
            const char* compile_flags = compile_flags_buf;

            std::vector<RuntimeSourceSpec> all_runtime_specs;
            std::vector<std::string> dynamic_suffixes;
            bool specs_ok = true;
            auto push_required = [&](const char* path, const char* suffix, bool is_cpp) {
                if (!path || access(path, R_OK) != 0) {
                    specs_ok = false;
                    return;
                }
                all_runtime_specs.push_back({path, suffix, is_cpp});
            };
            auto push_optional = [&](const char* path, const char* suffix, bool is_cpp) {
                if (!path || access(path, R_OK) != 0) {
                    return;
                }
                all_runtime_specs.push_back({path, suffix, is_cpp});
            };
            auto push_spec_dyn = [&](const char* path, const char* suffix_fmt, size_t idx,
                                     bool is_cpp) {
                if (!path || access(path, R_OK) != 0) {
                    return;
                }
                char suffix[48];
                snprintf(suffix, sizeof(suffix), suffix_fmt, idx);
                dynamic_suffixes.emplace_back(suffix);
                all_runtime_specs.push_back(
                    {path, dynamic_suffixes.back().c_str(), is_cpp});
            };

            for (const RuntimeSourceSpec& spec : runtime_sources) {
                push_required(spec.path, spec.suffix, spec.is_cpp);
            }
            if (embed_metadata && metadata_source_path[0] != '\0') {
                all_runtime_specs.push_back(
                    {metadata_source_path, ".runtime_introspection.o", true});
            }
            if (!net_available) {
                push_optional("src/vendor/yyjson/src/yyjson.c", ".runtime_yyjson.o", false);
            }
            if (utf8proc_flags[0] != '\0') {
                push_optional(utf8proc_src, ".runtime_utf8proc.o", false);
            }
            if (crypto_available) {
                const RuntimeSourceSpec crypto_sources[] = {
                    {"src/runtime/vj_native_crypto.cpp", ".runtime_crypto.o", true},
                    {"src/stdlib/crypto_bcrypt.cpp", ".runtime_crypto_bcrypt.o", true},
                    {"src/stdlib/crypto.cpp", ".runtime_crypto_core.o", true},
                    {"src/stdlib/crypto_third_party.cpp", ".runtime_crypto_tp.o", true},
                    {"src/stdlib/crypto_mbedtls.cpp", ".runtime_crypto_mbedtls.o", true},
                    {"src/stdlib/crypto_jwt.cpp", ".runtime_crypto_jwt.o", true},
                    {"src/stdlib/modern_uuid_bridge.cpp", ".runtime_crypto_muuid_bridge.o", true},
                    {"third_party/vendor/libbcrypt/bcrypt.c", ".runtime_bcrypt.o", false},
                    {"third_party/vendor/libbcrypt/crypt_blowfish/crypt_blowfish.c",
                     ".runtime_bcrypt_bf.o", false},
                    {"third_party/vendor/libbcrypt/crypt_blowfish/crypt_gensalt.c",
                     ".runtime_bcrypt_gs.o", false},
                    {"third_party/vendor/libbcrypt/crypt_blowfish/wrapper.c",
                     ".runtime_bcrypt_wrap.o", false},
                };
                for (const RuntimeSourceSpec& spec : crypto_sources) {
                    push_optional(spec.path, spec.suffix, spec.is_cpp);
                }
                static const char* const modern_uuid_cpp_sources[] = {
                    "third_party/vendor/modern-uuid/src/nanoid.cpp",
                    "third_party/vendor/modern-uuid/src/uuid.cpp",
                    "third_party/vendor/modern-uuid/src/random_generator.cpp",
                    "third_party/vendor/modern-uuid/src/clocks.cpp",
                    "third_party/vendor/modern-uuid/src/node_id.cpp",
                    "third_party/vendor/modern-uuid/src/ulid.cpp",
                    "third_party/vendor/modern-uuid/src/cuid2.cpp",
                };
                static const char* const modern_uuid_c_sources[] = {
                    "third_party/vendor/modern-uuid/src/external/md5.c",
                    "third_party/vendor/modern-uuid/src/external/sha1.c",
                    "third_party/vendor/modern-uuid/src/external/sha3.c",
                };
                for (size_t mi = 0; mi < sizeof(modern_uuid_cpp_sources) / sizeof(modern_uuid_cpp_sources[0]);
                     mi++) {
                    push_spec_dyn(modern_uuid_cpp_sources[mi], ".runtime_muuid_cpp_%zu.o", mi, true);
                }
                for (size_t mi = 0; mi < sizeof(modern_uuid_c_sources) / sizeof(modern_uuid_c_sources[0]);
                     mi++) {
                    push_spec_dyn(modern_uuid_c_sources[mi], ".runtime_muuid_c_%zu.o", mi, false);
                }
                static const char* const mbedtls_sources[] = {
                    "src/vendor/mbedtls/library/bignum.c",
                    "src/vendor/mbedtls/library/bignum_core.c",
                    "src/vendor/mbedtls/library/bignum_mod.c",
                    "src/vendor/mbedtls/library/bignum_mod_raw.c",
                    "src/vendor/mbedtls/library/constant_time.c",
                    "src/vendor/mbedtls/library/md5.c",
                    "src/vendor/mbedtls/library/sha1.c",
                    "src/vendor/mbedtls/library/sha256.c",
                    "src/vendor/mbedtls/library/sha512.c",
                    "src/vendor/mbedtls/library/asn1parse.c",
                    "src/vendor/mbedtls/library/asn1write.c",
                    "src/vendor/mbedtls/library/base64.c",
                    "src/vendor/mbedtls/library/pem.c",
                    "src/vendor/mbedtls/library/pk.c",
                    "src/vendor/mbedtls/library/pk_wrap.c",
                    "src/vendor/mbedtls/library/pkparse.c",
                    "src/vendor/mbedtls/library/pk_ecc.c",
                    "src/vendor/mbedtls/library/ecp.c",
                    "src/vendor/mbedtls/library/ecp_curves.c",
                    "src/vendor/mbedtls/library/ecp_curves_new.c",
                    "src/vendor/mbedtls/library/ecdsa.c",
                    "src/vendor/mbedtls/library/aes.c",
                    "src/vendor/mbedtls/library/cipher.c",
                    "src/vendor/mbedtls/library/cipher_wrap.c",
                    "src/vendor/mbedtls/library/md.c",
                    "src/vendor/mbedtls/library/hkdf.c",
                    "src/vendor/mbedtls/library/oid.c",
                    "src/vendor/mbedtls/library/pkcs5.c",
                    "src/vendor/mbedtls/library/rsa.c",
                    "src/vendor/mbedtls/library/rsa_alt_helpers.c",
                    "src/vendor/mbedtls/library/platform.c",
                    "src/vendor/mbedtls/library/platform_util.c",
                    "src/vendor/mbedtls/library/error.c",
                    "src/vendor/mbedtls/library/version.c",
                    "src/vendor/mbedtls/library/version_features.c",
                };
                for (size_t mi = 0; mi < sizeof(mbedtls_sources) / sizeof(mbedtls_sources[0]); mi++) {
                    push_spec_dyn(mbedtls_sources[mi], ".runtime_mbedtls_%zu.o", mi, false);
                }
            }
            if (markdown_available) {
                push_optional("src/runtime/vj_native_markdown.cpp", ".runtime_markdown.o", true);
                static const char* const cmark_core_sources[] = {
                    "third_party/vendor/cmark-gfm/src/arena.c",
                    "third_party/vendor/cmark-gfm/src/blocks.c",
                    "third_party/vendor/cmark-gfm/src/buffer.c",
                    "third_party/vendor/cmark-gfm/src/cmark.c",
                    "third_party/vendor/cmark-gfm/src/cmark_ctype.c",
                    "third_party/vendor/cmark-gfm/src/commonmark.c",
                    "third_party/vendor/cmark-gfm/src/footnotes.c",
                    "third_party/vendor/cmark-gfm/src/houdini_href_e.c",
                    "third_party/vendor/cmark-gfm/src/houdini_html_e.c",
                    "third_party/vendor/cmark-gfm/src/houdini_html_u.c",
                    "third_party/vendor/cmark-gfm/src/html.c",
                    "third_party/vendor/cmark-gfm/src/inlines.c",
                    "third_party/vendor/cmark-gfm/src/iterator.c",
                    "third_party/vendor/cmark-gfm/src/latex.c",
                    "third_party/vendor/cmark-gfm/src/linked_list.c",
                    "third_party/vendor/cmark-gfm/src/man.c",
                    "third_party/vendor/cmark-gfm/src/map.c",
                    "third_party/vendor/cmark-gfm/src/node.c",
                    "third_party/vendor/cmark-gfm/src/plaintext.c",
                    "third_party/vendor/cmark-gfm/src/plugin.c",
                    "third_party/vendor/cmark-gfm/src/references.c",
                    "third_party/vendor/cmark-gfm/src/registry.c",
                    "third_party/vendor/cmark-gfm/src/render.c",
                    "third_party/vendor/cmark-gfm/src/scanners.c",
                    "third_party/vendor/cmark-gfm/src/syntax_extension.c",
                    "third_party/vendor/cmark-gfm/src/utf8.c",
                    "third_party/vendor/cmark-gfm/src/xml.c",
                };
                static const char* const cmark_extension_sources[] = {
                    "third_party/vendor/cmark-gfm/extensions/autolink.c",
                    "third_party/vendor/cmark-gfm/extensions/core-extensions.c",
                    "third_party/vendor/cmark-gfm/extensions/ext_scanners.c",
                    "third_party/vendor/cmark-gfm/extensions/strikethrough.c",
                    "third_party/vendor/cmark-gfm/extensions/table.c",
                    "third_party/vendor/cmark-gfm/extensions/tagfilter.c",
                    "third_party/vendor/cmark-gfm/extensions/tasklist.c",
                };
                for (size_t ci = 0; ci < sizeof(cmark_core_sources) / sizeof(cmark_core_sources[0]);
                     ci++) {
                    push_spec_dyn(cmark_core_sources[ci], ".runtime_cmark_%zu.o", ci, false);
                }
                for (size_t ei = 0; ei < sizeof(cmark_extension_sources) / sizeof(cmark_extension_sources[0]);
                     ei++) {
                    push_spec_dyn(cmark_extension_sources[ei], ".runtime_cmark_ext_%zu.o", ei, false);
                }
            }

            push_optional("src/runtime/vj_native_regex.cpp", ".runtime_regex_native.o", true);
            push_optional("src/stdlib/regex.cpp", ".runtime_regex_engine.o", true);

            RuntimeCompileCtx rt_ctx = {base_out,       rt_triple,     compile_flags,
                                        san_flag,        runtime_objs,
                                        &runtime_obj_count,
                                        sizeof(runtime_objs) / sizeof(runtime_objs[0])};
            bool const runtime_ok =
                specs_ok && compile_runtime_sources_parallel(&rt_ctx, all_runtime_specs.data(),
                                                             all_runtime_specs.size(),
                                                             compiler->opts.job_count);
            if (!runtime_ok) {
                if (r.diagnostics.message_count == 0) {
                    append_diag(&r,
                                rt_triple
                                    ? "Warning: Failed to cross-compile VJ native runtime bundle"
                                    : "Warning: Failed to compile VJ native runtime bundle");
                }
                for (size_t i = 0; i < runtime_obj_count; i++) {
                    unlink(runtime_objs[i]);
                    vj_heap_free(runtime_objs[i]);
                    runtime_objs[i] = nullptr;
                }
                runtime_obj_count = 0;
            } else if (embed_metadata && metadata_source_path[0] != '\0') {
                metadata_source_compiled = true;
            }
        }

        if (embed_metadata && metadata_source_path[0] != '\0' &&
            !metadata_source_compiled) {
            RuntimeCompileCtx metadata_ctx = {base_out, nullptr, "", san_flag, runtime_objs,
                                              &runtime_obj_count,
                                              sizeof(runtime_objs) / sizeof(runtime_objs[0])};
            RuntimeSourceSpec metadata_spec = {metadata_source_path,
                                               ".runtime_introspection.o", true};
            char* metadata_object = nullptr;
            if (!compile_one_runtime_source(&metadata_ctx, metadata_spec, &metadata_object) ||
                !metadata_object) {
                r.error_message = vj_heap_strdup(
                    "failed to retain native introspection metadata object");
                vj_heap_free(obj_out);
                return r;
            }
            runtime_objs[runtime_obj_count++] = metadata_object;
            metadata_source_compiled = true;
        }
        if (metadata_source_path[0] != '\0') unlink(metadata_source_path);

        // WASM cross-compile fast-path: link with wasm-ld.
        // WASM modules don't use the VJ native runtime (no libc printf etc.).
        // We produce a standalone .wasm with exported functions.
        if (compiler->opts.platform == NATIVE_PLATFORM_WASM) {
            // Skip the native runtime for WASM — it requires libc symbols
            // (printf, malloc, ...) that are not available in bare WASM.
            for (size_t i = 0; i < runtime_obj_count; i++) {
                if (runtime_objs[i]) {
                    unlink(runtime_objs[i]);
                    vj_heap_free(runtime_objs[i]);
                    runtime_objs[i] = nullptr;
                }
            }
            runtime_obj_count = 0;

            // ---- Collect WASM exports from IR module ----
            // Use explicit --export=<name> per user-defined function so that
            // --gc-sections can strip the broken main()/__original_main.
            // Skip internal/declaration/external functions and main entry.
            char export_flags[4096] = "";
            size_t eflag_pos = 0;
            if (compiler->opts.wasm_exports && compiler->opts.wasm_export_count > 0) {
                // User explicitly listed exports — use those
                for (size_t ei = 0; ei < compiler->opts.wasm_export_count; ei++) {
                    int const n =
                        snprintf(export_flags + eflag_pos, sizeof(export_flags) - eflag_pos,
                                 "--export=%s ", compiler->opts.wasm_exports[ei]);
                    if (n > 0) eflag_pos += (size_t)n;
                }
            } else if (module) {
                // Auto-detect from IR: export every non-main, non-internal function
                for (auto function_view = vj::IRModuleView{module}.first_function(); function_view;
                     function_view = function_view.next()) {
                    auto const function_name = function_view.name();
                    if (function_name.empty()) continue;
                    if (function_view.is_declaration() || function_view.is_external()) continue;
                    // Skip main entry points (they have i64/i32 type mismatch in WASM)
                    if (function_name == "main") continue;
                    if (function_name == "__original_main") continue;
                    // Skip internal helpers starting with __
                    if (function_name.size() >= 2 && function_name[0] == '_' &&
                        function_name[1] == '_')
                        continue;
                    int const n =
                        snprintf(export_flags + eflag_pos, sizeof(export_flags) - eflag_pos,
                                 "--export=%s ", function_name.data());
                    if (n > 0) eflag_pos += (size_t)n;
                }
            }

            // Fall back to --export-dynamic if no specific exports found
            if (eflag_pos == 0) {
                snprintf(export_flags, sizeof(export_flags), "--export-dynamic ");
            }

            // Try wasm-ld directly (the proper path)
            bool wasm_linked = false;

            // Method 1: wasm-ld (LLD's WASM backend)
            std::vector<std::string> const wasm_probe = {"wasm-ld", "--version"};
            if (!wasm_linked && native_run_process(wasm_probe)) {
                std::vector<std::string> wasm_args = {"wasm-ld", "--no-entry"};
                native_append_flag_tokens(&wasm_args, export_flags);
                wasm_args.emplace_back("--allow-undefined");
                wasm_args.emplace_back("--gc-sections");
                wasm_args.emplace_back("-o");
                wasm_args.emplace_back(base_out);
                wasm_args.emplace_back(obj_out);
                wasm_linked = native_run_process(wasm_args);
            }

            if (wasm_linked) {
                r.stats.link_time_ms = now_ms() - t1;
                unlink(obj_out);
                r.success = true;
                r.output_path = compiler->opts.output_path;
                r.stats.total_time_ms = now_ms() - t0;
                vj_heap_free(obj_out);
                return r;
            }
            // Fall through to generic NativeLinker path
        }

        // Link the server/compiler closure without optional graphics first.
        // A raylib consumer is retried with the graphics closure only when
        // the lean link cannot satisfy its symbols.  This keeps capability
        // selection demand-driven while preserving raylib as a supported
        // native feature.
        bool linked = link_with_native_linker(&compiler->opts, obj_out, runtime_objs,
                                              runtime_obj_count, runtime_archive, false, &err);
        if (!linked && compiler->opts.link_vj_runtime) {
            if (err) {
                native_linker_free_error(err);
                err = nullptr;
            }
            linked = link_with_native_linker(&compiler->opts, obj_out, runtime_objs,
                                             runtime_obj_count, runtime_archive, true, &err);
        }
        if (!linked) {
            r.error_message = err ? err : vj_heap_strdup("link failed");
            if (vj_platform_getenv("VJ_KEEP_SPLIT_TEMPS") == nullptr) {
                unlink(obj_out);
            }
            vj_heap_free(obj_out);
            for (size_t i = 0; i < runtime_obj_count; i++) {
                if (runtime_objs[i]) {
                    unlink(runtime_objs[i]);
                    vj_heap_free(runtime_objs[i]);
                }
            }
            return r;
        }
        
        r.stats.link_time_ms = now_ms() - t1;
        unlink(obj_out); // Clean up temp object file
        for (size_t i = 0; i < runtime_obj_count; i++) {
            if (runtime_objs[i]) {
                unlink(runtime_objs[i]);
                vj_heap_free(runtime_objs[i]);
            }
        }
        native_save_cached_artifact(&compiler->opts, compiler->opts.output_path);
    }
    
    r.success = true;
    r.output_path = compiler->opts.output_path;
    r.stats.total_time_ms = now_ms() - t0;
    vj_heap_free(obj_out);
    return r;
}

NativeCompileResult native_compile_modules(NativeCompiler* compiler, IRModule** modules, size_t count, // NOLINT(readability-function-size): module aggregation and shared compiler ownership remain one pipeline transaction.
                                           const char** module_fingerprints) {
    if (count == 0) {
        NativeCompileResult r = {};
        r.error_message = vj_heap_strdup("no modules to compile");
        return r;
    }
    if (count == 1) {
        return native_compile(compiler, modules[0]);
    }

    /* Compile modules[1..count-1] to temporary object files, then compile
     * modules[0] with all of them added as extra link inputs.  This mirrors
     * the standard multi-TU compilation model used by every C/C++ compiler. */
    char** temp_objs = (char**)vj_heap_calloc(count - 1, sizeof(char*));
    if (!temp_objs) {
        NativeCompileResult r = {};
        r.error_message = vj_heap_strdup("out of memory");
        return r;
    }

    const char* base_out = compiler->opts.output_path ? compiler->opts.output_path : "out";
    NativeCompileResult fail_r = {};

    for (size_t i = 1; i < count; i++) {
        char tmp_path[512];
        snprintf(tmp_path, sizeof(tmp_path), "%s.module%zu.tmp.o", base_out, i);
        temp_objs[i - 1] = vj_heap_strdup(tmp_path);
    }

    struct SubModuleJob {
        NativeCompiler parent_copy;
        IRModule* module;
        char* tmp_path;
        const char* cache_fingerprint;
        bool success;
        char* error_message;
    };

    std::vector<SubModuleJob> jobs(count - 1);
    for (size_t i = 1; i < count; i++) {
        SubModuleJob& job = jobs[i - 1];
        job.parent_copy.opts = compiler->opts;
        job.parent_copy.cross = compiler->cross;
        job.parent_copy.has_cross = compiler->has_cross;
        job.parent_copy.opts.output_type = NATIVE_OUTPUT_OBJECT;
        job.parent_copy.opts.output_path = temp_objs[i - 1];
        job.cache_fingerprint = module_fingerprints ? module_fingerprints[i] : nullptr;
        if (job.cache_fingerprint && job.cache_fingerprint[0] != '\0' &&
            compiler->opts.incremental_cache_dir) {
            job.parent_copy.opts.cache_fingerprint = job.cache_fingerprint;
            job.parent_copy.opts.incremental_cache_dir = compiler->opts.incremental_cache_dir;
        } else {
            job.parent_copy.opts.cache_fingerprint = nullptr;
            job.parent_copy.opts.incremental_cache_dir = nullptr;
        }
        job.module = modules[i];
        job.tmp_path = temp_objs[i - 1];
        job.success = false;
        job.error_message = nullptr;
    }

    int workers = native_effective_job_count(compiler->opts.job_count);
    workers = std::min(workers, (int)(count - 1));

    auto run_sub_job = [](SubModuleJob* job) {
        NativeCompileResult sub = native_compile(&job->parent_copy, job->module);
        job->success = sub.success;
        job->error_message = sub.error_message;
        sub.error_message = nullptr;
        native_compile_result_free(&sub);
    };

    if (workers <= 1) {
        for (auto& job : jobs) {
            run_sub_job(&job);
            if (!job.success) {
                fail_r.error_message = job.error_message
                    ? job.error_message
                    : vj_heap_strdup("sub-module compile failed");
                if (job.error_message) {
                    job.error_message = nullptr;
                }
                for (size_t j = 0; j < count - 1; j++) {
                    unlink(temp_objs[j]);
                    vj_heap_free(temp_objs[j]);
                }
                vj_heap_free(temp_objs);
                for (auto& job : jobs) {
                    vj_heap_free(job.error_message);
                }
                return fail_r;
            }
        }
    } else {
        std::atomic<size_t> next_job{0};
        std::atomic<bool> failed{false};
        std::vector<std::thread> threads;
        threads.reserve((size_t)workers);
        for (int t = 0; t < workers; t++) {
            threads.emplace_back([&]() {
                while (!failed.load()) {
                    size_t const idx = next_job.fetch_add(1);
                    if (idx >= jobs.size()) {
                        return;
                    }
                    run_sub_job(&jobs[idx]);
                    if (!jobs[idx].success) {
                        failed.store(true);
                        return;
                    }
                }
            });
        }
        for (auto& th : threads) {
            th.join();
        }
        if (failed.load()) {
            for (auto& job : jobs) {
                if (!job.success) {
                    fail_r.error_message = job.error_message
                        ? job.error_message
                        : vj_heap_strdup("sub-module compile failed");
                    job.error_message = nullptr;
                    break;
                }
            }
            if (!fail_r.error_message) {
                fail_r.error_message = vj_heap_strdup("sub-module compile failed");
            }
            for (size_t j = 0; j < count - 1; j++) {
                unlink(temp_objs[j]);
                vj_heap_free(temp_objs[j]);
            }
            vj_heap_free(temp_objs);
            for (auto& job : jobs) {
                vj_heap_free(job.error_message);
            }
            return fail_r;
        }
    }

    for (auto& job : jobs) {
        vj_heap_free(job.error_message);
    }

    /* Build a combined object-file list: existing extras + newly compiled modules. */
    size_t const extra = count - 1;
    const char** saved_obj_files = compiler->opts.object_files;
    size_t const saved_obj_count = compiler->opts.object_file_count;

    const char** combined = (const char**)vj_heap_calloc(saved_obj_count + extra, sizeof(const char*));
    if (!combined) {
        for (size_t i = 0; i < extra; i++) { unlink(temp_objs[i]); vj_heap_free(temp_objs[i]); }
        vj_heap_free(temp_objs);
        NativeCompileResult r = {};
        r.error_message = vj_heap_strdup("out of memory");
        return r;
    }
    for (size_t i = 0; i < saved_obj_count; i++) combined[i]                  = saved_obj_files[i];
    for (size_t i = 0; i < extra;           i++) combined[saved_obj_count + i] = temp_objs[i];

    compiler->opts.object_files      = combined;
    compiler->opts.object_file_count = saved_obj_count + extra;

    const char* saved_cache_fingerprint = compiler->opts.cache_fingerprint;
    const char* saved_cache_dir = compiler->opts.incremental_cache_dir;
    if (module_fingerprints && module_fingerprints[0] && module_fingerprints[0][0] != '\0' &&
        saved_cache_dir) {
        compiler->opts.cache_fingerprint = module_fingerprints[0];
    }

    std::vector<std::string> startup_initializer_names;
    std::vector<const char*> startup_initializer_symbols;
    startup_initializer_names.reserve(extra);
    startup_initializer_symbols.reserve(extra);
    for (size_t i = 1; i < count; ++i) {
        if (!modules[i] || !modules[i]->name || modules[i]->name[0] == '\0') continue;
        startup_initializer_names.emplace_back(modules[i]->name);
        startup_initializer_names.back().append("::__vj_module_init");
    }
    for (const std::string& name : startup_initializer_names) {
        startup_initializer_symbols.push_back(name.c_str());
    }
    const char* const* saved_startup_symbols = compiler->opts.startup_initializer_symbols;
    size_t const saved_startup_count = compiler->opts.startup_initializer_symbol_count;
    compiler->opts.startup_initializer_symbols = startup_initializer_symbols.data();
    compiler->opts.startup_initializer_symbol_count = startup_initializer_symbols.size();
    NativeCompileResult r = native_compile(compiler, modules[0]);

    compiler->opts.startup_initializer_symbols = saved_startup_symbols;
    compiler->opts.startup_initializer_symbol_count = saved_startup_count;
    compiler->opts.cache_fingerprint = saved_cache_fingerprint;

    /* Restore the original object-file list */
    compiler->opts.object_files      = saved_obj_files;
    compiler->opts.object_file_count = saved_obj_count;

    bool const keep_split_temps = vj_platform_getenv("VJ_KEEP_SPLIT_TEMPS") != nullptr;
    if (r.success || !keep_split_temps) {
        for (size_t i = 0; i < extra; i++) {
            unlink(temp_objs[i]);
            vj_heap_free(temp_objs[i]);
        }
    } else {
        for (size_t i = 0; i < extra; i++) {
            vj_heap_free(temp_objs[i]);
        }
    }
    vj_heap_free(temp_objs);
    vj_heap_free(const_cast<void*>(reinterpret_cast<const void*>(combined)));

    return r;
}

NativeCompileResult native_compile_file(NativeCompiler* compiler, const char* source_path) {
    NativeCompileResult r = {};

    /* Read the entire source file into memory. */
    FILE* f = fopen(source_path, "rb");
    if (!f) {
        char msg[512];
        snprintf(msg, sizeof(msg), "cannot open file: %s", source_path);
        r.error_message = vj_heap_strdup(msg);
        return r;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        r.error_message = vj_heap_strdup("cannot seek source file");
        return r;
    }
    long const file_size = ftell(f);
    if (file_size < 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        r.error_message = vj_heap_strdup("cannot determine source file size");
        return r;
    }
    size_t const source_size = static_cast<size_t>(file_size);
    char* source = (char*)vj_heap_alloc(source_size + 1);
    if (!source) {
        fclose(f);
        r.error_message = vj_heap_strdup("out of memory reading source file");
        return r;
    }
    if (source_size > 0 && fread(source, source_size, 1, f) != 1) {
        fclose(f);
        vj_heap_free(source);
        r.error_message = vj_heap_strdup("cannot read source file");
        return r;
    }
    source[source_size] = '\0';
    fclose(f);

    r = native_compile_string(compiler, source, source_path);
    vj_heap_free(source);
    return r;
}

NativeCompileResult native_compile_string(NativeCompiler* compiler, const char* source, const char* filename) { // NOLINT(readability-function-size): source parsing, lowering, and native emission share one arena/lifetime transaction.
    NativeCompileResult r = {};

    Arena* arena = arena_create(static_cast<size_t>(4ULL * 1024ULL * 1024ULL)); /* 4 MB parse arena */
    if (!arena) {
        r.error_message = vj_heap_strdup("out of memory creating parse arena");
        return r;
    }

    const char* fname = filename ? filename : "<string>";

    /* --- Lex + Parse --- */
    Preprocessor* pp = preprocessor_create(arena);
    if (pp) preprocessor_add_predefined_macros(pp, fname);
    vj::parser::ParserSession* parser_session =
        vj::parser::ParserSession::create(source, arena, pp);
    ASTProgram* ast = parser_session ? parser_session->parse_program() : nullptr;

    if (!parser_session || parser_session->has_errors() || !ast) {
        char errbuf[512];
        snprintf(errbuf, sizeof(errbuf), "parse error in %s", fname);
        r.error_message = vj_heap_strdup(errbuf);
        arena_destroy(arena);
        return r;
    }

    /* --- Semantic Analysis --- */
    TypeContext* type_ctx = (TypeContext*)arena_alloc(arena, sizeof(TypeContext));
    if (!type_ctx || !type_context_init(type_ctx, arena)) {
        r.error_message = vj_heap_strdup("failed to initialize type context");
        arena_destroy(arena);
        return r;
    }

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, type_ctx, arena);
    if (!analyzer) {
        r.error_message = vj_heap_strdup("failed to create semantic analyzer");
        arena_destroy(arena);
        return r;
    }
    semantic_register_builtins(analyzer);
    if (pp) {
        Type* any_type = type_any(type_ctx);
        for (size_t m = 0; m < pp->macro_capacity; m++) {
            if (pp->macros[m] && pp->macros[m]->name) {
                SourceLocation const macro_loc =
                    source_location_create(fname, pp->macros[m]->line, 1, 0);
                Symbol* msym = symbol_table_define(
                    analyzer->symbol_table, pp->macros[m]->name,
                    pp->macros[m]->is_function_like ? SYMBOL_FUNCTION : SYMBOL_VARIABLE,
                    SYMBOL_FLAG_BUILTIN | SYMBOL_FLAG_EXPORTED, macro_loc);
                if (msym) {
                    symbol_mark_initialized(msym);
                    msym->type = any_type;
                }
            }
        }
    }
    bool const sem_ok = semantic_analyze(analyzer, ast);
    if (!sem_ok || analyzer->has_errors) {
        char errbuf[512];
        snprintf(errbuf, sizeof(errbuf), "semantic error in %s", fname);
        r.error_message = vj_heap_strdup(errbuf);
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        return r;
    }

    VjWorkflowIr* workflow = nullptr;
    if (compiler->opts.workflow_entry && compiler->opts.workflow_entry[0] != '\0') {
        VjWorkflowCompileResult workflow_result{};
        const VjWorkflowCompileContext workflow_context{
            static_cast<VJModuleLoader*>(analyzer->module_loader), fname};
        workflow = vj_workflow_compile_program_with_context(
            ast, compiler->opts.workflow_entry, strlen(compiler->opts.workflow_entry),
            &workflow_context, &workflow_result);
        if (!workflow) {
            char errbuf[512];
            snprintf(errbuf, sizeof(errbuf),
                     "workflow native entry '%s' cannot be lowered (error %d at statement %zu)",
                     compiler->opts.workflow_entry, workflow_result.error,
                     workflow_result.statement_index);
            r.error_message = vj_heap_strdup(errbuf);
            semantic_analyzer_destroy(analyzer);
            arena_destroy(arena);
            return r;
        }
    }

    /* --- IR Generation --- */
    IRBuilder* ir_builder = ir_builder_create(fname);
    if (!ir_builder) {
        r.error_message = vj_heap_strdup("failed to create IR builder");
        vj_workflow_ir_destroy(workflow);
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        return r;
    }
    if (workflow) {
        ir_builder_set_excluded_function(ir_builder, compiler->opts.workflow_entry,
                                         strlen(compiler->opts.workflow_entry));
    }
    bool const ir_ok =
        ir_builder_build_program(ir_builder, ast, analyzer->symbol_table, analyzer->module_loader);
    if (!ir_ok || ir_builder_has_error(ir_builder)) {
        const char* ir_err = ir_builder_get_error(ir_builder);
        r.error_message = vj_heap_strdup(ir_err ? ir_err : "IR generation failed");
        vj_workflow_ir_destroy(workflow);
        ir_builder_destroy(ir_builder);
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        return r;
    }

    /* --- Native Compilation --- */
    IRModule* module = ir_builder_get_module(ir_builder);
    if (workflow && !ir_module_set_workflow_entry(module, workflow)) {
        r.error_message = vj_heap_strdup("failed to attach validated Workflow IR to native module");
        vj_workflow_ir_destroy(workflow);
        ir_builder_destroy(ir_builder);
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        return r;
    }
    r = native_compile(compiler, module);

    ir_builder_destroy(ir_builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return r;
}

void native_compile_result_free(NativeCompileResult* result) {
    if (!result) return;
    vj_heap_free(result->error_message);
    for (size_t i = 0; i < result->diagnostics.message_count; i++) vj_heap_free(result->diagnostics.messages[i]);
    vj_heap_free(result->diagnostics.messages);
}
#include "vj/ast.hpp"
