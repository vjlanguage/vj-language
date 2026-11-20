#!/usr/bin/env python3
"""Validate and summarize retained P1 route-stack acquisition cells."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import sys


class AnalysisError(Exception):
    pass


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def verify_manifest(root: Path, plan: dict[str, object]) -> dict[str, object]:
    manifest_path = root / "evidence-files.sha256.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    expected = {row["path"]: row for row in manifest["files"]}
    actual = {path.relative_to(root).as_posix(): path for path in root.rglob("*")
              if path.is_file() and path != manifest_path}
    if set(actual) != set(expected):
        raise AnalysisError("evidence file inventory differs from its sealed manifest")
    for relative, path in actual.items():
        row = expected[relative]
        if path.stat().st_size != row["bytes"] or sha256(path) != row["sha256"]:
            raise AnalysisError("evidence file differs from its sealed manifest: " + relative)
    total = sum(row["bytes"] for row in manifest["files"]) + manifest_path.stat().st_size
    if total != plan["storage"]["afterBytes"]:
        raise AnalysisError("acquisition plan byte total differs from sealed evidence")
    if total > plan["storage"]["budgetBytes"]:
        raise AnalysisError("sealed acquisition exceeds its declared evidence budget")
    return manifest


def summarize_routes(cells: list[dict[str, object]], producer_ids: dict[str, str]) -> dict[str, object]:
    routes: dict[str, list[dict[str, object]]] = {}
    for cell in cells:
        route = cell["route"]["path"]
        if cell.get("producerSha256") not in producer_ids:
            raise AnalysisError("cell producer is not declared by the acquisition plan")
        counts = cell.get("httpStatusCounts", {})
        responses = cell.get("requestsValidatedDuringSample")
        if not isinstance(responses, int) or responses < 100 or counts != {"200": responses}:
            raise AnalysisError("cell did not validate a sustained HTTP 200 response set")
        if cell.get("responseStable") is not True:
            raise AnalysisError("cell did not preserve a stable response body")
        routes.setdefault(route, []).append(cell)

    summaries: dict[str, object] = {}
    for route, route_cells in sorted(routes.items()):
        baseline_sha, candidate_sha = producer_ids
        by_producer = {
            producer_sha: [cell for cell in route_cells if cell["producerSha256"] == producer_sha]
            for producer_sha in producer_ids
        }
        digests = {cell["canonicalBodySha256"] for cell in route_cells}
        complete = all(len(by_producer[producer_sha]) == 2 for producer_sha in producer_ids)
        stable = len(digests) == 1
        summaries[route] = {
            "status": "passed-scoped" if complete and stable else "partial-or-mismatched",
            "ga1Cells": len(by_producer[baseline_sha]),
            "candidateCells": len(by_producer[candidate_sha]),
            "validatedRequestsByCell": {
                cell["cell"]: cell["requestsValidatedDuringSample"] for cell in route_cells
            },
            "canonicalResponseDigests": sorted(str(digest) for digest in digests),
            "sameResponseAcrossObservedCells": stable,
        }
    return summaries


def analyze(root: Path) -> dict[str, object]:
    plan = json.loads((root / "acquisition-plan.json").read_text(encoding="utf-8"))
    manifest = verify_manifest(root, plan)
    repository = Path(__file__).resolve().parents[2]
    owner_paths = {
        "profileOwnerSha256": root / "profile_sustained_routes.py",
        "serviceCorrectnessRunnerSha256": repository / "scripts/checks/product/check_vj_service_correctness.py",
        "portLeaseOwnerSha256": repository / "scripts/checks/product/vjblog/run_ga_module.py",
    }
    source_state: dict[str, dict[str, object]] = {}
    for identity, owner_path in owner_paths.items():
        recorded = plan["inputIdentity"].get(identity)
        current = sha256(owner_path) if owner_path.is_file() else None
        source_state[identity] = {
            "recordedSha256": recorded,
            "currentSha256": current,
            "currentMatchesAcquisition": current == recorded,
        }
    if source_state["profileOwnerSha256"]["currentMatchesAcquisition"] is not True:
        raise AnalysisError("retained acquisition profile owner differs from its pinned identity")
    producer_ids = {
        plan["producerPair"]["baseline"]["sha256"]: "ga1",
        plan["producerPair"]["candidate"]["sha256"]: "candidate",
    }
    expected_artifacts = {
        plan["producerPair"]["baseline"]["sha256"]: {
            "api.vjp": plan["inputIdentity"]["baselineApiArtifactSha256"],
            "migration.vjp": plan["inputIdentity"]["baselineMigrationArtifactSha256"],
        },
        plan["producerPair"]["candidate"]["sha256"]: {
            "api.vjp": plan["inputIdentity"]["candidateApiArtifactSha256"],
            "migration.vjp": plan["inputIdentity"]["candidateMigrationArtifactSha256"],
        },
    }
    cells: list[dict[str, object]] = []
    for directory in sorted(path for path in root.iterdir() if path.is_dir()):
        result_path = directory / "result.json"
        if not result_path.is_file():
            continue
        result = json.loads(result_path.read_text(encoding="utf-8"))
        if result.get("cell") != directory.name:
            raise AnalysisError("cell label differs from its result record: " + directory.name)
        producer = result["producerSha256"]
        if producer not in expected_artifacts or \
                result.get("apiArtifactSha256") != expected_artifacts[producer]["api.vjp"] or \
                result.get("migrationArtifactSha256") != expected_artifacts[producer]["migration.vjp"]:
            raise AnalysisError("cell producer or AOT artifacts differ from the acquisition plan: " + directory.name)
        command_path = directory / "api/command.json"
        command = json.loads(command_path.read_text(encoding="utf-8"))
        if "VJ_STARTUP_TRACE_FILE" in command.get("environment", {}):
            raise AnalysisError("startup trace was enabled in a stack-only acquisition: " + directory.name)
        sample_path = directory / "sample.txt"
        if not sample_path.is_file() or sample_path.stat().st_size != result["sampleBytes"] or \
                sha256(sample_path) != result["sampleSha256"]:
            raise AnalysisError("cell sample does not match its recorded identity: " + directory.name)
        sample = sample_path.read_text(encoding="utf-8", errors="replace")
        if f"Process:         vj [{result['apiPid']}]" not in sample or "Code Type:       ARM64" not in sample:
            raise AnalysisError("cell sample identity or architecture differs: " + directory.name)
        result["sampleSha256Verified"] = True
        cells.append(result)

    routes = summarize_routes(cells, producer_ids)
    fully_accepted = [route for route, row in routes.items() if row["status"] == "passed-scoped"]
    return {
        "schema": "vj.p1.route-stack-offline-summary/v1",
        "acquisitionRoot": str(root.resolve()),
        "sourceAcquisitionStatus": plan["status"],
        "sourceAcquisitionFailure": plan.get("failure"),
        "sealedManifestFiles": len(manifest["files"]),
        "completeCellCount": len(cells),
        "acceptedRoutes": fully_accepted,
        "routes": routes,
        "acquisitionSourceState": source_state,
        "scope": "CPU-stack attribution only; not a performance comparison or P1 acceptance.",
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("evidence_root", type=Path, nargs="+")
    arguments = parser.parse_args()
    try:
        reports = [analyze(root) for root in arguments.evidence_root]
    except (AnalysisError, OSError, KeyError, TypeError, ValueError, json.JSONDecodeError) as error:
        print(f"P1 route-stack analysis failed: {error}", file=sys.stderr)
        return 1
    print(json.dumps(reports, sort_keys=True, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
