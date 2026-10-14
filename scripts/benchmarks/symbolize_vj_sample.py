#!/usr/bin/env python3
"""Map macOS `sample` unknown JIT IPs to opt-in VJ JIT code ranges.

Counts are aggregate call-tree frame counts from `sample`, not exclusive CPU
samples. The tool rejects addresses whose lifetime overlaps multiple JIT code
identities during the recorded capture interval.
"""

from __future__ import annotations

import argparse
import collections
import json
import re
import sys
from pathlib import Path


PROCESS_RE = re.compile(r"^Process:\s+.*\[(\d+)\]", re.MULTILINE)
UNKNOWN_FRAME_RE = re.compile(
    r"\s(\d+)\s+\?\?\?\s+\(in <unknown binary>\).*?\[(0x[0-9a-fA-F]+)\]"
)


def load_events(path: Path, pid: int) -> list[dict[str, object]]:
    events = []
    for line_number, line in enumerate(path.read_text().splitlines(), 1):
        if not line.strip():
            continue
        try:
            event = json.loads(line)
        except json.JSONDecodeError as error:
            raise ValueError(f"invalid JSON at {path}:{line_number}: {error}") from error
        if event.get("schema") != "vj-jit-range-v1":
            raise ValueError(f"unsupported JIT map schema at {path}:{line_number}")
        if event.get("pid") == pid:
            events.append(event)
    return events


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--events", required=True, type=Path, help="VJ_JIT_CODE_MAP JSONL")
    parser.add_argument("--sample", required=True, type=Path, help="macOS sample report")
    parser.add_argument(
        "--window", required=True, type=Path,
        help="text file with capture start and end wall-clock nanoseconds, one per line",
    )
    args = parser.parse_args()

    report = args.sample.read_text(errors="replace")
    process = PROCESS_RE.search(report)
    if not process:
        parser.error("sample report does not contain a Process PID")
    pid = int(process.group(1))
    window_values = [
        int(value.strip()) for value in args.window.read_text().splitlines()
        if value.strip()
    ]
    if len(window_values) != 2 or window_values[0] > window_values[1]:
        parser.error("window file must contain ordered start/end nanoseconds")
    capture_start, capture_end = window_values
    events = load_events(args.events, pid)

    by_generation: dict[int, dict[str, object]] = {}
    for event in events:
        generation = int(event["generation"])
        record = by_generation.setdefault(generation, {"add": None, "remove": None})
        if event["event"] == "add":
            record["add"] = event
        elif event["event"] == "remove":
            record["remove"] = event
        else:
            raise ValueError(f"unknown event kind: {event['event']}")

    ranges = []
    for generation, record in by_generation.items():
        added = record["add"]
        removed = record["remove"]
        if added is None:
            raise ValueError(f"generation {generation} has no add event")
        start_ns = int(added["wall_ns"])
        end_ns = int(removed["wall_ns"]) if removed else sys.maxsize
        if start_ns > capture_end or end_ns < capture_start:
            continue
        range_start = int(added["start"], 16)
        ranges.append((range_start, range_start + int(added["length"]), added))

    address_frame_counts: collections.Counter[int] = collections.Counter()
    parsed_frames = 0
    for line in report.splitlines():
        match = UNKNOWN_FRAME_RE.search(line)
        if match:
            address_frame_counts[int(match.group(2), 16)] += int(match.group(1))
            parsed_frames += 1

    mapped: collections.Counter[tuple[str, str, str, int]] = collections.Counter()
    uniquely_mapped_addresses = 0
    ambiguous_addresses = 0
    unmapped_addresses = 0
    for address, frame_count in address_frame_counts.items():
        matches = [
            event
            for start, end, event in ranges
            if start <= address < end
        ]
        if len(matches) == 1:
            event = matches[0]
            identity = (
                str(event["tier"]),
                str(event["module"]),
                str(event["function"]),
                int(event["function_offset"]),
            )
            mapped[identity] += frame_count
            uniquely_mapped_addresses += 1
        elif len(matches) > 1:
            ambiguous_addresses += 1
        else:
            unmapped_addresses += 1

    result = {
        "sample_pid": pid,
        "capture_window_ns": [capture_start, capture_end],
        "map_events_for_pid": len(events),
        "code_generations_for_pid": len(by_generation),
        "live_or_overlapping_code_ranges": len(ranges),
        "unknown_jit_ip_addresses": len(address_frame_counts),
        "unknown_jit_frame_entries": parsed_frames,
        "uniquely_mapped_ip_addresses": uniquely_mapped_addresses,
        "ambiguous_ip_addresses": ambiguous_addresses,
        "unmapped_ip_addresses": unmapped_addresses,
        "top_mapped_frame_counts_inclusive_not_self_time": [
            {
                "tier": identity[0],
                "module": identity[1],
                "function": identity[2],
                "function_offset": identity[3],
                "frame_count": count,
            }
            for identity, count in mapped.most_common(100)
        ],
    }
    print(json.dumps(result, indent=2, ensure_ascii=False))
    return 0 if mapped else 2


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError, KeyError, TypeError) as error:
        print(f"symbolize_vj_sample: {error}", file=sys.stderr)
        raise SystemExit(2) from error
