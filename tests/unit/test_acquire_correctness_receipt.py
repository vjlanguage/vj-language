"""Acquisition receipts must reflect real process and input observations."""
import importlib.util
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location(
    "receipt_owner", ROOT / "scripts/maintenance/acquire_correctness_receipt.py"
)
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class ReceiptTests(unittest.TestCase):
    def test_fixed_source_inventory_avoids_repeated_source_scan(self):
        fixed = {"source": "source-hash"}
        with patch.object(MODULE, "program_inputs", side_effect=AssertionError("repeated scan")):
            sources, inputs = MODULE.observed_inputs(
                ROOT / "unused-test-producer", [sys.executable, "-c", "pass"], source_inventory=fixed)
        self.assertEqual(sources, fixed)
        self.assertEqual(inputs["source"], "source-hash")

    def test_tool_graph_cache_is_scoped_to_historical_source_set(self):
        script = Path(MODULE.__file__).resolve()
        cache = {}
        with patch.object(MODULE, "verifier_input_paths", return_value={script}) as graph:
            for _ in range(2):
                MODULE.observed_inputs(ROOT / "unused-test-producer", [sys.executable, str(script)],
                                       source_inventory={}, tool_closures=cache)
            self.assertEqual(graph.call_count, 1)
            MODULE.observed_inputs(ROOT / "unused-test-producer", [sys.executable, str(script)],
                                   source_inventory={}, tool_closures=cache,
                                   source_overrides={script: script})
            self.assertEqual(graph.call_count, 2)

    def test_historical_closure_uses_retained_dependency_source(self):
        from correctness_evidence import verifier_input_paths
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary).resolve()
            product = root / "scripts/checks/product"
            product.mkdir(parents=True)
            owner, helper, new = (product / name for name in ("owner.py", "helper.py", "new.py"))
            owner.write_text("import helper\n")
            helper.write_text("import new\n")
            new.write_text("value = 1\n")
            retained = root / "retained.py"
            retained.write_text("value = 0\n")
            current = verifier_input_paths(owner, repository_root=root)
            historical = verifier_input_paths(owner, repository_root=root,
                                              source_overrides={helper: retained})
            self.assertIn(new, current)
            self.assertEqual(historical, {owner, helper})

    def make_receipt(self, root, inputs):
        binary = root / "vj"
        binary.write_bytes(b"producer")
        payload = root / "payload"
        script = f"from pathlib import Path; p=Path({str(payload)!r}); p.mkdir(); (p/'result').write_text('ok')"
        sources = {"source": "source-hash"}
        with patch.object(MODULE, "observed_inputs", return_value=(sources, inputs)):
            self.assertEqual(MODULE.acquire(binary, root / "receipt", payload,
                                            [sys.executable, "-c", script], 10), 0)
        return binary, root / "receipt/receipt.json", sources

    def test_broad_receipt_replays_after_unrelated_checker_and_collector_change(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary).resolve()
            collector = str(Path(MODULE.__file__).resolve())
            inputs = {"source": "source-hash", "checker.py": "checker-hash",
                      "unrelated.py": "unrelated-old-hash", collector: "collector-old-hash"}
            binary, receipt, sources = self.make_receipt(root, inputs)
            required = {"source": "source-hash", "checker.py": "checker-hash",
                        collector: "collector-new-hash"}
            with patch.object(MODULE, "observed_inputs", return_value=(sources, required)):
                MODULE.verify_receipt(receipt, binary)
            self.assertEqual(json.loads(Path(json.loads(receipt.read_text())["inputsBefore"]["path"]).read_text()),
                             inputs)

    def test_required_checker_or_transitive_dependency_drift_rejects_replay(self):
        for name in ("checker.py", "transitive-helper.py"):
            with self.subTest(name=name), tempfile.TemporaryDirectory() as temporary:
                inputs = {"source": "source-hash", "checker.py": "checker-hash",
                          "transitive-helper.py": "helper-hash", "unrelated.py": "old-hash"}
                binary, receipt, sources = self.make_receipt(Path(temporary).resolve(), inputs)
                required = {key: value for key, value in inputs.items() if key != "unrelated.py"}
                required[name] = "changed-required-hash"
                with patch.object(MODULE, "observed_inputs", return_value=(sources, required)):
                    with self.assertRaisesRegex(ValueError, "acquisition inputs changed"):
                        MODULE.verify_receipt(receipt, binary)

    def test_missing_newly_required_input_rejects_replay(self):
        with tempfile.TemporaryDirectory() as temporary:
            inputs = {"source": "source-hash", "checker.py": "checker-hash"}
            binary, receipt, sources = self.make_receipt(Path(temporary).resolve(), inputs)
            required = dict(inputs, **{"new-helper.py": "new-helper-hash"})
            with patch.object(MODULE, "observed_inputs", return_value=(sources, required)):
                with self.assertRaisesRegex(ValueError, "acquisition inputs changed"):
                    MODULE.verify_receipt(receipt, binary)

    def test_before_after_drift_rejects_even_when_changed_input_is_now_unrelated(self):
        with tempfile.TemporaryDirectory() as temporary:
            inputs = {"source": "source-hash", "checker.py": "checker-hash", "unrelated.py": "old-hash"}
            binary, receipt, sources = self.make_receipt(Path(temporary).resolve(), inputs)
            record = json.loads(receipt.read_text())
            after_path = Path(record["inputsAfter"]["path"])
            after = json.loads(after_path.read_text())
            after["unrelated.py"] = "changed-during-acquisition"
            after_path.write_text(json.dumps(after))
            record["inputsAfter"]["sha256"] = MODULE.digest(after_path)
            receipt.write_text(json.dumps(record))
            required = {"source": "source-hash", "checker.py": "checker-hash"}
            with patch.object(MODULE, "observed_inputs", return_value=(sources, required)):
                with self.assertRaisesRegex(ValueError, "acquisition inputs changed"):
                    MODULE.verify_receipt(receipt, binary)

    def test_observed_inputs_include_command_closure_and_exclude_sibling_checker(self):
        owner = ROOT / "scripts/checks/product/check_vj_cleanup_tiered_vj_only.py"
        helper = ROOT / "scripts/checks/product/check_vj_service_correctness.py"
        transitive_helper = ROOT / "scripts/checks/product/input_capsule.py"
        sibling = ROOT / "scripts/checks/product/check_vj_host_effect_failure_equivalence.py"
        guard = ROOT / "scripts/lib/maintenance/with_vj_build_lock.py"
        sources = {"source": "source-hash"}
        with patch.object(MODULE, "program_inputs", return_value=sources):
            observed_sources, inputs = MODULE.observed_inputs(
                ROOT / "unused-test-producer", [sys.executable, str(owner)])
        self.assertEqual(observed_sources, sources)
        for path in (owner, helper, transitive_helper, guard, Path(sys.executable).resolve()):
            self.assertEqual(inputs[str(path)], MODULE.digest(path))
        self.assertNotIn(str(sibling), inputs)

    def test_changed_acquisition_tool_requires_its_retained_source_bytes(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary).resolve()
            snapshot = root / "checker-before.py"
            snapshot.write_text("value = 1\n")
            acquired = MODULE.digest(snapshot)
            checker = str(ROOT / "scripts/checks/product/check_vj_host_effect_failure_equivalence.py")
            inputs = {"source": "source-hash", checker: acquired}
            binary, receipt, sources = self.make_receipt(root, inputs)
            retained = {acquired: {"path": str(snapshot), "sha256": acquired}}
            required = {"source": "source-hash", checker: "current-checker-hash"}
            with patch.object(MODULE, "observed_inputs", return_value=(sources, required)):
                MODULE.verify_receipt(receipt, binary, retained_tool_snapshots=retained)
                snapshot.write_text("value = 2\n")
                with self.assertRaisesRegex(ValueError, "acquisition inputs changed"):
                    MODULE.verify_receipt(receipt, binary, retained_tool_snapshots=retained)

    def test_retained_tool_bytes_cannot_replace_changed_program_inputs(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary).resolve()
            snapshot = root / "program-before.vj"
            snapshot.write_text("func main() -> int { return 1; }\n")
            acquired = MODULE.digest(snapshot)
            program = str(ROOT / "tests/integration/http/computeCancellation.vj")
            inputs = {"source": "source-hash", program: acquired}
            binary, receipt, sources = self.make_receipt(root, inputs)
            retained = {acquired: {"path": str(snapshot), "sha256": acquired}}
            required = {"source": "source-hash", program: "current-program-hash"}
            with patch.object(MODULE, "observed_inputs", return_value=(sources, required)):
                with self.assertRaisesRegex(ValueError, "acquisition inputs changed"):
                    MODULE.verify_receipt(receipt, binary, retained_tool_snapshots=retained)

    def test_real_child_and_stable_inputs_produce_receipt(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary).resolve()
            binary = root / "vj"
            binary.write_bytes(b"producer")
            output = root / "receipt"
            payload = root / "payload"
            script = f"from pathlib import Path; p=Path({str(payload)!r}); p.mkdir(); (p/'result').write_text('ok')"
            with patch.object(MODULE, "observed_inputs", return_value=({"source": "hash"}, {"source": "hash"})):
                code = MODULE.acquire(binary, output, payload, [sys.executable, "-c", script], 10)
            self.assertEqual(code, 0)
            receipt = json.loads((output / "receipt.json").read_text())
            self.assertEqual(receipt["status"], "passed")
            retirement = json.loads(Path(receipt["retirement"]["path"]).read_text())
            self.assertTrue(retirement["childReaped"] and retirement["processGroupExited"])
            self.assertEqual(retirement["exit"], 0)
            inventory = json.loads(Path(receipt["payloadInventory"]["path"]).read_text())
            self.assertEqual(inventory, {"result": MODULE.digest(payload / "result")})
            with patch.object(MODULE, "observed_inputs", return_value=({"source": "hash"}, {"source": "hash"})):
                MODULE.verify_receipt(output / "receipt.json", binary)
                other = root / "other-source.json"
                other.write_bytes(Path(receipt["sourceBefore"]["path"]).read_bytes())
                forged = dict(receipt)
                forged["sourceBefore"] = {"path": str(other), "sha256": MODULE.digest(other)}
                (output / "receipt.json").write_text(json.dumps(forged))
                with self.assertRaisesRegex(ValueError, "another acquisition"):
                    MODULE.verify_receipt(output / "receipt.json", binary)
                (output / "receipt.json").write_text(json.dumps(receipt))
                source_before = Path(receipt["sourceBefore"]["path"])
                original = source_before.read_bytes()
                source_before.write_text('{}')
                with self.assertRaisesRegex(ValueError, "receipt reference changed"):
                    MODULE.verify_receipt(output / "receipt.json", binary)
                source_before.write_bytes(original)
                (payload / "result").write_text("tampered")
                with self.assertRaisesRegex(ValueError, "payload changed"):
                    MODULE.verify_receipt(output / "receipt.json", binary)

    def test_failed_child_and_input_drift_are_not_accepted(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary).resolve()
            binary = root / "vj"
            binary.write_bytes(b"producer")
            for name, command, inventories in (
                ("failure", [sys.executable, "-c", "raise SystemExit(7)"], [({"a": "1"}, {"a": "1"}), ({"a": "1"}, {"a": "1"})]),
                ("drift", [sys.executable, "-c", "pass"], [({"a": "1"}, {"a": "1"}), ({"a": "2"}, {"a": "2"})]),
            ):
                with self.subTest(name=name), patch.object(MODULE, "observed_inputs", side_effect=inventories):
                    self.assertEqual(MODULE.acquire(binary, root / name, root / (name + '-payload'), command, 10), 1)
                    receipt = json.loads((root / name / "receipt.json").read_text())
                    self.assertEqual(receipt["status"], "failed")
                    self.assertTrue(Path(receipt["retirement"]["path"]).is_file())

    def test_existing_or_symlinked_payload_is_rejected(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary).resolve()
            binary = root / "vj"
            binary.write_bytes(b"producer")
            payload = root / "payload"
            payload.mkdir()
            with self.assertRaisesRegex(ValueError, "must not exist"):
                MODULE.acquire(binary, root / "receipt", payload, [sys.executable, "-c", "pass"], 10)
            link = root / "link"
            link.symlink_to(payload, target_is_directory=True)
            with self.assertRaisesRegex(ValueError, "must not exist"):
                MODULE.acquire(binary, root / "receipt", link, [sys.executable, "-c", "pass"], 10)

    def test_expected_nonzero_is_recorded_as_incomplete_not_passed(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary).resolve()
            binary = root / "vj"
            binary.write_bytes(b"producer")
            payload = root / "payload"
            script = f"from pathlib import Path; p=Path({str(payload)!r}); p.mkdir(); (p/'result').write_text('incomplete'); raise SystemExit(1)"
            with patch.object(MODULE, "observed_inputs", return_value=({"a": "1"}, {"a": "1"})):
                self.assertEqual(MODULE.acquire(binary, root / "receipt", payload,
                                                [sys.executable, "-c", script], 10, 1), 0)
                path = root / "receipt/receipt.json"
                self.assertEqual(json.loads(path.read_text())["status"], "completed-expected-nonzero")
                with self.assertRaisesRegex(ValueError, "did not pass"):
                    MODULE.verify_receipt(path, binary)
                MODULE.verify_receipt(path, binary, allow_nonzero=True)


if __name__ == "__main__":
    unittest.main()
