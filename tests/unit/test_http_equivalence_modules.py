"""HTTP gate must not admit an incomplete isolated case population."""
from pathlib import Path
import sys
from types import SimpleNamespace
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
import check_http_equivalence_modules as modules


class HttpGateTests(unittest.TestCase):
    def test_missing_case_population_is_rejected(self):
        owner = SimpleNamespace(reference=lambda _: {"schema": "vj.isolated-http-pairs/v1", "cases": {}})
        with self.assertRaisesRegex(ValueError, "case population differs"):
            modules.check(owner, {})


if __name__ == "__main__":
    unittest.main()
