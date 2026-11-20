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

from correctness_evidence import ROOT, Cohort, EvidenceSet, decode, digest, program_inventory, require
from check_vj_service_correctness import expected_service_response_counts, inspect_lane_trace, is_module_scoped_input


def retained_test_source(evidence, path: Path, expected: str) -> Path:
    if not is_module_scoped_input(path, source_root=getattr(evidence, "source_root", None)):
        return path
    entry = evidence.historical_test_sources.get(str(path), {})
    require(entry.get('sha256') == expected, 'historical test source identity missing')
    return Path(entry['path'])


def cohort_json(evidence: EvidenceSet, role: str, name: str = "acceptance.json") -> Any:
    return evidence.cohort(role).read(name)


def retained_acquisition_tools(evidence: EvidenceSet, payload: Cohort) -> dict[str, Any]:
    """Combine the module's tool snapshots with the pinned evidence-set index."""
    snapshots = (dict(payload.read("acquisition-tool-snapshots.json"))
                 if "acquisition-tool-snapshots.json" in payload.files else {})
    reference = getattr(evidence, "manifest", {}).get("acquisitionToolSnapshots")
    if reference is not None:
        snapshots.update(evidence.reference(reference))
    return snapshots


def check_service(evidence: EvidenceSet) -> dict[str, Any]:
    payload = evidence.cohort("service")
    from correctness_evidence import core_archive_reference
    core_archive_reference(evidence, payload)
    value = payload.read("acceptance.json")
    require(type(value.get("diagnosticTiers")) is bool, "service acquisition mode is missing")
    counts = expected_service_response_counts(value["diagnosticTiers"])
    express_count = counts["expressValidatedResponses"]
    blog_count = counts["blogValidatedResponses"]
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


def check_blog_cancellation(evidence: EvidenceSet) -> dict[str, Any]:
    """Retain SQL blocked-write cancellation coverage in independent lane cohorts."""
    from correctness_evidence import core_archive_reference
    lanes = {}
    for lane in ("source", "program", "aot"):
        payload = evidence.cohort("blog-cancellation-" + lane)
        core_archive_reference(evidence, payload)
        acceptance = payload.read("acceptance.json")
        require(acceptance.get("status") == "passed-scoped" and
                acceptance.get("inputStability") == "verified" and
                acceptance.get("workloads") == ["blog-cancellation"] and
                set(acceptance.get("lanes", {})) == {lane} and
                acceptance["lanes"][lane].get("status") == "passed" and
                acceptance["lanes"][lane].get("blogCancellationValidatedResponses") == 4,
                f"Blog cancellation {lane} acquisition is incomplete")
        prefix = lane + "/blog-cancellation/api/"
        request_names = [name for name in payload.files
                         if name.startswith(prefix) and Path(name).name.startswith("request-")
                         and name.endswith(".json")]
        requests = [payload.read(name) for name in request_names]
        readiness = [payload.read(name) for name in payload.files
                     if name.startswith(prefix) and Path(name).name.startswith("readiness-")
                     and name.endswith(".json")]
        require(len(requests) == 4 and all(row.get("validated") is True for row in requests) and
                sum(row.get("validated") is True for row in readiness) == 1,
                f"Blog cancellation {lane} response population is incomplete")
        probe = payload.read(prefix + "cancellation.json")
        require(probe.get("status") == "passed" and probe.get("resetAttempted") is True and
                type(probe.get("resetStartedUnixUs")) is int and
                type(probe.get("resetCompletedUnixUs")) is int and
                0 < probe["resetStartedUnixUs"] <= probe["resetCompletedUnixUs"] and
                probe.get("completionBeforeReset") is None,
                f"Blog cancellation {lane} reset probe is incomplete")
        metrics = [json.loads(line) for line in payload.bytes(prefix + "trace.jsonl").splitlines()
                   if line.strip()]
        for begin, end, begin_metric, end_metric in (
            ("admitted", "aborted", "cpp.http.request.admitted", "cpp.http.request.aborted"),
            ("parked", "cancelled", "cpp.database.operation.parked", "cpp.database.operation.cancelled"),
        ):
            initial, completed = probe.get(begin, {}), probe.get(end, {})
            require(initial.get("metric") == begin_metric and completed.get("metric") == end_metric and
                    type(initial.get("value")) is int and initial["value"] > 0 and
                    completed.get("value") == initial["value"] and
                    initial in metrics and completed in metrics and
                    type(completed.get("observed_unix_us")) is int and
                    completed["observed_unix_us"] >= probe["resetStartedUnixUs"],
                    f"Blog cancellation {lane} request/operation witness differs")
        independent = probe.get("independentRequest", {})
        require(independent.get("validated") is True and independent.get("beforeLockRelease") is True and
                independent.get("label") in {Path(name).stem for name in request_names},
                f"Blog cancellation {lane} independent request witness is missing")
        exits = [payload.read(name) for name in payload.files if Path(name).name == "exit.json"]
        require(bool(exits) and all(row.get("exit") == row.get("expectedExit") == 0 and
                row.get("childReaped") is True and row.get("processGroupExited") is True and
                row.get("forced") is False and row.get("retirementError") is None for row in exits),
                f"Blog cancellation {lane} process retirement is incomplete")
        inspect_lane_trace(payload.root / lane / "blog-cancellation" / "api", lane)
        lanes[lane] = {"validatedRequests": 4, "validatedReadinessResponses": 1,
                       "requestAborted": True, "databaseOperationCancelled": True}
    return lanes


def verify_blog_execution(evidence: EvidenceSet, payload: Cohort, lane: str, result: dict[str, Any]) -> None:
    """Prove the process consumed this lane's checked package or source."""
    root = getattr(evidence, "source_root", None) or ROOT
    expected = str(root / "vjblog/api.vj")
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


def check_blog_modules(evidence: EvidenceSet, payload: Cohort, lane: str) -> dict[str, int]:
    """Replay Blog case and route coverage from individually acquired runtimes."""
    import sys
    from correctness_evidence import ROOT, is_acquisition_tool
    from vjblog_route_catalog import routes
    sys.path.insert(0, str(ROOT / "scripts/maintenance"))
    from acquire_correctness_receipt import verify_receipt
    source_root = getattr(evidence, "source_root", None)
    root = source_root or ROOT
    route_catalog = routes(root)

    result = payload.read("result.json")
    require(result.get("scope") == "VJ-only" and result.get("lane") == lane and
            result.get("mode") == "independent-modules" and result.get("casesPerRuntime") == 75 and
            result.get("nodeComparisons") == "not run", "Blog module summary differs")
    references, snapshots = payload.read("input-modules.json"), retained_acquisition_tools(evidence, payload)
    catalog, selected = payload.read("case-catalog.json"), payload.read("case-origins.json")
    require(isinstance(references, list) and len(references) == 51 and
            len({row.get("moduleId") for row in references}) == 51 and
            isinstance(catalog, list) and len(catalog) == 75, "Blog module or catalog population differs")
    labels = set()
    for row in catalog:
        original = evidence.reference({"path": row["path"], "sha256": row["sha256"]})
        require(original.get("label") == row.get("label") and row["label"] not in labels,
                "Blog case catalog differs")
        labels.add(row["label"])
    require(set(selected) == labels, "Blog selected cases differ from the catalog")
    covered, selected_verified = set(), set()
    for ref in references:
        module_id, receipt_path = ref["moduleId"], Path(ref["receipt"])
        require(module_id.startswith(lane + "-"), "Blog module lane differs")
        owned = evidence.reference({"path": str(receipt_path), "sha256": ref["receiptSha256"]})
        verify_receipt(receipt_path, evidence.binary, retained_tool_snapshots=snapshots, evidence=evidence)
        origin = Path(ref["payload"])
        require(owned.get("payloadRoot") == str(origin), "Blog module payload differs")
        for name in ("inputsBefore", "inputsAfter", "sourceBefore", "sourceAfter",
                     "command", "retirement", "payloadInventory"):
            evidence.reference(owned[name])
        require(program_inventory(evidence.reference(owned["sourceBefore"]), source_root=source_root)
                == evidence.sources, "Blog module sources differ")
        for name, sha in evidence.reference(owned["inputsBefore"]).items():
            if evidence.sources.get(name) == sha:
                continue
            path = Path(name)
            path = retained_test_source(evidence, path, sha)
            snapshot = snapshots.get(sha) if is_acquisition_tool(path, source_root=root) else None
            if snapshot is not None:
                require(snapshot.get("sha256") == sha, "Blog tool snapshot differs")
                path = Path(snapshot["path"])
            require(path.is_absolute() and digest(path) == sha, "Blog module input bytes changed")
            evidence.track(path, sha)
        command = evidence.reference(owned["command"])["command"]
        require(len(command) > 2 and (root / command[1]).resolve() ==
                root / "scripts/checks/product/check_vjblog_application_equivalence.py" and
                "--vj-only" in command and command.count("--vj") == command.count("--output") ==
                command.count("--lane") == command.count("--case") == 1 and
                Path(command[command.index("--vj") + 1]) == evidence.binary and
                Path(command[command.index("--output") + 1]) == origin and
                command[command.index("--lane") + 1] == lane and
                command[command.index("--case") + 1] == module_id.removeprefix(lane + "-"),
                "Blog module acquisition command differs")
        inventory = evidence.reference(owned["payloadInventory"])
        for name, sha in inventory.items():
            evidence.track(origin / name, sha)
        evidence.payloads.append((origin, set(inventory)))

        class Origin:
            root = origin
            files = inventory

            def bytes(self, name: str) -> bytes:
                require(name in self.files, "Blog module payload member missing")
                return (self.root / name).read_bytes()

            def read(self, name: str) -> Any:
                return decode(self.bytes(name))

        original = Origin()
        module_result, state, coverage = (original.read("result.json"), original.read("state.json"),
                                           original.read("vj/coverage.json"))
        require(module_result.get("scope") == "VJ-only" and module_result.get("lane") == lane and
                module_result.get("moduleCase") == module_id.removeprefix(lane + "-") and
                module_result.get("nodeComparisons") == "not run" and
                state.get("state") == "complete-vj-only-module" and state.get("mismatches") == 0 and
                coverage.get("registered") == route_catalog, "Blog original module result differs")
        verify_blog_execution(evidence, original, lane, module_result)
        covered.update(tuple(row) for row in coverage["covered"])
        case_names = [name for name in inventory if name.startswith("vj/case-") and name.endswith(".json")]
        require(case_names and len(case_names) == module_result.get("casesPerRuntime"),
                "Blog original case population differs")
        for name in case_names:
            record = original.read(name)
            label = record.get("label")
            require(record.get("valid") is True and label in labels, "Blog original case failed")
            choice = selected[label]
            if choice.get("moduleId") == module_id and choice.get("path") == str(origin / name):
                require(choice.get("sha256") == inventory[name], "Blog selected case bytes differ")
                selected_verified.add(label)
    expected_routes = {(row["method"], row["path"]) for row in route_catalog}
    coverage = payload.read("coverage.json")
    require(selected_verified == labels and covered == expected_routes and
            coverage.get("registered") == route_catalog and
            {tuple(row) for row in coverage.get("covered", [])} == expected_routes and
            not coverage.get("uncovered"), "Blog module cases or routes are incomplete")
    return {"cases": len(labels), "registeredRoutes": len(expected_routes), "mismatches": 0}


def check_blog(evidence: EvidenceSet) -> dict[str, Any]:
    cohorts = {lane: "blog-" + lane for lane in ("source", "program", "aot")}
    lanes = {}
    for lane, cohort in cohorts.items():
        payload = evidence.cohort(cohort)
        result = payload.read("result.json")
        if result.get("mode") == "independent-modules":
            lanes[lane] = check_blog_modules(evidence, payload, lane)
            continue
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
        from vjblog_route_catalog import routes
        expected = {(row["method"], row["path"]) for row in routes(getattr(evidence, "source_root", None) or ROOT)}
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
        from vjblog_worker_result_contract import result, ERROR_RESULT
        for case, row in raw.items():
            results = ([result(2)] if case == "once" else [result(0)] if case == "idempotent" else
                       [result(2), result(1)] if case == "loop" else [ERROR_RESULT] if case == "sqlFailure" else [])
            require(row.get("validated") is True and row.get("exit") == (1 if case == "missing" else 0) and
                    row.get("results") == results and isinstance(row.get("database"), dict) and
                    isinstance(row.get("files"), dict), "raw worker outcomes are incomplete")
            payload.read(lane + "/vj/" + case + "-before.json")
            payload.read(lane + "/vj/" + case + "-after.json")
    return {"lanes": sorted(lanes), "cases": 18}


def computation_module_origins(evidence: EvidenceSet, payload: Cohort,
                               observations: list[dict[str, Any]]) -> dict[str, Path]:
    """Authenticate original module owners and their immutable scenario copies."""
    from correctness_evidence import ROOT, _retirement, is_acquisition_tool

    references = payload.read("input-modules.json")
    expected = {row["lane"] + "-" + row["scenario"] for row in observations}
    require(isinstance(references, list) and len(references) == len(expected)
            and {row.get("moduleId") for row in references} == expected,
            "computation module references differ from the scenario matrix")
    records = {row["moduleId"]: row for row in references}
    origins = {}
    locations = {"inputsBefore": "inputs-before.json", "inputsAfter": "inputs-after.json",
                 "sourceBefore": "source-before.json", "sourceAfter": "source-after.json",
                 "command": "process/command.json", "retirement": "process/exit.json",
                 "payloadInventory": "payload-inventory.json"}
    source_root = getattr(evidence, "source_root", None)
    root = source_root or ROOT
    qualifier = root / "scripts/maintenance/qualify_vj_computation_module.py"
    snapshots = retained_acquisition_tools(evidence, payload)
    for row in observations:
        module_id = row["lane"] + "-" + row["scenario"]
        reference = records[module_id]
        owner_path = Path(reference["receipt"])
        owned = evidence.reference({"path": str(owner_path), "sha256": reference["receiptSha256"]})
        require(owner_path.name == "receipt.json" and owned.get("schema") == "vj.acquisition-owner-receipt/v1"
                and owned.get("status") == "passed"
                and owned.get("producerSha256") == evidence.producer_sha256,
                "computation module owner identity differs")

        def owned_record(key: str) -> Any:
            ref = owned.get(key)
            require(isinstance(ref, dict) and ref.get("path") == str(owner_path.parent / locations[key]),
                    "computation module reference belongs to another acquisition")
            return evidence.reference(ref)

        before, after = owned_record("inputsBefore"), owned_record("inputsAfter")
        source_before, source_after = owned_record("sourceBefore"), owned_record("sourceAfter")
        command, retirement = owned_record("command"), owned_record("retirement")
        inventory = owned_record("payloadInventory")
        require(isinstance(before, dict) and before == after and source_before == source_after and
                program_inventory(source_before, source_root=source_root) == evidence.sources
                and all(before.get(name) == expected_sha for name, expected_sha in evidence.sources.items()),
                "computation module acquired input identity differs")
        for name, expected_sha in before.items():
            path = Path(name)
            path = retained_test_source(evidence, path, expected_sha)
            retained = snapshots.get(expected_sha) if is_acquisition_tool(path, source_root=root) else None
            if retained is not None:
                require(isinstance(retained, dict) and retained.get("sha256") == expected_sha,
                        "retained computation owner tool identity differs")
                path = Path(retained["path"])
            require(path.is_absolute() and digest(path) == expected_sha,
                    "computation owner input bytes changed")
            evidence.track(path, expected_sha)
        _retirement(retirement, "computation module owner")
        require(retirement["exit"] == 0, "computation module owner did not exit zero")
        origin = Path(reference["payload"])
        require(origin.is_absolute() and origin.resolve(strict=True) == origin
                and owned.get("payloadRoot") == str(origin) and isinstance(inventory, dict) and bool(inventory),
                "computation module payload root differs")
        arguments = command.get("command", [])
        require(len(arguments) > 2 and Path(arguments[1]).resolve() == qualifier,
                "computation module owner command differs")
        paths = list(origin.rglob("*"))
        require(not any(path.is_symlink() for path in paths)
                and {path.relative_to(origin).as_posix() for path in paths if path.is_file()} == set(inventory),
                "computation module payload population differs")
        for name, expected_sha in inventory.items():
            path = origin / name
            require(digest(path) == expected_sha, "original computation module bytes changed")
            evidence.track(path, expected_sha)
        evidence.payloads.append((origin, set(inventory)))
        for name, hash_name, filename in (("qualification", "qualificationSha256", "qualifier-result.json"),
                                           ("acceptancePath", "acceptanceSha256", "acceptance.json")):
            require(reference.get(name) == str(origin / filename)
                    and reference.get(hash_name) == inventory.get(filename),
                    "computation module acceptance reference differs")
        qualification = evidence.reference({"path": reference["qualification"],
                                             "sha256": reference["qualificationSha256"]})
        acceptance = evidence.reference({"path": reference["acceptancePath"],
                                          "sha256": reference["acceptanceSha256"]})
        original_status, checker_exit = reference.get("originalStatus"), reference.get("actualCheckerExit")
        require(qualification.get("schema") == "vj.computation-lifecycle-module-qualification/v1"
                and qualification.get("status") == "passed-lifecycle-module"
                and qualification.get("moduleId") == acceptance.get("moduleId") == module_id
                and qualification.get("producerSha256") == acceptance.get("producerSha256") == evidence.producer_sha256
                and qualification.get("originalStatus") == acceptance.get("status") == original_status
                and qualification.get("actualCheckerExit") == checker_exit
                and acceptance.get("mode") == "vj-only-module"
                and acceptance.get("moduleScope") == "one-lane-one-scenario"
                and acceptance.get("observations") == [row]
                and ((original_status == "passed-vj-module" and checker_exit == 0)
                     or (original_status == "incomplete-promoted-tier-cancellation" and checker_exit == 1
                         and row["scenario"] == "cancel" and row["lane"] in {"source", "program"})),
                "computation module qualification differs")
        prefix = row["lane"] + "/" + row["scenario"] + "/"
        original_files = {name: expected_sha for name, expected_sha in inventory.items() if name.startswith(prefix)}
        copied_files = {name: expected_sha for name, expected_sha in payload.files.items() if name.startswith(prefix)}
        require(bool(original_files) and copied_files == original_files,
                "retained computation scenario differs from its original acquisition")
        origins[module_id] = origin / row["lane"] / row["scenario"] / "process"
    return origins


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
    origins = (computation_module_origins(evidence, payload, observations)
               if value.get("mode") == "vj-only-module-assembly" else {})
    jit_lanes = set()
    for row in observations:
        require((identities if row["lane"] == "source" else artifacts).get(row["program"]) == row["programSha256"],
                "computation program identity differs")
        evidence.track(Path(row["program"]), row["programSha256"])
        require(payload.read(row["lane"] + "/" + row["scenario"] + "/observation.json") == row,
                "raw cancellation witness differs")
        from check_vj_http_computation_cancellation import verify_observation
        process = origins.get(row["lane"] + "-" + row["scenario"],
                              payload.root / row["lane"] / row["scenario"] / "process")
        verified = verify_observation(process, row)
        require(all(row.get(key) == value for key, value in verified.items()),
                "cancellation response/effect/lifecycle replay differs")
        if row["scenario"] == "cancel" and row["lane"] in {"source", "program"}:
            computation = verified.get("computation", {})
            rooted = computation.get("rootedTierInstructions", [0, 0, 0])
            borrowed = computation.get("borrowedTierInstructions", [0, 0, 0])
            if rooted[1] > 0 or borrowed[1] > 0:
                jit_lanes.add(row["lane"])
    if jit_lanes != {"source", "program"}:
        root = getattr(evidence, "source_root", None) or ROOT
        fixture = root / "tests/integration/http/computeCancellation.vj"
        fixture_hash = identities.get(str(fixture))
        require(isinstance(fixture_hash, str) and digest(fixture) == fixture_hash,
                "warmed JIT source fixture identity differs")
        from check_vj_http_computation_cancellation import verify_warmed_request_jit
        for lane in ("source", "program"):
            if lane in jit_lanes:
                continue
            role = "computation-warmed-jit-" + lane
            warm = evidence.cohort(role)
            plan, status, result = warm.read("plan.json"), warm.read("status.json"), warm.read("result.json")
            acquisition = warm.read("acquisition-plan.json")
            acquired_inputs = warm.read("input-identities.json")
            entry = warm.root / "computeCancellation.vj"
            if lane == "program":
                entry = warm.root / "program.vjp"
                matrix_programs = {row["programSha256"] for row in observations if row["lane"] == "program"}
                require(len(matrix_programs) == 1 and digest(entry) in matrix_programs,
                        "warmed and matrix checked programs differ")
            require(plan.get("schema") == "vj.warm-jit-gate-acquisition.v2"
                    and plan.get("lane") == lane and plan.get("lanes") == [lane]
                    and plan.get("fixtureSha256") == fixture_hash
                    and plan.get("producerSha256") == evidence.producer_sha256
                    and plan.get("entrySha256") == digest(entry)
                    and acquisition.get("schema") == "vj.warm-jit-module-plan/v1"
                    and acquisition.get("moduleId") == role
                    and acquisition.get("producer") == str(evidence.binary)
                    and acquisition.get("producerSha256") == evidence.producer_sha256
                    and acquisition.get("owner") == str(root / "scripts/maintenance/acquire_warmed_request_jit.py")
                    and acquired_inputs.get(acquisition.get("owner")) ==
                        digest(Path(acquisition.get("owner", "/missing")))
                    and type(acquisition.get("beforeBytes")) is int and acquisition["beforeBytes"] == 0
                    and type(acquisition.get("evidenceBudgetBytes")) is int
                    and type(acquisition.get("afterBytes")) is int
                    and 0 < acquisition["afterBytes"] <= acquisition["evidenceBudgetBytes"]
                    and acquisition.get("completionState") == "complete"
                    and isinstance(acquisition.get("retirementPlan"), str)
                    and status.get("moduleId") == role
                    and type(status.get("exitCode")) is int and status.get("exitCode") == 0
                    and status.get("inputStability") == "verified"
                    and status.get("reason") is None and status.get("changedInputs") == []
                    and plan.get("inventorySha256") == warm.files.get("input-identities.json")
                    and isinstance(acquired_inputs, dict) and plan.get("files") == len(acquired_inputs)
                    and acquired_inputs.get(str(warm.root / "computeCancellation.vj")) == fixture_hash
                    and digest(warm.root / "computeCancellation.vj") == fixture_hash
                    and [sha for name, sha in acquired_inputs.items()
                         if isinstance(name, str) and name.endswith("/bin/vj")] == [evidence.producer_sha256]
                    and result.get("status") == "passed-scoped"
                    and result.get("nodeComparison") == "not run"
                    and set(result.get("lanes", {})) == {lane}, "warmed JIT module identity differs")
            evidence.track(fixture, fixture_hash)
            record = warm.read(lane + "/observation.json")
            require(record == result["lanes"][lane], "warmed JIT module observation differs")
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
    from host_effect_failure_oracle import expected_failure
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


def verify_host_failure_modules(evidence: EvidenceSet, payload: Cohort, records: dict[str, Any]) -> None:
    """Verify each lane against the process and inputs that acquired it."""
    from correctness_evidence import ROOT, _retirement, is_acquisition_tool
    source_root = getattr(evidence, "source_root", None)
    root = source_root or ROOT

    references = payload.read("input-modules.json")
    require(isinstance(references, list) and len(references) == 3 and
            {row.get("lane") for row in references} == {"source", "program", "aot"},
            "host-effect failure module population differs")
    snapshots = retained_acquisition_tools(evidence, payload)
    locations = {"inputsBefore": "inputs-before.json", "inputsAfter": "inputs-after.json",
                 "sourceBefore": "source-before.json", "sourceAfter": "source-after.json",
                 "command": "process/command.json", "retirement": "process/exit.json",
                 "payloadInventory": "payload-inventory.json"}
    for ref in references:
        lane = ref["lane"]
        receipt_path = Path(ref["receipt"])
        receipt = evidence.reference({"path": str(receipt_path), "sha256": ref["receiptSha256"]})
        require(receipt.get("schema") == "vj.acquisition-owner-receipt/v1" and
                receipt.get("status") == "passed" and receipt.get("producerSha256") == evidence.producer_sha256,
                "host-effect failure module owner differs")

        def owned(name: str) -> Any:
            value = receipt.get(name)
            require(isinstance(value, dict) and value.get("path") == str(receipt_path.parent / locations[name]),
                    "host-effect failure owner reference differs")
            return evidence.reference(value)

        before, after = owned("inputsBefore"), owned("inputsAfter")
        sources_before, sources_after = owned("sourceBefore"), owned("sourceAfter")
        command, retirement, inventory = owned("command"), owned("retirement"), owned("payloadInventory")
        require(before == after and sources_before == sources_after and
                program_inventory(sources_before, source_root=source_root) == evidence.sources and
                all(before.get(name) == sha for name, sha in evidence.sources.items()),
                "host-effect failure acquisition inputs differ")
        for name, sha in before.items():
            path = Path(name)
            path = retained_test_source(evidence, path, sha)
            snapshot = snapshots.get(sha) if is_acquisition_tool(path, source_root=root) else None
            if snapshot is not None:
                require(snapshot.get("sha256") == sha, "host-effect failure tool snapshot differs")
                path = Path(snapshot["path"])
            require(path.is_absolute() and digest(path) == sha, "host-effect failure input bytes changed")
            evidence.track(path, sha)
        _retirement(retirement, "host-effect failure module")
        require(retirement["exit"] == 0, "host-effect failure module did not pass")
        origin = Path(ref["payload"])
        require(origin.is_absolute() and origin.resolve(strict=True) == origin and
                receipt.get("payloadRoot") == str(origin) and isinstance(inventory, dict) and inventory,
                "host-effect failure payload differs")
        arguments = command.get("command", [])
        require(len(arguments) > 2 and (root / arguments[1]).resolve() ==
                root / "scripts/checks/product/check_vj_host_effect_failure_equivalence.py" and
                "--vj-only" in arguments and arguments.count("--lane") == 1 and
                arguments[arguments.index("--lane") + 1] == lane and
                arguments.count("--output") == 1 and
                Path(arguments[arguments.index("--output") + 1]) == origin and
                arguments.count("--vj") == 1 and
                Path(arguments[arguments.index("--vj") + 1]) == evidence.binary,
                "host-effect failure module command differs")
        paths = list(origin.rglob("*"))
        require(not any(path.is_symlink() for path in paths) and
                {path.relative_to(origin).as_posix() for path in paths if path.is_file()} == set(inventory),
                "host-effect failure payload population differs")
        for name, sha in inventory.items():
            path = origin / name
            require(digest(path) == sha, "host-effect failure payload bytes changed")
            evidence.track(path, sha)
        evidence.payloads.append((origin, set(inventory)))

        class Origin:
            root = origin
            files = inventory

            def bytes(self, name: str) -> bytes:
                require(name in self.files, "host-effect failure payload member missing")
                return (self.root / name).read_bytes()

            def read(self, name: str) -> Any:
                return decode(self.bytes(name))

        original = Origin()
        result = original.read("result.json")
        require(result.get("status") == "passed" and result.get("nodeComparisons") == "not run" and
                result.get("lanes") == [lane] and result.get("records") == {lane: records[lane]},
                "host-effect failure module result differs")
        verify_host_failure_lane(evidence, original, lane, records[lane])


def verify_provider_modules(evidence: EvidenceSet, payload: Cohort) -> None:
    """Bind merged provider observations to their independently acquired lanes."""
    import sys
    from correctness_evidence import ROOT, is_acquisition_tool
    sys.path.insert(0, str(ROOT / "scripts/maintenance"))
    from acquire_correctness_receipt import verify_receipt
    source_root = getattr(evidence, "source_root", None)
    root = source_root or ROOT

    references = payload.read("input-modules.json")
    snapshots = retained_acquisition_tools(evidence, payload)
    require(isinstance(references, list) and len(references) == 3 and
            {row.get("lane") for row in references} == {"source", "program", "aot"},
            "provider module population differs")
    merged_steps = payload.read("result.json")["steps"]
    merged_commands = {row["label"]: row for row in payload.read("commands.json")}
    covered_labels = set()
    for ref in references:
        lane, receipt_path = ref["lane"], Path(ref["receipt"])
        receipt = evidence.reference({"path": str(receipt_path), "sha256": ref["receiptSha256"]})
        verify_receipt(receipt_path, evidence.binary, retained_tool_snapshots=snapshots,
                       source_root=source_root, source_inventory=evidence.sources)
        origin = Path(ref["payload"])
        require(receipt.get("payloadRoot") == str(origin), "provider module payload differs")
        for name in ("inputsBefore", "inputsAfter", "sourceBefore", "sourceAfter",
                     "command", "retirement", "payloadInventory"):
            evidence.reference(receipt[name])
        sources = evidence.reference(receipt["sourceBefore"])
        require(program_inventory(sources, source_root=source_root) == evidence.sources, "provider module sources differ")
        inputs = evidence.reference(receipt["inputsBefore"])
        for name, sha in inputs.items():
            path = Path(name)
            path = retained_test_source(evidence, path, sha)
            snapshot = snapshots.get(sha) if is_acquisition_tool(path, source_root=root) else None
            if snapshot is not None:
                require(snapshot.get("sha256") == sha, "provider tool snapshot differs")
                path = Path(snapshot["path"])
            require(path.is_absolute() and digest(path) == sha, "provider module input bytes changed")
            evidence.track(path, sha)
        command = evidence.reference(receipt["command"])["command"]
        require(len(command) > 2 and (root / command[1]).resolve() ==
                root / "scripts/checks/product/check_vj_combined_provider_invalidation.py" and
                Path(command[2]).resolve() == evidence.binary and command.count("--lane") == 1 and
                command[command.index("--lane") + 1] == lane and command.count("--evidence") == 1 and
                Path(command[command.index("--evidence") + 1]) == origin,
                "provider module command differs")
        inventory = evidence.reference(receipt["payloadInventory"])
        for name, sha in inventory.items():
            evidence.track(origin / name, sha)
        evidence.payloads.append((origin, set(inventory)))
        original = decode((origin / "result.json").read_bytes())
        require(original.get("lane") == lane and original.get("status") == "passed-scoped" and
                original.get("nodeComparisons") == "not run" and original.get("steps") and
                all(value is True and merged_steps.get(name) is True
                    for name, value in original["steps"].items()), "provider module result differs")
        original_commands = decode((origin / "commands.json").read_bytes())
        for row in original_commands:
            label = row["label"]
            if label not in merged_commands or merged_commands[label] != row:
                continue
            covered_labels.add(label)
            for suffix in (".trace.jsonl", ".cost.json"):
                retained = label + suffix
                if retained in payload.files:
                    require(payload.files[retained] == inventory.get(retained), "provider evidence origin differs")
    require(covered_labels == set(merged_commands), "provider commands lack independent origins")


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
    if "input-modules.json" in failure_payload.files:
        verify_host_failure_modules(evidence, failure_payload, failure["records"])
    else:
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
    if "input-modules.json" in provider_payload.files:
        verify_provider_modules(evidence, provider_payload)
    required_steps = {"provider-program", "provider-interface", "app-program", "app-aot", "source-before",
                      "source-optimized-promotion-before-mutation", "program-optimized-promotion",
                      "source-rejects-stale-provider",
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
    from check_vj_combined_provider_invalidation import optimized_execution_observed, optimized_promotion_observed
    events = [json.loads(line) for line in provider_payload.bytes("source-before.trace.jsonl").splitlines() if line.strip()]
    phases = {event.get("phase") for event in events if event.get("phase")}
    require(phases == set(labels["source-before"].get("tracePhases", [])) and
            optimized_promotion_observed(phases) and
            optimized_execution_observed(provider_payload.read("source-before.cost.json")),
            "provider source optimized-promotion raw trace is incomplete")
    program_events = [json.loads(line) for line in
                      provider_payload.bytes("program-after-provider-mutation.trace.jsonl").splitlines()
                      if line.strip()]
    program_phases = {event.get("phase") for event in program_events if event.get("phase")}
    require(program_phases == set(labels["program-after-provider-mutation"].get("tracePhases", [])) and
            optimized_promotion_observed(program_phases) and
            optimized_execution_observed(provider_payload.read("program-after-provider-mutation.cost.json")),
            "provider checked-program optimized-promotion raw trace is incomplete")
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
            ("service", "blog_cancellation", "blog", "worker", "cancellation", "lifecycle", "boundaries")}


def authenticate_prerequisite(path: Path, binary: Path, target: str) -> EvidenceSet:
    """Recheck the exact current VJ prerequisite before correctness acquisition."""
    path = path.resolve(strict=True)
    expected = digest(path)
    report = decode(path.read_bytes())
    require(report.get("schema") == "vj-current-correctness-gate/v3" and
            report.get("status") == "passed-vj-complete-prerequisite" and
            report.get("fullReplacementGate") is False and report.get("nodeComparisons") == "not run",
            "current complete VJ prerequisite is required")
    evidence = EvidenceSet(Path(report["evidenceManifest"]), binary, target, verifier_owner=Path(__file__))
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
    evidence = EvidenceSet(args.manifest, args.binary, args.target, verifier_owner=Path(__file__))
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
