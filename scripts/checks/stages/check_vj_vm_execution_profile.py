#!/usr/bin/env python3
"""Verify the opt-in VM opcode execution profile path."""

from __future__ import annotations

import os
from pathlib import Path
import json
import re
import subprocess
import tempfile


OPCODE_ROW = re.compile(r"^\s+(\d+)\s+(\d+)\s+([0-9.]+)\s+")


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT")
    if not artifact_root:
        raise RuntimeError("VJ_ARTIFACT_ROOT is required")

    binary = Path(artifact_root) / "bin/vj"
    source = Path(__file__).resolve().parents[3] / "tests/fixtures/vmExecutionProfileWorkload.vj"
    if not binary.is_file():
        raise RuntimeError(f"missing binary: {binary}")

    with tempfile.TemporaryDirectory(prefix="vj_vm_execution_profile_") as temporary:
        profile = Path(temporary) / "execution-profile.txt"
        stats = Path(temporary) / "vm-stats.json"
        allocation_profile = Path(temporary) / "allocation-profile.txt"
        environment = os.environ.copy()
        environment["VJ_RUN_CACHE"] = "0"
        environment["VJ_VM_EXEC_PROFILE_FILE"] = str(profile)
        environment["VJ_VM_STATS_FILE"] = str(stats)
        environment["VJ_VM_ALLOCATION_PROFILE_FILE"] = str(allocation_profile)
        result = subprocess.run(
            [str(binary), "run", str(source)],
            check=False,
            capture_output=True,
            text=True,
            env=environment,
            cwd=Path(temporary),
        )
        if result.returncode != 0:
            raise RuntimeError(f"VM profile fixture failed:\n{result.stdout}\n{result.stderr}")

        report = profile.read_text(encoding="utf-8")
        if "=== Execution Profile ===" not in report:
            raise RuntimeError("VM execution profile header is missing")
        if "Top Opcodes (by time):" not in report:
            raise RuntimeError("VM execution profile omitted time-ranked opcodes")
        count_section = report.split("Top Opcodes (by count):", 1)[1].split(
            "Top Opcodes (by time):", 1
        )[0]
        rows = [match for line in count_section.splitlines()
                if (match := OPCODE_ROW.match(line))]
        counts = [int(match.group(2)) for match in rows]
        if not counts or sum(counts) == 0:
            raise RuntimeError("VM execution profile recorded no opcode executions")
        total_microseconds = sum(float(match.group(3)) for match in rows)
        if total_microseconds <= 0:
            raise RuntimeError("VM execution profile recorded no opcode timing")
        if "Top Functions (by time):" not in report:
            raise RuntimeError("VM execution profile recorded no function calls")
        for opcode_name in ("a_get", "o_get", "s_new"):
            if opcode_name not in report:
                raise RuntimeError(f"VM execution profile is missing {opcode_name}")
        if "stdlib/std/json.vj::parseObject" not in report:
            raise RuntimeError("VM execution profile is missing the JSON workload")
        vm_stats = json.loads(stats.read_text(encoding="utf-8"))
        if vm_stats.get("schema") != "vj.vm.stats.v1":
            raise RuntimeError("VM stats schema is missing")
        if vm_stats.get("instructions_executed", 0) == 0:
            raise RuntimeError("VM stats recorded no instructions")
        required_stats = (
            "gc_collections", "bytes_allocated", "total_allocated_bytes",
            "peak_heap_bytes", "process_rss_bytes", "total_gc_time_us", "last_gc_time_us",
        )
        if any(name not in vm_stats for name in required_stats):
            raise RuntimeError("VM stats omitted allocation/GC diagnostics")
        if not isinstance(vm_stats["process_rss_bytes"], int) or vm_stats["process_rss_bytes"] <= 0:
            raise RuntimeError("VM stats process_rss_bytes must be a positive integer")
        pause_buckets = vm_stats.get("gc_pause_buckets")
        if not isinstance(pause_buckets, list) or len(pause_buckets) != 8:
            raise RuntimeError("VM stats omitted GC pause distribution buckets")
        if vm_stats.get("gc_collections", 0) == 0 or sum(pause_buckets) == 0:
            raise RuntimeError("VM workload did not produce a GC pause sample")
        allocation_report = allocation_profile.read_text(encoding="utf-8")
        if '"sites":' not in allocation_report or "SITE " not in allocation_report:
            raise RuntimeError("VM allocation profile recorded no allocation sites")
        if not re.search(r"\bfunction=(?:[^\s]*::)?transform(?:\s|$)", allocation_report):
            raise RuntimeError("VM allocation profile missed the VJ workload function")
        if "file=<vj-buffer>" not in allocation_report:
            raise RuntimeError("VM allocation profile missed auxiliary buffers")

    print(f"verified VM opcode execution profile ({sum(counts)} recorded instructions, property/array names present)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
