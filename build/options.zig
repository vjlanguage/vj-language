const std = @import("std");

pub const Options = struct {
    use_asan: bool,
    use_ubsan: bool,
    use_tsan: bool,
    tsan_runtime_path: ?[]const u8,
    l5_sanitizer_minimal: bool,
    single_file_native: bool,
    l5_worker_only: bool,
    use_zstd: bool,
    use_utf8proc: bool,
    use_xxhash: bool,
    use_libsodium: bool,
    use_re2: bool,
    use_mimalloc_requested: bool,
    use_mimalloc: bool,
    use_spdlog: bool,
    use_cli11: bool,
    use_abseil: bool,
    use_doctest: bool,
    use_google_benchmark: bool,
    use_third_party_all: bool,
    enable_parser_stats: bool,
    install_bench_tools: bool,
    install_aux_tools: bool,
    install_profiler_backend: bool,
    release_subpath: ?[]const u8,
    require_llvm: bool,
    enable_llvm: bool,
    native_pipeline_trace: bool,
    stdlib_lto: bool,
};

pub fn parse(b: *std.Build, target_os: std.Target.Os.Tag) Options {
    const release_subpath = b.option(
        []const u8,
        "release_subpath",
        "Install vj below the isolated artifact prefix/{subpath}/vj (used by release-* targets)",
    ) orelse null;
    const use_mimalloc_requested = b.option(
        bool,
        "mimalloc",
        "Enable experimental mimalloc allocator backend (not for portable releases)",
    ) orelse false;
    return .{
        .use_asan = b.option(bool, "asan", "Enable AddressSanitizer (heap/stack/global overflows, UAF)") orelse false,
        .use_ubsan = b.option(bool, "ubsan", "Enable UndefinedBehaviorSanitizer") orelse false,
        .use_tsan = b.option(bool, "tsan", "Enable ThreadSanitizer (incompatible with asan)") orelse false,
        .tsan_runtime_path = b.option([]const u8, "tsan_runtime_path", "Override the macOS ThreadSanitizer runtime used by the focused L5 gate") orelse null,
        .l5_sanitizer_minimal = b.option(bool, "l5_sanitizer_minimal", "Build the L5 sanitizer target without unused raylib/GL dependencies") orelse false,
        // Keep the ordinary CLI's application runtime in the executable by
        // default.  `vj run` is a process-startup path, not an installed
        // plugin boundary; making the VM/GC/event-loop image a second dylib
        // forces dyld to map and initialize another large image before a
        // source-free startup image can execute.  The option remains
        // explicit so package builders can opt back into the legacy split
        // layout for size/debugging experiments.
        .single_file_native = b.option(bool, "single_file_native", "Link the application runtime statically into VJ hosts") orelse true,
        .l5_worker_only = b.option(bool, "l5_worker_only", "Build only the isolated L5 native worker (useful for cross-target validation)") orelse false,
        .use_zstd = b.option(bool, "zstd", "Enable zstd compression backend for bytecode cache/snapshots (requires src/vendor/zstd)") orelse true,
        .use_utf8proc = b.option(bool, "utf8proc", "Enable utf8proc Unicode normalization (requires src/vendor/utf8proc/)") orelse true,
        .use_xxhash = b.option(bool, "xxhash", "Enable xxHash fast hashing for JIT hotspot table and module cache (requires the xxHash GitHub submodule)") orelse true,
        .use_libsodium = b.option(bool, "libsodium", "Enable libsodium + mbedTLS crypto backend (required; false panics)") orelse true,
        .use_re2 = b.option(bool, "re2", "Enable re2 regex backend (requires src/vendor/re2/)") orelse true,
        .use_mimalloc_requested = use_mimalloc_requested,
        .use_mimalloc = use_mimalloc_requested and target_os != .windows,
        .use_spdlog = b.option(bool, "spdlog", "Enable spdlog unified logger facade (requires third_party/vendor/spdlog/)") orelse true,
        .use_cli11 = b.option(bool, "cli11", "Enable CLI11 argument parsing (requires third_party/vendor/CLI11 submodule)") orelse true,
        .use_abseil = b.option(bool, "abseil", "Enable Abseil flat_hash_map and StrCat (requires the RE2 companion source tree)") orelse true,
        .use_doctest = b.option(bool, "doctest", "Build and run doctest C++ unit tests (requires third_party/vendor/doctest/)") orelse false,
        .use_google_benchmark = b.option(bool, "google-benchmark", "Build and run Google Benchmark C++ microbenchmarks (requires third_party/vendor/benchmark/)") orelse false,
        .use_third_party_all = b.option(bool, "use_third_party_all", "Build Phase 2 third-party PoC targets (fmt/spdlog/CLI11)") orelse false,
        .enable_parser_stats = b.option(bool, "enable_parser_stats", "Enable parser statistics tracking (development builds)") orelse false,
        .install_bench_tools = b.option(bool, "install_bench_tools", "Install benchmark and profiling tool binaries on default zig build") orelse false,
        .install_aux_tools = b.option(bool, "install_aux_tools", "Install opt-in vjpm/vjc/vjbuild/vjfmt/vjdoc tool binaries on default zig build") orelse false,
        .install_profiler_backend = b.option(bool, "install_profiler_backend", "Install the optional native profiler backend") orelse false,
        .release_subpath = release_subpath,
        .require_llvm = b.option(bool, "require_llvm", "Fail when target-compatible LLVM native codegen is unavailable") orelse (release_subpath != null),
        .enable_llvm = b.option(bool, "llvm", "Enable LLVM native code generation (default: auto-detect)") orelse true,
        .native_pipeline_trace = b.option(bool, "native_pipeline_trace", "Emit native pipeline stage diagnostics from build-time VJ invocations") orelse false,
        .stdlib_lto = b.option(bool, "stdlib_lto", "Build and install the optional native stdlib LLVM bitcode artifact") orelse false,
    };
}
