const std = @import("std");
const builtin = @import("builtin");
const compiler_core = @import("compiler_core.zig");
const doctest = @import("tests/doctest.zig");
const host_link = @import("host_link.zig");
const host_compile_probe = @import("host_compile_probe.zig");

fn configureRuntimeSanitizer(
    module: *std.Build.Module,
    use_asan: bool,
    use_ubsan: bool,
    use_tsan: bool,
) void {
    if (use_tsan) {
        module.sanitize_thread = true;
    } else if (use_asan or use_ubsan) {
        // Sanitizer-instrumented static archives may be linked into several
        // final images. Configure every image that owns those archives so its
        // link step supplies the matching sanitizer runtime.
        module.sanitize_c = .full;
    }
}

const SharedVendorLibraries = struct {
    quickjs_regexp: *std.Build.Step.Compile,
    simdutf: *std.Build.Step.Compile,
};

fn addSharedVendorLibraries(
    context: *const build_context.BuildContext,
    disableIcelake: bool,
) SharedVendorLibraries {
    const b = context.build;
    const target = context.target;
    const optimize = context.optimize;
    const position_independent = target.result.os.tag == .linux or target.result.os.tag == .macos;

    const quickjs_regexp = b.addLibrary(.{
        .name = "vj_quickjs_regexp_vendor",
        .linkage = .static,
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
            .pic = position_independent,
        }),
    });
    configureRuntimeSanitizer(
        quickjs_regexp.root_module,
        context.use_asan,
        context.use_ubsan,
        context.use_tsan,
    );
    quickjs_regexp.root_module.link_libc = true;
    quickjs_regexp.root_module.addIncludePath(b.path("src/vendor/quickjs-regexp"));
    quickjs_regexp.root_module.addCSourceFiles(.{
        .files = &.{
            "src/vendor/quickjs-regexp/cutils.c",
            "src/vendor/quickjs-regexp/libregexp.c",
            "src/vendor/quickjs-regexp/libunicode.c",
        },
        .flags = context.c_flags,
    });

    const simdutf = b.addLibrary(.{
        .name = "vj_simdutf_vendor",
        .linkage = .static,
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
            .pic = position_independent,
        }),
    });
    configureRuntimeSanitizer(
        simdutf.root_module,
        context.use_asan,
        context.use_ubsan,
        context.use_tsan,
    );
    simdutf.root_module.link_libc = true;
    simdutf.root_module.link_libcpp = true;
    simdutf.root_module.addIncludePath(b.path("third_party/vendor/simdutf"));
    const simdutf_flags = std.mem.concat(
        b.allocator,
        []const u8,
        &.{ context.cpp_flags, if (disableIcelake) &.{ "-DSIMDUTF_IMPLEMENTATION_ICELAKE=0", "-Wno-extra-semi" } else &.{ "-Wno-extra-semi" } },
    ) catch @panic("failed to allocate simdutf compile flags");
    simdutf.root_module.addCSourceFile(.{
        .file = b.path("third_party/vendor/simdutf/simdutf.cpp"),
        .flags = simdutf_flags,
    });

    return .{
        .quickjs_regexp = quickjs_regexp,
        .simdutf = simdutf,
    };
}

const platform = @import("platform.zig");
const dependencies = @import("dependencies.zig");
const build_context = @import("context.zig");
const artifact_layout = @import("artifact_layout.zig");

fn resolveMacOsSdkRoot(b: *std.Build) ?[]const u8 {
    const allocator = b.allocator;
    if (b.graph.environ_map.get("SDKROOT")) |path| {
        if (path.len != 0) {
            return path;
        }
    }

    const result = std.process.run(allocator, b.graph.io, .{
        .argv = &.{ "/usr/bin/xcrun", "--sdk", "macosx", "--show-sdk-path" },
    }) catch return null;
    defer allocator.free(result.stderr);
    if (switch (result.term) {
        .exited => |code| code != 0,
        else => true,
    }) {
        allocator.free(result.stdout);
        return null;
    }

    const trimmed = std.mem.trim(u8, result.stdout, " \t\r\n");
    if (trimmed.len == 0) {
        allocator.free(result.stdout);
        return null;
    }

    const sdk_root = allocator.dupe(u8, trimmed) catch {
        allocator.free(result.stdout);
        return null;
    };
    allocator.free(result.stdout);
    return sdk_root;
}

fn lipoArchName(arch: std.Target.Cpu.Arch) ?[]const u8 {
    return switch (arch) {
        .aarch64 => "arm64",
        .x86_64 => "x86_64",
        else => null,
    };
}

fn macOsLlvmLibraryPath(
    allocator: std.mem.Allocator,
    llvm_lib_dir: []const u8,
    llvm_lib_name: []const u8,
) ?[]const u8 {
    return std.fmt.allocPrint(allocator, "{s}/lib{s}.dylib", .{ llvm_lib_dir, llvm_lib_name }) catch null;
}

fn macOsLibraryHasTargetSlice(
    allocator: std.mem.Allocator,
    io: std.Io,
    library_path: []const u8,
    arch: std.Target.Cpu.Arch,
) bool {
    const expected_arch = lipoArchName(arch) orelse return false;
    const result = std.process.run(allocator, io, .{
        .argv = &.{ "lipo", "-archs", library_path },
        .expand_arg0 = .expand,
    }) catch return false;
    defer allocator.free(result.stdout);
    defer allocator.free(result.stderr);
    if (switch (result.term) {
        .exited => |code| code != 0,
        else => true,
    }) {
        return false;
    }
    var arch_it = std.mem.tokenizeAny(u8, result.stdout, " \t\r\n");
    while (arch_it.next()) |arch_name| {
        if (std.mem.eql(u8, arch_name, expected_arch)) {
            return true;
        }
    }
    return false;
}
// Every published target must use archives built for its exact object format.
pub const Context = struct {
    base: *const build_context.BuildContext,
    doctest_step: *std.Build.Step,
};
pub const Result = struct {
    exe: host_link.Executable,
    vj_core: *std.Build.Step.Compile,
    simdutf_vendor: *std.Build.Step.Compile,
    component_scheduler_test_step: *std.Build.Step,
    component_gc_test_step: *std.Build.Step,
    component_operation_table_test_step: *std.Build.Step,
    cfg_feedback_test_step: *std.Build.Step,
    component_product_test_step: *std.Build.Step,
};

fn addIsolatedDoctest(b: *std.Build, exe: *std.Build.Step.Compile, cpp_flags: []const []const u8) void {
    exe.root_module.addSystemIncludePath(b.path("third_party/vendor/doctest"));
    exe.root_module.addIncludePath(b.path("engine/cpp/tests"));
    exe.root_module.addIncludePath(b.path("tests/doctest/engine"));
    exe.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/isolated_doctest.cpp"),
        .flags = cpp_flags,
    });
}

fn includeIsolatedDoctest(b: *std.Build, all: *std.Build.Step, executable: host_link.Executable) void {
    const run = executable.run(b);
    run.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run.has_side_effects = true;
    all.dependOn(&run.step);
}

fn focusedDoctestRun(
    b: *std.Build,
    executable: host_link.Executable,
    full_run: *std.Build.Step.Run,
) *std.Build.Step {
    const args = b.args orelse return &full_run.step;
    const focused = executable.run(b);
    focused.addArgs(args);
    focused.has_side_effects = full_run.has_side_effects;
    for (full_run.step.dependencies.items) |dependency| focused.step.dependOn(dependency);
    return &focused.step;
}

fn addCheckedHostLibraries(b: *std.Build, artifact: *std.Build.Step.Compile, target: std.Target, cpp_flags: []const []const u8, c_flags: []const []const u8, use_libsodium: bool, net_backend_lib: *std.Build.Step.Compile, vj_libuv_lib: *std.Build.Step.Compile, shared_vendor_libraries: SharedVendorLibraries) void {
    compiler_core.addMacOSFrameworkSearchPath(b, artifact.root_module, target);
    if (target.os.tag == .linux and target.abi == .musl) {
        artifact.root_module.addCMacro("VJ_NATIVE_LINUX_MUSL", "1");
    }
    // The checked engine owns its native libraries directly. None of these
    // providers may pull in the retired VM, GC, or native-network bridge.
    artifact.root_module.addCSourceFiles(.{ .files = &.{
        "src/runtime/process_args.cpp",
        "src/runtime/process_args_interop.cpp",
        "engine/cpp/src/native_https.cpp",
        "engine/cpp/src/component_child_process_service.cpp",
        "engine/cpp/src/ecmascript_regexp.cpp",
        "engine/cpp/src/entity_sha1.cpp",
    }, .flags = cpp_flags });
    // Product and component builds consume one SQLite policy before the
    // amalgamation emits its compile-option table and global defaults.
    const sqlite_uses_glibc_memset = target.os.tag == .linux and
        target.cpu.arch == .aarch64 and target.abi == .gnu;
    const sqlite_extra_flags: usize = if (sqlite_uses_glibc_memset) 3 else 2;
    const sqlite_flags = b.allocator.alloc([]const u8, c_flags.len + sqlite_extra_flags) catch @panic("oom");
    @memcpy(sqlite_flags[0..c_flags.len], c_flags);
    sqlite_flags[c_flags.len] = "-include";
    sqlite_flags[c_flags.len + 1] = b.pathFromRoot("engine/cpp/include/vj/sqlite_build_policy.h");
    if (sqlite_uses_glibc_memset) sqlite_flags[c_flags.len + 2] = "-DVJ_SQLITE_USE_GLIBC_MEMSET=1";
    artifact.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/sqlite/amalgamation/sqlite3.c"),
        .flags = sqlite_flags,
    });
    artifact.root_module.addCSourceFiles(.{ .files = &.{
        "src/vendor/yyjson/src/yyjson.c",
        "src/vendor/utf8proc/utf8proc.c",
        "third_party/vendor/libbcrypt/bcrypt.c",
        "third_party/vendor/libbcrypt/crypt_blowfish/crypt_blowfish.c",
        "third_party/vendor/libbcrypt/crypt_blowfish/crypt_gensalt.c",
        "third_party/vendor/libbcrypt/crypt_blowfish/wrapper.c",
    }, .flags = c_flags });
    artifact.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    artifact.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    artifact.root_module.addIncludePath(b.path("src/vendor/quickjs-regexp"));
    artifact.root_module.linkLibrary(shared_vendor_libraries.quickjs_regexp);
    compiler_core.addCmarkGfm(b, artifact);
    compiler_core.linkThirdPartyCrypto(b, artifact, target, cpp_flags, use_libsodium, .{
        .skip_crypto_c = true,
        .skip_project_crypto_cpp = true,
        .skip_modern_uuid = true,
        .skip_mbedtls = true,
    });
    artifact.root_module.addIncludePath(b.path("src/vendor/mbedtls/include"));
    artifact.root_module.addIncludePath(b.path("src/vendor/mbedtls/library"));
    const sha_flags = b.allocator.alloc([]const u8, c_flags.len + 1) catch @panic("oom");
    @memcpy(sha_flags[0..c_flags.len], c_flags);
    sha_flags[c_flags.len] = "-DMBEDTLS_CONFIG_FILE=\"vj/entity_sha1_config.h\"";
    artifact.root_module.addCSourceFiles(.{ .files = &.{
        "src/vendor/mbedtls/library/sha1.c",
        "src/vendor/mbedtls/library/platform_util.c",
    }, .flags = sha_flags });
    if (target.cpu.arch == .aarch64 and target.os.tag == .linux) {
        // The ELF producer digest keeps its SHA-256 contract while the
        // vendored implementation selects ARM crypto only when available.
        artifact.root_module.addCMacro("VJ_PRODUCER_FAST_SHA256", "1");
        const producer_sha_flags = b.allocator.alloc([]const u8, c_flags.len + 1) catch @panic("oom");
        @memcpy(producer_sha_flags[0..c_flags.len], c_flags);
        producer_sha_flags[c_flags.len] = "-DMBEDTLS_CONFIG_FILE=\"vj/producer_sha256_config.h\"";
        artifact.root_module.addCSourceFile(.{
            .file = b.path("src/vendor/mbedtls/library/sha256.c"),
            .flags = producer_sha_flags,
        });
    }
    artifact.root_module.linkLibrary(net_backend_lib);
    artifact.root_module.linkLibrary(vj_libuv_lib);
}

fn addCheckedExecutionIncludes(b: *std.Build, artifact: *std.Build.Step.Compile) void {
    for ([_][]const u8{
        "include",
        "engine/cpp/include",
        "third_party/vendor/simdutf",
        "src/vendor/yyjson/src",
        "src/vendor/uWebSockets/src",
        "src/vendor/uSockets/src",
        "third_party/vendor/libuv/include",
        "third_party/vendor/libuv/src",
        "src/vendor/sqlite/amalgamation",
        "third_party/vendor/libbcrypt",
    }) |path| artifact.root_module.addIncludePath(b.path(path));
    artifact.root_module.addIncludePath(.{ .cwd_relative = artifact_layout.dependencyPath(b, "libsodium", "include") });
}

fn addCheckedExecutionSources(
    b: *std.Build,
    artifact: *std.Build.Step.Compile,
    cpp_engine_flags: []const []const u8,
    cpp_http_flags: []const []const u8,
    shared_vendor_libraries: SharedVendorLibraries,
) void {
    addCheckedExecutionIncludes(b, artifact);
    artifact.root_module.linkLibrary(shared_vendor_libraries.simdutf);
    artifact.root_module.addCSourceFiles(.{
        .files = &.{
            "engine/cpp/src/string_unicode.cpp",
            "engine/cpp/src/json_value_host.cpp",
            "engine/cpp/src/value_store.cpp",
            "engine/cpp/src/sqlite_connection.cpp",
            "engine/cpp/src/component_json.cpp",
            "engine/cpp/src/cpp_product_artifact_reader.cpp",
            "engine/cpp/src/markdown_host.cpp",
        },
        .flags = cpp_engine_flags,
    });
    artifact.root_module.addCSourceFiles(.{
        .files = &.{ "engine/cpp/src/http_transport.cpp", "engine/cpp/src/host_loop.cpp", "engine/cpp/src/cpp_product_runner.cpp" },
        .flags = cpp_http_flags,
    });
    artifact.root_module.addCMacro("VJ_CPP_HAS_TASK_SCHEDULER", "1");
}

pub fn addSteps(context: *const Context) Result {
    const base = context.base;
    const b = base.build;
    const target = base.target;
    const optimize = base.optimize;
    const cpp_flags = base.cpp_flags;
    const c_flags = base.c_flags;
    const use_asan = base.use_asan;
    const use_ubsan = base.use_ubsan;
    const use_tsan = base.use_tsan;
    const use_libsodium = base.use_libsodium;
    const use_utf8proc = base.use_utf8proc;
    const use_cli11 = base.use_cli11;
    const llvm_available = base.llvm_available;
    const canonical_release_cli_driver = base.canonical_release_cli_driver;
    const release_subpath = base.release_subpath;
    const strip = base.strip orelse (optimize != .Debug);
    const dynamic_linux_cli = target.result.os.tag == .linux;
    const position_independent = target.result.os.tag == .linux or target.result.os.tag == .macos;
    const sdk_root = if (target.result.os.tag == .macos) resolveMacOsSdkRoot(b) else null;
    if (sdk_root) |path| b.sysroot = path;
    const run_compiler_profile = switch (optimize) {
        .Debug => "debug",
        .ReleaseFast => "release-fast",
        .ReleaseSafe => "release-safe",
        .ReleaseSmall => "release-small",
    };
    const dependency_result = dependencies.addNetworkBackend(&.{
        .base = base,
    });
    const net_backend_lib = dependency_result.net_backend_lib;
    const vj_libuv_lib = b.addLibrary(.{
        .name = "vj_libuv",
        .linkage = .static,
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
            .pic = position_independent,
        }),
    });
    vj_libuv_lib.root_module.link_libc = true;
    if (!compiler_core.addLibuvSources(b, vj_libuv_lib, target.result)) {
        @panic("third_party/vendor/libuv submodule required (git submodule update --init)");
    }
    // Compiler-only ownership: no legacy VM, bytecode runtime, workflow
    // scheduler, hot-reload service, or diagnostic plugin enters this graph.
    const vj_core = b.addLibrary(.{ .name = "vj_core", .linkage = .static, .root_module = b.createModule(.{ .target = target, .optimize = optimize, .strip = strip, .pic = position_independent }) });
    configureRuntimeSanitizer(vj_core.root_module, use_asan, use_ubsan, use_tsan);
    vj_core.root_module.link_libc = true;
    vj_core.root_module.addIncludePath(b.path("include"));
    vj_core.root_module.addIncludePath(b.path("src"));
    vj_core.root_module.addIncludePath(b.path("third_party/vendor/fmt/include"));
    vj_core.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    vj_core.root_module.addCMacro("VJ_RUN_COMPILER_PROFILE", b.fmt("\"{s}\"", .{run_compiler_profile}));
    compiler_core.addCompilerCoreUtils(b, vj_core, c_flags, cpp_flags, true, true, true);
    compiler_core.addCompilerCoreSemantic(b, vj_core, c_flags, cpp_flags, false);
    compiler_core.addCompilerCoreModule(b, vj_core, cpp_flags);
    compiler_core.addCompilerCoreParser(b, vj_core, c_flags, cpp_flags, true, true);
    compiler_core.addCompilerCoreLexer(b, vj_core, c_flags, cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, vj_core, cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, vj_core, cpp_flags, true, true);
    for (platform.getPlatformLibs(target.result)) |lib| vj_core.root_module.linkSystemLibrary(lib, .{});
    const cli_linkage = if (dynamic_linux_cli) "dynamic" else "static";
    const exe = b.addExecutable(.{
        .name = "vj",
        .linkage = if (dynamic_linux_cli) .dynamic else .static,
        // Account heavyweight C++ frontends in Zig's memory scheduler. A
        // zero claim allows these independent compile steps to exhaust RAM.
        .max_rss = 4 * 1024 * 1024 * 1024,
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
            .pic = position_independent,
            // Checked programs bind to the producer executable. Strip Linux
            // release builds at link time so build and run use identical bytes.
            .strip = strip,
        }),
    });
    const build_cli_step = b.step("vj", "Build the VJ command-line compiler without packaging generated standard-library artifacts");

    configureRuntimeSanitizer(exe.root_module, use_asan, use_ubsan, use_tsan);
    exe.root_module.addCMacro(
        "VJ_RUN_COMPILER_PROFILE",
        b.fmt("\"{s}\"", .{run_compiler_profile}),
    );
    exe.root_module.addCSourceFile(.{ .file = b.path(canonical_release_cli_driver), .flags = cpp_flags });
    exe.root_module.addIncludePath(b.path("include"));

    compiler_core.configureCmarkGfmHeaders(b, exe);
    const cpp_engine_flags = std.mem.concat(
        b.allocator,
        []const u8,
        &.{ cpp_flags, &.{ "-Wno-missing-field-initializers", "-DVJ_COMPONENT_TIER_FEEDBACK_REV=3" } },
    ) catch @panic("failed to allocate C++ execution backend compile flags");
    if (!use_utf8proc) @panic("C++ product String semantics require utf8proc");
    const cpp_http_flags = std.mem.concat(b.allocator, []const u8, &.{ cpp_engine_flags, &.{ "-DLIBUS_NO_SSL", "-DUWS_NO_ZLIB" } }) catch
        @panic("failed to allocate C++ HTTP transport flags");
    // The published x86_64 Linux target uses the architectural baseline, so
    // keep simdutf's AVX-512 implementation out of both glibc and musl builds.
    const disableIcelake = target.result.os.tag == .linux and target.result.cpu.arch == .x86_64;
    const shared_vendor_libraries = addSharedVendorLibraries(base, disableIcelake);
    addCheckedExecutionSources(b, exe, cpp_engine_flags, cpp_http_flags, shared_vendor_libraries);
    exe.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    // These facts belong to the compiled CLI, independent of its path.
    exe.root_module.addCMacro("VJ_CPP_BUILD_TARGET", b.fmt("\"{s}\"", .{artifact_layout.targetName(target.result)}));
    exe.root_module.addCMacro("VJ_CPP_BUILD_TRIPLE", b.fmt("\"{s}\"", .{target.result.zigTriple(b.allocator) catch @panic("target triple unavailable")}));
    exe.root_module.addCMacro("VJ_CPP_BUILD_OPTIMIZATION", b.fmt("\"{s}\"", .{@tagName(optimize)}));
    exe.root_module.addCMacro("VJ_CPP_BUILD_LINKAGE", b.fmt("\"{s}\"", .{cli_linkage}));
    exe.root_module.addCMacro("VJ_CPP_BUILD_SANITIZER", if (use_asan and use_ubsan) "\"asan,ubsan\"" else if (use_asan) "\"asan\"" else if (use_ubsan) "\"ubsan\"" else if (use_tsan) "\"tsan\"" else "\"none\"");
    exe.root_module.addCMacro("VJ_CPP_BUILD_LLVM", if (llvm_available) "true" else "false");
    exe.root_module.addCMacro(
        "VJ_SEMANTIC_INPUT_FINGERPRINT",
        b.fmt("\"{s}\"", .{context.base.semantic_input_fingerprint}),
    );
    // The frontend owns builtin capability publication and intrinsic source
    // modules, so it must receive the same product selection as the runner.
    vj_core.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    exe.root_module.addCMacro(
        "VJ_CPP_EXECUTION_SOLUTION_NAME",
        "\"component-runtime\"",
    );
    exe.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/src/cpp_product_compile.cpp"),
        .flags = cpp_engine_flags,
    });
    exe.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/src/cpp_product_artifact.cpp"),
        .flags = cpp_engine_flags,
    });
    // The component runtime owns one explicit baseline capability boundary on
    // every supported Linux release target as well as the current macOS host.
    // Builds without a compatible direct owner bind the unavailable emitter, so
    // native/AOT requests fail at the boundary and typed-slot execution can
    // remain the shared fallback; omitting the owner would leave unresolved
    // baseline symbols during cross-target linking.
    // The direct baseline emitter is an asmjit/C++ owner and does not link
    // LLVM. Keep its capability independent from the optional LLVM/JIT
    // backend, but only select it when the build host can actually produce
    // the target ABI. Cross-target macOS builds retain the explicit fallback.
    // A cross build may opt into the direct owner only when it supplies an
    // explicit target C++ compiler wrapper. Without that declaration the
    // Linux package must keep the unavailable-emitter fallback; silently
    // claiming native baseline support would produce an artifact whose AOT
    // operation relocations can never be exercised.
    const direct_cross_compiler = b.graph.environ_map.get("VJ_DIRECT_CXX_COMPILER") != null;
    const direct_baseline_host = (builtin.os.tag == .macos and
        builtin.cpu.arch == .aarch64 and target.result.os.tag == .macos and
        target.result.cpu.arch == .aarch64) or (builtin.os.tag == .linux and
        target.result.os.tag == .linux and builtin.cpu.arch == target.result.cpu.arch and
        (target.result.cpu.arch == .x86_64 or target.result.cpu.arch == .aarch64)) or
        (direct_cross_compiler and target.result.os.tag == .linux and
            (target.result.cpu.arch == .x86_64 or target.result.cpu.arch == .aarch64));
    const component_baseline = direct_baseline_host or (llvm_available and
        (target.result.cpu.arch == .aarch64 or target.result.cpu.arch == .x86_64) and
        (target.result.os.tag == .macos or target.result.os.tag == .linux));
    const checked_runner: ?*std.Build.Step.Compile = if ((target.result.os.tag == .linux or target.result.os.tag == .macos) and
        (target.result.cpu.arch == .aarch64 or target.result.cpu.arch == .x86_64))
    blk: {
        const runner = b.addExecutable(.{
            .name = "vj-run",
            .max_rss = 4 * 1024 * 1024 * 1024,
            .root_module = b.createModule(.{
                .target = target,
                .optimize = optimize,
                .strip = exe.root_module.strip,
            }),
        });
        configureRuntimeSanitizer(runner.root_module, use_asan, use_ubsan, use_tsan);
        compiler_core.configureCmarkGfmHeaders(b, runner);
        addCheckedExecutionSources(b, runner, cpp_engine_flags, cpp_http_flags, shared_vendor_libraries);
        runner.root_module.addCMacro("VJ_CHECKED_ARTIFACT_RUNNER", "1");
        runner.root_module.addCSourceFile(.{
            .file = b.path("src/runtime/startup_trace.cpp"),
            .flags = cpp_engine_flags,
        });
        runner.root_module.addCSourceFile(.{
            .file = b.path("engine/cpp/src/vj_run_main.cpp"),
            .flags = cpp_engine_flags,
        });
        addCheckedHostLibraries(b, runner, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
        runner.root_module.link_libc = true;
        runner.root_module.linkSystemLibrary("c++", .{});
        break :blk runner;
    } else null;
    if (component_baseline) {
        const direct_sanitizers = if (use_tsan) "thread" else if (use_asan and use_ubsan) "address,undefined" else if (use_asan) "address" else if (use_ubsan) "undefined" else "";
        const direct_owner = platform.buildCppDirectCodeOwner(b, target.result, optimize, direct_sanitizers);
        exe.step.dependOn(direct_owner.step);
        exe.root_module.addObjectFile(direct_owner.owner_archive);
        exe.root_module.addObjectFile(direct_owner.assembler_archive);
        exe.root_module.addIncludePath(b.path("third_party/vendor/asmjit"));
        exe.root_module.addCMacro("VJ_CPP_COMPONENT_BASELINE", "1");
        exe.root_module.addObjectFile(direct_owner.component_archive);
    } else if (target.result.os.tag == .linux or checked_runner != null) {
        exe.root_module.addCSourceFile(.{
            .file = b.path("engine/cpp/src/component_baseline_unavailable.cpp"),
            .flags = cpp_engine_flags,
        });
    }
    var checked_runner_install_step: ?*std.Build.Step = null;
    if (checked_runner) |runner| {
        // The native emitter uses the compiler's type graph. Deployment
        // accepts checked programs and executes them through typed slots.
        runner.root_module.addCSourceFile(.{
            .file = b.path("engine/cpp/src/component_baseline_unavailable.cpp"),
            .flags = cpp_engine_flags,
        });
    }

    compiler_core.linkInstalledVjCore(exe, vj_core);
    addCheckedHostLibraries(b, exe, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
    exe.root_module.link_libc = true;
    exe.root_module.linkSystemLibrary("c++", .{});
    if (use_cli11) {
        exe.root_module.addCMacro("VJ_USE_CLI11", "1");
        exe.root_module.addIncludePath(b.path("third_party/vendor/CLI11/include"));
    }
    if (llvm_available) exe.root_module.addCMacro("VJ_HAS_LLVM", "1") else exe.root_module.addCMacro("VJ_HAS_LLVM", "0");
    if (target.result.os.tag != .windows) {
        const release_rpath = if (target.result.os.tag == .macos)
            "@loader_path/../lib"
        else
            "$ORIGIN/../lib";
        exe.root_module.addRPathSpecial(release_rpath);
    }

    // Both installed commands use the same checked source/artifact owner.
    const host_sanitizers = if (use_tsan) "thread" else if (use_asan and use_ubsan) "address,undefined" else if (use_asan) "address" else if (use_ubsan) "undefined" else "";
    const host_archiver: ?[]const u8 = if (target.result.os.tag == .macos) blk: {
        const directory = base.llvm_bindir orelse break :blk null;
        break :blk b.fmt("{s}/llvm-libtool-darwin", .{directory});
    } else null;
    const host_tools: ?host_link.Toolchain = if (target.result.os.tag == .macos) host_link.resolve(b, sdk_root, host_archiver) else null;
    const prelude_test = b.addExecutable(.{
        .name = "vj-component-prelude-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(prelude_test.root_module, use_asan, use_ubsan, use_tsan);
    prelude_test.root_module.link_libc = true;
    prelude_test.root_module.linkSystemLibrary("c++", .{});
    prelude_test.root_module.addIncludePath(b.path("include"));
    prelude_test.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    addIsolatedDoctest(b, prelude_test, cpp_flags);
    prelude_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/component_prelude_test.cpp"),
        .flags = cpp_flags,
    });
    prelude_test.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = c_flags,
    });
    compiler_core.linkThirdPartyCrypto(b, prelude_test, target.result, cpp_flags, use_libsodium, .{
        .skip_crypto_c = true,
        .skip_project_crypto_cpp = true,
        .skip_modern_uuid = true,
        .skip_mbedtls = true,
    });
    compiler_core.linkInstalledVjCore(prelude_test, vj_core);
    const prelude_executable = host_link.finish(b, prelude_test, host_tools, host_sanitizers);
    const run_prelude_test = prelude_executable.run(b);
    run_prelude_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_prelude_test.has_side_effects = true;
    context.doctest_step.dependOn(&run_prelude_test.step);
    const prelude_test_step = b.step("test-component-prelude", "Validate product prelude declaration ownership");
    prelude_test_step.dependOn(focusedDoctestRun(b, prelude_executable, run_prelude_test));
    const selected_prelude_module = b.graph.environ_map.get("VJ_GA_TEST_MODULE") orelse "";
    const run_prelude_module = prelude_executable.run(b);
    run_prelude_module.setEnvironmentVariable("VJ_GA_TEST_MODULE", selected_prelude_module);
    run_prelude_module.has_side_effects = true;
    const prelude_module_step = b.step(
        "test-component-prelude-module",
        "Run one isolated prelude test selected with VJ_GA_TEST_MODULE=name",
    );
    prelude_module_step.dependOn(&run_prelude_module.step);
    const run_prelude_module_list = prelude_executable.run(b);
    run_prelude_module_list.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_prelude_module_list.addArg("--list-modules");
    const prelude_module_list_step = b.step(
        "list-component-prelude-modules",
        "List selectable isolated prelude test modules",
    );
    prelude_module_list_step.dependOn(&run_prelude_module_list.step);
    const candidate_accounting_test = b.addExecutable(.{
        .name = "vj-checked-storage-candidate-accounting-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(candidate_accounting_test.root_module, use_asan, use_ubsan, use_tsan);
    candidate_accounting_test.root_module.link_libc = true;
    candidate_accounting_test.root_module.linkSystemLibrary("c++", .{});
    candidate_accounting_test.root_module.addIncludePath(b.path("include"));
    candidate_accounting_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    candidate_accounting_test.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    addIsolatedDoctest(b, candidate_accounting_test, cpp_flags);
    candidate_accounting_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/checked_storage_candidate_accounting_test.cpp"),
        .flags = cpp_flags,
    });
    compiler_core.linkInstalledVjCore(candidate_accounting_test, vj_core);
    const candidate_accounting_executable = host_link.finish(b, candidate_accounting_test, host_tools, host_sanitizers);
    const run_candidate_accounting_test = candidate_accounting_executable.run(b);
    run_candidate_accounting_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_candidate_accounting_test.has_side_effects = true;
    context.doctest_step.dependOn(&run_candidate_accounting_test.step);
    const candidate_accounting_test_step = b.step("test-checked-storage-candidate-accounting", "Validate bounded candidate storage decoding and accounting");
    candidate_accounting_test_step.dependOn(focusedDoctestRun(b, candidate_accounting_executable, run_candidate_accounting_test));
    const selected_candidate_accounting_module = b.graph.environ_map.get("VJ_GA_TEST_MODULE") orelse "";
    const run_candidate_accounting_module = candidate_accounting_executable.run(b);
    run_candidate_accounting_module.setEnvironmentVariable("VJ_GA_TEST_MODULE", selected_candidate_accounting_module);
    run_candidate_accounting_module.has_side_effects = true;
    const candidate_accounting_module_step = b.step(
        "test-checked-storage-candidate-accounting-module",
        "Run one isolated candidate-accounting test selected with VJ_GA_TEST_MODULE=name",
    );
    candidate_accounting_module_step.dependOn(&run_candidate_accounting_module.step);
    const run_candidate_accounting_module_list = candidate_accounting_executable.run(b);
    run_candidate_accounting_module_list.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_candidate_accounting_module_list.addArg("--list-modules");
    const candidate_accounting_module_list_step = b.step(
        "list-checked-storage-candidate-accounting-modules",
        "List selectable isolated candidate-accounting test modules",
    );
    candidate_accounting_module_list_step.dependOn(&run_candidate_accounting_module_list.step);
    if (target.result.os.tag == .macos or target.result.os.tag == .linux) {
        const canonical_test = b.addExecutable(.{
            .name = "vj-canonical-cache-identity-test",
            .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
        });
        configureRuntimeSanitizer(canonical_test.root_module, use_asan, use_ubsan, use_tsan);
        canonical_test.root_module.link_libc = true;
        canonical_test.root_module.linkSystemLibrary("c++", .{});
        canonical_test.root_module.addIncludePath(b.path("include"));
        canonical_test.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
        addIsolatedDoctest(b, canonical_test, cpp_flags);
        canonical_test.root_module.addCSourceFile(.{
            .file = b.path("tests/doctest/module/canonical_cache_identity_test.cpp"),
            .flags = cpp_flags,
        });
        canonical_test.root_module.addCSourceFile(.{
            .file = b.path("src/vendor/yyjson/src/yyjson.c"),
            .flags = c_flags,
        });
        compiler_core.linkThirdPartyCrypto(b, canonical_test, target.result, cpp_flags, use_libsodium, .{
            .skip_crypto_c = true,
            .skip_project_crypto_cpp = true,
            .skip_modern_uuid = true,
            .skip_mbedtls = true,
        });
        compiler_core.linkInstalledVjCore(canonical_test, vj_core);
        const canonical_executable = host_link.finish(b, canonical_test, host_tools, host_sanitizers);
        const run_canonical_test = canonical_executable.run(b);
        run_canonical_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
        run_canonical_test.has_side_effects = true;
        context.doctest_step.dependOn(&run_canonical_test.step);
        const canonical_test_step = b.step("test-canonical-cache-identity", "Validate module canonical identity and self-import rejection");
        canonical_test_step.dependOn(focusedDoctestRun(b, canonical_executable, run_canonical_test));
        const selected_canonical_module = b.graph.environ_map.get("VJ_GA_TEST_MODULE") orelse "";
        const run_canonical_module = canonical_executable.run(b);
        run_canonical_module.setEnvironmentVariable("VJ_GA_TEST_MODULE", selected_canonical_module);
        run_canonical_module.has_side_effects = true;
        const canonical_module_step = b.step(
            "test-canonical-cache-identity-module",
            "Run one isolated canonical-identity test selected with VJ_GA_TEST_MODULE=name",
        );
        canonical_module_step.dependOn(&run_canonical_module.step);
        const run_canonical_module_list = canonical_executable.run(b);
        run_canonical_module_list.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
        run_canonical_module_list.addArg("--list-modules");
        const canonical_module_list_step = b.step(
            "list-canonical-cache-identity-modules",
            "List selectable isolated canonical-identity test modules",
        );
        canonical_module_list_step.dependOn(&run_canonical_module_list.step);
        if (b.args == null) prelude_test_step.dependOn(&run_canonical_test.step);
    }
    // Installation and executable linking share the same archive producer.
    const backend_destination = if (release_subpath) |sub|
        b.fmt("{s}/lib/libnet_backend.a", .{sub})
    else
        "lib/libnet_backend.a";
    if (host_tools) |tools| {
        const backend_archive = @import("native_compile.zig").archive(b, net_backend_lib, tools, host_sanitizers);
        const install_backend = b.addInstallFile(backend_archive.output, backend_destination);
        b.getInstallStep().dependOn(&install_backend.step);
    } else {
        const install_backend = b.addInstallArtifact(net_backend_lib, .{
            .dest_dir = .{ .override = .prefix },
            .dest_sub_path = backend_destination,
        });
        b.getInstallStep().dependOn(&install_backend.step);
    }
    host_compile_probe.add(b, target, optimize, host_tools);
    const linker_test = b.addExecutable(.{
        .name = "vj-host-linker-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    linker_test.root_module.link_libc = true;
    linker_test.root_module.linkSystemLibrary("c++", .{});
    addIsolatedDoctest(b, linker_test, cpp_flags);
    linker_test.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/host_linker_test.cpp", "tests/doctest/engine/support/host_linker_probe.cpp",
    }, .flags = cpp_flags });
    const linker_executable = host_link.finish(b, linker_test, host_tools, host_sanitizers);
    const run_linker_test = linker_executable.run(b);
    run_linker_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_linker_test.has_side_effects = true;
    context.doctest_step.dependOn(&run_linker_test.step);
    const linker_test_step = &run_linker_test.step;
    b.step("test-host-linker", "Qualify loaded cross-unit host relocation identities")
        .dependOn(focusedDoctestRun(b, linker_executable, run_linker_test));
    const selected_linker_module = b.graph.environ_map.get("VJ_GA_TEST_MODULE") orelse "";
    const run_linker_module = linker_executable.run(b);
    run_linker_module.setEnvironmentVariable("VJ_GA_TEST_MODULE", selected_linker_module);
    run_linker_module.has_side_effects = true;
    const linker_module_step = b.step(
        "test-host-linker-module",
        "Run one isolated host-linker test selected with VJ_GA_TEST_MODULE=name",
    );
    linker_module_step.dependOn(&run_linker_module.step);
    const run_linker_module_list = linker_executable.run(b);
    run_linker_module_list.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_linker_module_list.addArg("--list-modules");
    const linker_module_list_step = b.step(
        "list-host-linker-modules",
        "List selectable isolated host-linker test modules",
    );
    linker_module_list_step.dependOn(&run_linker_module_list.step);
    const product = host_link.finish(b, exe, host_tools, host_sanitizers);
    const node_host_step = b.step(
        "node-host",
        "Build the Node-API VJ product host (requires -Dnode_include_dir=<Node include directory>)",
    );
    if (b.option([]const u8, "node_include_dir", "Node-API headers directory used to build the Node host")) |node_include_dir| {
        if (target.result.os.tag != .macos and target.result.os.tag != .linux) {
            @panic("the VJ Node-API host supports macOS and Linux targets only");
        }
        if (target.result.cpu.arch != .aarch64 and target.result.cpu.arch != .x86_64) {
            @panic("the VJ Node-API host supports ARM64 and x86_64 targets only");
        }
        const node_host_net_backend = dependencies.addNodeHostNetworkBackend(&.{ .base = base }, vj_libuv_lib).net_backend_lib;
        compiler_core.addMacOSFrameworkSearchPath(b, node_host_net_backend.root_module, target.result);
        const node_host = b.addLibrary(.{
            .name = "vj_backend_boot_node_host",
            .linkage = .dynamic,
            .max_rss = 4 * 1024 * 1024 * 1024,
            .root_module = b.createModule(.{
                .target = target,
                .optimize = optimize,
                .pic = true,
                .strip = strip,
            }),
        });
        configureRuntimeSanitizer(node_host.root_module, use_asan, use_ubsan, use_tsan);
        node_host.linker_allow_shlib_undefined = true;
        node_host.root_module.addSystemIncludePath(.{ .cwd_relative = node_include_dir });
        node_host.root_module.addCMacro("NAPI_VERSION", "8");
        node_host.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
        node_host.root_module.addCMacro("VJ_RUN_COMPILER_PROFILE", b.fmt("\"{s}\"", .{run_compiler_profile}));
        node_host.root_module.addCMacro("VJ_SEMANTIC_INPUT_FINGERPRINT", b.fmt("\"{s}\"", .{context.base.semantic_input_fingerprint}));
        node_host.root_module.addCMacro("VJ_CPP_EXECUTION_SOLUTION_NAME", "\"component-runtime\"");
        node_host.root_module.addIncludePath(b.path("include"));
        node_host.root_module.addIncludePath(b.path("engine/cpp/include"));
        node_host.root_module.addIncludePath(b.path("src"));
        compiler_core.configureCmarkGfmHeaders(b, node_host);
        node_host.root_module.addCSourceFile(.{
            .file = b.path("engine/cpp/src/node_vj_host.cpp"),
            .flags = cpp_http_flags,
        });
        node_host.root_module.addCSourceFiles(.{ .files = &.{
            "engine/cpp/src/cpp_product_compile.cpp",
            "engine/cpp/src/cpp_product_artifact.cpp",
        }, .flags = cpp_engine_flags });
        addCheckedExecutionSources(b, node_host, cpp_engine_flags, cpp_http_flags, shared_vendor_libraries);
        compiler_core.linkInstalledVjCore(node_host, vj_core);
        addCheckedHostLibraries(b, node_host, target.result, cpp_flags, c_flags, use_libsodium, node_host_net_backend, vj_libuv_lib, shared_vendor_libraries);
        node_host.root_module.link_libc = true;
        node_host.root_module.linkSystemLibrary("c++", .{});
        if (component_baseline) {
            const direct_sanitizers = if (use_tsan) "thread" else if (use_asan and use_ubsan) "address,undefined" else if (use_asan) "address" else if (use_ubsan) "undefined" else "";
            const direct_owner = platform.buildCppDirectCodeOwner(b, target.result, optimize, direct_sanitizers);
            node_host.step.dependOn(direct_owner.step);
            node_host.root_module.addObjectFile(direct_owner.owner_archive);
            node_host.root_module.addObjectFile(direct_owner.assembler_archive);
            node_host.root_module.addIncludePath(b.path("third_party/vendor/asmjit"));
            node_host.root_module.addCMacro("VJ_CPP_COMPONENT_BASELINE", "1");
            node_host.root_module.addObjectFile(direct_owner.component_archive);
        } else if (target.result.os.tag == .linux or checked_runner != null) {
            node_host.root_module.addCSourceFile(.{
                .file = b.path("engine/cpp/src/component_baseline_unavailable.cpp"),
                .flags = cpp_engine_flags,
            });
        }
        const install_node_host = b.addInstallFile(
            node_host.getEmittedBin(),
            if (release_subpath) |sub| b.fmt("{s}/lib/node/vj_backend_boot.node", .{sub}) else "lib/node/vj_backend_boot.node",
        );
        node_host_step.dependOn(&install_node_host.step);
    } else {
        const missing_headers = b.addSystemCommand(&.{
            "python3",
            "-c",
            "raise SystemExit('node-host requires -Dnode_include_dir=<Node include directory>')",
        });
        node_host_step.dependOn(&missing_headers.step);
    }
    if (checked_runner) |runner| {
        const stamp = b.addSystemCommand(&.{"python3"});
        stamp.addFileArg(b.path("scripts/build/release/write_checked_runner_producer.py"));
        stamp.addFileArg(product.output);
        const producer = stamp.addOutputFileArg("vj_run_paired_producer.cpp");
        runner.root_module.addCSourceFile(.{
            .file = producer,
            .flags = cpp_engine_flags,
            .language = .cpp,
        });
        const executable = host_link.finish(b, runner, host_tools, host_sanitizers);
        const destination = if (release_subpath) |sub| b.fmt("{s}/bin/vj-run", .{sub}) else "bin/vj-run";
        const install_runner = b.addInstallFile(executable.output, destination);
        const runner_step = b.step("vj-run", "Install the checked-program deployment runner paired to this compiler");
        runner_step.dependOn(&install_runner.step);
        build_cli_step.dependOn(runner_step);
        b.getInstallStep().dependOn(runner_step);
        checked_runner_install_step = runner_step;
    }
    // Product compilation is independent of the host-linker regression suite.
    // The complete product-test step retains that suite as an explicit gate.
    build_cli_step.dependOn(product.step);
    const task_generics_test = product.run(b);
    task_generics_test.addArg("run");
    task_generics_test.addFileArg(b.path("tests/integration/executableGenericRoots/taskForwarding.vj"));
    const task_close_test = product.run(b);
    task_close_test.addArg("run");
    task_close_test.addFileArg(b.path("tests/integration/executableGenericRoots/taskClose.vj"));
    const task_generics_step = b.step("test-component-task-generics", "Run concrete Task completion inference and alias forwarding through the product compiler");
    task_generics_step.dependOn(&task_generics_test.step);
    task_generics_step.dependOn(&task_close_test.step);
    const numeric_step = b.step("test-component-numeric", "Run checked numeric and exception regressions through the product compiler");
    for ([_][]const u8{
        "tests/integration/bitwiseOperators.vj",
        "tests/integration/numericPromotion.vj",
        "tests/integration/numericErrors.vj",
        "tests/bugs/testNumericCoreContract.vj",
        "tests/misc/testOperatorPowerContract.vj",
        "tests/misc/testExecutableOperatorMatrixContract.vj",
    }) |fixture| {
        const numeric_test = product.run(b);
        numeric_test.addArg("run");
        numeric_test.addFileArg(b.path(fixture));
        numeric_step.dependOn(&numeric_test.step);
    }
    const args_step = b.step("test-component-args", "Run argument snapshot and parser regressions through the product compiler");
    for ([_][]const u8{
        "tests/integration/argsSnapshot.vj",
        "tests/integration/argsParser.vj",
        "tests/integration/argsParserNested.vj",
        "tests/integration/objectOperations.vj",
    }) |fixture| {
        const args_test = product.run(b);
        args_test.setEnvironmentVariable("VJ_DISABLE_INSTALLED_PACKAGES", "1");
        args_test.setEnvironmentVariable("VJ_STDLIB_PATH", b.pathFromRoot("engine/vj/cpp/product/std"));
        args_test.addArg("run");
        args_test.addFileArg(b.path(fixture));
        if (std.mem.eql(u8, fixture, "tests/integration/argsSnapshot.vj"))
            args_test.addArgs(&.{ "--", "hello", "two words" });
        if (std.mem.eql(u8, fixture, "tests/integration/argsParserNested.vj"))
            args_test.expectStdOutEqual("ARGS_PARSE_OK\n");
        args_step.dependOn(&args_test.step);
    }
    const destructure_step = b.step("test-component-destructuring", "Run destructuring regressions through the product compiler");
    for ([_][]const u8{
        "tests/integration/arrayDestructuringDeclaration.vj",
        "tests/integration/recordDestructuringDeclaration.vj",
        "tests/integration/objectDestructuringDeclaration.vj",
        "tests/integration/arrayMatchRest.vj",
        "tests/integration/arrayIterationDestructuring.vj",
        "tests/integration/stringIteration.vj",
        "tests/integration/recordMatch.vj",
        "tests/bugs/testArrayDestructuringAssignment.vj",
        "tests/bugs/testPatternRuntimeContract.vj",
        "tests/misc/testForLoopContract.vj",
    }) |fixture| {
        const destructure_test = product.run(b);
        destructure_test.setEnvironmentVariable("VJ_DISABLE_INSTALLED_PACKAGES", "1");
        destructure_test.setEnvironmentVariable("VJ_STDLIB_PATH", b.pathFromRoot("engine/vj/cpp/product/std"));
        destructure_test.addArg("run");
        destructure_test.addFileArg(b.path(fixture));
        if (std.mem.eql(u8, fixture, "tests/integration/arrayDestructuringDeclaration.vj"))
            destructure_test.expectStdOutEqual("6\n2\n");
        if (std.mem.eql(u8, fixture, "tests/integration/recordDestructuringDeclaration.vj"))
            destructure_test.expectStdOutEqual("8\n");
        if (std.mem.eql(u8, fixture, "tests/integration/objectDestructuringDeclaration.vj"))
            destructure_test.expectStdOutEqual("VJ\n");
        if (std.mem.eql(u8, fixture, "tests/integration/arrayMatchRest.vj"))
            destructure_test.expectStdOutEqual("15\n");
        if (std.mem.eql(u8, fixture, "tests/integration/arrayIterationDestructuring.vj"))
            destructure_test.expectStdOutEqual("21\n");
        if (std.mem.eql(u8, fixture, "tests/integration/stringIteration.vj"))
            destructure_test.expectStdOutEqual("OK\n");
        destructure_step.dependOn(&destructure_test.step);
    }
    const forged_task_close = product.run(b);
    forged_task_close.addArg("check");
    forged_task_close.addFileArg(b.path("tests/stdlib/std/task.vj"));
    forged_task_close.expectExitCode(1);
    forged_task_close.expectStdErrMatch("Private builtin '_task_close' is only available through its owning module");
    task_generics_step.dependOn(&forged_task_close.step);
    for ([_]bool{ false, true }) |aot| {
        const build_task_generics = product.run(b);
        build_task_generics.addArg("build");
        build_task_generics.addFileArg(b.path("tests/integration/executableGenericRoots/taskForwarding.vj"));
        build_task_generics.addArgs(&.{ "--emit", "program", "-o" });
        const program = build_task_generics.addOutputFileArg(if (aot) "taskForwarding.aot.program" else "taskForwarding.program");
        if (aot) build_task_generics.addArg("--aot");
        const run_task_generics = product.run(b);
        run_task_generics.addArg("run");
        run_task_generics.addFileArg(program);
        task_generics_step.dependOn(&run_task_generics.step);
    }
    for ([_]bool{ false, true }) |aot| {
        const build_task_close = product.run(b);
        build_task_close.addArg("build");
        build_task_close.addFileArg(b.path("tests/integration/executableGenericRoots/taskClose.vj"));
        build_task_close.addArgs(&.{ "--emit", "program", "-o" });
        const program = build_task_close.addOutputFileArg(if (aot) "taskClose.aot.program" else "taskClose.program");
        if (aot) build_task_close.addArg("--aot");
        const run_task_close = product.run(b);
        run_task_close.addArg("run");
        run_task_close.addFileArg(program);
        task_generics_step.dependOn(&run_task_close.step);
    }
    for ([_]struct { name: []const u8, diagnostic: []const u8 }{
        .{ .name = "taskScalarRejected", .diagnostic = "expected Task<int>, got int" },
        .{ .name = "taskStringRejected", .diagnostic = "expected Task<string>, got Task<int>" },
        .{ .name = "taskWideningRejected", .diagnostic = "expected Task<float>, got Task<int>" },
    }) |rejection| {
        const reject_task_generics = product.run(b);
        reject_task_generics.addArg("run");
        reject_task_generics.addFileArg(b.path(b.fmt("tests/integration/executableGenericRoots/{s}.vj", .{rejection.name})));
        reject_task_generics.expectExitCode(1);
        reject_task_generics.expectStdOutEqual("");
        reject_task_generics.expectStdErrMatch(rejection.diagnostic);
        task_generics_step.dependOn(&reject_task_generics.step);
    }
    const command_name = if (target.result.os.tag == .windows) "vj.exe" else "vj";
    const install_cpp_entry = b.addInstallFile(product.output, if (release_subpath) |sub|
        b.fmt("{s}/bin/{s}", .{ sub, command_name })
    else
        b.fmt("bin/{s}", .{command_name}));
    b.getInstallStep().dependOn(&install_cpp_entry.step);
    build_cli_step.dependOn(&install_cpp_entry.step);
    const cpp_product = true;

    const stdlib_resource_subdir = "cpp-runtime/stdlib";
    const stdlib_install_subdir = if (release_subpath) |sub|
        b.fmt("{s}/{s}", .{ sub, stdlib_resource_subdir })
    else
        stdlib_resource_subdir;
    // `addInstallDirectory` copies current files but intentionally leaves
    // destination-only files in place. The stdlib directory is a managed
    // product boundary, so stale retired modules must be removed before the
    // current source tree is installed and content validation runs.
    const content_root = if (release_subpath) |sub| b.getInstallPath(.prefix, sub) else b.install_prefix;
    const clean_stdlib = b.addSystemCommand(&.{
        "python3",
        "scripts/build/release/clean_managed_install_subtree.py",
        "--root",
        content_root,
        "--relative",
        stdlib_resource_subdir,
    });
    clean_stdlib.setCwd(b.path("."));
    const vj_install_stdlib = b.addInstallDirectory(.{
        .source_dir = b.path("engine/vj/cpp/product"),
        .install_dir = .prefix,
        .install_subdir = stdlib_install_subdir,
    });
    vj_install_stdlib.step.dependOn(&clean_stdlib.step);
    b.getInstallStep().dependOn(&vj_install_stdlib.step);
    build_cli_step.dependOn(&vj_install_stdlib.step);

    // A native install publishes one authenticated standard-library execution
    // package beside its source modules.  It is built by the installed CLI
    // itself, so ordinary `vj run` can load the stable package boundary
    // instead of rebuilding the imported standard-library graph on every run.
    if (cpp_product and target.result.cpu.arch == b.graph.host.result.cpu.arch and
        target.result.os.tag == b.graph.host.result.os.tag and
        target.result.abi == b.graph.host.result.abi)
    {
        const stdlib_package = b.addSystemCommand(&.{
            "python3",       "scripts/build/release/build_stdlib_package.py",
            "--binary",      b.fmt("{s}/bin/{s}", .{ content_root, command_name }),
            "--stdlib-root", b.fmt("{s}/{s}/std", .{ content_root, stdlib_resource_subdir }),
            "--output-root", content_root,
        });
        stdlib_package.setCwd(b.path("."));
        stdlib_package.step.dependOn(&install_cpp_entry.step);
        stdlib_package.step.dependOn(&vj_install_stdlib.step);
        b.getInstallStep().dependOn(&stdlib_package.step);
        build_cli_step.dependOn(&stdlib_package.step);
    }

    if (cpp_product and (target.result.os.tag == .linux or target.result.os.tag == .macos) and
        target.result.cpu.arch == b.graph.host.result.cpu.arch and
        target.result.os.tag == b.graph.host.result.os.tag and
        target.result.abi == b.graph.host.result.abi)
    {
        const expected_identity = b.fmt(
            "{{\"schema\":\"vj-build-info/v1\",\"executionSolution\":\"{s}\",\"startupPolicy\":\"{s}\",\"buildConfiguration\":{{\"target\":\"{s}\",\"targetTriple\":\"{s}\",\"optimization\":\"{s}\",\"linkage\":\"{s}\",\"sanitizer\":\"{s}\",\"llvmAvailable\":{s}}}}}",
            .{ "component-runtime", "component", artifact_layout.targetName(target.result), target.result.zigTriple(b.allocator) catch @panic("target triple unavailable"), @tagName(optimize), cli_linkage, if (use_asan and use_ubsan) "asan,ubsan" else if (use_asan) "asan" else if (use_ubsan) "ubsan" else if (use_tsan) "tsan" else "none", if (llvm_available) "true" else "false" },
        );
        const receipt = b.addSystemCommand(&.{ "python3", "scripts/build/release/cpp_release_inputs.py", "write-build-receipt", "--root", content_root, "--layout", if (release_subpath != null) "release" else "installed", "--expected", expected_identity });
        receipt.setCwd(b.path("."));
        // Depend on the installed selected files, not the aggregate CLI step,
        // which itself admits this receipt. This keeps the graph acyclic.
        for (build_cli_step.dependencies.items) |dependency| receipt.step.dependOn(dependency);
        if (release_subpath != null) {
            if (checked_runner_install_step) |runner_step| receipt.step.dependOn(runner_step);
        }
        build_cli_step.dependOn(&receipt.step);
        b.getInstallStep().dependOn(&receipt.step);
    }

    const install_vj_release_step = b.step("install-vj-release", "Install the VJ release executables below the isolated artifact prefix");
    install_vj_release_step.dependOn(b.getInstallStep());

    // The component scheduler tests are part of the maintained replacement
    // owner. Keep them in the guarded graph so a green product build cannot
    // hide an uncompiled scheduler regression behind retired frontend tests.
    const scheduler_direct_owner: ?platform.DirectCodeOwnerBuild = if (component_baseline) blk: {
        const direct_sanitizers = if (use_tsan) "thread" else if (use_asan and use_ubsan) "address,undefined" else if (use_asan) "address" else if (use_ubsan) "undefined" else "";
        break :blk platform.buildCppDirectCodeOwner(b, target.result, optimize, direct_sanitizers);
    } else null;
    const component_scheduler_test = b.addExecutable(.{
        .name = "vj-component-scheduler-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_scheduler_test.root_module, use_asan, use_ubsan, use_tsan);
    addIsolatedDoctest(b, component_scheduler_test, cpp_flags);
    component_scheduler_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/component_job_scheduler_queue_test.cpp"),
        .flags = cpp_flags,
    });
    component_scheduler_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/src/value_store.cpp",
        "engine/cpp/src/component_json.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_flags });
    if (scheduler_direct_owner) |direct_owner| {
        component_scheduler_test.step.dependOn(direct_owner.step);
        component_scheduler_test.root_module.addObjectFile(direct_owner.owner_archive);
        component_scheduler_test.root_module.addObjectFile(direct_owner.assembler_archive);
        component_scheduler_test.root_module.addObjectFile(direct_owner.component_archive);
        component_scheduler_test.root_module.addIncludePath(b.path("third_party/vendor/asmjit"));
        component_scheduler_test.root_module.addCMacro("VJ_CPP_COMPONENT_BASELINE", "1");
    }
    component_scheduler_test.root_module.addIncludePath(b.path("include"));
    component_scheduler_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_scheduler_test.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    component_scheduler_test.root_module.addIncludePath(b.path("src/vendor/sqlite/amalgamation"));
    component_scheduler_test.root_module.addIncludePath(b.path("third_party/vendor/libbcrypt"));
    component_scheduler_test.root_module.addIncludePath(.{ .cwd_relative = artifact_layout.dependencyPath(b, "libsodium", "include") });
    component_scheduler_test.root_module.addIncludePath(b.path("src/vendor/uWebSockets/src"));
    component_scheduler_test.root_module.addIncludePath(b.path("src/vendor/uSockets/src"));
    component_scheduler_test.root_module.addIncludePath(b.path("third_party/vendor/fmt/include"));
    component_scheduler_test.root_module.addIncludePath(b.path("src/vendor/mbedtls/include"));
    component_scheduler_test.root_module.addIncludePath(b.path("src/vendor/mbedtls/library"));
    component_scheduler_test.root_module.link_libc = true;
    component_scheduler_test.root_module.linkSystemLibrary("c++", .{});
    addCheckedHostLibraries(b, component_scheduler_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
    component_scheduler_test.root_module.linkLibrary(vj_core);
    const component_scheduler_test_executable = host_link.finish(b, component_scheduler_test, host_tools, host_sanitizers);
    const run_component_scheduler_test = component_scheduler_test_executable.run(b);
    includeIsolatedDoctest(b, context.doctest_step, component_scheduler_test_executable);
    const component_scheduler_queue_test_step = b.step(
        "test-component-scheduler-queue",
        "Run the isolated scheduler queue and synchronous-root retirement module",
    );
    component_scheduler_queue_test_step.dependOn(focusedDoctestRun(b, component_scheduler_test_executable, run_component_scheduler_test));
    const component_scheduler_test_step = b.step("test-component-scheduler", "Run the maintained component scheduler regression suite");
    component_scheduler_test_step.dependOn(&run_component_scheduler_test.step);
    component_scheduler_test_step.dependOn(linker_test_step);

    const component_frame_test = b.addExecutable(.{
        .name = "vj-component-frame-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_frame_test.root_module, use_asan, use_ubsan, use_tsan);
    addIsolatedDoctest(b, component_frame_test, cpp_flags);
    component_frame_test.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/component_frame_test.cpp",
        "engine/cpp/src/value_store.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_flags });
    component_frame_test.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = c_flags,
    });
    component_frame_test.root_module.addIncludePath(b.path("include"));
    component_frame_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_frame_test.root_module.link_libc = true;
    component_frame_test.root_module.linkSystemLibrary("c++", .{});
    component_frame_test.root_module.linkLibrary(vj_core);
    const component_frame_executable = host_link.finish(b, component_frame_test, host_tools, host_sanitizers);
    const run_component_frame_test = component_frame_executable.run(b);
    includeIsolatedDoctest(b, context.doctest_step, component_frame_executable);
    const component_frame_test_step = b.step(
        "test-component-frame",
        "Run the isolated component frame publication and root-lifetime module",
    );
    component_frame_test_step.dependOn(focusedDoctestRun(b, component_frame_executable, run_component_frame_test));

    const component_heap_test = b.addExecutable(.{
        .name = "vj-component-heap-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_heap_test.root_module, use_asan, use_ubsan, use_tsan);
    addIsolatedDoctest(b, component_heap_test, cpp_flags);
    component_heap_test.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/component_heap_test.cpp",
        "engine/cpp/src/value_store.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_flags });
    component_heap_test.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = c_flags,
    });
    component_heap_test.root_module.addIncludePath(b.path("include"));
    component_heap_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_heap_test.root_module.link_libc = true;
    component_heap_test.root_module.linkSystemLibrary("c++", .{});
    component_heap_test.root_module.linkLibrary(vj_core);
    const component_heap_executable = host_link.finish(b, component_heap_test, host_tools, host_sanitizers);
    const run_component_heap_test = component_heap_executable.run(b);
    includeIsolatedDoctest(b, context.doctest_step, component_heap_executable);
    b.step("test-component-heap", "Run the isolated component heap and collection module")
        .dependOn(focusedDoctestRun(b, component_heap_executable, run_component_heap_test));

    const component_resource_test = b.addExecutable(.{
        .name = "vj-component-resource-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_resource_test.root_module, use_asan, use_ubsan, use_tsan);
    addIsolatedDoctest(b, component_resource_test, cpp_flags);
    component_resource_test.root_module.addSystemIncludePath(b.path("third_party/vendor/doctest"));
    component_resource_test.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/component_resource_test.cpp",
        "engine/cpp/src/value_store.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_flags });
    component_resource_test.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = c_flags,
    });
    component_resource_test.root_module.addIncludePath(b.path("include"));
    component_resource_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_resource_test.root_module.link_libc = true;
    component_resource_test.root_module.linkSystemLibrary("c++", .{});
    component_resource_test.root_module.linkLibrary(vj_core);
    const component_resource_executable = host_link.finish(b, component_resource_test, host_tools, host_sanitizers);
    const run_component_resource_test = component_resource_executable.run(b);
    includeIsolatedDoctest(b, context.doctest_step, component_resource_executable);
    b.step("test-component-resource", "Run the isolated component resource capability module")
        .dependOn(focusedDoctestRun(b, component_resource_executable, run_component_resource_test));

    const component_environment_builder_test = b.addExecutable(.{
        .name = "vj-component-environment-builder-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_environment_builder_test.root_module, use_asan, use_ubsan, use_tsan);
    addIsolatedDoctest(b, component_environment_builder_test, cpp_flags);
    component_environment_builder_test.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/component_environment_builder_test.cpp",
        "engine/cpp/src/value_store.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_flags });
    component_environment_builder_test.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = c_flags,
    });
    component_environment_builder_test.root_module.addIncludePath(b.path("include"));
    component_environment_builder_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_environment_builder_test.root_module.addIncludePath(.{ .cwd_relative = artifact_layout.dependencyPath(b, "libsodium", "include") });
    component_environment_builder_test.root_module.link_libc = true;
    component_environment_builder_test.root_module.linkSystemLibrary("c++", .{});
    component_environment_builder_test.root_module.linkLibrary(vj_core);
    const component_environment_builder_executable = host_link.finish(b, component_environment_builder_test, host_tools, host_sanitizers);
    const run_component_environment_builder_test = component_environment_builder_executable.run(b);
    includeIsolatedDoctest(b, context.doctest_step, component_environment_builder_executable);
    b.step("test-component-environment-builder", "Run the isolated component environment builder module")
        .dependOn(focusedDoctestRun(b, component_environment_builder_executable, run_component_environment_builder_test));

    const component_process_environment_test = b.addExecutable(.{
        .name = "vj-component-process-environment-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_process_environment_test.root_module, use_asan, use_ubsan, use_tsan);
    addIsolatedDoctest(b, component_process_environment_test, cpp_flags);
    component_process_environment_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/tests/component_process_environment_test.cpp",
        "engine/cpp/src/value_store.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_flags });
    component_process_environment_test.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = c_flags,
    });
    component_process_environment_test.root_module.addIncludePath(b.path("include"));
    component_process_environment_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_process_environment_test.root_module.link_libc = true;
    component_process_environment_test.root_module.linkSystemLibrary("c++", .{});
    component_process_environment_test.root_module.linkLibrary(vj_core);
    const component_process_environment_executable = host_link.finish(b, component_process_environment_test, host_tools, host_sanitizers);
    const run_component_process_environment_test = component_process_environment_executable.run(b);
    includeIsolatedDoctest(b, context.doctest_step, component_process_environment_executable);
    b.step("test-component-process-environment", "Verify process uncaughtException listener ID ownership")
        .dependOn(focusedDoctestRun(b, component_process_environment_executable, run_component_process_environment_test));

    const component_child_process_test = b.addExecutable(.{
        .name = "vj-component-child-process-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_child_process_test.root_module, use_asan, use_ubsan, use_tsan);
    component_child_process_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/tests/component_child_process_service_test.cpp",
        "engine/cpp/src/component_child_process_service.cpp",
    }, .flags = cpp_flags });
    component_child_process_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_child_process_test.root_module.link_libc = true;
    component_child_process_test.root_module.linkSystemLibrary("c++", .{});
    const component_child_process_executable = host_link.finish(b, component_child_process_test, host_tools, host_sanitizers);
    const run_component_child_process_test = component_child_process_executable.run(b);
    includeIsolatedDoctest(b, context.doctest_step, component_child_process_executable);
    b.step("test-component-child-process", "Verify raw POSIX child streams and lifecycle")
        .dependOn(focusedDoctestRun(b, component_child_process_executable, run_component_child_process_test));

    const component_job_external_completion_test = b.addExecutable(.{
        .name = "vj-component-job-external-completion-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_job_external_completion_test.root_module, use_asan, use_ubsan, use_tsan);
    addIsolatedDoctest(b, component_job_external_completion_test, cpp_flags);
    component_job_external_completion_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/tests/component_job_external_completion_test.cpp",
        "engine/cpp/src/value_store.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/json_value_host.cpp",
        "engine/cpp/src/component_json.cpp",
        "engine/cpp/src/sqlite_connection.cpp",
        "engine/cpp/src/http_transport.cpp",
        "engine/cpp/src/host_loop.cpp",
    }, .flags = cpp_http_flags });
    if (scheduler_direct_owner) |direct_owner| {
        component_job_external_completion_test.step.dependOn(direct_owner.step);
        component_job_external_completion_test.root_module.addObjectFile(direct_owner.owner_archive);
        component_job_external_completion_test.root_module.addObjectFile(direct_owner.assembler_archive);
        component_job_external_completion_test.root_module.addObjectFile(direct_owner.component_archive);
        component_job_external_completion_test.root_module.addIncludePath(b.path("third_party/vendor/asmjit"));
        component_job_external_completion_test.root_module.addCMacro("VJ_CPP_COMPONENT_BASELINE", "1");
    }
    addCheckedHostLibraries(b, component_job_external_completion_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
    addCheckedExecutionIncludes(b, component_job_external_completion_test);
    component_job_external_completion_test.root_module.link_libc = true;
    component_job_external_completion_test.root_module.linkSystemLibrary("c++", .{});
    component_job_external_completion_test.root_module.linkLibrary(vj_core);
    component_job_external_completion_test.root_module.linkLibrary(shared_vendor_libraries.simdutf);
    const component_job_external_completion_executable = host_link.finish(b, component_job_external_completion_test, host_tools, host_sanitizers);
    const run_component_job_external_completion_test = component_job_external_completion_executable.run(b);
    includeIsolatedDoctest(b, context.doctest_step, component_job_external_completion_executable);
    b.step("test-component-job-external-completion", "Verify waiter-local external Task completion ordering")
        .dependOn(focusedDoctestRun(b, component_job_external_completion_executable, run_component_job_external_completion_test));

    const native_yield_poll_test = b.addExecutable(.{
        .name = "vj-component-native-yield-poll-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(native_yield_poll_test.root_module, use_asan, use_ubsan, use_tsan);
    addIsolatedDoctest(b, native_yield_poll_test, cpp_flags);
    native_yield_poll_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/component_native_yield_poll_test.cpp"),
        .flags = cpp_flags,
    });
    native_yield_poll_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    native_yield_poll_test.root_module.link_libc = true;
    native_yield_poll_test.root_module.linkSystemLibrary("c++", .{});
    const native_yield_poll_executable = host_link.finish(
        b,
        native_yield_poll_test,
        host_tools,
        host_sanitizers,
    );
    const run_native_yield_poll_test = native_yield_poll_executable.run(b);
    includeIsolatedDoctest(b, context.doctest_step, native_yield_poll_executable);
    run_native_yield_poll_test.setEnvironmentVariable(
        "VJ_GA_TEST_MODULE",
        b.graph.environ_map.get("VJ_GA_TEST_MODULE") orelse "",
    );
    const native_yield_poll_test_step = b.step(
        "test-component-native-yield-poll",
        "Run the isolated native host-wake budget-gate module",
    );
    native_yield_poll_test_step.dependOn(focusedDoctestRun(b, native_yield_poll_executable, run_native_yield_poll_test));

    // Startup tracing must stay bounded and retain audit-critical profile
    // phases even after dynamic package identities saturate its fixed tables.
    const startup_trace_test = b.addExecutable(.{
        .name = "vj-startup-trace-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(startup_trace_test.root_module, use_asan, use_ubsan, use_tsan);
    startup_trace_test.root_module.addCSourceFiles(.{ .files = &.{
        "tests/unit/runtime/test_startup_trace_clock.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_flags });
    startup_trace_test.root_module.addIncludePath(b.path("include"));
    startup_trace_test.root_module.link_libc = true;
    startup_trace_test.root_module.linkSystemLibrary("c++", .{});
    const startup_trace_test_host = host_link.finish(
        b,
        startup_trace_test,
        host_tools,
        host_sanitizers,
    );
    const startup_trace_enabled_run = startup_trace_test_host.run(b);
    startup_trace_enabled_run.addArg("enabled");
    const startup_trace_disabled_run = startup_trace_test_host.run(b);
    startup_trace_disabled_run.addArg("disabled");
    const startup_trace_test_step = b.step(
        "test-startup-trace",
        "Verify bounded startup trace retention and artifact phase priority",
    );
    startup_trace_test_step.dependOn(&startup_trace_enabled_run.step);
    startup_trace_test_step.dependOn(&startup_trace_disabled_run.step);

    // Diagnostic evidence must attribute tier work to the executing function.
    // Keep its regression executable in the same guarded graph as the runtime.
    const component_profile_test = b.addExecutable(.{
        .name = "vj-component-cost-profile-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_profile_test.root_module, use_asan, use_ubsan, use_tsan);
    addIsolatedDoctest(b, component_profile_test, cpp_flags);
    component_profile_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/component_cost_profile_test.cpp"),
        .flags = cpp_flags,
    });
    component_profile_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_profile_test.root_module.link_libc = true;
    component_profile_test.root_module.linkSystemLibrary("c++", .{});
    const component_profile_executable = host_link.finish(b, component_profile_test, host_tools, host_sanitizers);
    const selected_cost_profile_module = b.graph.environ_map.get("VJ_GA_TEST_MODULE") orelse "";
    const run_component_profile_module = component_profile_executable.run(b);
    run_component_profile_module.setEnvironmentVariable("VJ_GA_TEST_MODULE", selected_cost_profile_module);
    run_component_profile_module.has_side_effects = true;
    const component_profile_module_step = b.step(
        "test-component-cost-profile-module",
        "Run one isolated cost-profile test selected with VJ_GA_TEST_MODULE=name",
    );
    component_profile_module_step.dependOn(&run_component_profile_module.step);
    const run_component_profile_module_list = component_profile_executable.run(b);
    run_component_profile_module_list.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_component_profile_module_list.addArg("--list-modules");
    const component_profile_module_list_step = b.step(
        "list-component-cost-profile-modules",
        "List the selectable isolated cost-profile test modules",
    );
    component_profile_module_list_step.dependOn(&run_component_profile_module_list.step);
    const run_component_profile_test = component_profile_executable.run(b);
    run_component_profile_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_component_profile_test.has_side_effects = true;
    context.doctest_step.dependOn(&run_component_profile_test.step);
    run_component_profile_test.step.dependOn(linker_test_step);
    const component_profile_test_step = b.step("test-component-cost-profile", "Run function and tier diagnostic attribution regressions");
    component_profile_test_step.dependOn(focusedDoctestRun(b, component_profile_executable, run_component_profile_test));

    const component_candidate_allocator_test = b.addExecutable(.{
        .name = "vj-component-candidate-allocator-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_candidate_allocator_test.root_module, use_asan, use_ubsan, use_tsan);
    addIsolatedDoctest(b, component_candidate_allocator_test, cpp_flags);
    component_candidate_allocator_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/component_candidate_allocator_test.cpp"),
        .flags = cpp_flags,
    });
    component_candidate_allocator_test.root_module.addIncludePath(b.path("include"));
    component_candidate_allocator_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_candidate_allocator_test.root_module.link_libc = true;
    component_candidate_allocator_test.root_module.linkSystemLibrary("c++", .{});
    const component_candidate_allocator_executable = host_link.finish(
        b,
        component_candidate_allocator_test,
        host_tools,
        host_sanitizers,
    );
    const selected_candidate_allocator_module = b.graph.environ_map.get("VJ_GA_TEST_MODULE") orelse "";
    const run_component_candidate_allocator_module = component_candidate_allocator_executable.run(b);
    run_component_candidate_allocator_module.setEnvironmentVariable(
        "VJ_GA_TEST_MODULE",
        selected_candidate_allocator_module,
    );
    run_component_candidate_allocator_module.has_side_effects = true;
    const component_candidate_allocator_module_step = b.step(
        "test-component-candidate-allocator-module",
        "Run one isolated candidate-allocator test selected with VJ_GA_TEST_MODULE=name",
    );
    component_candidate_allocator_module_step.dependOn(&run_component_candidate_allocator_module.step);
    const run_component_candidate_allocator_module_list = component_candidate_allocator_executable.run(b);
    run_component_candidate_allocator_module_list.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_component_candidate_allocator_module_list.addArg("--list-modules");
    const component_candidate_allocator_module_list_step = b.step(
        "list-component-candidate-allocator-modules",
        "List selectable isolated candidate-allocator test modules",
    );
    component_candidate_allocator_module_list_step.dependOn(&run_component_candidate_allocator_module_list.step);
    const run_component_candidate_allocator_test = component_candidate_allocator_executable.run(b);
    run_component_candidate_allocator_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_component_candidate_allocator_test.has_side_effects = true;
    context.doctest_step.dependOn(&run_component_candidate_allocator_test.step);
    const component_candidate_allocator_test_step = b.step(
        "test-component-candidate-allocator",
        "Verify isolated candidate allocator and compiler-pool ownership contracts",
    );
    component_candidate_allocator_test_step.dependOn(focusedDoctestRun(b, component_candidate_allocator_executable, run_component_candidate_allocator_test));

    const component_request_tier_ledger_test = b.addExecutable(.{
        .name = "vj-component-request-tier-ledger-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_request_tier_ledger_test.root_module, use_asan, use_ubsan, use_tsan);
    addIsolatedDoctest(b, component_request_tier_ledger_test, cpp_flags);
    component_request_tier_ledger_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/component_request_tier_ledger_test.cpp"),
        .flags = cpp_flags,
    });
    component_request_tier_ledger_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_request_tier_ledger_test.root_module.link_libc = true;
    component_request_tier_ledger_test.root_module.linkSystemLibrary("c++", .{});
    const component_request_tier_ledger_executable = host_link.finish(
        b,
        component_request_tier_ledger_test,
        host_tools,
        host_sanitizers,
    );
    const run_component_request_tier_ledger_test = component_request_tier_ledger_executable.run(b);
    run_component_request_tier_ledger_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_component_request_tier_ledger_test.has_side_effects = true;
    context.doctest_step.dependOn(&run_component_request_tier_ledger_test.step);
    run_component_request_tier_ledger_test.step.dependOn(linker_test_step);
    const component_request_tier_ledger_test_step = b.step(
        "test-component-request-tier-ledger",
        "Verify bounded per-request tier attribution retention and abort snapshots",
    );
    component_request_tier_ledger_test_step.dependOn(focusedDoctestRun(b, component_request_tier_ledger_executable, run_component_request_tier_ledger_test));
    const selected_request_tier_module = b.graph.environ_map.get("VJ_GA_TEST_MODULE") orelse "";
    const run_component_request_tier_ledger_module = component_request_tier_ledger_executable.run(b);
    run_component_request_tier_ledger_module.setEnvironmentVariable("VJ_GA_TEST_MODULE", selected_request_tier_module);
    run_component_request_tier_ledger_module.has_side_effects = true;
    const component_request_tier_ledger_module_step = b.step(
        "test-component-request-tier-ledger-module",
        "Run one isolated request-tier ledger test selected with VJ_GA_TEST_MODULE=name",
    );
    component_request_tier_ledger_module_step.dependOn(&run_component_request_tier_ledger_module.step);
    const run_component_request_tier_ledger_module_list = component_request_tier_ledger_executable.run(b);
    run_component_request_tier_ledger_module_list.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_component_request_tier_ledger_module_list.addArg("--list-modules");
    const component_request_tier_ledger_module_list_step = b.step(
        "list-component-request-tier-ledger-modules",
        "List the selectable isolated request-tier ledger test modules",
    );
    component_request_tier_ledger_module_list_step.dependOn(&run_component_request_tier_ledger_module_list.step);

    // Candidate-memory ownership is a separate acceptance boundary: keep its
    // allocator and shared-budget checks in their own process and build step.
    const component_candidate_memory_test = b.addExecutable(.{
        .name = "vj-component-candidate-memory-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_candidate_memory_test.root_module, use_asan, use_ubsan, use_tsan);
    addIsolatedDoctest(b, component_candidate_memory_test, cpp_flags);
    component_candidate_memory_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/component_candidate_memory_test.cpp"),
        .flags = cpp_flags,
    });
    component_candidate_memory_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_candidate_memory_test.root_module.link_libc = true;
    component_candidate_memory_test.root_module.linkSystemLibrary("c++", .{});
    const component_candidate_memory_executable = host_link.finish(
        b,
        component_candidate_memory_test,
        host_tools,
        host_sanitizers,
    );
    const run_component_candidate_memory_test = component_candidate_memory_executable.run(b);
    run_component_candidate_memory_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    const selected_candidate_memory_module = b.graph.environ_map.get("VJ_GA_TEST_MODULE") orelse "";
    const run_component_candidate_memory_module = component_candidate_memory_executable.run(b);
    run_component_candidate_memory_module.setEnvironmentVariable(
        "VJ_GA_TEST_MODULE",
        selected_candidate_memory_module,
    );
    run_component_candidate_memory_module.has_side_effects = true;
    const candidate_memory_module_step = b.step(
        "test-component-candidate-memory-module",
        "Run one isolated candidate-memory test selected with VJ_GA_TEST_MODULE=name",
    );
    candidate_memory_module_step.dependOn(&run_component_candidate_memory_module.step);
    const run_component_candidate_memory_module_list = component_candidate_memory_executable.run(b);
    run_component_candidate_memory_module_list.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_component_candidate_memory_module_list.addArg("--list-modules");
    const candidate_memory_module_list_step = b.step(
        "list-component-candidate-memory-modules",
        "List selectable isolated candidate-memory test modules",
    );
    candidate_memory_module_list_step.dependOn(&run_component_candidate_memory_module_list.step);
    run_component_candidate_memory_test.has_side_effects = true;
    context.doctest_step.dependOn(&run_component_candidate_memory_test.step);
    const component_candidate_memory_test_step = b.step(
        "test-component-candidate-memory",
        "Verify isolated candidate-generation owners share one bounded promotion budget",
    );
    component_candidate_memory_test_step.dependOn(focusedDoctestRun(b, component_candidate_memory_executable, run_component_candidate_memory_test));

    // Retry policy transitions are separate modules so quiet-window, failure,
    // memory-pressure, and saturated-deadline state cannot leak between cases.
    const component_candidate_retry_test = b.addExecutable(.{
        .name = "vj-component-candidate-retry-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_candidate_retry_test.root_module, use_asan, use_ubsan, use_tsan);
    addIsolatedDoctest(b, component_candidate_retry_test, cpp_flags);
    component_candidate_retry_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/component_candidate_retry_test.cpp"),
        .flags = cpp_flags,
    });
    component_candidate_retry_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_candidate_retry_test.root_module.link_libc = true;
    component_candidate_retry_test.root_module.linkSystemLibrary("c++", .{});
    const component_candidate_retry_executable = host_link.finish(
        b,
        component_candidate_retry_test,
        host_tools,
        host_sanitizers,
    );
    const run_component_candidate_retry_test = component_candidate_retry_executable.run(b);
    run_component_candidate_retry_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_component_candidate_retry_test.has_side_effects = true;
    context.doctest_step.dependOn(&run_component_candidate_retry_test.step);
    const component_candidate_retry_test_step = b.step(
        "test-component-candidate-retry",
        "Run isolated candidate-retry policy modules",
    );
    component_candidate_retry_test_step.dependOn(focusedDoctestRun(b, component_candidate_retry_executable, run_component_candidate_retry_test));

    const selected_candidate_retry_module = b.graph.environ_map.get("VJ_GA_TEST_MODULE") orelse "";
    const run_component_candidate_retry_module = component_candidate_retry_executable.run(b);
    run_component_candidate_retry_module.setEnvironmentVariable(
        "VJ_GA_TEST_MODULE",
        selected_candidate_retry_module,
    );
    run_component_candidate_retry_module.has_side_effects = true;
    const component_candidate_retry_module_step = b.step(
        "test-component-candidate-retry-module",
        "Run one isolated candidate-retry test selected with VJ_GA_TEST_MODULE=name",
    );
    component_candidate_retry_module_step.dependOn(&run_component_candidate_retry_module.step);

    const run_component_candidate_retry_module_list = component_candidate_retry_executable.run(b);
    run_component_candidate_retry_module_list.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_component_candidate_retry_module_list.addArg("--list-modules");
    const component_candidate_retry_module_list_step = b.step(
        "list-component-candidate-retry-modules",
        "List selectable isolated candidate-retry test modules",
    );
    component_candidate_retry_module_list_step.dependOn(&run_component_candidate_retry_module_list.step);

    const crypto_uuid_test = b.addExecutable(.{
        .name = "vj-component-crypto-uuid-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(crypto_uuid_test.root_module, use_asan, use_ubsan, use_tsan);
    addIsolatedDoctest(b, crypto_uuid_test, cpp_flags);
    crypto_uuid_test.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/crypto_uuid_test.cpp",
        "engine/cpp/src/value_store.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_flags });
    crypto_uuid_test.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = c_flags,
    });
    crypto_uuid_test.root_module.addIncludePath(b.path("include"));
    crypto_uuid_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    crypto_uuid_test.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    crypto_uuid_test.root_module.link_libc = true;
    crypto_uuid_test.root_module.linkSystemLibrary("c++", .{});
    compiler_core.linkThirdPartyCrypto(b, crypto_uuid_test, target.result, cpp_flags, use_libsodium, .{
        .skip_crypto_c = true,
        .skip_project_crypto_cpp = true,
        .skip_modern_uuid = true,
        .skip_mbedtls = true,
    });
    const crypto_uuid_executable = host_link.finish(b, crypto_uuid_test, host_tools, host_sanitizers);
    const run_crypto_uuid_test = crypto_uuid_executable.run(b);
    run_crypto_uuid_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_crypto_uuid_test.has_side_effects = true;
    context.doctest_step.dependOn(&run_crypto_uuid_test.step);
    const crypto_uuid_test_step = b.step(
        "test-component-crypto-uuid",
        "Run isolated UUID format, concurrent entropy, and fork-reseed modules",
    );
    crypto_uuid_test_step.dependOn(focusedDoctestRun(b, crypto_uuid_executable, run_crypto_uuid_test));
    const selected_crypto_uuid_module = b.graph.environ_map.get("VJ_GA_TEST_MODULE") orelse "";
    const run_crypto_uuid_module = crypto_uuid_executable.run(b);
    run_crypto_uuid_module.setEnvironmentVariable("VJ_GA_TEST_MODULE", selected_crypto_uuid_module);
    run_crypto_uuid_module.has_side_effects = true;
    const crypto_uuid_module_step = b.step(
        "test-component-crypto-uuid-module",
        "Run one isolated UUID test selected with VJ_GA_TEST_MODULE=name",
    );
    crypto_uuid_module_step.dependOn(&run_crypto_uuid_module.step);
    const run_crypto_uuid_module_list = crypto_uuid_executable.run(b);
    run_crypto_uuid_module_list.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_crypto_uuid_module_list.addArg("--list-modules");
    const crypto_uuid_module_list_step = b.step(
        "list-component-crypto-uuid-modules",
        "List selectable isolated UUID test modules",
    );
    crypto_uuid_module_list_step.dependOn(&run_crypto_uuid_module_list.step);

    // Operation hydration has no compiler/backend dependency. Keep its
    // publication/lifetime tests independently runnable in the guarded graph.
    const component_operation_table_test = b.addExecutable(.{
        .name = "vj-component-operation-table-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_operation_table_test.root_module, use_asan, use_ubsan, use_tsan);
    doctest.addIsolatedRunner(b, component_operation_table_test, cpp_flags);
    component_operation_table_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/component_operation_table_test.cpp"),
        .flags = cpp_flags,
    });
    component_operation_table_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_operation_table_test.root_module.addIncludePath(b.path("include"));
    component_operation_table_test.root_module.link_libc = true;
    component_operation_table_test.root_module.linkSystemLibrary("c++", .{});
    const component_operation_table_executable = host_link.finish(b, component_operation_table_test, host_tools, host_sanitizers);
    const run_component_operation_table_test = component_operation_table_executable.run(b);
    context.doctest_step.dependOn(&run_component_operation_table_test.step);
    const component_operation_table_test_step = b.step("test-component-operation-table", "Validate immutable operation-table publication and lifetime");
    component_operation_table_test_step.dependOn(focusedDoctestRun(b, component_operation_table_executable, run_component_operation_table_test));

    // CFG feedback facts are pure checked metadata, with no backend dependency.
    const cfg_feedback_test = b.addExecutable(.{
        .name = "vj-checked-cfg-feedback-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(cfg_feedback_test.root_module, use_asan, use_ubsan, use_tsan);
    doctest.addIsolatedRunner(b, cfg_feedback_test, cpp_flags);
    cfg_feedback_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/checked_cfg_feedback_test.cpp"),
        .flags = cpp_flags,
    });
    cfg_feedback_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    cfg_feedback_test.root_module.addIncludePath(b.path("include"));
    cfg_feedback_test.root_module.link_libc = true;
    cfg_feedback_test.root_module.linkSystemLibrary("c++", .{});
    const cfg_feedback_executable = host_link.finish(b, cfg_feedback_test, host_tools, host_sanitizers);
    const run_cfg_feedback_test = cfg_feedback_executable.run(b);
    context.doctest_step.dependOn(&run_cfg_feedback_test.step);
    const cfg_feedback_test_step = b.step("test-checked-cfg-feedback", "Validate checked CFG feedback facts and generation isolation");
    cfg_feedback_test_step.dependOn(focusedDoctestRun(b, cfg_feedback_executable, run_cfg_feedback_test));

    // Type-transfer reuse is an owner-local admission optimization. Keep its
    // independent-function and capture-component proof separate from product GA runs.
    const cfg_type_transfer_test = b.addExecutable(.{
        .name = "vj-checked-cfg-type-transfer-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(cfg_type_transfer_test.root_module, use_asan, use_ubsan, use_tsan);
    addIsolatedDoctest(b, cfg_type_transfer_test, cpp_flags);
    cfg_type_transfer_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/checked_cfg_type_transfer_reuse_test.cpp"),
        .flags = cpp_flags,
    });
    cfg_type_transfer_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    cfg_type_transfer_test.root_module.addIncludePath(b.path("include"));
    cfg_type_transfer_test.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    cfg_type_transfer_test.root_module.link_libc = true;
    cfg_type_transfer_test.root_module.linkSystemLibrary("c++", .{});
    compiler_core.linkInstalledVjCore(cfg_type_transfer_test, vj_core);
    const cfg_type_transfer_executable = host_link.finish(
        b,
        cfg_type_transfer_test,
        host_tools,
        host_sanitizers,
    );
    const run_cfg_type_transfer_test = cfg_type_transfer_executable.run(b);
    run_cfg_type_transfer_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_cfg_type_transfer_test.has_side_effects = true;
    context.doctest_step.dependOn(&run_cfg_type_transfer_test.step);
    const cfg_type_transfer_test_step = b.step(
        "test-checked-cfg-type-transfer-reuse",
        "Run isolated type-fact reuse and capture-invalidation modules",
    );
    cfg_type_transfer_test_step.dependOn(focusedDoctestRun(b, cfg_type_transfer_executable, run_cfg_type_transfer_test));

    const selected_cfg_type_transfer_module = b.graph.environ_map.get("VJ_GA_TEST_MODULE") orelse "";
    const run_cfg_type_transfer_module = cfg_type_transfer_executable.run(b);
    run_cfg_type_transfer_module.setEnvironmentVariable(
        "VJ_GA_TEST_MODULE",
        selected_cfg_type_transfer_module,
    );
    run_cfg_type_transfer_module.has_side_effects = true;
    const cfg_type_transfer_module_step = b.step(
        "test-checked-cfg-type-transfer-reuse-module",
        "Run one isolated type-transfer test selected with VJ_GA_TEST_MODULE=name",
    );
    cfg_type_transfer_module_step.dependOn(&run_cfg_type_transfer_module.step);

    const run_cfg_type_transfer_module_list = cfg_type_transfer_executable.run(b);
    run_cfg_type_transfer_module_list.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_cfg_type_transfer_module_list.addArg("--list-modules");
    const cfg_type_transfer_module_list_step = b.step(
        "list-checked-cfg-type-transfer-reuse-modules",
        "List selectable isolated type-transfer test modules",
    );
    cfg_type_transfer_module_list_step.dependOn(&run_cfg_type_transfer_module_list.step);

    // Optimized-generation rewrite passes report exactly which caller CFGs
    // they mutate. Keep each owner-local regression independently runnable.
    const checked_rewrite_tests = [_]struct {
        name: []const u8,
        source: []const u8,
        step: []const u8,
        description: []const u8,
    }{
        .{
            .name = "vj-checked-forwarding-calls-test",
            .source = "tests/doctest/engine/checked_forwarding_calls_test.cpp",
            .step = "test-checked-forwarding-calls",
            .description = "Validate checked forwarding rewrites and caller attribution",
        },
        .{
            .name = "vj-checked-leaf-inlining-test",
            .source = "tests/doctest/engine/checked_leaf_inlining_test.cpp",
            .step = "test-checked-leaf-inlining",
            .description = "Validate checked leaf inlining and caller attribution",
        },
        .{
            .name = "vj-checked-region-inlining-test",
            .source = "tests/doctest/engine/checked_region_inlining_test.cpp",
            .step = "test-checked-region-inlining",
            .description = "Validate checked region inlining and caller attribution",
        },
    };
    for (checked_rewrite_tests) |spec| {
        const rewrite_test = b.addExecutable(.{
            .name = spec.name,
            .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
        });
        configureRuntimeSanitizer(rewrite_test.root_module, use_asan, use_ubsan, use_tsan);
        doctest.addIsolatedRunner(b, rewrite_test, cpp_flags);
        rewrite_test.root_module.addCSourceFile(.{ .file = b.path(spec.source), .flags = cpp_flags });
        rewrite_test.root_module.addIncludePath(b.path("engine/cpp/include"));
        rewrite_test.root_module.addIncludePath(b.path("include"));
        rewrite_test.root_module.link_libc = true;
        rewrite_test.root_module.linkSystemLibrary("c++", .{});
        const rewrite_executable = host_link.finish(b, rewrite_test, host_tools, host_sanitizers);
        const run_rewrite_test = rewrite_executable.run(b);
        b.step(spec.step, spec.description).dependOn(focusedDoctestRun(b, rewrite_executable, run_rewrite_test));
        context.doctest_step.dependOn(&run_rewrite_test.step);
    }

    // Keep the GC root/collection regression in the maintained component
    // graph. A parser or product-only test aggregate cannot substitute for
    // this owner-level proof.
    const component_gc_test = b.addExecutable(.{
        .name = "vj-component-gc-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_gc_test.root_module, use_asan, use_ubsan, use_tsan);
    doctest.addIsolatedRunner(b, component_gc_test, cpp_flags);
    component_gc_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/component_job_gc_test.cpp"),
        .flags = cpp_flags,
    });
    component_gc_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/src/value_store.cpp",
        "engine/cpp/src/component_json.cpp",
        "engine/cpp/src/sqlite_connection.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_flags });
    component_gc_test.root_module.linkLibrary(shared_vendor_libraries.simdutf);
    if (scheduler_direct_owner) |direct_owner| {
        component_gc_test.step.dependOn(direct_owner.step);
        component_gc_test.root_module.addObjectFile(direct_owner.owner_archive);
        component_gc_test.root_module.addObjectFile(direct_owner.assembler_archive);
        component_gc_test.root_module.addObjectFile(direct_owner.component_archive);
        component_gc_test.root_module.addIncludePath(b.path("third_party/vendor/asmjit"));
        component_gc_test.root_module.addCMacro("VJ_CPP_COMPONENT_BASELINE", "1");
    }
    component_gc_test.root_module.addIncludePath(b.path("include"));
    component_gc_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_gc_test.root_module.addIncludePath(b.path("third_party/vendor/simdutf"));
    component_gc_test.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    component_gc_test.root_module.addIncludePath(b.path("src/vendor/sqlite/amalgamation"));
    component_gc_test.root_module.addIncludePath(b.path("third_party/vendor/libbcrypt"));
    component_gc_test.root_module.addIncludePath(.{ .cwd_relative = artifact_layout.dependencyPath(b, "libsodium", "include") });
    component_gc_test.root_module.addIncludePath(b.path("third_party/vendor/fmt/include"));
    component_gc_test.root_module.link_libc = true;
    component_gc_test.root_module.linkSystemLibrary("c++", .{});
    addCheckedHostLibraries(b, component_gc_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
    component_gc_test.root_module.linkLibrary(vj_core);
    const run_component_gc_test = host_link.finish(b, component_gc_test, host_tools, host_sanitizers).run(b);
    context.doctest_step.dependOn(&run_component_gc_test.step);
    run_component_gc_test.step.dependOn(linker_test_step);
    const component_gc_test_step = b.step("test-component-gc", "Run the maintained component GC root and collection regression suite");
    component_gc_test_step.dependOn(&run_component_gc_test.step);

    const component_json_test = b.addExecutable(.{
        .name = "vj-component-json-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_json_test.root_module, use_asan, use_ubsan, use_tsan);
    doctest.addIsolatedRunner(b, component_json_test, cpp_flags);
    component_json_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/component_json_test.cpp"),
        .flags = cpp_flags,
    });
    component_json_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/value_store_generation_test.cpp"),
        .flags = cpp_flags,
    });
    component_json_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/component_environment_generation_test.cpp"),
        .flags = cpp_flags,
    });
    component_json_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/src/value_store.cpp",
        "engine/cpp/src/component_json.cpp",
        "engine/cpp/src/json_value_host.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_flags });
    component_json_test.root_module.addIncludePath(b.path("include"));
    component_json_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_json_test.root_module.addIncludePath(b.path("engine/cpp/src"));
    component_json_test.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    component_json_test.root_module.addIncludePath(b.path("src/vendor/sqlite/amalgamation"));
    component_json_test.root_module.addIncludePath(b.path("third_party/vendor/libbcrypt"));
    component_json_test.root_module.addIncludePath(.{ .cwd_relative = artifact_layout.dependencyPath(b, "libsodium", "include") });
    component_json_test.root_module.addIncludePath(b.path("third_party/vendor/fmt/include"));
    component_json_test.root_module.link_libc = true;
    component_json_test.root_module.linkSystemLibrary("c++", .{});
    addCheckedHostLibraries(b, component_json_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
    component_json_test.root_module.linkLibrary(vj_core);
    const component_json_executable = host_link.finish(b, component_json_test, host_tools, host_sanitizers);
    const run_component_json_test = component_json_executable.run(b);
    context.doctest_step.dependOn(&run_component_json_test.step);
    run_component_json_test.has_side_effects = true;
    b.step("test-component-json", "Run the isolated component JSON semantics and failure module")
        .dependOn(focusedDoctestRun(b, component_json_executable, run_component_json_test));
    const value_store_generation_run = component_json_executable.run(b);
    value_store_generation_run.addArg("--test-case=value_store_generation_retires_at_exhaustion");
    value_store_generation_run.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    value_store_generation_run.has_side_effects = true;
    b.step("test-value-store-generation", "Run the isolated value-store generation exhaustion module")
        .dependOn(&value_store_generation_run.step);
    const component_environment_generation_run = component_json_executable.run(b);
    component_environment_generation_run.addArg("--test-case=component_environment_generation_matches_signed_runtime_contract");
    component_environment_generation_run.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    component_environment_generation_run.has_side_effects = true;
    b.step("test-component-environment-generation", "Run the isolated component environment generation contract module")
        .dependOn(&component_environment_generation_run.step);

    // Exercise the unified async database owner, physical cancellation,
    // storage policy and managed-result/root contracts.
    const component_database_test = b.addExecutable(.{
        .name = "vj-component-database-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_database_test.root_module, use_asan, use_ubsan, use_tsan);
    addIsolatedDoctest(b, component_database_test, cpp_flags);
    component_database_test.root_module.addCSourceFile(.{ .file = b.path("tests/doctest/engine/support/host_linker_probe.cpp"), .flags = cpp_flags });
    component_database_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/component_database_service_test.cpp"),
        .flags = cpp_flags,
    });
    component_database_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/sqlite_connection.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_flags });
    component_database_test.root_module.addIncludePath(b.path("include"));
    component_database_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_database_test.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    component_database_test.root_module.addIncludePath(b.path("src/vendor/sqlite/amalgamation"));
    component_database_test.root_module.addIncludePath(b.path("third_party/vendor/fmt/include"));
    component_database_test.root_module.addIncludePath(b.path("src/vendor/mbedtls/include"));
    component_database_test.root_module.addIncludePath(b.path("src/vendor/mbedtls/library"));
    component_database_test.root_module.link_libc = true;
    component_database_test.root_module.linkSystemLibrary("c++", .{});
    addCheckedHostLibraries(b, component_database_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
    const component_database_executable = host_link.finish(b, component_database_test, host_tools, host_sanitizers);
    const selected_database_test_module = b.graph.environ_map.get("VJ_GA_TEST_MODULE") orelse "";
    const run_component_database_module = component_database_executable.run(b);
    run_component_database_module.setEnvironmentVariable("VJ_GA_TEST_MODULE", selected_database_test_module);
    run_component_database_module.has_side_effects = true;
    const component_database_module_step = b.step(
        "test-component-database-module",
        "Run one isolated component database test selected with VJ_GA_TEST_MODULE=name",
    );
    component_database_module_step.dependOn(&run_component_database_module.step);
    const run_component_database_module_list = component_database_executable.run(b);
    run_component_database_module_list.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_component_database_module_list.addArg("--list-modules");
    const component_database_module_list_step = b.step(
        "list-component-database-modules",
        "List the selectable isolated component database test modules",
    );
    component_database_module_list_step.dependOn(&run_component_database_module_list.step);
    const run_component_database_test = component_database_executable.run(b);
    run_component_database_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_component_database_test.has_side_effects = true;
    context.doctest_step.dependOn(&run_component_database_test.step);
    run_component_database_test.step.dependOn(linker_test_step);
    const component_database_test_step = b.step("test-component-database", "Run the component database host-owner policy suite");
    component_database_test_step.dependOn(focusedDoctestRun(b, component_database_executable, run_component_database_test));

    // Keep the host-loop wake ordering regression isolated from database,
    // HTTP, and scheduler test state. Coalesced worker completions must be
    // drained before the owner loop retires the work.
    const host_loop_wake_batch_test = b.addExecutable(.{
        .name = "vj-host-loop-wake-batch-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(host_loop_wake_batch_test.root_module, use_asan, use_ubsan, use_tsan);
    host_loop_wake_batch_test.root_module.link_libc = true;
    host_loop_wake_batch_test.root_module.linkSystemLibrary("c++", .{});
    host_loop_wake_batch_test.root_module.addIncludePath(b.path("include"));
    host_loop_wake_batch_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    host_loop_wake_batch_test.root_module.addIncludePath(b.path("src/vendor/uWebSockets/src"));
    host_loop_wake_batch_test.root_module.addIncludePath(b.path("src/vendor/uSockets/src"));
    const host_loop_wake_flags = std.mem.concat(
        b.allocator,
        []const u8,
        &.{ cpp_flags, &.{ "-DLIBUS_NO_SSL", "-DUWS_NO_ZLIB" } },
    ) catch @panic("failed to allocate host-loop test flags");
    addIsolatedDoctest(b, host_loop_wake_batch_test, cpp_flags);
    host_loop_wake_batch_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/src/host_loop.cpp",
        "tests/doctest/engine/host_loop_wake_batch_test.cpp",
    }, .flags = host_loop_wake_flags });
    addCheckedHostLibraries(b, host_loop_wake_batch_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
    const host_loop_wake_batch_executable = host_link.finish(b, host_loop_wake_batch_test, host_tools, host_sanitizers);
    const run_host_loop_wake_batch_test = host_loop_wake_batch_executable.run(b);
    includeIsolatedDoctest(b, context.doctest_step, host_loop_wake_batch_executable);
    run_host_loop_wake_batch_test.has_side_effects = true;
    b.step("test-host-loop-wake-batch", "Run the isolated host-loop in-batch wake regression")
        .dependOn(focusedDoctestRun(b, host_loop_wake_batch_executable, run_host_loop_wake_batch_test));

    const host_loop_readiness_test = b.addExecutable(.{
        .name = "vj-host-loop-readiness-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(host_loop_readiness_test.root_module, use_asan, use_ubsan, use_tsan);
    host_loop_readiness_test.root_module.link_libc = true;
    host_loop_readiness_test.root_module.linkSystemLibrary("c++", .{});
    host_loop_readiness_test.root_module.addIncludePath(b.path("include"));
    host_loop_readiness_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    host_loop_readiness_test.root_module.addIncludePath(b.path("engine/cpp/tests"));
    host_loop_readiness_test.root_module.addIncludePath(b.path("src/vendor/uWebSockets/src"));
    host_loop_readiness_test.root_module.addIncludePath(b.path("src/vendor/uSockets/src"));
    addIsolatedDoctest(b, host_loop_readiness_test, cpp_flags);
    host_loop_readiness_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/src/host_loop.cpp",
        "tests/doctest/engine/host_loop_readiness_test.cpp",
    }, .flags = host_loop_wake_flags });
    addCheckedHostLibraries(b, host_loop_readiness_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
    const host_loop_readiness_executable = host_link.finish(b, host_loop_readiness_test, host_tools, host_sanitizers);
    const run_host_loop_readiness_test = host_loop_readiness_executable.run(b);
    run_host_loop_readiness_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_host_loop_readiness_test.has_side_effects = true;
    context.doctest_step.dependOn(&run_host_loop_readiness_test.step);
    const host_loop_readiness_test_step = b.step(
        "test-host-loop-readiness",
        "Run the isolated host-loop source readiness module",
    );
    host_loop_readiness_test_step.dependOn(focusedDoctestRun(b, host_loop_readiness_executable, run_host_loop_readiness_test));
    const selected_host_loop_readiness_module = b.graph.environ_map.get("VJ_GA_TEST_MODULE") orelse "";
    const run_host_loop_readiness_module = host_loop_readiness_executable.run(b);
    run_host_loop_readiness_module.setEnvironmentVariable("VJ_GA_TEST_MODULE", selected_host_loop_readiness_module);
    run_host_loop_readiness_module.has_side_effects = true;
    const host_loop_readiness_module_step = b.step(
        "test-host-loop-readiness-module",
        "Run one isolated host-loop readiness module selected with VJ_GA_TEST_MODULE=name",
    );
    host_loop_readiness_module_step.dependOn(&run_host_loop_readiness_module.step);

    const filesystem_worker_queue_test = b.addExecutable(.{
        .name = "vj-filesystem-worker-queue-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(filesystem_worker_queue_test.root_module, use_asan, use_ubsan, use_tsan);
    filesystem_worker_queue_test.root_module.link_libc = true;
    filesystem_worker_queue_test.root_module.linkSystemLibrary("c++", .{});
    filesystem_worker_queue_test.root_module.addIncludePath(b.path("include"));
    filesystem_worker_queue_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    filesystem_worker_queue_test.root_module.addIncludePath(b.path("src/vendor/uWebSockets/src"));
    filesystem_worker_queue_test.root_module.addIncludePath(b.path("src/vendor/uSockets/src"));
    doctest.addIsolatedRunner(b, filesystem_worker_queue_test, cpp_flags);
    filesystem_worker_queue_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/src/host_loop.cpp",
        "tests/doctest/engine/filesystem_worker_queue_test.cpp",
    }, .flags = host_loop_wake_flags });
    addCheckedHostLibraries(b, filesystem_worker_queue_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
    const filesystem_worker_queue_executable = host_link.finish(b, filesystem_worker_queue_test, host_tools, host_sanitizers);
    const run_filesystem_worker_queue_test = filesystem_worker_queue_executable.run(b);
    run_filesystem_worker_queue_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_filesystem_worker_queue_test.has_side_effects = true;
    includeIsolatedDoctest(b, context.doctest_step, filesystem_worker_queue_executable);
    b.step("test-doctest-filesystem-worker-queue", "Run the isolated filesystem worker queue doctest case")
        .dependOn(focusedDoctestRun(b, filesystem_worker_queue_executable, run_filesystem_worker_queue_test));

    const http_server_config_test = b.addExecutable(.{
        .name = "vj-http-server-config-values-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(http_server_config_test.root_module, use_asan, use_ubsan, use_tsan);
    http_server_config_test.root_module.link_libc = true;
    http_server_config_test.root_module.linkSystemLibrary("c++", .{});
    for ([_][]const u8{
        "include",
        "engine/cpp/include",
        "third_party/vendor/simdutf",
        "src/vendor/uWebSockets/src",
        "src/vendor/uSockets/src",
        "third_party/vendor/libuv/include",
        "src/vendor/utf8proc",
        "src/vendor/yyjson/src",
    }) |path| http_server_config_test.root_module.addIncludePath(b.path(path));
    doctest.addIsolatedRunner(b, http_server_config_test, cpp_flags);
    http_server_config_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_server_config_values_test.cpp"),
        .flags = cpp_flags,
    });
    http_server_config_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/src/http_transport.cpp",
        "engine/cpp/src/host_loop.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_http_flags });
    http_server_config_test.root_module.linkLibrary(shared_vendor_libraries.simdutf);
    addCheckedHostLibraries(b, http_server_config_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
    const http_server_config_executable = host_link.finish(b, http_server_config_test, host_tools, host_sanitizers);
    const run_http_server_config_test = http_server_config_executable.run(b);
    run_http_server_config_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_http_server_config_test.has_side_effects = true;
    includeIsolatedDoctest(b, context.doctest_step, http_server_config_executable);
    b.step("test-doctest-http-server-config-values", "Run isolated HTTP server configuration doctest")
        .dependOn(focusedDoctestRun(b, http_server_config_executable, run_http_server_config_test));

    const http_multipart_socket_test = b.addExecutable(.{
        .name = "vj-http-multipart-socket-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(http_multipart_socket_test.root_module, use_asan, use_ubsan, use_tsan);
    http_multipart_socket_test.root_module.link_libc = true;
    http_multipart_socket_test.root_module.linkSystemLibrary("c++", .{});
    for ([_][]const u8{
        "include",
        "engine/cpp/include",
        "third_party/vendor/simdutf",
        "src/vendor/uWebSockets/src",
        "src/vendor/uSockets/src",
        "third_party/vendor/libuv/include",
        "src/vendor/utf8proc",
        "src/vendor/yyjson/src",
    }) |path| http_multipart_socket_test.root_module.addIncludePath(b.path(path));
    doctest.addIsolatedRunner(b, http_multipart_socket_test, cpp_flags);
    http_multipart_socket_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_multipart_socket_test.cpp"),
        .flags = cpp_flags,
    });
    http_multipart_socket_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/src/http_transport.cpp",
        "engine/cpp/src/host_loop.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_http_flags });
    http_multipart_socket_test.root_module.linkLibrary(shared_vendor_libraries.simdutf);
    addCheckedHostLibraries(b, http_multipart_socket_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
    const http_multipart_socket_executable = host_link.finish(b, http_multipart_socket_test, host_tools, host_sanitizers);
    const run_http_multipart_socket_test = http_multipart_socket_executable.run(b);
    run_http_multipart_socket_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_http_multipart_socket_test.has_side_effects = true;
    includeIsolatedDoctest(b, context.doctest_step, http_multipart_socket_executable);
    b.step("test-doctest-http-multipart-socket", "Run the isolated HTTP multipart socket doctest")
        .dependOn(focusedDoctestRun(b, http_multipart_socket_executable, run_http_multipart_socket_test));

    const http_response_failure_socket_test = b.addExecutable(.{
        .name = "vj-http-response-failure-socket-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(http_response_failure_socket_test.root_module, use_asan, use_ubsan, use_tsan);
    http_response_failure_socket_test.root_module.link_libc = true;
    http_response_failure_socket_test.root_module.linkSystemLibrary("c++", .{});
    for ([_][]const u8{
        "include",
        "engine/cpp/include",
        "src/vendor/uWebSockets/src",
        "src/vendor/uSockets/src",
        "third_party/vendor/libuv/include",
        "src/vendor/utf8proc",
        "src/vendor/yyjson/src",
    }) |path| http_response_failure_socket_test.root_module.addIncludePath(b.path(path));
    doctest.addIsolatedRunner(b, http_response_failure_socket_test, cpp_flags);
    http_response_failure_socket_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_response_failure_socket_test.cpp"),
        .flags = cpp_flags,
    });
    http_response_failure_socket_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/src/http_transport.cpp",
        "engine/cpp/src/host_loop.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_http_flags });
    addCheckedHostLibraries(b, http_response_failure_socket_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
    const http_response_failure_socket_executable = host_link.finish(b, http_response_failure_socket_test, host_tools, host_sanitizers);
    const run_http_response_failure_socket_test = http_response_failure_socket_executable.run(b);
    run_http_response_failure_socket_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_http_response_failure_socket_test.has_side_effects = true;
    includeIsolatedDoctest(b, context.doctest_step, http_response_failure_socket_executable);
    b.step("test-doctest-http-response-failure-socket", "Run the isolated HTTP response failure socket doctest")
        .dependOn(focusedDoctestRun(b, http_response_failure_socket_executable, run_http_response_failure_socket_test));

    const http_transport_test = b.addExecutable(.{
        .name = "vj-http-transport-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(http_transport_test.root_module, use_asan, use_ubsan, use_tsan);
    http_transport_test.root_module.link_libc = true;
    http_transport_test.root_module.linkSystemLibrary("c++", .{});
    for ([_][]const u8{
        "include",
        "engine/cpp/include",
        "src/vendor/uWebSockets/src",
        "src/vendor/uSockets/src",
        "third_party/vendor/libuv/include",
        "src/vendor/utf8proc",
        "src/vendor/yyjson/src",
    }) |path| http_transport_test.root_module.addIncludePath(b.path(path));
    doctest.addIsolatedRunner(b, http_transport_test, cpp_flags);
    http_transport_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_transport_test.cpp"),
        .flags = cpp_flags,
    });
    http_transport_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/src/http_transport.cpp",
        "engine/cpp/src/host_loop.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_http_flags });
    addCheckedHostLibraries(b, http_transport_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
    const http_transport_executable = host_link.finish(b, http_transport_test, host_tools, host_sanitizers);
    const run_http_transport_test = http_transport_executable.run(b);
    run_http_transport_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_http_transport_test.has_side_effects = true;
    includeIsolatedDoctest(b, context.doctest_step, http_transport_executable);
    b.step("test-doctest-http-transport", "Run isolated HTTP transport doctest cases")
        .dependOn(focusedDoctestRun(b, http_transport_executable, run_http_transport_test));

    const http_remote_address_socket_test = b.addExecutable(.{
        .name = "vj-http-remote-address-socket-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(http_remote_address_socket_test.root_module, use_asan, use_ubsan, use_tsan);
    http_remote_address_socket_test.root_module.link_libc = true;
    http_remote_address_socket_test.root_module.linkSystemLibrary("c++", .{});
    for ([_][]const u8{
        "include",
        "engine/cpp/include",
        "src/vendor/uWebSockets/src",
        "src/vendor/uSockets/src",
        "third_party/vendor/libuv/include",
        "src/vendor/utf8proc",
        "src/vendor/yyjson/src",
    }) |path| http_remote_address_socket_test.root_module.addIncludePath(b.path(path));
    doctest.addIsolatedRunner(b, http_remote_address_socket_test, cpp_flags);
    http_remote_address_socket_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_remote_address_socket_test.cpp"),
        .flags = cpp_flags,
    });
    http_remote_address_socket_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/src/http_transport.cpp",
        "engine/cpp/src/host_loop.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_http_flags });
    addCheckedHostLibraries(b, http_remote_address_socket_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
    const http_remote_address_socket_executable = host_link.finish(b, http_remote_address_socket_test, host_tools, host_sanitizers);
    const run_http_remote_address_socket_test = http_remote_address_socket_executable.run(b);
    run_http_remote_address_socket_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_http_remote_address_socket_test.has_side_effects = true;
    includeIsolatedDoctest(b, context.doctest_step, http_remote_address_socket_executable);
    b.step("test-doctest-http-remote-address-socket", "Run the isolated HTTP remote-address socket doctest")
        .dependOn(focusedDoctestRun(b, http_remote_address_socket_executable, run_http_remote_address_socket_test));

    const http_request_header_order_socket_test = b.addExecutable(.{
        .name = "vj-http-request-header-order-socket-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(http_request_header_order_socket_test.root_module, use_asan, use_ubsan, use_tsan);
    http_request_header_order_socket_test.root_module.link_libc = true;
    http_request_header_order_socket_test.root_module.linkSystemLibrary("c++", .{});
    for ([_][]const u8{
        "include",
        "engine/cpp/include",
        "src/vendor/uWebSockets/src",
        "src/vendor/uSockets/src",
        "third_party/vendor/libuv/include",
        "src/vendor/utf8proc",
        "src/vendor/yyjson/src",
    }) |path| http_request_header_order_socket_test.root_module.addIncludePath(b.path(path));
    doctest.addIsolatedRunner(b, http_request_header_order_socket_test, cpp_flags);
    http_request_header_order_socket_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_request_header_order_socket_test.cpp"),
        .flags = cpp_flags,
    });
    http_request_header_order_socket_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/src/http_transport.cpp",
        "engine/cpp/src/host_loop.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_http_flags });
    addCheckedHostLibraries(b, http_request_header_order_socket_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
    const http_request_header_order_socket_executable = host_link.finish(b, http_request_header_order_socket_test, host_tools, host_sanitizers);
    const run_http_request_header_order_socket_test = http_request_header_order_socket_executable.run(b);
    run_http_request_header_order_socket_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_http_request_header_order_socket_test.has_side_effects = true;
    includeIsolatedDoctest(b, context.doctest_step, http_request_header_order_socket_executable);
    b.step("test-doctest-http-request-header-order-socket", "Run the isolated HTTP request-header ordering socket doctest")
        .dependOn(focusedDoctestRun(b, http_request_header_order_socket_executable, run_http_request_header_order_socket_test));

    const http_head_file_response_test = b.addExecutable(.{
        .name = "vj-http-head-file-response-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(http_head_file_response_test.root_module, use_asan, use_ubsan, use_tsan);
    http_head_file_response_test.root_module.link_libc = true;
    http_head_file_response_test.root_module.linkSystemLibrary("c++", .{});
    for ([_][]const u8{
        "include",
        "engine/cpp/include",
        "src/vendor/uWebSockets/src",
        "src/vendor/uSockets/src",
        "third_party/vendor/libuv/include",
        "src/vendor/utf8proc",
        "src/vendor/yyjson/src",
    }) |path| http_head_file_response_test.root_module.addIncludePath(b.path(path));
    doctest.addIsolatedRunner(b, http_head_file_response_test, cpp_flags);
    http_head_file_response_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_head_file_response_test.cpp"),
        .flags = cpp_flags,
    });
    http_head_file_response_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/src/http_transport.cpp",
        "engine/cpp/src/host_loop.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_http_flags });
    addCheckedHostLibraries(b, http_head_file_response_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
    const http_head_file_response_executable = host_link.finish(b, http_head_file_response_test, host_tools, host_sanitizers);
    const run_http_head_file_response_test = http_head_file_response_executable.run(b);
    run_http_head_file_response_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_http_head_file_response_test.has_side_effects = true;
    includeIsolatedDoctest(b, context.doctest_step, http_head_file_response_executable);
    b.step("test-doctest-http-head-file-response", "Run the isolated HTTP HEAD file response doctest")
        .dependOn(focusedDoctestRun(b, http_head_file_response_executable, run_http_head_file_response_test));

    const http_request_body_limit_head_test = b.addExecutable(.{
        .name = "vj-http-request-body-limit-head-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(http_request_body_limit_head_test.root_module, use_asan, use_ubsan, use_tsan);
    http_request_body_limit_head_test.root_module.link_libc = true;
    http_request_body_limit_head_test.root_module.linkSystemLibrary("c++", .{});
    for ([_][]const u8{
        "include",
        "engine/cpp/include",
        "src/vendor/uWebSockets/src",
        "src/vendor/uSockets/src",
        "third_party/vendor/libuv/include",
        "src/vendor/utf8proc",
        "src/vendor/yyjson/src",
    }) |path| http_request_body_limit_head_test.root_module.addIncludePath(b.path(path));
    doctest.addIsolatedRunner(b, http_request_body_limit_head_test, cpp_flags);
    http_request_body_limit_head_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_request_body_limit_head_test.cpp"),
        .flags = cpp_flags,
    });
    http_request_body_limit_head_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/src/http_transport.cpp",
        "engine/cpp/src/host_loop.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_http_flags });
    addCheckedHostLibraries(b, http_request_body_limit_head_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
    const http_request_body_limit_head_executable = host_link.finish(b, http_request_body_limit_head_test, host_tools, host_sanitizers);
    const run_http_request_body_limit_head_test = http_request_body_limit_head_executable.run(b);
    run_http_request_body_limit_head_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_http_request_body_limit_head_test.has_side_effects = true;
    includeIsolatedDoctest(b, context.doctest_step, http_request_body_limit_head_executable);
    b.step("test-doctest-http-request-body-limit-head", "Run the isolated HTTP oversized HEAD response doctest")
        .dependOn(focusedDoctestRun(b, http_request_body_limit_head_executable, run_http_request_body_limit_head_test));

    const http_request_framing_socket_test = b.addExecutable(.{
        .name = "vj-http-request-framing-socket-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(http_request_framing_socket_test.root_module, use_asan, use_ubsan, use_tsan);
    http_request_framing_socket_test.root_module.link_libc = true;
    http_request_framing_socket_test.root_module.linkSystemLibrary("c++", .{});
    for ([_][]const u8{
        "include",
        "engine/cpp/include",
        "src/vendor/uWebSockets/src",
        "src/vendor/uSockets/src",
        "third_party/vendor/libuv/include",
        "src/vendor/utf8proc",
        "src/vendor/yyjson/src",
    }) |path| http_request_framing_socket_test.root_module.addIncludePath(b.path(path));
    doctest.addIsolatedRunner(b, http_request_framing_socket_test, cpp_flags);
    http_request_framing_socket_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_request_framing_socket_test.cpp"),
        .flags = cpp_flags,
    });
    http_request_framing_socket_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/src/http_transport.cpp",
        "engine/cpp/src/host_loop.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_http_flags });
    addCheckedHostLibraries(b, http_request_framing_socket_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
    const http_request_framing_socket_executable = host_link.finish(b, http_request_framing_socket_test, host_tools, host_sanitizers);
    const run_http_request_framing_socket_test = http_request_framing_socket_executable.run(b);
    run_http_request_framing_socket_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_http_request_framing_socket_test.has_side_effects = true;
    includeIsolatedDoctest(b, context.doctest_step, http_request_framing_socket_executable);
    b.step("test-doctest-http-request-framing-socket", "Run the isolated HTTP request-framing socket doctest")
        .dependOn(focusedDoctestRun(b, http_request_framing_socket_executable, run_http_request_framing_socket_test));

    const http_text_decoding_socket_test = b.addExecutable(.{
        .name = "vj-http-text-decoding-socket-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(http_text_decoding_socket_test.root_module, use_asan, use_ubsan, use_tsan);
    http_text_decoding_socket_test.root_module.link_libc = true;
    http_text_decoding_socket_test.root_module.linkSystemLibrary("c++", .{});
    for ([_][]const u8{
        "include",
        "engine/cpp/include",
        "third_party/vendor/simdutf",
        "src/vendor/uWebSockets/src",
        "src/vendor/uSockets/src",
        "third_party/vendor/libuv/include",
        "src/vendor/utf8proc",
        "src/vendor/yyjson/src",
    }) |path| http_text_decoding_socket_test.root_module.addIncludePath(b.path(path));
    doctest.addIsolatedRunner(b, http_text_decoding_socket_test, cpp_flags);
    http_text_decoding_socket_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_text_decoding_socket_test.cpp"),
        .flags = cpp_flags,
    });
    http_text_decoding_socket_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/src/http_transport.cpp",
        "engine/cpp/src/host_loop.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_http_flags });
    http_text_decoding_socket_test.root_module.linkLibrary(shared_vendor_libraries.simdutf);
    addCheckedHostLibraries(b, http_text_decoding_socket_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
    const http_text_decoding_socket_executable = host_link.finish(b, http_text_decoding_socket_test, host_tools, host_sanitizers);
    const run_http_text_decoding_socket_test = http_text_decoding_socket_executable.run(b);
    run_http_text_decoding_socket_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_http_text_decoding_socket_test.has_side_effects = true;
    includeIsolatedDoctest(b, context.doctest_step, http_text_decoding_socket_executable);
    b.step("test-doctest-http-text-decoding-socket", "Run the isolated HTTP text-decoding socket doctest")
        .dependOn(focusedDoctestRun(b, http_text_decoding_socket_executable, run_http_text_decoding_socket_test));

    const http_content_encoding_socket_test = b.addExecutable(.{
        .name = "vj-http-content-encoding-socket-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(http_content_encoding_socket_test.root_module, use_asan, use_ubsan, use_tsan);
    http_content_encoding_socket_test.root_module.link_libc = true;
    http_content_encoding_socket_test.root_module.linkSystemLibrary("c++", .{});
    for ([_][]const u8{
        "include",
        "engine/cpp/include",
        "third_party/vendor/simdutf",
        "src/vendor/uWebSockets/src",
        "src/vendor/uSockets/src",
        "third_party/vendor/libuv/include",
        "src/vendor/utf8proc",
        "src/vendor/yyjson/src",
    }) |path| http_content_encoding_socket_test.root_module.addIncludePath(b.path(path));
    doctest.addIsolatedRunner(b, http_content_encoding_socket_test, cpp_flags);
    http_content_encoding_socket_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_content_encoding_socket_test.cpp"),
        .flags = cpp_flags,
    });
    http_content_encoding_socket_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/src/http_transport.cpp",
        "engine/cpp/src/host_loop.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_http_flags });
    http_content_encoding_socket_test.root_module.linkLibrary(shared_vendor_libraries.simdutf);
    addCheckedHostLibraries(b, http_content_encoding_socket_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
    const http_content_encoding_socket_executable = host_link.finish(b, http_content_encoding_socket_test, host_tools, host_sanitizers);
    const run_http_content_encoding_socket_test = http_content_encoding_socket_executable.run(b);
    run_http_content_encoding_socket_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_http_content_encoding_socket_test.has_side_effects = true;
    includeIsolatedDoctest(b, context.doctest_step, http_content_encoding_socket_executable);
    b.step("test-doctest-http-content-encoding-socket", "Run the isolated HTTP content-encoding socket doctest")
        .dependOn(focusedDoctestRun(b, http_content_encoding_socket_executable, run_http_content_encoding_socket_test));

    // Keep the scheduler's independent control-flow boundaries in the guarded
    // product test graph. Queue-only coverage is insufficient to accept the
    // replacement owner: direct calls, Await wake/resume, and asynchronous
    // child admission all exercise distinct ownership and collection rules.
    const scheduler_regressions = [_]struct { name: []const u8, source: []const u8 }{
        .{ .name = "frames", .source = "tests/doctest/engine/component_job_frames_test.cpp" },
        .{ .name = "call", .source = "tests/doctest/engine/component_job_scheduler_call_test.cpp" },
        .{ .name = "await", .source = "tests/doctest/engine/component_job_scheduler_await_test.cpp" },
        .{ .name = "spawn", .source = "tests/doctest/engine/component_job_scheduler_spawn_test.cpp" },
        .{ .name = "async", .source = "tests/doctest/engine/component_job_async_test.cpp" },
        .{ .name = "environment", .source = "tests/doctest/engine/component_job_environment_test.cpp" },
        .{ .name = "native-operations", .source = "tests/doctest/engine/component_native_operations_test.cpp" },
        .{ .name = "host-services", .source = "tests/doctest/engine/component_host_services_test.cpp" },
        .{ .name = "root-liveness", .source = "tests/doctest/engine/component_root_liveness_test.cpp" },
        .{ .name = "task-store", .source = "tests/doctest/engine/component_task_store_test.cpp" },
        .{ .name = "task-close", .source = "tests/doctest/engine/component_task_close_test.cpp" },
        .{ .name = "environment-cells", .source = "tests/doctest/engine/component_environment_cell_access_test.cpp" },
        .{ .name = "environment-task-capture", .source = "tests/doctest/engine/component_environment_task_capture_test.cpp" },
        .{ .name = "environment-zero-capture", .source = "tests/doctest/engine/component_environment_zero_capture_test.cpp" },
    };
    for (scheduler_regressions) |regression| {
        const executable = b.addExecutable(.{
            .name = b.fmt("vj-component-scheduler-{s}-test", .{regression.name}),
            .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
        });
        configureRuntimeSanitizer(executable.root_module, use_asan, use_ubsan, use_tsan);
        const owns_isolated_main = std.mem.eql(u8, regression.name, "await") or
            std.mem.eql(u8, regression.name, "host-services") or
            std.mem.eql(u8, regression.name, "queue");
        if (owns_isolated_main) {
            addIsolatedDoctest(b, executable, cpp_flags);
        } else {
            doctest.addIsolatedRunner(b, executable, cpp_flags);
        }
        executable.root_module.addCSourceFile(.{ .file = b.path(regression.source), .flags = cpp_flags });
        executable.root_module.addCSourceFiles(.{ .files = &.{
            "engine/cpp/src/value_store.cpp",
            "engine/cpp/src/string_unicode.cpp",
        }, .flags = cpp_flags });
        if (!std.mem.eql(u8, regression.name, "frames")) {
            executable.root_module.addCSourceFiles(.{ .files = &.{
                "src/semantic/type.cpp",
                "src/semantic/type_impl_interop.cpp",
                "src/utils/arena.cpp",
                "src/utils/arena_interop.cpp",
                "src/runtime/startup_trace.cpp",
            }, .flags = cpp_flags });
        }
        if (scheduler_direct_owner) |direct_owner| {
            executable.step.dependOn(direct_owner.step);
            executable.root_module.addObjectFile(direct_owner.owner_archive);
            executable.root_module.addObjectFile(direct_owner.assembler_archive);
            executable.root_module.addObjectFile(direct_owner.component_archive);
            executable.root_module.addIncludePath(b.path("third_party/vendor/asmjit"));
            executable.root_module.addCMacro("VJ_CPP_COMPONENT_BASELINE", "1");
        }
        executable.root_module.addIncludePath(b.path("include"));
        executable.root_module.addIncludePath(b.path("engine/cpp/include"));
        executable.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
        executable.root_module.addIncludePath(b.path("src/vendor/sqlite/amalgamation"));
        executable.root_module.addIncludePath(b.path("third_party/vendor/libbcrypt"));
        executable.root_module.addIncludePath(.{ .cwd_relative = artifact_layout.dependencyPath(b, "libsodium", "include") });
        executable.root_module.addIncludePath(b.path("src/vendor/uWebSockets/src"));
        executable.root_module.addIncludePath(b.path("src/vendor/uSockets/src"));
        executable.root_module.addIncludePath(b.path("third_party/vendor/fmt/include"));
        executable.root_module.addIncludePath(b.path("src/vendor/mbedtls/include"));
        executable.root_module.addIncludePath(b.path("src/vendor/mbedtls/library"));
        executable.root_module.link_libc = true;
        executable.root_module.linkSystemLibrary("c++", .{});
        addCheckedHostLibraries(b, executable, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
        executable.root_module.linkLibrary(vj_core);
        const linked_executable = host_link.finish(b, executable, host_tools, host_sanitizers);
        const run = linked_executable.run(b);
        run.step.dependOn(linker_test_step);
        component_scheduler_test_step.dependOn(&run.step);
        if (owns_isolated_main) run.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
        context.doctest_step.dependOn(&run.step);
        if (!owns_isolated_main and !std.mem.eql(u8, regression.name, "frames") and
            !std.mem.eql(u8, regression.name, "native-operations") and
            !std.mem.eql(u8, regression.name, "task-store") and
            !std.mem.eql(u8, regression.name, "task-close"))
        {
            b.step(b.fmt("test-component-scheduler-{s}", .{regression.name}), "Run one scheduler regression")
                .dependOn(focusedDoctestRun(b, linked_executable, run));
        }
        if (std.mem.eql(u8, regression.name, "await")) {
            const request_await_suite_run = linked_executable.run(b);
            request_await_suite_run.step.dependOn(linker_test_step);
            const request_await_suite_step = b.step(
                "test-component-scheduler-await-modules",
                "Run each isolated component scheduler Await regression module",
            );
            request_await_suite_step.dependOn(focusedDoctestRun(b, linked_executable, request_await_suite_run));

            const request_await_attribution_run = linked_executable.run(b);
            request_await_attribution_run.setEnvironmentVariable(
                "VJ_GA_TEST_MODULE",
                "request_await_to_ready_attribution",
            );
            request_await_attribution_run.step.dependOn(linker_test_step);
            const request_await_attribution_step = b.step(
                "test-component-scheduler-await-attribution-module",
                "Run the isolated request-correlated scheduler Await timing module",
            );
            request_await_attribution_step.dependOn(&request_await_attribution_run.step);
        }
        if (std.mem.eql(u8, regression.name, "frames")) {
            const frames_step = b.step("test-component-job-frames", "Run component frame reuse, transfer and root ownership controls");
            frames_step.dependOn(focusedDoctestRun(b, linked_executable, run));
            component_gc_test_step.dependOn(&run.step);
        }
        if (std.mem.eql(u8, regression.name, "native-operations")) {
            const native_operations_step = b.step("test-component-native-operations", "Run native operation ownership and retry controls");
            native_operations_step.dependOn(focusedDoctestRun(b, linked_executable, run));
        }
        if (std.mem.eql(u8, regression.name, "host-services")) {
            const host_services_step = b.step("test-component-host-services", "Run native filesystem and bcrypt service ownership controls");
            host_services_step.dependOn(focusedDoctestRun(b, linked_executable, run));
            const bcrypt_values_run = linked_executable.run(b);
            bcrypt_values_run.addArg("bcrypt-values");
            bcrypt_values_run.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
            bcrypt_values_run.step.dependOn(linker_test_step);
            b.step("test-component-bcrypt-values", "Run isolated bcrypt verification result checks")
                .dependOn(&bcrypt_values_run.step);
        }
        if (std.mem.eql(u8, regression.name, "task-store")) {
            const task_store_step = b.step("test-component-task-store", "Run Task alias, settlement, and collection ownership controls");
            task_store_step.dependOn(focusedDoctestRun(b, linked_executable, run));
        }
        if (std.mem.eql(u8, regression.name, "task-close")) {
            const task_close_step = b.step("test-component-task-close", "Run checked Task close admission and frame execution controls");
            task_close_step.dependOn(focusedDoctestRun(b, linked_executable, run));
        }
        if (std.mem.eql(u8, regression.name, "root-liveness") or
            std.mem.eql(u8, regression.name, "task-store") or
            std.mem.eql(u8, regression.name, "task-close") or
            std.mem.eql(u8, regression.name, "environment-cells") or
            std.mem.eql(u8, regression.name, "environment-task-capture"))
            component_gc_test_step.dependOn(&run.step);
    }

    // Exercise the public component product session itself. This is the
    // product-facing cutover gate; scheduler-only coverage must not be able
    // to pass while session ownership, HTTP coordination, or result
    // publication is broken.
    const component_product_test = b.addExecutable(.{
        .name = "vj-component-product-test",
        .max_rss = 6 * 1024 * 1024 * 1024,
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_product_test.root_module, use_asan, use_ubsan, use_tsan);
    component_product_test.root_module.addCSourceFile(.{ .file = b.path("tests/doctest/engine/support/host_linker_probe.cpp"), .flags = cpp_flags });
    addIsolatedDoctest(b, component_product_test, cpp_flags);
    component_product_test.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/component_product_session_test.cpp"),
        .flags = cpp_http_flags,
    });
    component_product_test.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/src/cpp_product_runner.cpp"),
        .flags = cpp_http_flags,
    });
    const component_product_baseline = component_baseline;
    var run_code_memory_test: ?*std.Build.Step.Run = null;
    var run_native_cursor_test: ?*std.Build.Step.Run = null;
    var run_native_trace_test: ?*std.Build.Step.Run = null;
    var run_native_trace_array_test: ?*std.Build.Step.Run = null;
    if (component_product_baseline) {
        const direct_sanitizers = if (use_tsan) "thread" else if (use_asan and use_ubsan) "address,undefined" else if (use_asan) "address" else if (use_ubsan) "undefined" else "";
        const direct_owner = platform.buildCppDirectCodeOwner(b, target.result, optimize, direct_sanitizers);
        component_product_test.step.dependOn(direct_owner.step);
        component_product_test.root_module.addObjectFile(direct_owner.owner_archive);
        component_product_test.root_module.addObjectFile(direct_owner.assembler_archive);
        component_product_test.root_module.addObjectFile(direct_owner.component_archive);
        component_product_test.root_module.addIncludePath(b.path("third_party/vendor/asmjit"));
        component_product_test.root_module.addCMacro("VJ_CPP_COMPONENT_BASELINE", "1");
        if ((target.result.os.tag == .linux and target.result.cpu.arch == .x86_64) or
            (target.result.os.tag == .linux and target.result.cpu.arch == .aarch64) or
            (target.result.os.tag == .macos and target.result.cpu.arch == .aarch64))
        {
            // The direct-code memory regression exists only in the Linux
            // x86_64 CMake owner. Native cursor and fallback coverage also
            // runs on Linux ARM64, where the AArch64 emitter is product code.
            // The isolated macOS ARM64 graph keeps its narrower publication
            // and trace checks.
            if (target.result.os.tag == .linux and target.result.cpu.arch == .x86_64) {
                const run_memory_test = b.addSystemCommand(&.{direct_owner.code_memory_test_executable});
                run_memory_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
                run_memory_test.step.dependOn(direct_owner.code_memory_test_step);
                run_code_memory_test = run_memory_test;
                context.doctest_step.dependOn(&run_memory_test.step);
                const code_memory_test_step = b.step("test-component-code-memory", "Verify Linux x86-64 executable publication, reuse and unwind");
                code_memory_test_step.dependOn(&run_code_memory_test.?.step);
                const selected_code_memory_module = b.graph.environ_map.get("VJ_GA_TEST_MODULE") orelse "";
                const run_code_memory_module = b.addSystemCommand(&.{direct_owner.code_memory_test_executable});
                run_code_memory_module.setEnvironmentVariable("VJ_GA_TEST_MODULE", selected_code_memory_module);
                if (b.args) |args| run_code_memory_module.addArgs(args);
                run_code_memory_module.step.dependOn(direct_owner.code_memory_test_step);
                const code_memory_module_step = b.step(
                    "test-component-code-memory-module",
                    "Run one isolated direct-code memory test selected with VJ_GA_TEST_MODULE=name",
                );
                code_memory_module_step.dependOn(&run_code_memory_module.step);
                const run_code_memory_module_list = b.addSystemCommand(&.{direct_owner.code_memory_test_executable});
                run_code_memory_module_list.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
                run_code_memory_module_list.addArg("--list-modules");
                run_code_memory_module_list.step.dependOn(direct_owner.code_memory_test_step);
                const code_memory_module_list_step = b.step(
                    "list-component-code-memory-modules",
                    "List selectable isolated direct-code memory test modules",
                );
                code_memory_module_list_step.dependOn(&run_code_memory_module_list.step);
            }
            const cursor_test = b.addExecutable(.{
                .name = "vj-component-native-cursor-test",
                .max_rss = 4 * 1024 * 1024 * 1024,
                .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
            });
            addIsolatedDoctest(b, cursor_test, cpp_flags);
            cursor_test.root_module.addCSourceFile(.{
                .file = b.path("tests/doctest/engine/component_baseline_cursor_test.cpp"),
                .flags = std.mem.concat(b.allocator, []const u8, &.{ cpp_flags, &.{"-Wno-missing-field-initializers"} }) catch
                    @panic("failed to allocate native cursor test compile flags"),
            });
            cursor_test.root_module.addIncludePath(b.path("include"));
            cursor_test.root_module.addIncludePath(b.path("engine/cpp/include"));
            cursor_test.root_module.link_libc = true;
            cursor_test.root_module.linkSystemLibrary("c++", .{});
            cursor_test.root_module.addObjectFile(direct_owner.owner_archive);
            cursor_test.root_module.addObjectFile(direct_owner.assembler_archive);
            cursor_test.root_module.addObjectFile(direct_owner.component_archive);
            cursor_test.step.dependOn(direct_owner.step);
            addCheckedHostLibraries(b, cursor_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
            cursor_test.root_module.linkLibrary(vj_core);
            const selected_native_cursor_module = b.graph.environ_map.get("VJ_GA_TEST_MODULE") orelse "";
            if (target.result.os.tag == .linux and target.result.cpu.arch == .x86_64) {
                const cursor_executable = host_link.finish(b, cursor_test, host_tools, host_sanitizers);
                const run_cursor_test = cursor_executable.run(b);
                run_cursor_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
                run_native_cursor_test = run_cursor_test;
                context.doctest_step.dependOn(&run_cursor_test.step);
                const native_cursor_step = b.step("test-component-native-cursor", "Verify checked cursor and native quantum boundaries");
                native_cursor_step.dependOn(&run_cursor_test.step);
                const run_cursor_module = cursor_executable.run(b);
                run_cursor_module.setEnvironmentVariable("VJ_GA_TEST_MODULE", selected_native_cursor_module);
                if (b.args) |args| run_cursor_module.addArgs(args);
                run_cursor_module.has_side_effects = true;
                const cursor_module_step = b.step(
                    "test-component-native-cursor-module",
                    "Run one isolated native-cursor test selected with VJ_GA_TEST_MODULE=name",
                );
                cursor_module_step.dependOn(&run_cursor_module.step);
                const run_cursor_module_list = cursor_executable.run(b);
                run_cursor_module_list.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
                run_cursor_module_list.addArg("--list-modules");
                const cursor_module_list_step = b.step(
                    "list-component-native-cursor-modules",
                    "List selectable isolated native-cursor test modules",
                );
                cursor_module_list_step.dependOn(&run_cursor_module_list.step);
            } else if (target.result.os.tag == .linux and target.result.cpu.arch == .aarch64) {
                const run_cursor_test = b.addRunArtifact(cursor_test);
                run_cursor_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
                run_native_cursor_test = run_cursor_test;
                context.doctest_step.dependOn(&run_cursor_test.step);
                const native_cursor_step = b.step("test-component-native-cursor", "Verify ARM64 checked cursor, fallback and deoptimization boundaries");
                native_cursor_step.dependOn(&run_cursor_test.step);
                const run_cursor_module = b.addRunArtifact(cursor_test);
                run_cursor_module.setEnvironmentVariable("VJ_GA_TEST_MODULE", selected_native_cursor_module);
                if (b.args) |args| run_cursor_module.addArgs(args);
                run_cursor_module.has_side_effects = true;
                const cursor_module_step = b.step(
                    "test-component-native-cursor-module",
                    "Run one isolated native-cursor test selected with VJ_GA_TEST_MODULE=name",
                );
                cursor_module_step.dependOn(&run_cursor_module.step);
                const run_cursor_module_list = b.addRunArtifact(cursor_test);
                run_cursor_module_list.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
                run_cursor_module_list.addArg("--list-modules");
                const cursor_module_list_step = b.step(
                    "list-component-native-cursor-modules",
                    "List selectable isolated native-cursor test modules",
                );
                cursor_module_list_step.dependOn(&run_cursor_module_list.step);
            } else {
                const publication_lifetime_test = b.addRunArtifact(cursor_test);
                publication_lifetime_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
                publication_lifetime_test.addArg("--module");
                publication_lifetime_test.addArg("concurrent_version_publication_keeps_old_code_alive");
                run_native_cursor_test = publication_lifetime_test;
                context.doctest_step.dependOn(&publication_lifetime_test.step);
                const publication_lifetime_step = b.step("test-component-native-publication-lifetime", "Verify ARM64 native version publication and generation lifetime");
                publication_lifetime_step.dependOn(&publication_lifetime_test.step);
                const trace_record_test = b.addRunArtifact(cursor_test);
                trace_record_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
                trace_record_test.addArg("--module");
                trace_record_test.addArg("trace_record_aggregate_callback_abi");
                run_native_trace_test = trace_record_test;
                const trace_record_step = b.step("test-component-native-trace-record", "Verify ARM64 record-read trace semantics");
                trace_record_step.dependOn(&trace_record_test.step);
                const trace_array_test = b.addRunArtifact(cursor_test);
                trace_array_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
                trace_array_test.addArg("--module");
                trace_array_test.addArg("trace_array_aggregate_callback_abi");
                run_native_trace_array_test = trace_array_test;
                const trace_array_step = b.step("test-component-native-trace-array", "Verify ARM64 trace array helper and checked fallback");
                trace_array_step.dependOn(&trace_array_test.step);
                const run_cursor_module = b.addRunArtifact(cursor_test);
                run_cursor_module.setEnvironmentVariable("VJ_GA_TEST_MODULE", selected_native_cursor_module);
                if (b.args) |args| run_cursor_module.addArgs(args);
                run_cursor_module.has_side_effects = true;
                const cursor_module_step = b.step(
                    "test-component-native-cursor-module",
                    "Run one isolated native-cursor test selected with VJ_GA_TEST_MODULE=name",
                );
                cursor_module_step.dependOn(&run_cursor_module.step);
                const run_cursor_module_list = b.addRunArtifact(cursor_test);
                run_cursor_module_list.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
                run_cursor_module_list.addArg("--list-modules");
                const cursor_module_list_step = b.step(
                    "list-component-native-cursor-modules",
                    "List selectable isolated native-cursor test modules",
                );
                cursor_module_list_step.dependOn(&run_cursor_module_list.step);
            }
        }
    }
    component_product_test.root_module.addIncludePath(b.path("include"));
    component_product_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_product_test.root_module.addIncludePath(b.path("engine/cpp/tests"));
    component_product_test.root_module.addIncludePath(b.path("third_party/vendor/simdutf"));
    component_product_test.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    component_product_test.root_module.addIncludePath(b.path("src/vendor/sqlite/amalgamation"));
    component_product_test.root_module.addIncludePath(b.path("third_party/vendor/libbcrypt"));
    component_product_test.root_module.addIncludePath(.{ .cwd_relative = artifact_layout.dependencyPath(b, "libsodium", "include") });
    component_product_test.root_module.addIncludePath(b.path("src/vendor/uWebSockets/src"));
    component_product_test.root_module.addIncludePath(b.path("src/vendor/uSockets/src"));
    component_product_test.root_module.addIncludePath(b.path("third_party/vendor/libuv/include"));
    component_product_test.root_module.addIncludePath(b.path("third_party/vendor/fmt/include"));
    component_product_test.root_module.addIncludePath(b.path("src/vendor/mbedtls/include"));
    component_product_test.root_module.addIncludePath(b.path("src/vendor/mbedtls/library"));
    component_product_test.root_module.link_libc = true;
    component_product_test.root_module.linkSystemLibrary("c++", .{});
    component_product_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/http_transport.cpp",
        "engine/cpp/src/host_loop.cpp",
        "engine/cpp/src/json_value_host.cpp",
        "engine/cpp/src/value_store.cpp",
        "engine/cpp/src/component_json.cpp",
        "engine/cpp/src/sqlite_connection.cpp",
        "engine/cpp/src/markdown_host.cpp",
    }, .flags = cpp_http_flags });
    component_product_test.root_module.linkLibrary(shared_vendor_libraries.simdutf);
    // startup_trace.cpp is already owned by vj_core; compiling it again here
    // creates duplicate symbols when the product test links the checked core.
    addCheckedHostLibraries(b, component_product_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib, shared_vendor_libraries);
    // Real checked-source lifetime and nested publication must be exercised
    // with the same compiler library used by the ordinary product.
    component_product_test.root_module.linkLibrary(vj_core);
    const component_product_executable = host_link.finish(b, component_product_test, host_tools, host_sanitizers);
    const selected_ga_test_module = b.graph.environ_map.get("VJ_GA_TEST_MODULE") orelse "";
    const run_component_product_module = component_product_executable.run(b);
    run_component_product_module.setEnvironmentVariable("VJ_GA_TEST_MODULE", selected_ga_test_module);
    if (b.args) |args| run_component_product_module.addArgs(args);
    run_component_product_module.has_side_effects = true;
    const component_product_module_step = b.step(
        "test-component-product-module",
        "Run one isolated component product test selected with VJ_GA_TEST_MODULE=name",
    );
    component_product_module_step.dependOn(&run_component_product_module.step);
    const run_component_product_module_list = component_product_executable.run(b);
    run_component_product_module_list.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_component_product_module_list.addArg("--list-modules");
    const component_product_module_list_step = b.step(
        "list-component-product-modules",
        "List the selectable isolated component product test modules",
    );
    component_product_module_list_step.dependOn(&run_component_product_module_list.step);
    const run_component_product_test = component_product_executable.run(b);
    run_component_product_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_component_product_test.has_side_effects = true;
    context.doctest_step.dependOn(&run_component_product_test.step);
    run_component_product_test.step.dependOn(prelude_test_step);
    run_component_product_test.step.dependOn(linker_test_step);
    if (run_code_memory_test) |run| run_component_product_test.step.dependOn(&run.step);
    if (run_native_cursor_test) |run| run_component_product_test.step.dependOn(&run.step);
    if (run_native_trace_test) |run| run_component_product_test.step.dependOn(&run.step);
    if (run_native_trace_array_test) |run| run_component_product_test.step.dependOn(&run.step);
    const component_product_test_step = b.step("test-component-product", "Run the maintained component product session regression suite");
    component_product_test_step.dependOn(numeric_step);
    component_product_test_step.dependOn(args_step);
    component_product_test_step.dependOn(destructure_step);
    component_product_test_step.dependOn(&run_component_product_test.step);
    const component_product_modules_step = b.step(
        "test-component-product-modules",
        "Run the isolated component product regression modules without unrelated test targets",
    );
    component_product_modules_step.dependOn(&run_component_product_module.step);
    component_product_test_step.dependOn(component_request_tier_ledger_test_step);
    component_product_test_step.dependOn(component_candidate_memory_test_step);
    component_product_test_step.dependOn(component_candidate_retry_test_step);
    component_product_test_step.dependOn(component_candidate_allocator_test_step);
    component_product_test_step.dependOn(candidate_accounting_test_step);
    component_product_test_step.dependOn(cfg_type_transfer_test_step);
    component_product_test_step.dependOn(crypto_uuid_test_step);
    if (component_baseline and target.result.cpu.arch == b.graph.host.result.cpu.arch and
        target.result.os.tag == b.graph.host.result.os.tag and
        (target.result.os.tag == .macos or target.result.os.tag == .linux))
    {
        const bytes_inline_gc = b.addSystemCommand(&.{
            "python3",                                             "tests/integration/test_bytes_inline_gc.py",
            b.fmt("{s}/bin/{s}", .{ content_root, command_name }),
        });
        bytes_inline_gc.setCwd(b.path("."));
        bytes_inline_gc.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
        bytes_inline_gc.step.dependOn(build_cli_step);
        component_product_test_step.dependOn(&bytes_inline_gc.step);
        const interface_test = b.addSystemCommand(&.{
            "python3",                                             "tests/integration/test_interfaces.py",
            b.fmt("{s}/bin/{s}", .{ content_root, command_name }),
        });
        interface_test.setCwd(b.path("."));
        interface_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
        interface_test.step.dependOn(build_cli_step);
        component_product_test_step.dependOn(&interface_test.step);
        const interface_test_step = b.step(
            "test-component-interfaces",
            "Verify interface constraints, runtime dispatch, linking, and GC retention",
        );
        interface_test_step.dependOn(&interface_test.step);
        const interface_test_module = b.addSystemCommand(&.{
            "python3",                                              "tests/integration/test_interfaces.py",
            b.fmt("{s}/bin/{s}", .{ content_root, command_name }),  "--module",
            b.graph.environ_map.get("VJ_GA_TEST_MODULE") orelse "",
        });
        interface_test_module.setCwd(b.path("."));
        interface_test_module.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
        interface_test_module.step.dependOn(build_cli_step);
        const interface_test_module_step = b.step(
            "test-component-interfaces-module",
            "Run one isolated interface regression selected with VJ_GA_TEST_MODULE=name",
        );
        interface_test_module_step.dependOn(&interface_test_module.step);
        const interface_test_module_list = b.addSystemCommand(&.{
            "python3",                                             "tests/integration/test_interfaces.py",
            b.fmt("{s}/bin/{s}", .{ content_root, command_name }), "--list-modules",
        });
        interface_test_module_list.setCwd(b.path("."));
        interface_test_module_list.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
        interface_test_module_list.step.dependOn(build_cli_step);
        const interface_test_module_list_step = b.step(
            "list-component-interface-modules",
            "List selectable interface regression modules",
        );
        interface_test_module_list_step.dependOn(&interface_test_module_list.step);
        const bytes_inline_gc_step = b.step("test-component-bytes-inline-gc", "Verify native bytes conversion across GC-stressed execution lanes");
        bytes_inline_gc_step.dependOn(&bytes_inline_gc.step);
        const selected_bytes_inline_gc_module = b.graph.environ_map.get("VJ_GA_TEST_MODULE") orelse "";
        const bytes_inline_gc_module = b.addSystemCommand(&.{
            "python3",                                             "tests/integration/test_bytes_inline_gc.py",
            b.fmt("{s}/bin/{s}", .{ content_root, command_name }), "--module",
            selected_bytes_inline_gc_module,
        });
        bytes_inline_gc_module.setCwd(b.path("."));
        bytes_inline_gc_module.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
        bytes_inline_gc_module.step.dependOn(build_cli_step);
        const bytes_inline_gc_module_step = b.step(
            "test-component-bytes-inline-gc-module",
            "Run one isolated bytes-inline-GC lane selected with VJ_GA_TEST_MODULE=name",
        );
        bytes_inline_gc_module_step.dependOn(&bytes_inline_gc_module.step);
        const bytes_inline_gc_module_list = b.addSystemCommand(&.{
            "python3",                                             "tests/integration/test_bytes_inline_gc.py",
            b.fmt("{s}/bin/{s}", .{ content_root, command_name }), "--list-modules",
        });
        bytes_inline_gc_module_list.setCwd(b.path("."));
        bytes_inline_gc_module_list.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
        bytes_inline_gc_module_list.step.dependOn(build_cli_step);
        const bytes_inline_gc_module_list_step = b.step(
            "list-component-bytes-inline-gc-modules",
            "List selectable isolated bytes-inline-GC test modules",
        );
        bytes_inline_gc_module_list_step.dependOn(&bytes_inline_gc_module_list.step);
    }
    if (target.result.os.tag == .macos or target.result.os.tag == .linux) {
        const pool_recovery_test = b.addExecutable(.{
            .name = "vj-component-compiler-pool-recovery-test",
            .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
        });
        configureRuntimeSanitizer(pool_recovery_test.root_module, use_asan, use_ubsan, use_tsan);
        addIsolatedDoctest(b, pool_recovery_test, cpp_flags);
        pool_recovery_test.root_module.addCSourceFile(.{
            .file = b.path("tests/doctest/engine/component_compiler_pool_recovery_test.cpp"),
            .flags = cpp_flags,
        });
        pool_recovery_test.root_module.addIncludePath(b.path("engine/cpp/include"));
        pool_recovery_test.root_module.addIncludePath(b.path("include"));
        pool_recovery_test.root_module.addIncludePath(b.path("src"));
        pool_recovery_test.root_module.link_libc = true;
        pool_recovery_test.root_module.linkSystemLibrary("c++", .{});
        const pool_recovery_executable = host_link.finish(
            b,
            pool_recovery_test,
            host_tools,
            host_sanitizers,
        );
        const run_pool_recovery_test = pool_recovery_executable.run(b);
        run_pool_recovery_test.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
        run_pool_recovery_test.has_side_effects = true;
        context.doctest_step.dependOn(&run_pool_recovery_test.step);
        component_product_test_step.dependOn(&run_pool_recovery_test.step);
        const pool_recovery_test_step = b.step("test-component-compiler-pool-recovery", "Verify compiler pool recovery after worker creation failure");
        pool_recovery_test_step.dependOn(focusedDoctestRun(b, pool_recovery_executable, run_pool_recovery_test));
        const selected_pool_recovery_module = b.graph.environ_map.get("VJ_GA_TEST_MODULE") orelse "";
        const run_pool_recovery_module = pool_recovery_executable.run(b);
        run_pool_recovery_module.setEnvironmentVariable("VJ_GA_TEST_MODULE", selected_pool_recovery_module);
        run_pool_recovery_module.has_side_effects = true;
        const pool_recovery_module_step = b.step(
            "test-component-compiler-pool-recovery-module",
            "Run one isolated compiler-pool recovery test selected with VJ_GA_TEST_MODULE=name",
        );
        pool_recovery_module_step.dependOn(&run_pool_recovery_module.step);
        const run_pool_recovery_module_list = pool_recovery_executable.run(b);
        run_pool_recovery_module_list.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
        run_pool_recovery_module_list.addArg("--list-modules");
        const pool_recovery_module_list_step = b.step(
            "list-component-compiler-pool-recovery-modules",
            "List selectable isolated compiler-pool recovery test modules",
        );
        pool_recovery_module_list_step.dependOn(&run_pool_recovery_module_list.step);
    }
    const run_checked_entry_fallback = component_product_executable.run(b);
    run_checked_entry_fallback.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_checked_entry_fallback.addArg("--module");
    run_checked_entry_fallback.addArg("checked_entry_keeps_managed_fallback_when_native_admission_runs_out_of_memory");
    run_checked_entry_fallback.has_side_effects = true;
    const checked_entry_fallback_step = b.step("test-checked-entry-fallback-oom", "Verify checked/native call fallback after allocation failure");
    checked_entry_fallback_step.dependOn(&run_checked_entry_fallback.step);
    // ReleaseFast defines NDEBUG. Fail the maintained runtime test gates if a
    // registered test uses assert without explicitly enabling it.
    const assertion_policy = b.addSystemCommand(&.{ "python3", "tests/unit/test_cpp_runtime_assertions.py" });
    component_scheduler_test_step.dependOn(&assertion_policy.step);
    component_gc_test_step.dependOn(&assertion_policy.step);
    component_operation_table_test_step.dependOn(&assertion_policy.step);
    component_product_test_step.dependOn(&assertion_policy.step);
    const run_early_baseline_retirement = component_product_executable.run(b);
    run_early_baseline_retirement.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_early_baseline_retirement.addArg("--module");
    run_early_baseline_retirement.addArg("early_baseline_retirement_drains_inflight_publication");
    run_early_baseline_retirement.has_side_effects = true;
    const early_baseline_retirement_step = b.step("test-early-baseline-retirement", "Verify early baseline retirement drains in-flight publication");
    early_baseline_retirement_step.dependOn(&run_early_baseline_retirement.step);
    early_baseline_retirement_step.dependOn(&assertion_policy.step);
    const run_jit_partial_cancellation = component_product_executable.run(b);
    run_jit_partial_cancellation.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_jit_partial_cancellation.addArg("--module");
    run_jit_partial_cancellation.addArg("jit_partial_job_can_be_cancelled");
    run_jit_partial_cancellation.has_side_effects = true;
    const jit_partial_cancellation_step = b.step("test-jit-partial-cancellation", "Verify a yielded JIT activation cancels through its checked owner");
    jit_partial_cancellation_step.dependOn(&run_jit_partial_cancellation.step);
    jit_partial_cancellation_step.dependOn(&assertion_policy.step);
    const run_http_generation_invalidation = component_product_executable.run(b);
    run_http_generation_invalidation.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_http_generation_invalidation.addArg("--module");
    run_http_generation_invalidation.addArg("http_concurrent_generation_invalidation_falls_back");
    // This test consumes lane/artifact/root/port values from the host
    // environment and mutates an isolated Blog database. Keep it explicitly
    // side-effecting so it always executes if output capture is added later.
    run_http_generation_invalidation.has_side_effects = true;
    const http_generation_invalidation_step = b.step("test-http-concurrent-generation-invalidation", "Verify checked HTTP feedback, concurrent generation invalidation and fallback");
    http_generation_invalidation_step.dependOn(&run_http_generation_invalidation.step);
    http_generation_invalidation_step.dependOn(&assertion_policy.step);
    const run_http_checked_native_call_fallback = component_product_executable.run(b);
    run_http_checked_native_call_fallback.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_http_checked_native_call_fallback.addArg("--module");
    run_http_checked_native_call_fallback.addArg("http_checked_native_call_fallback_is_request_attributed");
    run_http_checked_native_call_fallback.has_side_effects = true;
    const http_checked_native_call_fallback_step = b.step("test-http-checked-native-call-fallback", "Verify request attribution for a checked native-call fallback over HTTP");
    http_checked_native_call_fallback_step.dependOn(&run_http_checked_native_call_fallback.step);
    http_checked_native_call_fallback_step.dependOn(&assertion_policy.step);
    const run_checked_source_generation_retirement = component_product_executable.run(b);
    run_checked_source_generation_retirement.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
    run_checked_source_generation_retirement.addArg("--module");
    run_checked_source_generation_retirement.addArg("checked_source_execution_survives_generation_retirement");
    run_checked_source_generation_retirement.has_side_effects = true;
    const checked_source_generation_retirement_step = b.step("test-checked-source-generation-retirement", "Verify checked source execution across runtime generation retirement");
    checked_source_generation_retirement_step.dependOn(&run_checked_source_generation_retirement.step);
    checked_source_generation_retirement_step.dependOn(&assertion_policy.step);
    const early_baseline_initializer_step = b.step("test-early-baseline-initializer", "Verify initialization failures with early baseline publication");
    const early_baseline_initializer_modules = [_][]const u8{
        "initializer_failure_faults_product_before_entry",
        "initializer_diagnostic_allocation_failure_cannot_retry",
        "accepted_activation_allocation_failure_cannot_retry",
        "published_baseline_executes_initializers_once",
        "published_baseline_roots_string_initializer",
    };
    for (early_baseline_initializer_modules) |module| {
        const run_module = component_product_executable.run(b);
        run_module.setEnvironmentVariable("VJ_GA_TEST_MODULE", "");
        run_module.addArg("--module");
        run_module.addArg(module);
        run_module.has_side_effects = true;
        early_baseline_initializer_step.dependOn(&run_module.step);
    }
    early_baseline_initializer_step.dependOn(&assertion_policy.step);

    return .{ .exe = product, .vj_core = vj_core, .simdutf_vendor = shared_vendor_libraries.simdutf, .cfg_feedback_test_step = &run_cfg_feedback_test.step, .component_scheduler_test_step = component_scheduler_test_step, .component_gc_test_step = component_gc_test_step, .component_operation_table_test_step = &run_component_operation_table_test.step, .component_product_test_step = component_product_test_step };
}
