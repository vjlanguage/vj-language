const std = @import("std");
const builtin = @import("builtin");

/// Read environment variables from a .env file
/// Returns a StringHashMap with key-value pairs from the file
/// Caller is responsible for freeing both keys and values, then calling deinit() on the map
pub fn readEnvFile(allocator: std.mem.Allocator, path: []const u8) !std.StringHashMap([]const u8) {
    var env_map = std.StringHashMap([]const u8).init(allocator);
    errdefer env_map.deinit();

    const io = std.Options.debug_io;
    const content = std.Io.Dir.cwd().readFileAlloc(io, path, allocator, .limited(1024 * 1024)) catch |err| {
        if (err == error.FileNotFound) {
            std.debug.print("Note: {s} file not found\n", .{path});
        } else {
            std.debug.print("Warning: Failed to open {s}: {}\n", .{ path, err });
        }
        return env_map;
    };
    defer allocator.free(content);

    var lines = std.mem.tokenizeScalar(u8, content, '\n');
    while (lines.next()) |line| {
        const trimmed = std.mem.trim(u8, line, " \t\r");
        if (trimmed.len == 0 or trimmed[0] == '#') continue;

        if (std.mem.indexOfScalar(u8, trimmed, '=')) |eq_pos| {
            const key = std.mem.trim(u8, trimmed[0..eq_pos], " \t");
            const value = std.mem.trim(u8, trimmed[eq_pos + 1 ..], " \t");

            // Duplicate strings to store in the map
            const key_copy = try allocator.dupe(u8, key);
            errdefer allocator.free(key_copy);
            const value_copy = try allocator.dupe(u8, value);
            errdefer allocator.free(value_copy);

            try env_map.put(key_copy, value_copy);
        }
    }

    return env_map;
}

/// LLVM Configuration information
pub const LLVMConfig = struct {
    include_dir: []const u8,
    lib_dir: []const u8,
    version: []const u8,
    llvm_config_path: []const u8,
    /// The library name to link (e.g. "LLVM" or "LLVM-18").
    /// On Ubuntu apt installs, only the versioned library exists.
    llvm_lib_name: []const u8,
};

/// Execute a command and capture its output
fn execCommand(allocator: std.mem.Allocator, io: std.Io, argv: []const []const u8) ![]const u8 {
    const result = try std.process.run(allocator, io, .{
        .argv = argv,
        .expand_arg0 = .expand,
    });
    defer allocator.free(result.stderr);

    if (switch (result.term) {
        .exited => |code| code != 0,
        else => true,
    }) {
        allocator.free(result.stdout);
        return error.CommandFailed;
    }

    // Trim whitespace and newlines from output
    const trimmed = std.mem.trim(u8, result.stdout, " \t\r\n");
    const output = try allocator.dupe(u8, trimmed);
    allocator.free(result.stdout);

    return output;
}

fn pathExists(absolute_path: []const u8) bool {
    std.Io.Dir.accessAbsolute(std.Options.debug_io, absolute_path, .{}) catch return false;
    return true;
}

/// Detect LLVM configuration by running llvm-config
/// Returns null if LLVM is not found
/// Caller is responsible for freeing all strings in the returned LLVMConfig
pub fn detectLLVMConfig(
    allocator: std.mem.Allocator,
    io: std.Io,
    process_env: *const std.process.Environ.Map,
    env_vars: std.StringHashMap([]const u8),
) !?LLVMConfig {
    // An explicit process environment override must win over a repository
    // default in .env, so local and CI toolchain selection is deterministic.
    if (process_env.get("LLVM_CONFIG")) |env_path| {
        if (tryLLVMConfig(allocator, io, env_path)) |config| {
            return config;
        } else |_| {}
    }

    // Try LLVM_CONFIG from .env as the repository-local default.
    if (env_vars.get("LLVM_CONFIG")) |llvm_config_path| {
        if (tryLLVMConfig(allocator, io, llvm_config_path)) |config| {
            return config;
        } else |_| {}
    }

    // Try LLVM_PATH env var — set by KyleMayes/install-llvm-action to the
    // LLVM installation root (NOT the bin/ subdirectory).
    if (process_env.get("LLVM_PATH")) |llvm_path| {
        // 1. Try $LLVM_PATH/bin/llvm-config[.exe]
        const llvm_config_name = if (builtin.os.tag == .windows) "llvm-config.exe" else "llvm-config";
        const bin_candidate = std.fmt.allocPrint(allocator, "{s}" ++ std.fs.path.sep_str ++ "bin" ++ std.fs.path.sep_str ++ "{s}", .{ llvm_path, llvm_config_name }) catch null;
        if (bin_candidate) |path| {
            defer allocator.free(path);
            if (tryLLVMConfig(allocator, io, path)) |config| {
                return config;
            } else |_| {}
        }
        // 2. Fall back to header/lib directory probe (covers Windows where
        //    llvm-config.exe is absent from the tarball).
        if (tryLLVMFromDirectory(allocator, io, llvm_path)) |config| {
            return config;
        } else |_| {}
    }

    // Try to find llvm-config via PATH (covers CI $GITHUB_PATH additions)
    const path_names = [_][]const u8{
        "llvm-config",
        "llvm-config-21",
        "llvm-config-20",
        "llvm-config-19",
        "llvm-config-18",
        "llvm-config-17",
        "llvm-config-16",
    };
    for (path_names) |name| {
        if (tryLLVMConfigFromPATH(allocator, io, name)) |config| {
            return config;
        } else |_| {}
    }

    // Fall back to common installation paths
    const default_paths = [_][]const u8{
        "/opt/homebrew/bin/llvm-config", // macOS ARM64
        "/opt/homebrew/opt/llvm/bin/llvm-config", // macOS ARM64 (alt)
        "/usr/local/opt/llvm/bin/llvm-config", // macOS Intel
        "/usr/local/bin/llvm-config", // macOS/Linux
        "/usr/bin/llvm-config", // Linux
        "/usr/bin/llvm-config-21", // Linux LLVM 21
        "/usr/bin/llvm-config-20", // Linux LLVM 20
        "/usr/bin/llvm-config-19", // Linux LLVM 19
        "/usr/bin/llvm-config-18", // Linux LLVM 18
        "/usr/bin/llvm-config-17", // Linux LLVM 17
        "/usr/bin/llvm-config-16", // Linux LLVM 16
        "/usr/lib/llvm-21/bin/llvm-config", // Ubuntu apt LLVM 21
        "/usr/lib/llvm-20/bin/llvm-config", // Ubuntu apt LLVM 20
        "/usr/lib/llvm-19/bin/llvm-config", // Ubuntu apt LLVM 19
        "/usr/lib/llvm-18/bin/llvm-config", // Ubuntu apt LLVM 18
        "/usr/lib/llvm-17/bin/llvm-config", // Ubuntu apt LLVM 17
        "/usr/lib/llvm-16/bin/llvm-config", // Ubuntu apt LLVM 16
        "C:/Program Files/LLVM/bin/llvm-config.exe", // Windows (Chocolatey / LLVM installer)
        "C:/Program Files (x86)/LLVM/bin/llvm-config.exe", // Windows 32-bit
    };

    for (default_paths) |llvm_config_path| {
        if (tryLLVMConfig(allocator, io, llvm_config_path)) |config| {
            return config;
        } else |_| {}
    }

    // On Windows, llvm-config.exe often doesn't exist.
    // Try to detect LLVM from well-known directory structure.
    if (builtin.os.tag == .windows) {
        if (tryLLVMFromDirectory(allocator, io, "C:/Program Files/LLVM")) |config| {
            return config;
        } else |_| {}
    }

    // LLVM not found
    return null;
}

/// Determine the correct LLVM shared library name to link by parsing
/// `llvm-config --link-shared --libs` output (most reliable approach).
/// Falls back to filesystem probing then plain "LLVM".
///
/// llvm-config output varies by platform/install type:
///   Linux / apt:         "-lLLVM-18 -lz -lm ..."
///   Windows tarball:     "-lLLVM-C ..."
///   macOS KyleMayes:     "/path/to/libLLVM-18.dylib ..."  (full path, no -l)
///   macOS Homebrew:      "-lLLVM" (single unversioned dylib)
/// Returns true iff `name` is a top-level LLVM library (not a component lib):
///   "LLVM"    — monolithic shared lib (Linux/macOS system install)
///   "LLVM-18" — versioned monolithic shared lib (Linux apt)
///   "LLVM-C"  — Windows static C-API amalgam library (MSVC tarball)
/// This deliberately excludes component library names like "LLVMWindowsManifest".
fn isMonolithicLLVMName(name: []const u8) bool {
    if (std.mem.eql(u8, name, "LLVM")) return true;
    if (std.mem.eql(u8, name, "LLVM-C")) return true; // Windows MSVC tarball: LLVM-C.lib
    if (std.mem.startsWith(u8, name, "LLVM-")) {
        const suffix = name[5..];
        if (suffix.len == 0) return false;
        for (suffix) |c| {
            if (c < '0' or c > '9') return false;
        }
        return true;
    }
    return false;
}

/// Scan one line of llvm-config output for the monolithic LLVM library token.
/// Returns allocated lib name (e.g. "LLVM-18") or null.
///
/// `llvm-config --link-shared --libs` may output:
///   Linux apt (shared):    "-lLLVM-18 -lz ..."
///   macOS Homebrew:        "-lLLVM"
///   Static component build: "-lLLVMWindowsManifest -lLLVMX86... ..."
///   macOS KyleMayes tarball: "/path/libLLVM-18.dylib ..."
/// We must only return the monolithic lib and skip all component libs.
fn parseLLVMLibToken(allocator: std.mem.Allocator, output: []const u8) ?[]const u8 {
    var it = std.mem.tokenizeAny(u8, output, " \t\r\n");
    while (it.next()) |token| {
        const t = std.mem.trim(u8, token, " \t\r\n");
        if (t.len == 0) continue;

        // Style 1: "-lLLVM" or "-lLLVM-18" (Linux apt, macOS Homebrew).
        // MUST NOT match component libs like "-lLLVMWindowsManifest".
        if (std.mem.startsWith(u8, t, "-lLLVM")) {
            const name = t[2..]; // strip "-l" → e.g. "LLVM", "LLVM-18", "LLVMWindowsManifest"
            if (isMonolithicLLVMName(name)) return allocator.dupe(u8, name) catch null;
            continue; // skip component libs
        }

        // Style 2: "/abs/path/libLLVM-18.dylib" (macOS KyleMayes tarball).
        // Again only accept the monolithic shared library.
        const sep_pos = std.mem.lastIndexOfAny(u8, t, "/\\");
        const basename = if (sep_pos) |p| t[p + 1 ..] else t;
        if (std.mem.startsWith(u8, basename, "libLLVM")) {
            var name = basename[3..]; // strip "lib"
            for ([_][]const u8{ ".dylib", ".so", ".a", ".tbd", ".lib" }) |ext| {
                if (std.mem.endsWith(u8, name, ext)) {
                    name = name[0 .. name.len - ext.len];
                    break;
                }
            }
            if (isMonolithicLLVMName(name)) return allocator.dupe(u8, name) catch null;
        }
    }
    return null;
}

fn resolveLLVMLibNameFromConfig(allocator: std.mem.Allocator, io: std.Io, llvm_config_cmd: []const u8) ![]const u8 {
    // Strategy 1: --link-shared --libs
    //   Linux apt (shared build):    "-lLLVM-18 -lz ..."  → LLVM-18
    //   macOS brew (shared build):   "-lLLVM"             → LLVM
    //   Static-only build:           component libs only  → no monolithic match
    if (execCommand(allocator, io, &.{ llvm_config_cmd, "--link-shared", "--libs" })) |libs| {
        defer allocator.free(libs);
        if (parseLLVMLibToken(allocator, libs)) |name| return name;
    } else |_| {}

    // Strategy 2: --libs alone
    if (execCommand(allocator, io, &.{ llvm_config_cmd, "--libs" })) |libs| {
        defer allocator.free(libs);
        if (parseLLVMLibToken(allocator, libs)) |name| return name;
    } else |_| {}

    // Strategy 3: probe the lib directory for well-known library files.
    // This handles Windows MSVC static builds (LLVM-C.lib) and any other
    // case where llvm-config output doesn't contain a monolithic lib name.
    if (execCommand(allocator, io, &.{ llvm_config_cmd, "--libdir" })) |lib_dir| {
        defer allocator.free(lib_dir);
        const version = execCommand(allocator, io, &.{ llvm_config_cmd, "--version" }) catch
            try allocator.dupe(u8, "unknown");
        defer allocator.free(version);
        if (resolveLLVMLibNameFromDir(allocator, lib_dir, version)) |name| return name else |_| {}
    } else |_| {}

    // Strategy 4: derive from --version  e.g. "18.1.8" -> "LLVM-18" (last resort)
    if (execCommand(allocator, io, &.{ llvm_config_cmd, "--version" })) |ver| {
        defer allocator.free(ver);
        var major_end: usize = 0;
        while (major_end < ver.len and ver[major_end] != '.') : (major_end += 1) {}
        const major = ver[0..major_end];
        if (major.len > 0 and !std.mem.eql(u8, major, "unknown")) {
            return std.fmt.allocPrint(allocator, "LLVM-{s}", .{major});
        }
    } else |_| {}

    return try allocator.dupe(u8, "LLVM");
}

/// Filesystem fallback for Windows / directory-only detection (no llvm-config).
/// Checks for .lib files on Windows; .so/.dylib on Unix.
fn resolveLLVMLibNameFromDir(allocator: std.mem.Allocator, lib_dir: []const u8, version: []const u8) ![]const u8 {
    var major_end: usize = 0;
    while (major_end < version.len and version[major_end] != '.') : (major_end += 1) {}
    const major = version[0..major_end];

    // Unix: prefer versioned (e.g. libLLVM-18.so) over unversioned
    const candidates = [_]struct { fmt: []const u8, name_fmt: ?[]const u8 }{
        .{ .fmt = "{s}/libLLVM-{s}.so", .name_fmt = "LLVM-{s}" },
        .{ .fmt = "{s}/libLLVM-{s}.dylib", .name_fmt = "LLVM-{s}" },
        .{ .fmt = "{s}/libLLVM.so", .name_fmt = null },
        .{ .fmt = "{s}/libLLVM.dylib", .name_fmt = null },
        // Windows .lib files
        .{ .fmt = "{s}/LLVM-C.lib", .name_fmt = null },
        .{ .fmt = "{s}/LLVM-{s}.lib", .name_fmt = "LLVM-{s}" },
        .{ .fmt = "{s}/LLVM.lib", .name_fmt = null },
    };
    _ = candidates; // manual checks below avoid comptime format issues

    // Versioned shared lib
    if (std.fmt.allocPrint(allocator, "{s}/libLLVM-{s}.so", .{ lib_dir, major })) |p| {
        defer allocator.free(p);
        if (pathExists(p))
            return std.fmt.allocPrint(allocator, "LLVM-{s}", .{major});
    } else |_| {}

    if (std.fmt.allocPrint(allocator, "{s}/libLLVM-{s}.dylib", .{ lib_dir, major })) |p| {
        defer allocator.free(p);
        if (pathExists(p))
            return std.fmt.allocPrint(allocator, "LLVM-{s}", .{major});
    } else |_| {}

    // Unversioned shared lib
    if (std.fmt.allocPrint(allocator, "{s}/libLLVM.so", .{lib_dir})) |p| {
        defer allocator.free(p);
        if (pathExists(p)) return try allocator.dupe(u8, "LLVM");
    } else |_| {}

    if (std.fmt.allocPrint(allocator, "{s}/libLLVM.dylib", .{lib_dir})) |p| {
        defer allocator.free(p);
        if (pathExists(p)) return try allocator.dupe(u8, "LLVM");
    } else |_| {}

    // Windows .lib files — check LLVM-C.lib FIRST (present in MSVC tarball static builds)
    if (std.fmt.allocPrint(allocator, "{s}/LLVM-C.lib", .{lib_dir})) |p| {
        defer allocator.free(p);
        if (pathExists(p)) return try allocator.dupe(u8, "LLVM-C");
    } else |_| {}

    if (std.fmt.allocPrint(allocator, "{s}/LLVM-{s}.lib", .{ lib_dir, major })) |p| {
        defer allocator.free(p);
        if (pathExists(p))
            return std.fmt.allocPrint(allocator, "LLVM-{s}", .{major});
    } else |_| {}

    if (std.fmt.allocPrint(allocator, "{s}/LLVM.lib", .{lib_dir})) |p| {
        defer allocator.free(p);
        if (pathExists(p)) return try allocator.dupe(u8, "LLVM");
    } else |_| {}

    return error.NotFound;
}

/// Try to get LLVM configuration from a specific llvm-config path
fn tryLLVMConfig(allocator: std.mem.Allocator, io: std.Io, llvm_config_path: []const u8) !LLVMConfig {
    // Guard: accessAbsolute asserts the path is absolute — skip non-absolute paths
    // (e.g. Windows paths like "C:/..." are not absolute on Unix)
    if (!std.fs.path.isAbsolute(llvm_config_path)) return error.NotFound;

    // Check if the path exists
    if (!pathExists(llvm_config_path)) return error.NotFound;

    // Try to get LLVM version
    const version = try execCommand(allocator, io, &.{ llvm_config_path, "--version" });
    errdefer allocator.free(version);

    // Try to get include directory
    const include_dir = try execCommand(allocator, io, &.{ llvm_config_path, "--includedir" });
    errdefer allocator.free(include_dir);

    // Try to get library directory
    const lib_dir = try execCommand(allocator, io, &.{ llvm_config_path, "--libdir" });
    errdefer allocator.free(lib_dir);

    // Determine correct LLVM library name by asking llvm-config directly.
    const llvm_lib_name = resolveLLVMLibNameFromConfig(allocator, io, llvm_config_path) catch try allocator.dupe(u8, "LLVM");
    errdefer allocator.free(llvm_lib_name);

    // Success! Copy the path and return the configuration
    const llvm_config_path_copy = try allocator.dupe(u8, llvm_config_path);

    return LLVMConfig{
        .include_dir = include_dir,
        .lib_dir = lib_dir,
        .version = version,
        .llvm_config_path = llvm_config_path_copy,
        .llvm_lib_name = llvm_lib_name,
    };
}

/// Try to find llvm-config by name via PATH lookup (no absolute path needed).
/// This handles CI environments where LLVM bin is added to $GITHUB_PATH.
fn tryLLVMConfigFromPATH(allocator: std.mem.Allocator, io: std.Io, name: []const u8) !LLVMConfig {
    // Run the command by name — the OS will resolve it via PATH
    const version = execCommand(allocator, io, &.{ name, "--version" }) catch return error.NotFound;
    errdefer allocator.free(version);

    const include_dir = execCommand(allocator, io, &.{ name, "--includedir" }) catch return error.NotFound;
    errdefer allocator.free(include_dir);

    const lib_dir = execCommand(allocator, io, &.{ name, "--libdir" }) catch return error.NotFound;
    errdefer allocator.free(lib_dir);

    // Determine correct LLVM library name by asking llvm-config directly.
    const llvm_lib_name = resolveLLVMLibNameFromConfig(allocator, io, name) catch try allocator.dupe(u8, "LLVM");
    errdefer allocator.free(llvm_lib_name);

    // Resolve the actual path for logging purposes
    const prefix = execCommand(allocator, io, &.{ name, "--prefix" }) catch {
        const name_copy = try allocator.dupe(u8, name);
        return LLVMConfig{
            .include_dir = include_dir,
            .lib_dir = lib_dir,
            .version = version,
            .llvm_config_path = name_copy,
            .llvm_lib_name = llvm_lib_name,
        };
    };
    defer allocator.free(prefix);

    const resolved_path = std.fmt.allocPrint(allocator, "{s}/bin/{s}", .{ prefix, name }) catch {
        const name_copy = try allocator.dupe(u8, name);
        return LLVMConfig{
            .include_dir = include_dir,
            .lib_dir = lib_dir,
            .version = version,
            .llvm_config_path = name_copy,
            .llvm_lib_name = llvm_lib_name,
        };
    };

    return LLVMConfig{
        .include_dir = include_dir,
        .lib_dir = lib_dir,
        .version = version,
        .llvm_config_path = resolved_path,
        .llvm_lib_name = llvm_lib_name,
    };
}

/// Try to detect LLVM from a known installation directory (without llvm-config).
/// This is needed on Windows where Chocolatey's LLVM package doesn't include llvm-config.exe.
/// We probe for include/ and lib/ subdirectories and derive version from clang --version.
fn tryLLVMFromDirectory(allocator: std.mem.Allocator, io: std.Io, llvm_dir: []const u8) !LLVMConfig {
    // Check include dir exists
    const include_dir = std.fmt.allocPrint(allocator, "{s}/include", .{llvm_dir}) catch return error.NotFound;
    errdefer allocator.free(include_dir);
    if (!pathExists(include_dir)) {
        allocator.free(include_dir);
        return error.NotFound;
    }

    // Verify LLVM C API headers exist (Chocolatey LLVM may not include them)
    const llvm_c_header = std.fmt.allocPrint(allocator, "{s}/include/llvm-c/Core.h", .{llvm_dir}) catch return error.NotFound;
    defer allocator.free(llvm_c_header);
    if (!pathExists(llvm_c_header)) {
        std.debug.print("LLVM found at {s} but missing C API headers (llvm-c/Core.h)\n", .{llvm_dir});
        allocator.free(include_dir);
        return error.NotFound;
    }

    // Check lib dir exists
    const lib_dir = std.fmt.allocPrint(allocator, "{s}/lib", .{llvm_dir}) catch return error.NotFound;
    errdefer allocator.free(lib_dir);
    if (!pathExists(lib_dir)) {
        allocator.free(lib_dir);
        return error.NotFound;
    }

    // Try to get version from clang --version (always present).
    // Use "clang.exe" only on Windows; the binary is just "clang" on Linux/macOS.
    const clang_name = if (builtin.os.tag == .windows) "clang.exe" else "clang";
    const clang_path = std.fmt.allocPrint(allocator, "{s}/bin/{s}", .{ llvm_dir, clang_name }) catch return error.NotFound;
    defer allocator.free(clang_path);

    const version = blk: {
        const output = execCommand(allocator, io, &.{ clang_path, "--version" }) catch break :blk try allocator.dupe(u8, "unknown");
        defer allocator.free(output);
        // Parse "clang version X.Y.Z ..." — extract the version number
        if (std.mem.indexOf(u8, output, "clang version ")) |pos| {
            const ver_start = pos + "clang version ".len;
            var ver_end = ver_start;
            while (ver_end < output.len and output[ver_end] != ' ' and output[ver_end] != '\n' and output[ver_end] != '\r') : (ver_end += 1) {}
            break :blk try allocator.dupe(u8, output[ver_start..ver_end]);
        }
        break :blk try allocator.dupe(u8, "unknown");
    };
    errdefer allocator.free(version);

    // Determine lib name by filesystem probe (no llvm-config available here).
    const llvm_lib_name = resolveLLVMLibNameFromDir(allocator, lib_dir, version) catch try allocator.dupe(u8, "LLVM");
    errdefer allocator.free(llvm_lib_name);

    const config_path = try allocator.dupe(u8, llvm_dir);

    return LLVMConfig{
        .include_dir = include_dir,
        .lib_dir = lib_dir,
        .version = version,
        .llvm_config_path = config_path,
        .llvm_lib_name = llvm_lib_name,
    };
}
