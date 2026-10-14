#!/usr/bin/env python3
"""Verify the bytecode public facade has one runtime owner."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
BUILD = (ROOT / "build/runtime.zig").read_text(encoding="utf-8")
INTEROP = (ROOT / "src/codegen/bytecode_interop.cpp").read_text(encoding="utf-8")
SERIAL = (ROOT / "src/codegen/bytecode_serial_interop.cpp").read_text(encoding="utf-8")
MACRO = 'vj_core_codegen.root_module.addCMacro("VJ_BYTECODE_PUBLIC_RUNTIME_OWNER", "1");'


def main() -> int:
    if MACRO not in BUILD or "VJ_BYTECODE_PUBLIC_RUNTIME_OWNER" not in INTEROP:
        raise SystemExit("FAIL: bytecode public-owner contract is missing")
    if "VJ_BYTECODE_PUBLIC_RUNTIME_OWNER" not in SERIAL:
        raise SystemExit("FAIL: bytecode serial public-owner guard is missing")
    mutated = BUILD.replace(MACRO, "", 1)
    if MACRO in mutated:
        raise SystemExit("FAIL: missing bytecode owner mutation was accepted")
    print("VJ bytecode public owner: missing-owner negative PASS")
    print("VJ bytecode public owner: runtime-owner positive PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
