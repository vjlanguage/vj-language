const std = @import("std");
const build_context = @import("context.zig");
const artifact_layout = @import("artifact_layout.zig");

pub const CrossTarget = struct {
    name: []const u8,
    triple: []const u8,
    arch: std.Target.Cpu.Arch,
    os: std.Target.Os.Tag,
};

pub const Context = struct {
    base: *const build_context.BuildContext,
};

pub fn addSteps(context: *const Context) void {
    const b = context.base.build;
    const cross_targets = [_]CrossTarget{
        .{ .name = "linux-x86_64", .triple = "x86_64-linux-gnu", .arch = .x86_64, .os = .linux },
        .{ .name = "linux-aarch64", .triple = "aarch64-linux-gnu", .arch = .aarch64, .os = .linux },
        .{ .name = "macos-x86_64", .triple = "x86_64-macos.10.15.0", .arch = .x86_64, .os = .macos },
        .{ .name = "macos-aarch64", .triple = "aarch64-macos.11.0.0", .arch = .aarch64, .os = .macos },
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
            linker_cmd.setEnvironmentVariable("VJ_LLVM_BINDIR", context.base.llvm_bindir.?);
            linker_cmd.setEnvironmentVariable("VJ_ZIG", b.graph.zig_exe);
            linker_cmd.setEnvironmentVariable("VJ_ARTIFACT_ROOT", b.install_prefix);
            if (context.base.target.result.os.tag == .linux) {
                const target_name_for_vendor = artifact_layout.targetName(context.base.target.result);
                const vendor_cmd = b.addSystemCommand(&.{
                    "bash",
                    "scripts/build/release/build_vendor_archives.sh",
                    target_name_for_vendor,
                });
                vendor_cmd.setCwd(b.path("."));
                vendor_cmd.setEnvironmentVariable("VJ_ZIG", b.graph.zig_exe);
                vendor_cmd.setEnvironmentVariable("VJ_ARTIFACT_ROOT", b.install_prefix);
                linker_cmd.step.dependOn(&vendor_cmd.step);
            }
            b.getInstallStep().dependOn(&linker_cmd.step);
        }
    } else {
        inline for (cross_targets) |ct| {
            const host_matches = context.base.target.result.cpu.arch == ct.arch and
                context.base.target.result.os.tag == ct.os;
            const same_host_os_family = context.base.target.result.os.tag == ct.os;
            const candidate_target_enabled = same_host_os_family and
                !(ct.os == .macos and ct.arch == .x86_64);

        // Release servers use a self-contained application image.  Passing
        // this explicitly is important: without it vj-server links the
        // application runtime dynamically and cold startup pays a second
        // image load plus @rpath resolution.
        const release_cmd = b.addSystemCommand(&.{
            b.graph.zig_exe,
            "build",
            "-Doptimize=ReleaseFast",
            "-Dsingle_file_native=true",
        });
            release_cmd.addArg(b.fmt("-Drelease_subpath={s}", .{ct.name}));
            if (!host_matches or ct.os == .macos) {
                release_cmd.addArg(b.fmt("-Dtarget={s}", .{ct.triple}));
            }
            release_cmd.addArg("install-vj-release");
            release_cmd.setCwd(b.path("."));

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
