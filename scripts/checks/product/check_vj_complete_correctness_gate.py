#!/usr/bin/env python3
"""Authenticate the current VJ-only correctness prerequisite before comparisons.

This checker deliberately does not admit Node.js or performance work.  It
proves that the current ReleaseSafe VJ evidence covers the product paths that
must be stable before a cross-runtime gate can be assembled.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import tarfile
from typing import Any

ROOT = Path(__file__).resolve().parents[3]
ARCHIVE_ROOT = Path("~/.local/share/vj/evidence-archive").expanduser()


def archive_json(cohort: str, member: str) -> Any:
    archive = ARCHIVE_ROOT / f"{cohort}.tar.gz"
    if not archive.is_file():
        raise ValueError(f"required evidence archive is missing: {cohort}")
    with tarfile.open(archive, "r:gz") as stream:
        item = stream.extractfile(member)
        if item is None:
            raise ValueError(f"required archive member is missing: {cohort}/{member}")
        return json.loads(item.read())


def require(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)


def check_service() -> dict[str, Any]:
    value = archive_json(
        "telemetry-sustained-20261020-service-correctness-current-releasesafe-fixed-all",
        "acceptance.json",
    )
    lanes = value.get("lanes", {})
    require(value.get("status") == "passed-scoped", "service correctness is not passed")
    require(value.get("inputStability") == "verified", "service input stability is not verified")
    require(set(lanes) == {"source", "program", "aot"}, "service lanes are incomplete")
    require(all(row.get("status") == "passed" and
                row.get("expressValidatedResponses") == 8 and
                row.get("blogValidatedResponses") == 94 for row in lanes.values()),
            "service response population is incomplete")
    return {"lanes": sorted(lanes), "expressResponsesPerLane": 8, "blogResponsesPerLane": 94}


def check_blog() -> dict[str, Any]:
    cohorts = {
        "source": "telemetry-sustained-20261020-vjblog-application-vj-only-current-releasesafe",
        "program": "telemetry-sustained-20261020-vjblog-application-program-vj-only-current-releasesafe",
        "aot": "telemetry-sustained-20261020-vjblog-application-aot-vj-only-current-releasesafe",
    }
    lanes = {}
    for lane, cohort in cohorts.items():
        result = archive_json(cohort, "result.json")
        state = archive_json(cohort, "state.json")
        coverage = archive_json(cohort, "vj/coverage.json")
        registered = {(row["method"], row["path"]) for row in coverage.get("registered", [])}
        covered = {tuple(row) for row in coverage.get("covered", [])}
        require(result.get("scope") == "VJ-only", f"Blog {lane} is not VJ-only")
        require(result.get("nodeComparisons") == "not run", f"Blog {lane} contains Node comparison")
        require(state.get("state") == "complete-vj-only-acquisition" and state.get("mismatches") == 0,
                f"Blog {lane} acquisition is incomplete")
        require(result.get("casesPerRuntime") == 75, f"Blog {lane} case population is incomplete")
        require(registered == covered, f"Blog {lane} route coverage is incomplete")
        lanes[lane] = {"cases": 75, "registeredRoutes": len(registered), "mismatches": 0}
    return lanes


def check_worker() -> dict[str, Any]:
    value = archive_json("telemetry-sustained-20261020-vjblog-worker-vj-only-current-releasesafe-v2", "acceptance.json")
    require(value.get("status") == "passed-vj-only-worker-equivalence", "worker prerequisite is not passed")
    require(value.get("inputStability") == "verified" and value.get("validatedCases") == 18,
            "worker prerequisite population is incomplete")
    lanes = value.get("lanes", {})
    require(set(lanes) == {"source", "program", "aot"} and
            all(row.get("validatedCases") == 6 and row.get("nodeComparisons") == "not run"
                for row in lanes.values()), "worker lanes are incomplete")
    return {"lanes": sorted(lanes), "cases": 18}


def check_cancellation() -> dict[str, Any]:
    value = archive_json("telemetry-sustained-20261020-http-computation-cancellation-current-releasesafe", "acceptance.json")
    observations = value.get("observations", [])
    require(value.get("status") == "passed-scoped" and value.get("nodeComparisons") == "not run",
            "cancellation prerequisite is not passed")
    require(len(observations) == 9 and all(row.get("status") == "passed-scoped" for row in observations),
            "cancellation observation population is incomplete")
    require({row.get("lane") for row in observations} == {"source", "program", "aot"},
            "cancellation lanes are incomplete")
    return {"observations": len(observations), "lanes": ["source", "program", "aot"]}


def check_lifecycle() -> dict[str, Any]:
    cleanup = archive_json("telemetry-sustained-20261020-cleanup-tiered-current-releasesafe", "acceptance.json")
    drain = archive_json("telemetry-sustained-20261020-http-drain-v1", "acceptance.json")
    require(cleanup.get("status") == "passed-vj-only" and cleanup.get("lanes") == 3 and
            cleanup.get("nodeComparisons") == "not run", "cleanup prerequisite is not passed")
    require(drain.get("status") == "passed-vj-only" and drain.get("cases") == 9 and
            drain.get("nodeComparisons") == "not run", "HTTP drain prerequisite is not passed")
    return {"cleanupLanes": 3, "httpDrainCases": 9}


def check_boundaries() -> dict[str, Any]:
    host = archive_json("telemetry-sustained-20261020-host-effects-v1", "result.json")
    failure = archive_json("telemetry-sustained-20261020-host-effects-failure-v1", "result.json")
    package = archive_json("telemetry-sustained-20261020-package-invalidation-v2", "acceptance.json")
    cycle = archive_json("telemetry-sustained-20261020-package-cycle-v2", "acceptance.json")
    provider = archive_json("telemetry-sustained-20261020-combined-provider-invalidation-current-releasesafe", "result.json")
    require(host.get("status") == "passed-scoped" and host.get("nodeComparisons") == "not run",
            "host-effects prerequisite is not passed")
    require(failure.get("status") == "passed-scoped" and failure.get("nodeComparisons") == "not run",
            "host-effect failure prerequisite is not passed")
    require(package.get("status") == "passed-vj-only" and package.get("nodeComparisons") == "not run",
            "package invalidation prerequisite is not passed")
    require(cycle.get("status") == "passed-vj-only", "package cycle prerequisite is not passed")
    require(provider.get("status") == "passed-scoped" and provider.get("nodeComparisons") == "not run" and
            all(provider.get("steps", {}).values()), "provider invalidation prerequisite is not passed")
    return {"hostEffects": True, "hostEffectFailure": True, "packageInvalidation": True,
            "packageCycle": True, "providerInvalidation": True}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    checks = {
        "service": check_service(),
        "blog": check_blog(),
        "worker": check_worker(),
        "cancellation": check_cancellation(),
        "lifecycle": check_lifecycle(),
        "boundaries": check_boundaries(),
    }
    report = {
        "schema": "vj-complete-correctness-prerequisite/v1",
        "status": "passed-vj-complete-prerequisite",
        "fullReplacementGate": False,
        "nodeComparisons": "not run",
        "performance": "unknown",
        "checks": checks,
        "remaining": [
            "cross-runtime response/effect equivalence",
            "cross-runtime background publication and cancellation",
            "artifact-lane cross-runtime replay",
        ],
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps({"status": report["status"], "nodeComparisons": report["nodeComparisons"],
                      "remaining": len(report["remaining"])}))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
