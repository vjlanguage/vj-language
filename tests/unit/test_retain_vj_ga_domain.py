"""Retain independent boundary evidence without rerunning or changing its inputs."""
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location(
    "retained_ga_domain", ROOT / "scripts/maintenance/retain_vj_ga_domain.py")
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class RetainedGaDomainTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name).resolve()
        self.binary = self.root / "arm64/config/bin/vj"
        self.binary.parent.mkdir(parents=True)
        self.binary.write_bytes(b"current producer")
        self.producer = MODULE.digest(self.binary)
        self.identity = "arm64/config"
        self.fingerprint = "a" * 64
        self.fixture = self.root / "vjblog/tests/integration/hostEffectsProductContract.vj"
        self.fixture.parent.mkdir(parents=True)
        self.fixture.write_bytes(b"known host-effects fixture\n")
        self.output = self.root / "retained"
        self.receipts = {}
        self.payloads = {}
        for name, kwargs in (
            ("ROOT", {"new": self.root}),
            ("module_identity", {"return_value": (self.identity, self.producer)}),
            ("module_fingerprint", {"return_value": self.fingerprint}),
            ("receipt_is_current", {"return_value": True}),
            ("receipt_path", {"side_effect": lambda module_id, *_args: self.receipts[module_id]}),
        ):
            patcher = patch.object(MODULE.ga, name, **kwargs)
            patcher.start()
            self.addCleanup(patcher.stop)

    def write_json(self, path, value):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(json.dumps(value))

    def receipt(self, module_id):
        evidence = self.root / "runs" / module_id
        payload = evidence / "acceptance"
        payload.mkdir(parents=True)
        receipt = self.root / "receipts" / (module_id + ".json")
        self.receipts[module_id] = receipt
        self.payloads[module_id] = payload
        self.write_json(receipt, {
            "schema": "vjblog-ga-module-result/v1", "runnerContractVersion": MODULE.ga.RUNNER_CONTRACT_VERSION,
            "module": module_id, "status": "passed", "exitCode": 0, "scratchCleanup": "complete",
            "targetIdentity": self.identity, "producerSha256": self.producer,
            "moduleSourceFingerprint": self.fingerprint, "evidence": str(evidence)})
        return payload

    def host_modules(self):
        for lane in MODULE.LANES:
            payload = self.receipt("host-effects-" + lane)
            self.write_json(payload / "result.json", {
                "schema": "vjblog-host-effects/v2", "status": "passed", "lanes": [lane],
                "cleanupVerified": True, "nodeComparisons": "not run", "performance": "unknown"})
            (payload / (lane + ".log")).write_bytes(b"VJBLOG_HOST_EFFECTS_PASS\n")
            (payload / self.fixture.name).write_bytes(self.fixture.read_bytes())
            (payload / "identities.sha256").write_text(
                f"{self.producer}  {self.binary}\n{MODULE.digest(self.fixture)}  {self.fixture}\n")

    def acceptance(self, payload, result):
        result["files"] = MODULE.inventory(payload)
        self.write_json(payload / "acceptance.json", result)

    def package_module(self):
        payload = self.receipt("checked-package-invalidation")
        for name, expected in MODULE.PACKAGE_OUTPUTS.items():
            (payload / (name + ".log")).write_text(expected + "\n")
            phases = ["source.parse", "cpp.checked-program-lowering"] if name in (
                "lockfile-decoy-source", "second", "third") else ["artifact.file-read.digest"]
            (payload / (name + ".trace")).write_text(
                "\n".join(json.dumps({"phase": phase}) for phase in phases) + "\n")
        self.acceptance(payload, {"schema": "checked-package-invalidation/v1", "status": "passed-vj-only",
                                  "nodeComparisons": "not run", "mutations": 2,
                                  "runtimeBinary": str(self.binary)})
        return payload

    def cycle_module(self):
        payload = self.receipt("package-cycle-rejection")
        (payload / "stdout.log").write_bytes(b"")
        (payload / "stderr.log").write_bytes(b"Package admission encountered an import cycle\n")
        self.acceptance(payload, {
            "schema": "package-cycle-rejection/v1", "status": "passed-vj-only",
            "nodeComparisons": {"state": "not-run", "reason": "replacement correctness gate is incomplete"},
            "admission": {"cycleRejected": True, "beforeUserEffects": True, "exitCode": 0},
            "binary": {"path": str(self.binary), "sha256": self.producer}})
        return payload

    def test_host_retention_requires_all_lanes_and_preserves_sources(self):
        self.host_modules()
        before = {name: MODULE.inventory(path) for name, path in self.payloads.items()}
        manifest = MODULE.retain(self.binary, "host-effects", self.output)
        self.assertFalse(manifest["runtimeExecuted"])
        self.assertEqual(MODULE.read_json(self.output / "result.json")["lanes"], list(MODULE.LANES))
        for row in manifest["modules"]:
            source = self.payloads[row["module"]]
            self.assertEqual(MODULE.inventory(source), before[row["module"]])
            self.assertEqual(row["payloadRoot"], str(source))
            self.assertEqual(row["receipt"]["sha256"], MODULE.digest(self.receipts[row["module"]]))
            self.assertEqual(MODULE.inventory(self.output / row["retainedPayload"]), row["files"])
        (self.output / "input-modules/host-effects-source/source.log").write_text("changed output")
        self.assertEqual(MODULE.inventory(self.payloads["host-effects-source"]), before["host-effects-source"])

    def test_wrong_receipt_module_and_producer_are_rejected(self):
        for field, value in (("module", "other-module"), ("producerSha256", "b" * 64),
                             ("targetIdentity", "x86/config"), ("scratchCleanup", "incomplete")):
            with self.subTest(field=field):
                payload = self.cycle_module() if not self.receipts else self.payloads["package-cycle-rejection"]
                receipt = self.receipts["package-cycle-rejection"]
                original = receipt.read_bytes()
                changed = MODULE.read_json(receipt)
                changed[field] = value
                self.write_json(receipt, changed)
                with self.assertRaisesRegex(RuntimeError, "identity or acceptance differs"):
                    MODULE.retain(self.binary, "cycle", self.output)
                self.assertFalse(self.output.exists())
                receipt.write_bytes(original)

    def test_partial_host_lane_is_rejected_without_output(self):
        self.host_modules()
        payload = self.payloads["host-effects-program"]
        result = MODULE.read_json(payload / "result.json")
        result["lanes"] = ["source"]
        self.write_json(payload / "result.json", result)
        with self.assertRaisesRegex(RuntimeError, "lane is incomplete"):
            MODULE.retain(self.binary, "host-effects", self.output)
        self.assertFalse(self.output.exists())

    def test_host_marker_and_fixture_are_bound_to_current_inputs(self):
        self.host_modules()
        payload = self.payloads["host-effects-aot"]
        (payload / "aot.log").write_bytes(b"passed\n")
        with self.assertRaisesRegex(RuntimeError, "success marker differs"):
            MODULE.retain(self.binary, "host-effects", self.output)
        (payload / "aot.log").write_bytes(b"VJBLOG_HOST_EFFECTS_PASS\n")
        (payload / self.fixture.name).write_bytes(b"different fixture")
        with self.assertRaisesRegex(RuntimeError, "fixture differs"):
            MODULE.retain(self.binary, "host-effects", self.output)

    def test_package_preserves_acceptance_and_original_paths(self):
        payload = self.package_module()
        before = MODULE.inventory(payload)
        acceptance = (payload / "acceptance.json").read_bytes()
        manifest = MODULE.retain(self.binary, "package", self.output)
        self.assertEqual((self.output / "acceptance.json").read_bytes(), acceptance)
        self.assertEqual(MODULE.inventory(payload), before)
        self.assertEqual(manifest["modules"][0]["payloadRoot"], str(payload))
        self.assertEqual(MODULE.read_json(self.output / "acceptance.json")["runtimeBinary"], str(self.binary))

    def test_package_rejects_missing_raw_recheck_phase(self):
        payload = self.package_module()
        (payload / "second.trace").write_text('{"phase":"artifact.file-read.digest"}\n')
        result = MODULE.read_json(payload / "acceptance.json")
        result["files"]["second.trace"] = MODULE.digest(payload / "second.trace")
        self.write_json(payload / "acceptance.json", result)
        with self.assertRaisesRegex(RuntimeError, "skipped rechecking"):
            MODULE.retain(self.binary, "package", self.output)

    def test_cycle_retains_actual_comparison_object_and_raw_diagnostic(self):
        payload = self.cycle_module()
        original = (payload / "acceptance.json").read_bytes()
        MODULE.retain(self.binary, "cycle", self.output)
        self.assertEqual((self.output / "acceptance.json").read_bytes(), original)
        self.assertEqual((self.output / "stderr.log").read_bytes(), (payload / "stderr.log").read_bytes())

    def test_cycle_rejects_user_effects(self):
        payload = self.cycle_module()
        (payload / "stdout.log").write_bytes(b"UNEXPECTED_USER_EFFECT\n")
        result = MODULE.read_json(payload / "acceptance.json")
        result["files"]["stdout.log"] = MODULE.digest(payload / "stdout.log")
        self.write_json(payload / "acceptance.json", result)
        with self.assertRaisesRegex(RuntimeError, "effect boundary differs"):
            MODULE.retain(self.binary, "cycle", self.output)

    def test_input_mutation_during_copy_prevents_success(self):
        self.cycle_module()
        clone = MODULE.clone

        def change_receipt(source, destination):
            clone(source, destination)
            receipt = self.receipts["package-cycle-rejection"]
            record = MODULE.read_json(receipt)
            record["completedUtc"] = "changed"
            self.write_json(receipt, record)

        with patch.object(MODULE, "clone", side_effect=change_receipt):
            with self.assertRaisesRegex(RuntimeError, "input changed during retention"):
                MODULE.retain(self.binary, "cycle", self.output)
        self.assertFalse((self.output / "retained-modules.json").exists())


if __name__ == "__main__":
    unittest.main()
