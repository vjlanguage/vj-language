#!/usr/bin/env python3
"""Verify that each native shared runtime has exactly one WebSocket provider."""

from __future__ import annotations

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
COMPILER_CORE = ROOT / "build/compiler_core.zig"
RUNTIME_BUILD = ROOT / "build/runtime.zig"
DEPENDENCIES = ROOT / "build/dependencies.zig"
UNAVAILABLE_SOURCE = "src/vm/net_backend_ws_unavailable.cpp"


def validate_contract(compiler_core: str, runtime_build: str, dependencies: str) -> None:
    if UNAVAILABLE_SOURCE in compiler_core:
        raise ValueError("native-link sources still embed the unavailable WS provider")
    if runtime_build.count("vj_native_link_shared_lib.root_module.linkLibrary(net_backend_lib)") != 1:
        raise ValueError("shared native runtime must link exactly one network backend archive")
    if dependencies.count('"src/vm/net_backend_ws_interop.cpp"') != 1:
        raise ValueError("network backend archive must own exactly one WS interop provider")


def require_rejected(label: str, compiler_core: str, runtime_build: str, dependencies: str) -> None:
    try:
        validate_contract(compiler_core, runtime_build, dependencies)
    except ValueError:
        return
    raise ValueError(f"negative fixture was accepted: {label}")


def main() -> int:
    compiler_core = COMPILER_CORE.read_text(encoding="utf-8")
    runtime_build = RUNTIME_BUILD.read_text(encoding="utf-8")
    dependencies = DEPENDENCIES.read_text(encoding="utf-8")
    validate_contract(compiler_core, runtime_build, dependencies)

    require_rejected(
        "duplicate unavailable provider",
        compiler_core + f'\n    b.path("{UNAVAILABLE_SOURCE}")\n',
        runtime_build,
        dependencies,
    )
    require_rejected(
        "missing backend provider",
        compiler_core,
        runtime_build.replace(
            "vj_native_link_shared_lib.root_module.linkLibrary(net_backend_lib)",
            "",
        ),
        dependencies,
    )

    if (ROOT / UNAVAILABLE_SOURCE).exists():
        raise ValueError(f"retired duplicate provider still exists: {UNAVAILABLE_SOURCE}")

    print("VJ network WS provider: single backend owner PASS")
    print("VJ network WS provider: duplicate and missing provider negatives PASS")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError) as error:
        print(f"ERROR: {error}", file=sys.stderr)
        raise SystemExit(1)
