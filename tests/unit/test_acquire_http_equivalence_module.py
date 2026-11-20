"""HTTP module acquisition rejects unowned case selection."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
import acquire_http_equivalence_module as module


class HttpModuleTests(unittest.TestCase):
    def test_unknown_case_does_not_start_gate_or_runtime(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            binary, gate = root / "vj", root / "gate.json"
            binary.write_bytes(b"binary")
            gate.write_text("{}")
            args = ["module", "--vj", str(binary), "--correctness-gate", str(gate),
                    "--candidate-correctness", "--case", "not-a-case", "--evidence", str(root / "output")]
            with patch.object(sys, "argv", args), patch.dict(module.os.environ, {}, clear=True), \
                    patch.object(module, "qualify_gate") as qualify:
                with self.assertRaisesRegex(ValueError, "missing or ambiguous"):
                    module.main()
                qualify.assert_not_called()
                self.assertFalse((root / "output").exists())


if __name__ == "__main__":
    unittest.main()
