#!/usr/bin/env python3
"""Acquire one computation lifecycle module and retain its tier qualification."""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import shutil
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
from check_vj_http_computation_cancellation import FIXTURE, MODULES, verify_observation
from check_vj_service_correctness import Process, digest, write_json
from correctness_evidence import is_acquisition_tool

CHECKER = ROOT / "scripts/checks/product/check_vj_http_computation_cancellation.py"


def require(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)


def tier_observed(record: dict, index: int) -> bool:
    computation = record.get("computation", {})
    return any(isinstance(computation.get(field), list)
               and len(computation[field]) == 3
               and type(computation[field][index]) is int
               and computation[field][index] > 0
               for field in ("rootedTierInstructions", "borrowedTierInstructions"))


def promoted_observed(record: dict) -> bool:
    trace_steps = record.get("computation", {}).get("nativeTraceInstructions")
    return (tier_observed(record, 1) or tier_observed(record, 2)
            or type(trace_steps) is int and trace_steps > 0)


def validate_module_payload(binary: Path, module_id: str, payload: Path,
                            checker_exit: int, *, retained_tool_snapshots: dict | None = None) -> dict:
    """Replay one unchanged raw module and distinguish lifecycle from tier coverage."""
    require(module_id in MODULES, "unknown computation module")
    lane, scenario = MODULES[module_id]
    acceptance = json.loads((payload / "acceptance.json").read_text())
    status = acceptance.get("status")
    require((status == "passed-vj-module" and checker_exit == 0)
            or (status == "incomplete-promoted-tier-cancellation" and checker_exit == 1
                and scenario == "cancel"),
            "computation module has an inadmissible status or checker exit")
    require(acceptance.get("moduleId") == module_id
            and acceptance.get("moduleScope") == "one-lane-one-scenario"
            and acceptance.get("mode") == "vj-only-module"
            and acceptance.get("nodeComparisons") == "not run"
            and acceptance.get("producerSha256") == digest(binary)
            and acceptance.get("tierExecutionRequestAttribution") == "isolated-single-work-activation",
            "computation module identity or request attribution differs")
    observations = acceptance.get("observations", [])
    require(len(observations) == 1, "computation module must contain exactly one observation")
    record = observations[0]
    require(record.get("status") == "passed-scoped" and record.get("lane") == lane
            and record.get("scenario") == scenario
            and record.get("tierExecutionRequestAttribution") == "isolated-single-work-activation",
            "computation lifecycle observation is incomplete")
    raw = json.loads((payload / lane / scenario / "observation.json").read_text())
    require(record == raw, "raw computation observation differs")
    identities = json.loads((payload / "identities.json").read_text())
    artifacts = json.loads((payload / "artifacts.json").read_text())
    reference = json.loads((payload / "source-input-reference.json").read_text())
    require(isinstance(identities, dict) and bool(identities) and isinstance(artifacts, dict)
            and acceptance.get("artifacts") == artifacts
            and reference.get("schema") == "vj.vj-only-inputs/v1"
            and reference.get("producerSha256") == digest(binary)
            and reference.get("producerCopied") is False
            and reference.get("nodeComparisons") == "not run"
            and reference.get("sourceInventory") == identities,
            "computation input reference differs")
    require(identities.get(str(binary)) == digest(binary)
            and identities.get(str(FIXTURE)) == digest(FIXTURE),
            "computation producer or fixture inventory differs")
    for name, expected in identities.items():
        path = Path(name)
        retained = (retained_tool_snapshots or {}).get(expected) if is_acquisition_tool(path) else None
        if retained is not None:
            require(isinstance(retained, dict) and retained.get("sha256") == expected
                    and digest(Path(retained["path"])) == expected,
                    "retained computation acquisition tool differs")
        else:
            require(digest(path) == expected, "computation input or artifact changed")
    for name, expected in artifacts.items():
        require(digest(Path(name)) == expected, "computation input or artifact changed")
    program = Path(record["program"])
    require((identities if lane == "source" else artifacts).get(str(program)) == record["programSha256"]
            and digest(program) == record["programSha256"], "computation program identity differs")
    if lane == "source":
        require(program == FIXTURE, "source computation module used another fixture")
    process = payload / lane / scenario / "process"
    command = json.loads((process / "command.json").read_text())
    require(command.get("command", [None])[0] == str(binary),
            "computation runtime used another producer")
    verified = verify_observation(process, record)
    require(all(record.get(key) == value for key, value in verified.items()),
            "computation response, effect or lifecycle replay differs")
    require(acceptance.get("validatedResponses") == record.get("validatedResponses"),
            "computation response count differs")
    if scenario == "cancel":
        require((status == "passed-vj-module") == promoted_observed(record),
                "computation tier status differs from its raw observation")
    return {"acceptance": acceptance, "observation": record,
            "identities": identities, "artifacts": artifacts}


def run_checker(binary: Path, module_id: str, payload: Path,
                artifact_root: Path | None, timeout: float) -> int:
    command = [sys.executable, str(CHECKER), str(binary), "--vj-only", "--module", module_id,
               "--evidence", str(payload)]
    if artifact_root is not None:
        command.extend(["--artifact-root", str(artifact_root)])
    process_root = payload.parent / (payload.name + "-checker-process")
    require(not process_root.exists(), "checker process evidence already exists")
    try:
        with Process(process_root, command, {"VJ_ARTIFACT_ROOT": str(binary.parent.parent)}) as child:
            exit_code = child.process.wait(timeout=timeout)
            child.finish(5, expected_exit=exit_code)
    finally:
        if process_root.exists():
            payload.mkdir(parents=True, exist_ok=True)
            shutil.move(str(process_root), str(payload / "checker-acquisition"))
    return exit_code


def qualify(binary: Path, module_id: str, payload: Path,
            artifact_root: Path | None = None, timeout: float = 600) -> dict:
    binary = binary.resolve(strict=True)
    payload = payload.absolute()
    require(not payload.exists(), "module evidence must not exist before acquisition")
    require(module_id in MODULES and timeout > 0, "a supported module and positive timeout are required")
    payload.parent.mkdir(parents=True, exist_ok=True)
    result = {"schema": "vj.computation-lifecycle-module-qualification/v1", "status": "running",
              "moduleId": module_id, "producerSha256": digest(binary)}
    try:
        checker_exit = run_checker(binary, module_id, payload, artifact_root, timeout)
        result["actualCheckerExit"] = checker_exit
        validated = validate_module_payload(binary, module_id, payload, checker_exit)
        result.update(status="passed-lifecycle-module",
                      originalStatus=validated["acceptance"]["status"],
                      jitObserved=tier_observed(validated["observation"], 1),
                      promotedObserved=promoted_observed(validated["observation"]),
                      validatedResponses=validated["observation"]["validatedResponses"])
    except Exception as error:
        result.update(status="failed", error=f"{type(error).__name__}: {error}")
        payload.mkdir(parents=True, exist_ok=True)
        write_json(payload / "qualifier-result.json", result)
        raise
    write_json(payload / "qualifier-result.json", result)
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", required=True, type=Path)
    parser.add_argument("--module", required=True, choices=tuple(MODULES))
    parser.add_argument("--evidence", required=True, type=Path)
    parser.add_argument("--artifact-root", type=Path)
    parser.add_argument("--timeout", type=float, default=600)
    args = parser.parse_args()
    try:
        result = qualify(args.binary, args.module, args.evidence, args.artifact_root, args.timeout)
    except Exception as error:
        print(f"computation module qualification failed: {error}", file=sys.stderr)
        return 1
    print(json.dumps(result))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
