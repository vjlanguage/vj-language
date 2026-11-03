"""Frozen verifier restoration never merges into an existing toolcache generation."""
from pathlib import Path
import importlib.util,sys,tempfile,unittest
from unittest.mock import patch
SOURCE=Path(__file__).resolve().parents[2]/'scripts/maintenance/native_parity_bootstrap.py'
sys.path.insert(0,str(SOURCE.parent))
spec=importlib.util.spec_from_file_location('parity_bootstrap',SOURCE);module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)


class BootstrapTests(unittest.TestCase):
    def test_wrong_platform_never_reads_dependency_archive(self):
        with patch.object(module.sys,'platform','darwin'):
            with self.assertRaisesRegex(ValueError,'native Linux x86'):module.main(Path('/missing'),Path('/scratch'),Path('/receipt'))

    def test_populated_prefix_is_rejected_unchanged(self):
        with tempfile.TemporaryDirectory()as directory:
            root=Path(directory).resolve();prefix=root/'python';prefix.mkdir();original=prefix/'existing';original.write_bytes(b'keep')
            with patch.object(module.sys,'platform','linux'),patch.object(module.platform,'machine',return_value='x86_64'),patch.object(module.m,'PYTHON',prefix):
                with self.assertRaisesRegex(ValueError,'canonical and empty'):module.main(Path('/missing'),root/'scratch',root/'receipt')
            self.assertEqual(original.read_bytes(),b'keep');self.assertFalse((root/'scratch').exists())

    def test_changed_archive_cannot_populate_empty_prefix(self):
        with tempfile.TemporaryDirectory()as directory:
            root=Path(directory).resolve();prefix=root/'python';prefix.mkdir();archive=root/'partial.zip';archive.write_bytes(b'changed')
            with patch.object(module.sys,'platform','linux'),patch.object(module.platform,'machine',return_value='x86_64'),patch.object(module.m,'PYTHON',prefix):
                with self.assertRaisesRegex(ValueError,'ZIP differs'):module.main(archive,root/'scratch',root/'receipt')
            self.assertEqual(list(prefix.iterdir()),[]);self.assertFalse((root/'scratch').exists())


if __name__=='__main__':unittest.main()
