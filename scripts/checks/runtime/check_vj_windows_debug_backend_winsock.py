#!/usr/bin/env python3
"""Verify the debug backend owns its Windows Winsock link dependency."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
BUILD = ROOT / "build/runtime.zig"

CONTRACT = '''    if (target.result.os.tag == .windows) {
        vj_debug_backend.root_module.linkSystemLibrary("ws2_32", .{});
    }'''


def validate(source: str) -> None:
    if CONTRACT not in source:
        raise ValueError("vj_debug_backend is missing its Windows ws2_32 link owner")


def main() -> int:
    source = BUILD.read_text(encoding="utf-8")
    validate(source)
    try:
        validate(source.replace(CONTRACT, "", 1))
    except ValueError:
        print("VJ Windows debug backend Winsock: missing-link negative PASS")
    else:
        raise ValueError("checker accepted debug backend without ws2_32")
    print("VJ Windows debug backend Winsock: target-owned link PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
