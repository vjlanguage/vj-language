const std = @import("std");
const builtin = @import("builtin");
const build_utils = @import("../build_utils.zig");

pub const LLVMDetection = struct {
    config: ?build_utils.LLVMConfig,
    available: bool,
    include_dir: []const u8,
    lib_dir: []const u8,
    version: []const u8,
    lib_name: []const u8,
    skip_reason: ?[]const u8,
};

pub fn getPlatformLibs(target: std.Target) []const []const u8 {
    return switch (target.os.tag) {
        .windows => &.{ "kernel32", "api-ms-win-core-synch-l1-2-0", "ws2_32", "psapi", "shlwapi", "iphlpapi", "winmm", "dbghelp", "bcrypt", "gdi32", "version" },
        .linux, .macos => &.{ "pthread", "dl", "m" },
        else => &.{ "pthread", "m" },
    };
}

pub fn getCppPlatformFlags(target: std.Target) []const []const u8 {
    const base_flags: []const []const u8 = &.{
        "-std=c++20",
        "-Wall",
        "-Wextra",
        "-Wpedantic",
        "-Wno-nested-anon-types",
        "-Wno-gnu-anonymous-struct",
        "-Wno-gnu-designator",
        "-Wno-gnu-label-as-value",
        "-Wno-deprecated-declarations",
    };
    return switch (target.os.tag) {
        .windows => base_flags ++ &[_][]const u8{ "-D_CRT_SECURE_NO_WARNINGS", "-DWIN32_LEAN_AND_MEAN", "-Wno-unknown-pragmas" },
        .macos => base_flags ++ &[_][]const u8{"-D_DARWIN_C_SOURCE"},
        else => base_flags ++ &[_][]const u8{ "-D_XOPEN_SOURCE=500", "-D_POSIX_C_SOURCE=200809L", "-D_DEFAULT_SOURCE" },
    };
}

fn macOsLlvmLibraryPath(
    allocator: std.mem.Allocator,
    llvm_lib_dir: []const u8,
    llvm_lib_name: []const u8,
) ?[]const u8 {
    return std.fmt.allocPrint(allocator, "{s}/lib{s}.dylib", .{ llvm_lib_dir, llvm_lib_name }) catch null;
}

fn lipoArchName(arch: std.Target.Cpu.Arch) ?[]const u8 {
    return switch (arch) {
        .aarch64 => "arm64",
        .x86_64 => "x86_64",
        else => null,
    };
}

fn macOsLibraryHasTargetSlice(
    allocator: std.mem.Allocator,
    io: std.Io,
    library_path: []const u8,
    arch: std.Target.Cpu.Arch,
) bool {
    const expected_arch = lipoArchName(arch) orelse return false;
    const result = std.process.run(allocator, io, .{
        .argv = &.{ "lipo", "-archs", library_path },
        .expand_arg0 = .expand,
    }) catch return false;
    defer allocator.free(result.stdout);
    defer allocator.free(result.stderr);
    if (switch (result.term) {
        .exited => |code| code != 0,
        else => true,
    }) {
        return false;
    }
    var arch_it = std.mem.tokenizeAny(u8, result.stdout, " \t\r\n");
    while (arch_it.next()) |arch_name| {
        if (std.mem.eql(u8, arch_name, expected_arch)) return true;
    }
    return false;
}

pub fn detectLLVM(
    b: *std.Build,
    target: std.Build.ResolvedTarget,
    enable_llvm: bool,
) LLVMDetection {
    var env_vars = build_utils.readEnvFile(b.allocator, ".env") catch |err| blk: {
        std.debug.print("Warning: Failed to read LLVM environment file: {}\n", .{err});
        break :blk std.StringHashMap([]const u8).init(b.allocator);
    };
    defer {
        var it = env_vars.iterator();
        while (it.next()) |entry| {
            b.allocator.free(entry.key_ptr.*);
            b.allocator.free(entry.value_ptr.*);
        }
        env_vars.deinit();
    }

    const config = if (enable_llvm)
        build_utils.detectLLVMConfig(b.allocator, b.graph.io, &b.graph.environ_map, env_vars) catch |err| blk: {
            std.debug.print("Error detecting LLVM: {}\n", .{err});
            break :blk null;
        }
    else
        null;

    const target_matches_host = target.result.os.tag == builtin.os.tag and
        target.result.cpu.arch == builtin.cpu.arch;
    var available = enable_llvm and config != null and target_matches_host;
    var include_dir: []const u8 = "";
    var lib_dir: []const u8 = "";
    var version: []const u8 = "";
    var lib_name: []const u8 = "LLVM";
    var skip_reason: ?[]const u8 = null;

    if (config) |llvm_config| {
        include_dir = llvm_config.include_dir;
        lib_dir = llvm_config.lib_dir;
        version = llvm_config.version;
        lib_name = llvm_config.llvm_lib_name;

        if (!target_matches_host) {
            skip_reason = "no target-compatible LLVM toolchain configured";
        } else if (target.result.os.tag == .macos) {
            if (macOsLlvmLibraryPath(b.allocator, lib_dir, lib_name)) |library_path| {
                defer b.allocator.free(library_path);
                if (!macOsLibraryHasTargetSlice(b.allocator, b.graph.io, library_path, target.result.cpu.arch)) {
                    available = false;
                    skip_reason = b.fmt("LLVM dylib {s} does not contain target slice for {s}", .{
                        library_path,
                        @tagName(target.result.cpu.arch),
                    });
                }
            } else {
                available = false;
                skip_reason = "failed to derive macOS LLVM dylib path";
            }
        }

        std.debug.print("Found LLVM {s}\n", .{version});
        std.debug.print("  Config: {s}\n", .{llvm_config.llvm_config_path});
        std.debug.print("  Include: {s}\n", .{include_dir});
        std.debug.print("  Library: {s}\n", .{lib_dir});
        std.debug.print("  Link lib: {s}\n", .{lib_name});
        if (!available) std.debug.print("  Skipping LLVM link for current target: {s}\n", .{skip_reason.?});
    } else {
        skip_reason = if (enable_llvm)
            "LLVM configuration was not detected"
        else
            "LLVM backend explicitly disabled (-Dllvm=false)";
        std.debug.print("LLVM native codegen unavailable: {s}\n", .{skip_reason.?});
        std.debug.print("Native emission commands will reject asm, LLVM IR, object, and executable output.\n", .{});
    }

    return .{
        .config = config,
        .available = available,
        .include_dir = include_dir,
        .lib_dir = lib_dir,
        .version = version,
        .lib_name = lib_name,
        .skip_reason = skip_reason,
    };
}

pub fn freeLLVMConfig(allocator: std.mem.Allocator, config: ?build_utils.LLVMConfig) void {
    if (config) |value| {
        allocator.free(value.include_dir);
        allocator.free(value.lib_dir);
        allocator.free(value.version);
        allocator.free(value.llvm_config_path);
        allocator.free(value.llvm_lib_name);
    }
}

/// Register the public platform-information step without exposing its command
/// construction to the root orchestration file.
pub fn addInfoStep(b: *std.Build) void {
    const step = b.step("platform-info", "Show platform and cross-compilation information");
    const command = b.addSystemCommand(&.{
        "echo",
        \\VJ Language Cross-Platform Build System
        \\========================================
        \\
        \\Available targets:
        \\  zig build                         - Build for current platform
        \\  zig build -Dtarget=<triple>       - Build for specific target
        \\  zig build release-macos-aarch64   - Build macOS ARM64 release
        \\  zig build release-linux-x86_64    - Build Linux x86_64 release
        \\  zig build release-linux-aarch64   - Build Linux ARM64 release
        \\  zig build release-linux-musl-x86_64 - Build Linux musl x86_64 release
        \\  zig build release-linux-musl-aarch64 - Build Linux musl ARM64 release
        \\  zig build release-all             - Build all Linux/macOS release targets
        \\
        \\Examples:
        \\  zig build -Dtarget=x86_64-linux-gnu
        \\  zig build -Dtarget=aarch64-linux-gnu
        \\  zig build -Dtarget=x86_64-windows-gnu
        \\  zig build -Doptimize=ReleaseFast
        ,
    });
    step.dependOn(&command.step);
}

// Build the direct first-tier owner without an LLVM configuration or provider.
// This recipe is also used by execution qualification through DirectCodeOwner.cmake.
pub const DirectCodeOwnerBuild = struct {
    step: *std.Build.Step,
    owner_archive: std.Build.LazyPath,
    assembler_archive: std.Build.LazyPath,
    component_archive: std.Build.LazyPath,
    code_memory_test_step: *std.Build.Step,
    code_memory_test_executable: []const u8,
};
pub fn buildCppDirectCodeOwner(
    b: *std.Build,
    target: std.Target,
    optimize: std.builtin.OptimizeMode,
    sanitizers: []const u8,
) DirectCodeOwnerBuild {
    if (target.os.tag != .macos and target.os.tag != .linux)
        @panic("direct C++ code memory is currently qualified only on macOS and Linux");
    if (sanitizers.len != 0)
        @panic("direct C++ product sanitizer runtime qualification is pending");
    // Keep CMake state target-local. Reusing one directory across macOS and
    // Linux leaves host-only flags such as `-arch arm64` in CMakeCache.txt and
    // can silently invalidate a cross-target direct owner.
    const configured_cxx_compiler = b.graph.environ_map.get("VJ_DIRECT_CXX_COMPILER");
    const native_linux_target = target.os.tag == .linux and
        b.graph.host.result.os.tag == .linux and
        target.cpu.arch == b.graph.host.result.cpu.arch;
    const use_zig_cxx = configured_cxx_compiler == null and native_linux_target;
    const directory_name = if (use_zig_cxx)
        b.fmt("cpp-direct-code-{s}-{s}-zig-cxx", .{
            @tagName(target.os.tag),
            @tagName(target.cpu.arch),
        })
    else
        b.fmt("cpp-direct-code-{s}-{s}", .{
            @tagName(target.os.tag),
            @tagName(target.cpu.arch),
        });
    const directory = b.pathJoin(&.{ b.install_prefix, "deps", directory_name });
    const configure = b.addSystemCommand(&.{ "cmake", "-G", "Unix Makefiles", "-S" });
    configure.addDirectoryArg(b.path("engine/cpp/direct-code"));
    // Resolve the compiler through PATH so Linux LLVM installations that only
    // provide versioned binaries (for example clang++-18) remain usable. A
    // target-toolchain wrapper may override this for cross builds so the
    // direct owner and the Zig product use the same libc/sysroot.
    const cxx_compiler = configured_cxx_compiler orelse if (use_zig_cxx)
        b.pathFromRoot("scripts/build/tooling/vj_linux_cxx.sh")
    else
        "clang++";
    // Make's dependency files compare timestamps, which is insufficient when
    // an immutable source snapshot replaces another at the same mount path.
    // Bind the direct-code compiler command to its actual source/include
    // namespaces before allowing CMake to reuse objects. Do not include the
    // broader engine/cpp tree: tests are compiled by their own Zig targets and
    // must not invalidate every AsmJit object through CXX_FLAGS.
    const inputs = std.process.run(b.allocator, b.graph.io, .{
        .argv = &.{ "python3", "scripts/build/tooling/cpp_header_inputs.py", "include", "engine/cpp/include", "engine/cpp/src", "engine/include", "src/vendor/utf8proc", "third_party/vendor/asmjit" },
    }) catch @panic("direct-code input fingerprint acquisition failed");
    defer b.allocator.free(inputs.stdout);
    defer b.allocator.free(inputs.stderr);
    if (switch (inputs.term) {
        .exited => |code| code != 0,
        else => true,
    }) {
        std.debug.print("direct-code input fingerprint: {s}\n", .{inputs.stderr});
        @panic("direct-code input fingerprint is unavailable");
    }
    const identity = std.mem.trim(u8, inputs.stdout, " \t\r\n");
    if (identity.len != 129 or identity[64] != ' ' or
        std.mem.indexOfNone(u8, identity[0..64], "0123456789abcdef") != null or
        std.mem.indexOfNone(u8, identity[65..129], "0123456789abcdef") != null)
        @panic("direct-code input fingerprint is malformed");
    const base_cxx_flags = if (target.os.tag == .linux)
        "-stdlib=libc++ -D_LIBCPP_ABI_VERSION=1 -D__GLIBC_USE_ISOC23=0"
    else
        "-stdlib=libc++ -D_LIBCPP_ABI_VERSION=1";
    const zig_target_flags = if (use_zig_cxx)
        b.fmt("-target {s} ", .{target.zigTriple(b.allocator) catch @panic("direct-code target triple resolution failed")})
    else
        "";
    const cxx_flags = b.fmt("{s}{s} -DVJ_DIRECT_INPUT_C0=0x{s} -DVJ_DIRECT_INPUT_C1=0x{s} -DVJ_DIRECT_INPUT_C2=0x{s} -DVJ_DIRECT_INPUT_C3=0x{s} -DVJ_DIRECT_INPUT_N0=0x{s} -DVJ_DIRECT_INPUT_N1=0x{s} -DVJ_DIRECT_INPUT_N2=0x{s} -DVJ_DIRECT_INPUT_N3=0x{s}", .{ zig_target_flags, base_cxx_flags, identity[0..16], identity[16..32], identity[32..48], identity[48..64], identity[65..81], identity[81..97], identity[97..113], identity[113..129] });
    configure.addArgs(&.{ "-B", directory, b.fmt("-DCMAKE_CXX_COMPILER={s}", .{cxx_compiler}), b.fmt("-DCMAKE_CXX_FLAGS={s}", .{cxx_flags}) });
    if (b.graph.environ_map.get("VJ_DIRECT_AR")) |ar| {
        configure.addArg(b.fmt("-DCMAKE_AR={s}", .{ar}));
    }
    if (b.graph.environ_map.get("VJ_DIRECT_RANLIB")) |ranlib| {
        configure.addArg(b.fmt("-DCMAKE_RANLIB={s}", .{ranlib}));
    }
    configure.addArg(b.fmt("-DCMAKE_BUILD_TYPE={s}", .{switch (optimize) {
        .Debug => "Debug",
        .ReleaseFast => "Release",
        .ReleaseSafe => "RelWithDebInfo",
        .ReleaseSmall => "MinSizeRel",
    }}));
    configure.addArg(b.fmt("-DVJ_DIRECT_SANITIZERS={s}", .{sanitizers}));
    configure.addArg(b.fmt("-DVJ_DIRECT_TRAP_UNDEFINED={s}", .{if (optimize == .Debug or optimize == .ReleaseSafe) "ON" else "OFF"}));
    if (target.os.tag == .macos) {
        configure.addArg(b.fmt("-DCMAKE_OSX_ARCHITECTURES={s}", .{if (target.cpu.arch == .aarch64) "arm64" else "x86_64"}));
        const min = target.os.version_range.semver.min;
        configure.addArg(b.fmt("-DCMAKE_OSX_DEPLOYMENT_TARGET={d}.{d}.{d}", .{ min.major, min.minor, min.patch }));
    } else if (target.os.tag == .linux) {
        // Bind emitter selection to this target, independently of the host.
        // Clear host-only settings even when reconfiguring a target-local cache.
        configure.addArg("-DCMAKE_SYSTEM_NAME=Linux");
        configure.addArg(b.fmt("-DCMAKE_SYSTEM_PROCESSOR={s}", .{switch (target.cpu.arch) {
            .aarch64 => "aarch64",
            .x86_64 => "x86_64",
            else => @panic("direct C++ code owner requires aarch64 or x86_64"),
        }}));
        configure.addArg("-DCMAKE_OSX_ARCHITECTURES=");
        configure.addArg("-DCMAKE_OSX_SYSROOT=");
    }
    const compile = b.addSystemCommand(&.{ "cmake", "--build", directory, "--parallel", "1", "--target", "vj_cpp_direct_code_memory", "vj_cpp_component_code" });
    compile.step.dependOn(&configure.step);
    const compile_test = b.addSystemCommand(&.{ "cmake", "--build", directory, "--parallel", "1", "--target", "vj_cpp_direct_code_memory_test" });
    compile_test.step.dependOn(&compile.step);
    return .{
        .step = &compile.step,
        .owner_archive = .{ .cwd_relative = b.pathJoin(&.{ directory, "libvj_cpp_direct_code_memory.a" }) },
        .assembler_archive = .{ .cwd_relative = b.pathJoin(&.{ directory, "asmjit", "libasmjit.a" }) },
        .component_archive = .{ .cwd_relative = b.pathJoin(&.{ directory, "libvj_cpp_component_code.a" }) },
        .code_memory_test_step = &compile_test.step,
        .code_memory_test_executable = b.pathJoin(&.{ directory, "vj_cpp_direct_code_memory_test" }),
    };
}
