"""Compose isolated service passes without executing another service process."""
import importlib.util
import io
import json
from pathlib import Path
import tempfile
import tarfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location(
    "service_assembly", ROOT / "scripts/maintenance/assemble_vj_service_modules.py")
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)
from check_vj_complete_correctness_gate import check_service


class ServiceAssemblyTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name).resolve()
        self.binary = self.root / "target/config/bin/vj"
        self.binary.parent.mkdir(parents=True)
        self.binary.write_bytes(b"pinned product")
        self.producer = MODULE.digest(self.binary)
        self.identity = "aarch64-macos-test/ReleaseFast"
        self.receipts = {}
        self.payloads = {}
        self.output = self.root / "assembled"
        self.fingerprint = "a" * 64
        for lane in MODULE.LANES:
            for workload in MODULE.WORKLOADS:
                self.make_module(lane, workload)
        for name, value in (
            ("module_identity", (self.identity, self.producer)),
            ("module_fingerprint", self.fingerprint),
            ("receipt_is_current", True),
        ):
            self.patch(name, return_value=value)
        self.patch("receipt_path", side_effect=lambda module_id, *_args: self.receipts_by_id()[module_id])

    def patch(self, name, **kwargs):
        patcher = patch.object(MODULE.ga, name, **kwargs)
        result = patcher.start()
        self.addCleanup(patcher.stop)
        return result

    def receipts_by_id(self):
        return {f"service-correctness-{lane}-{workload}": path
                for (lane, workload), path in self.receipts.items()}

    def write(self, path, value):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(json.dumps(value))

    def make_process(self, directory, verb="run", entry="input.vj"):
        self.write(directory / "command.json", {"command": [str(self.binary), verb, "--no-env", entry]})
        self.write(directory / "exit.json", {"exit": 0, "expectedExit": 0, "forced": False,
                   "childReaped": True, "processGroupExited": True, "interrupted": None, "retirementError": None})

    def make_module(self, lane, workload):
        module_id = f"service-correctness-{lane}-{workload}"
        payload = self.root / module_id / "service-correctness"
        payload.mkdir(parents=True)
        receipt = self.root / "receipts" / (module_id + ".json")
        self.receipts[(lane, workload)] = receipt
        self.payloads[(lane, workload)] = payload
        count_key = workload + "ValidatedResponses"
        count = MODULE.expected_service_response_counts(False)[count_key]
        self.write(payload / "acceptance.json", {
            "status": "passed-scoped", "inputStability": "verified", "workloads": [workload],
            "lanes": {lane: {"status": "passed", count_key: count}},
            "packageRoot": str(ROOT), **{mode: False for mode in MODULE.MODES}})
        identities = {str(self.binary): self.producer}
        for name in ("identities.json", "identities-final.json"):
            self.write(payload / name, identities)
        (payload / "inputs.tar.gz").write_bytes(b"retained acquisition archive")
        self.write(payload / "input-archive.json", {"schema": "vj.input-archive.v1", "path": "inputs.tar.gz",
                   "sha256": MODULE.digest(payload / "inputs.tar.gz"), "bytes": (payload / "inputs.tar.gz").stat().st_size,
                   "entries": len(identities), "byteVerification": "passed"})
        request_root = payload / lane / ("express" if workload == "express" else "blog/api")
        response = {"validated": True, "status": 200, "bodyBytes": 2,
                    "bodySha256": "b" * 64, "canonicalBodySha256": "b" * 64}
        for index in range(count - 1):
            self.write(request_root / f"request-{index:04d}.json", response)
        self.write(request_root / "readiness-0000.json", {"validated": False})
        self.write(request_root / "readiness-0001.json", response)
        roles = ("express",) if workload == "express" else ("migration", "api", "worker")
        artifacts = {}
        for role in roles:
            process_root = payload / lane / "express" if workload == "express" else payload / lane / "blog" / role
            if lane != "source":
                artifact = payload / "artifacts" / lane / (role + ".vjp")
                artifact.parent.mkdir(parents=True, exist_ok=True)
                artifact.write_bytes((lane + role).encode())
                artifacts[str(artifact)] = MODULE.digest(artifact)
                self.make_process(payload / "build" / lane / role, "build")
                entry = str(artifact)
            else:
                entry = "input.vj"
            self.make_process(process_root, entry=entry)
        if artifacts:
            self.write(payload / "artifact-identities.json", artifacts)
        if workload == "blog":
            self.write(payload / lane / "blog/database.json", {
                "integrity": "ok", "semanticStateSha256": "c" * 64, "tables": {"posts": {}}})
        self.write(receipt, {"schema": "vjblog-ga-module-result/v1", "runnerContractVersion": MODULE.ga.RUNNER_CONTRACT_VERSION,
                   "moduleSourceFingerprint": self.fingerprint, "module": module_id, "status": "passed", "exitCode": 0,
                   "scratchCleanup": "complete", "targetIdentity": self.identity, "producerSha256": self.producer,
                   "evidence": str(payload.parent), "command": ["python3",
                   str(ROOT / "scripts/checks/product/check_vj_service_correctness.py"), str(self.binary),
                   "--evidence", str(payload), "--lanes", lane, "--workloads", workload]})

    def change_json(self, path, mutate):
        value = json.loads(path.read_text())
        mutate(value)
        self.write(path, value)

    def assemble(self, acquisition_tool_index=None):
        return MODULE.assemble(self.binary, self.output, self.receipts,
                               acquisition_tool_index=acquisition_tool_index)

    def retained_tool_index(self):
        tool = self.root / "frozen/checker.py"
        tool.parent.mkdir()
        tool.write_bytes(b"retained acquisition checker")
        sha256 = MODULE.digest(tool)
        index = self.root / "tool-snapshots.json"
        self.write(index, {sha256: {"path": str(tool), "sha256": sha256}})
        for payload in self.payloads.values():
            for name in ("identities.json", "identities-final.json"):
                self.change_json(payload / name, lambda row: row.update({
                    str(ROOT / "scripts/checks/product/check_vj_service_correctness.py"): sha256}))
            self.change_json(payload / "input-archive.json", lambda row: row.update(entries=2))
        self.patch("module_fingerprint", return_value="d" * 64)
        self.patch("receipt_is_current", return_value=False)
        patcher = patch.object(MODULE, "program_inputs", return_value={str(self.binary): self.producer})
        program_inputs = patcher.start()
        self.addCleanup(patcher.stop)
        return index, program_inputs

    def test_six_passes_are_retained_with_original_provenance(self):
        result = self.assemble()
        self.assertEqual(result["status"], "passed-scoped")
        self.assertEqual(result["scoreIncrement"], 0)
        manifest = json.loads((self.output / "input-modules.json").read_text())
        self.assertEqual(len(manifest["modules"]), 6)
        self.assertEqual(len(manifest["retainedCore"]), 4)
        for lane in MODULE.LANES:
            self.assertEqual(result["lanes"][lane], {
                "status": "passed", "expressValidatedResponses": 8, "blogValidatedResponses": 101})
            for workload in MODULE.WORKLOADS:
                process = "express" if workload == "express" else "blog/api"
                original = self.payloads[(lane, workload)] / lane / process / "command.json"
                self.assertEqual((self.output / lane / process / "command.json").read_bytes(), original.read_bytes())
        self.assertEqual((self.output / "inputs.tar.gz").read_bytes(), b"retained acquisition archive")
        self.assertTrue(result["crossLaneResponseComparison"]["canonicalResponseHashesMatch"])
        self.assertTrue(result["crossLaneDatabaseState"]["allLaneStatesEqual"])
        artifacts = json.loads((self.output / "artifact-identities.json").read_text())
        self.assertEqual(len(artifacts), 8)
        self.assertTrue(all(str(self.output) not in path for path in artifacts))
        payload = SimpleNamespace(
            root=self.output,
            files={path.relative_to(self.output).as_posix(): MODULE.digest(path)
                   for path in self.output.rglob("*") if path.is_file()},
            read=lambda name: json.loads((self.output / name).read_text()))
        self.assertEqual(check_service(SimpleNamespace(cohort=lambda _role: payload)), {
            "lanes": ["aot", "program", "source"], "expressResponsesPerLane": 8, "blogResponsesPerLane": 101})

    def test_rejects_mismatched_producer(self):
        self.change_json(self.receipts[("aot", "blog")], lambda row: row.update(producerSha256="d" * 64))
        with self.assertRaisesRegex(RuntimeError, "identity or acceptance"):
            self.assemble()
        self.assertFalse(self.output.exists())

    def test_rejects_changed_before_after_inputs(self):
        self.change_json(self.payloads[("source", "blog")] / "identities-final.json",
                         lambda row: row.update(extra="d" * 64))
        with self.assertRaisesRegex(RuntimeError, "acquisition inputs changed"):
            self.assemble()

    def test_rejects_different_acquisition_inputs(self):
        payload = self.payloads[("source", "blog")]
        for name in ("identities.json", "identities-final.json"):
            self.change_json(payload / name, lambda row: row.update(other="d" * 64))
        self.change_json(payload / "input-archive.json", lambda row: row.update(entries=2))
        with self.assertRaisesRegex(RuntimeError, "different acquisition inputs"):
            self.assemble()

    def test_rejects_wrong_lane_or_workload(self):
        for field, value in (("lanes", {"source": {"status": "passed"}}), ("workloads", ["express"])):
            with self.subTest(field=field):
                path = self.payloads[("aot", "blog")] / "acceptance.json"
                original = path.read_bytes()
                self.change_json(path, lambda row: row.update({field: value}))
                with self.assertRaisesRegex(RuntimeError, "isolated normal-mode"):
                    self.assemble()
                path.write_bytes(original)

    def test_rejects_incomplete_response_coverage(self):
        (self.payloads[("program", "blog")] / "program/blog/api/request-0000.json").unlink()
        with self.assertRaisesRegex(RuntimeError, "raw service response population"):
            self.assemble()

    def test_rejects_receipt_outside_canonical_ga_location(self):
        copied = self.root / "copied-receipt.json"
        copied.write_bytes(self.receipts[("source", "express")].read_bytes())
        self.receipts = dict(self.receipts)
        canonical = self.receipts_by_id()
        self.patch("receipt_path", side_effect=lambda module_id, *_args: canonical[module_id])
        self.receipts[("source", "express")] = copied
        with self.assertRaisesRegex(RuntimeError, "not the current GA receipt"):
            self.assemble()

    def test_rejects_dirty_process_retirement(self):
        self.change_json(self.payloads[("aot", "blog")] / "aot/blog/worker/exit.json",
                         lambda row: row.update(forced=True))
        with self.assertRaisesRegex(RuntimeError, "did not retire cleanly"):
            self.assemble()

    def test_rejects_missing_lane_workload_module(self):
        del self.receipts[("source", "blog")]
        with self.assertRaisesRegex(RuntimeError, "exactly six"):
            self.assemble()

    def test_rejects_missing_database_state_digest(self):
        self.change_json(self.payloads[("program", "blog")] / "program/blog/database.json",
                         lambda row: row.pop("semanticStateSha256"))
        with self.assertRaisesRegex(RuntimeError, "semantic-state digest is missing"):
            self.assemble()
        acceptance = json.loads((self.output / "acceptance.json").read_text())
        self.assertEqual(acceptance["status"], "failed")
        self.assertNotIn("inputStability", acceptance)

    def test_rejects_different_response_statuses(self):
        self.change_json(self.payloads[("aot", "express")] / "aot/express/request-0000.json",
                         lambda row: row.update(status=500))
        with self.assertRaisesRegex(RuntimeError, "responses or statuses differ"):
            self.assemble()

    def test_retained_tool_pin_accepts_original_fingerprint_and_preserves_receipt_bytes(self):
        index, _program_inputs = self.retained_tool_index()
        before = {path: path.read_bytes() for path in self.receipts.values()}
        with self.assertRaisesRegex(RuntimeError, "not the current GA receipt"):
            self.assemble()
        result = self.assemble(index)
        self.assertEqual(result["status"], "passed-scoped")
        manifest = json.loads((self.output / "input-modules.json").read_text())
        for module in manifest["modules"]:
            self.assertEqual(module["moduleSourceFingerprint"], self.fingerprint)
            self.assertEqual(module["currentModuleSourceFingerprint"], "d" * 64)
            self.assertEqual(module["acquisitionToolReplay"]["programInputs"], "current-byte-identical")
        self.assertTrue(all(path.read_bytes() == original for path, original in before.items()))

    def test_retained_tool_pin_rejects_changed_program_input(self):
        index, program_inputs = self.retained_tool_index()
        program = str(self.root / "application.vj")
        for payload in self.payloads.values():
            for name in ("identities.json", "identities-final.json"):
                self.change_json(payload / name, lambda row: row.update({program: "b" * 64}))
            self.change_json(payload / "input-archive.json", lambda row: row.update(entries=3))
        program_inputs.return_value = {str(self.binary): self.producer, program: "c" * 64}
        with self.assertRaisesRegex(RuntimeError, "program inputs differ"):
            self.assemble(index)
        self.assertFalse(self.output.exists())

    def test_retained_tool_snapshot_bytes_are_authenticated(self):
        index, _program_inputs = self.retained_tool_index()
        (self.root / "frozen/checker.py").write_bytes(b"changed retained tool")
        with self.assertRaisesRegex(RuntimeError, "tool bytes differ"):
            self.assemble(index)

    def test_original_archive_authenticates_a_tool_missing_from_the_snapshot_index(self):
        index, _program_inputs = self.retained_tool_index()
        tool_bytes = (self.root / "frozen/checker.py").read_bytes()
        unrelated = self.root / "frozen/other.py"
        unrelated.write_bytes(b"another retained tool")
        unrelated_sha256 = MODULE.digest(unrelated)
        self.write(index, {unrelated_sha256: {"path": str(unrelated), "sha256": unrelated_sha256}})
        buffer = io.BytesIO()
        with tarfile.open(fileobj=buffer, mode="w:gz") as archive:
            sources = {str(self.binary): self.binary.read_bytes(),
                       str(ROOT / "scripts/checks/product/check_vj_service_correctness.py"): tool_bytes}
            for name, data in sources.items():
                member = tarfile.TarInfo(name.lstrip("/"))
                member.size = len(data)
                archive.addfile(member, io.BytesIO(data))
        for payload in self.payloads.values():
            archive_path = payload / "inputs.tar.gz"
            archive_path.write_bytes(buffer.getvalue())
            self.change_json(payload / "input-archive.json", lambda row: row.update(
                bytes=archive_path.stat().st_size, sha256=MODULE.digest(archive_path)))
        self.assertEqual(self.assemble(index)["status"], "passed-scoped")
        manifest = json.loads((self.output / "input-modules.json").read_text())
        for module in manifest["modules"]:
            proof = next(iter(module["acquisitionToolReplay"]["acquisitionTools"].values()))
            self.assertIn("archive", proof)


if __name__ == "__main__":
    unittest.main()
