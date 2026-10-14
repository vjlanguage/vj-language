#!/usr/bin/env python3
"""Verify the VM event-loop host facade is exported across Windows DLLs."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
HEADER = ROOT / "include/vj/vm_event_loop_host.hpp"
DECLARATION = "VJ_API VjResult vj_vm_drain_event_loop_until_idle(VjVM* vm);"


def main() -> int:
    source = HEADER.read_text(encoding="utf-8")
    if DECLARATION not in source:
        raise ValueError("VM event-loop host declaration is not exported")
    try:
        if DECLARATION not in source.replace(DECLARATION, DECLARATION.removeprefix("VJ_API "), 1):
            raise ValueError
    except ValueError:
        print("VJ Windows VM event-loop host: missing-export negative PASS")
    else:
        raise ValueError("checker accepted VM event-loop host without VJ_API")
    print("VJ Windows VM event-loop host: exported declaration PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
