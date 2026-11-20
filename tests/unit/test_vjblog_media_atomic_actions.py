"""Media mutations receive a file and row without depending on upload."""
import sqlite3
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/checks/product'))
sys.path.insert(0, str(ROOT / 'scripts/maintenance'))
from vjblog_media_atomic_actions import PNG, STORAGE, prepare


class MediaFixtureTests(unittest.TestCase):
    def test_each_media_mutation_has_an_independent_owned_fixture(self):
        for action in ('preview-media', 'update-media', 'bulk-media', 'delete-media'):
            with self.subTest(action=action), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                (root / 'data').mkdir()
                with sqlite3.connect(root / 'data/vjblog.db') as db:
                    db.execute('CREATE TABLE media(id INTEGER PRIMARY KEY,storage_path TEXT,original_name TEXT,'
                               'mime_type TEXT,size_bytes INTEGER,alt_text TEXT,created_at TEXT)')
                prepare(root, action)
                self.assertEqual((root / STORAGE.lstrip('/')).read_bytes(), PNG)
                with sqlite3.connect(root / 'data/vjblog.db') as db:
                    self.assertEqual(db.execute('SELECT storage_path,size_bytes FROM media').fetchall(), [(STORAGE, len(PNG))])

    def test_upload_does_not_prepopulate_target(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            prepare(root, 'upload-media')
            self.assertEqual(list(root.iterdir()), [])


if __name__ == '__main__':
    unittest.main()
