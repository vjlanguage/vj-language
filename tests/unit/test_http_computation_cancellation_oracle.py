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


class ComputationOracleTests(unittest.TestCase):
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
                ConnectionResetError(54, "reset"), mock.MagicMock(), ConnectionRefusedError(61, "refused")]), \
                mock.patch.object(MODULE.time, "monotonic", return_value=0), \
                mock.patch.object(MODULE.time, "time_ns", return_value=12345000), \
                mock.patch.object(MODULE.time, "sleep"):
            self.assertEqual(MODULE.wait_listener_closed(1234, record), 12345)
        self.assertEqual([x["outcome"] for x in record["listenerCloseProbes"]], ["reset", "connected", "refused"])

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
        for mutate in [lambda r: r["publication"].update(observed_unix_us=90),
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
