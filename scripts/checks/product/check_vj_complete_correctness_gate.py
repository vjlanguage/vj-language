#!/usr/bin/env python3
"""Authenticate the current VJ-only correctness prerequisite before comparisons.

This checker deliberately does not admit Node.js or performance work.  It
proves that the current pinned VJ evidence covers the product paths that
must be stable before a cross-runtime gate can be assembled.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path
from typing import Any

from correctness_evidence import Cohort, EvidenceSet, decode, digest, require
from check_vj_service_correctness import inspect_lane_trace


def cohort_json(evidence: EvidenceSet, role: str, name: str = "acceptance.json") -> Any:
    return evidence.cohort(role).read(name)


def check_service(evidence: EvidenceSet) -> dict[str, Any]:
    payload = evidence.cohort("service")
    from correctness_evidence import core_archive_reference
    core_archive_reference(evidence, payload)
    value = payload.read("acceptance.json")
    require(type(value.get("diagnosticTiers")) is bool, "service acquisition mode is missing")
    express_count = 40 if value["diagnosticTiers"] else 8
    # The current Blog contract includes 97 requests plus one validated
    # readiness response. Keep this exact so older, smaller cohorts cannot
    # qualify the expanded contract.
    blog_count = 98
    lanes = value.get("lanes", {})
    require(value.get("status") == "passed-scoped", "service correctness is not passed")
    require(value.get("inputStability") == "verified", "service input stability is not verified")
    require(set(lanes) == {"source", "program", "aot"}, "service lanes are incomplete")
    require(all(row.get("status") == "passed" and
                row.get("expressValidatedResponses") == express_count and
                row.get("blogValidatedResponses") == blog_count for row in lanes.values()),
            "service response population is incomplete")
    for lane in lanes:
        for workload, expected in (("express", express_count), ("blog/api", blog_count)):
            prefix = lane + "/" + workload + "/"
            requests = [name for name in payload.files if name.startswith(prefix) and
                        Path(name).name.startswith(("request-", "readiness-")) and name.endswith(".json")]
            records = [payload.read(name) for name in requests]
            require(sum(Path(name).name.startswith("request-") for name in requests) == expected - 1 and
                    sum(row.get("validated") is True for name, row in zip(requests, records)
                        if Path(name).name.startswith("readiness-")) == 1 and
                    sum(row.get("validated") is True for row in records) == expected and
                    all(row.get("validated") is True for name, row in zip(requests, records)
                        if Path(name).name.startswith("request-")), "raw service response population differs")
    return {"lanes": sorted(lanes), "expressResponsesPerLane": express_count, "blogResponsesPerLane": blog_count}


def verify_blog_execution(evidence: EvidenceSet, payload: Cohort, lane: str, result: dict[str, Any]) -> None:
    """Prove the process consumed this lane's checked package or source."""
    expected = str(Path(__file__).resolve().parents[3] / "vjblog/api.vj")
    if lane != "source":
        artifact = payload.read("artifact.json")
        relative = Path(artifact["path"]).relative_to(payload.root).as_posix()
        require(artifact.get("lane") == lane and relative in payload.files and
                artifact.get("sha256") == payload.files[relative] and
                result.get("artifact") == {"path": artifact["path"], "sha256": artifact["sha256"]},
                f"Blog {lane} checked artifact identity differs")
        expected = artifact["path"]
    command = payload.read("vj/command.json")
    require(command.get("command") == [str(evidence.binary), "run", "--no-env", expected],
            f"Blog {lane} executed a different producer or entry")
    inspect_lane_trace(payload.root / "vj", lane)


def check_blog(evidence: EvidenceSet) -> dict[str, Any]:
    cohorts = {lane: "blog-" + lane for lane in ("source", "program", "aot")}
    lanes = {}
    for lane, cohort in cohorts.items():
        payload = evidence.cohort(cohort)
        result = payload.read("result.json")
        state = payload.read("state.json")
        coverage = payload.read("vj/coverage.json")
        registered = {(row["method"], row["path"]) for row in coverage.get("registered", [])}
        covered = {tuple(row) for row in coverage.get("covered", [])}
        require(result.get("scope") == "VJ-only", f"Blog {lane} is not VJ-only")
        require(result.get("lane") == lane and state.get("lane") == lane, f"Blog {lane} lane identity differs")
        require(result.get("nodeComparisons") == "not run", f"Blog {lane} contains Node comparison")
        require(state.get("state") == "complete-vj-only-acquisition" and state.get("mismatches") == 0,
                f"Blog {lane} acquisition is incomplete")
        require(result.get("casesPerRuntime") == 75, f"Blog {lane} case population is incomplete")
        cases = [payload.read(name) for name in sorted(payload.files)
                 if name.startswith("vj/case-") and name.endswith(".json")]
        require(len(cases) == 75 and all(row.get("valid") is True for row in cases) and
                len({row.get("label") for row in cases}) == 75, f"Blog {lane} raw cases are incomplete")
        from check_vjblog_application_equivalence import routes
        expected = {(row["method"], row["path"]) for row in routes()}
        require(bool(registered) and registered == expected == covered and not coverage.get("uncovered"), f"Blog {lane} route coverage is incomplete")
        verify_blog_execution(evidence, payload, lane, result)
        lanes[lane] = {"cases": 75, "registeredRoutes": len(registered), "mismatches": 0}
    return lanes


def check_worker(evidence: EvidenceSet) -> dict[str, Any]:
    payload = evidence.cohort("worker")
    value = payload.read("acceptance.json")
    require(value.get("status") == "passed-vj-only-worker-equivalence", "worker prerequisite is not passed")
    require(value.get("inputStability") == "verified" and value.get("validatedCases") == 18,
            "worker prerequisite population is incomplete")
    lanes = value.get("lanes", {})
    require(set(lanes) == {"source", "program", "aot"} and
            all(row.get("validatedCases") == 6 and row.get("nodeComparisons") == "not run"
                for row in lanes.values()), "worker lanes are incomplete")
    expected = {"missing", "once", "idempotent", "loop", "sqlFailure", "nativeCancel"}
    for lane in lanes:
        raw = payload.read(lane + "/vj/validated-cases.json")
        require(isinstance(raw, dict) and set(raw) == expected, "raw worker cases are incomplete")
        from check_vjblog_worker_equivalence import result, ERROR_RESULT
        for case, row in raw.items():
            results = ([result(2)] if case == "once" else [result(0)] if case == "idempotent" else
                       [result(2), result(1)] if case == "loop" else [ERROR_RESULT] if case == "sqlFailure" else [])
            require(row.get("validated") is True and row.get("exit") == (1 if case == "missing" else 0) and
                    row.get("results") == results and isinstance(row.get("database"), dict) and
                    isinstance(row.get("files"), dict), "raw worker outcomes are incomplete")
            payload.read(lane + "/vj/" + case + "-before.json")
            payload.read(lane + "/vj/" + case + "-after.json")
    return {"lanes": sorted(lanes), "cases": 18}


def check_cancellation(evidence: EvidenceSet) -> dict[str, Any]:
    payload = evidence.cohort("computation")
    value = payload.read("acceptance.json")
    identities, artifacts = payload.read("identities.json"), payload.read("artifacts.json")
    observations = value.get("observations", [])
    require(value.get("status") in {"passed-scoped", "passed-vj-only", "incomplete-jit-coverage"} and
            value.get("nodeComparisons") == "not run",
            "cancellation prerequisite is not passed")
    require(len(observations) == 9 and all(row.get("status") == "passed-scoped" for row in observations),
            "cancellation observation population is incomplete")
    require({row.get("lane") for row in observations} == {"source", "program", "aot"},
            "cancellation lanes are incomplete")
    expected = {(lane, scenario) for lane in ("source", "program", "aot")
                for scenario in ("cancel", "drainAbort", "drainComplete")}
    require({(row.get("lane"), row.get("scenario")) for row in observations} == expected,
            "cancellation scenario matrix is incomplete")
    from correctness_evidence import verify_input_reference
    verify_input_reference(evidence, payload, identities)
    jit_lanes = set()
    for row in observations:
        require((identities if row["lane"] == "source" else artifacts).get(row["program"]) == row["programSha256"],
                "computation program identity differs")
        evidence.track(Path(row["program"]), row["programSha256"])
        require(payload.read(row["lane"] + "/" + row["scenario"] + "/observation.json") == row,
                "raw cancellation witness differs")
        from check_vj_http_computation_cancellation import verify_observation
        verified = verify_observation(payload.root / row["lane"] / row["scenario"] / "process", row)
        require(all(row.get(key) == value for key, value in verified.items()),
                "cancellation response/effect/lifecycle replay differs")
        if row["scenario"] == "cancel" and row["lane"] in {"source", "program"}:
            computation = verified.get("computation", {})
            rooted = computation.get("rootedTierInstructions", [0, 0, 0])
            borrowed = computation.get("borrowedTierInstructions", [0, 0, 0])
            if rooted[1] > 0 or borrowed[1] > 0:
                jit_lanes.add(row["lane"])
    if jit_lanes != {"source", "program"}:
        warm = evidence.cohort("computation-warmed-jit")
        plan, status, result = warm.read("plan.json"), warm.read("status.json"), warm.read("result.json")
        acquired_inputs = warm.read("input-identities.json")
        fixture = Path(__file__).resolve().parents[3] / "tests/integration/http/computeCancellation.vj"
        fixture_hash = identities.get(str(fixture))
        require(isinstance(fixture_hash, str) and digest(fixture) == fixture_hash
                and plan.get("fixtureSha256") == fixture_hash
                and plan.get("producerSha256") == evidence.producer_sha256
                and type(status.get("exitCode")) is int and status.get("exitCode") == 0
                and status.get("inputStability") == "verified"
                and status.get("reason") is None and status.get("changedInputs") == []
                and plan.get("inventorySha256") == warm.files.get("input-identities.json")
                and isinstance(acquired_inputs, dict) and plan.get("files") == len(acquired_inputs)
                and [sha for name, sha in acquired_inputs.items()
                     if isinstance(name, str) and name.endswith("/tests/integration/http/computeCancellation.vj")] == [fixture_hash]
                and [sha for name, sha in acquired_inputs.items()
                     if isinstance(name, str) and name.endswith("/bin/vj")] == [evidence.producer_sha256]
                and result.get("nodeComparison") == "not run", "warmed JIT input identity differs")
        evidence.track(fixture, fixture_hash)
        program = warm.root / "program.vjp"
        matrix_programs = {row["programSha256"] for row in observations if row["lane"] == "program"}
        require(len(matrix_programs) == 1 and digest(program) in matrix_programs,
                "warmed and matrix checked programs differ")
        from check_vj_http_computation_cancellation import verify_warmed_request_jit
        require(set(result.get("lanes", {})) == {"source", "program"}, "warmed JIT lanes are incomplete")
        for lane in ("source", "program"):
            record = warm.read(lane + "/observation.json")
            require(record == result["lanes"][lane], "warmed JIT observation differs")
            entry = fixture if lane == "source" else program
            verify_warmed_request_jit(warm.root / lane / "process", record, producer=evidence.binary,
                                      program=entry, producer_sha256=evidence.producer_sha256,
                                      program_sha256=digest(entry))
    return {"observations": len(observations), "lanes": ["source", "program", "aot"]}


def check_lifecycle(evidence: EvidenceSet) -> dict[str, Any]:
    cleanup_payload, drain_payload = evidence.cohort("cleanup"), evidence.cohort("drain")
    cleanup = cleanup_payload.read("acceptance.json")
    drain = drain_payload.read("acceptance.json")
    require(cleanup.get("status") == "passed-vj-only" and cleanup.get("lanes") == 3 and
            cleanup.get("nodeComparisons") == "not run", "cleanup prerequisite is not passed")
    require(drain.get("status") in {"passed-vj-only", "passed-vj-only-http-drain"} and
            (drain.get("cases") == 9 or drain.get("matchingCasePairs") == 9 or
             len(drain.get("pairs", {})) == 9) and
            drain.get("nodeComparisons") == "not run", "HTTP drain prerequisite is not passed")
    for lane in ("source", "program", "aot"):
        raw = cleanup_payload.read(lane + "/result.json")
        require(raw.get("status") == "passed-scoped" and raw.get("ownedFileRemoved") is True and
                raw.get("cleanupBegin") is True and raw.get("cleanupComplete") is True and
                set(raw.get("scenarios", [])) == {"early-return", "normal-completion", "nested-lifo-cancellation"},
                "raw cleanup witnesses are incomplete")
    expected = {lane + "/" + case for lane in ("source", "program", "aot")
                for case in ("drainComplete", "clientCancel", "drainCancel")}
    require(set(drain.get("pairs", {})) == expected, "HTTP drain scenario matrix is incomplete")
    for name in expected:
        raw = drain_payload.read(name + "/vj/observation.json")
        require(raw.get("status") == "passed-scoped", "raw HTTP drain witness is incomplete")
    return {"cleanupLanes": 3, "httpDrainCases": 9}


def verify_host_failure_lane(evidence: EvidenceSet, payload: Cohort, lane: str,
                             row: dict[str, Any]) -> None:
    """Bind the error oracle to the exact command and raw process output."""
    from check_vj_host_effect_failure_equivalence import expected_failure
    require(lane in {"source", "program", "aot"} and row.get("owner") == "vj" and expected_failure(row) and
            payload.files.get(lane + "-root") == row["rootAfter"]["bytesSha256"] and
            payload.read(lane + ".json") == row, "raw host-effect failure outcome differs")
    prefix = lane + "/process/"
    program = payload.root / ("hostEffectFailure.vj" if lane == "source" else lane + ".vjp")
    require(payload.read(prefix + "command.json").get("command") ==
            [str(evidence.binary), "run", "--no-env", str(program)], "host-effect failure command differs")
    require(payload.read(prefix + "exit.json").get("exit") == row["exitCode"] and
            payload.bytes(prefix + "stdout") == row["stdout"].encode() and
            payload.bytes(prefix + "stderr") == row["stderr"].encode(), "host-effect failure raw output differs")


def check_boundaries(evidence: EvidenceSet) -> dict[str, Any]:
    host_payload = evidence.cohort("host-effects")
    host = host_payload.read("result.json")
    require(host.get("schema") == "vjblog-host-effects/v2" and host.get("status") == "passed" and
            host.get("nodeComparisons") == "not run" and host.get("cleanupVerified") is True and
            set(host.get("lanes", [])) == {"source", "program", "aot"}, "host-effects prerequisite is incomplete")
    for lane in ("source", "program", "aot"):
        require(host_payload.bytes(lane + ".log").strip() == b"VJBLOG_HOST_EFFECTS_PASS",
                "raw host-effect success marker differs")
    failure_payload = evidence.cohort("host-effect-failure")
    failure = failure_payload.read("result.json")
    require(failure.get("status") == "passed" and failure.get("nodeComparisons") == "not run" and
            set(failure.get("records", {})) == {"source", "program", "aot"},
            "host-effect failure prerequisite is incomplete")
    failure_payload.bytes("hostEffectFailure.vj")
    for lane, row in failure["records"].items():
        verify_host_failure_lane(evidence, failure_payload, lane, row)

    package_payload = evidence.cohort("package")
    package = package_payload.read("acceptance.json")
    require(package.get("status") == "passed-vj-only" and package.get("nodeComparisons") == "not run" and
            package.get("mutations") == 2 and package.get("runtimeBinary") == str(evidence.binary),
            "package invalidation prerequisite is incomplete")
    expected_logs = {"lockfile-decoy-source":"ONE", "first":"ONE", "adjacent":"ONE", "aot-first":"ONE",
                     "lockfile-decoy-artifact":"ONE", "second":"TWO", "artifact-v2":"TWO",
                     "artifact-aot-v2":"TWO", "aot-v1-again":"ONE", "third":"THREE",
                     "artifact-v2-again":"TWO", "artifact-aot-v2-again":"TWO"}
    for name, expected in expected_logs.items():
        require(package_payload.bytes(name + ".log").strip() == expected.encode(), "raw package mutation output differs")
        events = [json.loads(line) for line in package_payload.bytes(name + ".trace").splitlines() if line.strip()]
        phases = {event.get("phase") for event in events}
        if name in {"lockfile-decoy-source", "second", "third"}:
            require({"source.parse", "cpp.checked-program-lowering"} <= phases, "mutated source skipped rechecking")
        else:
            require(not {"source.parse", "cpp.checked-program-lowering"} & phases and
                    "artifact.file-read.digest" in phases, "immutable package artifact was not admitted")
    cycle_payload = evidence.cohort("cycle")
    cycle = cycle_payload.read("acceptance.json")
    require(cycle.get("status") == "passed-vj-only" and
            cycle.get("admission") == {"cycleRejected": True, "beforeUserEffects": True, "exitCode": 0},
            "package cycle prerequisite is incomplete")
    stdout, stderr = cycle_payload.bytes("stdout.log"), cycle_payload.bytes("stderr.log")
    require(b"UNEXPECTED_USER_EFFECT" not in stdout + stderr and
            any(marker in stderr for marker in (b"Circular dependency", b"Package namespace owner admission failed",
                                                b"Package admission encountered an import cycle")),
            "raw cycle diagnostic or effect boundary differs")

    provider_payload = evidence.cohort("provider")
    provider = provider_payload.read("result.json")
    required_steps = {"provider-program", "provider-interface", "app-program", "app-aot", "source-before",
                      "source-promotion-before-mutation", "source-rejects-stale-provider",
                      "program-artifact-immutable", "aot-artifact-immutable", "source-restores"}
    require(provider.get("status") == "passed-scoped" and provider.get("nodeComparisons") == "not run" and
            set(provider.get("steps", {})) == required_steps and
            all(value is True for value in provider["steps"].values()), "provider step vocabulary is incomplete")
    commands = provider_payload.read("commands.json")
    labels = {row["label"]: row for row in commands}
    required_labels = {"provider-program", "provider-interface", "app-program", "app-aot", "source-before",
                       "source-after-provider-mutation", "program-after-provider-mutation",
                       "aot-after-provider-mutation", "source-after-restore"}
    require(len(commands) == len(labels) and set(labels) == required_labels, "provider raw command matrix differs")
    from check_vj_combined_provider_invalidation import source_promotion_observed
    events = [json.loads(line) for line in provider_payload.bytes("source-before.trace.jsonl").splitlines() if line.strip()]
    phases = {event.get("phase") for event in events if event.get("phase")}
    require(phases == set(labels["source-before"].get("tracePhases", [])) and source_promotion_observed(phases),
            "provider source promotion raw trace is incomplete")
    for name, row in labels.items():
        require(row.get("command", [None])[0] == str(evidence.binary), "provider command producer differs")
        if name == "source-after-provider-mutation":
            require(row.get("exit") == 1 and row.get("stdout") == "" and
                    "Declared checked provider rejected before execution" in row.get("stderr", ""),
                    "stale provider raw rejection differs")
        else:
            require(row.get("exit") == 0, "provider raw command failed")
            if name in {"source-before", "program-after-provider-mutation", "aot-after-provider-mutation", "source-after-restore"}:
                require(row.get("stdout") == "BODY\n" and row.get("stderr") == "", "provider raw output differs")
    return {"hostEffects": True, "hostEffectFailure": True, "packageInvalidation": True,
            "packageCycle": True, "providerInvalidation": True}


def check_all(evidence: EvidenceSet) -> dict[str, Any]:
    """Keep acquisition admission and final replay on the same predicates."""
    return {name: globals()["check_" + name](evidence) for name in
            ("service", "blog", "worker", "cancellation", "lifecycle", "boundaries")}


def authenticate_prerequisite(path: Path, binary: Path, target: str) -> EvidenceSet:
    """Recheck the exact current VJ prerequisite before correctness acquisition."""
    path = path.resolve(strict=True)
    expected = digest(path)
    report = decode(path.read_bytes())
    require(report.get("schema") == "vj-current-correctness-gate/v3" and
            report.get("status") == "passed-vj-complete-prerequisite" and
            report.get("fullReplacementGate") is False and report.get("nodeComparisons") == "not run",
            "current complete VJ prerequisite is required")
    evidence = EvidenceSet(Path(report["evidenceManifest"]), binary, target)
    evidence.track(path, expected)
    require(report.get("producerSha256") == evidence.producer_sha256 and report.get("targetTriple") == target and
            report.get("verifierInputs") == evidence.verifier_inputs and report.get("checks") == check_all(evidence),
            "VJ prerequisite identity, verifier or predicates changed")
    evidence.verify_unchanged()
    return evidence


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--manifest", type=Path, required=True)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--target", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    evidence = EvidenceSet(args.manifest, args.binary, args.target)
    checks = check_all(evidence)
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
    evidence.publish(args.output, report)
    print(json.dumps({"status": report["status"], "nodeComparisons": report["nodeComparisons"],
                      "remaining": len(report["remaining"])}))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
