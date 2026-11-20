"""Blog evidence validation must not depend on unrelated module verifiers."""
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/checks/product'))
from correctness_evidence import verifier_input_paths


class BlogVerifierIsolationTests(unittest.TestCase):
    def test_worker_and_http_case_verifiers_are_not_dependencies(self):
        paths = verifier_input_paths(ROOT / 'scripts/checks/product/check_blog_equivalence_modules.py')
        names = {path.name for path in paths}
        self.assertIn('correctness_module_pins.py', names)
        self.assertNotIn('verify_worker_equivalence_module.py', names)
        self.assertNotIn('verify_http_equivalence_module.py', names)
        self.assertNotIn('http_case_catalog.py', names)


if __name__ == '__main__':
    unittest.main()
