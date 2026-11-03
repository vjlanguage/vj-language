const std = @import("std");
const native_compile = @import("native_compile.zig");

// A configured C/C++ executable has one source/dependency recipe. Mach-O final
// compilation and linking belong to the native SDK toolchain, with per-TU depfiles.
pub const Executable = struct {
    output: std.Build.LazyPath,
    step: *std.Build.Step,
    artifact: ?*std.Build.Step.Compile = null,

    pub fn run(self: Executable, b: *std.Build) *std.Build.Step.Run {
        if (self.artifact) |artifact| return b.addRunArtifact(artifact);
        const command = std.Build.Step.Run.create(b, "run qualified host executable");
        command.addFileArg(self.output);
        return command;
    }
};

fn nativeTool(b: *std.Build, name: []const u8) []const u8 {
    const result = std.process.run(b.allocator, b.graph.io, .{
        .argv = &.{ "/usr/bin/xcrun", "--sdk", "macosx", "--find", name },
    }) catch @panic("unable to resolve the native SDK tool");
    defer b.allocator.free(result.stdout);
    defer b.allocator.free(result.stderr);
    if (switch (result.term) {
        .exited => |code| code != 0,
        else => true,
    }) {
        std.debug.print("native SDK tool {s}: {s}\n", .{ name, result.stderr });
        @panic("native SDK tool resolution failed");
    }
    const path = std.mem.trim(u8, result.stdout, " \t\r\n");
    if (!std.fs.path.isAbsolute(path)) @panic("native SDK tool requires an absolute path");
    return b.allocator.dupe(u8, path) catch @panic("native SDK tool allocation failed");
}

pub const Toolchain = native_compile.Toolchain;

pub fn resolve(b: *std.Build, sdk_root: ?[]const u8, archiver_path: ?[]const u8) Toolchain {
    const sdk = sdk_root orelse @panic("native macOS host linking requires an explicit SDK");
    const archiver = archiver_path orelse @panic("native macOS host linking requires LLVM llvm-libtool-darwin");
    if (!std.fs.path.isAbsolute(archiver)) @panic("host archiver requires an absolute path");
    const result = std.process.run(b.allocator, b.graph.io, .{
        .argv = &.{ "python3", "scripts/build/tooling/macos_sdk_identity.py", sdk },
    }) catch @panic("unable to authenticate native SDK inputs");
    defer b.allocator.free(result.stdout);
    defer b.allocator.free(result.stderr);
    if (switch (result.term) {
        .exited => |code| code != 0,
        else => true,
    }) {
        std.debug.print("native SDK identity: {s}\n", .{result.stderr});
        @panic("native SDK identity acquisition failed");
    }
    const compiler = nativeTool(b, "clang");
    const resource = std.process.run(b.allocator, b.graph.io, .{
        .argv = &.{ compiler, "--no-default-config", "-print-resource-dir" },
    }) catch @panic("native compiler resource directory acquisition failed");
    defer b.allocator.free(resource.stdout);
    defer b.allocator.free(resource.stderr);
    if (switch (resource.term) {
        .exited => |code| code != 0,
        else => true,
    }) @panic("native compiler resource directory acquisition failed");
    const resource_dir = std.mem.trim(u8, resource.stdout, " \t\r\n");
    if (!std.fs.path.isAbsolute(resource_dir)) @panic("native compiler resource directory must be absolute");
    const files = b.addWriteFiles();
    return .{ .sdk = sdk, .compiler = compiler, .resource_include = b.fmt("{s}/include", .{resource_dir}), .toolchain_include = b.pathResolve(&.{ std.fs.path.dirname(compiler).?, "../include" }), .driver = nativeTool(b, "clang++"), .linker = nativeTool(b, "ld"), .archiver = archiver, .sdk_identity = files.add("host-sdk-identity.json", result.stdout), .state = native_compile.State.create(b) };
}

fn nativeArchive(b: *std.Build, configured: *std.Build.Step.Compile, input: std.Build.LazyPath, archiver: []const u8) std.Build.LazyPath {
    const command = b.addSystemCommand(&.{ archiver, "-static", "-o" });
    command.addFileInput(.{ .cwd_relative = archiver });
    const output = command.addOutputFileArg("libhost-input.a");
    command.addFileArg(input);
    native_compile.orderGeneratedInputs(configured, &command.step);
    return output;
}

const Inputs = struct {
    b: *std.Build,
    command: *std.Build.Step.Run,
    seen: std.AutoHashMap(*std.Build.Module, void),
    tools: Toolchain,
    sanitizers: []const u8,
    undefined_runtime: bool = false,

    fn append(self: *Inputs, configured: *std.Build.Step.Compile) void {
        const module = configured.root_module;
        const entry = self.seen.getOrPut(module) catch @panic("host link dependency allocation failed");
        if (entry.found_existing) return;
        native_compile.orderGeneratedInputs(configured, &self.command.step);
        if (!self.undefined_runtime and native_compile.sanitizerMode(module) == .full) {
            self.command.addArg("-fsanitize=undefined");
            self.undefined_runtime = true;
        }
        for (module.include_dirs.items) |directory| switch (directory) {
            .framework_path, .framework_path_system => |path| self.command.addPrefixedDirectoryArg("-F", path),
            else => {},
        };
        for (module.lib_paths.items) |path| self.command.addPrefixedDirectoryArg("-L", path);
        for (module.rpaths.items) |path| {
            self.command.addArg("-Xlinker");
            self.command.addArg("-rpath");
            self.command.addArg("-Xlinker");
            switch (path) {
                .lazy_path => |lazy| self.command.addDirectoryArg(lazy),
                .special => |special| self.command.addArg(special),
            }
        }
        var frameworks = module.frameworks.iterator();
        while (frameworks.next()) |framework| {
            if (framework.value_ptr.needed) {
                if (framework.value_ptr.weak) @panic("needed weak frameworks require explicit host link policy");
                self.command.addArgs(&.{ "-Xlinker", "-needed_framework", "-Xlinker", framework.key_ptr.* });
            } else {
                self.command.addArg(if (framework.value_ptr.weak) "-weak_framework" else "-framework");
                self.command.addArg(framework.key_ptr.*);
            }
        }
        for (module.link_objects.items) |object| switch (object) {
            .static_path => |path| {
                const suffix = std.fs.path.extension(path.getDisplayName());
                self.command.addFileArg(if (std.mem.eql(u8, suffix, ".a")) nativeArchive(self.b, configured, path, self.tools.archiver) else path);
            },
            .other_step => |library| {
                if (library.kind != .lib and library.kind != .obj)
                    @panic("host link dependency must be a library or object");
                if (library.kind != .lib or library.linkage != .static)
                    @panic("native source dependencies must retain static library boundaries");
                self.command.addFileArg(native_compile.archive(self.b, library, self.tools, self.sanitizers).output);
                self.append(library);
            },
            .system_lib => |library| {
                if (library.use_pkg_config == .force)
                    @panic("native host link requires explicit package library inputs");
                if (library.needed) {
                    if (library.weak) @panic("needed weak libraries require explicit host link policy");
                    self.command.addArgs(&.{ "-Xlinker", self.b.fmt("-needed-l{s}", .{library.name}) });
                } else if (library.weak) {
                    self.command.addArg("-Xlinker");
                    self.command.addArg(self.b.fmt("-weak-l{s}", .{library.name}));
                } else self.command.addArg(self.b.fmt("-l{s}", .{library.name}));
            },
            .c_source_file, .c_source_files, .assembly_file => {},
            .win32_resource_file => @panic("Windows resources cannot enter a Mach-O host link"),
        };
    }
};

pub fn finish(b: *std.Build, configured: *std.Build.Step.Compile, toolchain: ?Toolchain, sanitizers: []const u8) Executable {
    const target = configured.root_module.resolved_target.?.result;
    // Bind the project C++ header graph before either linker owner snapshots
    // its archive inputs.  The macOS custom linker and the Zig Linux linker
    // must invalidate the executable when a reachable project header changes;
    // otherwise a header-only runtime fix can pass rebuilt tests while the
    // installed CLI remains an older producer.
    @import("cpp_header_inputs.zig").bind(b, configured);
    if (target.os.tag != .macos) {
        return .{ .output = configured.getEmittedBin(), .step = &configured.step, .artifact = configured };
    }
    if (configured.root_module.root_source_file != null)
        @panic("native host executable requires a C/C++ source recipe");
    const tools = toolchain orelse @panic("native macOS host linking requires a qualified toolchain");
    const sdk = tools.sdk;
    const archive = native_compile.archive(b, configured, tools, sanitizers);
    const driver = tools.driver;
    const linker = tools.linker;
    const command = b.addSystemCommand(&.{ driver, "-isysroot", sdk, "-stdlib=libc++" });
    native_compile.targetFlags(b, command, target);
    command.addArg(b.fmt("-fuse-ld={s}", .{linker}));
    // Release artifacts must not retain debug/local symbol names from Zig's
    // content-addressed cache. Those names contain per-build object paths,
    // so leaving them in the Mach-O string table makes otherwise equivalent
    // rebuilds acquire a different producer SHA. Public symbols and runtime
    // behavior are unchanged; Debug keeps symbols for diagnostics.
    switch (configured.root_module.optimize orelse .Debug) {
        .ReleaseFast, .ReleaseSafe, .ReleaseSmall => command.addArgs(&.{ "-Xlinker", "-S", "-Xlinker", "-x" }),
        .Debug => {},
    }
    command.addFileInput(.{ .cwd_relative = driver });
    command.addFileInput(.{ .cwd_relative = linker });
    command.addFileInput(tools.sdk_identity);
    if (sanitizers.len != 0) command.addArg(b.fmt("-fsanitize={s}", .{sanitizers}));
    command.addArg("-Xlinker");
    command.addArg("-force_load");
    command.addArg("-Xlinker");
    command.addFileArg(archive.output);
    var inputs = Inputs{ .b = b, .command = command, .seen = std.AutoHashMap(*std.Build.Module, void).init(b.allocator), .tools = tools, .sanitizers = sanitizers };
    inputs.append(configured);
    command.addArg("-o");
    const output = command.addOutputFileArg(configured.name);
    return .{ .output = output, .step = &command.step };
}
