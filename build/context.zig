const std = @import("std");

pub const ToolEntrypoints = struct {
    docgen: []const u8,
    package_manager: []const u8,
    standalone_compiler: []const u8,
    project_builder: []const u8,
    formatter: []const u8,
    language_server: []const u8,
    test_runner: []const u8,
};

pub const default_tool_entrypoints: ToolEntrypoints = .{
    .docgen = "src/docgen/docgen_main.cpp",
    .package_manager = "src/package/vjpm.cpp",
    .standalone_compiler = "src/tools/vjc.cpp",
    .project_builder = "src/tools/vjbuild.cpp",
    .formatter = "src/tools/vjfmt.cpp",
    .language_server = "src/lsp/vjls_main.cpp",
    .test_runner = "src/tools/test_runner.cpp",
};

pub const default_canonical_release_cli_driver = "src/main.cpp";

/// Shared, already-resolved build facts.
///
/// This context deliberately contains configuration and platform facts only.
/// Artifact-specific libraries and steps remain in the owning domain Contexts
/// so dependency closure stays visible at each registration seam.
pub const BuildContext = struct {
    build: *std.Build,
    target: std.Build.ResolvedTarget,
    optimize: std.builtin.OptimizeMode,
    c_flags: []const []const u8,
    cpp_flags: []const []const u8,

    use_asan: bool,
    use_ubsan: bool,
    use_tsan: bool,
    l5_sanitizer_minimal: bool,
    single_file_native: bool,
    use_zstd: bool,
    use_utf8proc: bool,
    use_xxhash: bool,
    use_libsodium: bool,
    use_re2: bool,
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
    tsan_runtime_path: ?[]const u8,
    require_llvm: bool,
    enable_llvm: bool,
    native_pipeline_trace: bool,
    stdlib_lto: bool,
    llvm_available: bool,
    llvm_include_dir: []const u8,
    llvm_lib_dir: []const u8,
    llvm_lib_name: []const u8,
    llvm_bindir: ?[]const u8,
    llvm_config_path: ?[]const u8,

    canonical_release_cli_driver: []const u8,
    tool_entrypoints: ToolEntrypoints,
    build_revision: []const u8,
    semantic_input_fingerprint: []const u8,
};
