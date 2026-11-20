"""Input pinning keeps owned inputs strict and unrelated tests independent."""
import hashlib
import sys
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/checks/product'))
import correctness_module_pins as pins


class ModuleInputIdentityTests(unittest.TestCase):
    def test_nested_lease_preserves_outer_module_inputs(self):
        import prerequisite_lease
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            receipt, gate, owned = root / 'receipt.json', root / 'gate.json', root / 'owned.vjp'
            receipt.write_text('{}')
            gate.write_text('{}')
            owned.write_bytes(b'owned')
            evidence = SimpleNamespace(binary=root / 'vj', owned_module_inputs={owned},
                                       verified_http_leases=set())
            lease = {'dependencies': {}, 'payloads': [], 'links': {}, 'resolvedLinks': {}, 'inputTrees': []}
            def nested_pin(owner, unused_ref, unused_snapshots):
                owner.owned_module_inputs = set()
            with patch.object(prerequisite_lease, 'verify', return_value=lease), \
                 patch.object(pins, 'pin_receipt', side_effect=nested_pin):
                pins.pin_lease(evidence, receipt, gate, {})
            self.assertEqual(evidence.owned_module_inputs, {owned})

    def test_receipt_replaces_previous_module_owned_tests(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            first, second = root / 'first.vj', root / 'second.vj'
            first.write_text('first')
            second.write_text('second')
            records = {'inputsBefore': {}, 'inputsAfter': {}, 'sourceBefore': {}, 'sourceAfter': {},
                       'command': {'command': [str(second)]}, 'retirement': {}, 'payloadInventory': {}}
            receipt = {key: key for key in records}
            receipt['payloadRoot'] = str(root)
            evidence = SimpleNamespace(owned_module_inputs={first}, sources={}, payloads=[])
            evidence.reference = lambda ref: receipt if ref == 'receipt' else records[ref]
            with patch.object(pins, 'is_module_scoped_input', return_value=True):
                pins.pin_receipt(evidence, 'receipt', {})
            self.assertEqual(evidence.owned_module_inputs, {second})

    def test_historical_tool_requires_matching_snapshot(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            live, saved = root / 'tool.py', root / 'saved.py'
            live.write_bytes(b'new')
            saved.write_bytes(b'old')
            sha = hashlib.sha256(b'old').hexdigest()
            with patch.object(pins, 'is_acquisition_tool', return_value=True):
                self.assertEqual(pins.input_identity(str(live), {'sha256': sha, 'symlinkTarget': None},
                                                    {sha: {'path': str(saved), 'sha256': sha}}), saved)
                saved.write_bytes(b'bad')
                with self.assertRaisesRegex(ValueError, 'input bytes'):
                    pins.input_identity(str(live), {'sha256': sha, 'symlinkTarget': None},
                                        {sha: {'path': str(saved), 'sha256': sha}})

    def test_only_owned_test_source_is_required(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            source = root / 'test.vj'
            source.write_bytes(b'changed')
            old = hashlib.sha256(b'old').hexdigest()
            with patch.object(pins, 'is_module_scoped_input', return_value=True):
                self.assertIsNone(pins.input_identity(str(source), {'sha256': old, 'symlinkTarget': None}, {}))
                with self.assertRaisesRegex(ValueError, 'input bytes'):
                    pins.input_identity(str(source), {'sha256': old, 'symlinkTarget': None}, {}, {source})

    def test_reuses_only_an_already_tracked_identity(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory).resolve() / 'input'
            path.write_bytes(b'input')
            sha = hashlib.sha256(b'input').hexdigest()
            evidence = SimpleNamespace(dependencies={}, links={})
            item = {'sha256': sha, 'symlinkTarget': None}
            self.assertEqual(pins.input_identity(str(path), item, {}, evidence=evidence), path)
            evidence.dependencies[path] = sha
            evidence.links[path] = None
            with patch.object(pins, 'digest', side_effect=AssertionError('unexpected reread')):
                self.assertEqual(pins.input_identity(str(path), item, {}, evidence=evidence), path)


if __name__ == '__main__':
    unittest.main()
