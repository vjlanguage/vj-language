#!/usr/bin/env python3
"""Validate one isolated x86 source-lane HTTP cancellation evidence module."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
FAMILY = "p3-trace-lifecycle"
EXPECTED_TARGET = "x86_64-linux-gnu under ARM64 emulation; correctness only"
EXPECTED_PRODUCER = "7bc12427e222d512bb37c2f81fab1657cd107aa6d2b96814af8bcabc725bfbf7"
EXPECTED_SCENARIOS = {
    "cancel": {"ready", "independent", "afterReset"},
    "drainAbort": {"ready", "independent"},
    "drainComplete": {"ready", "independent", "drained"},
}


def _read_json(path: Path) -> dict[str, object]:
    value = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(value, dict):
        raise ValueError(f"{path}: expected a JSON object")
    return value


def validate(evidence: Path, lane: str) -> dict[str, object]:
    plan = _read_json(evidence.parent / "plan.json")
    acquisition = _read_json(evidence / "acceptance.json")
    source_input = _read_json(evidence / "source-input-reference.json")
    artifacts = _read_json(evidence / "artifacts.json")
    if plan.get("target") != EXPECTED_TARGET or acquisition.get("producerSha256") != EXPECTED_PRODUCER:
        raise ValueError("x86 source cancellation target or producer identity differs")
    if source_input.get("producerSha256") != EXPECTED_PRODUCER:
        raise ValueError("source input receipt does not match the acquired producer")

    observations = [
        row for row in acquisition.get("observations", [])
        if isinstance(row, dict) and row.get("lane") == lane
    ]
    by_scenario = {str(row.get("scenario")): row for row in observations}
    if set(by_scenario) != set(EXPECTED_SCENARIOS):
        raise ValueError(f"{lane} lane does not contain exactly the three cancellation/drain scenarios")

    verified_files = 0
    validated_responses = 0
    process_ids: set[int] = set()
    scenario_results: list[dict[str, object]] = []
    for scenario, expected_responses in EXPECTED_SCENARIOS.items():
        row = by_scenario[scenario]
        local = _read_json(evidence / lane / scenario / "observation.json")
        if row != local:
            raise ValueError(f"{scenario}: aggregate and source-lane observation differ")
        if row.get("status") != "passed-scoped" or row.get("tierExecutionRequestAttribution") != "isolated-single-work-activation":
            raise ValueError(f"{scenario}: scoped cancellation acceptance did not pass")
        if set(row.get("responses", {})) != expected_responses:
            raise ValueError(f"{scenario}: response evidence does not match its scenario contract")
        if set(row.get("preflightResponses", {})) != {"finite", "invalid"}:
            raise ValueError(f"{scenario}: preflight response set is incomplete")

        process_id = int(row.get("processId", -1))
        if process_id < 1 or process_id in process_ids:
            raise ValueError(f"{scenario}: process identity is missing or shared")
        process_ids.add(process_id)
        computation = row.get("computation", {})
        attempts = int(computation.get("nativeTraceAttempts", 0))
        exits = int(computation.get("nativeTraceExits", 0))
        if attempts < 1 or attempts != exits or int(computation.get("nativeTraceInstructions", 0)) < 1:
            raise ValueError(f"{scenario}: trace entry, instruction and exit counters do not reconcile")

        program_path = str(row.get("program", ""))
        program_sha = row.get("programSha256")
        expected_program_sha = (
            source_input.get("sourceInventory", {}).get(program_path)
            if lane == "source"
            else artifacts.get(program_path)
        )
        if not expected_program_sha or program_sha != expected_program_sha:
            raise ValueError(f"{scenario}: program input identity differs from the retained source/artifact inventory")

        scenario_root = evidence / lane / scenario
        hashes = row.get("evidenceSha256", {})
        if not hashes:
            raise ValueError(f"{scenario}: no retained evidence hashes")
        for relative, expected in hashes.items():
            if relative.startswith("preflight/"):
                path = scenario_root / relative
            else:
                path = scenario_root / "process" / relative
            actual = hashlib.sha256(path.read_bytes()).hexdigest()
            if actual != expected:
                raise ValueError(f"{scenario}: retained evidence digest differs for {relative}")
            verified_files += 1

        process_exit = _read_json(scenario_root / "process" / "exit.json")
        preflight_exit = _read_json(scenario_root / "preflight" / "exit.json")
        if process_exit.get("exit") != 0 or preflight_exit.get("exit") != 0:
            raise ValueError(f"{scenario}: process or preflight did not exit successfully")
        validated = int(row.get("validatedResponses", 0))
        if validated < len(row.get("responses", {})):
            raise ValueError(f"{scenario}: fewer validated responses than required response roles")
        validated_responses += validated
        scenario_results.append({
            "scenario": scenario,
            "programSha256": program_sha,
            "processId": process_id,
            "validatedResponses": validated,
            "traceAttempts": attempts,
            "traceInstructions": int(computation["nativeTraceInstructions"]),
            "traceExits": exits,
            "verifiedEvidenceFiles": len(hashes),
        })

    return {
        "schema": "vj.ga.x86-correctness-module-result.v1",
        "moduleId": f"p3-x86-{lane}-http-cancel-drain-correctness",
        "family": FAMILY,
        "status": "passed",
        "scoreIncrement": 1,
        "target": EXPECTED_TARGET,
        "producerSha256": EXPECTED_PRODUCER,
        "scope": f"{lane}-lane HTTP cancel, abort-drain and complete-drain correctness only; no JIT coverage or performance claim",
        "inputEvidence": evidence.relative_to(ROOT).as_posix(),
        "scenarios": scenario_results,
        "validatedResponses": validated_responses,
        "verifiedEvidenceFiles": verified_files,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--lane",
        choices=tuple(sorted({"source", "program", "aot"})),
        required=True,
        help="one isolated x86 execution lane",
    )
    parser.add_argument(
        "--evidence",
        type=Path,
        default=ROOT / "docs/plan/evidence/x86-region-suspend-http-cancellation-20261103-local/acquisition",
    )
    parser.add_argument(
        "--output",
        type=Path,
        help="module evidence root; defaults to a lane-specific directory",
    )
    args = parser.parse_args()
    try:
        evidence = args.evidence.resolve()
        module_id = f"p3-x86-{args.lane}-http-cancel-drain-correctness"
        output = (
            args.output.resolve()
            if args.output else
            (ROOT / f"docs/plan/evidence/ga-modules/p3-x86-{args.lane}-http-cancel-drain-20261113-local").resolve()
        )
        output.relative_to((ROOT / "docs/plan/evidence/ga-modules").resolve())
        result = validate(evidence, args.lane)
        output.mkdir(parents=True, exist_ok=True)
        output_path = output / "module-result.json"
        stdout_path = output / "module.stdout.txt"
        receipt_path = output / "module-receipt.json"
        output_path.write_text(json.dumps(result, indent=2, sort_keys=True) + "\n", encoding="utf-8")
        stdout = f"GA test module passed [+1/1]: {module_id}\n"
        stdout_path.write_text(stdout, encoding="utf-8")
        receipt = {
            "schema": "vj.ga.module-receipt.v1",
            "moduleId": module_id,
            "family": FAMILY,
            "status": "accepted-scoped",
            "scoreIncrement": 1,
            "testModule": f"{args.lane}/cancel + {args.lane}/drainAbort + {args.lane}/drainComplete",
            "result": {
                "status": "passed",
                "retainedOutput": stdout_path.relative_to(ROOT).as_posix(),
                "retainedOutputSha256": hashlib.sha256(stdout.encode("utf-8")).hexdigest(),
                "moduleResult": output_path.relative_to(ROOT).as_posix(),
            },
        }
        receipt_path.write_text(json.dumps(receipt, indent=2, sort_keys=True) + "\n", encoding="utf-8")
        print(stdout, end="")
        print(json.dumps({
            "moduleResult": output_path.relative_to(ROOT).as_posix(),
            "receipt": receipt_path.relative_to(ROOT).as_posix(),
            "verifiedEvidenceFiles": result["verifiedEvidenceFiles"],
            "validatedResponses": result["validatedResponses"],
        }, sort_keys=True))
    except (OSError, ValueError, KeyError, TypeError, json.JSONDecodeError) as error:
        print(f"FAIL: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
