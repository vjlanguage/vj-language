const std = @import("std");
const build_context = @import("context.zig");

pub const Context = struct {
    base: *const build_context.BuildContext,
};

pub const Result = struct {
    net_backend_lib: *std.Build.Step.Compile,
    install_net_backend: *std.Build.Step.InstallArtifact,
    net_backend_cpp_flags: []const []const u8,
};

pub fn addNetworkBackend(context: *const Context) Result {
    const b = context.base.build;
    const target = context.base.target;
    const optimize = context.base.optimize;
    const cpp_flags = context.base.cpp_flags;
    const use_asan = context.base.use_asan;
    const use_ubsan = context.base.use_ubsan;
    const use_tsan = context.base.use_tsan;
    const use_mimalloc = context.base.use_mimalloc;
    const release_subpath = context.base.release_subpath;

    // =========================================================================
    // Network backend static library (libuv + uSockets + uWebSockets adapters)
    // Vendored transport primitives used by the checked C++ HTTP owner.
    // =========================================================================
    const net_backend_name = if (use_asan and use_ubsan)
        "net_backend_asan_ubsan"
    else if (use_asan)
        "net_backend_asan"
    else if (use_ubsan)
        "net_backend_ubsan"
    else if (use_tsan)
        "net_backend_tsan"
    else
        "net_backend";
    const net_backend_cpp_flags = b.allocator.alloc([]const u8, cpp_flags.len + 2) catch @panic("oom");
    @memcpy(net_backend_cpp_flags[0..cpp_flags.len], cpp_flags);
    net_backend_cpp_flags[cpp_flags.len] = "-fno-sanitize=all";
    net_backend_cpp_flags[cpp_flags.len + 1] = b.fmt(
        "-DVJ_NET_BACKEND_BUILD_MODE_{s}=1",
        .{net_backend_name},
    );
    const net_backend_lib = b.addLibrary(.{
        .name = net_backend_name,
        .linkage = .static,
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });
    if (use_asan and use_tsan) {
        @panic("asan and tsan are mutually exclusive — use one at a time");
    }
    if (use_asan) {
        net_backend_lib.root_module.sanitize_c = .full;
        net_backend_lib.root_module.addCMacro("VJ_ASAN", "1");
    }
    if (use_ubsan) {
        if (!use_asan) net_backend_lib.root_module.sanitize_c = .full;
        net_backend_lib.root_module.addCMacro("VJ_UBSAN", "1");
    }
    if (use_tsan) {
        net_backend_lib.root_module.sanitize_thread = true;
        net_backend_lib.root_module.addCMacro("VJ_TSAN", "1");
    }
    const net_backend_c_flags: []const []const u8 = switch (target.result.os.tag) {
        .windows => &.{
            "-std=c11",
            "-Wall",
            "-Wextra",
            "-Wpedantic",
            "-Wno-deprecated-declarations",
            "-Wno-date-time",
            "-D_CRT_SECURE_NO_WARNINGS",
            "-DWIN32_LEAN_AND_MEAN",
            "-fno-sanitize=all",
        },
        .macos => &.{
            "-std=c11",
            "-Wall",
            "-Wextra",
            "-Wpedantic",
            "-Wno-deprecated-declarations",
            "-Wno-date-time",
            "-D_DARWIN_C_SOURCE",
            "-fno-sanitize=all",
        },
        else => &.{
            "-std=c11",
            "-Wall",
            "-Wextra",
            "-Wpedantic",
            "-Wno-deprecated-declarations",
            "-Wno-date-time",
            "-D_XOPEN_SOURCE=500",
            "-D_POSIX_C_SOURCE=200809L",
            "-D_DEFAULT_SOURCE",
            "-fno-sanitize=all",
        },
    };
    net_backend_lib.root_module.link_libc = true;
    net_backend_lib.root_module.link_libcpp = true;
    net_backend_lib.root_module.addIncludePath(b.path("src"));
    net_backend_lib.root_module.addIncludePath(b.path("include"));
    net_backend_lib.root_module.addIncludePath(b.path("src/vendor/uWebSockets/src"));
    net_backend_lib.root_module.addIncludePath(b.path("src/vendor/uSockets/src"));
    net_backend_lib.root_module.addIncludePath(b.path("third_party/vendor/libuv/include"));
    net_backend_lib.root_module.addIncludePath(b.path("third_party/vendor/libuv/src"));
    net_backend_lib.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    net_backend_lib.root_module.addCMacro("VJ_USE_MBEDTLS", "1");
    net_backend_lib.root_module.addIncludePath(b.path("src/vendor/mbedtls/include"));
    net_backend_lib.root_module.addIncludePath(b.path("src/vendor/mbedtls/library"));
    net_backend_lib.root_module.addIncludePath(b.path("src/stdlib"));
    net_backend_lib.root_module.addIncludePath(b.path("third_party/vendor/zlib"));
    if (use_mimalloc) {
        const mimalloc_include = "src/vendor/mimalloc/include";
        net_backend_lib.root_module.addCMacro("VJ_USE_MIMALLOC", "1");
        net_backend_lib.root_module.addCMacro("MI_MALLOC_OVERRIDE", "1");
        net_backend_lib.root_module.addIncludePath(b.path(mimalloc_include));
        // Native VJ output links this archive without libvj_core, so the
        // private native-link payload must remain allocator-closed. The
        // runtime plugin resolves the same symbols from core and does not own
        // a second loaded allocator instance.
        net_backend_lib.root_module.addCSourceFile(.{
            .file = b.path("src/vendor/mimalloc/src/static.cpp"),
            .flags = net_backend_cpp_flags,
        });
    }
    // yyjson is owned and compiled by vj_core. The network backend only
    // consumes its headers; compiling a second copy here makes any executable
    // that links both libraries fail with duplicate yyjson symbols.
    // net.replyGzip is a public runtime capability. Build its compressor from
    // vendored zlib sources so release artifacts do not depend on host libz.
    net_backend_lib.root_module.addCSourceFiles(.{
        .files = &.{
            "third_party/vendor/zlib/adler32.c",
            "third_party/vendor/zlib/crc32.c",
            "third_party/vendor/zlib/deflate.c",
            "third_party/vendor/zlib/trees.c",
            "third_party/vendor/zlib/zutil.c",
        },
        .flags = net_backend_c_flags,
    });
    // uSockets/uWebSockets owns WebSocket transport on every shipped target;
    // its Windows eventing path is backed by the same vendored libuv archive.
    if (target.result.os.tag == .macos) {
        net_backend_lib.root_module.addCSourceFiles(.{
            .files = &.{
                "src/vendor/uSockets/src/bsd.c",
                "src/vendor/uSockets/src/context.c",
                "src/vendor/uSockets/src/loop.c",
                "src/vendor/uSockets/src/socket.c",
                "src/vendor/uSockets/src/udp.c",
                "src/vendor/uSockets/src/eventing/epoll_kqueue.c",
            },
            .flags = &.{ "-std=c11", "-Wall", "-Wno-unused-parameter", "-Wno-sign-compare", "-DLIBUS_USE_KQUEUE", "-DLIBUS_NO_SSL", "-D_DARWIN_C_SOURCE", "-fno-sanitize=all" },
        });
    } else if (target.result.os.tag == .linux) {
        net_backend_lib.root_module.addCSourceFiles(.{
            .files = &.{
                "src/vendor/uSockets/src/bsd.c",
                "src/vendor/uSockets/src/context.c",
                "src/vendor/uSockets/src/loop.c",
                "src/vendor/uSockets/src/socket.c",
                "src/vendor/uSockets/src/udp.c",
                "src/vendor/uSockets/src/eventing/epoll_kqueue.c",
            },
            .flags = &.{ "-std=c11", "-Wall", "-Wno-unused-parameter", "-Wno-sign-compare", "-DLIBUS_USE_EPOLL", "-DLIBUS_NO_SSL", "-fno-sanitize=all" },
        });
    } else if (target.result.os.tag == .windows) {
        net_backend_lib.root_module.addCSourceFiles(.{
            .files = &.{
                "src/vendor/uSockets/src/bsd.c",
                "src/vendor/uSockets/src/context.c",
                "src/vendor/uSockets/src/loop.c",
                "src/vendor/uSockets/src/socket.c",
                "src/vendor/uSockets/src/udp.c",
                "src/vendor/uSockets/src/eventing/libuv.c",
            },
            .flags = &.{ "-std=c11", "-Wall", "-Wno-unused-parameter", "-Wno-sign-compare", "-DLIBUS_USE_LIBUV", "-DLIBUS_NO_SSL", "-DWIN32_LEAN_AND_MEAN", "-fno-sanitize=all" },
        });
    }
    const install_net_backend = if (release_subpath) |sub| blk: {
        break :blk b.addInstallArtifact(net_backend_lib, .{
            .dest_dir = .{ .override = .prefix },
            .dest_sub_path = b.fmt("{s}/lib/libnet_backend.a", .{sub}),
        });
    } else b.addInstallArtifact(net_backend_lib, .{
        // Native L5 resolution is intentionally stable across sanitizer
        // modes; the installed archive itself carries the selected mode.
        .dest_dir = .{ .override = .prefix },
        .dest_sub_path = "lib/libnet_backend.a",
    });
    b.getInstallStep().dependOn(&install_net_backend.step);

    return .{
        .net_backend_lib = net_backend_lib,
        .install_net_backend = install_net_backend,
        .net_backend_cpp_flags = net_backend_cpp_flags,
    };
}
