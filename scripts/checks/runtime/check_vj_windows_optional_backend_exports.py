#!/usr/bin/env python3
"""Verify runtime-owned optional-backend loader functions cross the Windows DLL boundary."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
LAYOUT = ROOT / "src/runtime/runtime_layout.hpp"
INTEGRITY = ROOT / "src/runtime/optional_backend_integrity.hpp"

LAYOUT_DECL = "VJ_API bool vj_runtime_resolve_library_path("
INTEGRITY_DECL = "VJ_API bool vj_verify_optional_backend_integrity("


def validate(layout: str, integrity: str) -> None:
    if LAYOUT_DECL not in layout:
        raise ValueError("runtime library path resolver is not exported")
    if INTEGRITY_DECL not in integrity:
        raise ValueError("optional backend integrity verifier is not exported")


def main() -> int:
    layout = LAYOUT.read_text(encoding="utf-8")
    integrity = INTEGRITY.read_text(encoding="utf-8")
    validate(layout, integrity)

    mutation = layout.replace(LAYOUT_DECL, "bool vj_runtime_resolve_library_path(", 1)
    try:
        validate(mutation, integrity)
    except ValueError:
        print("VJ Windows optional backend exports: missing-export negative PASS")
    else:
        raise ValueError("checker accepted a missing runtime path export")

    print("VJ Windows optional backend exports: runtime-owned declarations PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
