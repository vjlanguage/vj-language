#!/usr/bin/env python3
"""Verify VJ C-linkage bridges and foreign-host embedding boundaries."""

from __future__ import annotations

import os
from pathlib import Path
import subprocess


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/design/vj-runtime-c-abi-embedding-foreign-host-contract-2026-08-31.md"
RUNTIME_HEADER = ROOT / "include/vj/runtime.hpp"
VM_HEADER = ROOT / "include/vj/vm.hpp"
CORE_ABI_HEADER = ROOT / "include/vj/vj_core_abi.hpp"
WORKFLOW_HEADERS = [
    ROOT / "include/vj/workflow.hpp",
    ROOT / "include/vj/workflow_runtime.hpp",
    ROOT / "include/vj/workflow_vm.hpp",
    ROOT / "include/vj/workflow_native.hpp",
    ROOT / "include/vj/workflow_artifact.hpp",
    ROOT / "include/vj/workflow_state_store.hpp",
    ROOT / "include/vj/workflow_digest.hpp",
]
FFI_SOURCE = ROOT / "src/runtime/ffi.cpp"


def run(command: list[str], environment: dict[str, str]) -> subprocess.CompletedProcess[str]:
    if command[:2] == ["zig", "build"]:
        command = [str(ROOT / "scripts/maintenance/vj_build.sh"), *command[2:]]
    return subprocess.run(command, cwd=ROOT, env=environment, capture_output=True, text=True)


def require_success(result: subprocess.CompletedProcess[str], label: str) -> str:
    output = result.stdout + result.stderr
    if result.returncode != 0:
        raise RuntimeError(f"{label} failed (rc={result.returncode}):\n{output}")
    return output


def assert_static_contract() -> None:
    required = {
        CONTRACT: (
            "Every exported function",
            "Move-only in `RuntimeGuard`",
            "No callback may throw",
            "fail-closed invalid-input paths",
        ),
        RUNTIME_HEADER: ("extern \"C\"", "vj_runtime_init", "vj_runtime_shutdown"),
        VM_HEADER: ("extern \"C\"", "vj_vm_create", "vj_vm_load_bytes", "vj_vm_run"),
        CORE_ABI_HEADER: ("extern \"C\"", "vj_core_abi_version"),
        FFI_SOURCE: ('#include "vj/vm.hpp"', "vj_vm_register_native"),
    }
    for header in WORKFLOW_HEADERS:
        required[header] = ("extern \"C\"", "VJ_API")
    for path, anchors in required.items():
        source = path.read_text(encoding="utf-8")
        missing = [anchor for anchor in anchors if anchor not in source]
        if missing:
            raise RuntimeError(f"{path} missing C ABI/embedding anchors: {missing}")


def exported_names(library: Path) -> set[str]:
    result = subprocess.run(["nm", "-gU", str(library)], cwd=ROOT, capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError(f"nm failed for {library}:\n{result.stdout}{result.stderr}")
    return {line.split()[-1] for line in result.stdout.splitlines() if line.split()}


def assert_unmangled_symbols(artifact_root: Path) -> None:
    libraries = sorted((artifact_root / "lib").glob("libvj_*.dylib"))
    if not libraries:
        libraries = sorted((artifact_root / "lib").glob("libvj_*.a"))
    if not libraries:
        raise RuntimeError(f"no VJ runtime libraries found under {artifact_root / 'lib'}")

    expected = {
        "vj_core_abi_version",
        "vj_runtime_init",
        "vj_runtime_shutdown",
        "vj_vm_create",
        "vj_vm_destroy",
        "vj_vm_load_bytes",
        "vj_vm_run",
        "vj_workflow_runtime_create",
        "vj_workflow_native_instance_create",
    }
    all_symbols = set().union(*(exported_names(library) for library in libraries))
    normalized = {symbol[1:] if symbol.startswith("_") else symbol for symbol in all_symbols}
    missing = sorted(expected - normalized)
    if missing:
        raise RuntimeError(f"built libraries are missing unmangled C ABI symbols: {missing}")

    mangled = [
        symbol
        for symbol in all_symbols
        if symbol.startswith("__Z")
        and not symbol.startswith("__ZN")
        and any(name in symbol for name in expected)
    ]
    if mangled:
        raise RuntimeError(f"built libraries still export C ABI names with C++ mangling: {mangled}")


def main() -> int:
    assert_static_contract()
    environment = dict(os.environ)
    artifact = Path(environment.get("VJ_ARTIFACT_ROOT", ""))
    if not (artifact / "bin/vj").is_file():
        raise SystemExit("VJ_ARTIFACT_ROOT/bin/vj is required")

    assert_unmangled_symbols(artifact)
    require_success(run(["zig", "build", "test-cpp20-public-api"], environment), "C++20 public API")
    vm_output = require_success(run(["zig", "build", "test-cpp20-vm"], environment), "VM embedding host")
    if "187/187 tests" not in vm_output:
        raise RuntimeError(f"VM embedding host did not report its complete positive/negative suite:\n{vm_output}")

    native_environment = dict(environment)
    native_environment["VJ_VM_NATIVE_TIER"] = "1"
    require_success(run(["zig", "build", "test-cpp20-runtime"], native_environment), "native-tier runtime host")
    print("vj C ABI/embedding/foreign-host contract: PASS (unmangled bridges, fail-closed VM host, native-tier host evidence)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
