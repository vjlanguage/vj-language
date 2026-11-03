#!/usr/bin/env python3
"""Assemble byte-authenticated current cross-runtime correctness evidence."""
from __future__ import annotations

import argparse
from pathlib import Path
from typing import Any

from correctness_evidence import Cohort, EvidenceSet, require
from check_vj_service_correctness import json_equal
from check_vjblog_application_equivalence import routes
from check_vjblog_worker_equivalence import timing_contract, validate_stderr
import check_vj_node_computation_cancellation as computation_replay
import check_vj_complete_correctness_gate as prerequisite_checks
import check_blog_concurrency_correctness as concurrency_checks


def raw_cases(payload: Cohort, owner: str, count: int) -> list[dict[str, Any]]:
    values = [payload.read(name) for name in sorted(payload.files)
              if name.startswith(owner + "/case-") and name.endswith(".json")]
    require(len(values) == count and len({row.get("label") for row in values}) == count,
            owner + " raw case population is incomplete")
    return values


def blog(evidence: EvidenceSet, lane: str) -> dict:
    payload = evidence.cohort("paired-blog-" + lane)
    result = payload.read("result.json")
    require(result.get("scope") == "VJ-vs-Node" and result.get("nodeComparisons") == "acquired" and
            result.get("lane") == lane and
            result.get("matchingPairs") == 75 and result.get("differences") == [],
            "Blog paired acquisition is incomplete")
    expected = {(row["method"], row["path"]) for row in routes()}
    require(bool(expected), "Blog route population is empty")
    for owner in ("vj", "node"):
        coverage = payload.read(owner + "/coverage.json")
        registered = {(row["method"], row["path"]) for row in coverage["registered"]}
        covered = {tuple(row) for row in coverage["covered"]}
        require(registered == expected == covered and not coverage.get("uncovered"),
                "Blog paired route coverage is incomplete")
    left, right = raw_cases(payload, "vj", 75), raw_cases(payload, "node", 75)
    for a, b in zip(left, right, strict=True):
        require(a.get("valid") is True and b.get("valid") is True and a["label"] == b["label"] and
                bool(a.get("canonical")) and json_equal(a["canonical"], b.get("canonical")),
                "Blog paired response, headers or effects differ")
    prerequisite_checks.verify_blog_execution(evidence, payload, lane, result)
    return {"matchingPairs": 75, "differences": 0}


def check(evidence: EvidenceSet) -> dict:
    concurrency = concurrency_checks.check(evidence)
    prior_payload = evidence.cohort("prerequisite")
    prior = prior_payload.read("gate.json")
    require(prior.get("schema") == "vj-current-correctness-gate/v3" and
            prior.get("status") == "passed-vj-complete-prerequisite" and
            prior.get("fullReplacementGate") is False and prior.get("nodeComparisons") == "not run" and
            prior.get("producerSha256") == evidence.producer_sha256 and
            prior.get("targetTriple") == evidence.target, "current VJ prerequisite is not authenticated")
    previous = prerequisite_checks.authenticate_prerequisite(
        prior_payload.root / "gate.json", evidence.binary, evidence.target)
    recomputed = prior["checks"]
    evidence.include(previous)

    payload = evidence.cohort("paired-http")
    http = payload.read("result.json")
    require(http.get("casesPerRuntime") == 53 and http.get("mismatchCount") == 0 and
            http.get("nodeComparisons") == "acquired", "HTTP equivalence is incomplete")
    left, right = raw_cases(payload, "vj", 53), raw_cases(payload, "node", 53)
    keys = ("status", "contentType", "payload", "validLength", "requiredHeadersValid",
            "validRejectionBody", "codingContractValid")
    for a, b in zip(left, right, strict=True):
        require(a["label"] == b["label"] and "error" not in a and "error" not in b and
                all(row.get(key) is True for row in (a, b) for key in keys[3:]) and
                all(json_equal(a.get(key), b.get(key)) for key in keys), "raw HTTP pair differs")
    blogs = {lane: blog(evidence, lane) for lane in ("source", "program", "aot")}

    payload = evidence.cohort("paired-worker")
    worker = payload.read("acceptance.json")
    require(worker.get("status") == "passed-bounded-worker-equivalence" and
            worker.get("matchingCasePairs") == 18 and
            set(worker.get("lanes", {})) == {"source", "program", "aot"},
            "current paired worker acquisition is incomplete")
    for lane, row in worker["lanes"].items():
        require(row.get("matchingCasePairs") == 6 and row.get("mismatches") == 0 and
                bool(row.get("timingContract")), "paired worker lane is incomplete")
        a = payload.read(lane + "/vj/validated-cases.json")
        b = payload.read(lane + "/node/validated-cases.json")
        require(set(a) == set(b) == {"missing", "once", "idempotent", "loop", "sqlFailure", "nativeCancel"},
                "paired worker raw cases are incomplete")
        def without_timing(cases: dict[str, dict[str, Any]]) -> dict[str, dict[str, Any]]:
            return {case: {key: value for key, value in record.items() if key != "timing"}
                    for case, record in cases.items()}
        require(json_equal(without_timing(a), without_timing(b)), "paired worker outputs/effects differ")
        for case in a:
            for owner in ("vj", "node"):
                validate_stderr(owner, case,
                    payload.bytes(lane + "/" + owner + "/" + case + "/stderr").decode().splitlines())
        timing_contract(a, b)

    drain_payload = evidence.cohort("paired-drain")
    drain = drain_payload.read("acceptance.json")
    require(drain.get("status") == "passed-bounded-http-drain" and
            drain.get("matchingCasePairs") == 9 and drain.get("mismatches") == 0 and
            drain.get("inputStability") == "verified", "paired HTTP drain evidence is incomplete")
    expected = {lane + "/" + case for lane in ("source", "program", "aot")
                for case in ("drainComplete", "clientCancel", "drainCancel")}
    require(set(drain.get("pairs", {})) == expected, "paired drain scenario matrix is incomplete")
    for name in expected:
        a = drain_payload.read(name + "/vj/observation.json")
        b = drain_payload.read(name + "/node/observation.json")
        require(a.get("status") == b.get("status") == "passed-scoped" and
                bool(a.get("paired")) and json_equal(a["paired"], b.get("paired")),
                "paired drain raw effects or lifecycle differs")
    computation = computation_replay.verify_computation(evidence, evidence.cohort("paired-computation"))
    return {"http": {"casesPerRuntime": 53, "mismatches": 0}, "blog": blogs,
            "worker": {"lanes": 3, "matchingPairs": 18}, "httpDrain": {"matchingPairs": 9},
            "computation": computation, "prerequisite": recomputed,
            "blogConcurrency": concurrency}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--manifest", type=Path, required=True)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--target", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    evidence = EvidenceSet(args.manifest, args.binary, args.target)
    checks = check(evidence)
    evidence.publish(args.output, {"status": "passed-full-replacement-correctness",
                    "fullReplacementGate": True, "nodeComparisons": "correctness-only; performance not run",
                    "performance": "unknown", "checks": checks,
                    "remaining": ["independent current workload startup, throughput, p95, CPU and memory acceptance"]})
    print("Current producer cross-runtime correctness gate passed; performance remains unknown.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
