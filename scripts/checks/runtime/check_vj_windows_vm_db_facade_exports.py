#!/usr/bin/env python3
"""Verify the VM database cleanup facade crosses the Windows DLL boundary."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
HEADER = ROOT / "src/vm/vm_stdlib.hpp"
DECLARATION = "VJ_API void vj_stdlib_db_cleanup(void);"


def validate(header: str) -> None:
    if DECLARATION not in header:
        raise ValueError(f"missing exported VM database facade: {DECLARATION}")


def main() -> int:
    header = HEADER.read_text(encoding="utf-8")
    validate(header)
    mutation = header.replace(DECLARATION, DECLARATION.removeprefix("VJ_API "), 1)
    try:
        validate(mutation)
    except ValueError:
        print("VJ Windows VM database facade: missing-export negative PASS")
    else:
        raise ValueError("checker accepted the VM database facade without VJ_API")
    print("VJ Windows VM database facade: runtime-owned declaration PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
