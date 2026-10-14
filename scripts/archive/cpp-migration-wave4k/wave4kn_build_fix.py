#!/usr/bin/env python3
"""Wave 4kn: update build.zig for C++ benchmarks."""

from __future__ import annotations

import re
from pathlib import Path

BUILD = Path(__file__).resolve().parents[1] / "build.zig"

BLOCK_RE = re.compile(
    r"(?P<indent>\s*)(?P<exe>\w+)\.addCSourceFiles\(\.\{\s*"
    r"\.files = &\.\{(?P<files>[^}]*)\},\s*"
    r"\.flags = (?P<flags>c_flags|getPlatformFlags\(target\.result\)),\s*\}\);",
    re.S,
)


def parse_files(body: str) -> list[str]:
    out: list[str] = []
    for line in body.splitlines():
        line = line.strip()
        if not line or line.startswith("//"):
            continue
        m = re.match(r'"(?P<path>[^"]+)"', line.rstrip(","))
        if m:
            out.append(m.group("path"))
    return out


def format_files(files: list[str], indent: str) -> str:
    inner = f"{indent}    "
    return "\n".join(f'{inner}"{f}",' for f in files)


def upgrade_benchmark_only_blocks(text: str) -> str:
    def repl(m: re.Match[str]) -> str:
        files = parse_files(m.group("files"))
        if not files:
            return m.group(0)
        if not all(f.startswith("benchmarks/") and f.endswith(".cpp") for f in files):
            return m.group(0)
        indent = m.group("indent")
        exe = m.group("exe")
        files_block = format_files(files, indent)
        return (
            f"{indent}{exe}.addCSourceFiles(.{{\n\n"
            f"{indent}    .files = &.{{\n\n"
            f"{files_block}\n\n"
            f"{indent}    }},\n\n"
            f"{indent}    .flags = cpp_flags,\n\n"
            f"{indent}}});\n"
            f"{indent}{exe}.linkSystemLibrary(\"c++\");"
        )

    return BLOCK_RE.sub(repl, text)


def main() -> None:
    text = BUILD.read_text()

    text = re.sub(r'"benchmarks/([^"]+)\.c"', r'"benchmarks/\1.cpp"', text)
    text = re.sub(
        r'b\.path\("benchmarks/([^"]+)\.c"\)',
        r'b.path("benchmarks/\1.cpp")',
        text,
    )

    # runtime_bench: benchmark harness on C++20 release flags
    text = text.replace(
        """    runtime_bench_exe.addCSourceFiles(.{
        .files = &.{
            "benchmarks/runtime_bench.cpp",
        },
        .flags = &.{
            "-std=c11",
            "-Wall",
            "-Wextra",
            "-O3",
            "-march=native",
        },
    });""",
        """    const runtime_bench_harness_flags = [_][]const u8{
        "-std=c++20",
        "-Wall",
        "-Wextra",
        "-O3",
        "-march=native",
        "-Wno-nested-anon-types",
        "-Wno-gnu-anonymous-struct",
        "-Wno-gnu-designator",
    };
    runtime_bench_exe.addCSourceFile(.{
        .file = b.path("benchmarks/runtime_bench.cpp"),
        .flags = &runtime_bench_harness_flags,
    });
    runtime_bench_exe.linkSystemLibrary("c++");""",
    )

    # bench-opt: harness only on cpp_flags (codegen via helpers)
    text = text.replace(
        """    bench_exe.addCSourceFiles(.{
        .files = &.{
            "benchmarks/bench_main.cpp",
            "benchmarks/opt_bench.cpp",
            // src/codegen/constant_fold.c added conditionally below (cpp20_codegen_passes3 flag)
            // src/codegen/dce.c added conditionally below (cpp20_codegen_passes3 flag)
            // src/codegen/copy_prop.c added conditionally below (cpp20_codegen_passes flag)
            // src/codegen/strength_reduce.c added conditionally below (cpp20_codegen_passes flag)
            // src/codegen/bc_peephole.c added conditionally below (cpp20_codegen_passes2 flag)
            // src/codegen/tail_call.c added conditionally below (cpp20_codegen_passes flag)
            // src/codegen/inline.c added conditionally below (cpp20_codegen_passes2 flag)
            // src/codegen/devirt.c added conditionally below (cpp20_codegen_passes2 flag)
        },
        .flags = getPlatformFlags(target.result),
    });""",
        """    bench_exe.addCSourceFiles(.{
        .files = &.{
            "benchmarks/bench_main.cpp",
            "benchmarks/opt_bench.cpp",
            // src/codegen/constant_fold.c added conditionally below (cpp20_codegen_passes3 flag)
            // src/codegen/dce.c added conditionally below (cpp20_codegen_passes3 flag)
            // src/codegen/copy_prop.c added conditionally below (cpp20_codegen_passes flag)
            // src/codegen/strength_reduce.c added conditionally below (cpp20_codegen_passes flag)
            // src/codegen/bc_peephole.c added conditionally below (cpp20_codegen_passes2 flag)
            // src/codegen/tail_call.c added conditionally below (cpp20_codegen_passes flag)
            // src/codegen/inline.c added conditionally below (cpp20_codegen_passes2 flag)
            // src/codegen/devirt.c added conditionally below (cpp20_codegen_passes2 flag)
        },
        .flags = cpp_flags,
    });
    bench_exe.linkSystemLibrary("c++");""",
    )

    text = upgrade_benchmark_only_blocks(text)

    BUILD.write_text(text)
    print("Updated build.zig for Wave 4kn")


if __name__ == "__main__":
    main()
