"""Reject publication-only, misbound and incorrectly ordered CPU cancel proof."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
SPEC = importlib.util.spec_from_file_location(
    "http_computation_cancellation", ROOT / "scripts/checks/product/check_vj_http_computation_cancellation.py")
MODULE = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = MODULE
SPEC.loader.exec_module(MODULE)
WARM_SPEC = importlib.util.spec_from_file_location(
    "warmed_request_jit_acquisition", ROOT / "scripts/maintenance/acquire_warmed_request_jit.py")
WARM_MODULE = importlib.util.module_from_spec(WARM_SPEC)
sys.modules[WARM_SPEC.name] = WARM_MODULE
WARM_SPEC.loader.exec_module(WARM_MODULE)


class ComputationOracleTests(unittest.TestCase):
    def test_warmed_request_acquisition_selects_one_isolated_lane(self):
        self.assertEqual(WARM_MODULE.module_selection("source"), ("source",))
        self.assertEqual(WARM_MODULE.module_selection("program"), ("program",))
        self.assertNotEqual(WARM_MODULE.module_selection("source"),
                            WARM_MODULE.module_selection("program"))
        with self.assertRaises(ValueError):
            WARM_MODULE.module_selection("all")

    def test_module_selection_owns_one_lane_and_scenario(self):
        self.assertEqual(MODULE.module_selection(None), (MODULE.LANES, MODULE.SCENARIOS))
        self.assertEqual(set(MODULE.MODULES), {
            f"{lane}-{scenario}" for lane in MODULE.LANES for scenario in MODULE.SCENARIOS
        })
        for module_id, (lane, scenario) in MODULE.MODULES.items():
            with self.subTest(module_id=module_id):
                self.assertEqual(MODULE.module_selection(module_id), ((lane,), (scenario,)))
        with self.assertRaises(ValueError):
            MODULE.module_selection("all-lanes")

    def test_warmed_replay_rejects_invalid_warmup_histories(self):
        for warmups in ([], [2, 1], [True], [0], [1] * 129):
            with self.subTest(warmups=warmups), self.assertRaises(MODULE.gate.CheckFailure):
                MODULE.verify_warmed_request_jit(Path("unused"), {"lane": "source", "warmupCompleted": warmups})

    def test_request_jit_snapshot_rejects_ambiguous_or_incomplete_evidence(self):
        row = {"request": 4, "owner": 3, "slot": 0, "generation": 1, "function": 8,
               "instructions": [0, 0, 0], "borrowedInstructions": [0, 5, 0],
               "abortCaptured": True, "abortInstructions": [0, 0, 0],
               "abortBorrowedInstructions": [0, 5, 0]}
        cost = {"requestTierAttribution": {"incomplete": False, "entries": [row]}}
        self.assertEqual(MODULE.validate_request_jit_snapshot(cost, 4, 8), row)
        for bad in [
            {"requestTierAttribution": {"incomplete": True, "entries": [row]}},
            {"requestTierAttribution": {"incomplete": False, "entries": [row, {**row, "generation": 2}]}},
            {"requestTierAttribution": {"incomplete": False, "entries": [{**row, "abortCaptured": False}]}},
            {"requestTierAttribution": {"incomplete": False, "entries": [{**row, "abortBorrowedInstructions": [0, 0, 0]}]}},
            {"requestTierAttribution": {"incomplete": False, "entries": [{**row, "abortBorrowedInstructions": [0, True, 0]}]}},
            {"requestTierAttribution": {"incomplete": False, "entries": [{**row, "abortBorrowedInstructions": [0, 6, 0]}]}},
        ]:
            with self.subTest(bad=bad), self.assertRaises(MODULE.gate.CheckFailure):
                MODULE.validate_request_jit_snapshot(bad, 4, 8)

    def test_request_snapshot_can_require_optimized_work_without_accepting_jit_only(self):
        row = {"request": 5, "owner": 3, "slot": 1, "generation": 2, "function": 8,
               "instructions": [0, 7, 11], "borrowedInstructions": [0, 13, 17],
               "abortCaptured": True, "abortInstructions": [0, 6, 9],
               "abortBorrowedInstructions": [0, 12, 15]}
        cost = {"requestTierAttribution": {"incomplete": False, "entries": [row]}}
        self.assertEqual(MODULE.validate_request_jit_snapshot(cost, 5, 8, "optimized"), row)
        jit_only = {"requestTierAttribution": {"incomplete": False, "entries": [
            {**row, "instructions": [0, 7, 0], "borrowedInstructions": [0, 13, 0],
             "abortInstructions": [0, 6, 0], "abortBorrowedInstructions": [0, 12, 0]}]}}
        with self.assertRaises(MODULE.gate.CheckFailure):
            MODULE.validate_request_jit_snapshot(jit_only, 5, 8, "optimized")
        incomplete = {"requestTierAttribution": {"incomplete": True, "entries": [row]}}
        with self.assertRaises(MODULE.gate.CheckFailure):
            MODULE.validate_request_jit_snapshot(incomplete, 5, 8, "optimized")

    def test_other_function_jit_does_not_qualify_cancelled_target(self):
        target = {"request": 10, "owner": 4, "slot": 1, "generation": 18, "function": 2,
                  "instructions": [0, 0, 696947], "borrowedInstructions": [65432, 0, 0],
                  "abortCaptured": True, "abortInstructions": [0, 0, 696947],
                  "abortBorrowedInstructions": [65432, 0, 0]}
        unrelated = {**target, "function": 199, "instructions": [0, 0, 0],
                     "borrowedInstructions": [8, 4, 0], "abortInstructions": [0, 0, 0],
                     "abortBorrowedInstructions": [8, 4, 0]}
        cost = {"requestTierAttribution": {"incomplete": False, "entries": [target, unrelated]}}
        with self.assertRaises(MODULE.gate.CheckFailure):
            MODULE.validate_request_jit_snapshot(cost, 10, 2, "jit")
        self.assertEqual(MODULE.validate_request_jit_snapshot(cost, 10, 2, "optimized"), target)
        self.assertEqual(MODULE.validate_request_jit_snapshot(cost, 10, 199, "jit"), unrelated)

    def setUp(self):
        self.admitted = {"metric": "cpp.http.request.admitted", "value": 31,
                         "trace_pid": 123, "observed_unix_us": 100}
        self.published = {"phase": "cpp.component-tier.jit-published.function.total",
                          "trace_pid": 123, "observed_unix_us": 110}
        self.aborted = {"metric": "cpp.http.request.aborted", "value": 31,
                        "trace_pid": 123, "observed_unix_us": 130}
        self.events = [self.admitted, self.published, self.aborted]
        self.record = {"admitted": self.admitted, "publication": self.published,
                       "aborted": self.aborted, "lane": "source", "scenario": "cancel",
                       "actionStartedUnixUs": 120}

    def test_listener_reset_requires_later_refusal(self):
        record = {}
        with mock.patch.object(MODULE.socket, "create_connection", side_effect=[
                TimeoutError("timed out"), ConnectionResetError(54, "reset"), mock.MagicMock(), ConnectionRefusedError(61, "refused")]), \
                mock.patch.object(MODULE.time, "monotonic", return_value=0), \
                mock.patch.object(MODULE.time, "time_ns", return_value=12345000), \
                mock.patch.object(MODULE.time, "sleep"):
            self.assertEqual(MODULE.wait_listener_closed(1234, record), 12345)
        self.assertEqual([x["outcome"] for x in record["listenerCloseProbes"]], ["timeout", "reset", "connected", "refused"])

    def test_stdout_cursor_retains_real_publication_and_work_observations(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory=Path(temporary)
            phase='cpp.component-tier.jit-published.function.total'
            row={'phase':phase}
            (directory/'stdout').write_text('LISTENING 1234\n'+json.dumps(row)+'\nwork-started:1000\n')
            process=SimpleNamespace(directory=directory,process=SimpleNamespace(poll=lambda:None))
            cursor=MODULE.TraceCursor(process,stdout_events=True)
            try:
                self.assertIsNone(cursor.next_event())
                self.assertEqual(cursor.next_event(),row)
                cursor.wait_work_started(1000)
                self.assertEqual(cursor.publications[phase],row)
            finally:cursor.close()

    def test_stdout_cursor_rejects_unknown_output_and_preserves_partial_tail(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory=Path(temporary);path=directory/'stdout'
            path.write_bytes(b'work-started:10')
            process=SimpleNamespace(directory=directory,process=SimpleNamespace(poll=lambda:None))
            cursor=MODULE.TraceCursor(process,stdout_events=True)
            try:
                self.assertIsNone(cursor.next_event())
                with path.open('ab')as stream:stream.write(b'\nunexpected output\n')
                cursor.wait_work_started(10)
                with self.assertRaises(MODULE.gate.CheckFailure):cursor.next_event()
            finally:cursor.close()

    def test_listener_reset_without_refusal_expires(self):
        record = {}
        with mock.patch.object(MODULE.socket, "create_connection", side_effect=ConnectionResetError(54, "reset")), \
                mock.patch.object(MODULE.time, "monotonic", side_effect=[0, 0, 6]), \
                mock.patch.object(MODULE.time, "sleep"):
            with self.assertRaises(MODULE.gate.CheckFailure):
                MODULE.wait_listener_closed(1234, record)
        self.assertEqual([x["outcome"] for x in record["listenerCloseProbes"]], ["reset"])

    def test_listener_unknown_errors_are_not_closure(self):
        with mock.patch.object(MODULE.socket, "create_connection", side_effect=PermissionError("denied")):
            with self.assertRaises(PermissionError):
                MODULE.wait_listener_closed(1234, {})

    def test_raw_numeric_coercion_cannot_authenticate_witnesses(self):
        for index, key in [(0, "value"), (0, "trace_pid"), (1, "observed_unix_us"), (2, "value")]:
            events = copy.deepcopy(self.events)
            events[index][key] = float(events[index][key])
            with self.subTest(index=index, key=key), self.assertRaises(MODULE.gate.CheckFailure):
                MODULE.validate_lifetime(events, self.record, 123)

    def test_unmatched_busy_trace_still_obeys_deadline(self):
        process = SimpleNamespace(process=SimpleNamespace(poll=lambda: None))
        cursor = MODULE.TraceCursor(process)
        with mock.patch.object(cursor, "next_event", side_effect=[{"phase": "other"}, AssertionError("unbounded")]), \
                mock.patch.object(MODULE.time, "monotonic", side_effect=[0, 11]):
            with self.assertRaises(MODULE.gate.CheckFailure):
                cursor.wait(lambda event: event.get("phase") == "target")

    def test_graceful_shutdown_preserves_completion_or_client_abort(self):
        aborted = {**self.record, "scenario": "drainAbort", "signalStartedUnixUs": 114,
                   "listenerClosedUnixUs": 116}
        MODULE.validate_lifetime(self.events, aborted, 123)
        completed = {**self.record, "scenario": "drainComplete", "signalStartedUnixUs": 120,
                     "listenerClosedUnixUs": 125}
        event = {"metric": "cpp.http.request.completed", "value": 31,
                 "trace_pid": 123, "observed_unix_us": 130}
        MODULE.validate_lifetime([self.admitted, self.published, event], completed, 123)
        for events in [[self.admitted, self.published], [self.admitted, self.published, event, event]]:
            with self.assertRaises(MODULE.gate.CheckFailure):
                MODULE.validate_lifetime(events, completed, 123)
        for value in [True, 109, 126]:
            with self.assertRaises(MODULE.gate.CheckFailure):
                MODULE.validate_lifetime([self.admitted, self.published, event],
                                         {**completed, "signalStartedUnixUs": value}, 123)

    def test_terminal_event_can_be_read_after_clean_process_exit(self):
        with tempfile.TemporaryDirectory() as path:
            directory = Path(path)
            (directory / "trace.jsonl").write_text(json.dumps(self.aborted) + "\n")
            cursor = MODULE.TraceCursor(SimpleNamespace(directory=directory, process=SimpleNamespace(poll=lambda: 0)))
            try:
                self.assertEqual(cursor.wait(lambda event: event.get("metric") == "cpp.http.request.aborted"), self.aborted)
                with self.assertRaises(MODULE.gate.CheckFailure):
                    cursor.wait(lambda event: True)
            finally:
                cursor.close()

    def test_exact_pending_and_post_reset_abort_pass(self):
        MODULE.validate_lifetime(self.events, self.record, 123)

    def test_prior_process_publication_can_be_reused_by_target_request(self):
        prior = {**self.published, "observed_unix_us": 90}
        record = {**self.record, "publication": prior}
        MODULE.validate_lifetime([self.admitted, prior, self.aborted], record, 123)

    def test_forged_or_other_request_abort_rejects(self):
        for key, value in [("value", 32), ("trace_pid", 124), ("observed_unix_us", 119)]:
            record = copy.deepcopy(self.record)
            record["aborted"][key] = value
            with self.subTest(key=key), self.assertRaises(MODULE.gate.CheckFailure):
                MODULE.validate_lifetime(self.events, record, 123)
        with self.assertRaises(MODULE.gate.CheckFailure):
            MODULE.validate_lifetime(self.events[:-1], self.record, 123)

    def test_completion_before_reset_cannot_be_cancellation(self):
        completed = {"metric": "cpp.http.request.completed", "value": 31,
                     "trace_pid": 123, "observed_unix_us": 115}
        with self.assertRaises(MODULE.gate.CheckFailure):
            MODULE.validate_lifetime([*self.events, completed], self.record, 123)

    def test_stale_publication_wrong_process_and_boolean_time_reject(self):
        for mutate in [lambda r: r["publication"].update(observed_unix_us=130),
                       lambda r: r["publication"].update(trace_pid=124),
                       lambda r: r.update(actionStartedUnixUs=True),
                       lambda r: r.update(scenario="unknown")]:
            record = copy.deepcopy(self.record)
            mutate(record)
            with self.assertRaises(MODULE.gate.CheckFailure):
                MODULE.validate_lifetime([record["admitted"], record["publication"], record["aborted"]], record, 123)

    def test_publication_or_other_function_execution_is_insufficient(self):
        for name, work in [("total", [100, 0, 0]), ("health", [0, 100, 0])]:
            with self.subTest(name=name, work=work), self.assertRaises(MODULE.gate.CheckFailure):
                MODULE.computation_execution({"functions": [{"name": name, "rootedTierInstructions": work}]}, "source")
        for lane, work in [("source", [0, 10, 0]), ("program", [0, 10, 0]), ("aot", [0, 0, 10])]:
            row = {"name": "total", "rootedTierInstructions": work}
            self.assertEqual(MODULE.computation_execution({"functions": [row]}, lane), row)

    def test_duplicate_target_and_wrong_tier_reject(self):
        row = {"name": "total", "rootedTierInstructions": [0, 10, 0]}
        with self.assertRaises(MODULE.gate.CheckFailure):
            MODULE.computation_execution({"functions": [row, row]}, "source")
        with self.assertRaises(MODULE.gate.CheckFailure):
            MODULE.computation_execution({"functions": [row]}, "aot")

    def test_borrowed_tier_execution_and_trace_are_separate(self):
        row = {"name": "total", "rootedTierInstructions": [0, 0, 0],
               "borrowedTierInstructions": [0, 8, 0], "nativeTraceInstructions": 100}
        self.assertEqual(MODULE.computation_execution({"functions": [row]}, "source"), row)
        self.assertEqual(MODULE.computation_execution({"functions": [row]}, "program"), row)
        row["borrowedTierInstructions"][1] = 0
        self.assertEqual(MODULE.computation_execution({"functions": [row]}, "source"), row)
        self.assertEqual(row["borrowedTierInstructions"][1], 0)

    def test_source_optimized_execution_is_evidence_without_jit_instructions(self):
        row = {"name": "total", "rootedTierInstructions": [0, 0, 9],
               "borrowedTierInstructions": [0, 0, 0], "nativeTraceInstructions": 0}
        for lane in ("source", "program"):
            self.assertEqual(MODULE.computation_execution({"functions": [row]}, lane), row)

    def test_isolated_computation_rejects_earlier_or_extra_work(self):
        MODULE.validate_single_work_output("LISTENING 1234\nwork-started:1000000000\n", 1000000000, "cancel")
        MODULE.validate_single_work_output("work-started:10000000\nwork-finished:10000000\n", 10000000, "drainComplete")
        for output, limit, scenario in [
            ("work-started:1000\nwork-finished:1000\nwork-started:1000000000\n", 1000000000, "cancel"),
            ("work-started:1000000000\nwork-started:1000000000\n", 1000000000, "cancel"),
            ("work-started:1000000000\nwork-finished:1000000000\n", 1000000000, "cancel"),
            ("work-started:10000000\n", 10000000, "drainComplete"),
        ]:
            with self.subTest(output=output), self.assertRaises(MODULE.gate.CheckFailure):
                MODULE.validate_single_work_output(output, limit, scenario)

    def test_completed_lifecycle_cannot_qualify_without_request_tier_attribution(self):
        with tempfile.TemporaryDirectory() as temporary:
            output = Path(temporary) / "evidence"
            class Build:
                def __init__(self, *args, **kwargs): pass
                def __enter__(self): return self
                def __exit__(self, *args): return False
                def finish(self, timeout): pass
            def observe(binary, program, directory, lane, scenario):
                return {"program": str(program), "programSha256": "digest",
                        "lane": lane, "validatedResponses": 1}
            args = ["check", str(Path(temporary) / "vj"), "--evidence", str(output), "--vj-only"]
            with mock.patch.object(sys, "argv", args), \
                    mock.patch.object(MODULE.gate, "acquisition_inputs", return_value={}), \
                    mock.patch.object(MODULE.gate, "digest", return_value="digest"), \
                    mock.patch.object(MODULE.gate, "Process", Build), \
                    mock.patch.object(MODULE, "run_observation", side_effect=observe):
                with self.assertRaises(SystemExit) as stopped:
                    MODULE.main()
            self.assertEqual(stopped.exception.code, 1)
            report = json.loads((output / "acceptance.json").read_text())
            self.assertEqual(report["status"], "incomplete-request-tier-attribution")
            self.assertEqual(report["tierExecutionRequestAttribution"], "unknown")
            self.assertEqual(len(report["observations"]), 9)

    def test_optimized_work_in_drain_does_not_prove_optimized_cancellation(self):
        with tempfile.TemporaryDirectory() as temporary:
            output = Path(temporary) / "evidence"
            class Build:
                def __init__(self, *args, **kwargs): pass
                def __enter__(self): return self
                def __exit__(self, *args): return False
                def finish(self, timeout): pass
            def observe(binary, program, directory, lane, scenario):
                return {"program": str(program), "programSha256": "digest", "lane": lane,
                        "scenario": scenario, "validatedResponses": 1,
                        "tierExecutionRequestAttribution": "isolated-single-work-activation",
                        "computation": {"rootedTierInstructions": [0, 7 if scenario != "cancel" else 0, 0]}}
            args = ["check", str(Path(temporary) / "vj"), "--evidence", str(output), "--vj-only"]
            with mock.patch.object(sys, "argv", args), \
                    mock.patch.object(MODULE.gate, "acquisition_inputs", return_value={}), \
                    mock.patch.object(MODULE.gate, "digest", return_value="digest"), \
                    mock.patch.object(MODULE.gate, "Process", Build), \
                    mock.patch.object(MODULE, "run_observation", side_effect=observe):
                with self.assertRaises(SystemExit) as stopped:
                    MODULE.main()
            self.assertEqual(stopped.exception.code, 1)
            report = json.loads((output / "acceptance.json").read_text())
            self.assertEqual(report["status"], "incomplete-promoted-tier-cancellation")
            self.assertEqual(report["cancellationTierCoverageLanes"], [])
            self.assertEqual(report["jitCoverageLanes"], [])
            self.assertEqual(report["optimizedCoverageLanes"], [])
            self.assertEqual(report["optimizedCoverageStatus"], "partial")

    def test_trace_cancellation_passes_without_claiming_optimized_coverage(self):
        with tempfile.TemporaryDirectory() as temporary:
            output = Path(temporary) / "evidence"
            class Build:
                def __init__(self, *args, **kwargs): pass
                def __enter__(self): return self
                def __exit__(self, *args): return False
                def finish(self, timeout): pass
            def observe(binary, program, directory, lane, scenario):
                return {"program": str(program), "programSha256": "digest", "lane": lane,
                        "scenario": scenario, "validatedResponses": 1,
                        "tierExecutionRequestAttribution": "isolated-single-work-activation",
                        "computation": {"rootedTierInstructions": [0, 0, 0],
                                        "borrowedTierInstructions": [0, 0, 0],
                                        "nativeTraceInstructions": 11 if scenario == "cancel" else 0}}
            args = ["check", str(Path(temporary) / "vj"), "--evidence", str(output), "--vj-only"]
            with mock.patch.object(sys, "argv", args), \
                    mock.patch.object(MODULE.gate, "acquisition_inputs", return_value={}), \
                    mock.patch.object(MODULE.gate, "digest", return_value="digest"), \
                    mock.patch.object(MODULE.gate, "Process", Build), \
                    mock.patch.object(MODULE, "run_observation", side_effect=observe):
                MODULE.main()
            report = json.loads((output / "acceptance.json").read_text())
            self.assertEqual(report["status"], "passed-vj-only")
            self.assertEqual(report["cancellationTierCoverageLanes"], ["aot", "program", "source"])
            self.assertEqual(report["optimizedCoverageLanes"], [])
            self.assertEqual(report["optimizedCoverageStatus"], "partial")
            self.assertEqual(report["traceCoverageLanes"], ["aot", "program", "source"])

    def test_request_attributed_optimized_work_qualifies_source_program_cancellation(self):
        with tempfile.TemporaryDirectory() as temporary:
            output = Path(temporary) / "evidence"
            class Build:
                def __init__(self, *args, **kwargs): pass
                def __enter__(self): return self
                def __exit__(self, *args): return False
                def finish(self, timeout): pass
            def observe(binary, program, directory, lane, scenario):
                return {"program": str(program), "programSha256": "digest", "lane": lane,
                        "scenario": scenario, "validatedResponses": 1,
                        "tierExecutionRequestAttribution": "isolated-single-work-activation",
                        "computation": {"rootedTierInstructions": [0, 0, 3],
                                        "borrowedTierInstructions": [0, 0, 0]}}
            args = ["check", str(Path(temporary) / "vj"), "--evidence", str(output), "--vj-only"]
            with mock.patch.object(sys, "argv", args), \
                    mock.patch.object(MODULE.gate, "acquisition_inputs", return_value={}), \
                    mock.patch.object(MODULE.gate, "digest", return_value="digest"), \
                    mock.patch.object(MODULE.gate, "Process", Build), \
                    mock.patch.object(MODULE, "run_observation", side_effect=observe):
                MODULE.main()
            report = json.loads((output / "acceptance.json").read_text())
            self.assertEqual(report["status"], "passed-vj-only")
            self.assertEqual(report["optimizedCoverageLanes"], ["aot", "program", "source"])
            self.assertEqual(report["jitCoverageLanes"], [])

    def test_boolean_exit_is_not_clean_exit(self):
        with tempfile.TemporaryDirectory() as path:
            directory = Path(path)
            (directory / "command.json").write_text(json.dumps({"pid": 123}))
            for record in [{"exit": False, "forced": False}, {"exit": 0, "forced": True}]:
                (directory / "exit.json").write_text(json.dumps(record))
                with self.assertRaises(MODULE.gate.CheckFailure):
                    MODULE.verify_observation(directory, self.record)

    def test_partial_trace_tail_and_unread_events_survive(self):
        with tempfile.TemporaryDirectory() as path:
            directory = Path(path)
            target = directory / "trace.jsonl"
            target.write_bytes(b'{"phase":"first"}\n{"phase":"second"}')
            cursor = MODULE.TraceCursor(SimpleNamespace(directory=directory))
            try:
                self.assertEqual(cursor.next_event(), {"phase": "first"})
                self.assertIsNone(cursor.next_event())
                with target.open("ab") as stream:
                    stream.write(b'\n{"phase":"third"}\n')
                self.assertEqual(cursor.next_event(), {"phase": "second"})
                self.assertEqual(cursor.next_event(), {"phase": "third"})
                self.assertIsNone(cursor.next_event())
            finally:
                cursor.close()


if __name__ == "__main__":
    unittest.main()
