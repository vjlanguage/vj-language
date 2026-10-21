"""Ensure admission counts cannot substitute for distinct declared providers."""
import importlib.util
import hashlib
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location('manifest_diamond', ROOT / 'engine/cpp/tests/manifest_provider_diamond_test.py')
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class ProviderWitnessTest(unittest.TestCase):
    roots = [ROOT / 'left', ROOT / 'right']

    def event(self, root):
        return {'phase': 'cpp.package.checked-provider.admitted.' + hashlib.sha256(str(root.resolve()).encode()).hexdigest()}

    def test_distinct_declared_roots(self):
        MODULE.verify_provider_admissions([self.event(root) for root in reversed(self.roots)], self.roots)

    def test_duplicate_witness_cannot_replace_second_provider(self):
        with self.assertRaises(AssertionError):
            MODULE.verify_provider_admissions([self.event(self.roots[0])] * 2, self.roots)

    def test_unrelated_witness_or_old_count_only_event_rejects(self):
        for events in ([self.event(self.roots[0]), self.event(ROOT / 'foreign')],
                       [{'phase': 'cpp.package.checked-provider.admitted'}] * 2):
            with self.subTest(events=events), self.assertRaises(AssertionError):
                MODULE.verify_provider_admissions(events, self.roots)

    def test_artifact_run_must_not_admit_providers(self):
        MODULE.verify_provider_admissions([], [])
        with self.assertRaises(AssertionError):
            MODULE.verify_provider_admissions([self.event(self.roots[0])], [])


if __name__ == '__main__':
    unittest.main()
