const std = @import("std");
const build_context = @import("context.zig");
const artifact_layout = @import("artifact_layout.zig");

pub const CrossTarget = struct {
    name: []const u8,
    triple: []const u8,
    arch: std.Target.Cpu.Arch,
    os: std.Target.Os.Tag,
    candidate: bool,
};

pub const Context = struct {
    base: *const build_context.BuildContext,
};

pub fn addSteps(context: *const Context) void {
    const b = context.base.build;
    const cross_targets = [_]CrossTarget{
        // Pin glibc to the published baseline in
        // scripts/build/tooling/release_linux_glibc_baseline.sh.
        .{ .name = "linux-x86_64", .triple = "x86_64-linux-gnu.2.35", .arch = .x86_64, .os = .linux, .candidate = true },
        .{ .name = "linux-aarch64", .triple = "aarch64-linux-gnu.2.35", .arch = .aarch64, .os = .linux, .candidate = true },
        .{ .name = "linux-musl-x86_64", .triple = "x86_64-linux-musl", .arch = .x86_64, .os = .linux, .candidate = true },
        .{ .name = "linux-musl-aarch64", .triple = "aarch64-linux-musl", .arch = .aarch64, .os = .linux, .candidate = true },
        .{ .name = "macos-x86_64", .triple = "x86_64-macos.10.15.0", .arch = .x86_64, .os = .macos, .candidate = false },
        .{ .name = "macos-aarch64", .triple = "aarch64-macos.11.0.0", .arch = .aarch64, .os = .macos, .candidate = true },
    };

    const release_all_step = b.step(
        "release-all",
        "Build release binaries for all declared supported targets",
    );
    const candidate_release_matrix_step = b.step(
        "candidate-release-matrix",
        "Build release binaries for the current validation-host candidate matrix",
    );

    if (context.base.release_subpath) |_| {
        var vendor_step: ?*std.Build.Step = null;
        // Target-matched Linux vendor archives belong to the nested
        // ReleaseFast artifact namespace. Building them in the outer graph
        // writes them to the outer Debug namespace and makes stage_linker.sh
        // fail to resolve the release inputs.
        if (context.base.target.result.os.tag == .linux) {
            const target_name = artifact_layout.targetName(context.base.target.result);
            const vendor_cmd = b.addSystemCommand(&.{
                "bash",
                "scripts/build/release/build_vendor_archives.sh",
                target_name,
            });
            vendor_cmd.setCwd(b.path("."));
            vendor_cmd.setEnvironmentVariable("VJ_ZIG", b.graph.zig_exe);
            vendor_cmd.setEnvironmentVariable("VJ_ARTIFACT_ROOT", b.install_prefix);
            b.getInstallStep().dependOn(&vendor_cmd.step);
            vendor_step = &vendor_cmd.step;
        }
        // Stage the bundled target-native linker inside the nested release
        // graph, where b.install_prefix is the ReleaseFast namespace.  The
        // outer release-all graph has its own Debug prefix and cannot safely
        // pass that path to stage_linker.sh.
        if (context.base.llvm_bindir != null and
            context.base.target.result.cpu.arch == b.graph.host.result.cpu.arch and
            context.base.target.result.os.tag == b.graph.host.result.os.tag)
        {
            const target_name = artifact_layout.targetName(context.base.target.result);
            const linker_cmd = b.addSystemCommand(&.{
                "bash",
                "scripts/build/release/stage_linker.sh",
                target_name,
            });
            linker_cmd.setCwd(b.path("."));
            linker_cmd.setEnvironmentVariable("VJ_LLVM_BINDIR", b.graph.environ_map.get("VJ_LLD_BINDIR") orelse context.base.llvm_bindir.?);
            linker_cmd.setEnvironmentVariable("VJ_ZIG", b.graph.zig_exe);
            linker_cmd.setEnvironmentVariable("VJ_ARTIFACT_ROOT", b.install_prefix);
            if (vendor_step) |step| linker_cmd.step.dependOn(step);
            b.getInstallStep().dependOn(&linker_cmd.step);
        }
    } else {
        inline for (cross_targets) |ct| {
            const same_host_os_family = context.base.target.result.os.tag == ct.os;
            const candidate_target_enabled = ct.candidate and same_host_os_family and
                !(ct.os == .macos and ct.arch == .x86_64);

            // Release servers use a self-contained application image.  Passing
            // this explicitly is important: without it vj-server links the
            // application runtime dynamically and cold startup pays a second
            // image load plus @rpath resolution.
            const release_cmd = b.addSystemCommand(&.{
                b.graph.zig_exe,
                "build",
                "-Doptimize=ReleaseFast",
            });
            // Keep release ABI and OS version pinned to the declared matrix
            // triple, even when the build host has the same ISA and OS. Letting
            // Zig infer a native target makes glibc/kernel requirements depend
            // on the builder image and changes the artifact identity.
            release_cmd.addArg(b.fmt("-Dtarget={s}", .{ct.triple}));
            release_cmd.addArg(b.fmt("-Drelease_subpath={s}", .{ct.name}));
            if (context.base.strip) |strip|
                release_cmd.addArg(if (strip) "-Dstrip=true" else "-Dstrip=false");
            release_cmd.addArg("install-vj-release");
            release_cmd.setCwd(b.path("."));
            // Nested target builds must not inherit the outer build's Zig
            // caches. The per-release target name includes both ISA and OS;
            // Zig still keys entries within these roots by the full options.
            const local_cache_base = b.graph.environ_map.get("VJ_ZIG_LOCAL_CACHE_BASE_DIR") orelse
                (b.build_root.path orelse ".");
            const global_cache_base = b.graph.environ_map.get("VJ_ZIG_GLOBAL_CACHE_BASE_DIR") orelse
                (b.graph.global_cache_root.path orelse ".");
            const release_local_cache = b.pathJoin(&.{
                local_cache_base, "targets", "release", ct.name,
            });
            const release_global_cache = b.pathJoin(&.{
                global_cache_base, "targets", "release", ct.name,
            });
            release_cmd.setEnvironmentVariable("ZIG_LOCAL_CACHE_DIR", release_local_cache);
            release_cmd.setEnvironmentVariable("ZIG_GLOBAL_CACHE_DIR", release_global_cache);

            const target_step = b.step(
                "release-" ++ ct.name,
                "Build supported release for " ++ ct.name,
            );
            target_step.dependOn(&release_cmd.step);
            release_all_step.dependOn(&release_cmd.step);

            if (candidate_target_enabled) {
                candidate_release_matrix_step.dependOn(&release_cmd.step);
            }
        }
    }
}
