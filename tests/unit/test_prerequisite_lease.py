"""A reused prerequisite must reject changed retained dependencies."""
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
sys.path.insert(0, str(ROOT / "scripts/maintenance"))
import prerequisite_lease as lease
import acquire_correctness_receipt as receipt_owner
import correctness_admission as admission
import correctness_evidence as evidence


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


class LeaseTests(unittest.TestCase):
    def test_candidate_completion_rejects_verifier_change(self):
        with tempfile.TemporaryDirectory() as temporary:
            gate = Path(temporary) / "gate.json"
            gate.write_text(json.dumps({"verifierInputs": {}}))
            candidate = admission._CandidateLease(gate.resolve(), sha(gate), receipt=Path("/unused"))
            with patch.object(admission, "_candidate_lease", candidate), \
                    patch.dict(admission.os.environ, {"VJ_ALLOW_CANDIDATE_CORRECTNESS": "1"}), \
                    patch.object(evidence, "verifier_input_identities", return_value={"current": "changed"}):
                with self.assertRaisesRegex(ValueError, "current prerequisite verifier changed"):
                    admission.finish_candidate_correctness(gate, Path("/binary"))

    def test_candidate_rejects_changed_current_verifier_before_reuse(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            gate = root / "gate.json"
            gate.write_text(json.dumps({"status": "passed-vj-complete-prerequisite", "verifierInputs": {}}))
            with patch.dict(admission.os.environ, {"VJ_ALLOW_CANDIDATE_CORRECTNESS": "1"}), \
                    patch.object(evidence, "verifier_input_identities", return_value={"current": "changed"}):
                with self.assertRaisesRegex(ValueError, "current prerequisite verifier changed"):
                    admission.qualify_gate(gate, root / "vj", candidate_mode=True, lease_receipt=root / "receipt")

    def test_candidate_completion_checks_original_pinned_owner(self):
        with tempfile.TemporaryDirectory() as temporary:
            gate = Path(temporary) / "gate.json"
            gate.write_text("{}")
            class Owner:
                def verify_unchanged(self):
                    raise ValueError("changed prerequisite")
            candidate = admission._CandidateLease(gate.resolve(), sha(gate), Owner())
            with patch.object(admission, "_candidate_lease", candidate), \
                    patch.dict(admission.os.environ, {"VJ_ALLOW_CANDIDATE_CORRECTNESS": "1"}):
                with self.assertRaisesRegex(ValueError, "changed prerequisite"):
                    admission.finish_candidate_correctness(gate, Path("/binary"))

    def test_changed_dependency_rejects_reuse(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary).resolve()
            binary, gate, dependency = root / "vj", root / "gate.json", root / "input"
            binary.write_bytes(b"vj")
            gate.write_text("{}")
            dependency.write_bytes(b"before")
            payload = root / "payload"
            payload.mkdir()
            receipt_dir = root / "receipt"
            (receipt_dir / "process").mkdir(parents=True)
            receipt = receipt_dir / "receipt.json"
            receipt.write_text(json.dumps({"payloadRoot": str(payload)}))
            command = [sys.executable, str(lease.CREATOR), "--binary", str(binary),
                       "--gate", str(gate), "--evidence", str(payload)]
            (receipt_dir / "process/command.json").write_text(json.dumps({"command": command}))
            record = {"schema": "vj.prerequisite-lease/v1", "gate": str(gate), "gateSha256": sha(gate),
                      "producerSha256": sha(binary), "sources": {},
                      "dependencies": {str(dependency): sha(dependency)}, "payloads": [],
                      "links": {}, "resolvedLinks": {}, "inputTrees": []}
            (payload / "lease.json").write_text(json.dumps(record))
            with patch.object(receipt_owner, "verify_receipt"), patch.object(lease, "program_inputs", return_value={}):
                self.assertEqual(lease.verify(receipt, binary, gate)["schema"], record["schema"])
                dependency.write_bytes(b"changed")
                with self.assertRaisesRegex(ValueError, "prerequisite input changed"):
                    lease.verify(receipt, binary, gate)
                historical = root / "historical.py"
                historical.write_bytes(b"before")
                snapshots = {sha(historical): {"path": str(historical), "sha256": sha(historical)}}
                with patch.object(lease, "is_acquisition_tool", return_value=True):
                    lease.verify(receipt, binary, gate, snapshots=snapshots)
                    historical.write_bytes(b"tampered")
                    with self.assertRaisesRegex(ValueError, "prerequisite input changed"):
                        lease.verify(receipt, binary, gate, snapshots=snapshots)

    def test_frozen_lease_replays_only_the_manifest_bound_source(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary).resolve()
            frozen, payload = root / "frozen", root / "payload"
            frozen.mkdir()
            payload.mkdir()
            binary, gate, manifest = root / "vj", root / "gate.json", root / "manifest.json"
            binary.write_bytes(b"vj")
            manifest.write_text(json.dumps({"sourceRoot": str(frozen)}))
            gate.write_text(json.dumps({"evidenceManifest": str(manifest),
                                        "evidenceManifestSha256": sha(manifest)}))
            receipt = root / "receipt.json"
            receipt.write_text(json.dumps({"payloadRoot": str(payload)}))
            (root / "process").mkdir()
            command = [sys.executable, str(lease.CREATOR), "--binary", str(binary),
                       "--gate", str(gate), "--evidence", str(payload)]
            (root / "process/command.json").write_text(json.dumps({"command": command}))
            (payload / "lease.json").write_text(json.dumps({
                "schema": "vj.prerequisite-lease/v1", "gate": str(gate), "gateSha256": sha(gate),
                "producerSha256": sha(binary), "sources": {}, "dependencies": {}, "payloads": [],
                "links": {}, "resolvedLinks": {}, "inputTrees": [],
            }))
            with patch.object(receipt_owner, "verify_receipt"), \
                    patch.object(lease, "program_inputs", return_value={}) as inventory:
                lease.verify(receipt, binary, gate)
                inventory.assert_called_once_with(binary, source_root=frozen)
                manifest.write_text("{}")
                with self.assertRaisesRegex(ValueError, "prerequisite evidence manifest changed"):
                    lease.verify(receipt, binary, gate)


if __name__ == "__main__":
    unittest.main()
