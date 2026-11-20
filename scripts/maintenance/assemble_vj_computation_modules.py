#!/usr/bin/env python3
"""Compose nine retained computation lifecycle modules for prerequisite replay.

Exit zero authenticates the lifecycle assembly. An incomplete-jit-coverage result
requires the existing independent warmed JIT prerequisites during complete-gate replay.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
from acquire_correctness_receipt import payload_inventory, verify_receipt
from check_vj_http_computation_cancellation import MODULES
from check_vj_service_correctness import digest, write_json
from correctness_evidence import _retirement, is_acquisition_tool
from qualify_vj_computation_module import CHECKER, promoted_observed, tier_observed, validate_module_payload

QUALIFIER = ROOT / "scripts/maintenance/qualify_vj_computation_module.py"


def require(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)


def option_value(command: list[str], option: str) -> str:
    values = []
    for index, argument in enumerate(command):
        if argument == option and index + 1 < len(command):
            values.append(command[index + 1])
        elif argument.startswith(option + "="):
            values.append(argument[len(option) + 1:])
    require(len(values) == 1, f"acquisition command requires one {option}")
    return values[0]


def copy_retained(source: Path, destination: Path) -> None:
    """Clone immutable retained files on the acquisition host."""
    destination.parent.mkdir(parents=True, exist_ok=True)
    if sys.platform == "darwin":
        subprocess.run(["cp", "-cR", str(source), str(destination)], check=True)
    elif source.is_dir():
        shutil.copytree(source, destination)
    else:
        shutil.copy2(source, destination)


def module_input(binary: Path, module_id: str, receipt_path: Path, *,
                 retained_tool_snapshots: dict | None = None) -> dict:
    receipt_path = receipt_path.resolve(strict=True)
    receipt_hash = digest(receipt_path)
    receipt_options = {"retained_tool_snapshots": retained_tool_snapshots} if retained_tool_snapshots else {}
    verify_receipt(receipt_path, binary, **receipt_options)
    receipt = json.loads(receipt_path.read_text())
    require(receipt.get("status") == "passed" and receipt.get("producerSha256") == digest(binary),
            "computation qualification owner did not pass")
    payload = Path(receipt["payloadRoot"])
    command = json.loads(Path(receipt["command"]["path"]).read_text())["command"]
    require(len(command) > 2 and (ROOT / command[1]).resolve() == QUALIFIER.resolve()
            and Path(option_value(command, "--binary")).resolve() == binary
            and option_value(command, "--module") == module_id
            and Path(option_value(command, "--evidence")).resolve() == payload,
            "computation qualification command differs")
    qualification_path = payload / "qualifier-result.json"
    qualification = json.loads(qualification_path.read_text())
    require(qualification.get("schema") == "vj.computation-lifecycle-module-qualification/v1"
            and qualification.get("status") == "passed-lifecycle-module"
            and qualification.get("moduleId") == module_id
            and qualification.get("producerSha256") == digest(binary)
            and type(qualification.get("actualCheckerExit")) is int,
            "computation module qualification differs")
    validated = validate_module_payload(binary, module_id, payload, qualification["actualCheckerExit"],
                                        retained_tool_snapshots=retained_tool_snapshots)
    require(qualification.get("originalStatus") == validated["acceptance"]["status"]
            and qualification.get("validatedResponses") == validated["observation"]["validatedResponses"]
            and qualification.get("jitObserved") == tier_observed(validated["observation"], 1)
            and qualification.get("promotedObserved") == promoted_observed(validated["observation"]),
            "computation qualification summary differs from raw replay")
    checker_process = payload / "checker-acquisition"
    checker_command = json.loads((checker_process / "command.json").read_text())["command"]
    require(len(checker_command) > 3 and Path(checker_command[1]).resolve() == CHECKER.resolve()
            and Path(checker_command[2]).resolve() == binary
            and "--vj-only" in checker_command
            and option_value(checker_command, "--module") == module_id
            and Path(option_value(checker_command, "--evidence")).resolve() == payload,
            "raw computation acquisition command differs")
    retirement = json.loads((checker_process / "exit.json").read_text())
    _retirement(retirement, str(checker_process))
    require(retirement["exit"] == qualification["actualCheckerExit"],
            "raw computation checker exit differs")
    return {
        "moduleId": module_id, "receipt": str(receipt_path), "receiptSha256": receipt_hash,
        "payload": str(payload), "qualification": str(qualification_path),
        "qualificationSha256": digest(qualification_path),
        "acceptancePath": str(payload / "acceptance.json"),
        "acceptanceSha256": digest(payload / "acceptance.json"),
        "originalStatus": validated["acceptance"]["status"],
        "actualCheckerExit": qualification["actualCheckerExit"],
        **validated,
    }


def merge_inventory(output: dict[str, str], incoming: dict[str, str]) -> None:
    for name, expected in incoming.items():
        require(name not in output or output[name] == expected,
                "computation modules contain conflicting input identities")
        output[name] = expected


def assemble(binary: Path, evidence: Path, modules: dict[str, Path], *,
             acquisition_tool_snapshots: Path | None = None) -> dict:
    binary = binary.resolve(strict=True)
    evidence = evidence.absolute()
    require(set(modules) == set(MODULES), "all nine computation modules are required")
    require(not evidence.exists(), "assembled evidence must not already exist")
    snapshots = None
    snapshot_index_hash = None
    if acquisition_tool_snapshots is not None:
        acquisition_tool_snapshots = acquisition_tool_snapshots.resolve(strict=True)
        snapshot_index_hash = digest(acquisition_tool_snapshots)
        snapshots = json.loads(acquisition_tool_snapshots.read_text())
        require(isinstance(snapshots, dict), "acquisition tool snapshot index differs")
        for expected, reference in snapshots.items():
            require(isinstance(reference, dict) and reference.get("sha256") == expected
                    and digest(Path(reference["path"])) == expected,
                    "retained computation acquisition tool differs")
    inputs = [module_input(binary, module_id, modules[module_id], retained_tool_snapshots=snapshots)
              for module_id in MODULES]
    identities: dict[str, str] = {}
    artifacts: dict[str, str] = {}
    observations = []
    for item in inputs:
        program_inputs = {name: expected for name, expected in item["identities"].items()
                          if not is_acquisition_tool(Path(name))}
        merge_inventory(identities, program_inputs)
        merge_inventory(artifacts, item["artifacts"])
        observations.append(item["observation"])
    require(not any(name in identities and identities[name] != expected
                    for name, expected in artifacts.items()),
            "computation source and artifact identities conflict")
    program_rows = [row for row in observations if row["lane"] == "program"]
    require(len({row["programSha256"] for row in program_rows}) == 1,
            "checked-program modules must retain the same matrix program")
    aot_cancel = next(row for row in observations if row["lane"] == "aot" and row["scenario"] == "cancel")
    require(promoted_observed(aot_cancel), "AOT cancellation lacks a promoted-tier witness")
    jit_lanes = {row["lane"] for row in observations
                 if row["scenario"] == "cancel" and tier_observed(row, 1)}
    status = "passed-vj-only" if {"source", "program"} <= jit_lanes else "incomplete-jit-coverage"

    evidence.mkdir(parents=True)
    for item in inputs:
        lane, scenario = MODULES[item["moduleId"]]
        scenario_root = evidence / lane / scenario
        original = Path(item["payload"]) / lane / scenario
        copy_retained(original, scenario_root)
        require(payload_inventory(scenario_root) == payload_inventory(original),
                "copied computation scenario differs")
    matrix_program = evidence / "program.vjp"
    copy_retained(Path(program_rows[0]["program"]), matrix_program)
    matrix_program_hash = digest(matrix_program)
    require(matrix_program_hash == program_rows[0]["programSha256"],
            "copied checked-program artifact differs")
    artifacts[str(matrix_program)] = matrix_program_hash
    for path in (Path(__file__).resolve(), QUALIFIER):
        identities[str(path)] = digest(path)
    write_json(evidence / "identities.json", identities)
    write_json(evidence / "artifacts.json", artifacts)
    write_json(evidence / "source-input-reference.json", {
        "schema": "vj.vj-only-inputs/v1", "producerSha256": digest(binary),
        "sourceInventory": identities, "producerCopied": False, "nodeComparisons": "not run",
    })
    references = [{key: value for key, value in item.items()
                   if key not in {"identities", "artifacts", "observation", "acceptance"}}
                  for item in inputs]
    write_json(evidence / "input-modules.json", references)
    if snapshots is not None:
        copy_retained(acquisition_tool_snapshots, evidence / "acquisition-tool-snapshots.json")
        require(digest(evidence / "acquisition-tool-snapshots.json") == snapshot_index_hash
                and digest(acquisition_tool_snapshots) == snapshot_index_hash,
                "acquisition tool snapshot index changed")
    for item in inputs:
        require(digest(Path(item["receipt"])) == item["receiptSha256"],
                "computation owner receipt changed during assembly")
        receipt_options = {"retained_tool_snapshots": snapshots} if snapshots else {}
        verify_receipt(Path(item["receipt"]), binary, **receipt_options)
    result = {
        "status": status, "mode": "vj-only-module-assembly", "nodeComparisons": "not run",
        "performance": "unknown", "fullReplacementGate": False,
        "producerSha256": digest(binary), "observations": observations, "artifacts": artifacts,
        "validatedResponses": sum(row["validatedResponses"] for row in observations),
        "tierExecutionRequestAttribution": "isolated-single-work-activation",
        "jitCoverageLanes": sorted(jit_lanes),
        "requiredWarmedJitLanes": sorted({"source", "program"} - jit_lanes),
        "inputModules": "input-modules.json",
    }
    write_json(evidence / "acceptance.json", result)
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", required=True, type=Path)
    parser.add_argument("--evidence", required=True, type=Path)
    parser.add_argument("--acquisition-tool-snapshots", type=Path,
                        help="pinned SHA256-to-reference index for retained acquisition tool versions")
    parser.add_argument("--module", required=True, action="append", metavar="MODULE=RECEIPT",
                        help="repeat for all nine independently qualified computation modules")
    args = parser.parse_args()
    modules = {}
    for value in args.module:
        module_id, separator, receipt = value.partition("=")
        if not separator or module_id not in MODULES or module_id in modules or not receipt:
            parser.error("--module requires one unique supported MODULE=RECEIPT")
        modules[module_id] = Path(receipt)
    try:
        result = assemble(args.binary, args.evidence, modules,
                          acquisition_tool_snapshots=args.acquisition_tool_snapshots)
    except Exception as error:
        print(f"computation module assembly failed: {error}", file=sys.stderr)
        return 1
    print(json.dumps({"status": result["status"], "observations": len(result["observations"]),
                      "validatedResponses": result["validatedResponses"],
                      "requiredWarmedJitLanes": result["requiredWarmedJitLanes"]}))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
