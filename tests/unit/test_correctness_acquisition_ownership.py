"""Acquisition scope must preserve validation without unrelated inputs or copies."""
from __future__ import annotations

from pathlib import Path
import base64
import hashlib
import json
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
import check_vjblog_worker_equivalence as worker
import check_vj_http_computation_cancellation as computation
import check_vj_host_effect_failure_equivalence as failure
import check_vj_service_correctness as service
import check_vj_complete_correctness_gate as prerequisite
import check_vjblog_http_drain as drain


class StopAcquisition(Exception):
    """Stop before any process launch after inspecting the real setup path."""


class OwnershipTests(unittest.TestCase):
    def test_http_drain_acceptance_can_run_one_lane_case_pair(self) -> None:
        expected = tuple((lane, case) for lane in drain.LANES for case in drain.CASES)
        self.assertEqual(drain.selected_matrix(None, None), expected)
        for lane, case in expected:
            self.assertEqual(drain.selected_matrix(lane, case), ((lane, case),))
        self.assertEqual(drain.selected_matrix("program", None),
                         tuple(("program", case) for case in drain.CASES))
        self.assertEqual(drain.selected_matrix(None, "clientCancel"),
                         tuple((lane, "clientCancel") for lane in drain.LANES))
        self.assertEqual(drain.completion_status(expected, False), "passed-bounded-http-drain")
        self.assertEqual(drain.completion_status((expected[0],), False),
                         "passed-bounded-http-drain-module")
        self.assertEqual(drain.completion_status((expected[0],), True),
                         "passed-vj-only-http-drain-module")
        with self.assertRaisesRegex(ValueError, "unknown HTTP drain lane"):
            drain.selected_matrix("unknown", None)
        with self.assertRaisesRegex(ValueError, "unknown HTTP drain case"):
            drain.selected_matrix(None, "unknown")

    def test_host_failure_uses_the_shared_tier_profile_validator(self) -> None:
        self.assertIs(failure.verify_tier_profile, service.verify_tier_profile)
        for schema in ("vj-component-cost/v40", "vj-component-cost/v41", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49"):
            self.assertIn(schema, service.SUPPORTED_TIER_PROFILE_SCHEMAS)

    def test_vj_only_worker_does_not_read_node_dependencies(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            seed = root / "seed.db"
            seed.write_bytes(b"fixture")

            def inventory(base, dependencies):
                self.assertNotIn(worker.ROOT / "benchmarks/http/node_modules", dependencies)
                raise StopAcquisition()

            args = ["worker", str(root / "vj"), "--vj-only", "--seed", str(seed), "--evidence", str(root / "out")]
            with patch.object(sys, "argv", args), patch.object(worker, "input_inventory", side_effect=inventory), \
                    patch.object(worker, "Process") as process:
                with self.assertRaises(StopAcquisition):
                    worker.main()
                process.assert_not_called()

    def test_computation_does_not_duplicate_the_archived_binary(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            binary = root / "vj"
            binary.write_bytes(b"unit fixture producer")
            output = root / "out"

            def before_build(*args, **kwargs):
                self.assertFalse((output / "producer-final").exists())
                raise StopAcquisition()

            args = ["computation", str(binary), "--evidence", str(output),
                    "--source-evidence-manifest", str(root/'core.json')]
            with patch.object(sys, "argv", args), \
                    patch.object(computation.gate, "acquisition_inputs", return_value={str(binary): computation.gate.digest(binary)}), \
                    patch('correctness_evidence.retain_input_reference') as archive, \
                    patch.object(computation.gate, "Process", side_effect=before_build):
                with self.assertRaises(StopAcquisition):
                    computation.main()
                archive.assert_called_once()

    def test_host_failure_rejects_crashes_and_unexpected_success(self) -> None:
        original = {"device":1, "inode":2, "mode":0o100644,
                    "bytesSha256":hashlib.sha256(b"root-file").hexdigest()}
        valid = {"exitCode": 1, "rootIsFile": True, "childExists": False,
                 "rootBefore":original, "rootAfter":original.copy(),
                 "owner":"vj", "stdout":failure.FAILURE_MARKER,
                 "stderr":"[component-http] filesystem_native_operation_failed:_20\nError: filesystem native operation failed: 20\n"}
        self.assertTrue(failure.expected_failure(valid))
        for change in ({"exitCode": 0}, {"exitCode": -11}, {"exitCode": True},
                       {"rootIsFile": False}, {"childExists": True}, {"stdout":""}, {"stderr":"type error"},
                       {"owner":"unknown"}, {"stderr":""}):
            with self.subTest(change=change):
                self.assertFalse(failure.expected_failure({**valid, **change}))
        for change in ({"bytesSha256":hashlib.sha256(b"corrupted").hexdigest()}, {"inode":3}, {"mode":0o120777}):
            self.assertFalse(failure.expected_failure({**valid, "rootAfter":{**original, **change}}))

    def test_computation_retains_exact_bytes_even_when_validation_fails(self) -> None:
        """The acquisition client must preserve the response actually received."""
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            child = type("ChildStub", (), {"poll":lambda self: None})()
            process = type("ProcessStub", (), {"directory":root, "process":child})()
            client = computation.ComputationClient(process, 12345, blog=False)
            response = computation.gate.Response("request-0000", 400, [], b'{"error":"invalid_limit"}')

            def observed(*args, **kwargs):
                kwargs["responses"].append(response)
                computation.gate.write_json(root / "request-0000.json", {"validated":False})
                raise computation.gate.CheckFailure("invalid headers")

            with patch.object(computation.gate.Client, "_expect_label", side_effect=observed):
                with self.assertRaises(computation.gate.CheckFailure):
                    client.expect("POST", "/work", 400, lambda _: True, data=-1)
            raw = json.loads((root / "request-0000.json").read_text())
            self.assertFalse(raw["validated"])
            self.assertEqual(base64.b64decode(raw["inputBase64"]), b"-1")
            self.assertEqual(base64.b64decode(raw["bodyBase64"]), response.body)

    def test_host_failure_replay_binds_the_raw_executed_program_and_output(self) -> None:
        from types import SimpleNamespace
        original = {"device":1, "inode":2, "mode":0o100644,
                    "bytesSha256":hashlib.sha256(b"root-file").hexdigest()}
        record = {"owner":"vj", "exitCode":1, "rootIsFile":True, "childExists":False,
                  "rootBefore":original, "rootAfter":original.copy(), "stdout":failure.FAILURE_MARKER,
                  "stderr":"[component-http] filesystem_native_operation_failed:_20\nError: filesystem native operation failed: 20\n"}
        owner = SimpleNamespace(binary=Path('/producer/vj'))
        root = Path('/retained/failure')
        command = {"command":[str(owner.binary),'run','--no-env',str(root/'hostEffectFailure.vj')]}
        payload = SimpleNamespace(root=root, files={'source-root':original['bytesSha256']},
            read=lambda name: record if name=='source.json' else command if name.endswith('command.json') else {'exit':1},
            bytes=lambda name: (record['stdout'] if name.endswith('stdout') else record['stderr']).encode())
        prerequisite.verify_host_failure_lane(owner,payload,'source',record)
        command['command'][-1]='/different/fixture.vj'
        with self.assertRaisesRegex(ValueError,'command'):
            prerequisite.verify_host_failure_lane(owner,payload,'source',record)
        command['command'][-1]=str(root/'hostEffectFailure.vj')
        payload.bytes=lambda name: b'parser error'
        with self.assertRaisesRegex(ValueError,'output'):
            prerequisite.verify_host_failure_lane(owner,payload,'source',record)


if __name__ == "__main__":
    unittest.main()
