import contextlib
import io
import json
import tempfile
import unittest
from pathlib import Path
import sys
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from scripts.checks.product import check_vj_ga_remaining_modules as checker


class RemainingGaModulesTest(unittest.TestCase):
    def test_removed_accepted_modules_remain_in_checkpoint_score(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            ledger_path = root / "checkpoints.json"
            modules_path = root / "remaining.json"
            master_path = root / "master.json"
            ledger_path.write_text(json.dumps({
                "passed": 2,
                "total": 2,
                "percent": 100.0,
                "checkpoints": [
                    {"id": "1.1", "passed": True},
                    {"id": "1.2", "passed": True},
                ],
            }), encoding="utf-8")
            modules_path.write_text(json.dumps({
                "schema": "vj.ga.remaining-modules.v1",
                "passedAtCatalogCreation": 1,
                "totalAtCatalogCreation": 2,
                "modules": [],
            }), encoding="utf-8")
            master_path.write_text(json.dumps({
                "families": {"followup-checkpoint": {"passed": 2, "total": 2}},
                "overall": {"passed": 2, "total": 2, "percent": 100.0, "remaining": 0},
            }), encoding="utf-8")

            output = io.StringIO()
            with patch.object(checker, "LEDGER", ledger_path), \
                    patch.object(checker, "MODULES", modules_path), \
                    patch.object(checker, "MASTER", master_path), \
                    contextlib.redirect_stdout(output):
                status = checker.main()

        self.assertEqual(status, 0)
        result = json.loads(output.getvalue())
        self.assertEqual(result["familyView"]["accepted"], 2)
        self.assertEqual(result["familyView"]["openModules"], 0)


if __name__ == "__main__":
    unittest.main()
