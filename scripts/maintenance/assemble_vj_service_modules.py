#!/usr/bin/env python3
"""Retain six accepted service modules as one read-only correctness payload."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
from typing import Any

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
import scripts.checks.product.vjblog.run_ga_module as ga
from check_vj_service_correctness import (
    compare_cross_lane_responses,
    compare_database_state_summaries,
    digest,
    expected_service_response_counts,
    program_inputs,
    require,
    strict_json,
    write_json,
)
from correctness_evidence import is_acquisition_tool

LANES = ("source", "program", "aot")
WORKLOADS = ("express", "blog")
MODES = ("diagnosticTiers", "functionTiming", "coordinatedTiers",
         "baselineTierOnly", "midTierOnly", "gcStress")
CORE_FILES = ("identities.json", "identities-final.json", "input-archive.json", "inputs.tar.gz")


def read_json(path: Path) -> Any:
    return strict_json(path.read_bytes())


def reference(path: Path) -> dict[str, str]:
    return {"path": str(path), "sha256": digest(path)}


def acquisition_tool_snapshots(path: Path | None) -> dict[str, Any] | None:
    if path is None:
        return None
    require(path.is_absolute() and not path.is_symlink(), "acquisition tool index must be an absolute file")
    path = path.resolve(strict=True)
    entries = read_json(path)
    require(isinstance(entries, dict) and bool(entries), "acquisition tool index is empty")
    for sha256, entry in entries.items():
        require(isinstance(entry, dict) and set(entry) == {"path", "sha256"} and
                entry["sha256"] == sha256, "acquisition tool index identity differs")
        retained = Path(entry["path"])
        require(retained.is_absolute() and not retained.is_symlink() and retained.is_file() and
                retained.resolve(strict=True) == retained and digest(retained) == sha256,
                "retained acquisition tool bytes differ")
    return {"index": reference(path), "entries": entries}


def verify_retained_inputs(identities: dict[str, str], current_program: dict[str, str],
                           archive: Path, snapshots: dict[str, Any]) -> dict[str, Any]:
    tools = {name: sha256 for name, sha256 in identities.items() if is_acquisition_tool(Path(name))}
    require({name: sha256 for name, sha256 in identities.items() if name not in tools} == current_program,
            "retained service program inputs differ from the current product")
    authenticated = {}
    archived = {name: sha256 for name, sha256 in tools.items() if sha256 not in snapshots["entries"]}
    for name, sha256 in tools.items():
        if sha256 in snapshots["entries"]:
            authenticated[name] = {"snapshot": snapshots["entries"][sha256]}
    if archived:
        with tarfile.open(archive, mode="r:gz") as retained:
            for name, sha256 in archived.items():
                member = retained.getmember(name.lstrip("/"))
                require(member.isfile(), f"archived acquisition tool is missing: {name}")
                stream = retained.extractfile(member)
                require(stream is not None, f"archived acquisition tool is unreadable: {name}")
                require(hashlib.sha256(stream.read()).hexdigest() == sha256,
                        f"archived acquisition tool bytes differ: {name}")
                authenticated[name] = {"archive": str(archive), "member": member.name, "sha256": sha256}
    return {"mode": "current-verifier-retained-acquisition-tools", "index": snapshots["index"],
            "programInputs": "current-byte-identical", "acquisitionTools": authenticated}


def process_passed(directory: Path, binary: Path, verb: str) -> None:
    command = read_json(directory / "command.json").get("command", [])
    require(len(command) > 2 and command[:2] == [str(binary), verb],
            f"process uses a different producer or operation: {directory}")
    retirement = read_json(directory / "exit.json")
    require(type(retirement.get("exit")) is int and retirement["exit"] == 0 and
            type(retirement.get("expectedExit")) is int and retirement["expectedExit"] == 0 and
            retirement.get("forced") is False and retirement.get("childReaped") is True and
            retirement.get("processGroupExited") is True and retirement.get("interrupted") is None and
            retirement.get("retirementError") is None,
            f"process did not retire cleanly: {directory}")


def load_module(binary: Path, lane: str, workload: str, receipt_path: Path,
                identity: str, producer: str, snapshots: dict[str, Any] | None = None,
                current_program: dict[str, str] | None = None) -> dict[str, Any]:
    module_id = f"service-correctness-{lane}-{workload}"
    receipt_path = receipt_path.resolve(strict=True)
    receipt = read_json(receipt_path)
    current_fingerprint = ga.module_fingerprint(module_id)
    fingerprint = receipt.get("moduleSourceFingerprint") if snapshots else current_fingerprint
    require(isinstance(fingerprint, str) and len(fingerprint) == 64,
            f"service module fingerprint is missing: {module_id}")
    canonical = ga.receipt_path(module_id, identity, producer, fingerprint).resolve(strict=True)
    require(receipt_path == canonical and (snapshots is not None or
            ga.receipt_is_current(module_id, identity, producer)),
            f"service module is not the current GA receipt: {module_id}")
    require(receipt.get("schema") == "vjblog-ga-module-result/v1" and
            receipt.get("runnerContractVersion") == ga.RUNNER_CONTRACT_VERSION and
            receipt.get("moduleSourceFingerprint") == fingerprint and
            receipt.get("module") == module_id and receipt.get("status") == "passed" and
            receipt.get("exitCode") == 0 and receipt.get("scratchCleanup") == "complete" and
            receipt.get("targetIdentity") == identity and receipt.get("producerSha256") == producer,
            f"service module identity or acceptance differs: {module_id}")
    payload = Path(receipt["evidence"]).resolve(strict=True) / "service-correctness"
    command = receipt.get("command", [])
    require(len(command) == 9 and command[1:] == [
        str(ROOT / "scripts/checks/product/check_vj_service_correctness.py"), str(binary),
        "--evidence", str(payload), "--lanes", lane, "--workloads", workload],
        f"service module command differs from its scope: {module_id}")
    acceptance = read_json(payload / "acceptance.json")
    require(acceptance.get("status") == "passed-scoped" and
            acceptance.get("inputStability") == "verified" and
            acceptance.get("workloads") == [workload] and
            set(acceptance.get("lanes", {})) == {lane} and
            acceptance["lanes"][lane].get("status") == "passed" and
            all(acceptance.get(mode) is False for mode in MODES),
            f"service module is not an isolated normal-mode pass: {module_id}")
    count_key = workload + "ValidatedResponses"
    expected_count = expected_service_response_counts(False)[count_key]
    require(acceptance["lanes"][lane].get(count_key) == expected_count,
            f"service module response count differs: {module_id}")
    identities = read_json(payload / "identities.json")
    require(identities == read_json(payload / "identities-final.json") and
            identities.get(str(binary)) == producer,
            f"service module acquisition inputs changed: {module_id}")
    archive = read_json(payload / "input-archive.json")
    require(archive.get("schema") == "vj.input-archive.v1" and
            archive.get("path") == "inputs.tar.gz" and archive.get("byteVerification") == "passed" and
            archive.get("entries") == len(identities) and
            archive.get("bytes") == (payload / "inputs.tar.gz").stat().st_size and
            archive.get("sha256") == digest(payload / "inputs.tar.gz"),
            f"service module input archive differs: {module_id}")
    replay = None
    if snapshots is not None:
        require(current_program is not None, "current program inventory is missing")
        replay = verify_retained_inputs(identities, current_program, payload / "inputs.tar.gz", snapshots)
    lane_root = payload / lane
    require({path.name for path in lane_root.iterdir()} == {workload},
            f"service module contains a different workload: {module_id}")
    request_root = lane_root / ("express" if workload == "express" else "blog/api")
    requests = [read_json(path) for path in sorted(request_root.glob("request-*.json"))]
    readiness = [read_json(path) for path in sorted(request_root.glob("readiness-*.json"))]
    require(len(requests) == expected_count - 1 and
            all(row.get("validated") is True for row in requests) and
            sum(row.get("validated") is True for row in readiness) == 1,
            f"raw service response population differs: {module_id}")
    roles = ("express",) if workload == "express" else ("migration", "api", "worker")
    artifact_identities = read_json(payload / "artifact-identities.json") if lane != "source" else {}
    for role in roles:
        process_root = lane_root / "express" if workload == "express" else lane_root / "blog" / role
        process_passed(process_root, binary, "run")
        if lane != "source":
            artifact = payload / "artifacts" / lane / (role + ".vjp")
            require(artifact_identities.get(str(artifact)) == digest(artifact),
                    f"service artifact identity differs: {module_id}/{role}")
            process_passed(payload / "build" / lane / role, binary, "build")
    require(lane == "source" or set(artifact_identities) == {
        str(payload / "artifacts" / lane / (role + ".vjp")) for role in roles},
        f"service artifact scope differs: {module_id}")
    return {"module": module_id, "lane": lane, "workload": workload, "payload": payload,
            "moduleSourceFingerprint": fingerprint, "currentModuleSourceFingerprint": current_fingerprint,
            "acquisitionToolReplay": replay,
            "receipt": reference(receipt_path), "acceptance": reference(payload / "acceptance.json"),
            "core": {name: reference(payload / name) for name in CORE_FILES},
            "identities": identities, "archive": archive, "result": acceptance,
            "artifactIdentities": artifact_identities}


def retain(source: Path, destination: Path, output: Path) -> list[dict[str, str]]:
    """Clone immutable module files, checking each retained byte against its source."""
    if source.is_dir():
        if destination.exists():
            require(destination.is_dir(), f"retained path collides: {destination}")
            retained = []
            for child in sorted(source.iterdir()):
                retained.extend(retain(child, destination / child.name, output))
            return retained
        files = sorted(path for path in source.rglob("*") if path.is_file())
    else:
        files = [source]
    expected = {path: digest(path) for path in files}
    destination.parent.mkdir(parents=True, exist_ok=True)
    if destination.exists():
        require(source.is_file() and destination.is_file() and digest(destination) == expected[source],
                f"retained file differs between modules: {destination}")
    elif sys.platform == "darwin":
        subprocess.run(["cp", "-cR", str(source), str(destination)], check=True)
    elif source.is_dir():
        shutil.copytree(source, destination)
    else:
        shutil.copy2(source, destination)
    retained = []
    for path, sha256 in expected.items():
        target = destination / path.relative_to(source) if source.is_dir() else destination
        require(target.is_file() and digest(target) == sha256, f"retained bytes differ: {target}")
        retained.append({"source": str(path), "path": target.relative_to(output).as_posix(), "sha256": sha256})
    return retained


def assemble(binary: Path, output: Path, receipts: dict[tuple[str, str], Path], *,
             acquisition_tool_index: Path | None = None) -> dict[str, Any]:
    binary = binary.resolve(strict=True)
    output = output.resolve()
    require(set(receipts) == {(lane, workload) for lane in LANES for workload in WORKLOADS},
            "exactly six service lane/workload receipts are required")
    require(not output.exists(), "assembled evidence must use a new directory")
    identity, producer = ga.module_identity("service-correctness-source-express", binary.parent.parent)
    require(producer == digest(binary), "GA producer differs from the selected binary")
    snapshots = acquisition_tool_snapshots(acquisition_tool_index)
    current_program = program_inputs(binary) if snapshots is not None else None
    modules = [load_module(binary, lane, workload, receipts[(lane, workload)], identity, producer,
                           snapshots, current_program)
               for lane in LANES for workload in WORKLOADS]
    first = modules[0]
    require(all(module["identities"] == first["identities"] and module["archive"] == first["archive"] and
                module["result"].get("packageRoot") == first["result"].get("packageRoot") for module in modules),
            "service modules have different acquisition inputs or package roots")
    output.mkdir(parents=True, exist_ok=False)
    result: dict[str, Any] = {
        "status": "in-progress", "metrics": "unknown", "nodeRatios": "unknown",
        "nodeComparisons": "not run", "fullReplacementGate": False,
        "packageRoot": first["result"]["packageRoot"], "workloads": list(WORKLOADS),
        **{mode: False for mode in MODES}, "lanes": {}, "targetIdentity": identity,
        "producerSha256": producer, "assembly": "read-only accepted service modules", "scoreIncrement": 0,
    }
    try:
        core_retention = []
        for name in CORE_FILES:
            core_retention.extend(retain(first["payload"] / name, output / name, output))
        artifact_identities: dict[str, str] = {}
        manifest = {"schema": "vj.service-module-assembly.v1", "targetIdentity": identity,
                    "producerSha256": producer, "coreOwner": first["module"],
                    "retainedCore": core_retention, "modules": []}
        for module in modules:
            lane, workload, payload = module["lane"], module["workload"], module["payload"]
            retained = retain(payload / lane, output / lane, output)
            for subtree in ("build", "artifacts"):
                if (payload / subtree).exists():
                    retained.extend(retain(payload / subtree, output / subtree, output))
            for name, sha256 in module["artifactIdentities"].items():
                require(name not in artifact_identities or artifact_identities[name] == sha256,
                        f"generated artifact identity conflicts: {name}")
                artifact_identities[name] = sha256
            result["lanes"].setdefault(lane, {"status": "passed"}).update(
                {workload + "ValidatedResponses": module["result"]["lanes"][lane][workload + "ValidatedResponses"]})
            manifest["modules"].append({"module": module["module"], "receipt": module["receipt"],
                "moduleSourceFingerprint": module["moduleSourceFingerprint"],
                "currentModuleSourceFingerprint": module["currentModuleSourceFingerprint"],
                "acquisitionToolReplay": module["acquisitionToolReplay"],
                "payloadRoot": str(payload), "acceptance": module["acceptance"],
                "core": module["core"], "retainedFiles": retained})
        if artifact_identities:
            write_json(output / "artifact-identities.json", artifact_identities)
        responses = compare_cross_lane_responses(output, list(LANES))
        require(responses["canonicalResponseHashesMatch"] and
                all(row["statusDifferenceCount"] == 0 for row in responses["workloads"].values()),
                "source/program/AOT canonical responses or statuses differ")
        summaries = {lane: read_json(output / lane / "blog/database.json") for lane in LANES}
        require(all(isinstance(row.get("semanticStateSha256"), str) and
                    len(row["semanticStateSha256"]) == 64 for row in summaries.values()),
                "a Blog database semantic-state digest is missing")
        databases = compare_database_state_summaries(summaries)
        require(databases["allLaneStatesEqual"], "source/program/AOT Blog database effects differ")
        for module in modules:
            for ref in (module["receipt"], module["acceptance"], *module["core"].values()):
                require(digest(Path(ref["path"])) == ref["sha256"],
                        f"input module changed while assembling: {module['module']}")
        require(digest(binary) == producer, "producer changed while assembling")
        if snapshots is not None:
            require(program_inputs(binary) == current_program, "program inputs changed while assembling")
            require(acquisition_tool_snapshots(acquisition_tool_index) == snapshots,
                    "retained acquisition tool index changed while assembling")
        write_json(output / "cross-lane-response-comparison.json", responses)
        write_json(output / "cross-lane-database-state.json", databases)
        write_json(output / "input-modules.json", manifest)
        result.update(status="passed-scoped", inputStability="verified",
                      crossLaneResponseComparison=responses, crossLaneDatabaseState=databases,
                      inputModules=reference(output / "input-modules.json"))
    except Exception as error:
        result.update(status="failed", error=f"{type(error).__name__}: {error}")
        raise
    finally:
        write_json(output / "acceptance.json", result)
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--acquisition-tool-snapshots", type=Path)
    for lane in LANES:
        for workload in WORKLOADS:
            parser.add_argument(f"--{lane}-{workload}", type=Path, required=True)
    args = parser.parse_args()
    result = assemble(args.binary, args.evidence, {
        (lane, workload): getattr(args, f"{lane}_{workload}") for lane in LANES for workload in WORKLOADS},
        acquisition_tool_index=args.acquisition_tool_snapshots)
    print(json.dumps(result))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
