"""Historical evidence remains valid when unrelated test sources change."""
import hashlib
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/maintenance'))
from ga_scoped_source_inventory import verify


class ScopedInventoryTests(unittest.TestCase):
    def test_lease_uses_the_module_owner_scope(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            artifact, snapshot = root / 'vjblog/api.vjp', root / 'snapshot'
            artifact.parent.mkdir(parents=True)
            artifact.write_bytes(b'new')
            snapshot.write_bytes(b'old')
            expected = hashlib.sha256(b'old').hexdigest()
            recorded = {str(artifact): expected}
            saved = {str(artifact): {'path': str(snapshot), 'sha256': expected}}
            self.assertEqual(verify(recorded, {}, saved, root, scoped=lambda p: p == artifact), {})
            with self.assertRaisesRegex(ValueError, 'owned test input differs'):
                verify(recorded, {str(artifact): hashlib.sha256(b'new').hexdigest()}, saved, root,
                       scoped=lambda p: p == artifact, required_tests=[artifact])

    def test_unrelated_test_change_does_not_change_producer_but_owned_test_does(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            app = root / 'vjblog/src/api.vj'
            test = root / 'vjblog/tests/other.vj'
            snapshot = root / 'evidence/test.vj'
            for path, body in ((app, b'app'), (test, b'old test'), (snapshot, b'old test')):
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(body)
            sha = lambda value: hashlib.sha256(value).hexdigest()
            recorded = {str(app): sha(b'app'), str(test): sha(b'old test')}
            current = {str(app): sha(b'app'), str(test): sha(b'changed test')}
            snapshots = {str(test): {'path': str(snapshot), 'sha256': sha(b'old test')}}
            self.assertEqual(verify(recorded, current, snapshots, root), {str(app): sha(b'app')})
            with self.assertRaisesRegex(ValueError, 'owned test input differs'):
                verify(recorded, current, snapshots, root, required_tests=[test])
            current[str(app)] = sha(b'changed application')
            with self.assertRaisesRegex(ValueError, 'application source inventory differs'):
                verify(recorded, current, snapshots, root)

    def test_historical_test_snapshot_must_remain_intact(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            test = root / 'engine/cpp/tests/unit.cpp'
            snapshot = root / 'snapshot'
            test.parent.mkdir(parents=True)
            test.write_bytes(b'test')
            snapshot.write_bytes(b'changed')
            expected = hashlib.sha256(b'test').hexdigest()
            with self.assertRaisesRegex(ValueError, 'snapshot differs'):
                verify({str(test): expected}, {str(test): expected},
                       {str(test): {'path': str(snapshot), 'sha256': expected}}, root)


if __name__ == '__main__':
    unittest.main()
