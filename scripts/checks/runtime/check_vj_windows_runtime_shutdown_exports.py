#!/usr/bin/env python3
"""Verify runtime shutdown controls cross the Windows DLL boundary."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
HEADER = ROOT / "include/vj/runtime_shutdown.hpp"

DECLARATIONS = (
    "VJ_API void vj_runtime_install_shutdown_handlers(void);",
    "VJ_API bool vj_runtime_shutdown_requested(void);",
    "VJ_API void vj_runtime_clear_shutdown_request(void);",
    "VJ_API int vj_runtime_shutdown_wakeup_fd(void);",
)


def validate(header: str) -> None:
    for declaration in DECLARATIONS:
        if declaration not in header:
            raise ValueError(f"missing exported shutdown declaration: {declaration}")


def main() -> int:
    header = HEADER.read_text(encoding="utf-8")
    validate(header)
    mutation = header.replace(DECLARATIONS[1], DECLARATIONS[1].removeprefix("VJ_API "), 1)
    try:
        validate(mutation)
    except ValueError:
        print("VJ Windows runtime shutdown exports: missing-export negative PASS")
    else:
        raise ValueError("checker accepted a shutdown API without VJ_API")
    print("VJ Windows runtime shutdown exports: runtime-owned declarations PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
