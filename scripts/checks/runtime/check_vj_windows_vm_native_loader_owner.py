#!/usr/bin/env python3
"""Verify the Windows VM target owns its linked native-tier loader source."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
BUILD = ROOT / "build/runtime.zig"
SOURCE = 'vj_core_vm.root_module.addCSourceFile(.{ .file = b.path("src/codegen/native_codegen_backend_loader.cpp"), .flags = cpp_flags });'


def validate(build: str) -> None:
    vm_start = build.index("const vj_core_vm = b.addLibrary")
    vm_end = build.index("const vj_core_tools = b.addLibrary", vm_start)
    vm_block = build[vm_start:vm_end]
    if SOURCE not in vm_block:
        raise ValueError("vj_core_vm does not own the native-tier loader source")


def main() -> int:
    build = BUILD.read_text(encoding="utf-8")
    validate(build)
    mutation = build.replace(SOURCE, "", 1)
    try:
        validate(mutation)
    except ValueError:
        print("VJ Windows VM native loader owner: missing-source negative PASS")
    else:
        raise ValueError("checker accepted vj_core_vm without native-tier loader ownership")
    print("VJ Windows VM native loader owner: direct target ownership PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
