"""Current correctness renewal preserves immutable baseline and native ISA bounds."""
from pathlib import Path
import hashlib
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/maintenance'))
import native_correctness_renewal as renewal


class RenewalTests(unittest.TestCase):
    def test_completed_manifest_cannot_change_at_evidence_constructor_boundary(self):
        sys.path.insert(0,str(ROOT/'scripts/checks/product'))
        import correctness_evidence
        with tempfile.TemporaryDirectory()as temporary:
            completed=Path(temporary).resolve();manifest=completed/'manifest-paired-blog-aot.json'
            manifest.write_text('approved original fixture')
            expected=renewal.m.sha(manifest)
            def replacement(*args):
                manifest.write_text('different coherent fixture')
                return SimpleNamespace(manifest_sha256=renewal.m.sha(manifest))
            with patch.object(renewal,'COMPLETED',completed),patch.object(renewal,'COMPLETED_MANIFEST_SHA',expected), \
                    patch.object(correctness_evidence,'EvidenceSet',side_effect=replacement):
                with self.assertRaisesRegex(ValueError,'changed during authentication'):
                    renewal.completed_cohorts()

    def test_wrong_isa_cannot_restore_any_archive(self):
        with patch.object(renewal.shared.platform, 'machine', return_value='aarch64'), \
                patch.object(renewal.shared.sys, 'platform', 'linux'), \
                patch.object(renewal.shared.c, 'restore_partial') as restore:
            with self.assertRaisesRegex(ValueError, 'native Linux x86'):
                renewal.prepare(None, None, None, None, None, None, None)
            restore.assert_not_called()

    def test_overlay_rejects_changed_original_verifier_before_replacing_it(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary).resolve()
            control = root / 'control/scripts'
            source = control / 'checks/product/checker.py'
            source.parent.mkdir(parents=True)
            source.write_text('# current verifier\n')
            target_root = root / 'restored'
            target = target_root / 'scripts/checks/product/checker.py'
            target.parent.mkdir(parents=True)
            target.write_text('# unexpected baseline\n')
            baseline = hashlib.sha256(b'# original verifier\n').hexdigest()
            with patch.object(renewal.m, 'CONTROL', control), patch.object(renewal, 'ROOT', target_root):
                with self.assertRaisesRegex(ValueError, 'overlay baseline differs'):
                    renewal.overlay_current_verifiers({'coreMembers': {str(target): baseline}, 'extraMembers': {}})
            self.assertEqual(target.read_text(), '# unexpected baseline\n')


if __name__ == '__main__':
    unittest.main()
