"""Unrelated Blog tests must not enter an application's producer identity."""
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/checks/product'))
sys.path.insert(0, str(ROOT / 'scripts/maintenance'))
import check_vj_service_correctness as service
from check_http_application_equivalence import input_inventory
from acquire_correctness_receipt import observed_inputs


class ProductInputScopeTests(unittest.TestCase):
    def test_observed_inputs_reuses_only_a_pinned_tool_identity(self):
        binary = Path('/usr/bin/true').resolve()
        pinned = {binary: 'known-identity'}
        _, inputs = observed_inputs(binary, [str(binary)], source_inventory={}, pinned_inputs=pinned)
        self.assertEqual(inputs[str(binary)], 'known-identity')

    def test_blog_artifact_is_only_owned_when_explicitly_requested(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            blog = root / 'vjblog'
            artifact = blog / 'api.vjp'
            artifact.parent.mkdir(parents=True)
            artifact.write_bytes(b'first')
            binary = root / 'artifact/bin/vj'
            binary.parent.mkdir(parents=True)
            binary.write_bytes(b'fixture')
            with patch.object(service, 'PACKAGE_ROOT', root), patch.object(service, 'BLOG_PACKAGE_ROOT', blog):
                sources, owned = observed_inputs(binary, ['/usr/bin/true', str(artifact)])
                artifact.write_bytes(b'second')
                changed_sources, changed_owned = observed_inputs(binary, ['/usr/bin/true', str(artifact)])
            self.assertNotIn(str(artifact), sources)
            self.assertEqual(sources, changed_sources)
            self.assertNotEqual(owned[str(artifact)], changed_owned[str(artifact)])

    def test_vendor_test_vectors_are_not_product_inputs(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            blog = root / 'vjblog'
            vendor = root / 'src/vendor/uSockets'
            source = vendor / 'src/socket.cpp'
            test = vendor / 'boringssl/crypto/test/testdata.json'
            for path in (source, test):
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text('fixture')
            binary = root / 'artifact/bin/vj'
            binary.parent.mkdir(parents=True)
            binary.write_bytes(b'fixture')
            with patch.object(service, 'PACKAGE_ROOT', root), patch.object(service, 'BLOG_PACKAGE_ROOT', blog):
                inputs = service.program_inputs(binary)
                self.assertIn(str(test), observed_inputs(binary, ['/usr/bin/true', str(test)])[1])
            self.assertIn(str(source), inputs)
            self.assertNotIn(str(test), inputs)

    def test_unrelated_blog_test_is_not_an_application_input(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            blog = root / 'vjblog'
            app, unrelated = blog / 'src/api.vj', blog / 'tests/integration/other.vj'
            for path in (app, unrelated):
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text('fixture')
            binary = root / 'artifact/bin/vj'
            binary.parent.mkdir(parents=True)
            binary.write_bytes(b'fixture')
            with patch.object(service, 'PACKAGE_ROOT', root), patch.object(service, 'BLOG_PACKAGE_ROOT', blog):
                inputs = service.program_inputs(binary)
            self.assertIn(str(app), inputs)
            self.assertNotIn(str(unrelated), inputs)

    def test_explicitly_owned_test_remains_an_input(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            blog = root / 'vjblog'
            test = blog / 'tests/integration/owned.vj'
            test.parent.mkdir(parents=True)
            test.write_text('owned fixture')
            with patch.object(service, 'PACKAGE_ROOT', root), patch.object(service, 'BLOG_PACKAGE_ROOT', blog):
                self.assertNotIn(str(test), input_inventory([], [blog]))
                self.assertIn(str(test), input_inventory([test], [blog]))

    def test_owned_command_test_change_invalidates_only_its_own_inputs(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            blog = root / 'vjblog'
            test = blog / 'tests/integration/owned.vj'
            test.parent.mkdir(parents=True)
            test.write_text('first')
            binary = root / 'artifact/bin/vj'
            binary.parent.mkdir(parents=True)
            binary.write_bytes(b'fixture')
            with patch.object(service, 'PACKAGE_ROOT', root), patch.object(service, 'BLOG_PACKAGE_ROOT', blog):
                source_before, inputs_before = observed_inputs(binary, ['/usr/bin/true', str(test)])
                test.write_text('second')
                source_after, inputs_after = observed_inputs(binary, ['/usr/bin/true', str(test)])
            self.assertEqual(source_before, source_after)
            self.assertNotEqual(inputs_before[str(test)], inputs_after[str(test)])


if __name__ == '__main__':
    unittest.main()
