"""Acceptance must reject plausible-looking but invalid HTTP responses."""
import importlib.util
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location(
    "service_correctness", ROOT / "scripts/checks/product/check_vj_service_correctness.py"
)
MODULE = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = MODULE
SPEC.loader.exec_module(MODULE)


class ResponseOracleTests(unittest.TestCase):
    def response(self, *, status=200, body=b'{"ok":true}', headers=None):
        return MODULE.Response("probe", status, headers if headers is not None else [
            ("Content-Type", "application/json; charset=utf-8")
        ], body)

    def validate(self, response, effect=lambda: True):
        return MODULE.validate_response(response, 200, lambda value: MODULE.json_equal(value, {"ok": True}),
                                        side_effect=effect)

    def test_validated_only_after_body_and_effect(self):
        response = self.response()
        self.assertFalse(response.validated)
        self.validate(response)
        self.assertTrue(response.validated)

    def test_numeric_boolean_and_duplicate_count_reject(self):
        for body in [b'{"ok":1}', b'{"ok":1.0}']:
            response = self.response(body=body)
            with self.assertRaises(MODULE.CheckFailure):
                self.validate(response)
            self.assertFalse(response.validated)
        response = self.response()
        self.validate(response)
        with self.assertRaises(MODULE.CheckFailure):
            self.validate(response)
        self.assertFalse(MODULE.json_equal([True], [1]))
        self.assertFalse(MODULE.json_equal({"a": True}, {"a": True, "b": 1}))

    def test_status_alone_cannot_pass(self):
        for response in [self.response(status=500), self.response(body=b'{"ok":false}'),
                         self.response(headers=[]), self.response(body=b"not json")]:
            with self.subTest(response=response), self.assertRaises(MODULE.CheckFailure):
                self.validate(response)
            self.assertFalse(response.validated)

    def test_duplicate_or_wrong_content_type_rejects(self):
        for headers in [[("Content-Type", "text/html")],
                        [("content-type", "application/json"), ("Content-Type", "application/json")],
                        [("content-type", "application/json; charset=latin-1")]]:
            response = self.response(headers=headers)
            with self.subTest(headers=headers), self.assertRaises(MODULE.CheckFailure):
                self.validate(response)
            self.assertFalse(response.validated)

    def test_invalid_json_constants_duplicate_keys_and_utf8_reject(self):
        for body in [b'{"ok":NaN}', b'{"ok":false,"ok":true}', b'{"ok":"\xff"}']:
            response = self.response(body=body)
            with self.subTest(body=body), self.assertRaises(MODULE.CheckFailure):
                MODULE.validate_response(response, 200, lambda _: True)
            self.assertFalse(response.validated)

    def test_side_effect_failure_never_counts(self):
        response = self.response()
        with self.assertRaises(MODULE.CheckFailure):
            self.validate(response, effect=lambda: False)
        self.assertFalse(response.validated)

    def test_completion_witness_requires_exact_identity_and_strict_order(self):
        event = {"metric": "cpp.http.request.completed", "value": 31,
                 "observed_unix_us": 100}
        self.assertEqual(MODULE.completion_before_reset([event], 31, 101), event)
        for identity, reset in [(30, 101), (31, 100), (31, 99), (True, 101), (31, None)]:
            self.assertIsNone(MODULE.completion_before_reset([event], identity, reset))
        for stamp in [True, None, "100", -1]:
            self.assertIsNone(MODULE.completion_before_reset(
                [{**event, "observed_unix_us": stamp}], 31, 101))
        self.assertIsNone(MODULE.completion_before_reset(
            [{**event, "metric": "cpp.http.request.aborted"}], 31, 101))

    def test_required_header_is_unique_and_exact(self):
        for headers in [[("content-type", "application/json")],
                        [("content-type", "application/json"), ("x-request-id", "wrong")],
                        [("content-type", "application/json"), ("x-request-id", "right"),
                         ("X-Request-ID", "right")]]:
            response = self.response(headers=headers)
            with self.subTest(headers=headers), self.assertRaises(MODULE.CheckFailure):
                MODULE.validate_response(response, 200, lambda _: True,
                                         required_headers={"x-request-id": "right"})
            self.assertFalse(response.validated)


class TierProfileOracleTests(unittest.TestCase):
    def setUp(self):
        self.profile = {
            "schema": "vj-component-cost/v5", "processId": 123, "borrowedCountersOverlapRootedBudget": True,
            "performanceScoresExcluded": True, "entryFunction": 0,
            "execution": {"checkedInstructions": 9, "nativeRuns": 2,
                          "nativeInstructions": 30, "nativeTraceCompletedInstructions": 5,
                          "nativeDirectCalls": 3, "nativeDirectCompletions": 1,
                          "nativeDirectFallbacks": 1, "nativeIndirectFallbacks": 2,
                          "nativeHandoffs": 4,
                          "rootedNativeEntryAttempts": {"baseline": 1, "jit": 1, "optimized": 0},
                          "checkedInstructionsByFunction": {"0": 9},
                          "nativeRunsByFunction": {"0": 2},
                          "nativeInstructionsByFunction": {"0": 30}},
            "functions": [{"id": 0, "nameHex": "main".encode().hex(),
                           "rootedTierAttempts": [1, 1, 0],
                           "borrowedTierAttempts": [0, 0, 0], "borrowedTierInstructions": [0, 0, 0],
                           "rootedTierInstructions": [10, 20, 0],
                           "nativeTraceAttempts": 1, "nativeTraceInstructions": 5}],
        }

    def verify(self):
        return MODULE.verify_tier_profile(self.profile, 123)

    def test_borrowed_work_is_a_separate_overlapping_target_view(self):
        self.profile["functions"].append({"id": 1, "nameHex": "helper".encode().hex(),
            "rootedTierAttempts": [0, 0, 0], "rootedTierInstructions": [0, 0, 0],
            "borrowedTierAttempts": [0, 1, 0], "borrowedTierInstructions": [0, 20, 0],
            "nativeTraceAttempts": 1, "nativeTraceInstructions": 15})
        self.profile["execution"]["nativeTraceCompletedInstructions"] = 20
        observation = self.verify()
        self.assertEqual(observation["tiers"]["jit"]["instructions"], 20)
        self.assertEqual(observation["tiers"]["borrowed"]["catalogs"]["jit"]["instructions"], 20)
        self.assertTrue(observation["tiers"]["borrowed"]["overlapsRootedBudget"])
        self.assertEqual(observation["functions"][1]["nativeInstructions"], 0)

    def test_borrowed_malformed_or_entryless_work_rejects(self):
        function = self.profile["functions"][0]
        for attempts, work in [([0, True, 0], [0, 0, 0]),
                               ([0, 0, 0], [0, 1, 0]),
                               ([0, 1], [0, 1, 0]),
                               ([0, 1, 0], [0, -1, 0])]:
            with self.subTest(attempts=attempts, work=work):
                function.update(borrowedTierAttempts=attempts, borrowedTierInstructions=work)
                with self.assertRaises(MODULE.CheckFailure):
                    self.verify()

    def test_actual_instructions_separate_from_attempts_and_publication(self):
        observation = self.verify()
        self.assertEqual(observation["tiers"]["jit"]["instructions"], 20)
        self.assertEqual(observation["tiers"]["trace"]["status"], "observed")
        self.profile["functions"][0]["rootedTierInstructions"] = [0, 0, 0]
        self.profile["functions"][0]["nativeTraceInstructions"] = 0
        self.profile["execution"]["nativeTraceCompletedInstructions"] = 0
        observation = self.verify()
        for tier in ["baseline", "jit", "optimized", "trace"]:
            self.assertEqual(observation["tiers"][tier]["status"], "not-observed")

    def test_boundary_accounting_keeps_fallback_and_deoptimization_unknown(self):
        observation = self.verify()
        accounting = observation["tiers"]["accounting"]
        self.assertEqual(accounting["fallbacks"], 3)
        self.assertEqual(accounting["nativeHandoffs"], 4)
        self.assertEqual(accounting["deoptimization"], "unknown")

        self.profile["execution"]["nativeDirectCompletions"] = 3
        with self.assertRaises(MODULE.CheckFailure):
            self.verify()

    def test_legacy_v5_profile_defaults_new_boundary_counters_to_zero(self):
        for key in ("nativeDirectCalls", "nativeDirectCompletions",
                    "nativeDirectFallbacks", "nativeIndirectFallbacks",
                    "nativeHandoffs"):
            self.profile["execution"].pop(key)
        accounting = self.verify()["tiers"]["accounting"]
        self.assertEqual(accounting["fallbacks"], 0)
        self.assertEqual(accounting["nativeHandoffs"], 0)
        self.assertEqual(accounting["deoptimization"], "unknown")

    def test_trace_instructions_require_a_trace_attempt_on_the_same_function(self):
        self.profile["functions"][0]["nativeTraceAttempts"] = 0
        with self.assertRaises(MODULE.CheckFailure):
            self.verify()

    def test_trace_attempts_cannot_exceed_native_entries(self):
        self.profile["functions"][0]["nativeTraceAttempts"] = 3
        with self.assertRaises(MODULE.CheckFailure):
            self.verify()

    def test_wrong_process_schema_and_performance_claim_reject(self):
        for key, value in [("processId", 124), ("processId", True),
                           ("schema", "vj-component-cost/v3"),
                           ("performanceScoresExcluded", False), ("entryFunction", 1)]:
            with self.subTest(key=key, value=value):
                previous = self.profile[key]
                self.profile[key] = value
                with self.assertRaises(MODULE.CheckFailure):
                    self.verify()
                self.profile[key] = previous

    def test_function_id_and_name_identity_reject(self):
        from copy import deepcopy
        base = deepcopy(self.profile)
        variants = [lambda p: p["functions"].append(deepcopy(p["functions"][0])),
                    lambda p: p["functions"][0].update(id=True),
                    lambda p: p["functions"][0].update(nameHex="zz"),
                    lambda p: p["execution"]["nativeRunsByFunction"].update({"1": 1}),
                    lambda p: p["execution"]["checkedInstructionsByFunction"].update({"00": 0})]
        for modify in variants:
            self.profile = deepcopy(base)
            modify(self.profile)
            with self.assertRaises(MODULE.CheckFailure):
                self.verify()

    def test_malformed_and_inconsistent_counts_reject(self):
        from copy import deepcopy
        base = deepcopy(self.profile)
        variants = [lambda p: p["functions"][0].update(rootedTierInstructions=[1, 2]),
                    lambda p: p["functions"][0].update(rootedTierAttempts=[True, 1, 0]),
                    lambda p: p["functions"][0].update(nativeTraceInstructions=-1),
                    lambda p: p["execution"].update(nativeInstructions=31),
                    lambda p: p["execution"].update(checkedInstructions=9.0),
                    lambda p: p["execution"].update(nativeTraceCompletedInstructions=6),
                    lambda p: p["execution"].update(nativeInstructions=1 << 64),
                    lambda p: p["execution"]["rootedNativeEntryAttempts"].update(jit=2)]
        for modify in variants:
            self.profile = deepcopy(base)
            modify(self.profile)
            with self.assertRaises(MODULE.CheckFailure):
                self.verify()

    def test_retained_profile_requires_matching_trace_and_clean_exit(self):
        import json
        from tempfile import TemporaryDirectory
        with TemporaryDirectory() as temporary:
            directory = Path(temporary)
            trace = [{"phase": phase, "trace_pid": 123} for phase in
                     ["source.parse", "cpp.checked-program-lowering"]]
            (directory / "trace.jsonl").write_text("".join(json.dumps(event) + "\n" for event in trace))
            (directory / "command.json").write_text(json.dumps({
                "pid": 123, "environment": {"VJ_COMPONENT_COST_PROFILE_FILE": str(directory / "cost.json")}}))
            (directory / "cost.json").write_text(json.dumps(self.profile))
            (directory / "exit.json").write_text(json.dumps({"exit": 0, "forced": False}))
            MODULE.verify_lane_trace(directory, "source", diagnostic_tiers=True)
            observation = json.loads((directory / "tier-observations.json").read_text())
            self.assertEqual(observation["evidenceSha256"]["cost.json"], MODULE.digest(directory / "cost.json"))
            for exit_record in [{"exit": 1, "forced": False}, {"exit": 0, "forced": True},
                                {"exit": False, "forced": False}]:
                (directory / "exit.json").write_text(json.dumps(exit_record))
                with self.assertRaises(MODULE.CheckFailure):
                    MODULE.verify_lane_trace(directory, "source", diagnostic_tiers=True)
            (directory / "exit.json").write_text(json.dumps({"exit": 0, "forced": False}))
            trace[0]["trace_pid"] = 124
            (directory / "trace.jsonl").write_text("".join(json.dumps(event) + "\n" for event in trace))
            with self.assertRaises(MODULE.CheckFailure):
                MODULE.verify_lane_trace(directory, "source", diagnostic_tiers=True)


if __name__ == "__main__":
    unittest.main()
