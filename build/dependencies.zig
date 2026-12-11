const std = @import("std");
const build_context = @import("context.zig");

pub const Context = struct {
    base: *const build_context.BuildContext,
};

pub const Result = struct {
    net_backend_lib: *std.Build.Step.Compile,
    net_backend_cpp_flags: []const []const u8,
};

pub fn addNetworkBackend(context: *const Context) Result {
    return addNetworkBackendImpl(context, null);
}

pub fn addNodeHostNetworkBackend(
    context: *const Context,
    libuv: *std.Build.Step.Compile,
) Result {
    return addNetworkBackendImpl(context, libuv);
}

fn addNetworkBackendImpl(
    context: *const Context,
    node_host_libuv: ?*std.Build.Step.Compile,
) Result {
    const b = context.base.build;
    const target = context.base.target;
    const optimize = context.base.optimize;
    const cpp_flags = context.base.cpp_flags;
    const use_asan = context.base.use_asan;
    const use_ubsan = context.base.use_ubsan;
    const use_tsan = context.base.use_tsan;
    const use_mimalloc = context.base.use_mimalloc;

    // =========================================================================
    // Network backend static library (libuv + uSockets + uWebSockets adapters)
    // Vendored transport primitives used by the checked C++ HTTP owner.
    // =========================================================================
    const net_backend_name = if (node_host_libuv != null)
        "node_host_net_backend"
    else if (use_asan and use_ubsan)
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
    if (target.result.os.tag == .macos) {
        if (b.sysroot) |sysroot| {
            net_backend_lib.root_module.addObjectFile(.{ .cwd_relative = b.fmt("{s}/usr/lib/libiconv.tbd", .{sysroot}) });
        } else {
            net_backend_lib.root_module.linkSystemLibrary("iconv", .{});
        }
    }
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
    net_backend_lib.root_module.addIncludePath(b.path("src/vendor/zstd/lib"));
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
    // HTTP encoding and decoding use vendored libraries in the native link payload.
    net_backend_lib.root_module.addIncludePath(b.path("engine/cpp/include"));
    net_backend_lib.root_module.addIncludePath(b.path("third_party/vendor/brotli/c/include"));
    net_backend_lib.root_module.addCSourceFile(.{
        .file = b.path("engine/cpp/src/entity_decoding.cpp"),
        .flags = net_backend_cpp_flags,
    });
    net_backend_lib.root_module.addCSourceFiles(.{
        .files = &.{
            "src/vendor/zstd/lib/common/debug.c",
            "src/vendor/zstd/lib/common/entropy_common.c",
            "src/vendor/zstd/lib/common/error_private.c",
            "src/vendor/zstd/lib/common/fse_decompress.c",
            "src/vendor/zstd/lib/common/pool.c",
            "src/vendor/zstd/lib/common/threading.c",
            "src/vendor/zstd/lib/common/xxhash.c",
            "src/vendor/zstd/lib/common/zstd_common.c",
            "src/vendor/zstd/lib/decompress/huf_decompress.c",
            "src/vendor/zstd/lib/decompress/zstd_ddict.c",
            "src/vendor/zstd/lib/decompress/zstd_decompress.c",
            "src/vendor/zstd/lib/decompress/zstd_decompress_block.c",
        },
        .flags = net_backend_c_flags,
    });
    if (target.result.cpu.arch == .x86_64 and
        (target.result.os.tag == .linux or target.result.os.tag == .macos))
    {
        net_backend_lib.root_module.addCSourceFile(.{
            .file = b.path("src/vendor/zstd/lib/decompress/huf_decompress_amd64.S"),
            .flags = net_backend_c_flags,
        });
    }
    net_backend_lib.root_module.addCSourceFiles(.{
        .files = &.{
            "third_party/vendor/zlib/adler32.c",
            "third_party/vendor/zlib/crc32.c",
            "third_party/vendor/zlib/deflate.c",
            "third_party/vendor/zlib/inffast.c",
            "third_party/vendor/zlib/inflate.c",
            "third_party/vendor/zlib/inftrees.c",
            "third_party/vendor/zlib/trees.c",
            "third_party/vendor/zlib/zutil.c",
        },
        .flags = net_backend_c_flags,
    });
    net_backend_lib.root_module.addCSourceFiles(.{
        .files = &.{
            "third_party/vendor/brotli/c/common/constants.c",
            "third_party/vendor/brotli/c/common/context.c",
            "third_party/vendor/brotli/c/common/dictionary.c",
            "third_party/vendor/brotli/c/common/platform.c",
            "third_party/vendor/brotli/c/common/shared_dictionary.c",
            "third_party/vendor/brotli/c/common/transform.c",
            "third_party/vendor/brotli/c/dec/bit_reader.c",
            "third_party/vendor/brotli/c/dec/decode.c",
            "third_party/vendor/brotli/c/dec/huffman.c",
            "third_party/vendor/brotli/c/dec/prefix.c",
            "third_party/vendor/brotli/c/dec/state.c",
            "third_party/vendor/brotli/c/dec/static_init.c",
        },
        .flags = net_backend_c_flags,
    });
    // uSockets/uWebSockets owns WebSocket transport on every shipped target;
    // its Windows eventing path is backed by the same vendored libuv archive.
    if (node_host_libuv) |libuv| {
        if (target.result.os.tag != .macos and target.result.os.tag != .linux) {
            @panic("Node host libuv networking is supported only on macOS and Linux");
        }
        net_backend_lib.root_module.addCSourceFiles(.{
            .files = &.{
                "src/vendor/uSockets/src/bsd.c",
                "src/vendor/uSockets/src/context.c",
                "src/vendor/uSockets/src/loop.c",
                "src/vendor/uSockets/src/socket.c",
                "src/vendor/uSockets/src/udp.c",
                "src/vendor/uSockets/src/eventing/libuv.c",
            },
            .flags = &.{ "-std=c11", "-Wall", "-Wno-unused-parameter", "-Wno-sign-compare", "-DLIBUS_USE_LIBUV", "-DLIBUS_NO_SSL", "-fno-sanitize=all" },
        });
        net_backend_lib.root_module.linkLibrary(libuv);
    } else if (target.result.os.tag == .macos) {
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

    return .{
        .net_backend_lib = net_backend_lib,
        .net_backend_cpp_flags = net_backend_cpp_flags,
    };
}
