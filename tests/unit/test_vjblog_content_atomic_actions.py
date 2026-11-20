"""Content actions obtain their own deterministic database fixtures."""
import sqlite3
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/checks/product'))
sys.path.insert(0, str(ROOT / 'scripts/maintenance'))
from vjblog_content_atomic_actions import prepare
import vjblog_content_atomic_actions_v2 as linked


class ContentFixtureTests(unittest.TestCase):
    def test_read_update_delete_fixtures_are_independent(self):
        actions = ('update-post', 'read-created-post', 'delete-posts', 'update-page',
                   'read-created-page', 'admin-created-page', 'delete-pages')
        for action in actions:
            with self.subTest(action=action), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                (root / 'data').mkdir()
                with sqlite3.connect(root / 'data/vjblog.db') as db:
                    db.executescript('CREATE TABLE posts(id INTEGER PRIMARY KEY,title TEXT,slug TEXT,body_source TEXT,'
                                     'body_html TEXT,status TEXT,created_at TEXT,updated_at TEXT,published_at TEXT);'
                                     'CREATE TABLE pages(id INTEGER PRIMARY KEY,title TEXT,slug TEXT,body_source TEXT,'
                                     'body_html TEXT,status TEXT,created_at TEXT,updated_at TEXT);')
                prepare(root, action)
                table = 'posts' if action in ('update-post', 'read-created-post', 'delete-posts') else 'pages'
                with sqlite3.connect(root / 'data/vjblog.db') as db:
                    rows = db.execute('SELECT slug,status FROM ' + table).fetchall()
                expected = 'published' if action in ('read-created-post', 'read-created-page', 'admin-created-page') else 'draft'
                self.assertEqual(rows, [('atomic-post' if table == 'posts' else 'atomic-page', expected)])

    def test_create_does_not_create_a_prerequisite_fixture(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            prepare(root, 'create-post')
            prepare(root, 'create-page')
            self.assertEqual(list(root.iterdir()), [])

    def test_post_fixture_owns_its_category_and_tag_links(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'data').mkdir()
            with sqlite3.connect(root / 'data/vjblog.db') as db:
                db.executescript('CREATE TABLE posts(id INTEGER PRIMARY KEY,title TEXT,slug TEXT,body_source TEXT,'
                                 'body_html TEXT,status TEXT,created_at TEXT,updated_at TEXT,published_at TEXT);'
                                 'CREATE TABLE post_categories(post_id INTEGER,category_id INTEGER);'
                                 'CREATE TABLE post_tags(post_id INTEGER,tag_id INTEGER);')
            linked.prepare(root, 'delete-posts')
            with sqlite3.connect(root / 'data/vjblog.db') as db:
                self.assertEqual(db.execute('SELECT post_id,category_id FROM post_categories').fetchall(), [(1, 1)])
                self.assertEqual(db.execute('SELECT post_id,tag_id FROM post_tags').fetchall(), [(1, 1)])


if __name__ == '__main__':
    unittest.main()
