"""Keep modular cancellation replay bound to each acquisition's original paths."""
import importlib.util
import json
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
SPEC = importlib.util.spec_from_file_location(
    "combined_http_cancellation",
    ROOT / "scripts/checks/product/check_vj_combined_http_cancellation.py")
MODULE = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = MODULE
SPEC.loader.exec_module(MODULE)


class CombinedCancellationReplayTests(unittest.TestCase):
    def test_modular_scenario_replay_uses_original_acquisition_root(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary).resolve()
            matrix = root / "composition"
            payloads = root / "modules"
            matrix.mkdir()
            references = []
            for lane in ("source", "program", "aot"):
                for scenario in ("cancel", "drainAbort", "drainComplete"):
                    module = lane + "-" + scenario
                    payload = payloads / module
                    (payload / lane / scenario / "process").mkdir(parents=True)
                    references.append({"moduleId": module, "payload": str(payload)})
            (matrix / "input-modules.json").write_text(json.dumps(references))

            actual = MODULE.matrix_scenario_root(matrix, {"lane": "source", "scenario": "cancel"})

            self.assertEqual(actual, payloads / "source-cancel" / "source" / "cancel")
            self.assertNotEqual(actual, matrix / "source" / "cancel")

    def test_legacy_matrix_replay_uses_matrix_scenario_root(self):
        with tempfile.TemporaryDirectory() as temporary:
            matrix = Path(temporary).resolve()

            actual = MODULE.matrix_scenario_root(matrix, {"lane": "program", "scenario": "drainAbort"})

            self.assertEqual(actual, matrix / "program" / "drainAbort")


if __name__ == "__main__":
    unittest.main()
