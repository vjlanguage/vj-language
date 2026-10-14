#!/usr/bin/env python3
"""Verify VM global wrappers inherit the Windows DLL ABI contract."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
HEADER = ROOT / "include/vj/vm.hpp"
INTEROP = ROOT / "src/vm/vm_globals_interop.cpp"
DECLARATIONS = (
    "VJ_API bool vj_vm_define_global(VjVM* vm, const char* name, VjValue value);",
    "VJ_API bool vj_vm_get_global(VjVM* vm, const char* name, VjValue* value);",
    "VJ_API bool vj_vm_set_global(VjVM* vm, const char* name, VjValue value);",
)


def validate(header: str, interop: str) -> None:
    for declaration in DECLARATIONS:
        if declaration not in header:
            raise ValueError(f"missing exported VM globals declaration: {declaration}")
    if '#include "vj/vm.hpp"' not in interop:
        raise ValueError("VM globals interop does not include the public VM facade header")


def main() -> int:
    header = HEADER.read_text(encoding="utf-8")
    interop = INTEROP.read_text(encoding="utf-8")
    validate(header, interop)
    mutation = header.replace(DECLARATIONS[0], DECLARATIONS[0].removeprefix("VJ_API "), 1)
    try:
        validate(mutation, interop)
    except ValueError:
        print("VJ Windows VM globals facades: missing-export negative PASS")
    else:
        raise ValueError("checker accepted a VM globals facade without VJ_API")
    print("VJ Windows VM globals facades: runtime-owned declarations PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
