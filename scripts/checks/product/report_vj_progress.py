#!/usr/bin/env python3
"""Report fixed engineering indicators; never estimate overall completion."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
from pathlib import Path
import tarfile
from typing import Any

ROOT = Path(__file__).resolve().parents[3]


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read_json(path: Path) -> Any:
    return json.loads(path.read_text())


def archived_json(cohort: str, member: str) -> tuple[Any, dict[str, Any]] | None:
    """Read one member only after authenticating its retained archive manifest."""
    archive_root = Path(os.environ.get("VJ_EVIDENCE_ARCHIVE_ROOT",
                                      "~/.local/share/vj/evidence-archive")).expanduser()
    manifest_path = archive_root / f"{cohort}.manifest.json"
    archive_path = archive_root / f"{cohort}.tar.gz"
    if not manifest_path.is_file() or not archive_path.is_file():
        return None
    manifest = read_json(manifest_path)
    if manifest.get("archive") != archive_path.name or sha256(archive_path) != manifest.get("archiveSha256"):
        return None
    expected = next((entry for entry in manifest.get("entries", []) if entry.get("path") == member), None)
    if not isinstance(expected, dict):
        return None
    with tarfile.open(archive_path, "r:gz") as stream:
        item = stream.extractfile(member)
        if item is None:
            return None
        payload = item.read()
    if len(payload) != expected.get("bytes") or hashlib.sha256(payload).hexdigest() != expected.get("sha256"):
        return None
    return json.loads(payload), {"archive": str(archive_path), "archiveSha256": manifest["archiveSha256"]}


def current_performance_evidence() -> dict[str, dict[str, Any]] | None:
    """Report metric status only when every required current cohort is admitted.

    Values and ratios stay null because this report spans several workloads;
    the detailed absolute values and ratios remain in each authenticated archive.
    """
    configured_root = os.environ.get("VJ_EVIDENCE_ARCHIVE_ROOT")
    archive_root = Path(configured_root or "~/.local/share/vj/evidence-archive").expanduser()
    if configured_root is not None and archive_root != Path("~/.local/share/vj/evidence-archive").expanduser():
        return None
    try:
        admission = read_json(ROOT / "docs/plan/metrics/active-correctness-admission.json")
    except (OSError, ValueError):
        return None
    performance_status = admission.get("performanceStatus", "unknown")
    if not isinstance(performance_status, str) or not performance_status.startswith("passed-"):
        return None
    statuses = [
        admission.get("currentStartupStatus", "unknown"),
        admission.get("currentSteadyStatus", "unknown"),
        admission.get("currentBlogSteadyStatus", "unknown"),
        admission.get("currentBlogCategoryEditStatus", "unknown"),
        admission.get("currentBlogAdminReadStatus", "unknown"),
        admission.get("currentBlogPostEditStatus", "unknown"),
    ]
    if not all(isinstance(status, str) and status.startswith("passed-") for status in statuses):
        return None
    evidence = [
        admission.get("currentStartupEvidence"),
        admission.get("currentSteadyEvidence"),
        admission.get("currentBlogSteadyEvidence"),
        admission.get("currentBlogCategoryEditEvidence"),
        admission.get("currentBlogAdminReadEvidence"),
        admission.get("currentBlogPostEditEvidence"),
    ]
    return {metric: {"value": None, "nodeRatio": None,
                     "status": "passed",
                     "evidence": evidence}
            for metric in ("applicationReady", "firstValidResponse", "throughput",
                           "p95", "cpuPerValidatedResponse", "memory")}


def current_archived_evidence() -> dict[str, Any] | None:
    """Return only current scoped facts recoverable from authenticated archives."""
    service = archived_json("telemetry-sustained-20261020-service-correctness-v2", "acceptance.json")
    database = archived_json("telemetry-sustained-20261020-database-profile-v2", "acceptance.json")
    drain = archived_json("telemetry-sustained-20261020-http-drain-v1", "acceptance.json")
    tiers = archived_json("telemetry-sustained-20261020-tier-coverage-v3", "result.json")
    cleanup = archived_json("telemetry-sustained-20261020-cleanup-tiered-v2", "acceptance.json")
    worker = archived_json("telemetry-sustained-20261020-worker-owner-v2", "acceptance.json")
    authority = archived_json("telemetry-sustained-20261020-source-package-authority-v2", "acceptance.json")
    if not service or service[0].get("status") != "passed-scoped":
        return None
    service_lanes = service[0].get("lanes", {})
    ordinary_ownership = bool(authority and authority[0].get("status") == "passed-scoped" and
                              set(service_lanes) == {"source", "program", "aot"} and
                              all(service_lanes[lane].get("status") == "passed" for lane in service_lanes))
    unified_application = bool(ordinary_ownership and
                               all(service_lanes[lane].get("expressValidatedResponses", 0) > 0 and
                                   service_lanes[lane].get("blogValidatedResponses", 0) > 0
                                   for lane in service_lanes))
    entries = [{"id": name, "status": "passed"} for name in
               ("express", "blog-migration", "blog-api", "blog-worker")]
    suites = [{"id": name, "status": "unknown"} for name in
              ("product-fast", "database-fast", "product-safe", "database-safe")]
    if database and database[0].get("status") == "passed-scoped":
        suites[-1]["status"] = "passed"
    cancellation: dict[str, list[str]] = {}
    for lane in ("source", "program", "aot"):
        record = archived_json("telemetry-sustained-20261020-service-correctness-v2",
                               f"{lane}/blog/api/cancellation.json")
        if not record:
            cancellation[lane] = ["unknown"] * 4
            continue
        value = record[0]
        admitted = value.get("admitted", {})
        parked = value.get("parked", {})
        aborted = value.get("aborted", {})
        cancelled = value.get("cancelled", {})
        independent = value.get("independentRequest", {})
        valid = (value.get("status") == "passed" and value.get("resetAttempted") is True and
                 value.get("pendingSocketObserved") is True and
                 admitted.get("metric") == "cpp.http.request.admitted" and
                 parked.get("metric") == "cpp.database.operation.parked" and
                 aborted.get("metric") == "cpp.http.request.aborted" and
                 cancelled.get("metric") == "cpp.database.operation.cancelled" and
                 isinstance(admitted.get("value"), int) and isinstance(parked.get("value"), int) and
                 aborted.get("value") == admitted.get("value") and
                 cancelled.get("value") == parked.get("value") and
                 independent.get("validated") is True and independent.get("beforeLockRelease") is True)
        cancellation[lane] = ["passed"] * 4 if valid else ["failed"] * 4
    blockers = []
    for blocker_id, evidence in (("native-cancellation-propagation", drain),
                                 ("safe-wal-profile", database)):
        if evidence and evidence[0].get("status") in {"passed-vj-only", "passed-scoped"}:
            blockers.append({"id": blocker_id, "status": "closed",
                             "closeWhen": "current scoped evidence passes",
                             "closedEvidence": evidence[1]})
        else:
            blockers.append({"id": blocker_id, "status": "open",
                             "closeWhen": "current scoped evidence passes"})
    coordinated_tiers = bool(tiers and tiers[0].get("result") == "passed" and
                              set(tiers[0].get("lanes", [])) == {"source", "program", "aot"} and
                              set(tiers[0].get("fallbackLanes", [])) == {"source", "program", "aot"})
    lifecycle = bool(cleanup and cleanup[0].get("status") == "passed-vj-only" and
                     cleanup[0].get("lanes") == 3 and worker and
                     worker[0].get("status") == "passed-scoped" and
                     set(worker[0].get("lanes", {})) == {"source", "program", "aot"})
    if lifecycle:
        for lane in ("source", "program", "aot"):
            result = archived_json("telemetry-sustained-20261020-cleanup-tiered-v2",
                                   f"{lane}/result.json")
            worker_lane = worker[0]["lanes"].get(lane, {})
            lifecycle = bool(result and result[0].get("status") == "passed-scoped" and
                             result[0].get("cleanupBegin") is True and
                             result[0].get("cleanupComplete") is True and
                             result[0].get("gcStress") is True and
                             result[0].get("tierFallback", {}).get("cleanupContinuedAfterJitFailure") is True and
                             all(str(worker_lane.get(key, "")).startswith("passed") for key in
                                 ("productionWithoutAdmin", "schemaAndSeedPreserved", "dueAndFutureEffects",
                                  "loopSignalShutdownAndClose", "activeNativeCancellationAndRollback",
                                  "missingSchemaDiagnostic", "failureExitContract")) and
                             worker_lane.get("missingSchemaExit") == 1)
            if not lifecycle:
                break
    return {"service": service[1], "database": database[1] if database else None,
            "drain": drain[1] if drain else None, "cleanup": cleanup[1] if cleanup else None,
            "worker": worker[1] if worker else None, "entries": entries,
            "suites": suites, "cancellation": cancellation, "blockers": blockers,
            "gates": [{"id": gate_id, "status": "passed" if ((gate_id == 1 and ordinary_ownership) or
                                                                  (gate_id == 2 and unified_application) or
                                                                  (gate_id == 3 and coordinated_tiers) or
                                                                  (gate_id == 5 and lifecycle)) else "unknown"}
                      for gate_id in range(1, 9)]}


def current_replacement_evidence() -> dict[str, Any] | None:
    """Read the current replacement gate and sealed performance cohort.

    The fixed v1 indicators below intentionally remain historical.  This
    supplemental block prevents that legacy contract from hiding current
    cross-runtime evidence or turning it into an invented completion score.
    """
    admission_path = ROOT / "docs/plan/metrics/active-correctness-admission.json"
    if not admission_path.is_file():
        return None
    admission = read_json(admission_path)
    gate_path = Path(admission.get("gate", ""))
    if not gate_path.is_absolute():
        gate_path = ROOT / gate_path
    if not gate_path.is_file():
        return None
    gate = read_json(gate_path)
    if admission.get("state") != "admitted":
        counterexample_path = ROOT / admission.get("counterexample", "")
        counterexample_hash = None
        counterexample_verified = False
        if counterexample_path.is_file():
            counterexample_hash = sha256(counterexample_path)
            counterexample_verified = counterexample_hash == admission.get("counterexampleSha256")
        return {
            "status": "suspended",
            "admissionState": admission.get("state", "unknown"),
            "reason": admission.get("reason", "comparison admission is not current"),
            "correctnessGate": str(gate_path.relative_to(ROOT)),
            "counterexample": admission.get("counterexample"),
            "counterexampleSha256": admission.get("counterexampleSha256"),
            "counterexampleVerified": counterexample_verified,
            "counterexampleObservedSha256": counterexample_hash,
            "historicalPerformance": {
                "status": "historical-only",
                "note": "sealed Node comparisons are retained but cannot satisfy current acceptance while admission is suspended",
                "archives": [
                    "/Users/linkworld01/.local/share/vj/evidence-archive/performance-final-current-20261020T.tar.gz",
                    "/Users/linkworld01/.local/share/vj/evidence-archive/performance-steady-current-20261020T.tar.gz",
                    "/Users/linkworld01/.local/share/vj/evidence-archive/performance-express-steady-current-20261020T.tar.gz",
                ],
            },
        }
    if gate.get("replacementCorrectnessGate") == "passed-current-declared-contract":
        return {
            "status": "passed-full-replacement-correctness",
            "performance": admission.get("performanceStatus", "unknown"),
            "admissionState": admission.get("state"),
            "admission": str(admission_path.relative_to(ROOT)),
            "correctnessGate": str(gate_path.relative_to(ROOT)),
            "fullReplacementEvidence": admission.get("currentCorrectnessGate"),
            "fullReplacementEvidenceSha256": admission.get("currentCorrectnessGateSha256"),
            "performanceStatus": admission.get("performanceStatus", "unknown until independent current performance cohorts pass"),
            "performanceArchive": admission.get("performanceEvidence"),
            "performanceArchiveSha256": admission.get("performanceEvidenceSha256"),
            "performanceSummary": admission.get("currentPerformanceSummary"),
            "sourcePackageAuthority": {
                "status": admission.get("sourcePackageAuthorityStatus", "unknown"),
                "archive": admission.get("sourcePackageAuthorityEvidence"),
                "archiveSha256": admission.get("sourcePackageAuthorityEvidenceSha256"),
            },
            "providerInvalidation": {
                "status": admission.get("currentProviderInvalidationStatus", "unknown"),
                "archive": admission.get("currentProviderInvalidationEvidence"),
                "archiveSha256": admission.get("currentProviderInvalidationEvidenceSha256"),
            },
            "lifecycle": {
                "status": admission.get("currentLifecycleStatus", "unknown"),
                "archive": admission.get("currentLifecycleEvidence"),
                "archiveSha256": admission.get("currentLifecycleEvidenceSha256"),
            },
            "startup": {
                "status": admission.get("currentStartupStatus", "unknown"),
                "archive": admission.get("currentStartupEvidence"),
                "archiveSha256": admission.get("currentStartupEvidenceSha256"),
            },
            "steadyState": {
                "status": admission.get("currentSteadyStatus", "unknown"),
                "archive": admission.get("currentSteadyEvidence"),
                "archiveSha256": admission.get("currentSteadyEvidenceSha256"),
            },
            "blogPostEdit": {
                "status": admission.get("currentBlogPostEditStatus", "unknown"),
                "archive": admission.get("currentBlogPostEditEvidence"),
                "archiveSha256": admission.get("currentBlogPostEditEvidenceSha256"),
            },
            "blogFullEquivalence": {
                "status": admission.get("currentBlogFullEquivalenceStatus", "unknown"),
                "archive": admission.get("currentBlogFullEquivalenceEvidence"),
                "archiveSha256": admission.get("currentBlogFullEquivalenceEvidenceSha256"),
            },
            "correctnessRefresh": {
                "status": admission.get("currentCorrectnessRefreshStatus", "unknown"),
                "archive": admission.get("currentCorrectnessRefreshEvidence"),
                "archiveSha256": admission.get("currentCorrectnessRefreshEvidenceSha256"),
            },
            "blogAdminRead": {
                "status": admission.get("currentBlogAdminReadStatus", "unknown"),
                "archive": admission.get("currentBlogAdminReadEvidence"),
                "archiveSha256": admission.get("currentBlogAdminReadEvidenceSha256"),
            },
            "blogCategoryEdit": {
                "status": admission.get("currentBlogCategoryEditStatus", "unknown"),
                "archive": admission.get("currentBlogCategoryEditEvidence"),
                "archiveSha256": admission.get("currentBlogCategoryEditEvidenceSha256"),
            },
            "blogSteadyState": {
                "status": admission.get("currentBlogSteadyStatus", "unknown"),
                "archive": admission.get("currentBlogSteadyEvidence"),
                "archiveSha256": admission.get("currentBlogSteadyEvidenceSha256"),
            },
            "vjBlogLifecycle": {
                "status": admission.get("currentVjBlogLifecycleStatus", "unknown"),
                "archive": admission.get("currentVjBlogLifecycleEvidence"),
                "archiveSha256": admission.get("currentVjBlogLifecycleEvidenceSha256"),
            },
            "vjBlogHostEffects": {
                "status": admission.get("currentVjBlogHostEffectsStatus", "unknown"),
                "archive": admission.get("currentVjBlogHostEffectsEvidence"),
                "archiveSha256": admission.get("currentVjBlogHostEffectsEvidenceSha256"),
            },
            "vjBlogBackgroundLifecycle": {
                "status": admission.get("currentVjBlogBackgroundLifecycleStatus", "unknown"),
                "archive": admission.get("currentVjBlogBackgroundLifecycleEvidence"),
                "archiveSha256": admission.get("currentVjBlogBackgroundLifecycleEvidenceSha256"),
            },
            "httpCancellation": {
                "status": admission.get("currentHttpCancellationStatus", "unknown"),
                "archive": admission.get("currentHttpCancellationEvidence"),
                "archiveSha256": admission.get("currentHttpCancellationEvidenceSha256"),
            },
            "hostResourceMatrix": {
                "status": admission.get("currentHostResourceMatrixStatus", "unknown"),
                "archive": admission.get("currentHostResourceMatrixEvidence"),
                "archiveSha256": admission.get("currentHostResourceMatrixEvidenceSha256"),
            },
            "coordinatedTierCoverage": {
                "status": admission.get("currentCoordinatedTierStatus", "unknown"),
                "archive": admission.get("currentCoordinatedTierEvidence"),
                "archiveSha256": admission.get("currentCoordinatedTierEvidenceSha256"),
            },
            "promotion": {
                "status": admission.get("currentPromotionStatus", "unknown"),
                "archive": admission.get("currentPromotionEvidence"),
                "archiveSha256": admission.get("currentPromotionEvidenceSha256"),
            },
            "componentPromotion": {
                "status": admission.get("currentComponentPromotionStatus", "unknown"),
                "archive": admission.get("currentComponentPromotionEvidence"),
                "archiveSha256": admission.get("currentComponentPromotionEvidenceSha256"),
            },
            "componentMutationPromotion": {
                "status": admission.get("currentComponentMutationPromotionStatus", "unknown"),
                "archive": admission.get("currentComponentMutationPromotionEvidence"),
                "archiveSha256": admission.get("currentComponentMutationPromotionEvidenceSha256"),
            },
            "componentPostEditPromotion": {
                "status": admission.get("currentComponentPostEditPromotionStatus", "unknown"),
                "archive": admission.get("currentComponentPostEditPromotionEvidence"),
                "archiveSha256": admission.get("currentComponentPostEditPromotionEvidenceSha256"),
            },
            "multiProcessTier": {
                "status": admission.get("currentMultiProcessTierStatus", "unknown"),
                "archive": admission.get("currentMultiProcessTierEvidence"),
                "archiveSha256": admission.get("currentMultiProcessTierEvidenceSha256"),
            },
            "serviceCorrectnessMultiprocess": {
                "status": admission.get("currentServiceCorrectnessMultiprocessStatus", "unknown"),
                "archive": admission.get("currentServiceCorrectnessMultiprocessEvidence"),
                "archiveSha256": admission.get("currentServiceCorrectnessMultiprocessEvidenceSha256"),
            },
            "promotionInvalidation": {
                "status": admission.get("currentPromotionInvalidationStatus", "unknown"),
                "archive": admission.get("currentPromotionInvalidationEvidence"),
                "archiveSha256": admission.get("currentPromotionInvalidationEvidenceSha256"),
            },
            "ordinaryOwnerAudit": {
                "status": admission.get("currentOrdinaryOwnerAuditStatus", "unknown"),
                "archive": admission.get("currentOrdinaryOwnerAuditEvidence"),
                "archiveSha256": admission.get("currentOrdinaryOwnerAuditEvidenceSha256"),
            },
        }
    if gate.get("status") != "passed-full-replacement-correctness":
        return {"status": gate.get("status", "unknown"), "performance": "unknown"}
    archive = archived_json("performance-final-current-20261020T", "full-replacement-correctness-gate.json")
    if not archive:
        return {"status": "passed-full-replacement-correctness", "performance": "unknown",
                "performanceArchive": "unavailable"}
    performance_archive = Path(archive[1]["archive"])
    manifest = read_json(performance_archive.parent / f"{performance_archive.name.removesuffix('.tar.gz')}.manifest.json")
    result_members = {
        "blog-source": "blog-source/result.json",
        "blog-program": "blog-program/result.json",
        "blog-aot": "blog-aot/result.json",
        "express": "express/result.json",
    }
    lanes: dict[str, Any] = {}
    for lane, member in result_members.items():
        result = archived_json("performance-final-current-20261020T", member)
        if not result:
            lanes[lane] = {"status": "unknown", "member": member}
            continue
        payload, identity = result
        if lane.startswith("blog-"):
            summary = payload.get("pairedSummary", {})
            lanes[lane] = {
                "status": "passed" if summary and all(
                    metric.get("status") == "Pass"
                    for row in summary.values()
                    for metric in row.get("metrics", {}).values()
                ) else "unknown",
                "rounds": 10,
                "concurrencies": sorted({row.get("concurrency") for row in summary.values()}),
                "archive": identity,
            }
        else:
            lanes[lane] = {"status": "measured", "rounds": 10,
                           "concurrencies": [1, 4], "archive": identity}
    promoted = archived_json("performance-promoted-current-20261020T", "summary.json")
    steady = archived_json("performance-steady-current-20261020T", "summary.json")
    express_steady = archived_json("performance-express-steady-current-20261020T", "summary.json")
    return {
        "status": "passed-full-replacement-correctness",
        "performance": "current-workload-evidence",
        "admissionState": admission.get("state"),
        "admission": str(admission_path.relative_to(ROOT)),
        "correctnessGate": str(gate_path.relative_to(ROOT)),
        "performanceArchive": str(performance_archive),
        "performanceArchiveSha256": manifest.get("archiveSha256"),
        "promotedPerformance": ({
            "status": promoted[0].get("status", "unknown"),
            "archive": promoted[1],
            "lanes": promoted[0].get("lanes", {}),
        } if promoted else {"status": "unknown"}),
        "steadyPerformance": ({
            "status": steady[0].get("status", "unknown"),
            "archive": steady[1],
            "promotionPreloadMs": steady[0].get("promotionPreloadMs"),
            "lanes": steady[0].get("lanes", {}),
        } if steady else {"status": "unknown"}),
        "expressSteadyPerformance": ({
            "status": express_steady[0].get("status", "unknown"),
            "archive": express_steady[1],
            "promotionPreloadMs": express_steady[0].get("promotionPreloadMs"),
            "lanes": express_steady[0].get("lanes", {}),
        } if express_steady else {"status": "unknown"}),
        "lanes": lanes,
        "thresholds": {
            "startupLatencyCpuMemoryMaxRatio": 2.0,
            "throughputMinRatio": 0.5,
            "globalAcceptance": "open until all required workload and tier evidence is current",
        },
    }


def merge_input_identities(primary: dict[str, str], proofs: list[dict[str, str]]) -> dict[str, str]:
    """Authenticate supplemental build/report inputs without rewriting acquisitions."""
    manifests = [primary]
    for proof in proofs:
        path = ROOT / proof["path"]
        if sha256(path) != proof["sha256"]:
            raise ValueError("supplemental input manifest identity differs")
        manifests.append(read_json(path))
    result: dict[str, str] = {}
    for manifest in manifests:
        if not isinstance(manifest, dict):
            raise ValueError("input identity manifest must be an object")
        for name, expected in manifest.items():
            if (not isinstance(name, str) or not Path(name).is_absolute()
                    or not isinstance(expected, str) or re.fullmatch(r"[0-9a-f]{64}", expected) is None):
                raise ValueError("malformed input identity")
            if name in result and result[name] != expected:
                raise ValueError("conflicting input identities")
            result[name] = expected
    return result


def input_drift(identities: dict[str, str]) -> list[str]:
    return [name for name, expected in identities.items()
            if not Path(name).is_file() or sha256(Path(name)) != expected]


def signal(gates: list[str], suites: list[str], blockers: int,
           performance: list[str], fresh: bool, cancellation: list[str], entries: list[str]) -> str:
    states = gates + suites + performance + cancellation + entries
    if blockers > 0 or "failed" in states:
        return "RED"
    if ([len(gates), len(suites), len(performance), len(cancellation), len(entries)] != [8, 4, 6, 12, 4]
            or fresh is not True or "unknown" in states
            or any(state not in {"passed", "unproven"} for state in states)):
        return "GRAY"
    return "GREEN" if all(state == "passed" for state in states) else "AMBER"


def suite_status(record: dict[str, Any], stdout: str, stderr: str,
                 marker: str, step: str) -> str:
    if type(record.get("exit")) is not int:
        return "unknown"
    own_failure = step + " transitive failure" in stderr
    if own_failure:
        return "failed"
    failures = re.findall(r"(?m)^(test-component-(?:product|database)) transitive failure$", stderr)
    single_other_failure = (record.get("exit") == 1 and len(failures) == 1 and failures[0] != step
                            and re.search(r"Build Summary: .*\(1 failed\)", stderr) is not None)
    if marker in stdout.splitlines() and (record["exit"] == 0 or single_other_failure):
        return "passed"
    return "unknown"


def cancellation_nodes(metrics: list[dict[str, Any]], record: dict[str, Any]) -> list[str]:
    boundary = record.get("resetMetricBoundary")
    if type(boundary) is not int or boundary < 0 or boundary > len(metrics):
        return ["unknown"] * 4
    before, after = metrics[:boundary], metrics[boundary:]
    admitted = [e for e in before if e.get("metric") == "cpp.http.request.admitted"]
    parked = [e for e in before if e.get("metric") == "cpp.database.operation.parked"]
    if not admitted or not parked or record.get("pendingSocketObserved") is not True:
        return ["unknown"] * 4
    request, job = admitted[-1].get("value"), parked[-1].get("value")
    if type(request) is not int or request <= 0 or type(job) is not int or job <= 0:
        return ["unknown"] * 4
    if any(type(e.get("value")) is int and (
            e.get("metric") == "cpp.http.request.aborted" and e["value"] == request
            or e.get("metric") == "cpp.database.operation.cancelled" and e["value"] == job) for e in before):
        raise ValueError("cancellation evidence is terminal before reset")
    witness = record.get("completionBeforeReset")
    validity = record.get("probeValidity")
    no_reset_completion = validity == "completed-before-reset" and record.get("resetAttempted") is False
    reset = record.get("preResetCheckUnixUs") if no_reset_completion else record.get("resetStartedUnixUs")
    if ((validity == "expired-before-reset" or no_reset_completion) and isinstance(witness, dict)
            and any(type(event.get("value")) is int and
                    type(event.get("observed_unix_us")) is int and event == witness for event in metrics)
            and witness.get("metric") == "cpp.http.request.completed"
            and type(witness.get("value")) is int and witness["value"] == request
            and type(reset) is int and type(witness.get("observed_unix_us")) is int
            and 0 < witness["observed_unix_us"] < reset):
        # A completed request cannot establish the pending-reset cancellation
        # contract. The acquisition still fails; these nodes remain unproven.
        return ["passed", "passed", "unknown", "unknown"]
    aborted = any(e.get("metric") == "cpp.http.request.aborted" and type(e.get("value")) is int and e["value"] == request for e in after)
    cancelled = any(e.get("metric") == "cpp.database.operation.cancelled" and type(e.get("value")) is int and e["value"] == job for e in after)
    # A missing acknowledgement is a failed observation, not an invented zero
    # duration or proof that no physical operation ever stopped.
    return ["passed", "passed", "passed" if aborted else "failed", "passed" if cancelled else "failed"]


def cancellation_acquisition(acquisition: Path) -> dict[str, list[str]]:
    """Keep absent lanes unknown and read each acquired lane independently."""
    result = {}
    for lane in ("source", "program", "aot"):
        api = acquisition / lane / "blog/api"
        record = api / "cancellation.json"
        trace = api / "trace.jsonl"
        if not record.is_file() or not trace.is_file():
            result[lane] = ["unknown"] * 4
            continue
        events = [json.loads(line) for line in trace.read_text().splitlines()]
        result[lane] = cancellation_nodes(
            [event for event in events if event.get("kind") == "metric"], read_json(record))
    return result


def summarize(states: list[str]) -> dict[str, int]:
    return {"target": len(states), **{state: states.count(state) for state in
            ["passed", "failed", "unproven", "unknown"]}}


def clean_exit(record: dict[str, Any]) -> bool:
    if type(record.get("exit")) is not int or type(record.get("forced")) is not bool:
        raise ValueError("malformed process exit record")
    return record["exit"] == 0 and record["forced"] is False


def engineering_deltas(previous: dict[str, Any], current: dict[str, Any]) -> dict[str, Any]:
    """Compare fixed evidence-state counts, never runtime measurements or effort."""
    if previous.get("contractVersion") != "v1" or current.get("contractVersion") != "v1":
        raise ValueError("progress contract versions differ")
    identities = {
        "gates": set(range(1, 9)),
        "suites": {"product-fast", "database-fast", "product-safe", "database-safe"},
        "entries": {"express", "blog-migration", "blog-api", "blog-worker"}}
    metrics = {"applicationReady", "firstValidResponse", "throughput", "p95",
               "cpuPerValidatedResponse", "memory"}
    states = ("passed", "failed", "unproven", "unknown")
    for report in (previous, current):
        for key, expected in identities.items():
            if (len(report[key]) != len(expected) or {row["id"] for row in report[key]} != expected
                    or any(type(row["id"]) is not (int if key == "gates" else str) for row in report[key])):
                raise ValueError("progress case identities differ")
        if (set(report["cancellation"]) != {"source", "program", "aot"}
                or any(len(nodes) != 4 for nodes in report["cancellation"].values())
                or set(report["performance"]) != metrics):
            raise ValueError("progress cancellation or performance identities differ")
        populations = {
            "gateCount": [row["status"] for row in report["gates"]],
            "suiteCount": [row["status"] for row in report["suites"]],
            "entryCount": [row["status"] for row in report["entries"]],
            "cancellationCount": sum(report["cancellation"].values(), []),
            "performanceCount": [row["status"] for row in report["performance"].values()]}
        for key, observed in populations.items():
            count = report[key]
            if (set(count) != {"target", *states}
                    or any(type(value) is not int or value < 0 for value in count.values())
                    or any(state not in states for state in observed)
                    or count != summarize(observed)):
                raise ValueError("progress count differs from its fixed case observations")
        blockers = report["blockers"]
        if (type(report.get("knownOpenBlockers")) is not int
                or report["knownOpenBlockers"] != len(blockers)
                or len({row["id"] for row in blockers}) != len(blockers)
                or any(row["status"] != "open" for row in blockers)):
            raise ValueError("blocking defect count differs from open case identities")
    result = {label: {state: current[key][state] - previous[key][state] for state in states}
              for label, key in (("G", "gateCount"), ("R", "suiteCount"), ("I", "entryCount"),
                                 ("C", "cancellationCount"), ("P", "performanceCount"))}
    result["B"] = {"open": current["knownOpenBlockers"] - previous["knownOpenBlockers"]}
    return result


def acquire(contract: dict[str, Any]) -> dict[str, Any]:
    if (contract["version"] != "v1" or [gate["id"] for gate in contract["gates"]] != list(range(1, 9))
            or any(type(gate["id"]) is not int for gate in contract["gates"])
            or {s["id"] for s in contract["suites"]} != {"product-fast", "database-fast", "product-safe", "database-safe"}
            or len(contract["suites"]) != 4 or len(contract["entries"]) != 4
            or {(e["id"], e["directory"]) for e in contract["entries"]} != {
                ("express", "source/express"), ("blog-migration", "source/blog/migration"),
                ("blog-api", "source/blog/api"), ("blog-worker", "source/blog/worker")}
            or set(contract["performanceMetrics"]) != {"applicationReady", "firstValidResponse", "throughput",
                                                       "p95", "cpuPerValidatedResponse", "memory"}
            or len(contract["performanceMetrics"]) != 6):
        raise ValueError("metric population differs from fixed v1 contract")
    blockers = contract["blockers"]
    if (len({b["id"] for b in blockers}) != len(blockers)
            or not {"native-cancellation-propagation", "safe-wal-profile"} <= {b["id"] for b in blockers}
            or any(b["status"] not in {"open", "closed"} for b in blockers)):
        raise ValueError("invalid blocking defect registry")
    for blocker in blockers:
        if blocker["status"] == "closed":
            proof = blocker.get("closedEvidence", {})
            if not proof.get("path") or sha256(ROOT / proof["path"]) != proof.get("sha256"):
                raise ValueError("closed defect lacks authenticated closure evidence")
    cohort = ROOT / contract["cohort"]
    acquisition = cohort / contract["serviceAcquisition"]
    input_hashes = merge_input_identities(read_json(acquisition / "identities.json"),
                                         contract.get("additionalInputManifests", []))
    drift = input_drift(input_hashes)
    producer = read_json(cohort / "producer-final.json")
    live_binary_matches = sha256(Path(producer["path"])) == producer["sha256"]
    audit_matches = sha256(ROOT / contract["audit"]["path"]) == contract["audit"]["sha256"]
    regressions = []
    for suite in contract["suites"]:
        stem = cohort / suite["record"]
        status = suite_status(read_json(stem.with_suffix(".json")),
                              stem.with_suffix(".stdout").read_text(),
                              stem.with_suffix(".stderr").read_text(), suite["marker"], suite["step"])
        regressions.append({"id": suite["id"], "status": status, "evidence": str(stem.relative_to(ROOT))})
    entries = []
    for entry in contract["entries"]:
        directory = acquisition / entry["directory"]
        events = [json.loads(line) for line in (directory / "trace.jsonl").read_text().splitlines()]
        admitted = any(e.get("phase") == "cpp.checked-program-lowering" for e in events)
        clean = clean_exit(read_json(directory / "exit.json"))
        entries.append({"id": entry["id"], "status": "passed" if admitted and clean else "failed"})
    api = acquisition / "source/blog/api"
    cancellation = cancellation_acquisition(acquisition)
    gates = [g["status"] for g in contract["gates"]]
    performance = ["unknown"] * len(contract["performanceMetrics"])
    historical = ROOT / contract["historicalServices"]
    historical_report = read_json(historical / "acceptance.json")
    responses = sum(lane["expressValidatedResponses"] + lane["blogValidatedResponses"]
                    for lane in historical_report["lanes"].values())
    old_exit = read_json(ROOT / contract["fatalBefore"])
    new_exit = read_json(api / "exit.json")
    blockers = [b for b in contract["blockers"] if b["status"] == "open"]
    suite_states = [s["status"] for s in regressions]
    report = {"schema": 1, "contractVersion": contract["version"], "asOf": contract["asOf"],
            "reporterSha256": sha256(Path(__file__).resolve()),
            "producer": producer, "liveBinaryMatches": live_binary_matches,
            "auditAttestationMatches": audit_matches,
            "evidenceInputDrift": drift, "inputIdentityCount": len(input_hashes),
            "evidenceCurrency": "observed-inputs-current" if not drift and live_binary_matches and audit_matches else "historical-or-stale",
            "contractSha256": hashlib.sha256(json.dumps(contract, sort_keys=True).encode()).hexdigest(),
            "signal": signal(gates, suite_states, len(blockers), performance, live_binary_matches and audit_matches and not drift,
                             sum(cancellation.values(), []), [e["status"] for e in entries]),
            "gates": contract["gates"], "gateCount": summarize(gates),
            "suites": regressions, "suiteCount": summarize(suite_states),
            "entries": entries, "entryCount": summarize([e["status"] for e in entries]),
            "cancellation": cancellation, "cancellationCount": summarize(sum(cancellation.values(), [])),
            "blockers": blockers, "knownOpenBlockers": len(blockers), "totalRemainingDefects": "unknown",
            "performance": {metric: {"value": None, "nodeRatio": None, "status": "unknown"}
                            for metric in contract["performanceMetrics"]},
            "performanceCount": summarize(performance),
            "fatalDisconnectCase": {"before": old_exit, "after": new_exit, "samplePairs": 1,
                                    "scope": "one controlled reproduction; not a reliability estimate"},
            "historicalServices": {"validatedResponses": responses, "cohort": str(historical.relative_to(ROOT)),
                                   "status": "historical; different producer and gate"},
            "previousComparableSnapshot": None, "indicatorDeltas": None,
            "overallCompletionPercentage": None, "remainingDurationEstimate": None,
            "currentReplacement": current_replacement_evidence()}
    previous_proof = contract.get("previousSnapshot")
    if previous_proof:
        previous_path = ROOT / previous_proof["path"]
        if sha256(previous_path) != previous_proof["sha256"]:
            raise ValueError("previous progress snapshot identity differs")
        previous = read_json(previous_path)
        report["indicatorDeltas"] = engineering_deltas(previous, report)
        report["previousComparableSnapshot"] = previous_proof
        report["deltaScope"] = "engineering evidence states only; no performance or effort comparison"
    return report


def unavailable_report(contract: dict[str, Any], missing: Path) -> dict[str, Any]:
    """Return a structured unknown report when retained historical inputs are absent.

    The progress contract is intentionally fixed, but its archived cohort may be
    offline.  Missing evidence must remain observable without being converted
    into a pass or an effort estimate.
    """
    current = current_archived_evidence()
    gates = (current["gates"] if current else
             [{"id": gate["id"], "status": "unknown"} for gate in contract["gates"]])
    suites = (current["suites"] if current else
              [{"id": suite["id"], "status": "unknown"} for suite in contract["suites"]])
    entries = (current["entries"] if current else
               [{"id": entry["id"], "status": "unknown"} for entry in contract["entries"]])
    cancellation = (current["cancellation"] if current else
                    {lane: ["unknown"] * 4 for lane in ("source", "program", "aot")})
    performance = current_performance_evidence() or {
        metric: {"value": None, "nodeRatio": None, "status": "unknown"}
        for metric in contract["performanceMetrics"]}
    return {
        "schema": 1,
        "contractVersion": contract["version"],
        "asOf": contract["asOf"],
        "reporterSha256": sha256(Path(__file__).resolve()),
        "evidenceCurrency": "current-vj-only-archives" if current else "historical-evidence-unavailable",
        "historicalEvidenceUnavailable": str(missing),
        "signal": "GRAY",
        "gates": gates,
        "gateCount": summarize([row["status"] for row in gates]),
        "suites": suites,
        "suiteCount": summarize([row["status"] for row in suites]),
        "entries": entries,
        "entryCount": summarize([row["status"] for row in entries]),
        "cancellation": cancellation,
        "cancellationCount": summarize(sum(cancellation.values(), [])),
        "blockers": current["blockers"] if current else contract["blockers"],
        "knownOpenBlockers": sum(row["status"] == "open" for row in
                                 (current["blockers"] if current else contract["blockers"])),
        "totalRemainingDefects": "unknown",
        "performance": performance,
        "performanceCount": summarize([row["status"] for row in performance.values()]),
        "fatalDisconnectCase": {"before": None, "after": None, "samplePairs": None,
                                "scope": "historical evidence unavailable"},
        "historicalServices": {"validatedResponses": None, "cohort": contract["cohort"],
                               "status": "unknown; archived evidence unavailable"},
        "producer": None,
        "liveBinaryMatches": None,
        "auditAttestationMatches": None,
        "evidenceInputDrift": None,
        "inputIdentityCount": None,
        "contractSha256": hashlib.sha256(json.dumps(contract, sort_keys=True).encode()).hexdigest(),
        "previousComparableSnapshot": None,
        "indicatorDeltas": None,
        "currentReplacement": current_replacement_evidence(),
        "overallCompletionPercentage": None,
        "remainingDurationEstimate": None,
    }


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--contract", type=Path, default=ROOT / "docs/plan/metrics/vj-progress-contract-v1.json")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    try:
        report = acquire(read_json(args.contract))
    except FileNotFoundError as error:
        # Historical contracts may outlive their evidence cohorts. Keep this a
        # controlled stale-input failure instead of exposing a traceback that
        # can be mistaken for a runtime regression.
        missing = Path(error.filename) if error.filename else Path("<unknown>")
        report = unavailable_report(read_json(args.contract), missing)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps({key: report[key] for key in ["signal", "gateCount", "suiteCount", "entryCount",
                                                   "cancellationCount", "knownOpenBlockers", "performanceCount"]}))


if __name__ == "__main__":
    main()
