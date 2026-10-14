#!/usr/bin/env python3
"""Compile every project-owned public header as an isolated C++20 unit."""

from pathlib import Path
import os
import shutil
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[3]
HEADER_EXTRA_FLAGS = {
    "include/vj/crypto_mbedtls_impl.hpp": [
        "-DVJ_USE_MBEDTLS=1",
        "-Isrc/vendor/mbedtls/include",
        "-Isrc/vendor/mbedtls/library",
    ],
}


def main() -> int:
    compiler = os.environ.get("CXX") or shutil.which("clang++") or "clang++"
    headers = sorted(
        path
        for pattern in ("*.h", "*.hpp")
        for path in (ROOT / "include" / "vj").rglob(pattern)
    )
    failures: list[Path] = []
    for header in headers:
        relative = header.relative_to(ROOT).as_posix()
        extra_flags = HEADER_EXTRA_FLAGS.get(relative, [])
        result = subprocess.run(
            [
                compiler,
                "-std=c++20",
                "-fsyntax-only",
                "-x",
                "c++",
                "-Iinclude",
                "-Isrc",
                "-Ithird_party/vendor/fmt/include",
                "-D_DARWIN_C_SOURCE",
                "-Wno-nested-anon-types",
                "-Wno-gnu-anonymous-struct",
                "-Wno-gnu-designator",
                "-Wno-gnu-label-as-value",
                "-Wno-deprecated-declarations",
                *extra_flags,
                str(header),
            ],
            cwd=ROOT,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.PIPE,
            text=True,
            check=False,
        )
        if result.returncode:
            failures.append(header)
            print(f"FAIL: {relative}")
            print(result.stderr.rstrip())

    print(
        f"PUBLIC_HEADERS={len(headers)} COMPILED={len(headers) - len(failures)} "
        f"SPECIAL_CONTEXT={len(HEADER_EXTRA_FLAGS)} FAILURES={len(failures)}"
    )
    if failures:
        return 1
    print("PASS: all public C++20 header compilation checks")
    return 0


if __name__ == "__main__":
    sys.exit(main())
