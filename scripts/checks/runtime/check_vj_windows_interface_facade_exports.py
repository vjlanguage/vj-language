#!/usr/bin/env python3
"""Verify VM interface/vtable facades cross the Windows runtime DLL boundary."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
HEADER = ROOT / "include/vj/value.hpp"

DECLARATIONS = (
    "VJ_API VjInterface* vj_interface_new(",
    "VJ_API VjVTable* vj_vtable_new(",
    "VJ_API bool vj_vtable_set_method(",
    "VJ_API void vj_vtable_destroy(",
    "VJ_API const VjVTableEntry* vj_interface_get_method(",
)


def validate(header: str) -> None:
    for declaration in DECLARATIONS:
        if declaration not in header:
            raise ValueError(f"missing exported interface facade: {declaration}")


def main() -> int:
    header = HEADER.read_text(encoding="utf-8")
    validate(header)
    mutation = header.replace(DECLARATIONS[0], DECLARATIONS[0].removeprefix("VJ_API "), 1)
    try:
        validate(mutation)
    except ValueError:
        print("VJ Windows interface facades: missing-export negative PASS")
    else:
        raise ValueError("checker accepted an interface facade without VJ_API")
    print("VJ Windows interface facades: runtime-owned declarations PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
