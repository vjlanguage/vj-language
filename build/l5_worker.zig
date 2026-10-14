const std = @import("std");

pub const Context = struct {
    build: *std.Build,
    target: std.Build.ResolvedTarget,
    optimize: std.builtin.OptimizeMode,
    cpp_flags: []const []const u8,
    use_asan: bool,
    use_ubsan: bool,
    use_tsan: bool,
};

/// Register the isolated L5 native worker capability.
///
/// This path intentionally does not consume the full runtime/native-link
/// graph, so it remains usable for cross-target sanitizer validation when the
/// release-only dependencies are unavailable for the selected target.
pub fn addSteps(context: *const Context) void {
    const b = context.build;
    const executable = b.addExecutable(.{
        .name = "vj_l5_native_worker",
        .root_module = b.createModule(.{
            .target = context.target,
            .optimize = context.optimize,
        }),
    });
    if (context.use_asan or context.use_ubsan) executable.root_module.sanitize_c = .full;
    if (context.use_tsan) executable.root_module.sanitize_thread = true;
    executable.root_module.addCSourceFile(.{
        .file = b.path("src/runtime/l5_native_worker.cpp"),
        .flags = context.cpp_flags,
    });
    executable.root_module.linkSystemLibrary("c++", .{});
    executable.root_module.link_libc = true;

    const install = b.addInstallArtifact(executable, .{});
    const step = b.step("l5-worker-only", "Build only the isolated L5 native worker");
    step.dependOn(&install.step);
    b.getInstallStep().dependOn(&install.step);
}
