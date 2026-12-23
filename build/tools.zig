const std = @import("std");
const compiler_core = @import("compiler_core.zig");
const build_context = @import("context.zig");

fn configureMacOsSdkInputs(
    b: *std.Build,
    target: std.Target,
    artifact: *std.Build.Step.Compile,
) void {
    if (target.os.tag != .macos) return;
    const result = std.process.run(b.allocator, b.graph.io, .{
        .argv = &.{ "/usr/bin/xcrun", "--sdk", "macosx", "--show-sdk-path" },
    }) catch return;
    defer b.allocator.free(result.stderr);
    if (switch (result.term) {
        .exited => |code| code != 0,
        else => true,
    }) {
        b.allocator.free(result.stdout);
        return;
    }
    const sdk_root = std.mem.trim(u8, result.stdout, " \t\r\n");
    if (sdk_root.len == 0) {
        b.allocator.free(result.stdout);
        return;
    }
    const framework_dir = b.fmt("{s}/System/Library/Frameworks", .{sdk_root});
    artifact.root_module.addSystemFrameworkPath(.{ .cwd_relative = framework_dir });
    artifact.root_module.addFrameworkPath(.{ .cwd_relative = framework_dir });
    b.allocator.free(result.stdout);
}

pub const Context = struct {
    base: *const build_context.BuildContext,
    vj_core: *std.Build.Step.Compile,
};

pub const Options = struct {
    name: []const u8,
    source_path: []const u8,
    extra_sources: []const []const u8 = &.{},
    extra_include_paths: []const []const u8 = &.{},
    add_revision_macro: bool = false,
    add_docgen_sources: bool = false,
    add_yyjson_source: bool = false,
};

pub const Artifact = struct {
    executable: *std.Build.Step.Compile,
    install: *std.Build.Step.InstallArtifact,
};

pub fn addCoreTool(context: *const Context, options: Options) Artifact {
    const b = context.base.build;
    const executable = b.addExecutable(.{
        .name = options.name,
        .root_module = b.createModule(.{
            .target = context.base.target,
            .optimize = context.base.optimize,
        }),
    });

    executable.root_module.addCSourceFile(.{
        .file = b.path(options.source_path),
        .flags = context.base.cpp_flags,
    });
    for (options.extra_sources) |source_path| {
        executable.root_module.addCSourceFile(.{
            .file = b.path(source_path),
            .flags = context.base.cpp_flags,
        });
    }
    executable.root_module.addIncludePath(b.path("include"));
    executable.root_module.addIncludePath(b.path("src"));
    configureMacOsSdkInputs(b, context.base.target.result, executable);
    for (options.extra_include_paths) |include_path| {
        executable.root_module.addIncludePath(b.path(include_path));
    }
    if (options.add_docgen_sources) {
        compiler_core.addCompilerCoreDocgen(b, executable, context.base.cpp_flags, false);
    }
    if (options.add_yyjson_source) {
        executable.root_module.addCSourceFile(.{
            .file = b.path("src/vendor/yyjson/src/yyjson.c"),
            .flags = context.base.c_flags,
        });
    }
    compiler_core.linkInstalledVjCore(executable, context.vj_core);
    executable.root_module.link_libc = true;
    executable.root_module.linkSystemLibrary("c++", .{});
    if (context.base.target.result.os.tag == .windows) {
        executable.root_module.addCMacro("VJ_USE_DLL", "1");
    }
    if (context.base.llvm_available) {
        executable.root_module.addCMacro("VJ_HAS_LLVM", "1");
    } else {
        executable.root_module.addCMacro("VJ_HAS_LLVM", "0");
    }
    if (options.add_revision_macro) {
        executable.root_module.addCMacro(
            "VJ_BUILD_REVISION",
            b.fmt("\"{s}\"", .{context.base.build_revision}),
        );
    }
    if (context.base.target.result.os.tag != .windows) {
        const release_rpath = if (context.base.target.result.os.tag == .macos)
            "@loader_path/../lib"
        else
            "$ORIGIN/../lib";
        executable.root_module.addRPathSpecial(release_rpath);
    }

    return .{ .executable = executable, .install = b.addInstallArtifact(executable, .{}) };
}

pub fn addLanguageServer(context: *const Context) Artifact {
    const tool = addCoreTool(context, .{
        .name = "vjls",
        .source_path = context.base.tool_entrypoints.language_server,
        .extra_sources = &.{
            "src/format/formatter.cpp",
            "src/workflow/compiler/workflow_compiler.cpp",
            "src/workflow/ir/workflow_ir.cpp",
        },
        .extra_include_paths = &.{"src/vendor/yyjson/src"},
        .add_revision_macro = true,
        .add_yyjson_source = true,
    });
    const base = context.base;
    compiler_core.linkThirdPartyCrypto(base.build, tool.executable, base.target.result, base.cpp_flags, base.use_libsodium, .{
        .skip_crypto_c = true,
        .skip_project_crypto_cpp = true,
        .skip_modern_uuid = true,
        .skip_mbedtls = true,
    });
    return tool;
}

pub fn addDocumentationGenerator(context: *const Context) Artifact {
    return addCoreTool(context, .{
        .name = "vjdoc",
        .source_path = context.base.tool_entrypoints.docgen,
        .add_docgen_sources = true,
    });
}

fn addToolStep(b: *std.Build, name: []const u8, description: []const u8, tool: Artifact) void {
    const step = b.step(name, description);
    if (b.args) |args| {
        const run = b.addRunArtifact(tool.executable);
        run.addArgs(args);
        run.step.dependOn(&tool.install.step);
        step.dependOn(&run.step);
    } else {
        step.dependOn(&tool.install.step);
    }
}

pub const Auxiliary = struct {
    vjls: *std.Build.Step.InstallArtifact,
    vjpm: *std.Build.Step.InstallArtifact,
    vjfmt: *std.Build.Step.InstallArtifact,
};

fn addPackageTool(base: *const build_context.BuildContext, name: []const u8, source: []const u8) Artifact {
    const b = base.build;
    const executable = b.addExecutable(.{
        .name = name,
        .root_module = b.createModule(.{ .target = base.target, .optimize = base.optimize }),
    });
    executable.root_module.addCSourceFiles(.{
        .files = &.{ source, "src/package/package.cpp", "src/package/registry_https.cpp", "src/module/package_manifest.cpp", "src/module/package_resolver.cpp", "engine/cpp/src/native_https.cpp" },
        .flags = base.cpp_flags,
    });
    executable.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    executable.root_module.addCSourceFiles(.{
        .files = &.{ "third_party/vendor/zlib/adler32.c", "third_party/vendor/zlib/crc32.c",
            "third_party/vendor/zlib/inffast.c", "third_party/vendor/zlib/inflate.c",
            "third_party/vendor/zlib/inftrees.c", "third_party/vendor/zlib/zutil.c" },
        .flags = base.c_flags,
    });
    executable.root_module.linkSystemLibrary("c++", .{});
    executable.root_module.link_libc = true;
    executable.root_module.addIncludePath(b.path("include"));
    executable.root_module.addIncludePath(b.path("engine/cpp/include"));
    executable.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    executable.root_module.addIncludePath(b.path("third_party/vendor/zlib"));
    const release_target = switch (base.target.result.os.tag) {
        .macos => switch (base.target.result.cpu.arch) {
            .aarch64 => "macos-aarch64",
            .x86_64 => "macos-x86_64",
            else => "",
        },
        .linux => switch (base.target.result.cpu.arch) {
            .aarch64 => if (base.target.result.abi == .musl) "linux-musl-aarch64" else "linux-aarch64",
            .x86_64 => if (base.target.result.abi == .musl) "linux-musl-x86_64" else "linux-x86_64",
            else => "",
        },
        else => "",
    };
    if (release_target.len != 0) {
        executable.root_module.addCMacro("VJPM_REGISTRY_TARGET", b.fmt("\"{s}\"", .{release_target}));
    }
    compiler_core.addCompilerCoreUtils(b, executable, base.c_flags, base.cpp_flags, false, false, false);
    compiler_core.addCompilerCorePlatform(b, executable, base.cpp_flags);
    return .{ .executable = executable, .install = b.addInstallArtifact(executable, .{}) };
}

pub fn addAuxiliarySteps(context: *const Context) Auxiliary {
    const base = context.base;
    const b = base.build;
    const vjpm = addPackageTool(base, "vjpm", base.tool_entrypoints.package_manager);
    addToolStep(b, "vjpm", "Build the VJ package manager", vjpm);
    const package_tests = addPackageTool(base, "test-vjpm", "tests/package/test_vjpm.cpp");
    const run_package_tests = b.addRunArtifact(package_tests.executable);
    run_package_tests.setEnvironmentVariable("VJ_ARTIFACT_ROOT", b.install_prefix);
    run_package_tests.step.dependOn(&vjpm.install.step);
    b.step("test-vjpm", "Run the VJ package manager tests").dependOn(&run_package_tests.step);

    const vjfmt = addCoreTool(context, .{
        .name = "vjfmt",
        .source_path = base.tool_entrypoints.formatter,
        .extra_sources = &.{"src/format/formatter.cpp"},
    });
    addToolStep(b, "vjfmt", "Build the VJ formatter", vjfmt);
    const vj_ast = addCoreTool(context, .{
        .name = "vj-ast",
        .source_path = "src/tools/vj_ast.cpp",
        .extra_sources = &.{"src/parser/ast_visualizer.cpp"},
    });
    addToolStep(b, "vj-ast", "Build the parser corpus AST tool", vj_ast);
    const vjls = addLanguageServer(context);
    const vjdoc = addDocumentationGenerator(context);
    addToolStep(b, "vjls", "Build the native VJ language server", vjls);
    addToolStep(b, "vjdoc", "Build the VJ documentation generator", vjdoc);
    const auxiliary = b.step("aux-tools", "Install the developer and maintainer tools");
    for ([_]Artifact{ vjfmt, vjpm, vjls, vjdoc }) |tool| {
        auxiliary.dependOn(&tool.install.step);
    }
    const version_check = b.addSystemCommand(&.{ "python3", "scripts/checks/release/check_release_aux_tool_version_identity.py" });
    version_check.setEnvironmentVariable("VJ_ARTIFACT_ROOT", b.install_prefix);
    version_check.step.dependOn(auxiliary);
    b.step("check-aux-tools", "Check the developer and maintainer tool versions").dependOn(&version_check.step);
    if (base.install_aux_tools and base.release_subpath == null) {
        b.getInstallStep().dependOn(auxiliary);
    }
    if (base.release_subpath) |sub| {
        const release_vjpm = b.addInstallFile(
            vjpm.executable.getEmittedBin(),
            b.fmt("{s}/bin/vjpm", .{sub}),
        );
        b.getInstallStep().dependOn(&release_vjpm.step);
    }
    return .{ .vjpm = vjpm.install, .vjfmt = vjfmt.install, .vjls = vjls.install };
}
