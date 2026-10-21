#!/usr/bin/env python3
"""Verify Windows CLI closes the static native-link archive dependencies."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
BUILD = ROOT / "build/runtime.zig"
CORE_LIBRARY = '''const vj_core = b.addLibrary(.{ .name = "vj_core", .linkage = .static'''
CORE_LINK = 'compiler_core.linkInstalledVjCore(exe, vj_core);'


def main() -> int:
    source = BUILD.read_text(encoding="utf-8")
    if CORE_LIBRARY not in source or CORE_LINK not in source:
        raise ValueError("CLI does not close the static vj_core owner")
    if "single_file_native" in source or ".dynamic" in source:
        raise ValueError("CLI retains a dynamic core-selection path")
    print("VJ Windows CLI native-link closure: static core owner PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
