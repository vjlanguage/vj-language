#!/usr/bin/env python3
"""Map macOS `sample` unknown generated-code IPs to VJ function identities.

Counts are aggregate call-tree frame counts from `sample`, not exclusive CPU
samples. Use either the opt-in JIT range map plus its capture window, or the
direct-code profile emitted by the sampled VJ process. Direct-code addresses
that overlap multiple recorded code resources are left ambiguous.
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


def load_direct_code_ranges(path: Path, pid: int) -> list[tuple[int, int, dict[str, object]]]:
    events = []
    for line_number, line in enumerate(path.read_text().splitlines(), 1):
        if not line.strip():
            continue
        try:
            event = json.loads(line)
        except json.JSONDecodeError as error:
            raise ValueError(f"invalid JSON at {path}:{line_number}: {error}") from error
        if event.get("schema") != 1:
            raise ValueError(f"unsupported direct-code profile schema at {path}:{line_number}")
        if event.get("pid") == pid:
            events.append(event)

    loads = {}
    functions = {}
    for event in events:
        identity = (event.get("owner"), event.get("ownerEpoch"), event.get("resource"))
        if event.get("event") == "load":
            if identity in loads:
                raise ValueError(f"multiple loads for direct-code resource {identity}")
            loads[identity] = event
        elif event.get("event") == "component_code_range":
            if identity in functions:
                raise ValueError(f"multiple function identities for direct-code resource {identity}")
            functions[identity] = event

    ranges = []
    for identity, function in functions.items():
        load = loads.get(identity)
        if load is None:
            raise ValueError(f"direct-code function {identity} has no matching load")
        start = int(load["address"])
        ranges.append((start, start + int(load["size"]), function))
    return ranges


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--events", type=Path, help="VJ_JIT_CODE_MAP JSONL")
    parser.add_argument("--sample", required=True, type=Path, help="macOS sample report")
    parser.add_argument("--component-code-profile", type=Path,
                        help="direct-code profile JSONL from the sampled VJ process")
    parser.add_argument(
        "--window", type=Path,
        help="text file with capture start and end wall-clock nanoseconds, one per line",
    )
    args = parser.parse_args()

    if bool(args.events) != bool(args.window):
        parser.error("--events and --window must be supplied together")
    if bool(args.events) == bool(args.component_code_profile):
        parser.error("supply exactly one of --events or --component-code-profile")

    report = args.sample.read_text(errors="replace")
    process = PROCESS_RE.search(report)
    if not process:
        parser.error("sample report does not contain a Process PID")
    pid = int(process.group(1))
    events: list[dict[str, object]] = []
    if args.component_code_profile:
        ranges = load_direct_code_ranges(args.component_code_profile, pid)
        capture_window = None

        def range_identity(event: dict[str, object]) -> tuple[str, str, str, int]:
            return str(event["tier"]), "component", str(event["functionName"]), int(event["function"])

        source_description = "component-code-profile"
        range_count = len(ranges)
    else:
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
        capture_window = [capture_start, capture_end]

        def range_identity(event: dict[str, object]) -> tuple[str, str, str, int]:
            return str(event["tier"]), str(event["module"]), str(event["function"]), int(event["function_offset"])

        source_description = "jit-code-map"
        range_count = len(by_generation)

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
            identity = range_identity(event)
            mapped[identity] += frame_count
            uniquely_mapped_addresses += 1
        elif len(matches) > 1:
            ambiguous_addresses += 1
        else:
            unmapped_addresses += 1

    mapped_records = []
    for identity, count in mapped.most_common(100):
        if args.component_code_profile:
            mapped_records.append({
                "tier": identity[0],
                "function": identity[2],
                "function_index": identity[3],
                "frame_count": count,
            })
        else:
            mapped_records.append({
                "tier": identity[0],
                "module": identity[1],
                "function": identity[2],
                "function_offset": identity[3],
                "frame_count": count,
            })
    result = {
        "sample_pid": pid,
        "range_source": source_description,
        "capture_window_ns": capture_window,
        "map_events_for_pid": len(events) if not args.component_code_profile else None,
        "code_generations_for_pid": range_count if not args.component_code_profile else None,
        "component_code_ranges_for_pid": range_count if args.component_code_profile else None,
        "live_or_overlapping_code_ranges": len(ranges),
        "unknown_generated_code_ip_addresses": len(address_frame_counts),
        "unknown_generated_code_frame_entries": parsed_frames,
        "uniquely_mapped_ip_addresses": uniquely_mapped_addresses,
        "ambiguous_ip_addresses": ambiguous_addresses,
        "unmapped_ip_addresses": unmapped_addresses,
        "top_mapped_frame_counts_inclusive_not_self_time": mapped_records,
    }
    print(json.dumps(result, indent=2, ensure_ascii=False))
    return 0 if mapped else 2


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError, KeyError, TypeError) as error:
        print(f"symbolize_vj_sample: {error}", file=sys.stderr)
        raise SystemExit(2) from error
