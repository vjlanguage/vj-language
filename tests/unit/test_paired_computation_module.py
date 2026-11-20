"""Pair verification binds the producer target before admitting receipts."""
import json
from pathlib import Path
import sys
import tempfile
import unittest
from types import SimpleNamespace

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/maintenance"))
import verify_paired_computation_module as pair
import check_paired_computation_modules as modules


class PairTargetTests(unittest.TestCase):
    def test_rejects_target_different_from_producer_build(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "bin").mkdir()
            binary = root / "bin/vj"
            identity = {"schema": "vj-build-info/v1", "executionSolution": "component-runtime",
                        "startupPolicy": "component", "buildConfiguration": {
                            "target": "macos-aarch64", "targetTriple": "aarch64-macos.actual",
                            "optimization": "ReleaseFast", "linkage": "static",
                            "sanitizer": "none", "llvmAvailable": True}}
            binary.write_text(f"#!{sys.executable}\nprint({json.dumps(identity)!r})\n")
            binary.chmod(0o755)
            with self.assertRaisesRegex(ValueError, "producer target identity differs"):
                pair.verify(binary, "source-cancel", root / "vj", root / "node",
                            root / "snapshots", "aarch64-macos.other")

    def test_rejects_incomplete_module_population(self):
        evidence = SimpleNamespace(reference=lambda _: {
            "schema": "vj.isolated-computation-pairs/v1", "modules": {"source-cancel": {}}})
        with self.assertRaisesRegex(ValueError, "isolated pair population differs"):
            modules.check(evidence, {})


if __name__ == "__main__":
    unittest.main()
