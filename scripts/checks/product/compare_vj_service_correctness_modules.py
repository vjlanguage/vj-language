#!/usr/bin/env python3
"""Compare independently accepted service workload and execution-lane evidence."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import shutil
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_vj_service_correctness import (
    compare_cross_lane_responses,
    compare_database_state_summaries,
    require,
    strict_json,
    write_json,
)


LANES = ("source", "program", "aot")
WORKLOADS = ("express", "blog")


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def snapshot_input(receipt_path: Path, output: Path, lane: str, workload: str) -> tuple[dict, Path, Path]:
    """Capture one module's comparison inputs under the comparison's own run."""
    destination = output / "inputs" / f"{lane}-{workload}"
    destination.mkdir(parents=True, exist_ok=False)
    receipt_copy = destination / "receipt.json"
    shutil.copyfile(receipt_path, receipt_copy)
    receipt = strict_json(receipt_copy.read_bytes())
    source = Path(str(receipt.get("evidence", ""))).resolve() / "service-correctness"
    shutil.copyfile(source / "acceptance.json", destination / "acceptance.json")
    shutil.copyfile(source / "identities.json", destination / "identities.json")
    request_subdir = Path(lane) / ("express" if workload == "express" else "blog/api")
    request_destination = destination / request_subdir
    request_destination.mkdir(parents=True)
    for request in (source / request_subdir).glob("request-*.json"):
        shutil.copyfile(request, request_destination / request.name)
    if workload == "blog":
        shutil.copyfile(source / lane / "blog" / "database.json",
                        destination / lane / "blog" / "database.json")
    return receipt, destination, receipt_copy


def workload_inputs(receipt: dict, acceptance: dict, identities: dict, workload: str) -> dict[str, str]:
    """Identify application source and the selected producer's standard library."""
    package = Path(str(acceptance.get("packageRoot", "")))
    require(package.is_absolute(), "workload package root is missing")
    if workload == "blog" and str(package / "api.vj") not in identities:
        package = package / "vjblog"
    binaries = [Path(name) for name, digest in identities.items()
                if digest == receipt.get("producerSha256") and Path(name).name == "vj"]
    require(len(binaries) == 1, "workload input identities do not identify the producer")
    producer_root = binaries[0].parent.parent
    result: dict[str, str] = {}
    for name, digest in identities.items():
        path = Path(name)
        if path.is_relative_to(producer_root / "cpp-runtime/stdlib") or path.is_relative_to(producer_root / "stdlib"):
            result["stdlib/" + path.relative_to(producer_root).as_posix()] = digest
        elif path.is_relative_to(package):
            relative = path.relative_to(package)
            if workload == "blog" and (path.suffix == ".vj" or relative.as_posix() == "vj.json"):
                result["application/" + relative.as_posix()] = digest
            elif workload == "express" and relative.as_posix() in {
                "benchmarks/http/vjExpressBenchmarkServer.vj", "vj.json"
            }:
                result["application/" + relative.as_posix()] = digest
    required = "application/api.vj" if workload == "blog" else "application/benchmarks/http/vjExpressBenchmarkServer.vj"
    require(required in result and any(key.startswith("stdlib/") for key in result),
            f"{workload}: workload or standard library identities are missing")
    return result


def require_matching_workload_inputs(workload: str, lane_inputs: dict[str, dict[str, str]]) -> None:
    require(all(lane_inputs[lane] == lane_inputs[LANES[0]] for lane in LANES[1:]),
            f"{workload}: source/program/AOT workload inputs differ")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--evidence", type=Path, required=True)
    for lane in LANES:
        for workload in WORKLOADS:
            parser.add_argument(f"--{lane}-{workload}", type=Path, required=True)
    args = parser.parse_args()
    output = args.evidence.resolve()
    output.mkdir(parents=True, exist_ok=False)
    report: dict[str, object] = {"status": "in-progress", "lanes": {}, "workloads": list(WORKLOADS)}
    try:
        lane_roots: dict[tuple[str, str], Path] = {}
        database_summaries = {}
        producer_hashes = set()
        target_identities = set()
        workload_input_sets: dict[str, dict[str, dict[str, str]]] = {workload: {} for workload in WORKLOADS}
        for lane in LANES:
            lane_acceptance = {}
            for workload in WORKLOADS:
                receipt_path = getattr(args, f"{lane}_{workload}").resolve()
                receipt, snapshot, receipt_copy = snapshot_input(receipt_path, output, lane, workload)
                module_id = f"service-correctness-{lane}-{workload}"
                require(receipt.get("module") == module_id and receipt.get("status") == "passed" and
                        receipt.get("exitCode") == 0 and receipt.get("scratchCleanup") == "complete",
                        f"missing accepted module receipt: {module_id}")
                evidence = Path(str(receipt.get("evidence", ""))).resolve()
                acceptance_path = snapshot / "acceptance.json"
                acceptance = strict_json(acceptance_path.read_bytes())
                require(acceptance.get("status") == "passed-scoped" and
                        acceptance.get("inputStability") == "verified" and
                        acceptance.get("workloads") == [workload] and
                        set(acceptance.get("lanes", {})) == {lane} and
                        acceptance["lanes"][lane].get("status") == "passed",
                        f"module evidence does not match its receipt: {module_id}")
                response_count_key = "expressValidatedResponses" if workload == "express" else "blogValidatedResponses"
                require(acceptance["lanes"][lane].get(response_count_key, 0) > 0,
                        f"module has no validated responses: {module_id}")
                identities = strict_json((snapshot / "identities.json").read_bytes())
                workload_input_sets[workload][lane] = workload_inputs(receipt, acceptance, identities, workload)
                lane_acceptance[workload] = {
                    "receipt": str(receipt_path),
                    "receiptSha256": sha256(receipt_copy),
                    "snapshotReceipt": str(receipt_copy),
                    "evidence": str(evidence),
                    "producerSha256": receipt.get("producerSha256"),
                    "validatedResponses": acceptance["lanes"][lane][response_count_key],
                }
                producer_hashes.add(receipt.get("producerSha256"))
                target_identities.add(receipt.get("targetIdentity"))
                request_root = snapshot / lane
                if workload == "express":
                    lane_roots[(lane, "express")] = request_root / "express"
                if workload == "blog":
                    lane_roots[(lane, "blog/api")] = request_root / "blog" / "api"
                    database_summaries[lane] = strict_json(
                        (request_root / "blog" / "database.json").read_bytes())
            report["lanes"][lane] = lane_acceptance

        require(len(producer_hashes) == 1 and None not in producer_hashes,
                "service modules use different producers")
        require(len(target_identities) == 1 and None not in target_identities,
                "service modules use different target identities")
        for workload, lane_inputs in workload_input_sets.items():
            require_matching_workload_inputs(workload, lane_inputs)
        response_comparison = compare_cross_lane_responses(
            output, list(LANES), ("express", "blog/api"), lane_roots)
        require(response_comparison["canonicalResponseHashesMatch"],
                "source/program/AOT canonical service responses differ")
        require(response_comparison["statusesMatch"],
                "source/program/AOT HTTP response statuses differ")
        database_comparison = compare_database_state_summaries(database_summaries)
        require(database_comparison["allLaneStatesEqual"],
                "source/program/AOT Blog database states differ")
        report.update({
            "status": "passed-scoped",
            "targetIdentity": next(iter(target_identities)),
            "producerSha256": next(iter(producer_hashes)),
            "responseComparison": response_comparison,
            "databaseComparison": database_comparison,
            "inputEvidence": "six accepted, input-stable workload/lane receipts",
        })
    except BaseException as error:
        report.update(status="failed", error=f"{type(error).__name__}: {error}")
        raise
    finally:
        write_json(output / "acceptance.json", report)
    print(json.dumps(report))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
