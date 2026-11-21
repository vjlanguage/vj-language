"""Contract tests for coordinated execution-tier coverage checks."""

from __future__ import annotations

import importlib.util
import contextlib
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch


CHECKER_PATH = Path(__file__).resolve().parents[2] / "scripts/checks/product/check_vj_tier_coverage.py"
SPEC = importlib.util.spec_from_file_location("vj_tier_coverage", CHECKER_PATH)
assert SPEC is not None and SPEC.loader is not None
CHECKER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CHECKER)


def lane_totals(*, source: int, program: int, aot: int) -> dict[str, dict[str, dict[str, int]]]:
    return {
        "source": {"optimized": {"instructions": source}},
        "program": {"optimized": {"instructions": program}},
        "aot": {"optimized": {"instructions": aot}},
    }


class LogicalOpcodeAttemptRatioTests(unittest.TestCase):
    def test_compares_checked_dispatch_with_native_attempts_not_budget_steps(self) -> None:
        lanes = {
            lane: {
                "typedSlot": {"instructions": 2},
                "baseline": {"opcodeAttempts": 4},
                "jit": {"opcodeAttempts": 1},
                "optimized": {"opcodeAttempts": 2},
                "trace": {"opcodeAttempts": 3},
            }
            for lane in ("source", "program", "aot")
        }
        result = CHECKER.typed_slot_native_opcode_attempts_by_lane(
            lanes, "validated-opcode-dispatch")
        source = result["source"]
        self.assertEqual(source["unit"], "logical-vj-opcode-attempt")
        self.assertEqual(source["nativeBaselineOpcodeAttempts"], 4)
        self.assertEqual(source["allNativeOpcodeAttempts"], 10)
        self.assertEqual(source["typedSlotToBaselineNative"], {
            "status": "computed", "numerator": 2, "denominator": 4,
            "fraction": "2/4", "ratioPercent": 50.0,
        })
        self.assertEqual(source["typedSlotToAllNative"]["fraction"], "2/10")
        self.assertEqual(source["typedSlotToAllNative"]["ratioPercent"], 20.0)

    def test_does_not_compare_different_typed_slot_units_or_missing_native_counts(self) -> None:
        lanes = {
            lane: {
                "typedSlot": {"instructions": 2},
                "baseline": {"opcodeAttempts": 4},
                "jit": {"opcodeAttempts": 1},
                "optimized": {"opcodeAttempts": 2},
                "trace": {"opcodeAttempts": None},
            }
            for lane in ("source", "program", "aot")
        }
        result = CHECKER.typed_slot_native_opcode_attempts_by_lane(
            lanes, "schema-specific-checked-counter:v30")
        self.assertEqual(result["source"]["status"], "unknown")
        self.assertIsNone(result["source"]["typedSlotToBaselineNative"])

    def test_zero_native_attempt_denominator_is_not_reported_as_a_ratio(self) -> None:
        lanes = {
            lane: {
                "typedSlot": {"instructions": 0},
                "baseline": {"opcodeAttempts": 0},
                "jit": {"opcodeAttempts": 0},
                "optimized": {"opcodeAttempts": 0},
                "trace": {"opcodeAttempts": 0},
            }
            for lane in ("source", "program", "aot")
        }
        result = CHECKER.typed_slot_native_opcode_attempts_by_lane(
            lanes, "validated-opcode-dispatch")
        self.assertEqual(result["source"]["typedSlotToBaselineNative"]["status"],
                         "not-observed")
        self.assertIsNone(result["source"]["typedSlotToBaselineNative"]["ratioPercent"])


class OptimizedLaneCoverageTests(unittest.TestCase):
    def test_v39_async_resume_owner_attribution_reconciles_process_total(self) -> None:
        request_events = {
            "traceAsyncResumeObservationsReconciliation": "passed",
            "traceAsyncResumeOwnerAttributionReconciliation": "passed",
            "traceAsyncResumeOwnerAttributionDrops": 0,
            "traceAsyncResumeObservations": 5,
            "traceAsyncResumeOwnerObservations": [
                {"ownerId": 1, "function": 186, "observations": 3},
                {"ownerId": 2, "function": 186, "observations": 2},
            ],
        }
        rows, total = CHECKER.validate_async_resume_owner_attribution(
            request_events, "profile")
        self.assertEqual(len(rows), 2)
        self.assertEqual(total, 5)

        request_events["traceAsyncResumeOwnerObservations"].append("malformed")
        with self.assertRaisesRegex(SystemExit, "malformed async-resume tier-owner rows"):
            CHECKER.validate_async_resume_owner_attribution(request_events, "profile")

        request_events["traceAsyncResumeOwnerObservations"] = [
            {"ownerId": 1, "function": 186, "observations": 4},
        ]
        with self.assertRaisesRegex(SystemExit, "differ from process total"):
            CHECKER.validate_async_resume_owner_attribution(request_events, "profile")


class ProfileSchemaCapabilityTests(unittest.TestCase):
    def test_v50_uses_current_profile_capabilities_instead_of_skipping_validation(self) -> None:
        schema = "vj-component-cost/v50"
        self.assertTrue(CHECKER.profile_schema_at_least(schema, 30))
        self.assertTrue(CHECKER.profile_schema_at_least(schema, 43))
        self.assertFalse(CHECKER.profile_schema_at_least("vj-component-cost/v42", 43))
        self.assertFalse(CHECKER.profile_schema_at_least("unknown", 30))

        typed_slot = {
            "attempts": 2, "instructions": 3,
            "attemptUnit": "checked-advance-slice-with-dispatch",
            "instructionUnit": "validated-opcode-dispatch",
            "opcodeAttempts": None, "completedInstructions": None,
            "completionUnit": None, "opcodeInstructions": {"13": 2, "15": 1},
        }
        self.assertEqual(CHECKER.validate_typed_slot_counters(typed_slot, "v50", schema),
                         "validated-opcode-dispatch")
        malformed_typed_slot = {**typed_slot, "opcodeInstructions": {"13": 2}}
        with self.assertRaisesRegex(SystemExit, "do not reconcile"):
            CHECKER.validate_typed_slot_counters(malformed_typed_slot, "v50", schema)

        memory_record = {
            "profileSchema": schema,
            "candidateGeneration": {
                "submitted": 1, "published": 1,
                "memory": {
                    "completedAttempts": 1, "peakReservedBytes": 100,
                    "quotaBytes": 128, "ownerPeakReservedBytes": 60,
                    "maxOwnerReservedBytesAfterAttempt": 20,
                },
            },
        }
        self.assertIsNotNone(CHECKER.validate_candidate_generation_memory(memory_record, "v50"))
        memory_record["candidateGeneration"]["memory"]["ownerPeakReservedBytes"] = 101
        with self.assertRaisesRegex(SystemExit, "owner-local candidate memory high-water"):
            CHECKER.validate_candidate_generation_memory(memory_record, "v50")

    def test_v50_request_trace_and_async_jit_attribution_are_not_silently_skipped(self) -> None:
        observation = {
            "profileSchema": "vj-component-cost/v50",
            "tiers": {
                "trace": {"attempts": 1, "instructions": 1,
                          "completedInstructions": 1, "exits": 1},
                "accounting": {"traceExitReasons": {"0": 1}},
            },
            "requestTierEventAttribution": {
                "entries": [{"traceAttempts": 1, "traceCompletedInstructions": 1,
                             "traceExits": 1, "traceExitReasonsKnown": True,
                             "traceExitReasons": {"0": 1}}],
                "unattributed": {"traceAttempts": 0, "traceCompletedInstructions": 0,
                                 "traceExits": 0, "traceExitReasonsKnown": True,
                                 "traceExitReasons": {}},
            },
            "asyncJitCompilationAttribution": {
                "incomplete": False, "droppedEntries": 0, "entries": [],
            },
        }
        CHECKER.reconcile_request_trace_attribution(observation, "v50")
        malformed_trace = json.loads(json.dumps(observation))
        malformed_trace["requestTierEventAttribution"]["entries"][0]["traceAttempts"] = 2
        with self.assertRaisesRegex(SystemExit, "differ from process totals"):
            CHECKER.reconcile_request_trace_attribution(malformed_trace, "v50")

        malformed_jit = json.loads(json.dumps(observation))
        malformed_jit["asyncJitCompilationAttribution"]["incomplete"] = True
        with self.assertRaisesRegex(SystemExit, "async JIT request attribution is incomplete"):
            CHECKER.reconcile_async_jit_lifecycle(malformed_jit, {
                "attempts": 0, "failures": 0, "submissions": 0, "publications": 0,
                "retirements": 0, "ticketlessAttempts": 0, "ticketlessFailures": 0,
                "ticketlessSubmissions": 0, "ticketlessPublications": 0,
                "ticketlessRetirements": 0,
            }, "v50")
        lifecycle = {
            "attempts": 0, "failures": 0, "submissions": 0, "publications": 0,
            "retirements": 0, "ticketlessAttempts": 0, "ticketlessFailures": 0,
            "ticketlessSubmissions": 0, "ticketlessPublications": 0,
            "ticketlessRetirements": 0,
        }
        result = CHECKER.reconcile_async_jit_lifecycle(observation, lifecycle, "v50")
        self.assertEqual(result["status"], "passed")

    def test_v39_uses_current_typed_slot_schema(self) -> None:
        self.assertTrue(CHECKER.profile_schema_at_least("vj-component-cost/v39", 30))
        self.assertTrue(CHECKER.profile_schema_at_least("vj-component-cost/v40", 30))
        self.assertTrue(CHECKER.profile_schema_at_least("vj-component-cost/v41", 30))

    def test_v36_candidate_memory_high_water_must_fit_quota_without_assuming_completion(self) -> None:
        record = {
            "profileSchema": "vj-component-cost/v36",
            "candidateGeneration": {
                "submitted": 3,
                "published": 2,
                "memory": {"completedAttempts": 3, "peakReservedBytes": 4096,
                           "quotaBytes": 4096},
            },
        }
        self.assertEqual(
            CHECKER.validate_candidate_generation_memory(record, "profile"),
            record["candidateGeneration"]["memory"],
        )
        record["candidateGeneration"]["memory"]["peakReservedBytes"] += 1
        with self.assertRaisesRegex(SystemExit, "high-water exceeds or lacks its quota"):
            CHECKER.validate_candidate_generation_memory(record, "profile")

        pending = {
            "profileSchema": "vj-component-cost/v39",
            "candidateGeneration": {
                "submitted": 1, "published": 0,
                "memory": {"completedAttempts": 0, "peakReservedBytes": 4096,
                           "quotaBytes": 8192},
            },
        }
        self.assertEqual(CHECKER.validate_candidate_generation_memory(
            pending, "pending-profile"), pending["candidateGeneration"]["memory"])

        post_attempt = {
            "profileSchema": "vj-component-cost/v41",
            "candidateGeneration": {
                "submitted": 1, "published": 1,
                "memory": {"completedAttempts": 1, "peakReservedBytes": 4096,
                           "maxOwnerReservedBytesAfterAttempt": 3072, "quotaBytes": 8192},
            },
        }
        self.assertEqual(CHECKER.validate_candidate_generation_memory(
            post_attempt, "post-attempt-profile"), post_attempt["candidateGeneration"]["memory"])
        post_attempt["candidateGeneration"]["memory"]["maxOwnerReservedBytesAfterAttempt"] = 8193
        with self.assertRaisesRegex(SystemExit, "post-attempt candidate owner reservation"):
            CHECKER.validate_candidate_generation_memory(post_attempt, "post-attempt-profile")

        incomplete = {
            "profileSchema": "vj-component-cost/v36",
            "candidateGeneration": {
                "submitted": 1, "published": 0,
                "memory": {"completedAttempts": 0, "peakReservedBytes": 8192, "quotaBytes": 0},
            },
        }
        with self.assertRaisesRegex(SystemExit, "high-water exceeds or lacks its quota"):
            CHECKER.validate_candidate_generation_memory(incomplete, "incomplete-profile")

    def test_v43_candidate_owner_peak_is_separate_from_shared_budget_peak(self) -> None:
        record = {
            "profileSchema": "vj-component-cost/v43",
            "candidateGeneration": {
                "submitted": 1,
                "published": 1,
                "memory": {
                    "completedAttempts": 1,
                    "peakReservedBytes": 100,
                    "ownerPeakReservedBytes": 60,
                    "maxOwnerReservedBytesAfterAttempt": 20,
                    "quotaBytes": 128,
                },
            },
        }
        self.assertEqual(
            CHECKER.validate_candidate_generation_memory(record, "profile"),
            record["candidateGeneration"]["memory"],
        )
        record["candidateGeneration"]["memory"]["ownerPeakReservedBytes"] = 101
        with self.assertRaisesRegex(SystemExit, "owner-local candidate memory high-water"):
            CHECKER.validate_candidate_generation_memory(record, "profile")

    def test_legacy_profile_does_not_claim_candidate_memory_measurement(self) -> None:
        self.assertIsNone(CHECKER.validate_candidate_generation_memory(
            {"profileSchema": "vj-component-cost/v35"}, "legacy-profile"))

    def test_v32_trace_request_and_unattributed_counts_match_process_totals(self) -> None:
        record = {
            "profileSchema": "vj-component-cost/v33",
            "tiers": {
                "trace": {"attempts": 2, "instructions": 5,
                          "completedInstructions": 5, "exits": 2},
                "accounting": {"traceExitReasons": {"0": 1, "2": 1}},
            },
            "requestTierEventAttribution": {
                "processReconciliation": "passed",
                "entries": [{"traceAttempts": 1, "traceCompletedInstructions": 2,
                             "traceExits": 1, "traceExitReasonsKnown": True,
                             "traceExitReasons": {"0": 1}}],
                "unattributed": {"traceAttempts": 1, "traceCompletedInstructions": 3,
                                 "traceExits": 1, "traceExitReasonsKnown": True,
                                 "traceExitReasons": {"2": 1}},
            },
        }
        CHECKER.reconcile_request_trace_attribution(record, "profile")

        # A stale upstream marker cannot hide a request/process mismatch.
        record["requestTierEventAttribution"]["entries"][0]["traceAttempts"] = 0
        with self.assertRaisesRegex(SystemExit, "request and unattributed traceAttempts"):
            CHECKER.reconcile_request_trace_attribution(record, "profile")

        attribution = record["requestTierEventAttribution"]
        evicted = attribution["entries"].pop()
        evicted["traceAttempts"] = 1
        attribution.update(evicted=evicted, droppedEntries=1)
        CHECKER.reconcile_request_trace_attribution(record, "profile")
        attribution["evictedAggregateIncomplete"] = True
        with self.assertRaisesRegex(SystemExit, "incomplete request trace retention"):
            CHECKER.reconcile_request_trace_attribution(record, "profile")

    def test_async_jit_ticket_and_ticketless_lifecycle_reconcile(self) -> None:
        observation = {
            "profileSchema": "vj-component-cost/v39",
            "asyncJitCompilationAttribution": {
                "schema": "vj.async-jit-request-events/v1",
                "incomplete": False,
                "droppedEntries": 0,
                "entries": [
                    {"attempts": 1, "failures": 1, "state": "settled-failure",
                     "failureCategories": {"no-profitable-version": 1}},
                    {"attempts": 1, "failures": 0, "state": "published",
                     "failureCategories": {}},
                ],
            },
        }
        lifecycle = {
            "attempts": 3, "ticketlessAttempts": 1,
            "failures": 2, "ticketlessFailures": 1,
            "submissions": 0, "ticketlessSubmissions": 0,
            "publications": 1, "ticketlessPublications": 0,
            "retirements": 0, "ticketlessRetirements": 0,
        }
        result = CHECKER.reconcile_async_jit_lifecycle(observation, lifecycle, "profile")
        self.assertEqual(result["status"], "passed")
        self.assertEqual(result["ticketlessAttempts"], 1)
        self.assertEqual(result["ticketlessFailures"], 1)
        observation["profileSchema"] = "vj-component-cost/v40"
        self.assertEqual(CHECKER.reconcile_async_jit_lifecycle(
            observation, lifecycle, "profile")["status"], "passed")

        mismatched = dict(lifecycle, ticketlessFailures=0)
        with self.assertRaisesRegex(SystemExit, "do not reconcile with tickets"):
            CHECKER.reconcile_async_jit_lifecycle(observation, mismatched, "profile")

    def test_typed_slot_slice_attempts_and_dispatch_opcodes_reconcile(self) -> None:
        counters = {
            "attempts": 2,
            "attemptUnit": "checked-advance-slice-with-dispatch",
            "instructions": 3,
            "instructionUnit": "checked-dispatch-steps",
            "opcodeAttempts": None,
            "completedInstructions": None,
            "completionUnit": None,
            "opcodeInstructions": {"13": 2, "14": 1},
        }
        CHECKER.validate_typed_slot_counters(counters, "profile", "vj-component-cost/v31")

        mismatched_unit = dict(counters, attemptUnit="checked-dispatch-attempt")
        with self.assertRaisesRegex(SystemExit, "invalid typedSlot attempt unit"):
            CHECKER.validate_typed_slot_counters(mismatched_unit, "profile", "vj-component-cost/v31")

        mismatched_opcodes = dict(counters, opcodeInstructions={"13": 1})
        with self.assertRaisesRegex(SystemExit, "opcode counts do not reconcile"):
            CHECKER.validate_typed_slot_counters(mismatched_opcodes, "profile", "vj-component-cost/v31")

        impossible_attempts = dict(counters, attempts=4)
        with self.assertRaisesRegex(SystemExit, "attempts exceed dispatch steps"):
            CHECKER.validate_typed_slot_counters(impossible_attempts, "profile", "vj-component-cost/v31")

    def test_v33_typed_slot_counters_use_current_checked_slice_contract(self) -> None:
        counters = {
            "attempts": 1,
            "attemptUnit": "checked-advance-slice-with-dispatch",
            "instructions": 2,
            "instructionUnit": "checked-dispatch-steps",
            "opcodeAttempts": None,
            "completedInstructions": None,
            "completionUnit": None,
            "opcodeInstructions": {"13": 2},
        }
        CHECKER.validate_typed_slot_counters(counters, "profile", "vj-component-cost/v33")

        malformed = dict(counters, opcodeInstructions={"13": 1})
        with self.assertRaisesRegex(SystemExit, "opcode counts do not reconcile"):
            CHECKER.validate_typed_slot_counters(malformed, "profile", "vj-component-cost/v33")

    def test_v34_typed_slot_counters_require_explicit_dispatch_unit(self) -> None:
        counters = {
            "attempts": 1,
            "attemptUnit": "checked-advance-slice-with-dispatch",
            "instructions": 2,
            "instructionUnit": "validated-opcode-dispatch",
            "opcodeAttempts": None,
            "completedInstructions": None,
            "completionUnit": None,
            "opcodeInstructions": {"13": 2},
        }
        CHECKER.validate_typed_slot_counters(counters, "profile", "vj-component-cost/v34")
        CHECKER.validate_typed_slot_counters(counters, "profile", "vj-component-cost/v35")
        CHECKER.validate_typed_slot_counters(counters, "profile", "vj-component-cost/v36")
        with self.assertRaisesRegex(SystemExit, "instruction unit"):
            CHECKER.validate_typed_slot_counters(
                dict(counters, instructionUnit="schema-specific-checked-counter"),
                "profile", "vj-component-cost/v34")

    def test_typed_slot_rejects_inferred_native_completion_fields(self) -> None:
        counters = {
            "attempts": 1,
            "attemptUnit": "checked-advance-slice-with-dispatch",
            "instructions": 2,
            "instructionUnit": "validated-opcode-dispatch",
            "opcodeAttempts": None,
            "completedInstructions": None,
            "completionUnit": None,
            "opcodeInstructions": {"13": 2},
        }
        for field, unsupported_value in (
            ("opcodeAttempts", 2),
            ("completedInstructions", 2),
            ("completionUnit", "native-opcode-commit"),
        ):
            with self.subTest(field=field):
                with self.assertRaisesRegex(
                    SystemExit, "must not infer native opcode attempts or completions"
                ):
                    CHECKER.validate_typed_slot_counters(
                        dict(counters, **{field: unsupported_value}),
                        "profile", "vj-component-cost/v34",
                    )

    def test_legacy_typed_slot_unit_stays_schema_specific(self) -> None:
        counters = {
            "attempts": 1,
            "attemptUnit": "checked-advance-slice-with-dispatch",
            "instructions": 2,
            "instructionUnit": "schema-specific-checked-counter",
            "opcodeAttempts": None,
            "completedInstructions": None,
            "completionUnit": None,
            "opcodeInstructions": {"13": 2},
        }
        self.assertEqual(
            CHECKER.validate_typed_slot_counters(counters, "profile", "vj-component-cost/v33"),
            "schema-specific-checked-counter:vj-component-cost/v33")

        with self.assertRaisesRegex(SystemExit, "legacy typedSlot instruction unit"):
            CHECKER.validate_typed_slot_counters(
                dict(counters, instructionUnit="validated-opcode-dispatch"),
                "profile", "vj-component-cost/v33")

    def test_cross_schema_typed_slot_aggregate_is_rejected(self) -> None:
        units = {
            "validated-opcode-dispatch",
            "schema-specific-checked-counter:vj-component-cost/v33",
        }
        with self.assertRaisesRegex(SystemExit, "mixed checked-counter schemas"):
            CHECKER.comparable_typed_slot_unit(units)

    def test_unversioned_profile_prevents_claiming_aggregate_unit(self) -> None:
        self.assertIsNone(CHECKER.comparable_typed_slot_unit({
            "schema-specific-checked-counter:vj-component-cost/v33", None}))

    def test_trace_thresholds_are_values_and_repeat_events_are_counted(self) -> None:
        accounting = {"directCalls": 0, "directCompletions": 0, "directFallbacks": 0,
                      "indirectFallbacks": 0, "fallbacks": 0, "nativeHandoffs": 0,
                      "deoptimization": 0}
        with tempfile.TemporaryDirectory() as directory:
            for number, lane in enumerate(("source", "program", "aot"), 1):
                tiers = {name: {"attempts": 1, "instructions": 2, "completedInstructions": 2}
                         for name in CHECKER.REQUIRED_TIERS}
                tiers["trace"]["exits"] = 1
                tiers["borrowed"] = {"overlapsRootedBudget": True, "catalogs": {
                    name: {"attempts": 0, "instructions": 0, "completedInstructions": 0}
                    for name in ("baseline", "jit", "optimized")}}
                tiers["accounting"] = accounting
                request_events = {"schema": "vj.request-tier-events/v1", "incomplete": False,
                                  "processReconciliation": "passed", "unresolvedEvents": [], "entries": [{
                                      "deoptimizations": 1, "nativeHandoffs": 2,
                                      "traceAttempts": 1, "traceExits": 1,
                                      "directFallbacks": 1, "indirectFallbacks": 0,
                                      "checkedNativeCallFallbacks": 0,
                                      "checkedNativeCallFallbackReasons": {},
                                  }]}
                lane_dir = Path(directory) / lane
                lane_dir.mkdir()
                (lane_dir / "tier-observations.json").write_text(json.dumps({
                    "lane": lane, "processId": number, "entryFunction": 0, "tiers": tiers,
                    "requestTierEventAttribution": request_events,
                }))

            trace = Path(directory) / "source" / "trace.jsonl"
            trace_events = [
                json.dumps({"phase": "cpp.component-tier.trace-backedge-threshold"}),
                json.dumps({"phase": "cpp.component-tier.trace-backedge-threshold.value.64"}),
                json.dumps({"kind": "repeat", "count": 3,
                            "phase": "cpp.component-tier.trace-backedge-threshold"}),
                json.dumps({"phase": "cpp.component-tier.trace-async-resume-threshold"}),
                json.dumps({"phase": "cpp.component-tier.trace-async-resume-threshold.value.32"}),
                json.dumps({"phase": "cpp.component-tier.trace-feedback-threshold"}),
                json.dumps({"phase": "cpp.component-tier.trace-feedback-threshold.value.128"}),
                json.dumps({"kind": "repeat", "count": 3,
                            "phase": "cpp.component-tier.trace-backedge-threshold.function.total"}),
                json.dumps({"phase": "cpp.component-tier.trace-backedge-threshold.function.total"}),
                json.dumps({"phase": "cpp.component-tier.trace-async-resume-threshold.function.total"}),
                json.dumps({"phase": "cpp.component-tier.trace-feedback-threshold.function.total"}),
                json.dumps({"kind": "repeat", "count": 3, "duration_ms": 0.5,
                            "phase": "cpp.component-tier.jit-compile-duration"}),
                json.dumps({"kind": "duration-summary", "sample_count": 3,
                            "duration_ms": 4.0, "duration_sum_ms": 4.0,
                            "duration_min_ms": 1.0, "duration_max_ms": 2.0,
                            "phase": "cpp.component-tier.jit-compile-duration"}),
                json.dumps({"kind": "duration-summary", "sample_count": 2,
                            "duration_ms": 10.0, "duration_sum_ms": 10.0,
                            "duration_min_ms": 4.0, "duration_max_ms": 6.0,
                            "phase": "cpp.component-tier.jit-compile-failed-duration"}),
                json.dumps({"kind": "repeat", "count": 6,
                            "phase": "cpp.component-tier.jit-published.function.total"}),
                json.dumps({"kind": "repeat", "count": 2,
                            "phase": "cpp.component-tier.jit-failed.function.total"}),
                json.dumps({"kind": "repeat", "count": 2,
                            "phase": "cpp.component-tier.trace-published"}),
            ]
            trace.write_text("\n".join(json.dumps(dict(json.loads(event), trace_pid=1))
                                       for event in trace_events) + "\n")
            source_observation_path = Path(directory) / "source" / "tier-observations.json"
            source_observation = json.loads(source_observation_path.read_text())
            source_observation["profileSchema"] = "vj-component-cost/v30"
            source_observation["tiers"]["typedSlot"].update({
                "attemptUnit": "checked-advance-slice-with-dispatch",
                "instructionUnit": "checked-dispatch-steps",
                "opcodeAttempts": None,
                "completedInstructions": None,
                "completionUnit": None,
                "opcodeInstructions": {"0": 2},
            })
            source_observation["tiers"]["accounting"]["checkedNativeCallFallbacks"] = 0
            source_observation["tiers"]["accounting"]["checkedNativeCallFallbackReasons"] = {}
            request_attribution_entry = source_observation["requestTierEventAttribution"]["entries"][0]
            request_attribution_entry["checkedNativeCallFallbacks"] = 0
            request_attribution_entry["checkedNativeCallFallbackReasons"] = {}
            promotion_events = {
                "nativePromotion": 0, "jitFeedbackThreshold": 0,
                "optimizedFeedbackThreshold": 0, "traceFeedbackThreshold": 1,
                "traceBackedgeThreshold": 4, "traceAsyncResumeThreshold": 1,
            }
            request_attribution = source_observation["requestTierEventAttribution"]
            request_attribution["processPromotionEvents"] = promotion_events
            request_attribution["promotionEventsReconciliation"] = "passed"
            source_observation_path.write_text(json.dumps(source_observation))
            output = io.StringIO()
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(output):
                self.assertEqual(CHECKER.main(), 0)
            result = json.loads(output.getvalue())
            self.assertIsNone(result["typedSlotInstructionUnit"])
            self.assertIsNone(result["tierTotals"]["typedSlot"]["instructions"])
            self.assertIsNone(result["tierTotalsByLane"]["source"]["typedSlot"]["instructions"])
            self.assertIn("checked advance calls", result["counterSemantics"]["typedSlot"]["attempts"])
            events = result["promotionAndTraceEventsByLane"]["source"]
            self.assertEqual(events["status"], "observed")
            for lane in ("program", "aot"):
                missing = result["promotionAndTraceEventsByLane"][lane]
                self.assertEqual(missing["status"], "unknown")
                self.assertEqual(missing["traceFiles"], 0)
                self.assertIsNone(missing["nativeOptimizedPublishedEvents"])
                self.assertIsNone(missing["durationAccounting"])
            self.assertFalse(result["requestEventAttributionComplete"])
            self.assertEqual(
                result["requestEventAttributionByLane"]["source"]["promotionEventsByType"],
                promotion_events,
            )
            self.assertEqual(events["requestPromotionEventProfilesReconciled"], 1)
            self.assertEqual(result["requestEventAttributionByLane"]["source"]["deoptimizations"], 1)
            self.assertEqual(events["traceBackedgeThresholdEvents"], 4)
            self.assertEqual(events["traceBackedgeThresholdValues"], [64])
            self.assertEqual(events["traceAsyncResumeThresholdEvents"], 1)
            self.assertEqual(events["traceAsyncResumeThresholdValues"], [32])
            self.assertEqual(events["tracePromotionThresholdEvents"], 1)
            self.assertEqual(events["tracePromotionThresholdValues"], [128])
            self.assertEqual(events["tracePublishedEvents"], 2)
            self.assertEqual(events["durationAccounting"]["traceCompile"]["events"], 2)
            self.assertEqual(events["durationAccounting"]["traceCompile"]["durationRecords"], 0)
            self.assertEqual(events["durationAccounting"]["traceCompile"]["unmeasuredRepeatedEvents"], 2)
            self.assertFalse(events["durationAccounting"]["traceCompile"]["complete"])
            self.assertEqual(events["observedDurationsMs"]["traceCompile"], 0)
            self.assertEqual(events["jitCompileDurationEvents"], 6)
            self.assertEqual(events["durationAccounting"]["jitCompile"]["measuredSamples"], 4)
            self.assertEqual(events["durationAccounting"]["jitCompile"]["unmeasuredRepeatedEvents"], 2)
            self.assertFalse(events["durationAccounting"]["jitCompile"]["complete"])
            self.assertEqual(events["durationAccounting"]["jitCompile"]["durationRecords"], 2)
            self.assertEqual(events["durationAccounting"]["jitCompile"]["minimumMs"], 0.5)
            self.assertEqual(events["durationAccounting"]["jitCompile"]["maximumMs"], 2.0)
            self.assertEqual(events["observedDurationsMs"]["jitCompile"], 4.5)
            self.assertEqual(events["jitCompileFailedDurationEvents"], 2)
            self.assertEqual(events["durationAccounting"]["jitCompileFailed"]["events"], 2)
            self.assertEqual(events["durationAccounting"]["jitCompileFailed"]["durationRecords"], 1)
            self.assertEqual(events["durationAccounting"]["jitCompileFailed"]["measuredSamples"], 2)
            self.assertTrue(events["durationAccounting"]["jitCompileFailed"]["complete"])
            self.assertEqual(events["durationAccounting"]["jitCompileFailed"]["minimumMs"], 4.0)
            self.assertEqual(events["durationAccounting"]["jitCompileFailed"]["maximumMs"], 6.0)
            self.assertEqual(events["observedDurationsMs"]["jitCompileFailed"], 10.0)
            self.assertTrue(result["fallbackAndDeoptimizationByLane"]["source"]["checkedNativeCallFallbacksKnown"])
            self.assertEqual(result["fallbackAndDeoptimizationByLane"]["source"]["checkedNativeCallFallbacks"], 0)
            mismatched_observation = json.loads(source_observation_path.read_text())
            mismatched_observation["requestTierEventAttribution"]["processPromotionEvents"]["traceBackedgeThreshold"] = 3
            source_observation_path.write_text(json.dumps(mismatched_observation))
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaisesRegex(SystemExit, "request promotion triggers differ"):
                    CHECKER.main()
            source_observation_path.write_text(json.dumps(source_observation))
            malformed_events = list(trace_events)
            malformed_events.append(json.dumps({
                "kind": "duration-summary", "sample_count": 2,
                "duration_ms": 3.0, "duration_sum_ms": 3.0,
                "duration_min_ms": 2.0, "duration_max_ms": 1.0,
                "phase": "cpp.component-tier.jit-compile-failed-duration",
            }))
            trace.write_text("\n".join(json.dumps(dict(json.loads(event), trace_pid=1))
                                       for event in malformed_events) + "\n")
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaisesRegex(SystemExit, "invalid lifecycle duration summary"):
                    CHECKER.main()
            trace.write_text("\n".join(json.dumps(dict(json.loads(event), trace_pid=1))
                                       for event in trace_events) + "\n")
            mismatched_jit_events = []
            for event in trace_events:
                record = json.loads(event)
                if record.get("phase") == "cpp.component-tier.jit-published.function.total":
                    record["count"] = 5
                mismatched_jit_events.append(json.dumps(record))
            trace.write_text("\n".join(json.dumps(dict(json.loads(event), trace_pid=1))
                                       for event in mismatched_jit_events) + "\n")
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaisesRegex(SystemExit, "JIT publication count differs"):
                    CHECKER.main()
            trace.write_text("\n".join(json.dumps(dict(json.loads(event), trace_pid=1))
                                       for event in trace_events) + "\n")
            profile_path = Path(directory) / "source" / "tier-observations.json"
            updated = json.loads(profile_path.read_text())
            updated["profileSchema"] = "vj-component-cost/v28"
            updated["tiers"]["accounting"]["checkedNativeCallFallbacks"] = 2
            updated["requestTierEventAttribution"]["entries"][0]["checkedNativeCallFallbacks"] = 1
            profile_path.write_text(json.dumps(updated))
            updated_output = io.StringIO()
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(updated_output):
                self.assertEqual(CHECKER.main(), 0)
            updated_result = json.loads(updated_output.getvalue())
            self.assertEqual(updated_result["fallbackAndDeoptimizationByLane"]["source"]["checkedNativeCallFallbacks"], 2)
            self.assertTrue(updated_result["fallbackAndDeoptimizationByLane"]["source"]["checkedNativeCallFallbacksKnown"])
            self.assertEqual(updated_result["requestEventAttributionByLane"]["source"]["checkedNativeCallFallbacks"], 1)
            updated["profileSchema"] = "vj-component-cost/v29"
            updated["tiers"]["accounting"]["checkedNativeCallFallbackReasons"] = {"2": 2}
            updated["requestTierEventAttribution"]["entries"][0]["checkedNativeCallFallbackReasons"] = {"2": 1}
            reason_output = io.StringIO()
            profile_path.write_text(json.dumps(updated))
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(reason_output):
                self.assertEqual(CHECKER.main(), 0)
            reason_result = json.loads(reason_output.getvalue())
            self.assertEqual(
                reason_result["fallbackAndDeoptimizationByLane"]["source"]["checkedNativeCallFallbackReasons"],
                {"2": 2},
            )
            self.assertEqual(
                reason_result["requestEventAttributionByLane"]["source"]["checkedNativeCallFallbackReasons"],
                {"2": 1},
            )
            invalid_v29 = json.loads(profile_path.read_text())
            invalid_v29["tiers"]["accounting"]["checkedNativeCallFallbackReasons"] = {"4": 1}
            profile_path.write_text(json.dumps(invalid_v29))
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaisesRegex(SystemExit, "invalid checked native call fallback reasons"):
                    CHECKER.main()
            updated["profileSchema"] = "vj-component-cost/v28"
            invalid_v28 = json.loads(profile_path.read_text())
            invalid_v28["tiers"]["accounting"].pop("checkedNativeCallFallbacks")
            profile_path.write_text(json.dumps(invalid_v28))
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaisesRegex(SystemExit, "missing checked native call fallback accounting"):
                    CHECKER.main()
            profile_path.write_text(json.dumps(updated))

            duplicate_dir = Path(directory) / "source" / "duplicate"
            duplicate_dir.mkdir()
            duplicate = duplicate_dir / "tier-observations.json"
            duplicate.write_text((Path(directory) / "source" / "tier-observations.json").read_text())
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaisesRegex(SystemExit, "duplicate process identity"):
                    CHECKER.main()
            duplicate.unlink()
            duplicate_dir.rmdir()

            trace.write_text(json.dumps({"phase": "cpp.component-tier.trace-published", "trace_pid": 99}) + "\n")
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaisesRegex(SystemExit, "different processes"):
                    CHECKER.main()
            trace.write_text("")
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaisesRegex(SystemExit, "trace is empty"):
                    CHECKER.main()

            record_path = Path(directory) / "source" / "tier-observations.json"
            record = json.loads(record_path.read_text())
            record["requestTierEventAttribution"]["incomplete"] = True
            record_path.write_text(json.dumps(record))
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaisesRegex(SystemExit, "request tier events are incomplete"):
                    CHECKER.main()

    def test_requires_optimized_instructions_in_source_and_program(self) -> None:
        CHECKER.require_source_program_optimized(lane_totals(source=1, program=1, aot=100))

    def test_aot_optimized_work_cannot_mask_source_program_gaps(self) -> None:
        with self.assertRaisesRegex(SystemExit, "source lane has no optimized instructions"):
            CHECKER.require_source_program_optimized(lane_totals(source=0, program=1, aot=100))
        with self.assertRaisesRegex(SystemExit, "program lane has no optimized instructions"):
            CHECKER.require_source_program_optimized(lane_totals(source=1, program=0, aot=100))

    def test_coverage_does_not_promote_legacy_dispatch_counts_to_completions(self) -> None:
        accounting = {"directCalls": 0, "directCompletions": 0, "directFallbacks": 0,
                      "indirectFallbacks": 0, "fallbacks": 0, "nativeHandoffs": 0,
                      "deoptimization": 0}
        with tempfile.TemporaryDirectory() as directory:
            for number, lane in enumerate(("source", "program", "aot"), 1):
                tiers = {name: {"attempts": 1, "instructions": 2, "completedInstructions": 2}
                         for name in CHECKER.REQUIRED_TIERS}
                tiers["trace"]["exits"] = 1
                tiers["borrowed"] = {"overlapsRootedBudget": True, "catalogs": {
                    name: {"attempts": 0, "instructions": 0, "completedInstructions": 0}
                    for name in ("baseline", "jit", "optimized")}}
                tiers["accounting"] = accounting
                path = Path(directory) / lane / "tier-observations.json"
                path.parent.mkdir()
                path.write_text(json.dumps({"lane": lane, "processId": number,
                                            "entryFunction": 0, "tiers": tiers}))
            output = io.StringIO()
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(output):
                self.assertEqual(CHECKER.main(), 0)
            result = json.loads(output.getvalue())
            for tier in ("typedSlot", "baseline", "jit", "optimized"):
                self.assertIsNone(result["tierTotals"][tier]["completedInstructions"])
            for lane in ("source", "program", "aot"):
                self.assertIsNone(result["requestEventAttributionByLane"][lane]["checkedNativeCallFallbacks"])
            self.assertEqual(result["tierTotals"]["trace"]["completedInstructions"], 6)

            path = Path(directory) / "source" / "tier-observations.json"
            record = json.loads(path.read_text())
            del record["tiers"]["trace"]["completedInstructions"]
            record["tiers"]["borrowed"]["catalogs"]["baseline"]["completedInstructions"] = None
            path.write_text(json.dumps(record))
            output = io.StringIO()
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(output):
                self.assertEqual(CHECKER.main(), 0)
            result = json.loads(output.getvalue())
            self.assertIsNone(result["tierTotals"]["trace"]["completedInstructions"])
            self.assertIsNone(result["tierTotalsByLane"]["source"]["trace"]["completedInstructions"])
            self.assertEqual(result["tierTotalsByLane"]["program"]["trace"]["completedInstructions"], 2)

    def test_v24_completions_are_checked_against_opcode_attempts_not_rooted_budget(self) -> None:
        accounting = {"directCalls": 0, "directCompletions": 0, "directFallbacks": 0,
                      "indirectFallbacks": 0, "fallbacks": 0, "nativeHandoffs": 0,
                      "deoptimization": 0}
        with tempfile.TemporaryDirectory() as directory:
            for number, lane in enumerate(("source", "program", "aot"), 1):
                tiers = {
                    "typedSlot": {"attempts": 1,
                                  "attemptUnit": "checked-advance-slice-with-dispatch",
                                  "instructions": 1,
                                  "instructionUnit": "checked-dispatch-steps",
                                  "opcodeAttempts": None,
                                  "completedInstructions": None,
                                  "completionUnit": None,
                                  "opcodeInstructions": {"13": 1}},
                    "baseline": {"attempts": 1, "instructions": 1,
                                 "opcodeAttempts": 4, "completedInstructions": 3},
                    "jit": {"attempts": 1, "instructions": 2,
                            "opcodeAttempts": 2, "completedInstructions": 1},
                    "optimized": {"attempts": 1, "instructions": 2,
                                  "opcodeAttempts": 2, "completedInstructions": 1},
                    "trace": {"attempts": 1, "exits": 1, "instructions": 2,
                              "opcodeAttempts": 2, "completedInstructions": 2},
                    "borrowed": {"overlapsRootedBudget": True, "catalogs": {
                        "baseline": {"attempts": 1, "instructions": 1, "opcodeAttempts": 3,
                                     "completedInstructions": 2},
                        "jit": {"attempts": 0, "instructions": 0, "completedInstructions": 0},
                        "optimized": {"attempts": 0, "instructions": 0, "completedInstructions": 0}}},
                    "accounting": accounting,
                }
                path = Path(directory) / lane / "tier-observations.json"
                path.parent.mkdir()
                path.write_text(json.dumps({"lane": lane, "processId": number,
                                            "entryFunction": 0, "tiers": tiers}))
            output = io.StringIO()
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(output):
                self.assertEqual(CHECKER.main(), 0)
            result = json.loads(output.getvalue())
            baseline = result["tierTotalsByLane"]["source"]["baseline"]
            self.assertEqual(baseline["instructions"], 1)
            self.assertEqual(baseline["opcodeAttempts"], 4)
            self.assertEqual(baseline["completedInstructions"], 3)
            borrowed = result["borrowedTierTotalsByLane"]["source"]["baseline"]
            self.assertEqual(borrowed["completedInstructions"], 2)
            self.assertEqual(borrowed["opcodeAttempts"], 3)

            source_profile_path = Path(directory) / "source" / "tier-observations.json"
            source_profile = json.loads(source_profile_path.read_text())
            jit = source_profile["tiers"]["jit"]
            jit.update(attempts=0, instructions=0, attemptUnit="rooted-native-entry",
                       rootedCompletedInstructions=0, borrowedCompletedInstructions=1)
            borrowed_jit = source_profile["tiers"]["borrowed"]["catalogs"]["jit"]
            borrowed_jit.update(attempts=1, instructions=1, opcodeAttempts=2, completedInstructions=1)
            source_profile_path.write_text(json.dumps(source_profile))
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(CHECKER.main(), 0)

            borrowed_jit["attempts"] = 0
            borrowed_jit["instructions"] = 0
            source_profile_path.write_text(json.dumps(source_profile))
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaisesRegex(SystemExit, "borrowed jit completions do not reconcile"):
                    CHECKER.main()
            borrowed_jit.update(attempts=1, instructions=1)

            source_profile["tiers"]["trace"].update({
                "instructions": 0,
                "exits": 0,
                "opcodeAttempts": 0,
                "completedInstructions": 0,
            })
            source_profile["tiers"]["trace"].pop("attempts")
            source_profile_path.write_text(json.dumps(source_profile))
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaisesRegex(SystemExit, "invalid trace attempts"):
                    CHECKER.main()

            source_profile["tiers"]["trace"]["attempts"] = 0
            source_profile["tiers"]["trace"].pop("instructions")
            source_profile_path.write_text(json.dumps(source_profile))
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaisesRegex(SystemExit, "invalid trace instructions"):
                    CHECKER.main()

            source_profile["tiers"]["trace"]["instructions"] = 0
            source_profile["tiers"]["trace"].pop("exits")
            source_profile_path.write_text(json.dumps(source_profile))
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaisesRegex(SystemExit, "invalid trace exits"):
                    CHECKER.main()

    def test_complete_v26_profile_requires_one_exit_per_trace_attempt(self) -> None:
        accounting = {"directCalls": 0, "directCompletions": 0, "directFallbacks": 0,
                      "indirectFallbacks": 0, "fallbacks": 0, "nativeHandoffs": 0,
                      "deoptimization": 0, "traceExitReasons": {"0": 1}}
        with tempfile.TemporaryDirectory() as directory:
            for number, lane in enumerate(("source", "program", "aot"), 1):
                tiers = {name: {"attempts": 1, "instructions": 1,
                                "opcodeAttempts": 1, "completedInstructions": 1}
                         for name in CHECKER.REQUIRED_TIERS}
                tiers["trace"]["exits"] = 1
                tiers["borrowed"] = {"overlapsRootedBudget": True, "catalogs": {
                    name: {"attempts": 0, "instructions": 0, "opcodeAttempts": 0,
                           "completedInstructions": 0}
                    for name in ("baseline", "jit", "optimized")}}
                tiers["accounting"] = accounting
                path = Path(directory) / lane / "tier-observations.json"
                path.parent.mkdir()
                path.write_text(json.dumps({"lane": lane, "processId": number,
                                            "entryFunction": 0,
                                            "profileSchema": "vj-component-cost/v26",
                                            "tiers": tiers}))

            path = Path(directory) / "source" / "tier-observations.json"
            record = json.loads(path.read_text())
            record["tiers"]["trace"]["attempts"] = 2
            path.write_text(json.dumps(record))
            output = io.StringIO()
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(output):
                with self.assertRaisesRegex(SystemExit, "trace attempts do not reconcile with exits"):
                    CHECKER.main()

    def test_v32_trace_region_opcode_totals_reconcile_with_process_counters(self) -> None:
        accounting = {
            "directCalls": 0, "directCompletions": 0, "directFallbacks": 0,
            "indirectFallbacks": 0, "fallbacks": 0, "nativeHandoffs": 0,
            "deoptimization": 0, "traceExitReasons": {"0": 1},
            "checkedNativeCallFallbacks": 0,
            "checkedNativeCallFallbackReasons": {},
            "nativeOpcodeAttempts": 4,
            "nativeOpcodeAttemptsByTier": {"baseline": 1, "jit": 1, "optimized": 1, "trace": 1},
            "nativeOpcodeCompletions": 4,
            "nativeOpcodeCompletionsByTier": {"baseline": 1, "jit": 1, "optimized": 1, "trace": 1},
        }
        with tempfile.TemporaryDirectory() as directory:
            for number, lane in enumerate(("source", "program", "aot"), 1):
                tiers = {
                    "typedSlot": {"attempts": 1,
                                  "attemptUnit": "checked-advance-slice-with-dispatch",
                                  "instructions": 1,
                                  "instructionUnit": "checked-dispatch-steps",
                                  "opcodeAttempts": None,
                                  "completedInstructions": None,
                                  "completionUnit": None,
                                  "opcodeInstructions": {"13": 1}},
                    "baseline": {"attempts": 1, "instructions": 1,
                                 "opcodeAttempts": 1, "completedInstructions": 1},
                    "jit": {"attempts": 1, "instructions": 1,
                            "opcodeAttempts": 1, "completedInstructions": 1},
                    "optimized": {"attempts": 1, "instructions": 1,
                                  "opcodeAttempts": 1, "completedInstructions": 1},
                    "trace": {"attempts": 1, "exits": 1, "instructions": 1,
                              "opcodeAttempts": 1, "completedInstructions": 1},
                    "borrowed": {"overlapsRootedBudget": True, "catalogs": {
                        name: {"attempts": 0, "instructions": 0, "opcodeAttempts": 0,
                               "completedInstructions": 0}
                        for name in ("baseline", "jit", "optimized")}},
                    "accounting": accounting,
                }
                path = Path(directory) / lane / "tier-observations.json"
                path.parent.mkdir()
                path.write_text(json.dumps({"lane": lane, "processId": number,
                                            "entryFunction": 0,
                                            "profileSchema": "vj-component-cost/v32",
                                            "tiers": tiers}))
            output = io.StringIO()
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(output):
                self.assertEqual(CHECKER.main(), 0)
            path = Path(directory) / "source" / "tier-observations.json"
            record = json.loads(path.read_text())
            record["tiers"]["trace"]["opcodeAttempts"] = 2
            path.write_text(json.dumps(record))
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaisesRegex(SystemExit, "v32 trace tier totals differ from process accounting"):
                    CHECKER.main()


if __name__ == "__main__":
    unittest.main()
