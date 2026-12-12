const std = @import("std");

pub const Output = struct { output: std.Build.LazyPath, step: *std.Build.Step };
pub const State = struct {
    archives: std.AutoHashMap(*std.Build.Step.Compile, Output),
    namespaces: std.StringHashMap(std.Build.LazyPath),

    pub fn create(b: *std.Build) *State {
        const state = b.allocator.create(State) catch @panic("native compilation state allocation failed");
        state.* = .{ .archives = std.AutoHashMap(*std.Build.Step.Compile, Output).init(b.allocator), .namespaces = std.StringHashMap(std.Build.LazyPath).init(b.allocator) };
        return state;
    }
};
pub const Toolchain = struct {
    sdk: []const u8,
    compiler: []const u8,
    resource_include: []const u8,
    toolchain_include: []const u8,
    driver: []const u8,
    linker: []const u8,
    archiver: []const u8,
    sdk_identity: std.Build.LazyPath,
    state: *State,
};

fn environment(command: *std.Build.Step.Run) void {
    // Compilation decisions belong to the explicit recipe, not ambient CPATH,
    // compiler override variables or an implicit SDK selected by the driver.
    command.clearEnvironment();
    command.setEnvironmentVariable("PATH", "/usr/bin:/bin");
    command.setEnvironmentVariable("LC_ALL", "C");
    command.setEnvironmentVariable("ZERO_AR_DATE", "1");
}

pub fn targetFlags(b: *std.Build, command: *std.Build.Step.Run, target: std.Target) void {
    if (target.os.tag != .macos) @panic("native SDK compilation requires a macOS target");
    command.addArgs(&.{ "-arch", switch (target.cpu.arch) {
        .aarch64 => "arm64",
        .x86_64 => "x86_64",
        else => @panic("unsupported native SDK architecture"),
    } });
    const minimum = target.os.version_range.semver.min;
    command.addArg(b.fmt("-mmacosx-version-min={d}.{d}.{d}", .{ minimum.major, minimum.minor, minimum.patch }));
}

fn namespace(b: *std.Build, tools: Toolchain, command: *std.Build.Step.Run, directory: std.Build.LazyPath) void {
    // Generated output directories are already content-addressed by their
    // producers. Disk namespaces additionally cover missing header candidates.
    switch (directory) {
        .generated => return,
        else => {},
    }
    const path = directory.getPath3(b, null).toString(b.allocator) catch @panic("include namespace path allocation failed");
    if (tools.state.namespaces.get(path)) |input| {
        command.addFileInput(input);
        return;
    }
    const result = std.process.run(b.allocator, b.graph.io, .{
        .argv = &.{ "python3", b.pathFromRoot("scripts/build/tooling/header_namespace.py"), path },
    }) catch @panic("include namespace acquisition failed");
    defer b.allocator.free(result.stdout);
    defer b.allocator.free(result.stderr);
    if (switch (result.term) {
        .exited => |code| code != 0,
        else => true,
    }) {
        std.debug.print("include namespace {s}: {s}\n", .{ path, result.stderr });
        @panic("include namespace acquisition failed");
    }
    const files = b.addWriteFiles();
    const input = files.add("include-namespace.json", result.stdout);
    tools.state.namespaces.put(b.dupe(path), input) catch @panic("include namespace memo allocation failed");
    command.addFileInput(input);
}

fn boolFlag(command: *std.Build.Step.Run, value: ?bool, yes: []const u8, no: []const u8) void {
    if (value) |enabled| command.addArg(if (enabled) yes else no);
}

pub fn sanitizerMode(module: *std.Build.Module) std.zig.SanitizeC {
    return module.sanitize_c orelse switch (module.optimize orelse .Debug) {
        .Debug => .full,
        .ReleaseSafe => .trap,
        .ReleaseFast, .ReleaseSmall => .off,
    };
}

fn recipeFlags(b: *std.Build, command: *std.Build.Step.Run, module: *std.Build.Module, tools: Toolchain, sanitizers: []const u8) void {
    if (module.root_source_file != null or module.import_table.count() != 0)
        @panic("native compilation requires a C/C++ module without Zig imports");
    if ((module.fuzz orelse false) or (module.valgrind orelse false) or (module.single_threaded orelse false))
        @panic("unsupported native compilation instrumentation/thread recipe");
    if (module.export_symbol_names.len != 0) @panic("unsupported native export recipe");
    const resolved = module.resolved_target orelse @panic("native compilation requires a resolved target");
    if (!resolved.query.cpu_features_add.isEmpty() or !resolved.query.cpu_features_sub.isEmpty())
        @panic("native compilation requires a CPU model without unqualified feature overrides");
    targetFlags(b, command, resolved.result);
    // Resolve native CPU selection into an explicit model in the cache key.
    const cpu = std.mem.replaceOwned(u8, b.allocator, resolved.result.cpu.model.name, "_", "-") catch @panic("CPU name allocation failed");
    command.addArg(b.fmt("{s}{s}", .{ if (resolved.result.cpu.arch == .aarch64) "-mcpu=" else "-march=", cpu }));
    command.addArgs(&.{ "-isysroot", tools.sdk, "--no-default-config" });
    command.addFileInput(.{ .cwd_relative = tools.compiler });
    command.addFileInput(tools.sdk_identity);
    command.addFileInput(b.path("scripts/build/tooling/header_namespace.py"));
    namespace(b, tools, command, .{ .cwd_relative = tools.sdk });
    namespace(b, tools, command, .{ .cwd_relative = tools.resource_include });
    namespace(b, tools, command, .{ .cwd_relative = tools.toolchain_include });
    switch (module.optimize orelse .Debug) {
        .Debug => command.addArgs(&.{ "-O0", "-g" }),
        .ReleaseFast => command.addArgs(&.{ "-O3", "-DNDEBUG" }),
        .ReleaseSafe => command.addArgs(&.{ "-O2", "-D_FORTIFY_SOURCE=2" }),
        .ReleaseSmall => command.addArgs(&.{ "-Oz", "-DNDEBUG" }),
    }
    if (module.strip) |strip| command.addArg(if (strip) "-g0" else "-g");
    boolFlag(command, module.pic, "-fPIC", "-fno-PIC");
    boolFlag(command, module.omit_frame_pointer, "-fomit-frame-pointer", "-fno-omit-frame-pointer");
    boolFlag(command, module.red_zone, "-mred-zone", "-mno-red-zone");
    boolFlag(command, module.stack_protector, "-fstack-protector-strong", "-fno-stack-protector");
    boolFlag(command, module.stack_check, "-fstack-check", "-fno-stack-check");
    boolFlag(command, module.no_builtin, "-fno-builtin", "-fbuiltin");
    if (module.unwind_tables) |unwind| command.addArg(switch (unwind) {
        .none => "-fno-unwind-tables",
        .sync => "-funwind-tables",
        .async => "-fasynchronous-unwind-tables",
    });
    if (module.dwarf_format) |format| command.addArg(switch (format) {
        .@"32" => "-gdwarf32",
        .@"64" => "-gdwarf64",
    });
    if (module.code_model != .default) command.addArg(b.fmt("-mcmodel={s}", .{@tagName(module.code_model)}));
    boolFlag(command, module.sanitize_thread, "-fsanitize=thread", "-fno-sanitize=thread");
    switch (sanitizerMode(module)) {
        .off => command.addArg("-fno-sanitize=undefined"),
        .trap => command.addArgs(&.{ "-fsanitize=undefined", "-fsanitize-trap=undefined" }),
        .full => {
            command.addArg("-fsanitize=undefined");
            if (sanitizers.len != 0) command.addArg(b.fmt("-fsanitize={s}", .{sanitizers}));
            command.addArgs(&.{ "-fno-sanitize=vptr", "-fno-sanitize=function" });
        },
    }
    command.addArgs(module.c_macros.items);
    for (module.include_dirs.items) |directory| {
        const flag: []const u8, const path: std.Build.LazyPath = switch (directory) {
            .path => |p| .{ "-I", p },
            .path_system => |p| .{ "-isystem", p },
            .path_after => |p| .{ "-idirafter", p },
            .framework_path => |p| .{ "-F", p },
            .framework_path_system => |p| .{ "-iframework", p },
            .config_header_step => |header| .{ "-I", header.getOutputDir() },
            .other_step => |library| .{ "-I", library.getEmittedIncludeTree() },
            .embed_path => @panic("unsupported native embed directory"),
        };
        command.addArg(flag);
        command.addDirectoryArg(path);
        namespace(b, tools, command, path);
    }
}

fn language(source: std.Build.Module.CSourceFile) std.Build.Module.CSourceLanguage {
    if (source.language) |selected| return selected;
    const extension = std.fs.path.extension(source.file.getDisplayName());
    if (std.mem.eql(u8, extension, ".c")) return .c;
    if (std.mem.eql(u8, extension, ".m")) return .objective_c;
    if (std.mem.eql(u8, extension, ".mm")) return .objective_cpp;
    if (std.mem.eql(u8, extension, ".S")) return .assembly_with_preprocessor;
    for ([_][]const u8{ ".cpp", ".cc", ".cxx", ".C" }) |cpp|
        if (std.mem.eql(u8, extension, cpp)) return .cpp;
    @panic("native compilation requires a supported explicit source language");
}

fn linkedCompile(module: *std.Build.Module, dependency: *std.Build.Step) bool {
    for (module.link_objects.items) |object| switch (object) {
        .other_step => |library| if (&library.step == dependency) {
            return true;
        },
        else => {},
    };
    return false;
}

pub fn orderGeneratedInputs(configured: *std.Build.Step.Compile, consumer: *std.Build.Step) void {
    // Raw external paths do not carry LazyPath producer edges. Every native
    // consumer must retain the recipe's generated prerequisites, while linked
    // Compile steps remain owned by the replacement native archive boundary.
    for (configured.step.dependencies.items) |dependency|
        if (!linkedCompile(configured.root_module, dependency)) consumer.dependOn(dependency);
}

fn usesLibsodiumHeaders(module: *std.Build.Module) bool {
    for (module.include_dirs.items) |directory| {
        const include_path: std.Build.LazyPath = switch (directory) {
            .path, .path_system, .path_after, .framework_path, .framework_path_system => |path| path,
            .config_header_step => |header| header.getOutputDir(),
            .other_step => |library| library.getEmittedIncludeTree(),
            .embed_path => continue,
        };
        const path = switch (include_path) {
            .cwd_relative => |path| path,
            .src_path => |source| source.sub_path,
            .generated, .dependency => continue,
        };
        if (std.mem.endsWith(u8, path, "/deps/libsodium/include") or
            std.mem.eql(u8, path, "deps/libsodium/include")) return true;
    }
    return false;
}

fn orderLibsodiumHeaderProducer(configured: *std.Build.Step.Compile, consumer: *std.Build.Step) void {
    if (!usesLibsodiumHeaders(configured.root_module)) return;
    for (configured.step.dependencies.items) |dependency| {
        if (std.mem.startsWith(u8, dependency.name, "vj-libsodium-build:"))
            consumer.dependOn(dependency);
    }
}

fn objectFile(b: *std.Build, configured: *std.Build.Step.Compile, source: std.Build.Module.CSourceFile, source_index: usize, tools: Toolchain, sanitizers: []const u8) std.Build.LazyPath {
    const command = b.addSystemCommand(&.{tools.compiler});
    environment(command);
    command.setCwd(b.path("."));
    orderLibsodiumHeaderProducer(configured, &command.step);
    recipeFlags(b, command, configured.root_module, tools, sanitizers);
    switch (source.file) {
        .generated => {},
        else => namespace(b, tools, command, .{ .cwd_relative = std.fs.path.dirname(source.file.getPath2(b, null)) orelse "." }),
    }
    const selected = language(source);
    if (selected == .assembly) @panic("native plain assembly requires a qualified dependency recipe");
    command.addArgs(&.{ "-x", selected.internalIdentifier() });
    if (selected == .cpp or selected == .objective_cpp) command.addArg("-stdlib=libc++");
    // Path-affecting flags must be represented by Module.include_dirs so both
    // positive depfiles and negative lookup namespaces participate in the key.
    for (source.flags) |flag| {
        for ([_][]const u8{ "-I", "-F", "-isystem", "-iquote", "-idirafter", "-iframework", "-isysroot", "--sysroot", "-resource-dir", "--config", "-Xclang", "-Wp,", "@", "-ivfsoverlay", "-iprefix", "-iwithprefix" }) |prefix| {
            if (std.mem.startsWith(u8, flag, prefix)) {
                std.debug.print("unsupported per-source lookup flag {s}; declare lookup paths in the module recipe\n", .{flag});
                @panic("untracked native source lookup recipe");
            }
        }
    }
    command.addArgs(source.flags);
    command.addArgs(&.{ "-MD", "-MF" });
    _ = command.addDepFileOutputArg("dependencies.d");
    command.addArgs(&.{ "-MT", "object.o", "-c" });
    command.addFileArg(source.file);
    command.addArg("-o");
    const display = source.file.getDisplayName();
    const identity = switch (source.file) {
        .generated => |generated| b.fmt("{s}:{s}:{d}:{d}", .{ generated.file.step.name, generated.sub_path, generated.up, source_index }),
        else => display,
    };
    const output = command.addOutputFileArg(b.fmt("{s}-{x}.o", .{ std.fs.path.stem(display), std.hash.Wyhash.hash(0, identity) }));
    return output;
}

pub fn archive(b: *std.Build, configured: *std.Build.Step.Compile, tools: Toolchain, sanitizers: []const u8) Output {
    if (tools.state.archives.get(configured)) |output| return output;
    if (configured.lto != null) @panic("native LTO requires explicit qualification");
    const command = b.addSystemCommand(&.{ tools.archiver, "-static", "-o" });
    environment(command);
    command.addFileInput(.{ .cwd_relative = tools.archiver });
    const output = command.addOutputFileArg(b.fmt("lib{s}-objects.a", .{configured.name}));
    var source_count: usize = 0;
    for (configured.root_module.link_objects.items) |input| switch (input) {
        .c_source_file => |source| {
            command.addFileArg(objectFile(b, configured, source.*, source_count, tools, sanitizers));
            source_count += 1;
        },
        .c_source_files => |sources| {
            for (sources.files) |file| {
                command.addFileArg(objectFile(b, configured, .{ .file = sources.root.path(b, file), .flags = sources.flags, .language = sources.language }, source_count, tools, sanitizers));
                source_count += 1;
            }
        },
        .assembly_file => @panic("native assembly recipe requires an explicit source language"),
        .win32_resource_file => @panic("Windows resources cannot enter native macOS compilation"),
        .static_path, .other_step, .system_lib => {},
    };
    if (source_count == 0) @panic("native source archive requires translation units");
    const result = Output{ .output = output, .step = &command.step };
    tools.state.archives.put(configured, result) catch @panic("native archive memo allocation failed");
    return result;
}
