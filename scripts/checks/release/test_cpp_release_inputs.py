#!/usr/bin/env python3
"""Verify exact root, configuration and file identity binding without a build."""
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / 'scripts/build/release'))
import cpp_release_inputs as inputs


class ReleaseInputTest(unittest.TestCase):
    def fixture(self, temporary):
        root = (Path(temporary) / 'targets/triple/ReleaseFast/macos-aarch64').resolve()
        config = {'target': 'macos-aarch64', 'targetTriple': 'aarch64-macos.11.0.0',
                  'optimization': 'ReleaseFast', 'linkage': 'static',
                  'sanitizer': 'none', 'llvmAvailable': True}
        info = {'schema': 'vj-build-info/v1', 'executionSolution': 'component-runtime',
                'startupPolicy': 'component', 'buildConfiguration': config}
        contract = inputs.content_contract(info['executionSolution'], config['target'], 'release')
        for record in contract['files']:
            path = root / record['source']
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b'fixture')
            if record['role'] == 'executable':
                path.chmod(0o700)
        return root, info

    def test_exact_nested_root_and_stale_inputs(self):
        with tempfile.TemporaryDirectory() as temporary:
            root, info = self.fixture(temporary)
            with patch.object(inputs, 'native_target'), patch.object(inputs, 'command', return_value=json.dumps(info)):
                inputs.write_receipt(root, 'release', info)
                receipt = root / inputs.RECEIPT
                mapping = Path(temporary) / 'inputs.json'
                inputs.capture(mapping, [receipt])
                entries = inputs.load_map(mapping, ['macos-aarch64'])
                self.assertEqual(entries[0]['contentRoot'], str(root))
                self.assertEqual(entries[0]['identity'], info)
                self.assertFalse(json.loads(receipt.read_text())['sourceProvenanceAccepted'])
                with self.assertRaisesRegex(ValueError, 'already exists'):
                    inputs.capture(mapping, [receipt])
                (root / 'bin/vj').write_bytes(b'changed')
                (root / 'bin/vj-compiler').write_bytes(b'changed')
                with self.assertRaisesRegex(ValueError, 'bytes or declarations changed'):
                    inputs.load_map(mapping, ['macos-aarch64'])

    def test_graph_configuration_mismatch(self):
        with tempfile.TemporaryDirectory() as temporary:
            root, info = self.fixture(temporary)
            changed = json.loads(json.dumps(info))
            changed['buildConfiguration']['optimization'] = 'Debug'
            with patch.object(inputs, 'native_target'), patch.object(inputs, 'command', return_value=json.dumps(changed)):
                with self.assertRaisesRegex(ValueError, 'differs from resolved build graph'):
                    inputs.write_receipt(root, 'release', info)
            self.assertFalse((root / inputs.RECEIPT).exists())

    def test_map_rejections(self):
        with tempfile.TemporaryDirectory() as temporary:
            root, info = self.fixture(temporary)
            with patch.object(inputs, 'native_target'), patch.object(inputs, 'command', return_value=json.dumps(info)):
                inputs.write_receipt(root, 'release', info)
                receipt = root / inputs.RECEIPT
                with self.assertRaisesRegex(ValueError, 'duplicate'):
                    inputs.capture(Path(temporary) / 'duplicate.json', [receipt, receipt])
                mapping = Path(temporary) / 'inputs.json'
                inputs.capture(mapping, [receipt])
                for targets in ([], ['linux-aarch64'], ['macos-aarch64', 'macos-aarch64']):
                    with self.subTest(targets=targets), self.assertRaises(ValueError):
                        inputs.load_map(mapping, targets)
                value = json.loads(mapping.read_text())
                value['entries'][0]['buildReceiptSha256'] = '0' * 64
                mapping.write_text(json.dumps(value))
                with self.assertRaisesRegex(ValueError, 'stale or mismatched'):
                    inputs.load_map(mapping, ['macos-aarch64'])

    def test_malformed_schemas(self):
        with tempfile.TemporaryDirectory() as temporary:
            root, info = self.fixture(temporary)
            with patch.object(inputs, 'native_target'), patch.object(inputs, 'command', return_value=json.dumps(info)):
                inputs.write_receipt(root, 'release', info)
                receipt = root / inputs.RECEIPT
                original = receipt.read_text()
                for replacement in ([], None, {'schema': 'unknown'}):
                    receipt.write_text(json.dumps(replacement))
                    with self.assertRaises(ValueError):
                        inputs.read_receipt(receipt)
                for field, replacement in (('identity', []), ('files', [None])):
                    value = json.loads(original)
                    value[field] = replacement
                    receipt.write_text(json.dumps(value))
                    with self.assertRaises(ValueError):
                        inputs.read_receipt(receipt)
                receipt.write_text(original)
                mapping = Path(temporary) / 'malformed.json'
                for entry in (None, [], {'target': [], 'buildReceipt': 3}):
                    mapping.write_text(json.dumps({'schema': 'vj-cpp-release-input-map/v1', 'entries': [entry]}))
                    with self.assertRaises(ValueError):
                        inputs.load_map(mapping, ['macos-aarch64'])

    def test_release_configuration_admission(self):
        for field, value in (('optimization', 'Debug'), ('linkage', 'dynamic'),
                             ('sanitizer', 'asan,ubsan')):
            with self.subTest(field=field), tempfile.TemporaryDirectory() as temporary:
                root, info = self.fixture(temporary)
                info['buildConfiguration'][field] = value
                with patch.object(inputs, 'native_target'), patch.object(inputs, 'command', return_value=json.dumps(info)):
                    inputs.write_receipt(root, 'release', info)
                    with self.assertRaises(ValueError):
                        inputs.read_receipt(root / inputs.RECEIPT)


if __name__ == '__main__':
    unittest.main()
