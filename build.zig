const std = @import("std");
const compiler_core = @import("build/compiler_core.zig");
const build_options = @import("build/options.zig");
const release = @import("build/release.zig");
const parser_tests = @import("build/tests/parser.zig");
const platform = @import("build/platform.zig");
const standalone_tests = @import("build/tests/standalone.zig");
const runtime = @import("build/runtime.zig");
const build_context = @import("build/context.zig");
const tools = @import("build/tools.zig");
const artifact_layout = @import("build/artifact_layout.zig");

fn prepareZigLibcxxOverlay(b: *std.Build) void {
    if (b.graph.host.result.os.tag != .macos) return;

    const version_result = std.process.run(b.allocator, b.graph.io, .{
        .argv = &.{ b.graph.zig_exe, "version" },
    }) catch return;
    defer b.allocator.free(version_result.stdout);
    defer b.allocator.free(version_result.stderr);
    if (switch (version_result.term) {
        .exited => |code| code != 0,
        else => true,
    }) return;
    const version = std.mem.trim(u8, version_result.stdout, " \t\r\n");
    if (!std.mem.startsWith(u8, version, "0.16.")) return;

    const executable_dir = std.fs.path.dirname(b.graph.zig_exe) orelse return;
    const zig_root = std.fs.path.dirname(executable_dir) orelse return;
    const expected_lib_dir = std.fs.path.join(b.allocator, &.{ zig_root, "lib", "zig" }) catch return;
    defer b.allocator.free(expected_lib_dir);
    const configured_lib_dir = b.graph.zig_lib_directory.path orelse return;
    if (!std.mem.eql(u8, configured_lib_dir, expected_lib_dir)) return;

    // Compiler inputs belong to the selected build cache, including builds
    // whose products and lifetime are isolated from the repository root cache.
    const overlay_path = b.pathFromRoot(b.cache_root.join(b.allocator, &.{"vj-zig-libcxx-overlay"}) catch @panic("failed to locate Zig libc++ overlay"));
    const script_path = b.pathFromRoot("scripts/build/tooling/prepare_zig_libcxx_overlay.sh");
    const overlay_result = std.process.run(b.allocator, b.graph.io, .{
        .argv = &.{ "bash", script_path, b.graph.zig_exe, overlay_path },
    }) catch @panic("failed to prepare Zig 0.16 libc++ overlay");
    defer b.allocator.free(overlay_result.stdout);
    defer b.allocator.free(overlay_result.stderr);
    if (switch (overlay_result.term) {
        .exited => |code| code != 0,
        else => true,
    }) @panic("failed to prepare Zig 0.16 libc++ overlay");

    b.graph.zig_lib_directory.handle.close(b.graph.io);
    b.graph.zig_lib_directory = .{
        .path = b.allocator.dupe(u8, overlay_path) catch @panic("out of memory"),
        .handle = std.Io.Dir.openDirAbsolute(b.graph.io, overlay_path, .{}) catch
            @panic("prepared Zig libc++ overlay is not a directory"),
    };
}

fn gitBuildRevision(b: *std.Build) []const u8 {
    const result = std.process.run(b.allocator, b.graph.io, .{
        .argv = &.{ "git", "rev-parse", "--short=12", "HEAD" },
    }) catch return "unknown";
    defer b.allocator.free(result.stderr);
    if (switch (result.term) {
        .exited => |code| code != 0,
        else => true,
    }) {
        b.allocator.free(result.stdout);
        return "unknown";
    }
    const trimmed = std.mem.trim(u8, result.stdout, " \t\r\n");
    if (trimmed.len == 0) {
        b.allocator.free(result.stdout);
        return "unknown";
    }
    return trimmed;
}

pub fn build(b: *std.Build) void {
    prepareZigLibcxxOverlay(b);
    var target = b.standardTargetOptions(.{});
    if (target.result.os.tag == .windows) {
        target.result.os.version_range = .{ .windows = .{
            .min = .win10,
            .max = .latest,
        } };
    }
    const optimize = b.standardOptimizeOption(.{});
    const build_revision = gitBuildRevision(b);

    const options = build_options.parse(b, target.result.os.tag);
    const use_asan = options.use_asan;
    const use_ubsan = options.use_ubsan;
    const use_tsan = options.use_tsan;
    const l5_sanitizer_minimal = options.l5_sanitizer_minimal;
    const use_zstd = options.use_zstd;
    const use_utf8proc = options.use_utf8proc;
    const use_xxhash = options.use_xxhash;
    const use_libsodium = options.use_libsodium;
    const use_re2 = options.use_re2;
    const use_mimalloc = options.use_mimalloc;
    const use_spdlog = options.use_spdlog;
    const use_cli11 = options.use_cli11;
    const use_abseil = options.use_abseil;
    const use_doctest = options.use_doctest;
    const use_google_benchmark = options.use_google_benchmark;
    const use_third_party_all = options.use_third_party_all;
    const enable_parser_stats = options.enable_parser_stats;
    const install_bench_tools = options.install_bench_tools;
    const install_aux_tools = options.install_aux_tools;
    const release_subpath = options.release_subpath;
    const require_llvm = options.require_llvm;
    const enable_llvm = options.enable_llvm;
    const native_pipeline_trace = options.native_pipeline_trace;
    const stdlib_lto = options.stdlib_lto;

    // The artifact namespace is selected before any product graph is
    // registered.  Every product profile gets a distinct namespace, including
    // the early-return worker graph below.  This is intentionally based on all
    // code-producing options, not only target and optimization mode.
    const option_identity = b.fmt(
        "asan={};ubsan={};tsan={};l5min={};zstd={};utf8={};xxhash={};sodium={};re2={};mimalloc={};spdlog={};cli11={};abseil={};parserstats={};llvm={};trace={};stdlib_lto={}",
        .{
            use_asan,   use_ubsan,           use_tsan,    l5_sanitizer_minimal,
            use_zstd,   use_utf8proc,        use_xxhash,  use_libsodium,
            use_re2,    use_mimalloc,        use_spdlog,  use_cli11,
            use_abseil, enable_parser_stats, enable_llvm, native_pipeline_trace,
            stdlib_lto,
        },
    );
    const direct_compiler_identity = if (b.graph.environ_map.get("VJ_DIRECT_CXX_COMPILER")) |compiler|
        b.fmt(";direct_cxx={s}", .{compiler})
    else
        "";
    const direct_ar_identity = if (b.graph.environ_map.get("VJ_DIRECT_AR")) |ar|
        b.fmt(";direct_ar={s}", .{ar})
    else
        "";
    const direct_ranlib_identity = if (b.graph.environ_map.get("VJ_DIRECT_RANLIB")) |ranlib|
        b.fmt(";direct_ranlib={s}", .{ranlib})
    else
        "";
    const native_linux_direct = b.graph.host.result.os.tag == .linux and
        b.graph.host.result.cpu.arch == .x86_64 and target.result.os.tag == .linux and
        target.result.cpu.arch == .x86_64;
    const strip_identity = if (options.strip) |strip|
        if (strip) ";strip=true" else ";strip=false"
    else
        "";
    const option_fingerprint = b.fmt("{x}", .{std.hash.Wyhash.hash(0, b.fmt("{s}{s}{s}{s}{s}{s}", .{
        option_identity,
        direct_compiler_identity,
        direct_ar_identity,
        direct_ranlib_identity,
        if (native_linux_direct) ";native_linux_direct" else "",
        strip_identity,
    }))});

    const c_flags = compiler_core.getPlatformFlags(target.result);
    const cpp_flags = platform.getCppPlatformFlags(target.result);

    const llvm_detection = platform.detectLLVM(b, target, enable_llvm);
    defer platform.freeLLVMConfig(b.allocator, llvm_detection.config);
    const llvm_config = llvm_detection.config;
    const llvm_available = llvm_detection.available;
    const llvm_include_dir = llvm_detection.include_dir;
    const llvm_lib_dir = llvm_detection.lib_dir;
    const llvm_lib_name = llvm_detection.lib_name;
    const llvm_bindir = if (llvm_config) |config|
        std.fs.path.dirname(config.llvm_config_path)
    else
        null;

    if (require_llvm and !llvm_available) {
        const reason = llvm_detection.skip_reason orelse "LLVM configuration was not detected";
        @panic(b.fmt(
            "LLVM native codegen is mandatory for this build, but no target-compatible LLVM is available: {s}",
            .{reason},
        ));
    }

    artifact_layout.isolateDefaultPrefix(
        b,
        target,
        optimize,
        llvm_available,
        use_asan,
        use_ubsan,
        use_tsan,
        "compiler",
        option_fingerprint,
    );

    var base_context = build_context.BuildContext{
        .build = b,
        .target = target,
        .optimize = optimize,
        .c_flags = c_flags,
        .cpp_flags = cpp_flags,
        .use_asan = use_asan,
        .use_ubsan = use_ubsan,
        .use_tsan = use_tsan,
        .l5_sanitizer_minimal = l5_sanitizer_minimal,
        .use_zstd = use_zstd,
        .use_utf8proc = use_utf8proc,
        .use_xxhash = use_xxhash,
        .use_libsodium = use_libsodium,
        .use_re2 = use_re2,
        .use_mimalloc = use_mimalloc,
        .use_spdlog = use_spdlog,
        .use_cli11 = use_cli11,
        .use_abseil = use_abseil,
        .use_doctest = use_doctest,
        .use_google_benchmark = use_google_benchmark,
        .use_third_party_all = use_third_party_all,
        .enable_parser_stats = enable_parser_stats,
        .install_bench_tools = install_bench_tools,
        .install_aux_tools = install_aux_tools,
        .install_profiler_backend = options.install_profiler_backend,
        .release_subpath = release_subpath,
        .strip = options.strip,
        .tsan_runtime_path = options.tsan_runtime_path,
        .require_llvm = require_llvm,
        .enable_llvm = enable_llvm,
        .native_pipeline_trace = native_pipeline_trace,
        .stdlib_lto = stdlib_lto,
        .llvm_available = llvm_available,
        .llvm_include_dir = llvm_include_dir,
        .llvm_lib_dir = llvm_lib_dir,
        .llvm_lib_name = llvm_lib_name,
        .llvm_bindir = llvm_bindir,
        .llvm_config_path = if (llvm_config) |config| config.llvm_config_path else null,
        .canonical_release_cli_driver = build_context.default_canonical_release_cli_driver,
        .tool_entrypoints = build_context.default_tool_entrypoints,
        .build_revision = build_revision,
        .semantic_input_fingerprint = option_fingerprint,
    };

    const result = runtime.addSteps(&.{ .base = &base_context });
    _ = tools.addAuxiliarySteps(&.{ .base = &base_context, .vj_core = result.vj_core });
    const run_step = b.step("run", "Run the checked C++ product");
    const run = result.exe.run(b);
    if (b.args) |args| run.addArgs(args);
    run.step.dependOn(b.getInstallStep());
    run_step.dependOn(&run.step);
    const test_step = b.step("test", "Run retained parser and checked engine regressions");
    test_step.dependOn(result.component_scheduler_test_step);
    test_step.dependOn(result.component_operation_table_test_step);
    test_step.dependOn(result.cfg_feedback_test_step);
    test_step.dependOn(result.component_gc_test_step);
    test_step.dependOn(result.component_product_test_step);
    const package_resolution_test = b.addExecutable(.{
        .name = "test_package_resolution_session",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    package_resolution_test.root_module.addCSourceFiles(.{
        .files = &.{
            "tests/module/package_resolution_session_test.cpp",
            "src/module/package_resolver.cpp",
            "src/module/package_manifest.cpp",
        },
        .flags = cpp_flags,
    });
    package_resolution_test.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = c_flags,
    });
    package_resolution_test.root_module.addIncludePath(b.path("src"));
    package_resolution_test.root_module.linkSystemLibrary("c++", .{});
    package_resolution_test.root_module.link_libc = true;
    const run_package_resolution_test = b.addRunArtifact(package_resolution_test);
    const package_resolution_test_step = b.step(
        "test-package-resolution-session",
        "Run package resolution ownership and path-boundary tests",
    );
    package_resolution_test_step.dependOn(&run_package_resolution_test.step);
    test_step.dependOn(&run_package_resolution_test.step);

    const semantic_pack_empty_import_index_test = b.addExecutable(.{
        .name = "test_semantic_pack_empty_import_index",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    semantic_pack_empty_import_index_test.root_module.addCSourceFile(.{
        .file = b.path("tests/module/semantic_pack_empty_import_index_test.cpp"),
        .flags = cpp_flags,
    });
    semantic_pack_empty_import_index_test.root_module.linkSystemLibrary("c++", .{});
    semantic_pack_empty_import_index_test.root_module.link_libc = true;
    const run_semantic_pack_empty_import_index_test = b.addRunArtifact(
        semantic_pack_empty_import_index_test,
    );
    const semantic_pack_empty_import_index_test_step = b.step(
        "test-semantic-pack-empty-import-index",
        "Run the isolated empty-import semantic-pack indexing test",
    );
    semantic_pack_empty_import_index_test_step.dependOn(
        &run_semantic_pack_empty_import_index_test.step,
    );
    test_step.dependOn(&run_semantic_pack_empty_import_index_test.step);

    const semantic_pack_selection_index_single_scan_test = b.addExecutable(.{
        .name = "test_semantic_pack_selection_index_single_scan",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    semantic_pack_selection_index_single_scan_test.root_module.addCSourceFile(.{
        .file = b.path("tests/module/semantic_pack_selection_index_single_scan_test.cpp"),
        .flags = cpp_flags,
    });
    semantic_pack_selection_index_single_scan_test.root_module.linkSystemLibrary("c++", .{});
    semantic_pack_selection_index_single_scan_test.root_module.link_libc = true;
    const run_semantic_pack_selection_index_single_scan_test = b.addRunArtifact(
        semantic_pack_selection_index_single_scan_test,
    );
    const semantic_pack_selection_index_single_scan_test_step = b.step(
        "test-semantic-pack-selection-index-single-scan",
        "Run the isolated semantic-pack selection index scan test",
    );
    semantic_pack_selection_index_single_scan_test_step.dependOn(
        &run_semantic_pack_selection_index_single_scan_test.step,
    );
    test_step.dependOn(&run_semantic_pack_selection_index_single_scan_test.step);
    _ = parser_tests.addSteps(&.{ .base = &base_context, .aggregate_test_step = test_step });
    _ = standalone_tests.addSteps(&.{ .base = &base_context, .aggregate_test_step = test_step });
    release.addSteps(&.{ .base = &base_context });
}
