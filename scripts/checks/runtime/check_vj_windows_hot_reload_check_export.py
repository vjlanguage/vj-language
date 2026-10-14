#!/usr/bin/env python3
"""Verify the hot-reload check facade is exported across the Windows DLL boundary."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
HEADER = ROOT / "include/vj/hot_reload.hpp"
DECLARATION = "VJ_API VjHotReloadStatus vj_hot_reload_check(VjHotReload* hr);"


def validate(source: str) -> None:
    if '#include "vj/platform.hpp"' not in source:
        raise ValueError("hot-reload public facade does not include the platform ABI contract")
    if DECLARATION not in source:
        raise ValueError("hot-reload check facade is missing VJ_API")


def main() -> int:
    source = HEADER.read_text(encoding="utf-8")
    validate(source)
    try:
        validate(source.replace(DECLARATION, DECLARATION.removeprefix("VJ_API "), 1))
    except ValueError:
        print("VJ Windows hot-reload check: missing-export negative PASS")
    else:
        raise ValueError("checker accepted hot-reload check without VJ_API")
    print("VJ Windows hot-reload check: exported declaration PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
