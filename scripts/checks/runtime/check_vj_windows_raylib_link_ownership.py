#!/usr/bin/env python3
"""Verify the Windows raylib system-library owner stays on the host DLL."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
RUNTIME = ROOT / "build/runtime.zig"


def main() -> int:
    source = RUNTIME.read_text(encoding="utf-8")
    required = (
        'const vj_host_raylib_backend = b.addLibrary',
        'target.result.os.tag == .windows',
        '"opengl32"',
        '"gdi32"',
        '"winmm"',
        '"user32"',
        '"shell32"',
        'vj_host_raylib_backend.root_module.linkSystemLibrary(lib, .{});',
    )
    for phrase in required:
        if phrase not in source:
            raise SystemExit(f"FAIL: raylib Windows link owner missing {phrase}")

    mutated = source.replace('"winmm"', '"removed-winmm"', 1)
    if mutated == source:
        raise SystemExit("FAIL: raylib negative mutation did not apply")
    for phrase in required[2:7]:
        if phrase not in mutated:
            print("VJ Windows raylib link ownership: missing-library negative PASS")
            break
    else:
        raise SystemExit("FAIL: raylib missing-library mutation was accepted")

    print("VJ Windows raylib link ownership: platform-library positive PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
