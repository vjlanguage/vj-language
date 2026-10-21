"""Progress reporting must not turn missing or failed evidence into acceptance."""
import importlib.util
import copy
import json
import tempfile
from unittest.mock import patch
from pathlib import Path
import unittest

SPEC = importlib.util.spec_from_file_location("progress", Path(__file__).resolve().parents[2] /
                                            "scripts/checks/product/report_vj_progress.py")
M = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(M)


class SignalTests(unittest.TestCase):
    def signal(self, **changes):
        values = {"gates": ["passed"] * 8, "suites": ["passed"] * 4, "blockers": 0,
                  "performance": ["passed"] * 6, "fresh": True,
                  "cancellation": ["passed"] * 12, "entries": ["passed"] * 4}
        return M.signal(**(values | changes))

    def test_supplemental_build_script_drift_invalidates_currency(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            script = root / "compiler-input.py"
            script.write_text("first")
            manifest = root / "identities.json"
            manifest.write_text(json.dumps({str(script): M.sha256(script)}))
            proof = {"path": str(manifest), "sha256": M.sha256(manifest)}
            inputs = M.merge_input_identities({}, [proof])
            self.assertEqual(M.input_drift(inputs), [])
            script.write_text("changed")
            self.assertEqual(M.input_drift(inputs), [str(script)])
            script.unlink()
            self.assertEqual(M.input_drift(inputs), [str(script)])

    def test_supplemental_manifest_tampering_and_conflicts_reject(self):
        with tempfile.TemporaryDirectory() as directory:
            manifest = Path(directory) / "identities.json"
            manifest.write_text(json.dumps({"/source.hpp": "a" * 64}))
            proof = {"path": str(manifest), "sha256": M.sha256(manifest)}
            with self.assertRaises(ValueError):
                M.merge_input_identities({"/source.hpp": "b" * 64}, [proof])
            self.assertEqual(M.merge_input_identities({"/source.hpp": "a" * 64}, [proof]),
                             {"/source.hpp": "a" * 64})
            manifest.write_text("{}")
            with self.assertRaises(ValueError):
                M.merge_input_identities({}, [proof])

    def test_malformed_supplemental_input_names_and_hashes_reject(self):
        for manifest in ({"relative.hpp": "a" * 64}, {"/source.hpp": True}, [],
                         {"/source.hpp": "missing"}):
            with self.subTest(manifest=manifest), self.assertRaises(ValueError):
                M.merge_input_identities(manifest, [])

    def test_failure_cannot_be_averaged_away(self):
        self.assertEqual(self.signal(blockers=1), "RED")
        self.assertEqual(self.signal(cancellation=["failed"] + ["passed"] * 11), "RED")
        self.assertEqual(self.signal(suites=["failed"] + ["passed"] * 3), "RED")

    def test_unknown_and_stale_never_green(self):
        self.assertEqual(self.signal(performance=["unknown"] * 6), "GRAY")
        self.assertEqual(self.signal(fresh=False), "GRAY")
        self.assertEqual(self.signal(gates=[]), "GRAY")

    def test_archived_cancellation_requires_matching_native_identities(self):
        def fake_archive(cohort, member):
            if member == "acceptance.json":
                if "service-correctness" in cohort:
                    return ({"status": "passed-scoped"}, {"archive": "service", "archiveSha256": "a"})
                if "database-profile" in cohort:
                    return ({"status": "passed-scoped"}, {"archive": "database", "archiveSha256": "b"})
                return ({"status": "passed-vj-only"}, {"archive": "drain", "archiveSha256": "c"})
            lane = member.split("/", 1)[0]
            return ({"status": "passed", "resetAttempted": True, "pendingSocketObserved": True,
                     "admitted": {"metric": "cpp.http.request.admitted", "value": 53},
                     "parked": {"metric": "cpp.database.operation.parked", "value": 155},
                     "aborted": {"metric": "cpp.http.request.aborted", "value": 53},
                     "cancelled": {"metric": "cpp.database.operation.cancelled", "value": 155},
                     "independentRequest": {"validated": True, "beforeLockRelease": True}},
                    {"archive": lane, "archiveSha256": "x"})
        with patch.object(M, "archived_json", side_effect=fake_archive):
            current = M.current_archived_evidence()
        self.assertEqual(current["cancellation"], {lane: ["passed"] * 4 for lane in ("source", "program", "aot")})

        def mismatched(cohort, member):
            value, identity = fake_archive(cohort, member)
            if member.startswith("program/") and member.endswith("cancellation.json"):
                value = dict(value, cancelled={"metric": "cpp.database.operation.cancelled", "value": 999})
            return value, identity
        with patch.object(M, "archived_json", side_effect=mismatched):
            current = M.current_archived_evidence()
        self.assertEqual(current["cancellation"]["program"], ["failed"] * 4)

    def test_missing_historical_cohort_is_structured_unknown(self):
        contract = {
            "version": "v1", "asOf": "test", "cohort": "missing",
            "performanceMetrics": ["applicationReady", "firstValidResponse", "throughput",
                                    "p95", "cpuPerValidatedResponse", "memory"],
            "gates": [{"id": index} for index in range(1, 9)],
            "suites": [{"id": name} for name in
                       ("product-fast", "database-fast", "product-safe", "database-safe")],
            "entries": [{"id": name} for name in
                       ("express", "blog-migration", "blog-api", "blog-worker")],
            "blockers": [{"id": "open-case", "status": "open"}],
        }
        with tempfile.TemporaryDirectory() as directory:
            previous = M.os.environ.get("VJ_EVIDENCE_ARCHIVE_ROOT")
            M.os.environ["VJ_EVIDENCE_ARCHIVE_ROOT"] = directory
            try:
                report = M.unavailable_report(contract, Path("missing/services/identities.json"))
            finally:
                if previous is None:
                    M.os.environ.pop("VJ_EVIDENCE_ARCHIVE_ROOT", None)
                else:
                    M.os.environ["VJ_EVIDENCE_ARCHIVE_ROOT"] = previous
        self.assertEqual(report["signal"], "GRAY")
        self.assertEqual(report["evidenceCurrency"], "historical-evidence-unavailable")
        self.assertEqual(report["gateCount"]["unknown"], 8)
        self.assertEqual(report["performanceCount"]["unknown"], 6)
        self.assertIsNone(report["overallCompletionPercentage"])

    def test_all_required_evidence_and_partial_gate(self):
        self.assertEqual(self.signal(), "GREEN")
        self.assertEqual(self.signal(gates=["unproven"] + ["passed"] * 7), "AMBER")

    def test_suite_failure_and_unexplained_exit(self):
        self.assertEqual(M.suite_status({"exit": 1}, "passed-marker", "",
                                       "passed-marker", "test-component-product"), "unknown")
        self.assertEqual(M.suite_status({"exit": 1}, "passed-marker",
                                       "test-component-product transitive failure",
                                       "passed-marker", "test-component-product"), "failed")
        other = "test-component-database transitive failure\nBuild Summary: 18/20 steps succeeded (1 failed)"
        self.assertEqual(M.suite_status({"exit": 1}, "passed-marker", other,
                                       "passed-marker", "test-component-product"), "passed")

    def test_malformed_exit_and_embedded_marker_reject(self):
        other = "test-component-database transitive failure\nBuild Summary: 18/20 steps succeeded (1 failed)"
        self.assertEqual(M.suite_status({"exit": True}, "ok", other, "ok", "test-component-product"), "unknown")
        self.assertEqual(M.suite_status({"exit": 0}, "prefix-ok-suffix", "", "ok", "test-component-product"), "unknown")
        with self.assertRaises(ValueError):
            M.clean_exit({"exit": False, "forced": 0})
        self.assertTrue(M.clean_exit({"exit": 0, "forced": False}))

    def test_state_deltas_preserve_population_and_unknown_metrics(self):
        old = {"contractVersion": "v1", "knownOpenBlockers": 1,
               "blockers": [{"id": "safe-wal-profile", "status": "open"}],
               "gates": [{"id": i, "status": "unknown"} for i in range(1, 9)],
               "suites": [{"id": name, "status": "passed"} for name in
                          ("product-fast", "database-fast", "product-safe", "database-safe")],
               "entries": [{"id": name, "status": "passed"} for name in
                           ("express", "blog-migration", "blog-api", "blog-worker")],
               "cancellation": {lane: ["unknown"] * 4 for lane in ("source", "program", "aot")},
               "performance": {name: {"status": "unknown"} for name in
                               ("applicationReady", "firstValidResponse", "throughput", "p95",
                                "cpuPerValidatedResponse", "memory")}}
        old["suites"][-1]["status"] = "failed"
        for rows, key in (("gates", "gateCount"), ("suites", "suiteCount"), ("entries", "entryCount")):
            old[key] = M.summarize([row["status"] for row in old[rows]])
        old["cancellationCount"] = M.summarize(["unknown"] * 12)
        old["performanceCount"] = M.summarize(["unknown"] * 6)
        current = copy.deepcopy(old)
        current["suites"][-1]["status"] = "passed"
        current["suiteCount"] = M.summarize(["passed"] * 4)
        current["knownOpenBlockers"] = 0
        current["blockers"] = []
        delta = M.engineering_deltas(old, current)
        self.assertEqual(delta["R"]["passed"], 1)
        self.assertEqual(delta["R"]["failed"], -1)
        self.assertEqual(delta["B"], {"open": -1})
        self.assertEqual(delta["P"], {state: 0 for state in ("passed", "failed", "unproven", "unknown")})
        changed = copy.deepcopy(current)
        changed["suiteCount"]["target"] = True
        with self.assertRaises(ValueError):
            M.engineering_deltas(old, changed)
        changed = copy.deepcopy(current)
        changed["gates"][0]["id"] = 9
        with self.assertRaises(ValueError):
            M.engineering_deltas(old, changed)
        changed["gates"][0]["id"] = True
        with self.assertRaises(ValueError):
            M.engineering_deltas(old, changed)
        with self.assertRaises(ValueError):
            M.engineering_deltas(old, current | {"contractVersion": "v2"})
        forged = copy.deepcopy(old)
        forged["suiteCount"] = M.summarize(["failed"] * 4)
        with self.assertRaises(ValueError):
            M.engineering_deltas(forged, current)
        for field, existing, replacement in (("cancellation", "aot", "differentLane"),
                                              ("performance", "memory", "differentMetric")):
            changed = copy.deepcopy(old)
            changed[field][replacement] = changed[field].pop(existing)
            with self.assertRaises(ValueError):
                M.engineering_deltas(changed, current)
        changed = copy.deepcopy(old)
        changed["knownOpenBlockers"] = 0
        with self.assertRaises(ValueError):
            M.engineering_deltas(changed, current)

    def test_lane_acquisition_keeps_absence_and_failure_separate(self):
        events = [{"kind": "metric", "metric": name, "value": value} for name, value in [
            ("cpp.http.request.admitted", 31), ("cpp.database.operation.parked", 58),
            ("cpp.http.request.aborted", 31), ("cpp.database.operation.cancelled", 58)]]
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            self.assertEqual(M.cancellation_acquisition(root),
                             {lane: ["unknown"] * 4 for lane in ("source", "program", "aot")})
            for lane in ("source", "program", "aot"):
                api = root / lane / "blog/api"
                api.mkdir(parents=True)
                (api / "cancellation.json").write_text(json.dumps(
                    {"resetMetricBoundary": 2, "pendingSocketObserved": True}))
                lane_events = events[:-1] if lane == "program" else events
                (api / "trace.jsonl").write_text("\n".join(map(json.dumps, lane_events)))
            actual = M.cancellation_acquisition(root)
            self.assertEqual(actual["source"], ["passed"] * 4)
            self.assertEqual(actual["program"], ["passed"] * 3 + ["failed"])
            self.assertEqual(actual["aot"], ["passed"] * 4)

    def test_expired_probe_needs_raw_completion_witness_and_never_passes(self):
        event = {"metric": "cpp.http.request.completed", "value": 31, "observed_unix_us": 100}
        metrics = [{"metric": "cpp.http.request.admitted", "value": 31},
                   {"metric": "cpp.database.operation.parked", "value": 58}, event]
        record = {"resetMetricBoundary": 2, "pendingSocketObserved": True,
                  "resetStartedUnixUs": 101, "probeValidity": "expired-before-reset",
                  "completionBeforeReset": event}
        self.assertEqual(M.cancellation_nodes(metrics, record),
                         ["passed", "passed", "unknown", "unknown"])
        for changed in [record | {"resetStartedUnixUs": 100},
                        record | {"resetStartedUnixUs": True},
                        record | {"completionBeforeReset": {**event, "value": 30}}]:
            self.assertEqual(M.cancellation_nodes(metrics, changed),
                             ["passed", "passed", "failed", "failed"])
        for index in (0, 1):
            malformed_ids = copy.deepcopy(metrics)
            malformed_ids[index]["value"] = True
            self.assertEqual(M.cancellation_nodes(malformed_ids, record), ["unknown"] * 4)
        malformed = metrics[:2] + [{**event, "observed_unix_us": True}]
        forged = record | {"completionBeforeReset": {**event, "observed_unix_us": 1}}
        self.assertEqual(M.cancellation_nodes(malformed, forged),
                         ["passed", "passed", "failed", "failed"])
        self.assertEqual(M.cancellation_nodes(metrics[:2], record),
                         ["passed", "passed", "failed", "failed"])

    def test_completed_before_unsent_reset_needs_authenticated_witness(self):
        event = {"metric": "cpp.http.request.completed", "value": 31, "observed_unix_us": 100}
        metrics = [{"metric": "cpp.http.request.admitted", "value": 31},
                   {"metric": "cpp.database.operation.parked", "value": 58}, event]
        record = {"resetMetricBoundary": 2, "pendingSocketObserved": True,
                  "resetAttempted": False, "preResetCheckUnixUs": 101,
                  "probeValidity": "completed-before-reset", "completionBeforeReset": event}
        self.assertEqual(M.cancellation_nodes(metrics, record), ["passed", "passed", "unknown", "unknown"])
        for changed in (record | {"resetAttempted": True}, record | {"preResetCheckUnixUs": 100},
                        record | {"preResetCheckUnixUs": True},
                        record | {"completionBeforeReset": {**event, "value": 32}}):
            self.assertNotEqual(M.cancellation_nodes(metrics, changed),
                                ["passed", "passed", "unknown", "unknown"])
        self.assertNotEqual(M.cancellation_nodes(metrics[:2], record),
                            ["passed", "passed", "unknown", "unknown"])

    def test_cancellation_matches_each_identity_after_reset(self):
        metric = lambda name, value: {"metric": name, "value": value}
        events = [metric("cpp.http.request.admitted", 31), metric("cpp.database.operation.parked", 58),
                  metric("cpp.http.request.aborted", 31), metric("cpp.database.operation.cancelled", 99)]
        record = {"resetMetricBoundary": 2, "pendingSocketObserved": True}
        self.assertEqual(M.cancellation_nodes(events, record), ["passed"] * 3 + ["failed"])
        events[-1]["value"] = 58
        self.assertEqual(M.cancellation_nodes(events, record), ["passed"] * 4)
        self.assertEqual(M.cancellation_nodes(events, {}), ["unknown"] * 4)
        with self.assertRaises(ValueError):
            M.cancellation_nodes(events, record | {"resetMetricBoundary": 4})


if __name__ == "__main__":
    unittest.main()
