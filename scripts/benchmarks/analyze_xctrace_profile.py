#!/usr/bin/env python3
"""Summarize one process from an xctrace time-profile XML export."""

from __future__ import annotations

import argparse
import collections
import json
import sys
import xml.etree.ElementTree as ET
from pathlib import Path


def summarize(xml_path: Path, target_pid: str, limit: int) -> dict[str, object]:
    root = ET.parse(xml_path).getroot()

    pid_by_id = {
        node.get("id"): node.text
        for node in root.iter("pid")
        if node.get("id") and node.text
    }
    process_pid: dict[str, str] = {}
    for node in root.iter("process"):
        child = node.find("pid")
        if not node.get("id") or child is None:
            continue
        pid = child.text or pid_by_id.get(child.get("ref"))
        if pid:
            process_pid[node.get("id")] = pid

    weights = {
        node.get("id"): int(node.text)
        for node in root.iter("weight")
        if node.get("id") and node.text
    }
    threads = {
        node.get("id"): node.get("fmt", "unknown")
        for node in root.iter("thread")
        if node.get("id")
    }
    frame_nodes = {
        node.get("id"): node for node in root.iter("frame") if node.get("id")
    }
    binary_nodes = {
        node.get("id"): node for node in root.iter("binary") if node.get("id")
    }

    def frame_info(frame: ET.Element) -> tuple[str, str]:
        node = frame_nodes.get(frame.get("ref")) if frame.get("ref") else frame
        if node is None:
            return "<missing frame reference>", ""
        binary = node.find("binary")
        if binary is not None and binary.get("ref"):
            binary = binary_nodes.get(binary.get("ref"))
        return (
            node.get("name", "<unknown>"),
            binary.get("path", binary.get("name", "")) if binary is not None else "",
        )

    self_weight: collections.Counter[str] = collections.Counter()
    vj_frame_weight: collections.Counter[str] = collections.Counter()
    allocator_callers: collections.Counter[tuple[str, str]] = collections.Counter()
    thread_weight: collections.Counter[str] = collections.Counter()
    total_weight = 0
    row_count = 0
    for row in root.findall(".//row"):
        process = row.find("process")
        if process is None:
            continue
        pid_node = process.find("pid")
        pid = (
            pid_node.text or pid_by_id.get(pid_node.get("ref"))
            if pid_node is not None
            else process_pid.get(process.get("ref"))
        )
        if pid != target_pid:
            continue

        weight = row.find("weight")
        amount = (
            int(weight.text)
            if weight is not None and weight.text
            else weights.get(weight.get("ref"), 0) if weight is not None else 0
        )
        total_weight += amount
        row_count += 1

        thread = row.find("thread")
        thread_name = (
            thread.get("fmt")
            if thread is not None and thread.get("fmt")
            else threads.get(thread.get("ref"), "unknown") if thread is not None else "unknown"
        )
        thread_weight[thread_name] += amount

        stack = row.find("tagged-backtrace")
        if stack is None:
            continue
        frames = stack.findall("frame")
        if not frames:
            continue
        infos = [frame_info(frame) for frame in frames]
        leaf_name = infos[0][0]
        self_weight[leaf_name] += amount
        for name, binary_path in infos:
            if binary_path.endswith("/vj") or "vj_engine" in name:
                vj_frame_weight[name] += amount

        if leaf_name in {
            "_xzm_xzone_malloc_tiny",
            "_malloc_zone_malloc",
            "_xzm_free_main",
            "_free",
            "_platform_memmove",
            "_platform_memcmp",
        }:
            caller = next(
                (
                    name
                    for name, binary_path in infos[1:]
                    if binary_path.endswith("/vj") or "vj_engine" in name
                ),
                "<no VJ frame in sampled stack>",
            )
            allocator_callers[(leaf_name, caller)] += amount

    def rows(counter: collections.Counter, key_name: str) -> list[dict[str, object]]:
        return [
            {
                key_name: key,
                "sample_weight_ms": round(weight / 1_000_000, 3),
                "share_percent": round(weight / total_weight * 100, 2) if total_weight else 0,
            }
            for key, weight in counter.most_common(limit)
        ]

    return {
        "source_profile_xml": str(xml_path),
        "target_pid": int(target_pid),
        "sample_rows": row_count,
        "weighted_cpu_ms": round(total_weight / 1_000_000, 3),
        "top_self_frames": rows(self_weight, "symbol"),
        "top_vj_inclusive_frames": rows(vj_frame_weight, "symbol"),
        "allocator_and_copy_leaves_by_nearest_vj_caller": [
            {
                "leaf": leaf,
                "nearest_vj_caller": caller,
                "sample_weight_ms": round(weight / 1_000_000, 3),
                "share_percent": round(weight / total_weight * 100, 2) if total_weight else 0,
            }
            for (leaf, caller), weight in allocator_callers.most_common(limit)
        ],
        "top_threads": rows(thread_weight, "thread"),
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("profile_xml", type=Path, help="xctrace time-profile XML export")
    parser.add_argument("--pid", required=True, help="process ID to isolate")
    parser.add_argument("--limit", type=int, default=25, help="rows per summary table")
    parser.add_argument("--output", type=Path, help="write JSON here instead of stdout")
    args = parser.parse_args()
    if args.limit < 1:
        parser.error("--limit must be positive")
    try:
        result = summarize(args.profile_xml, args.pid, args.limit)
    except (OSError, ET.ParseError, ValueError) as error:
        print(f"profile analysis failed: {error}", file=sys.stderr)
        return 2
    output = json.dumps(result, indent=2) + "\n"
    if args.output:
        args.output.write_text(output, encoding="utf-8")
    else:
        sys.stdout.write(output)
    if not result["sample_rows"]:
        print(f"no time-profile samples found for pid {args.pid}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
