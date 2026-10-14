#!/usr/bin/env python3
"""Generate compile_commands.json from Zig's real verbose C/C++ commands."""

from __future__ import annotations

import json
import os
import shlex
import subprocess
import tempfile
from pathlib import Path


ROOT = Path(__file__).resolve().parent.parent.parent.parent
OUTPUT = ROOT / "compile_commands.json"
SOURCE_SUFFIXES = {".c", ".cc", ".cpp", ".cxx", ".mm"}


def is_source(token: str) -> bool:
    path = Path(token)
    return path.suffix in SOURCE_SUFFIXES and path.is_absolute() and path.is_file()


def normalize_generated_paths(arguments: list[str]) -> list[str]:
    stable_caf = ROOT / ".zig-cache/o/7cee664066d78d6c6e6814e05267c144/caf_gen_include"
    return [
        str(stable_caf) if "caf_gen_include" in token else token
        for token in arguments
    ]


def useful_common_flags(tokens: list[str]) -> list[str]:
    """Keep compile flags from the target tail; discard linker/output flags."""
    result: list[str] = []
    takes_value = {"-I", "-isystem", "-iquote", "-include", "-F"}
    i = 0
    while i < len(tokens):
        token = tokens[i]
        if token == "-isystem":
            i += 2
            continue
        if token in takes_value and i + 1 < len(tokens):
            result.extend((token, tokens[i + 1]))
            i += 2
            continue
        if (
            token.startswith(("-I", "-D", "-U", "-std=", "-W", "-m"))
            or (token.startswith("-O") and token != "-ODebug")
            or token in {"-pthread", "-fno-exceptions", "-fno-rtti"}
        ):
            result.append(token)
        i += 1
    return result


def extract_commands(output: str) -> dict[str, list[str]]:
    entries: dict[str, list[str]] = {}
    for line in output.splitlines():
        if " zig build-" not in line and not line.startswith("/opt/"):
            continue
        try:
            tokens = shlex.split(line)
        except ValueError:
            continue
        if not any(token in {"build-lib", "build-exe", "build-obj"} for token in tokens):
            continue

        groups: list[tuple[list[str], list[str]]] = []
        target_tail: list[str] = []
        i = 0
        last_source_end = 0
        while i < len(tokens):
            if tokens[i] != "-cflags":
                i += 1
                continue
            i += 1
            flags: list[str] = []
            while i < len(tokens) and tokens[i] != "--":
                flags.append(tokens[i])
                i += 1
            if i >= len(tokens):
                break
            i += 1
            sources: list[str] = []
            while i < len(tokens) and tokens[i] != "-cflags":
                if is_source(tokens[i]):
                    sources.append(tokens[i])
                else:
                    target_tail.append(tokens[i])
                i += 1
            if sources:
                groups.append((flags, sources))
                last_source_end = i

        if not groups:
            continue

        common = useful_common_flags(target_tail)
        for group_flags, sources in groups:
            for source in sources:
                compiler = "/opt/homebrew/opt/llvm@18/bin/clang++"
                if Path(source).suffix == ".c":
                    compiler = "/opt/homebrew/opt/llvm@18/bin/clang"
                args = normalize_generated_paths([compiler, *group_flags, *common, "-fsyntax-only", source])
                entries[source] = args
    return entries


def add_project_fallbacks(entries: dict[str, list[str]]) -> None:
    """Cover project C++ files not selected by the default Zig target."""
    common = [
        "/opt/homebrew/opt/llvm@18/bin/clang++",
        "-std=c++20",
        "-Wall",
        "-Wextra",
        "-Wpedantic",
        "-D_DARWIN_C_SOURCE",
        "-DVJ_USE_LIBSODIUM=1",
        "-DVJ_USE_MBEDTLS=1",
        "-I",
        str(ROOT / "include"),
        "-I",
        str(ROOT / "src"),
        "-I",
        str(ROOT / "tests"),
        "-I",
        str(ROOT / "third_party/vendor/fmt/include"),
        "-I",
        str(ROOT / "third_party/vendor"),
        "-I",
        str(ROOT / "src/vendor/mbedtls/include"),
        "-I",
        str(ROOT / "src/vendor/libsodium/zig-out/include"),
        "-I",
        str(ROOT / "third_party/vendor/cmark-gfm/src"),
        "-I",
        str(ROOT / "third_party/vendor/cmark-gfm/src"),
        "-I",
        str(ROOT / "third_party/vendor/doctest"),
    ]
    for root in (ROOT / "include/vj", ROOT / "src", ROOT / "tests"):
        for path in root.rglob("*.cpp"):
            if "/vendor/" in str(path) or "/third_party/" in str(path):
                continue
            absolute = str(path.resolve())
            if absolute not in entries:
                flags = list(common)
                if "crypto" in path.name or "crypto" in str(path.parent) or path.name == "vm_stdlib_bytes.cpp":
                    flags.extend(
                        [
                            "-DVJ_USE_LIBSODIUM=1",
                            "-DVJ_USE_MBEDTLS=1",
                            "-I",
                            str(ROOT / "src/vendor/mbedtls/include"),
                            "-I",
                            str(ROOT / "src/vendor/libsodium/zig-out/include"),
                        ]
                    )
                if path.name == "mailbox_bridge.cpp":
                    flags.append("-DVJ_HAS_CAF=1")
                    flags.extend(
                        [
                            "-I",
                            str(ROOT / "third_party/vendor/actor-framework/libcaf_core"),
                            "-I",
                            str(ROOT / ".zig-cache/o/7cee664066d78d6c6e6814e05267c144/caf_gen_include"),
                        ]
                    )
                entries[absolute] = [*flags, "-fsyntax-only", absolute]


def main() -> int:
    with tempfile.TemporaryDirectory(prefix="vj-compile-db-") as cache_dir, tempfile.TemporaryDirectory(
        prefix="vj-global-compile-db-"
    ) as global_cache_dir:
        completed = subprocess.run(
            [
                "zig",
                "build",
                "--verbose",
                "--cache-dir",
                cache_dir,
                "--global-cache-dir",
                global_cache_dir,
            ],
            cwd=ROOT,
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            check=False,
        )
    if completed.returncode != 0:
        print(completed.stdout, end="")
        return completed.returncode

    entries = extract_commands(completed.stdout)
    add_project_fallbacks(entries)
    database = [
        {"directory": str(ROOT), "file": source, "arguments": arguments}
        for source, arguments in sorted(entries.items())
    ]
    OUTPUT.write_text(json.dumps(database, indent=2) + "\n", encoding="utf-8")
    print(f"Generated {OUTPUT} with {len(database)} compile entries")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
