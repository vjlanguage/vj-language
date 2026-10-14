#!/usr/bin/env python3
"""Verify typed collection VM facades are exported by the runtime owner."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
HEADER = ROOT / "src/vm/vm_stdlib.hpp"

DECLARATIONS = (
    "VJ_API struct VjMap* vj_stdlib_typed_map_resolve(VjValue handle);",
    "VJ_API struct VjSet* vj_stdlib_typed_set_resolve(VjValue handle);",
)


def validate(header: str) -> None:
    for declaration in DECLARATIONS:
        if declaration not in header:
            raise ValueError(f"missing exported collection facade: {declaration}")


def main() -> int:
    header = HEADER.read_text(encoding="utf-8")
    validate(header)
    mutation = header.replace(DECLARATIONS[0], DECLARATIONS[0].removeprefix("VJ_API "), 1)
    try:
        validate(mutation)
    except ValueError:
        print("VJ Windows VM collections facades: missing-export negative PASS")
    else:
        raise ValueError("checker accepted a collection facade without VJ_API")
    print("VJ Windows VM collections facades: runtime-owned declarations PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
