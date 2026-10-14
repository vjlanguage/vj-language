#!/usr/bin/env python3
"""Verify Windows vj_core owns the SQLite implementation it compiles against."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
BUILD = ROOT / "build/runtime.zig"

INCLUDE = 'vj_core.root_module.addIncludePath(b.path("src/vendor/sqlite/amalgamation"));'
SOURCE = 'vj_core.root_module.addCSourceFile(.{ .file = b.path("src/vendor/sqlite/amalgamation/sqlite3.c"), .flags = c_flags });'


def validate(build: str) -> None:
    windows_block = build.split('if (target.result.os.tag == .windows) {', 1)[1]
    if INCLUDE not in windows_block or SOURCE not in windows_block:
        raise ValueError("Windows vj_core does not own its SQLite implementation")


def main() -> int:
    build = BUILD.read_text(encoding="utf-8")
    validate(build)

    mutation = build.replace(SOURCE, "", 1)
    try:
        validate(mutation)
    except ValueError:
        print("VJ Windows vj_core SQLite owner: missing-source negative PASS")
    else:
        raise ValueError("checker accepted Windows vj_core without sqlite3.c")

    print("VJ Windows vj_core SQLite owner: direct implementation PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
