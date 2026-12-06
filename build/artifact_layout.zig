const std = @import("std");

/// Maps every supported target to the only namespace in which target-native
/// dependency artifacts may be read or written. Callers must fail closed for
/// targets without a mapping; they must never substitute a source-tree or
/// shared output path.
pub fn targetName(target: std.Target) []const u8 {
    return switch (target.os.tag) {
        .macos => switch (target.cpu.arch) {
            .aarch64 => "macos-aarch64",
            .x86_64 => "macos-x86_64",
            else => @panic("target has no isolated vendor namespace"),
        },
        .linux => switch (target.cpu.arch) {
            .x86_64 => switch (target.abi) {
                .gnu => "linux-x86_64",
                .musl => "linux-musl-x86_64",
                else => @panic("target has no isolated vendor namespace"),
            },
            .aarch64 => switch (target.abi) {
                .gnu => "linux-aarch64",
                .musl => "linux-musl-aarch64",
                else => @panic("target has no isolated vendor namespace"),
            },
            else => @panic("target has no isolated vendor namespace"),
        },
        .windows => switch (target.cpu.arch) {
            .x86_64 => "windows-x86_64",
            else => @panic("target has no isolated vendor namespace"),
        },
        else => @panic("target has no isolated vendor namespace"),
    };
}

/// Keeps installed build products in a target/configuration-owned prefix.
///
/// `zig-out` is a human-facing root only. It is never a product directory:
/// two builds with different target triples or link/codegen modes must not
/// publish files into the same `bin/` or `lib/` directory.
pub fn isolateDefaultPrefix(
    b: *std.Build,
    target: std.Build.ResolvedTarget,
    optimize: std.builtin.OptimizeMode,
    llvm_available: bool,
    use_asan: bool,
    use_ubsan: bool,
    use_tsan: bool,
    profile: []const u8,
    option_fingerprint: []const u8,
) void {
    // A system DESTDIR is not a build-artifact namespace and cannot be made
    // safe by this layout helper. Force callers to stage through an explicit
    // repository/local prefix instead of allowing a shared system directory.
    if (b.dest_dir != null) {
        @panic("system DESTDIR installs are not supported; use an isolated --prefix");
    }

    const triple = target.result.zigTriple(b.allocator) catch
        @panic("unable to resolve target triple for artifact layout");
    const codegen = if (llvm_available) "llvm" else "no-llvm";
    const linkage = if (target.result.os.tag == .linux and target.result.abi == .musl)
        "dynamic"
    else
        "static";
    const sanitizer = if (use_asan) "asan" else if (use_ubsan) "ubsan" else if (use_tsan) "tsan" else "none";
    const variant = b.fmt("{s}-{s}-{s}-{s}-{s}-{s}-{s}", .{
        @tagName(optimize),
        codegen,
        linkage,
        sanitizer,
        @tagName(target.result.os.tag),
        profile,
        option_fingerprint,
    });
    const isolated_prefix = b.pathJoin(&.{
        b.install_prefix,
        "targets",
        triple,
        variant,
    });
    b.resolveInstallPrefix(isolated_prefix, .{});
    assertCanonicalPrefix(b.install_prefix, triple, variant);
    std.debug.print("Artifact root: {s}\n", .{b.install_prefix});
}

/// Keep the namespace invariant at graph-construction time. A caller cannot
/// replace it with a shared product directory below `zig-out`.
pub fn assertCanonicalPrefix(
    prefix: []const u8,
    triple: []const u8,
    variant: []const u8,
) void {
    if (std.mem.indexOf(u8, prefix, "targets") == null or
        std.mem.indexOf(u8, prefix, triple) == null or
        std.mem.indexOf(u8, prefix, variant) == null)
    {
        @panic("artifact prefix must be target/configuration-owned");
    }
    if (std.mem.endsWith(u8, prefix, "/bin") or
        std.mem.endsWith(u8, prefix, "/lib") or
        std.mem.endsWith(u8, prefix, "/targets"))
    {
        @panic("artifact prefix cannot be a shared product directory");
    }
}

/// Returns a dependency-owned namespace below the current product namespace.
/// Nested builds must receive this prefix explicitly; a dependency's own
/// source-tree `zig-out` is never a valid input to the parent build.
pub fn dependencyPrefix(b: *std.Build, dependency: []const u8) []const u8 {
    return b.pathJoin(&.{ b.install_prefix, "deps", dependency });
}

pub fn dependencyPath(
    b: *std.Build,
    dependency: []const u8,
    relative_path: []const u8,
) []const u8 {
    return b.pathJoin(&.{ dependencyPrefix(b, dependency), relative_path });
}
