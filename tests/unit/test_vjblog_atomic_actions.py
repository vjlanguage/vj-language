"""Taxonomy action setup must not depend on another API action."""
import sqlite3
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/checks/product'))
from vjblog_atomic_actions import prepare


class TaxonomyFixtureTests(unittest.TestCase):
    def test_each_update_and_delete_gets_a_fresh_fixture(self):
        for action in ('update-categories', 'delete-categories', 'update-tags', 'delete-tags'):
            with self.subTest(action=action), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                (root / 'data').mkdir()
                db = sqlite3.connect(root / 'data/vjblog.db')
                db.executescript('CREATE TABLE categories(id INTEGER PRIMARY KEY, name TEXT, slug TEXT, description TEXT);'
                                 'CREATE TABLE tags(id INTEGER PRIMARY KEY, name TEXT, slug TEXT);')
                db.close()
                prepare(root, action)
                table = action.split('-', 1)[1]
                with sqlite3.connect(root / 'data/vjblog.db') as db:
                    self.assertEqual(db.execute('SELECT slug FROM ' + table).fetchall(), [('atomic-' + table,)])

    def test_create_does_not_prepopulate_target(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            prepare(root, 'create-categories')
            self.assertEqual(list(root.iterdir()), [])


if __name__ == '__main__':
    unittest.main()
