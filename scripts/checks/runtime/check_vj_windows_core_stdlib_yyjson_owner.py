#!/usr/bin/env python3
"""Verify Windows vj_core_stdlib owns the yyjson implementation it uses."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
BUILD = ROOT / "build/runtime.zig"

SOURCE = 'vj_core_stdlib.root_module.addCSourceFile(.{ .file = b.path("src/vendor/yyjson/src/yyjson.c"), .flags = c_flags });'


def validate(build: str) -> None:
    block = build.split('const vj_core_stdlib = b.addLibrary(', 1)[1]
    if SOURCE not in block:
        raise ValueError("Windows vj_core_stdlib does not own yyjson.c")


def main() -> int:
    build = BUILD.read_text(encoding="utf-8")
    validate(build)
    mutation = build.replace(SOURCE, "", 1)
    try:
        validate(mutation)
    except ValueError:
        print("VJ Windows core stdlib yyjson owner: missing-source negative PASS")
    else:
        raise ValueError("checker accepted vj_core_stdlib without yyjson.c")
    print("VJ Windows core stdlib yyjson owner: direct implementation PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
