const std = @import("std");
const release = @import("release.zig");
const context = @import("context.zig");

// Construct the production release graph without executing child builds.
// Invoke with `zig build --build-file build/release_selection_test.zig check`.
pub fn build(b: *std.Build) void {
    const target = b.standardTargetOptions(.{});
    var base: context.BuildContext = undefined;
    // addSteps' outer graph reads only these fields. Keep unrelated compiler
    // providers out of this graph inspection; no product is built by this test.
    base.build = b;
    base.target = target;
    base.release_subpath = null;
    release.addSteps(&.{ .base = &base });

    const targets = [_]release.CrossTarget{
        .{ .name = "linux-x86_64", .triple = "x86_64-linux-gnu.2.35", .arch = .x86_64, .os = .linux, .candidate = true },
        .{ .name = "linux-aarch64", .triple = "aarch64-linux-gnu.2.35", .arch = .aarch64, .os = .linux, .candidate = true },
        .{ .name = "linux-musl-x86_64", .triple = "x86_64-linux-musl", .arch = .x86_64, .os = .linux, .candidate = true },
        .{ .name = "linux-musl-aarch64", .triple = "aarch64-linux-musl", .arch = .aarch64, .os = .linux, .candidate = true },
        .{ .name = "macos-x86_64", .triple = "x86_64-macos.10.15.0", .arch = .x86_64, .os = .macos, .candidate = false },
        .{ .name = "macos-aarch64", .triple = "aarch64-macos.11.0.0", .arch = .aarch64, .os = .macos, .candidate = true },
    };
    const all = b.top_level_steps.get("release-all").?.step;
    const candidate = b.top_level_steps.get("candidate-release-matrix").?.step;
    if (all.dependencies.items.len != targets.len) @panic("incomplete release matrix");
    var candidate_count: usize = 0;
    for (targets) |ct| {
        const top = b.top_level_steps.get(b.fmt("release-{s}", .{ct.name})).?.step;
        if (top.dependencies.items.len != 1) @panic("unexpected release dependencies");
        const child = top.dependencies.items[0].cast(std.Build.Step.Run) orelse
            @panic("release does not invoke its nested build");
        requireExactlyOne(child, b.fmt("-Drelease_subpath={s}", .{ct.name}));
        requireExactlyOne(child, b.graph.zig_exe);
        requireExactlyOne(child, "build");
        requireExactlyOne(child, "-Doptimize=ReleaseFast");
        requireExactlyOne(child, "install-vj-release");
        var linked = false;
        for (all.dependencies.items) |dependency| {
            if (dependency == &child.step) linked = true;
        }
        if (!linked) @panic("release-all dropped target");
        requireExactlyOne(child, b.fmt("-Dtarget={s}", .{ct.triple}));
        // The exact Zig-generated argv also contains toolchain-owned arguments
        // that vary across Zig releases. Required product-owned arguments above
        // are the stable contract; retired strategy selectors must not return.
        const enabled = ct.candidate;
        var candidate_linked = false;
        for (candidate.dependencies.items) |dependency| {
            if (dependency == &child.step) candidate_linked = true;
        }
        if (candidate_linked != enabled) @panic("incorrect candidate release selection");
        if (enabled) candidate_count += 1;
    }
    if (candidate.dependencies.items.len != candidate_count) @panic("unexpected candidate dependencies");
    _ = b.step("check", "Inspect release strategy propagation without building products");
}

fn requireExactlyOne(child: *std.Build.Step.Run, expected: []const u8) void {
    var count: usize = 0;
    for (child.argv.items) |argument| {
        switch (argument) {
            .bytes => |bytes| {
                if (std.mem.eql(u8, bytes, expected)) count += 1;
            },
            else => @panic("unexpected nonliteral release argument"),
        }
    }
    if (count != 1) std.debug.panic("expected one release argument: {s}", .{expected});
}
