import contextlib
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import MagicMock, patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from scripts.checks.product import check_vjblog_hot_trace_cancellation as checker


class HotTraceExitTest(unittest.TestCase):
    def run_case(self, lane_status):
        with tempfile.TemporaryDirectory() as temporary:
            evidence = Path(temporary) / "module"
            arguments = ["checker", "vj", "--evidence", str(evidence), "--lanes", "source"]
            with patch.object(sys, "argv", arguments), \
                 patch.object(checker, "run_lane", return_value={"status": lane_status}), \
                 contextlib.redirect_stdout(io.StringIO()):
                exit_code = checker.main()
            return exit_code, json.loads((evidence / "acceptance.json").read_text())

    def test_failed_lane_returns_failure_and_retains_result(self):
        code, report = self.run_case("failed")
        self.assertEqual(code, 1)
        self.assertEqual(report["status"], "failed")

    def test_passed_lane_returns_success_and_retains_result(self):
        code, report = self.run_case("passed")
        self.assertEqual(code, 0)
        self.assertEqual(report["status"], "passed")

    def test_lane_exception_returns_failure_and_retains_reason(self):
        with tempfile.TemporaryDirectory() as temporary:
            evidence = Path(temporary) / "module"
            arguments = ["checker", "vj", "--evidence", str(evidence), "--lanes", "source"]
            with patch.object(sys, "argv", arguments), \
                 patch.object(checker, "run_lane", side_effect=RuntimeError("trace not published")), \
                 contextlib.redirect_stdout(io.StringIO()):
                code = checker.main()
            report = json.loads((evidence / "acceptance.json").read_text())
            self.assertEqual(code, 1)
            self.assertEqual(report["status"], "failed")
            self.assertEqual(report["lanes"]["source"]["error"], "RuntimeError: trace not published")

    def test_one_invocation_cannot_combine_lanes(self):
        with tempfile.TemporaryDirectory() as temporary, \
             patch.object(sys, "argv", ["checker", "vj", "--evidence", temporary,
                                        "--lanes", "source", "program"]), \
             contextlib.redirect_stderr(io.StringIO()):
            with self.assertRaises(SystemExit) as error:
                checker.main()
        self.assertEqual(error.exception.code, 2)

    def test_lane_environment_discards_inherited_vj_state(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            with patch.dict(checker.os.environ, {"VJ_ENV_FILE": "/shared/.env", "VJBLOG_ROOT": "/shared"}):
                env = checker.lane_environment(root / "producer/bin/vj", root, root / "runtime")
            self.assertEqual(env["VJ_ENV_FILE"], str(root / "module.env"))
            self.assertEqual(Path(env["VJ_ENV_FILE"]).read_text(), "")
            self.assertEqual(env["VJBLOG_ROOT"], str(root / "runtime"))
            self.assertEqual(env["VJ_ARTIFACT_ROOT"], str(root / "producer"))
            self.assertTrue(Path(env["VJ_RUN_CACHE_DIR"]).is_relative_to(root))

    def test_worker_package_is_an_independent_input_snapshot(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / "checkout/vjblog"
            source.mkdir(parents=True)
            (source / "worker.vj").write_text("original")
            (source / ".env").write_text("private")
            run = root / "run"
            run.mkdir()
            with patch.object(checker, "REPOSITORY_ROOT", root / "checkout"):
                snapshot = checker.snapshot_package(run)
            (source / "worker.vj").write_text("changed")
            self.assertEqual((snapshot / "worker.vj").read_text(), "original")
            self.assertFalse((snapshot / ".env").exists())

    def test_worker_is_stopped_when_acquisition_raises(self):
        with tempfile.TemporaryDirectory() as temporary:
            evidence = Path(temporary)
            process = MagicMock()
            process.poll.return_value = None
            with patch.object(checker, "snapshot_package", return_value=evidence / "package"), \
                 patch.object(checker.subprocess, "run", return_value=MagicMock(returncode=0)), \
                 patch.object(checker.subprocess, "Popen", return_value=process), \
                 patch.object(checker.sqlite3, "connect") as connect, \
                 patch.object(checker.time, "monotonic", side_effect=[0.0, RuntimeError("clock failure")]):
                connect.return_value.__enter__.return_value.execute.return_value.rowcount = 1
                with self.assertRaisesRegex(RuntimeError, "clock failure"):
                    checker.run_lane(evidence / "producer/bin/vj", evidence, "source", 0)
            process.terminate.assert_called_once()
            process.wait.assert_called_once_with(timeout=10)

    def test_only_worker_publication_starts_the_completion_window(self):
        self.assertFalse(checker.is_trace_publication({"phase": "cpp.component-tier.trace-published"}))
        self.assertFalse(checker.is_trace_publication({"phase": "cpp.component-tier.trace-published.function.json::parseValue"}))
        self.assertTrue(checker.is_trace_publication({"phase": "cpp.component-tier.trace-published.function.publishWorker::runOnce"}))

    def test_trace_reader_waits_for_complete_line_without_rereading(self):
        with tempfile.TemporaryDirectory() as temporary:
            trace = Path(temporary) / "trace.jsonl"
            trace.write_bytes(b'{"phase":"cpp.')
            events, offset, pending = checker.read_trace_updates(trace, 0, b"")
            self.assertEqual(events, [])
            with trace.open("ab") as stream:
                stream.write(b'component-tier.trace-published.function.publishWorker::runOnce"}\n')
            events, offset, pending = checker.read_trace_updates(trace, offset, pending)
            self.assertEqual(len(events), 1)
            self.assertTrue(checker.is_trace_publication(events[0]))
            self.assertEqual(checker.read_trace_updates(trace, offset, pending)[0], [])

    def test_trace_execution_requires_worker_source_and_function(self):
        with tempfile.TemporaryDirectory() as temporary:
            package = Path(temporary) / "package"
            owner = package / "src/services/publishWorker.vj"
            row = {"nameHex": "json::parseValue".encode().hex(), "sourcePathHex": str(owner).encode().hex(),
                   "nativeTraceAttempts": 1, "nativeTraceInstructions": 2}
            self.assertFalse(checker.worker_trace_activity({"functions": [row]}, package)["valid"])
            row["nameHex"] = "publishWorker::runOnce".encode().hex()
            row["sourcePathHex"] = str(package / "other.vj").encode().hex()
            self.assertFalse(checker.worker_trace_activity({"functions": [row]}, package)["valid"])
            row["sourcePathHex"] = str(owner).encode().hex()
            self.assertTrue(checker.worker_trace_activity({"functions": [row]}, package)["valid"])

    def test_deadline_rejects_worker_execution_without_live_publication(self):
        with tempfile.TemporaryDirectory() as temporary:
            evidence = Path(temporary)
            package = evidence / "source/package"
            process = MagicMock(returncode=0, pid=12)
            process.poll.return_value = 0

            def start_worker(*args, **kwargs):
                root = evidence / "source"
                (root / "trace.jsonl").write_text('{}\n')
                (root / "stdout").write_text('{"status":"ok","published_count":1}\n')
                (root / "cost.json").write_text(json.dumps({
                    "execution": {"nativeTraceAttempts": 1, "nativeTraceCompletedInstructions": 2,
                                  "nativeTraceExits": 1, "nativeTraceExitReasons": {"0": 1},
                                  "nativeTraceOrphanExits": 0, "nativeTraceOrphanCompletions": 0},
                    "functions": [{"nameHex": "publishWorker::runOnce".encode().hex(),
                                   "sourcePathHex": str(package / "src/services/publishWorker.vj").encode().hex(),
                                   "nativeTraceAttempts": 1, "nativeTraceInstructions": 2}],
                }))
                return process

            with patch.object(checker, "snapshot_package", return_value=package), \
                 patch.object(checker.subprocess, "run", return_value=MagicMock(returncode=0)), \
                 patch.object(checker.subprocess, "Popen", side_effect=start_worker), \
                 patch.object(checker.sqlite3, "connect") as connect, \
                 patch.object(checker, "digest", return_value="digest"), \
                 patch.object(checker.time, "monotonic", side_effect=[0.0, 0.0, 100.0, 100.0]):
                execute = connect.return_value.__enter__.return_value.execute
                execute.return_value.rowcount = 1
                execute.return_value.fetchone.return_value = (1,)
                result = checker.run_lane(evidence / "producer/bin/vj", evidence, "source", 0)
            self.assertIsNone(result["tracePublished"])
            self.assertTrue(result["workerTraceExecution"]["valid"])
            self.assertEqual(result["status"], "failed")


if __name__ == "__main__":
    unittest.main()
