#!/usr/bin/env python3
"""Verify and seal HTTP tier-fault profiles for source, program, and AOT lanes."""

from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import sys
from typing import Any


ROOT = Path(__file__).resolve().parents[2]
CHECKER = ROOT / "scripts/checks/product/check_vj_service_correctness.py"
SPEC = importlib.util.spec_from_file_location("vj_service_correctness", CHECKER)
assert SPEC is not None and SPEC.loader is not None
SERVICE = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = SERVICE
SPEC.loader.exec_module(SERVICE)
LANES = {"source", "program", "aot"}


def read_json(path: Path) -> dict[str, Any]:
    value = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(value, dict):
        raise ValueError(f"expected a JSON object: {path}")
    return value


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def parse_lane_path(value: str) -> tuple[str, Path]:
    lane, separator, raw_path = value.partition("=")
    if not separator or lane not in LANES or not raw_path:
        raise argparse.ArgumentTypeError("expected source|program|aot=PATH")
    return lane, Path(raw_path).resolve()


def seal(profiles: list[tuple[str, Path]], probes: list[tuple[str, Path]], output: Path) -> dict[str, Any]:
    if len({lane for lane, _ in profiles}) != len(profiles):
        raise ValueError("duplicate profile lane")
    if len({lane for lane, _ in probes}) != len(probes):
        raise ValueError("duplicate fault probe lane")
    profile_paths = dict(profiles)
    probe_paths = dict(probes)
    if set(profile_paths) != LANES or set(probe_paths) != LANES:
        raise ValueError("exactly one profile and one fault probe are required for each lane")
    observations: dict[str, Any] = {}
    for lane in sorted(LANES):
        profile_path = profile_paths[lane]
        probe_path = probe_paths[lane]
        profile = read_json(profile_path)
        process_id = profile.get("processId")
        if type(process_id) is not int or process_id <= 0:
            raise ValueError(f"profile has no valid processId: {profile_path}")
        observation = SERVICE.verify_tier_profile(profile, process_id)
        probe = read_json(probe_path)
        if probe.get("processId") != process_id:
            raise ValueError(f"{lane} lane profile and fault probe belong to different processes")
        injected = probe.get("injectedAllocations")
        request_attributed_injections = probe.get("requestAttributedInjections")
        failures = probe.get("allocationFailures")
        events = probe.get("allocationFailureEvents")
        jit_failures = probe.get("jitFailures")
        if any(type(value) is not int or value < 0
               for value in (injected, request_attributed_injections, failures, events, jit_failures)):
            raise ValueError(f"fault probe counters are invalid: {probe_path}")
        if lane == "aot":
            if injected or request_attributed_injections or failures or events or jit_failures:
                raise ValueError("AOT lane unexpectedly recorded dynamic JIT allocation failure")
        elif (injected, request_attributed_injections, failures, events) != (1, 1, 1, 1) or jit_failures < 1:
            raise ValueError(f"{lane} lane did not record exactly one injected allocation failure")
        jit_record = observation.get("asyncJitCompilationAttribution")
        if (not isinstance(jit_record, dict) or jit_record.get("incomplete") is not False or
                jit_record.get("droppedEntries") != 0 or jit_record.get("pendingEntries") != 0):
            raise ValueError(f"{lane} lane async JIT request attribution is incomplete")
        allocation_failures = sum(
            entry["failureCategories"].get("allocation", 0)
            for entry in jit_record["entries"]
        )
        if allocation_failures != events:
            raise ValueError(f"{lane} lane async allocation failures differ from the fault probe")
        events_record = observation.get("requestTierEventAttribution")
        if lane != "aot":
            allocation_tickets = [
                entry for entry in jit_record["entries"]
                if entry["failureCategories"].get("allocation", 0)
            ]
            if len(allocation_tickets) != 1:
                raise ValueError(f"{lane} lane injected allocation failure does not have one async ticket")
            ticket = allocation_tickets[0]
            identity = tuple(ticket.get(field) for field in ("request", "owner", "slot", "generation"))
            if (any(type(value) is not int or value <= 0 for value in identity) or
                    ticket.get("state") != "retryable-failure" or ticket.get("overflow") is not False):
                raise ValueError(f"{lane} lane injected allocation failure ticket is not request-attributed")
            request_entries = events_record.get("entries") if isinstance(events_record, dict) else None
            matches = [entry for entry in request_entries or []
                       if tuple(entry.get(field) for field in ("request", "owner", "slot", "generation")) == identity]
            if len(matches) != 1 or matches[0].get("completed") is not True or matches[0].get("abandoned") is not False:
                raise ValueError(f"{lane} lane allocation-failure ticket does not match one completed request event")
        accounting = observation.get("tiers", {}).get("accounting", {})
        if (not isinstance(events_record, dict) or
                events_record.get("processReconciliation") != "passed" or
                events_record.get("traceExitReasonsReconciliation") != "passed" or
                events_record.get("incomplete") is not False):
            raise ValueError(f"{lane} lane request events are not reconciled")
        deoptimization = accounting.get("deoptimization")
        if type(deoptimization) is not int or deoptimization < 0:
            raise ValueError(f"{lane} lane deoptimization count is unknown")
        observation.update(lane=lane, evidenceSha256={
            "costProfile": digest(profile_path), "faultProbe": digest(probe_path)})
        observations[lane] = observation
    report = {
        "schema": "vj.http-tier-fault-cross-lane/v1",
        "status": "passed",
        "lanes": observations,
        "crossLane": {
            "profileCount": len(observations),
            "requestEventsReconciled": all(
                row["requestTierEventAttribution"]["processReconciliation"] == "passed"
                for row in observations.values()),
            "jitAllocationFailureLanes": [lane for lane in ("source", "program")],
            "requestCorrelatedAllocationFailureLanes": [lane for lane in ("source", "program")],
            "aotJitAllocationFailures": 0,
            "profileAndProbeProcessIdsMatch": True,
        },
    }
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    for lane, observation in observations.items():
        (output.parent / f"{lane}-tier-observations.json").write_text(
            json.dumps(observation, indent=2) + "\n", encoding="utf-8")
    return report


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--profile", action="append", type=parse_lane_path, required=True)
    parser.add_argument("--probe", action="append", type=parse_lane_path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    report = seal(args.profile, args.probe, args.output.resolve())
    print(json.dumps({"status": report["status"], "lanes": sorted(report["lanes"]),
                      "output": str(args.output.resolve())}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
