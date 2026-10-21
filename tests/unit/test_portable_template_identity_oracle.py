"""Reject merged phantom instances even when their observable results match."""
import copy
import importlib.util
from pathlib import Path
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location(
    'portable_template', ROOT / 'engine/cpp/tests/portable_template_package_test.py')
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class TemplateIdentityOracleTest(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.module = Path(self.directory.name) / 'module.vj'
        self.module.write_text('export func value<T>() -> int { return 2; }\n')
        self.package = 'a' * 64
        self.expected = {(self.package, 41), (self.package, 42)}
        path_hex = str(self.module).encode().hex()
        self.events = [
            {'phase': f'cpp.semantic-package.location.{self.package}.{str(self.module.parent).encode().hex()}'},
            {'metric': 'cpp.semantic-function.bound-count', 'value': 2},
            {'phase': f'cpp.semantic-function.owner.0.{self.package}.41.0'},
            {'phase': f'cpp.semantic-function.owner.1.{self.package}.42.0'},
            {'phase': f'cpp.semantic-function.declaration.0.{path_hex}.12.76616c7565'},
            {'phase': f'cpp.semantic-function.declaration.1.{path_hex}.12.76616c7565'},
            {'phase': 'cpp.runtime-function.count.2'},
            {'phase': f'cpp.runtime-function.owner.0.{self.package}.41'},
            {'phase': f'cpp.runtime-function.owner.1.{self.package}.42'},
        ]

    def test_phantom_instances_with_identical_results_remain_distinct(self):
        self.assertEqual(MODULE.generic_identities(self.events, self.module), self.expected)

    def test_merged_semantic_instances_reject(self):
        events = copy.deepcopy(self.events)
        events[3]['phase'] = f'cpp.semantic-function.owner.1.{self.package}.41.0'
        with self.assertRaisesRegex(AssertionError, 'two distinct'):
            MODULE.generic_identities(events, self.module)

    def test_forged_declaration_or_package_rejects(self):
        for index, phase in (
                (5, self.events[5]['phase'].replace('.12.', '.13.')),
                (3, f'cpp.semantic-function.owner.1.{"b" * 64}.42.0')):
            events = copy.deepcopy(self.events)
            events[index]['phase'] = phase
            with self.subTest(index=index), self.assertRaisesRegex(AssertionError, 'two distinct'):
                MODULE.generic_identities(events, self.module)

    def test_partial_or_duplicate_provenance_rejects(self):
        for events in (self.events[:5] + self.events[6:], self.events + [self.events[3]]):
            with self.subTest(events=events), self.assertRaises(AssertionError):
                MODULE.generic_identities(events, self.module)

    def test_package_split_cannot_mimic_distinct_instances(self):
        events = copy.deepcopy(self.events)
        second = 'b' * 64
        events[3]['phase'] = f'cpp.semantic-function.owner.1.{second}.41.0'
        events[-1]['phase'] = f'cpp.runtime-function.owner.1.{second}.41'
        events.append({'phase': f'cpp.semantic-package.location.{second}.{str(self.module.parent).encode().hex()}'})
        with self.assertRaisesRegex(AssertionError, 'two distinct'):
            MODULE.generic_identities(events, self.module)

    def test_missing_runtime_instance_rejects(self):
        events = copy.deepcopy(self.events)
        events[-1]['phase'] = f'cpp.runtime-function.owner.1.{self.package}.43'
        with self.assertRaisesRegex(AssertionError, 'absent'):
            MODULE.verify_runtime_instances(events, self.expected)

    def test_merged_runtime_or_duplicate_slot_rejects(self):
        for phase in (f'cpp.runtime-function.owner.1.{self.package}.41',
                      f'cpp.runtime-function.owner.0.{self.package}.42'):
            events = copy.deepcopy(self.events)
            events[-1]['phase'] = phase
            with self.subTest(phase=phase), self.assertRaises(AssertionError):
                MODULE.verify_runtime_instances(events, self.expected)

    def test_replay_placement_may_change_but_identity_must_not(self):
        events = copy.deepcopy(self.events)
        events[-2]['phase'] = f'cpp.runtime-function.owner.0.{self.package}.42'
        events[-1]['phase'] = f'cpp.runtime-function.owner.1.{self.package}.41'
        MODULE.verify_runtime_instances(events, self.expected)

    def test_build_has_no_runtime_table_but_run_requires_it(self):
        self.assertEqual(MODULE.generic_identities(self.events[:6], self.module,
                                                 runtime_required=False), self.expected)
        with self.assertRaises(AssertionError):
            MODULE.generic_identities(self.events[:6], self.module)


if __name__ == '__main__':
    unittest.main()
