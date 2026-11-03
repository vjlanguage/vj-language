"""Only an authenticated durable archive may replace an owned plain database."""
from contextlib import contextmanager
from pathlib import Path
import gzip
import importlib.util
import io
import os
import subprocess
import tempfile
import unittest
from unittest.mock import patch

SOURCE = Path(__file__).resolve().parents[2] / 'scripts/maintenance/archive_owned_database.py'
SPEC = importlib.util.spec_from_file_location('archive_owned_database', SOURCE)
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class ArchiveTests(unittest.TestCase):
    @contextmanager
    def fixture(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary).resolve()
            subprocess.run(['git', 'init', '--quiet', str(root)], check=True)
            owned = root / 'docs/plan/evidence/owned-test/products/run-one'
            database = owned / 'runtime/data/vjblog.db'
            database.parent.mkdir(parents=True)
            database.write_bytes(b'SQLite fixture bytes\n' * 100)
            yield root, owned, database, owned / 'database.db.gz'

    def test_authenticated_archive_preserves_every_byte_before_plain_release(self):
        with self.fixture() as (root, owned, database, output):
            data = database.read_bytes()
            receipt = MODULE.archive_database(root, owned, database, output, MODULE.digest(database))
            self.assertFalse(database.exists())
            self.assertEqual(gzip.decompress(output.read_bytes()), data)
            self.assertEqual(receipt['plainBytes'], len(data))
            self.assertEqual(receipt['sha256'], MODULE.digest(output))
            self.assertIs(receipt['readbackVerified'], True)

    def test_wrong_generation_never_creates_archive_or_releases_plain_copy(self):
        with self.fixture() as (root, owned, database, output):
            with self.assertRaisesRegex(ValueError, 'generation'):
                MODULE.archive_database(root, owned, database, output, '0' * 64)
            self.assertTrue(database.exists())
            self.assertFalse(output.exists())

    def test_live_sqlite_sidecars_and_tracked_data_cannot_be_retired(self):
        for suffix in ['-wal', '-shm', '-journal', 'tracked']:
            with self.subTest(suffix=suffix), self.fixture() as (root, owned, database, output):
                if suffix == 'tracked':
                    subprocess.run(['git', 'add', '--', str(database)], cwd=root, check=True)
                else:
                    Path(str(database) + suffix).write_bytes(b'live')
                with self.assertRaisesRegex(ValueError, 'tracked database or live'):
                    MODULE.archive_database(root, owned, database, output, MODULE.digest(database))
                self.assertTrue(database.exists())

    def test_failed_readback_preserves_original_and_failed_archive(self):
        with self.fixture() as (root, owned, database, output), patch.object(MODULE.gzip, 'open', return_value=io.BytesIO(b'corrupt')):
            with self.assertRaisesRegex(ValueError, 'readback'):
                MODULE.archive_database(root, owned, database, output, MODULE.digest(database))
            self.assertTrue(database.exists())
            self.assertTrue(output.exists())

    def test_sealed_roots_existing_outputs_and_shared_inodes_are_rejected(self):
        for condition in ['sealed', 'existing', 'hardlink', 'oversized']:
            with self.subTest(condition=condition), self.fixture() as (root, owned, database, output):
                if condition == 'sealed':
                    (owned.parent / 'payload-manifest.json').write_text('{}')
                elif condition == 'existing':
                    output.write_bytes(b'existing')
                elif condition == 'hardlink':
                    os.link(database, owned / 'shared.db')
                else:
                    with database.open('wb') as stream:
                        stream.truncate(MODULE.MAX_BYTES + 1)
                with self.assertRaises(ValueError):
                    MODULE.archive_database(root, owned, database, output, MODULE.digest(database))
                self.assertTrue(database.exists())

    def test_link_escape_or_outside_evidence_namespace_is_rejected(self):
        with self.fixture() as (root, owned, database, output):
            outside = root / 'unowned'; outside.mkdir()
            with self.assertRaises(ValueError):
                MODULE.archive_database(root, outside, database, output, MODULE.digest(database))
            link = owned / 'linked'; link.symlink_to(database.parent, target_is_directory=True)
            with self.assertRaises(ValueError):
                MODULE.archive_database(root, owned, link / 'vjblog.db', output, MODULE.digest(database))
            self.assertTrue(database.exists())

    def test_directory_durability_failure_keeps_original(self):
        with self.fixture() as (root, owned, database, output):
            sync = MODULE.os.fsync
            calls = 0
            def fail_directory(fd):
                nonlocal calls
                calls += 1
                if calls == 2:
                    raise OSError('directory durability failure')
                return sync(fd)
            with patch.object(MODULE.os, 'fsync', side_effect=fail_directory):
                with self.assertRaisesRegex(OSError, 'durability'):
                    MODULE.archive_database(root, owned, database, output, MODULE.digest(database))
            self.assertTrue(database.exists())
            self.assertTrue(output.exists())

    def test_sealed_descendant_source_or_destination_never_changes_database(self):
        for condition in ['source', 'destination']:
            with self.subTest(condition=condition), self.fixture() as (root, owned, database, output):
                if condition == 'source':
                    (database.parent / 'payload-manifest.json').write_text('{}')
                else:
                    directory = owned / 'sealed-output'
                    directory.mkdir()
                    (directory / 'payload-manifest.json').write_text('{}')
                    output = directory / 'database.db.gz'
                data = database.read_bytes()
                with self.assertRaisesRegex(ValueError, 'sealed evidence'):
                    MODULE.archive_database(root, owned, database, output, MODULE.digest(database))
                self.assertEqual(database.read_bytes(), data)
                self.assertFalse(output.exists())


if __name__ == '__main__':
    unittest.main()
