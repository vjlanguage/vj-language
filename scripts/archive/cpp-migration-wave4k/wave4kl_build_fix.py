#!/usr/bin/env python3
"""Wave 4kl: retarget build.zig project sources from .c to .cpp."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build.zig"

REPLACEMENTS = [
    ("src/platform/platform.c", "src/platform/platform.cpp"),
    ("src/module/module.c", "src/module/module.cpp"),
    ("src/build/build.c", "src/build/build.cpp"),
    ("src/utils/profiler.c", "src/utils/profiler.cpp"),
    ("src/utils/benchmark.c", "src/utils/benchmark.cpp"),
    ("src/package/vjpm.c", "src/package/vjpm.cpp"),
    ("src/tools/vjbuild.c", "src/tools/vjbuild.cpp"),
    ("src/tools/vjc.c", "src/tools/vjc.cpp"),
    ("src/tools/vjfmt.c", "src/tools/vjfmt.cpp"),
    ("src/tools/test_cli.c", "src/tools/test_cli.cpp"),
    ("src/tools/test_coverage.c", "src/tools/test_coverage.cpp"),
    ("src/tools/test_snapshot.c", "src/tools/test_snapshot.cpp"),
    ("src/repl/", "src/repl/"),  # noop anchor
    ("src/docgen/", "src/docgen/"),
    ("src/stdlib/regex.c", "src/stdlib/regex.cpp"),
    ("src/stdlib/collections.c", "src/stdlib/collections.cpp"),
    ("src/stdlib/db.c", "src/stdlib/db.cpp"),
    ("src/stdlib/db_sqlite.c", "src/stdlib/db_sqlite.cpp"),
    ("src/stdlib/db_pool.c", "src/stdlib/db_pool.cpp"),
    ("src/stdlib/json.c", "src/stdlib/json.cpp"),
    ("src/stdlib/io_lib.c", "src/stdlib/io_lib.cpp"),
    ("src/stdlib/array_lib.c", "src/stdlib/array_lib.cpp"),
    ("src/stdlib/time_lib.c", "src/stdlib/time_lib.cpp"),
    ("src/stdlib/stdlib.c", "src/stdlib/stdlib.cpp"),
    ("src/stdlib/string_lib.c", "src/stdlib/string_lib.cpp"),
    ("src/stdlib/math_lib.c", "src/stdlib/math_lib.cpp"),
    ("src/stdlib/path.c", "src/stdlib/path.cpp"),
    ("src/stdlib/http.c", "src/stdlib/http.cpp"),
    ("src/stdlib/xml.c", "src/stdlib/xml.cpp"),
    ("src/stdlib/testing.c", "src/stdlib/testing.cpp"),
    ("src/stdlib/crypto.c", "src/stdlib/crypto.cpp"),
    ("src/stdlib/crypto_jwt.c", "src/stdlib/crypto_jwt.cpp"),
    ("src/stdlib/crypto_mbedtls.c", "src/stdlib/crypto_mbedtls.cpp"),
    ("src/stdlib/crypto_third_party.c", "src/stdlib/crypto_third_party.cpp"),
    ("src/stdlib/logging.c", "src/stdlib/logging.cpp"),
    ('b.fmt("src/repl/{s}.c"', 'b.fmt("src/repl/{s}.cpp"'),
    ('b.fmt("src/docgen/{s}.c"', 'b.fmt("src/docgen/{s}.cpp"'),
]

HELPERS = '''
fn addCompilerCoreRepl(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    const modules = [_][]const u8{
        "repl", "linenoise", "repl_completion", "repl_highlight",
        "repl_help", "repl_session", "repl_magic",
    };
    for (modules) |mod| {
        exe.addCSourceFile(.{ .file = b.path(b.fmt("src/repl/{s}.cpp", .{mod})), .flags = cpp_flags });
    }
    exe.linkSystemLibrary("c++");
}

fn addCompilerCoreDocgen(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
    comptime with_main: bool,
) void {
    if (with_main) {
        exe.addCSourceFile(.{ .file = b.path("src/docgen/docgen_main.cpp"), .flags = cpp_flags });
    }
    for (&[_][]const u8{ "docgen", "docgen_html", "docgen_output" }) |mod| {
        exe.addCSourceFile(.{ .file = b.path(b.fmt("src/docgen/{s}.cpp", .{mod})), .flags = cpp_flags });
    }
    exe.linkSystemLibrary("c++");
}

fn addCompilerCorePlatform(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    exe.addCSourceFile(.{ .file = b.path("src/platform/platform.cpp"), .flags = cpp_flags });
    exe.linkSystemLibrary("c++");
}

fn addCompilerCoreModule(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    exe.addCSourceFile(.{ .file = b.path("src/module/module.cpp"), .flags = cpp_flags });
    exe.linkSystemLibrary("c++");
}

fn addCompilerCoreBuildSystem(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    exe.addCSourceFile(.{ .file = b.path("src/build/build.cpp"), .flags = cpp_flags });
    exe.linkSystemLibrary("c++");
}

fn addCompilerCoreProfiler(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    exe.addCSourceFile(.{ .file = b.path("src/utils/profiler.cpp"), .flags = cpp_flags });
    exe.linkSystemLibrary("c++");
}

fn addCompilerCoreStdlibNative(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    const modules = [_][]const u8{
        "regex", "collections", "db", "db_sqlite", "json", "io_lib",
        "array_lib", "time_lib",
    };
    for (modules) |mod| {
        exe.addCSourceFile(.{ .file = b.path(b.fmt("src/stdlib/{s}.cpp", .{mod})), .flags = cpp_flags });
    }
    exe.linkSystemLibrary("c++");
}

fn addCompilerCoreStdlibNativeExtended(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    addCompilerCoreStdlibNative(b, exe, cpp_flags);
    for (&[_][]const u8{ "stdlib", "string_lib", "math_lib", "path", "http", "xml", "testing", "db_pool" }) |mod| {
        exe.addCSourceFile(.{ .file = b.path(b.fmt("src/stdlib/{s}.cpp", .{mod})), .flags = cpp_flags });
    }
}

'''


def inject_helpers(text: str) -> str:
    if "fn addCompilerCoreRepl(" in text:
        return text
    anchor = "fn addCompilerCoreRuntimeMemOpt("
    end = text.find("\n\n// Get platform-specific libraries", text.find(anchor))
    return text[:end] + HELPERS + text[end:]


def apply_replacements(text: str) -> str:
    for old, new in REPLACEMENTS:
        if old.endswith("/"):
            continue
        text = text.replace(old, new)
    return text


def fix_flags(text: str) -> str:
    """Use cpp_flags when compiling project .cpp via addCSourceFile."""
    text = re.sub(
        r'(\.file = b\.path\("src/(platform|module|build|utils|package|tools|stdlib)/[^"]+\.cpp"\), )\.flags = c_flags',
        r"\1.flags = cpp_flags",
        text,
    )
    text = re.sub(
        r'(\.file = b\.path\(b\.fmt\("src/(repl|docgen)/\{s\}\.cpp", \.\{mod\}\)\), )\.flags = c_flags',
        r"\1.flags = cpp_flags",
        text,
    )
    return text


def strip_repl_c_fallback(text: str) -> str:
    text = text.replace(
        """    if (use_cpp_repl) {
        inline for (repl_modules) |mod| {
            exe.addCSourceFile(.{
                .file = b.path(b.fmt("src/repl/{s}.cpp", .{mod})),
                .flags = cpp_flags,
            });
        }
        exe.linkSystemLibrary("c++");
    }else {
        inline for (repl_modules) |mod| {
            exe.addCSourceFile(.{
                .file = b.path(b.fmt("src/repl/{s}.cpp", .{mod})),
                .flags = c_flags,
            });
        }
    }""",
        "    addCompilerCoreRepl(b, exe, cpp_flags);",
    )
    return text


def strip_docgen_c_fallback(text: str) -> str:
    for var, with_main in (
        ("test_docgen_exe", False),
        ("vjdoc_exe", True),
    ):
        old_if = f"""    if (use_cpp_docgen) {{
        inline for (docgen_engine_modules) |mod| {{"""
        # handle both module list names separately below
    return text


def main() -> None:
    text = BUILD.read_text()
    text = inject_helpers(text)
    text = apply_replacements(text)
    text = fix_flags(text)
    text = strip_repl_c_fallback(text)
    BUILD.write_text(text)
    print("Updated build.zig")


if __name__ == "__main__":
    main()
