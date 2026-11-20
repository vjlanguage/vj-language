"""The worker gate rejects an incomplete independent module population."""
from pathlib import Path
import sys
from types import SimpleNamespace
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
import check_worker_equivalence_modules as modules


class WorkerGateTests(unittest.TestCase):
    def test_missing_module_population_is_rejected(self):
        owner = SimpleNamespace(reference=lambda _: {"schema": "vj.isolated-worker-pairs/v1", "modules": {}})
        with self.assertRaisesRegex(ValueError, "worker module population differs"):
            modules.check(owner, {})


if __name__ == "__main__":
    unittest.main()
