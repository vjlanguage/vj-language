#!/usr/bin/env python3
"""Verify GC and resource ownership on the maintained component runtime."""
from __future__ import annotations
import os
from pathlib import Path
import subprocess
ROOT = Path(__file__).resolve().parents[3]
def run(command: list[str], environment: dict[str, str]) -> str:
    if command[:2] == ["zig", "build"]:
        command = [str(ROOT / "scripts/maintenance/vj_build.sh"), *command[2:]]
    result = subprocess.run(command, cwd=ROOT, env=environment, capture_output=True, text=True)
    output = result.stdout + result.stderr
    if result.returncode:
        raise RuntimeError(f"command failed (rc={result.returncode}):\n{output}")
    return output
def assert_current_owner() -> None:
    anchors = {
        ROOT / "engine/cpp/include/vj/component_heap.hpp": ("class ComponentHeap", "bind_references"),
        ROOT / "engine/cpp/include/vj/value_store.hpp": ("trace_root_sources", "prepare_collection", "sweep_traced"),
        ROOT / "engine/cpp/include/vj/component_job_frames.hpp": ("class CollectionLease", "freeze()"),
        ROOT / "engine/cpp/include/vj/component_job_scheduler.hpp": ("CollectionLease", "bool cancel(", "root_source"),
        ROOT / "tests/doctest/engine/component_job_gc_test.cpp": ("ensure_function_plan", "trace_root_sources", "sweep_traced"),
    }
    for path, required in anchors.items():
        text = path.read_text(encoding="utf-8")
        missing = [value for value in required if value not in text]
        if missing:
            raise RuntimeError(f"{path} is missing current GC owner markers: {missing}")
def main() -> int:
    assert_current_owner()
    environment = dict(os.environ)
    environment["VJ_NATIVE_ROUTE_PLAN"] = "0"
    artifact_root = environment.get("VJ_ARTIFACT_ROOT", "")
    if not (Path(artifact_root) / "bin/vj").is_file():
        raise SystemExit("VJ_ARTIFACT_ROOT/bin/vj is required")
    # Execute the owner-level regression explicitly as well as through the
    # aggregate graph. This keeps the checker coupled to the actual GC test
    # rather than relying on static anchors or product gates as substitutes.
    run(["zig", "build", "test-component-gc"], environment)
    run(["zig", "build", "test"], environment)
    run(["bash", str(ROOT / "scripts/checks/product/vjblog/check_vjblog_host_effects.sh")], environment)
    run(["bash", str(ROOT / "scripts/checks/product/vjblog/check_vjblog_publish_worker_loop.sh")], environment)
    print("vj GC/resource boundaries: PASS (component heap roots, collection leases, host cleanup and worker shutdown)")
    return 0
if __name__ == "__main__":
    raise SystemExit(main())
