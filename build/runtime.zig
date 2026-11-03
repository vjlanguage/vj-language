const std = @import("std");
const builtin = @import("builtin");
const compiler_core = @import("compiler_core.zig");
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
pub const Context = struct { base: *const build_context.BuildContext };
pub const Result = struct {
    exe: host_link.Executable,
    vj_core: *std.Build.Step.Compile,
    component_scheduler_test_step: *std.Build.Step,
    component_gc_test_step: *std.Build.Step,
    component_operation_table_test_step: *std.Build.Step,
    cfg_feedback_test_step: *std.Build.Step,
    component_product_test_step: *std.Build.Step,
};

fn addCheckedHostLibraries(b: *std.Build, artifact: *std.Build.Step.Compile, target: std.Target, cpp_flags: []const []const u8, c_flags: []const []const u8, use_libsodium: bool, net_backend_lib: *std.Build.Step.Compile, vj_libuv_lib: *std.Build.Step.Compile) void {
    compiler_core.addMacOSFrameworkSearchPath(b, artifact.root_module, target);
    // The checked engine owns its native libraries directly. None of these
    // providers may pull in the retired VM, GC, or native-network bridge.
    artifact.root_module.addCSourceFiles(.{ .files = &.{
        "src/runtime/process_args.cpp",
        "src/runtime/process_args_interop.cpp",
    }, .flags = cpp_flags });
    // Product and component builds consume one SQLite policy before the
    // amalgamation emits its compile-option table and global defaults.
    const sqlite_flags = b.allocator.alloc([]const u8, c_flags.len + 2) catch @panic("oom");
    @memcpy(sqlite_flags[0..c_flags.len], c_flags);
    sqlite_flags[c_flags.len] = "-include";
    sqlite_flags[c_flags.len + 1] = b.pathFromRoot("engine/cpp/include/vj/sqlite_build_policy.h");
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
    artifact.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    compiler_core.addCmarkGfm(b, artifact);
    compiler_core.linkThirdPartyCrypto(b, artifact, target, cpp_flags, use_libsodium, .{
        .skip_crypto_c = true,
        .skip_project_crypto_cpp = true,
        .skip_modern_uuid = true,
        .skip_mbedtls = true,
    });
    if (target.cpu.arch == .aarch64 and target.os.tag == .linux) {
        // The ELF producer digest keeps its SHA-256 contract while the
        // vendored implementation selects ARM crypto only when available.
        artifact.root_module.addCMacro("VJ_PRODUCER_FAST_SHA256", "1");
        artifact.root_module.addIncludePath(b.path("src/vendor/mbedtls/include"));
        artifact.root_module.addIncludePath(b.path("src/vendor/mbedtls/library"));
        const sha_flags = b.allocator.alloc([]const u8, c_flags.len + 1) catch @panic("oom");
        @memcpy(sha_flags[0..c_flags.len], c_flags);
        sha_flags[c_flags.len] = "-DMBEDTLS_CONFIG_FILE=\"vj/producer_sha256_config.h\"";
        artifact.root_module.addCSourceFiles(.{ .files = &.{
            "src/vendor/mbedtls/library/sha256.c",
            "src/vendor/mbedtls/library/platform_util.c",
        }, .flags = sha_flags });
    }
    artifact.root_module.linkLibrary(net_backend_lib);
    artifact.root_module.linkLibrary(vj_libuv_lib);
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
    const run_compiler_profile = switch (optimize) {
        .Debug => "debug",
        .ReleaseFast => "release-fast",
        .ReleaseSafe => "release-safe",
        .ReleaseSmall => "release-small",
    };
    const dependency_result = dependencies.addNetworkBackend(&.{ .base = base });
    const net_backend_lib = dependency_result.net_backend_lib;
    const vj_libuv_lib = b.addLibrary(.{
        .name = "vj_libuv",
        .linkage = .static,
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });
    vj_libuv_lib.root_module.link_libc = true;
    if (!compiler_core.addLibuvSources(b, vj_libuv_lib, target.result)) {
        @panic("third_party/vendor/libuv submodule required (git submodule update --init)");
    }
    // Compiler-only ownership: no legacy VM, bytecode runtime, workflow
    // scheduler, hot-reload service, or diagnostic plugin enters this graph.
    const vj_core = b.addLibrary(.{ .name = "vj_core", .linkage = .static, .root_module = b.createModule(.{ .target = target, .optimize = optimize }) });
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
    const exe = b.addExecutable(.{
        .name = "vj-compiler",
        // Account heavyweight C++ frontends in Zig's memory scheduler. A
        // zero claim allows these independent compile steps to exhaust RAM.
        .max_rss = 4 * 1024 * 1024 * 1024,
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });
    const build_cli_step = b.step("vj-compiler", "Build the VJ command-line compiler without packaging generated standard-library artifacts");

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
    exe.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/src/string_unicode.cpp"),
        .flags = cpp_engine_flags,
    });
    const cpp_http_flags = std.mem.concat(b.allocator, []const u8, &.{ cpp_engine_flags, &.{ "-DLIBUS_NO_SSL", "-DUWS_NO_ZLIB" } }) catch
        @panic("failed to allocate C++ HTTP transport flags");
    exe.root_module.addIncludePath(b.path("src/vendor/uWebSockets/src"));
    exe.root_module.addIncludePath(b.path("src/vendor/uSockets/src"));
    exe.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/src/http_transport.cpp"),
        .flags = cpp_http_flags,
    });
    exe.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/src/host_loop.cpp"),
        .flags = cpp_http_flags,
    });
    exe.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    // These facts belong to the compiled CLI, independent of its path.
    exe.root_module.addCMacro("VJ_CPP_BUILD_TARGET", b.fmt("\"{s}\"", .{artifact_layout.targetName(target.result)}));
    exe.root_module.addCMacro("VJ_CPP_BUILD_TRIPLE", b.fmt("\"{s}\"", .{target.result.zigTriple(b.allocator) catch @panic("target triple unavailable")}));
    exe.root_module.addCMacro("VJ_CPP_BUILD_OPTIMIZATION", b.fmt("\"{s}\"", .{@tagName(optimize)}));
    exe.root_module.addCMacro("VJ_CPP_BUILD_LINKAGE", "\"static\"");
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
    exe.root_module.addIncludePath(b.path("engine/cpp/include"));
    exe.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    exe.root_module.addIncludePath(b.path("third_party/vendor/libbcrypt"));
    exe.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/src/json_value_host.cpp"),
        .flags = cpp_engine_flags,
    });
    exe.root_module.addIncludePath(.{ .cwd_relative = artifact_layout.dependencyPath(b, "libsodium", "include") });
    exe.root_module.addIncludePath(b.path("engine/include"));
    exe.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/src/value_store.cpp"),
        .flags = cpp_engine_flags,
    });
    // Crypto operations are owned by the component host executor. The
    // retired src/stdlib crypto facade is not part of the product graph.
    exe.root_module.addIncludePath(b.path("src/vendor/sqlite/amalgamation"));
    exe.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/src/sqlite_connection.cpp"),
        .flags = cpp_engine_flags,
    });
    exe.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/src/component_json.cpp"),
        .flags = cpp_engine_flags,
    });
    exe.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/src/cpp_product_runner.cpp"),
        .flags = cpp_engine_flags,
    });
    exe.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/src/markdown_host.cpp"),
        .flags = cpp_engine_flags,
    });
    exe.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/src/cpp_product_compile.cpp"),
        .flags = cpp_engine_flags,
    });
    exe.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/src/cpp_product_artifact.cpp"),
        .flags = cpp_engine_flags,
    });
    // Async Task ownership and instruction execution are owned by the
    // replacement component scheduler. The historical scalar interpreter,
    // program instance, native root dispatch, and strategy executor are not
    // part of the product executable.
    exe.root_module.addCMacro("VJ_CPP_HAS_TASK_SCHEDULER", "1");

    // The component runtime owns one explicit baseline capability boundary on
    // every supported Linux release target as well as the current macOS host.
    // Linux currently binds the unavailable-emitter implementation below, so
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
    const direct_baseline_host = (builtin.os.tag == .linux and
        builtin.cpu.arch == .x86_64 and target.result.os.tag == .linux and
        target.result.cpu.arch == .x86_64) or
        (direct_cross_compiler and target.result.os.tag == .linux and
            target.result.cpu.arch == .x86_64);
    const component_baseline = direct_baseline_host or (llvm_available and
        (target.result.cpu.arch == .aarch64 or target.result.cpu.arch == .x86_64) and
        (target.result.os.tag == .macos or target.result.os.tag == .linux));
    if (component_baseline) {
        const direct_sanitizers = if (use_tsan) "thread" else if (use_asan and use_ubsan) "address,undefined" else if (use_asan) "address" else if (use_ubsan) "undefined" else "";
        const direct_owner = platform.buildCppDirectCodeOwner(b, target.result, optimize, direct_sanitizers);
        exe.step.dependOn(direct_owner.step);
        exe.root_module.addObjectFile(direct_owner.owner_archive);
        exe.root_module.addObjectFile(direct_owner.assembler_archive);
        if (component_baseline) {
            exe.root_module.addIncludePath(b.path("third_party/vendor/asmjit"));
            exe.root_module.addCMacro("VJ_CPP_COMPONENT_BASELINE", "1");
            exe.root_module.addObjectFile(direct_owner.component_archive);
        }
    } else if (target.result.os.tag == .linux) {
        // Linux packaging currently exposes the same checked runtime and
        // explicit native-capability fallback, but its direct emitter is not
        // yet qualified.  Link the owner boundary so native/AOT requests fail
        // diagnostically instead of leaving unresolved symbols in the CLI.
        exe.root_module.addCSourceFile(.{
            .file = b.path("engine/cpp/src/component_baseline_unavailable.cpp"),
            .flags = cpp_engine_flags,
        });
    }

    compiler_core.linkInstalledVjCore(exe, vj_core);
    addCheckedHostLibraries(b, exe, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib);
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
    const sdk_root = if (target.result.os.tag == .macos) resolveMacOsSdkRoot(b) else null;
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
    prelude_test.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/tests/component_prelude_test.cpp"),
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
    const run_prelude_test = host_link.finish(b, prelude_test, host_tools, host_sanitizers).run(b);
    const prelude_test_step = b.step("test-component-prelude", "Validate product prelude declaration ownership");
    prelude_test_step.dependOn(&run_prelude_test.step);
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
    linker_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/tests/host_linker_test.cpp", "engine/cpp/tests/support/host_linker_probe.cpp",
    }, .flags = cpp_flags });
    const run_linker_test = host_link.finish(b, linker_test, host_tools, host_sanitizers).run(b);
    const linker_test_step = b.step("test-host-linker", "Qualify loaded cross-unit host relocation identities");
    linker_test_step.dependOn(&run_linker_test.step);
    const product = host_link.finish(b, exe, host_tools, host_sanitizers);
    // A cross artifact may be compiled here, but cannot qualify itself by
    // executing on an incompatible build host. Explicit cross test requests
    // retain their existing runner/emulator requirements.
    if (target.result.os.tag == b.graph.host.result.os.tag and target.result.cpu.arch == b.graph.host.result.cpu.arch)
        product.step.dependOn(linker_test_step);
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
    const compiler_command_name = if (target.result.os.tag == .windows) "vj-compiler.exe" else "vj-compiler";
    const install_vj_compiler_artifact = b.addInstallFile(product.output, if (release_subpath) |sub|
        b.fmt("{s}/bin/{s}", .{ sub, compiler_command_name })
    else
        b.fmt("bin/{s}", .{compiler_command_name}));
    b.getInstallStep().dependOn(&install_vj_compiler_artifact.step);
    build_cli_step.dependOn(&install_vj_compiler_artifact.step);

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
        .source_dir = b.path("engine/stdlib"),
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
        target.result.os.tag == b.graph.host.result.os.tag)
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
        target.result.os.tag == b.graph.host.result.os.tag)
    {
        const expected_identity = b.fmt(
            "{{\"schema\":\"vj-build-info/v1\",\"executionSolution\":\"{s}\",\"startupPolicy\":\"{s}\",\"buildConfiguration\":{{\"target\":\"{s}\",\"targetTriple\":\"{s}\",\"optimization\":\"{s}\",\"linkage\":\"{s}\",\"sanitizer\":\"{s}\",\"llvmAvailable\":{s}}}}}",
            .{ "component-runtime", "component", artifact_layout.targetName(target.result), target.result.zigTriple(b.allocator) catch @panic("target triple unavailable"), @tagName(optimize), "static", if (use_asan and use_ubsan) "asan,ubsan" else if (use_asan) "asan" else if (use_ubsan) "ubsan" else if (use_tsan) "tsan" else "none", if (llvm_available) "true" else "false" },
        );
        const receipt = b.addSystemCommand(&.{ "python3", "scripts/build/release/cpp_release_inputs.py", "write-build-receipt", "--root", content_root, "--layout", if (release_subpath != null) "release" else "installed", "--expected", expected_identity });
        receipt.setCwd(b.path("."));
        // Depend on the installed selected files, not the aggregate CLI step,
        // which itself admits this receipt. This keeps the graph acyclic.
        for (build_cli_step.dependencies.items) |dependency| receipt.step.dependOn(dependency);
        build_cli_step.dependOn(&receipt.step);
        b.getInstallStep().dependOn(&receipt.step);
    }

    const install_vj_release_step = b.step("install-vj-release", "Install vj executable below the isolated artifact prefix");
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
    component_scheduler_test.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/tests/component_job_scheduler_queue_test.cpp"),
        .flags = cpp_flags,
    });
    component_scheduler_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/src/value_store.cpp",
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
    component_scheduler_test.root_module.addIncludePath(b.path("engine/include"));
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
    addCheckedHostLibraries(b, component_scheduler_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib);
    component_scheduler_test.root_module.linkLibrary(vj_core);
    const run_component_scheduler_test = host_link.finish(b, component_scheduler_test, host_tools, host_sanitizers).run(b);
    run_component_scheduler_test.step.dependOn(linker_test_step);
    const component_scheduler_test_step = b.step("test-component-scheduler", "Run the maintained component scheduler regression suite");
    component_scheduler_test_step.dependOn(&run_component_scheduler_test.step);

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
    component_profile_test.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/tests/component_cost_profile_test.cpp"),
        .flags = cpp_flags,
    });
    component_profile_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_profile_test.root_module.link_libc = true;
    component_profile_test.root_module.linkSystemLibrary("c++", .{});
    const run_component_profile_test = host_link.finish(b, component_profile_test, host_tools, host_sanitizers).run(b);
    run_component_profile_test.step.dependOn(linker_test_step);
    const component_profile_test_step = b.step("test-component-cost-profile", "Run function and tier diagnostic attribution regressions");
    component_profile_test_step.dependOn(&run_component_profile_test.step);

    // Operation hydration has no compiler/backend dependency. Keep its
    // publication/lifetime tests independently runnable in the guarded graph.
    const component_operation_table_test = b.addExecutable(.{
        .name = "vj-component-operation-table-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_operation_table_test.root_module, use_asan, use_ubsan, use_tsan);
    component_operation_table_test.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/tests/component_operation_table_test.cpp"),
        .flags = cpp_flags,
    });
    component_operation_table_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_operation_table_test.root_module.addIncludePath(b.path("engine/include"));
    component_operation_table_test.root_module.addIncludePath(b.path("include"));
    component_operation_table_test.root_module.link_libc = true;
    component_operation_table_test.root_module.linkSystemLibrary("c++", .{});
    const run_component_operation_table_test = host_link.finish(b, component_operation_table_test, host_tools, host_sanitizers).run(b);
    const component_operation_table_test_step = b.step("test-component-operation-table", "Validate immutable operation-table publication and lifetime");
    component_operation_table_test_step.dependOn(&run_component_operation_table_test.step);

    // CFG feedback facts are pure checked metadata, with no backend dependency.
    const cfg_feedback_test = b.addExecutable(.{
        .name = "vj-checked-cfg-feedback-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(cfg_feedback_test.root_module, use_asan, use_ubsan, use_tsan);
    cfg_feedback_test.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/tests/checked_cfg_feedback_test.cpp"),
        .flags = cpp_flags,
    });
    cfg_feedback_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    cfg_feedback_test.root_module.addIncludePath(b.path("engine/include"));
    cfg_feedback_test.root_module.addIncludePath(b.path("include"));
    cfg_feedback_test.root_module.link_libc = true;
    cfg_feedback_test.root_module.linkSystemLibrary("c++", .{});
    const run_cfg_feedback_test = host_link.finish(b, cfg_feedback_test, host_tools, host_sanitizers).run(b);
    const cfg_feedback_test_step = b.step("test-checked-cfg-feedback", "Validate checked CFG feedback facts and generation isolation");
    cfg_feedback_test_step.dependOn(&run_cfg_feedback_test.step);

    // Keep the GC root/collection regression in the maintained component
    // graph. A parser or product-only test aggregate cannot substitute for
    // this owner-level proof.
    const component_gc_test = b.addExecutable(.{
        .name = "vj-component-gc-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_gc_test.root_module, use_asan, use_ubsan, use_tsan);
    component_gc_test.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/tests/component_job_gc_test.cpp"),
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
    component_gc_test.root_module.addIncludePath(b.path("engine/include"));
    component_gc_test.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    component_gc_test.root_module.addIncludePath(b.path("src/vendor/sqlite/amalgamation"));
    component_gc_test.root_module.addIncludePath(b.path("third_party/vendor/libbcrypt"));
    component_gc_test.root_module.addIncludePath(.{ .cwd_relative = artifact_layout.dependencyPath(b, "libsodium", "include") });
    component_gc_test.root_module.addIncludePath(b.path("third_party/vendor/fmt/include"));
    component_gc_test.root_module.link_libc = true;
    component_gc_test.root_module.linkSystemLibrary("c++", .{});
    addCheckedHostLibraries(b, component_gc_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib);
    component_gc_test.root_module.linkLibrary(vj_core);
    const run_component_gc_test = host_link.finish(b, component_gc_test, host_tools, host_sanitizers).run(b);
    run_component_gc_test.step.dependOn(linker_test_step);
    const component_gc_test_step = b.step("test-component-gc", "Run the maintained component GC root and collection regression suite");
    component_gc_test_step.dependOn(&run_component_gc_test.step);

    // Exercise the unified async database owner, physical cancellation,
    // storage policy and managed-result/root contracts.
    const component_database_test = b.addExecutable(.{
        .name = "vj-component-database-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_database_test.root_module, use_asan, use_ubsan, use_tsan);
    component_database_test.root_module.addCSourceFile(.{ .file = b.path("engine/cpp/tests/support/host_linker_probe.cpp"), .flags = cpp_flags });
    component_database_test.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/tests/component_database_service_test.cpp"),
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
    component_database_test.root_module.addIncludePath(b.path("engine/include"));
    component_database_test.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    component_database_test.root_module.addIncludePath(b.path("src/vendor/sqlite/amalgamation"));
    component_database_test.root_module.addIncludePath(b.path("third_party/vendor/fmt/include"));
    component_database_test.root_module.addIncludePath(b.path("src/vendor/mbedtls/include"));
    component_database_test.root_module.addIncludePath(b.path("src/vendor/mbedtls/library"));
    component_database_test.root_module.link_libc = true;
    component_database_test.root_module.linkSystemLibrary("c++", .{});
    addCheckedHostLibraries(b, component_database_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib);
    const run_component_database_test = host_link.finish(b, component_database_test, host_tools, host_sanitizers).run(b);
    run_component_database_test.step.dependOn(linker_test_step);
    const component_database_test_step = b.step("test-component-database", "Run the component database host-owner policy suite");
    component_database_test_step.dependOn(&run_component_database_test.step);

    // Keep the scheduler's independent control-flow boundaries in the guarded
    // product test graph. Queue-only coverage is insufficient to accept the
    // replacement owner: direct calls, Await wake/resume, and asynchronous
    // child admission all exercise distinct ownership and collection rules.
    const scheduler_regressions = [_]struct { name: []const u8, source: []const u8 }{
        .{ .name = "frames", .source = "engine/cpp/tests/component_job_frames_test.cpp" },
        .{ .name = "call", .source = "engine/cpp/tests/component_job_scheduler_call_test.cpp" },
        .{ .name = "await", .source = "engine/cpp/tests/component_job_scheduler_await_test.cpp" },
        .{ .name = "spawn", .source = "engine/cpp/tests/component_job_scheduler_spawn_test.cpp" },
        .{ .name = "environment", .source = "engine/cpp/tests/component_job_environment_test.cpp" },
        .{ .name = "native-operations", .source = "engine/cpp/tests/component_native_operations_test.cpp" },
        .{ .name = "host-services", .source = "engine/cpp/tests/component_host_services_test.cpp" },
        .{ .name = "root-liveness", .source = "engine/cpp/tests/component_root_liveness_test.cpp" },
        .{ .name = "task-store", .source = "engine/cpp/tests/component_task_store_test.cpp" },
        .{ .name = "task-close", .source = "engine/cpp/tests/component_task_close_test.cpp" },
        .{ .name = "environment-cells", .source = "engine/cpp/tests/component_environment_cell_access_test.cpp" },
        .{ .name = "environment-task-capture", .source = "engine/cpp/tests/component_environment_task_capture_test.cpp" },
    };
    for (scheduler_regressions) |regression| {
        const executable = b.addExecutable(.{
            .name = b.fmt("vj-component-scheduler-{s}-test", .{regression.name}),
            .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
        });
        configureRuntimeSanitizer(executable.root_module, use_asan, use_ubsan, use_tsan);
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
        executable.root_module.addIncludePath(b.path("engine/include"));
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
        addCheckedHostLibraries(b, executable, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib);
        executable.root_module.linkLibrary(vj_core);
        const run = host_link.finish(b, executable, host_tools, host_sanitizers).run(b);
        run.step.dependOn(linker_test_step);
        component_scheduler_test_step.dependOn(&run.step);
        if (std.mem.eql(u8, regression.name, "frames")) {
            const frames_step = b.step("test-component-job-frames", "Run component frame reuse, transfer and root ownership controls");
            frames_step.dependOn(&run.step);
            component_gc_test_step.dependOn(&run.step);
        }
        if (std.mem.eql(u8, regression.name, "native-operations")) {
            const native_operations_step = b.step("test-component-native-operations", "Run native operation ownership and retry controls");
            native_operations_step.dependOn(&run.step);
        }
        if (std.mem.eql(u8, regression.name, "host-services")) {
            const host_services_step = b.step("test-component-host-services", "Run native filesystem and bcrypt service ownership controls");
            host_services_step.dependOn(&run.step);
        }
        if (std.mem.eql(u8, regression.name, "task-store")) {
            const task_store_step = b.step("test-component-task-store", "Run Task alias, settlement, and collection ownership controls");
            task_store_step.dependOn(&run.step);
        }
        if (std.mem.eql(u8, regression.name, "task-close")) {
            const task_close_step = b.step("test-component-task-close", "Run checked Task close admission and frame execution controls");
            task_close_step.dependOn(&run.step);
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
    component_product_test.root_module.addCSourceFile(.{ .file = b.path("engine/cpp/tests/support/host_linker_probe.cpp"), .flags = cpp_flags });
    component_product_test.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/tests/component_product_session_test.cpp"),
        .flags = cpp_http_flags,
    });
    component_product_test.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/tests/crypto_uuid_test.cpp"),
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
            (target.result.os.tag == .macos and target.result.cpu.arch == .aarch64))
        {
            // The direct-code memory regression exists only in the Linux
            // x86_64 CMake owner. Keep it out of the isolated macOS ARM64
            // graph; that target has its own publication and trace checks.
            if (target.result.os.tag == .linux and target.result.cpu.arch == .x86_64) {
                const run_memory_test = b.addSystemCommand(&.{direct_owner.code_memory_test_executable});
                run_memory_test.step.dependOn(direct_owner.code_memory_test_step);
                run_code_memory_test = run_memory_test;
                const code_memory_test_step = b.step("test-component-code-memory", "Verify Linux x86-64 executable publication, reuse and unwind");
                code_memory_test_step.dependOn(&run_code_memory_test.?.step);
            }
            const cursor_test = b.addExecutable(.{
                .name = "vj-component-native-cursor-test",
                .max_rss = 4 * 1024 * 1024 * 1024,
                .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
            });
            cursor_test.root_module.addCSourceFile(.{
                .file = b.path("engine/cpp/tests/component_baseline_cursor_test.cpp"),
                .flags = cpp_flags,
            });
            cursor_test.root_module.addIncludePath(b.path("include"));
            cursor_test.root_module.addIncludePath(b.path("engine/cpp/include"));
            cursor_test.root_module.addIncludePath(b.path("engine/include"));
            cursor_test.root_module.link_libc = true;
            cursor_test.root_module.linkSystemLibrary("c++", .{});
            cursor_test.root_module.addObjectFile(direct_owner.owner_archive);
            cursor_test.root_module.addObjectFile(direct_owner.assembler_archive);
            cursor_test.root_module.addObjectFile(direct_owner.component_archive);
            cursor_test.step.dependOn(direct_owner.step);
            addCheckedHostLibraries(b, cursor_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib);
            cursor_test.root_module.linkLibrary(vj_core);
            if (target.result.os.tag == .linux and target.result.cpu.arch == .x86_64) {
                const run_cursor_test = host_link.finish(b, cursor_test, host_tools, host_sanitizers).run(b);
                run_native_cursor_test = run_cursor_test;
                const native_cursor_step = b.step("test-component-native-cursor", "Verify checked cursor and native quantum boundaries");
                native_cursor_step.dependOn(&run_cursor_test.step);
            } else {
                const publication_lifetime_test = b.addRunArtifact(cursor_test);
                publication_lifetime_test.addArg("--publication-lifetime");
                run_native_cursor_test = publication_lifetime_test;
                const publication_lifetime_step = b.step("test-component-native-publication-lifetime", "Verify ARM64 native version publication and generation lifetime");
                publication_lifetime_step.dependOn(&publication_lifetime_test.step);
                const trace_record_test = b.addRunArtifact(cursor_test);
                trace_record_test.addArg("--trace-record");
                run_native_trace_test = trace_record_test;
                const trace_record_step = b.step("test-component-native-trace-record", "Verify ARM64 record-read trace semantics");
                trace_record_step.dependOn(&trace_record_test.step);
                const trace_array_test = b.addRunArtifact(cursor_test);
                trace_array_test.addArg("--trace-array");
                run_native_trace_array_test = trace_array_test;
                const trace_array_step = b.step("test-component-native-trace-array", "Verify ARM64 trace array helper and checked fallback");
                trace_array_step.dependOn(&trace_array_test.step);
            }
        }
    }
    component_product_test.root_module.addIncludePath(b.path("include"));
    component_product_test.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_product_test.root_module.addIncludePath(b.path("engine/include"));
    component_product_test.root_module.addIncludePath(b.path("engine/cpp/tests"));
    component_product_test.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    component_product_test.root_module.addIncludePath(b.path("src/vendor/sqlite/amalgamation"));
    component_product_test.root_module.addIncludePath(b.path("third_party/vendor/libbcrypt"));
    component_product_test.root_module.addIncludePath(.{ .cwd_relative = artifact_layout.dependencyPath(b, "libsodium", "include") });
    component_product_test.root_module.addIncludePath(b.path("src/vendor/uWebSockets/src"));
    component_product_test.root_module.addIncludePath(b.path("src/vendor/uSockets/src"));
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
    // startup_trace.cpp is already owned by vj_core; compiling it again here
    // creates duplicate symbols when the product test links the checked core.
    addCheckedHostLibraries(b, component_product_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib);
    // Real checked-source lifetime and nested publication must be exercised
    // with the same compiler library used by the ordinary product.
    component_product_test.root_module.linkLibrary(vj_core);
    const component_product_executable = host_link.finish(b, component_product_test, host_tools, host_sanitizers);
    const run_component_product_test = component_product_executable.run(b);
    run_component_product_test.step.dependOn(prelude_test_step);
    run_component_product_test.step.dependOn(linker_test_step);
    if (run_code_memory_test) |run| run_component_product_test.step.dependOn(&run.step);
    if (run_native_cursor_test) |run| run_component_product_test.step.dependOn(&run.step);
    if (run_native_trace_test) |run| run_component_product_test.step.dependOn(&run.step);
    if (run_native_trace_array_test) |run| run_component_product_test.step.dependOn(&run.step);
    const component_product_test_step = b.step("test-component-product", "Run the maintained component product session regression suite");
    component_product_test_step.dependOn(&run_component_product_test.step);
    // ReleaseFast defines NDEBUG. Fail the maintained runtime test gates if a
    // registered test uses assert without explicitly enabling it.
    const assertion_policy = b.addSystemCommand(&.{ "python3", "tests/unit/test_cpp_runtime_assertions.py" });
    component_scheduler_test_step.dependOn(&assertion_policy.step);
    component_gc_test_step.dependOn(&assertion_policy.step);
    component_operation_table_test_step.dependOn(&assertion_policy.step);
    component_product_test_step.dependOn(&assertion_policy.step);
    const run_early_baseline_retirement = component_product_executable.run(b);
    run_early_baseline_retirement.addArg("early-baseline-retirement");
    const early_baseline_retirement_step = b.step("test-early-baseline-retirement", "Verify early baseline retirement drains in-flight publication");
    early_baseline_retirement_step.dependOn(&run_early_baseline_retirement.step);
    early_baseline_retirement_step.dependOn(&assertion_policy.step);
    const run_jit_partial_cancellation = component_product_executable.run(b);
    run_jit_partial_cancellation.addArg("jit-partial-cancellation");
    const jit_partial_cancellation_step = b.step("test-jit-partial-cancellation", "Verify a yielded JIT activation cancels through its checked owner");
    jit_partial_cancellation_step.dependOn(&run_jit_partial_cancellation.step);
    jit_partial_cancellation_step.dependOn(&assertion_policy.step);
    const run_early_baseline_initializer = component_product_executable.run(b);
    run_early_baseline_initializer.addArg("early-baseline-initializer");
    const early_baseline_initializer_step = b.step("test-early-baseline-initializer", "Verify initialization failures with early baseline publication");
    early_baseline_initializer_step.dependOn(&run_early_baseline_initializer.step);
    early_baseline_initializer_step.dependOn(&assertion_policy.step);

    return .{ .exe = product, .vj_core = vj_core, .cfg_feedback_test_step = cfg_feedback_test_step, .component_scheduler_test_step = component_scheduler_test_step, .component_gc_test_step = component_gc_test_step, .component_operation_table_test_step = component_operation_table_test_step, .component_product_test_step = component_product_test_step };
}
