#!/usr/bin/env python3
"""Verify the Windows CLI links compiler internals as a static core."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
BUILD = ROOT / "build/runtime.zig"
STATIC_CONTRACT = '''        .linkage = if (single_file_native or target.result.os.tag == .windows or
            (l5_sanitizer_minimal and target.result.os.tag == .windows)) .static else .dynamic,'''
CLI_DLL_MACRO = 'if (target.result.os.tag == .windows) exe.root_module.addCMacro("VJ_USE_DLL", "1");'


def validate(source: str) -> None:
    if STATIC_CONTRACT not in source:
        raise ValueError("Windows vj_core is not static for the CLI internal-symbol owner")
    if CLI_DLL_MACRO in source:
        raise ValueError("Windows static CLI still defines the DLL import macro")


def main() -> int:
    source = BUILD.read_text(encoding="utf-8")
    validate(source)
    try:
        validate(source.replace(STATIC_CONTRACT, STATIC_CONTRACT.replace(
            "target.result.os.tag == .windows or\n", ""), 1))
    except ValueError:
        print("VJ Windows CLI core linkage: static-owner negative PASS")
    else:
        raise ValueError("checker accepted a non-static Windows CLI core")
    try:
        validate(source + CLI_DLL_MACRO)
    except ValueError:
        print("VJ Windows CLI core linkage: DLL-macro negative PASS")
    else:
        raise ValueError("checker accepted the DLL import macro on the static CLI")
    print("VJ Windows CLI core linkage: static owner PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
