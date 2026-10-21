const std = @import("std");
const host_link = @import("host_link.zig");

// Correctness fixture: the same compilation owner used by ordinary products.
pub fn add(b: *std.Build, target: std.Build.ResolvedTarget, optimize: std.builtin.OptimizeMode, tools: ?host_link.Toolchain) void {
    const root = b.option([]const u8, "host-compile-probe-root", "Isolated native dependency correctness fixture") orelse return;
    const flag = b.option(u32, "host-compile-probe-flag", "Per-source fixture macro") orelse 7;
    if (!std.fs.path.isAbsolute(root)) @panic("native compile probe requires an absolute isolated directory");
    const source = b.createModule(.{ .target = target, .optimize = optimize });
    source.addIncludePath(.{ .cwd_relative = root });
    source.addIncludePath(.{ .cwd_relative = b.fmt("{s}/first", .{root}) });
    source.addIncludePath(.{ .cwd_relative = b.fmt("{s}/second", .{root}) });
    source.addSystemIncludePath(.{ .cwd_relative = b.fmt("{s}/system", .{root}) });
    source.addCMacro("EXPECTED_NDEBUG", if (optimize == .ReleaseFast or optimize == .ReleaseSmall) "1" else "0");
    const generated = b.addWriteFiles();
    _ = generated.addCopyFile(.{ .cwd_relative = b.fmt("{s}/generated.in", .{root}) }, "generated.hpp");
    source.addIncludePath(generated.getDirectory());
    source.addCSourceFile(.{ .file = .{ .cwd_relative = b.fmt("{s}/main.cpp", .{root}) }, .flags = &.{"-std=c++20"} });
    source.addCSourceFile(.{ .file = .{ .cwd_relative = b.fmt("{s}/body.cpp", .{root}) }, .flags = &.{"-std=c++20"} });
    source.addCSourceFile(.{ .file = .{ .cwd_relative = b.fmt("{s}/cProbe.c", .{root}) }, .flags = &.{ "-std=c11", b.fmt("-DPROBE_SOURCE_MACRO={d}", .{flag}) } });
    const library_module = b.createModule(.{ .target = target, .optimize = optimize });
    library_module.addIncludePath(.{ .cwd_relative = root });
    library_module.addCMacro("PROBE_LIBRARY_MACRO", "9");
    library_module.addCSourceFiles(.{ .root = .{ .cwd_relative = root }, .files = &.{"library.cpp"}, .flags = &.{"-std=c++20"} });
    const library = b.addLibrary(.{ .name = "host-compile-probe-library", .linkage = .static, .root_module = library_module });
    source.linkLibrary(library);
    const executable = b.addExecutable(.{ .name = "host-compile-probe", .root_module = source });
    const product = host_link.finish(b, executable, tools, "");
    const copy = b.addSystemCommand(&.{"/bin/cp"});
    copy.addFileArg(product.output);
    copy.addArg(b.fmt("{s}/../probe", .{root}));
    copy.has_side_effects = true;
    const step = b.step("test-host-compile-dependencies", "Build the ordinary-owner native dependency correctness fixture");
    step.dependOn(&copy.step);
}
