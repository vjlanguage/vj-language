"""Regression contracts for the mixed lifecycle persistence oracle."""
from contextlib import closing
import sqlite3
import tempfile
import unittest
from pathlib import Path

from bench_vjblog_mixed import business_state, validate_persistence


class PersistenceTests(unittest.TestCase):
    def setUp(self):
        self.owner = tempfile.TemporaryDirectory()
        self.database = Path(self.owner.name) / 'fixture.db'
        self.addCleanup(self.owner.cleanup)
        with closing(sqlite3.connect(self.database)) as db:
            db.executescript('''
                CREATE TABLE posts(id INTEGER PRIMARY KEY, title TEXT);
                INSERT INTO posts VALUES(1, 'Seeded');
                CREATE TABLE post_revisions(
                    id INTEGER PRIMARY KEY, post_id INTEGER, slug TEXT, title TEXT, status TEXT,
                    published_at TEXT, excerpt TEXT, body_source TEXT, body_html TEXT,
                    cover_media_id INTEGER, seo_title TEXT, seo_description TEXT,
                    category_ids_csv TEXT, tag_ids_csv TEXT, editor_user_id INTEGER,
                    editor_username TEXT, editor_display_name TEXT);
            ''')
        self.baseline = business_state(self.database)

    def add_lifecycle(self, slug='mixed-lifecycle-0-0', identifier='14501'):
        phases = [('draft', '', 'Created'), ('draft', '', 'Edited'),
                  ('scheduled', '9999-01-01 00:00:00', 'Future'),
                  ('scheduled', '2024-01-01 00:00:00', 'Due'),
                  ('published', '2024-01-01 00:00:00', 'Published'), ('archived', '', 'Archived')]
        with closing(sqlite3.connect(self.database)) as db:
            for status, published, title in phases:
                db.execute('''INSERT INTO post_revisions(post_id,slug,title,status,published_at,
                    excerpt,body_source,body_html,cover_media_id,seo_title,seo_description,
                    category_ids_csv,tag_ids_csv,editor_user_id,editor_username,editor_display_name)
                    VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)''',
                    [int(identifier), slug, title, status, published, 'Lifecycle excerpt',
                     'Lifecycle body.', '<p>Lifecycle body.</p>', 1, 'Lifecycle SEO',
                     'Lifecycle description', '1,2', '3,4', 1, 'admin', 'User 001'])
            db.commit()
        return {'slug': slug, 'id': identifier, 'completed': True, 'worker': int(slug.split('-')[-2]), 'cycle': int(slug.split('-')[-1])}

    def mutate(self, sql):
        with closing(sqlite3.connect(self.database)) as db:
            db.execute(sql)
            db.commit()

    def test_complete_revision_history(self):
        life = self.add_lifecycle()
        result = validate_persistence(self.database, [life], self.baseline, [], 1)
        self.assertEqual(result, {'passed': True, 'checkedLifecycles': 1, 'newRevisions': 6})

    def test_post_identifier_reuse_is_separated_by_owned_slug(self):
        first = self.add_lifecycle()
        second = self.add_lifecycle('mixed-lifecycle-0-1', first['id'])
        self.assertTrue(validate_persistence(self.database, [first, second], self.baseline, [], 2)['passed'])

    def test_seeded_business_change_fails(self):
        life = self.add_lifecycle()
        self.mutate("UPDATE posts SET title='Changed' WHERE id=1")
        with self.assertRaisesRegex(AssertionError, 'Seeded business state'):
            validate_persistence(self.database, [life], self.baseline, [], 1)

    def test_missing_audit_revision_fails(self):
        life = self.add_lifecycle()
        self.mutate('DELETE FROM post_revisions WHERE id=3')
        with self.assertRaisesRegex(AssertionError, 'Missing or unexpected audit revisions'):
            validate_persistence(self.database, [life], self.baseline, [], 1)

    def test_incorrect_audit_fields_fail(self):
        life = self.add_lifecycle()
        self.mutate("UPDATE post_revisions SET tag_ids_csv='4,3' WHERE id=1")
        with self.assertRaisesRegex(AssertionError, 'Revision mismatch'):
            validate_persistence(self.database, [life], self.baseline, [], 1)

    def test_unretired_lifecycle_row_fails(self):
        life = self.add_lifecycle()
        self.mutate("INSERT INTO posts VALUES(14501,'Leaked')")
        with self.assertRaisesRegex(AssertionError, 'Seeded business state'):
            validate_persistence(self.database, [life], self.baseline, [], 1)

    def test_duplicate_lifecycle_cannot_reuse_audit_rows(self):
        life = self.add_lifecycle()
        self.add_lifecycle('mixed-lifecycle-0-1')
        with self.assertRaisesRegex(AssertionError, 'Duplicate lifecycle owner'):
            validate_persistence(self.database, [life, life], self.baseline, [], 2)

    def test_unassigned_audit_slug_fails(self):
        life = self.add_lifecycle()
        self.mutate("UPDATE post_revisions SET slug='unassigned' WHERE id=1")
        with self.assertRaisesRegex(AssertionError, 'Unassigned audit revisions'):
            validate_persistence(self.database, [life], self.baseline, [], 1)

    def test_missing_lifecycle_cannot_lower_expected_work(self):
        life = self.add_lifecycle()
        with self.assertRaisesRegex(AssertionError, 'Unexpected lifecycle count'):
            validate_persistence(self.database, [life], self.baseline, [], 2)


if __name__ == '__main__':
    unittest.main()
