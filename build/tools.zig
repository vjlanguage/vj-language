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
    artifact.root_module.addLibraryPath(.{ .cwd_relative = b.fmt("{s}/usr/lib", .{sdk_root}) });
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
    install_on_default: bool = true,
    add_docgen_sources: bool = false,
    add_arena_sources: bool = false,
    add_bytecode_sources: bool = false,
    add_native_loader_source: bool = false,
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
    if (options.add_arena_sources) {
        // Formatter/LSP code is intentionally standalone. It uses the same
        // arena owner as the compiler, but must declare that ownership on the
        // tool itself instead of relying on incidental symbols from a shared
        // library.
        compiler_core.addCompilerCoreArenaOnly(b, executable, context.base.cpp_flags);
    }
    if (options.add_bytecode_sources) {
        // Standalone compiler tools own bytecode emission and must include the
        // C++20 bytecode container plus serialization facade explicitly. The
        // shared runtime keeps these symbols private to its image.
        compiler_core.addCompilerCoreBytecodeRuntime(
            b,
            executable,
            context.base.cpp_flags,
            true,
            false,
        );
    }
    if (options.add_native_loader_source) {
        // Native compiler APIs are resolved through the optional LLVM backend
        // loader. The loader is deliberately private inside libvj_core, so a
        // standalone compiler must own this entrypoint at its executable
        // boundary.
        executable.root_module.addCSourceFile(.{
            .file = b.path("src/codegen/native_codegen_backend_loader.cpp"),
            .flags = context.base.cpp_flags,
        });
    }
    if (options.add_yyjson_source) {
        executable.root_module.addCSourceFile(.{
            .file = b.path("src/vendor/yyjson/src/yyjson.c"),
            .flags = context.base.c_flags,
        });
    }
    compiler_core.linkInstalledVjCore(
        executable,
        context.vj_core,
        context.base.target.result.os.tag == .windows,
        context.base.target.result.os.tag == .windows and context.base.single_file_native,
    );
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

    const install = if (context.base.release_subpath) |sub| blk: {
        break :blk b.addInstallArtifact(executable, .{
            .dest_dir = .{ .override = .prefix },
            .dest_sub_path = b.fmt("{s}/bin/{s}", .{ sub, options.name }),
        });
    } else b.addInstallArtifact(executable, .{});
    if (options.install_on_default and
        (context.base.install_aux_tools or context.base.release_subpath != null))
    {
        b.getInstallStep().dependOn(&install.step);
    }
    return .{ .executable = executable, .install = install };
}

pub fn addLanguageServer(context: *const Context) Artifact {
    return addCoreTool(context, .{
        .name = "vjls",
        .source_path = "src/lsp/vjls_main.cpp",
        .extra_sources = &.{"src/format/formatter.cpp"},
        .extra_include_paths = &.{"src/vendor/yyjson/src"},
        .add_revision_macro = true,
        .install_on_default = false,
        .add_arena_sources = true,
        .add_yyjson_source = true,
    });
}

pub fn addDocumentationGenerator(context: *const Context) Artifact {
    return addCoreTool(context, .{
        .name = "vjdoc",
        .source_path = "src/docgen/docgen_main.cpp",
        .add_docgen_sources = true,
    });
}
