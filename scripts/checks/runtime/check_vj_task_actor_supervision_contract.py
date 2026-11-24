#!/usr/bin/env python3
"""Verify task ownership, cancellation, and recovery on the component runtime."""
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
        ROOT / "engine/cpp/include/vj/component_job_scheduler.hpp": ("submit_root", "submit_synchronous_root", "bool cancel(", "CollectionLease"),
        ROOT / "engine/cpp/include/vj/component_job_frames.hpp": ("prepare_async_child", "complete_await", "CollectionLease"),
        ROOT / "tests/doctest/engine/component_job_async_test.cpp": ("prepare_async_child", "State::Cancelled", "allocation_budget"),
        ROOT / "tests/doctest/engine/component_job_scheduler_await_test.cpp": ("State::Cancelled", "scheduler.cancel", "shutdown"),
    }
    for path, required in anchors.items():
        text = path.read_text(encoding="utf-8")
        missing = [value for value in required if value not in text]
        if missing:
            raise RuntimeError(f"{path} is missing current task owner markers: {missing}")
def main() -> int:
    assert_current_owner()
    environment = dict(os.environ)
    environment["VJ_NATIVE_ROUTE_PLAN"] = "0"
    artifact_root = environment.get("VJ_ARTIFACT_ROOT", "")
    if not (Path(artifact_root) / "bin/vj").is_file():
        raise SystemExit("VJ_ARTIFACT_ROOT/bin/vj is required")
    run(["zig", "build", "test"], environment)
    run(["bash", str(ROOT / "scripts/checks/product/vjblog/check_vjblog_async_route_http.sh")], environment)
    run(["bash", str(ROOT / "scripts/checks/product/vjblog/check_vjblog_publish_worker_loop.sh")], environment)
    print("vj task/actor supervision: PASS (typed async admission, cancellation, recovery and clean shutdown)")
    return 0
if __name__ == "__main__":
    raise SystemExit(main())
