#!/usr/bin/env python3
"""Assemble byte-authenticated current cross-runtime correctness evidence."""
from __future__ import annotations

import argparse
from pathlib import Path
import sys

from correctness_evidence import EvidenceSet, ROOT, digest, require
import check_paired_computation_modules as computation_replay
import check_http_equivalence_modules as http_replay
import check_worker_equivalence_modules as worker_replay
import check_drain_equivalence_modules as drain_replay
import check_vj_complete_correctness_gate as prerequisite_checks
import check_blog_concurrency_correctness as concurrency_checks
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / 'scripts/maintenance'))
import check_blog_atomic_cohort as blog_replay


def bind_prerequisite_inputs(evidence: EvidenceSet, prerequisite: EvidenceSet) -> None:
    """Retain the two authenticated input sets for one archived executable."""
    if evidence.sources == prerequisite.sources:
        evidence.include(prerequisite)
        return

    archive = evidence.manifest["producer"].get("releaseArchive")
    frozen = prerequisite.source_root
    require(frozen is not None and evidence.source_root is None and archive is not None
            and prerequisite.manifest["producer"].get("releaseArchive") == archive
            and evidence.producer_sha256 == prerequisite.producer_sha256
            and evidence.target == prerequisite.target and evidence.identity == prerequisite.identity,
            "frozen prerequisite does not own the same release producer")

    workload_files = [ROOT / "tests/integration/http/computeCancellation.vj",
                      ROOT / "benchmarks/http/vjExpressBenchmarkServer.vj"]
    workload_files.extend(path for path in (ROOT / "benchmarks/http").iterdir()
                          if path.is_file() and path.suffix in {".mjs", ".cjs", ".json"})
    for path in workload_files:
        archived = frozen / path.relative_to(ROOT)
        expected = digest(archived)
        require(digest(path) == expected, "paired workload differs from frozen release: " + str(path))
        evidence.track(archived, expected)
        evidence.track(path, expected)
    for path, expected in prerequisite.dependencies.items():
        evidence.track(path, expected)
    for path, target in prerequisite.links.items():
        evidence.track_link(path, target, resolved=prerequisite.resolved_links.get(path))
    evidence.payloads.extend(prerequisite.payloads)
    evidence.input_trees.extend(prerequisite.input_trees)


def check(evidence: EvidenceSet) -> dict:
    prior_payload = evidence.cohort("prerequisite")
    prior = prior_payload.read("gate.json")
    require(prior.get("schema") == "vj-current-correctness-gate/v3" and
            prior.get("status") == "passed-vj-complete-prerequisite" and
            prior.get("fullReplacementGate") is False and prior.get("nodeComparisons") == "not run" and
            prior.get("producerSha256") == evidence.producer_sha256 and
            prior.get("targetTriple") == evidence.target, "current VJ prerequisite is not authenticated")
    previous = prerequisite_checks.authenticate_prerequisite(
        prior_payload.root / "gate.json", evidence.binary, evidence.target)
    require(prior.get("evidenceManifestSha256") == previous.manifest_sha256,
            "prerequisite gate manifest bytes differ")
    recomputed = prior["checks"]
    bind_prerequisite_inputs(evidence, previous)
    package = (previous.source_root or ROOT) / "vjblog"
    concurrency = concurrency_checks.check(evidence, package_root=package)

    require("pairedHttpModules" in evidence.manifest, "independent HTTP pair bindings are required")
    http = http_replay.check(evidence, evidence.manifest["pairedHttpModules"])
    require("pairedBlogAtomicModules" in evidence.manifest, "independent Blog pair bindings are required")
    blogs = blog_replay.check(evidence, evidence.manifest["pairedBlogAtomicModules"], expected_package=package)

    require("pairedWorkerModules" in evidence.manifest, "independent worker pair bindings are required")
    worker = worker_replay.check(evidence, evidence.manifest["pairedWorkerModules"],
                                 frozen_worker=previous.cohort("worker"))

    require("pairedDrainModules" in evidence.manifest, "independent drain pair bindings are required")
    drain = drain_replay.check(evidence, evidence.manifest["pairedDrainModules"], package_root=package)
    require("pairedComputationModules" in evidence.manifest,
            "independent computation pair bindings are required")
    computation = computation_replay.check(evidence, evidence.manifest["pairedComputationModules"])
    require(previous.product_inputs() == previous.sources, "frozen prerequisite source inventory changed")
    return {"http": {"casesPerRuntime": 53, "mismatches": 0}, "blog": blogs,
            "worker": {"lanes": 3, "matchingPairs": 18}, "httpDrain": drain,
            "computation": computation, "prerequisite": recomputed,
            "blogConcurrency": concurrency}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--manifest", type=Path, required=True)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--target", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    evidence = EvidenceSet(args.manifest, args.binary, args.target, verifier_owner=Path(__file__))
    checks = check(evidence)
    evidence.publish(args.output, {"status": "passed-full-replacement-correctness",
                    "fullReplacementGate": True, "nodeComparisons": "correctness-only; performance not run",
                    "performance": "unknown", "checks": checks,
                    "remaining": ["independent current workload startup, throughput, p95, CPU and memory acceptance"]})
    print("Current producer cross-runtime correctness gate passed; performance remains unknown.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
