#!/usr/bin/env python3
"""Verify VM execution wrappers inherit the Windows DLL ABI contract."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
HEADER = ROOT / "include/vj/vm.hpp"
INTEROP = ROOT / "src/vm/vm_execution_interop.cpp"
DECLARATIONS = (
    "VJ_API VjResult vj_vm_run(VjVM* vm);",
    "VJ_API VjResult vj_vm_step(VjVM* vm);",
)


def validate(header: str, interop: str) -> None:
    for declaration in DECLARATIONS:
        if declaration not in header:
            raise ValueError(f"missing exported VM execution declaration: {declaration}")
    if '#include "vj/vm.hpp"' not in interop:
        raise ValueError("VM execution interop does not include the public VM facade header")


def main() -> int:
    header = HEADER.read_text(encoding="utf-8")
    interop = INTEROP.read_text(encoding="utf-8")
    validate(header, interop)
    try:
        validate(header.replace(DECLARATIONS[0], DECLARATIONS[0].removeprefix("VJ_API "), 1), interop)
    except ValueError:
        pass
    else:
        raise ValueError("checker accepted VM execution declaration without VJ_API")
    try:
        validate(header, interop.replace('#include "vj/vm.hpp"\n', "", 1))
    except ValueError:
        print("VJ Windows VM execution facades: missing-export/include negatives PASS")
    else:
        raise ValueError("checker accepted VM execution interop without public facade include")
    print("VJ Windows VM execution facades: runtime-owned declarations PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
