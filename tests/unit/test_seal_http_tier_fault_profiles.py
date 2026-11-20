import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts/maintenance/seal_http_tier_fault_profiles.py"
SPEC = importlib.util.spec_from_file_location("seal_http_tier_fault_profiles", SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
import sys
sys.modules[SPEC.name] = MODULE
SPEC.loader.exec_module(MODULE)


class SealHttpTierFaultProfilesTests(unittest.TestCase):
    def test_rejects_unknown_trace_reasons_and_missing_deoptimization(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            profiles, probes = [], []
            for lane in sorted(MODULE.LANES):
                profile, probe = root / f"{lane}-profile.json", root / f"{lane}-probe.json"
                process_id = 100 + len(profiles)
                profile.write_text(json.dumps({"processId": process_id}), encoding="utf-8")
                probe.write_text(json.dumps({"processId": process_id,
                    "injectedAllocations": 0 if lane == "aot" else 1,
                    "requestAttributedInjections": 0 if lane == "aot" else 1,
                    "allocationFailures": 0 if lane == "aot" else 1,
                    "allocationFailureEvents": 0 if lane == "aot" else 1,
                    "jitFailures": 0 if lane == "aot" else 1}), encoding="utf-8")
                profiles.append((lane, profile)); probes.append((lane, probe))
            events = {"processReconciliation": "passed", "incomplete": False,
                      "traceExitReasonsReconciliation": "unknown", "entries": [
                          {"request": 1, "owner": 4, "slot": 2, "generation": 3,
                           "completed": True, "abandoned": False}]}
            def observation_for_profile(profile, process_id):
                allocation_failures = 0 if process_id == 100 else 1
                return {
                    "requestTierEventAttribution": events,
                    "asyncJitCompilationAttribution": {
                        "incomplete": False, "droppedEntries": 0, "pendingEntries": 0,
                        "entries": [] if not allocation_failures else [
                            {"request": 1, "owner": 4, "slot": 2, "generation": 3,
                             "state": "retryable-failure", "overflow": False,
                             "failureCategories": {"allocation": allocation_failures}}],
                    },
                    "tiers": {"accounting": {"deoptimization": 0}},
                }
            with patch.object(MODULE.SERVICE, "verify_tier_profile", side_effect=observation_for_profile):
                with self.assertRaisesRegex(ValueError, "not reconciled"):
                    MODULE.seal(profiles, probes, root / "report.json")
                events["traceExitReasonsReconciliation"] = "passed"
                with patch.object(MODULE.SERVICE, "verify_tier_profile", side_effect=lambda profile, pid: {
                    **observation_for_profile(profile, pid), "tiers": {"accounting": {}}}):
                    with self.assertRaisesRegex(ValueError, "deoptimization count is unknown"):
                        MODULE.seal(profiles, probes, root / "report.json")
                with patch.object(MODULE.SERVICE, "verify_tier_profile", side_effect=lambda profile, pid: {
                    **observation_for_profile(profile, pid), "asyncJitCompilationAttribution": {
                        "incomplete": True, "droppedEntries": 0, "pendingEntries": 0, "entries": []}}):
                    with self.assertRaisesRegex(ValueError, "async JIT request attribution is incomplete"):
                        MODULE.seal(profiles, probes, root / "report.json")
                report = MODULE.seal(profiles, probes, root / "report.json")
                self.assertEqual(report["status"], "passed")
                self.assertEqual(report["crossLane"]["requestCorrelatedAllocationFailureLanes"],
                                 ["source", "program"])
                self.assertTrue((root / "report.json").exists())

    def test_rejects_unattributed_injected_allocation_failure(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            profiles, probes = [], []
            for lane in sorted(MODULE.LANES):
                process_id = 100 + len(profiles)
                profile, probe = root / f"{lane}-profile.json", root / f"{lane}-probe.json"
                profile.write_text(json.dumps({"processId": process_id}), encoding="utf-8")
                probe.write_text(json.dumps({
                    "processId": process_id,
                    "injectedAllocations": 0 if lane == "aot" else 1,
                    "requestAttributedInjections": 0 if lane == "aot" else 1,
                    "allocationFailures": 0 if lane == "aot" else 1,
                    "allocationFailureEvents": 0 if lane == "aot" else 1,
                    "jitFailures": 0 if lane == "aot" else 1,
                }), encoding="utf-8")
                profiles.append((lane, profile))
                probes.append((lane, probe))

            def observation_for_profile(profile, process_id):
                ticket = [] if process_id == 100 else [{
                    "request": None, "owner": 0, "slot": 0, "generation": 0,
                    "state": "retryable-failure", "overflow": False,
                    "failureCategories": {"allocation": 1},
                }]
                return {
                    "requestTierEventAttribution": {
                        "processReconciliation": "passed",
                        "traceExitReasonsReconciliation": "passed",
                        "incomplete": False,
                        "entries": [],
                    },
                    "asyncJitCompilationAttribution": {
                        "incomplete": False, "droppedEntries": 0,
                        "pendingEntries": 0, "entries": ticket,
                    },
                    "tiers": {"accounting": {"deoptimization": 0}},
                }

            with patch.object(MODULE.SERVICE, "verify_tier_profile", side_effect=observation_for_profile):
                with self.assertRaisesRegex(ValueError, "ticket is not request-attributed"):
                    MODULE.seal(profiles, probes, root / "report.json")
            self.assertFalse((root / "report.json").exists())

    def test_rejects_duplicate_lane_inputs(self):
        with self.assertRaisesRegex(ValueError, "duplicate profile lane"):
            MODULE.seal([("source", Path("unused")), ("source", Path("unused"))], [], Path("unused"))

    def test_rejects_profile_and_fault_probe_from_different_processes(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            profiles = []
            probes = []
            for lane in sorted(MODULE.LANES):
                profile = root / f"{lane}-profile.json"
                probe = root / f"{lane}-probe.json"
                profile.write_text(json.dumps({"processId": 100}), encoding="utf-8")
                probe.write_text(json.dumps({
                    "processId": 101,
                    "injectedAllocations": 0 if lane == "aot" else 1,
                    "requestAttributedInjections": 0 if lane == "aot" else 1,
                    "allocationFailures": 0 if lane == "aot" else 1,
                    "allocationFailureEvents": 0 if lane == "aot" else 1,
                    "jitFailures": 0 if lane == "aot" else 1,
                }), encoding="utf-8")
                profiles.append((lane, profile))
                probes.append((lane, probe))
            with patch.object(MODULE.SERVICE, "verify_tier_profile", return_value={
                "requestTierEventAttribution": {"processReconciliation": "passed", "incomplete": False},
                "tiers": {"accounting": {"deoptimization": 0}},
            }):
                with self.assertRaisesRegex(ValueError, "different processes"):
                    MODULE.seal(profiles, probes, root / "report.json")
            self.assertFalse((root / "report.json").exists())


if __name__ == "__main__":
    unittest.main()
