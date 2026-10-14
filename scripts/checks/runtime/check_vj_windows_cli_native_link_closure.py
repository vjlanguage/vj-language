#!/usr/bin/env python3
"""Verify Windows CLI closes the static native-link archive dependencies."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
BUILD = ROOT / "build/runtime.zig"
CONTRACT = '''    if (single_file_native or target.result.os.tag == .windows)
        linkStaticVjCoreExternalDependencies(b, exe, target.result, caf_build, use_libsodium, use_re2);'''


def main() -> int:
    source = BUILD.read_text(encoding="utf-8")
    if CONTRACT not in source:
        raise ValueError("Windows CLI does not close static native-link dependencies")
    mutated = CONTRACT.replace(" or target.result.os.tag == .windows", "")
    if CONTRACT not in source.replace(CONTRACT, mutated, 1):
        print("VJ Windows CLI native-link closure: missing-Windows-closure negative PASS")
    else:
        raise ValueError("checker accepted a Windows CLI without native-link closure")
    print("VJ Windows CLI native-link closure: target-owned closure PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
