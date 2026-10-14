const std = @import("std");
const compiler_core = @import("compiler_core.zig");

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

fn resolveMacOsSdkLibDir(b: *std.Build) ?[]const u8 {
    const sdk_root = resolveMacOsSdkRoot(b) orelse return null;
    const allocator = b.allocator;
    return std.fmt.allocPrint(allocator, "{s}/usr/lib", .{sdk_root}) catch null;
}

fn resolveMacOsSdkUsrIncludeDir(b: *std.Build) ?[]const u8 {
    const sdk_root = resolveMacOsSdkRoot(b) orelse return null;
    const allocator = b.allocator;
    return std.fmt.allocPrint(allocator, "{s}/usr/include", .{sdk_root}) catch null;
}

pub fn configureMacOsSdkInputs(
    b: *std.Build,
    target: std.Target,
    artifact: *std.Build.Step.Compile,
) void {
    if (target.os.tag != .macos) return;
    if (resolveMacOsSdkRoot(b)) |sdk_root| {
        const framework_dir = b.fmt("{s}/System/Library/Frameworks", .{sdk_root});
        // Zig's system framework search path is intentionally not always
        // forwarded to ld64.lld for a cross-target static link.  Keep the
        // system classification, but also add the explicit framework path so
        // release builds can resolve CoreFoundation/Security from the SDK
        // instead of accidentally relying on the host linker environment.
        artifact.root_module.addSystemFrameworkPath(.{ .cwd_relative = framework_dir });
        artifact.root_module.addFrameworkPath(.{ .cwd_relative = framework_dir });
    }
    if (resolveMacOsSdkUsrIncludeDir(b)) |sdk_include_dir| {
        artifact.root_module.addSystemIncludePath(.{ .cwd_relative = sdk_include_dir });
    }
    if (resolveMacOsSdkLibDir(b)) |sdk_lib_dir| {
        artifact.root_module.addLibraryPath(.{ .cwd_relative = sdk_lib_dir });
    }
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
    exe: *std.Build.Step.Compile,
    vj_core: *std.Build.Step.Compile,
    component_scheduler_test_step: *std.Build.Step,
    component_gc_test_step: *std.Build.Step,
    component_product_test_step: *std.Build.Step,
};

fn addCheckedHostLibraries(b: *std.Build, artifact: *std.Build.Step.Compile, target: std.Target, cpp_flags: []const []const u8, c_flags: []const []const u8, use_libsodium: bool, net_backend_lib: *std.Build.Step.Compile, vj_libuv_lib: *std.Build.Step.Compile) void {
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
    const single_file_native = base.single_file_native;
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
    configureMacOsSdkInputs(b, target.result, vj_libuv_lib);
    // Compiler-only ownership: no legacy VM, bytecode runtime, workflow
    // scheduler, hot-reload service, or diagnostic plugin enters this graph.
    const vj_core = b.addLibrary(.{ .name = "vj_core", .linkage = .static, .root_module = b.createModule(.{ .target = target, .optimize = optimize }) });
    configureRuntimeSanitizer(vj_core.root_module, use_asan, use_ubsan, use_tsan);
    configureMacOsSdkInputs(b, target.result, vj_core);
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
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });
    const build_cli_step = b.step("vj-compiler", "Build the VJ command-line compiler without packaging generated standard-library artifacts");
    build_cli_step.dependOn(&exe.step);
    configureRuntimeSanitizer(exe.root_module, use_asan, use_ubsan, use_tsan);
    exe.root_module.addCMacro(
        "VJ_RUN_COMPILER_PROFILE",
        b.fmt("\"{s}\"", .{run_compiler_profile}),
    );
    configureMacOsSdkInputs(b, target.result, exe);
    exe.root_module.addCSourceFile(.{ .file = b.path(canonical_release_cli_driver), .flags = cpp_flags });
    exe.root_module.addIncludePath(b.path("include"));

    compiler_core.configureCmarkGfmHeaders(b, exe);
    const cpp_engine_flags = std.mem.concat(
        b.allocator,
        []const u8,
        &.{ cpp_flags, &.{"-Wno-missing-field-initializers"} },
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
    exe.root_module.addCMacro("VJ_CPP_BUILD_LINKAGE", if (single_file_native) "\"static\"" else "\"dynamic\"");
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

    const component_baseline = target.result.os.tag == .macos and target.result.cpu.arch == .aarch64;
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
            exe.root_module.addCSourceFile(.{
                .file = b.path("engine/cpp/src/component_baseline_code.cpp"),
                .flags = cpp_engine_flags,
            });
        }
    }

    compiler_core.linkInstalledVjCore(exe, vj_core, target.result.os.tag == .windows, single_file_native);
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
    const command_name = if (target.result.os.tag == .windows) "vj.exe" else "vj";
    const install_cpp_entry = b.addInstallArtifact(exe, .{
        .dest_dir = .{ .override = .prefix },
        .dest_sub_path = if (release_subpath) |sub|
            b.fmt("{s}/bin/{s}", .{ sub, command_name })
        else
            b.fmt("bin/{s}", .{command_name}),
    });
    b.getInstallStep().dependOn(&install_cpp_entry.step);
    build_cli_step.dependOn(&install_cpp_entry.step);

    const compiler_command_name = if (target.result.os.tag == .windows) "vj-compiler.exe" else "vj-compiler";
    const install_vj_compiler_artifact = if (release_subpath) |sub| blk: {
        break :blk b.addInstallArtifact(exe, .{
            .dest_dir = .{ .override = .prefix },
            .dest_sub_path = b.fmt("{s}/bin/{s}", .{ sub, compiler_command_name }),
        });
    } else b.addInstallArtifact(exe, .{});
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
            "python3", "scripts/build/release/build_stdlib_package.py",
            "--binary", b.fmt("{s}/bin/{s}", .{ content_root, command_name }),
            "--stdlib-root", b.fmt("{s}/{s}/std", .{ content_root, stdlib_resource_subdir }),
            "--output-root", content_root,
        });
        stdlib_package.setCwd(b.path("."));
        stdlib_package.step.dependOn(&install_cpp_entry.step);
        stdlib_package.step.dependOn(&vj_install_stdlib.step);
        b.getInstallStep().dependOn(&stdlib_package.step);
        build_cli_step.dependOn(&stdlib_package.step);
    }

    if (cpp_product and target.result.os.tag == .macos and
        target.result.cpu.arch == b.graph.host.result.cpu.arch and
        target.result.os.tag == b.graph.host.result.os.tag)
    {
        const expected_identity = b.fmt(
            "{{\"schema\":\"vj-build-info/v1\",\"executionSolution\":\"{s}\",\"startupPolicy\":\"{s}\",\"buildConfiguration\":{{\"target\":\"{s}\",\"targetTriple\":\"{s}\",\"optimization\":\"{s}\",\"linkage\":\"{s}\",\"sanitizer\":\"{s}\",\"llvmAvailable\":{s}}}}}",
            .{ "component-runtime", "component", artifact_layout.targetName(target.result), target.result.zigTriple(b.allocator) catch @panic("target triple unavailable"), @tagName(optimize), if (single_file_native) "static" else "dynamic", if (use_asan and use_ubsan) "asan,ubsan" else if (use_asan) "asan" else if (use_ubsan) "ubsan" else if (use_tsan) "tsan" else "none", if (llvm_available) "true" else "false" },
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
    configureMacOsSdkInputs(b, target.result, component_scheduler_test);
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
        component_scheduler_test.root_module.addCSourceFile(.{
            .file = b.path("engine/cpp/src/component_baseline_code.cpp"),
            .flags = cpp_flags,
        });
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
    const run_component_scheduler_test = b.addRunArtifact(component_scheduler_test);
    const component_scheduler_test_step = b.step("test-component-scheduler", "Run the maintained component scheduler regression suite");
    component_scheduler_test_step.dependOn(&run_component_scheduler_test.step);

    // Keep the GC root/collection regression in the maintained component
    // graph. A parser or product-only test aggregate cannot substitute for
    // this owner-level proof.
    const component_gc_test = b.addExecutable(.{
        .name = "vj-component-gc-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_gc_test.root_module, use_asan, use_ubsan, use_tsan);
    configureMacOsSdkInputs(b, target.result, component_gc_test);
    component_gc_test.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/tests/component_job_gc_test.cpp"),
        .flags = cpp_flags,
    });
    component_gc_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/src/value_store.cpp",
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
        component_gc_test.root_module.addCSourceFile(.{
            .file = b.path("engine/cpp/src/component_baseline_code.cpp"),
            .flags = cpp_flags,
        });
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
    const run_component_gc_test = b.addRunArtifact(component_gc_test);
    const component_gc_test_step = b.step("test-component-gc", "Run the maintained component GC root and collection regression suite");
    component_gc_test_step.dependOn(&run_component_gc_test.step);

    // Exercise the database host owner's explicit read-dispatch policy. This
    // remains a separate gate until a language-level synchronous-read contract
    // selects the opt-in policy for a product package.
    const component_database_test = b.addExecutable(.{
        .name = "vj-component-database-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_database_test.root_module, use_asan, use_ubsan, use_tsan);
    configureMacOsSdkInputs(b, target.result, component_database_test);
    component_database_test.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/tests/component_database_service_test.cpp"),
        .flags = cpp_flags,
    });
    component_database_test.root_module.addCSourceFiles(.{ .files = &.{
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/sqlite_connection.cpp",
        "engine/cpp/src/value_store.cpp",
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
    const run_component_database_test = b.addRunArtifact(component_database_test);
    const component_database_test_step = b.step("test-component-database", "Run the component database host-owner policy suite");
    component_database_test_step.dependOn(&run_component_database_test.step);

    // Keep the scheduler's independent control-flow boundaries in the guarded
    // product test graph. Queue-only coverage is insufficient to accept the
    // replacement owner: direct calls, Await wake/resume, and asynchronous
    // child admission all exercise distinct ownership and collection rules.
    const scheduler_regressions = [_]struct { name: []const u8, source: []const u8 }{
        .{ .name = "call", .source = "engine/cpp/tests/component_job_scheduler_call_test.cpp" },
        .{ .name = "await", .source = "engine/cpp/tests/component_job_scheduler_await_test.cpp" },
        .{ .name = "spawn", .source = "engine/cpp/tests/component_job_scheduler_spawn_test.cpp" },
        .{ .name = "environment", .source = "engine/cpp/tests/component_job_environment_test.cpp" },
        .{ .name = "native-operations", .source = "engine/cpp/tests/component_native_operations_test.cpp" },
    };
    for (scheduler_regressions) |regression| {
        const executable = b.addExecutable(.{
            .name = b.fmt("vj-component-scheduler-{s}-test", .{regression.name}),
            .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
        });
        configureRuntimeSanitizer(executable.root_module, use_asan, use_ubsan, use_tsan);
        configureMacOsSdkInputs(b, target.result, executable);
        executable.root_module.addCSourceFile(.{ .file = b.path(regression.source), .flags = cpp_flags });
        executable.root_module.addCSourceFiles(.{ .files = &.{
            "engine/cpp/src/value_store.cpp",
            "engine/cpp/src/string_unicode.cpp",
            "src/semantic/type.cpp",
            "src/semantic/type_impl_interop.cpp",
            "src/utils/arena.cpp",
            "src/utils/arena_interop.cpp",
            "src/runtime/startup_trace.cpp",
        }, .flags = cpp_flags });
        if (scheduler_direct_owner) |direct_owner| {
            executable.step.dependOn(direct_owner.step);
            executable.root_module.addObjectFile(direct_owner.owner_archive);
            executable.root_module.addObjectFile(direct_owner.assembler_archive);
            executable.root_module.addObjectFile(direct_owner.component_archive);
            executable.root_module.addIncludePath(b.path("third_party/vendor/asmjit"));
            executable.root_module.addCMacro("VJ_CPP_COMPONENT_BASELINE", "1");
            executable.root_module.addCSourceFile(.{
                .file = b.path("engine/cpp/src/component_baseline_code.cpp"),
                .flags = cpp_flags,
            });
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
        const run = b.addRunArtifact(executable);
        component_scheduler_test_step.dependOn(&run.step);
    }

    // Exercise the public component product session itself. This is the
    // product-facing cutover gate; scheduler-only coverage must not be able
    // to pass while session ownership, HTTP coordination, or result
    // publication is broken.
    const component_product_test = b.addExecutable(.{
        .name = "vj-component-product-test",
        .root_module = b.createModule(.{ .target = target, .optimize = optimize }),
    });
    configureRuntimeSanitizer(component_product_test.root_module, use_asan, use_ubsan, use_tsan);
    configureMacOsSdkInputs(b, target.result, component_product_test);
    component_product_test.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/tests/component_product_session_test.cpp"),
        .flags = cpp_http_flags,
    });
    const component_product_baseline = target.result.os.tag == .macos and target.result.cpu.arch == .aarch64;
    if (component_product_baseline) {
        const direct_sanitizers = if (use_tsan) "thread" else if (use_asan and use_ubsan) "address,undefined" else if (use_asan) "address" else if (use_ubsan) "undefined" else "";
        const direct_owner = platform.buildCppDirectCodeOwner(b, target.result, optimize, direct_sanitizers);
        component_product_test.step.dependOn(direct_owner.step);
        component_product_test.root_module.addObjectFile(direct_owner.owner_archive);
        component_product_test.root_module.addObjectFile(direct_owner.assembler_archive);
        component_product_test.root_module.addObjectFile(direct_owner.component_archive);
        component_product_test.root_module.addIncludePath(b.path("third_party/vendor/asmjit"));
        component_product_test.root_module.addCMacro("VJ_CPP_COMPONENT_BASELINE", "1");
        component_product_test.root_module.addCSourceFile(.{
            .file = b.path("engine/cpp/src/component_baseline_code.cpp"),
            .flags = cpp_http_flags,
        });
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
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = cpp_http_flags });
    addCheckedHostLibraries(b, component_product_test, target.result, cpp_flags, c_flags, use_libsodium, net_backend_lib, vj_libuv_lib);
    const run_component_product_test = b.addRunArtifact(component_product_test);
    const component_product_test_step = b.step("test-component-product", "Run the maintained component product session regression suite");
    component_product_test_step.dependOn(&run_component_product_test.step);

    return .{ .exe = exe, .vj_core = vj_core, .component_scheduler_test_step = component_scheduler_test_step, .component_gc_test_step = component_gc_test_step, .component_product_test_step = component_product_test_step };
}
