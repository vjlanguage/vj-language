"""Authentication transitions use independent, deterministic token fixtures."""
import hashlib
import sqlite3
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/checks/product'))
sys.path.insert(0, str(ROOT / 'scripts/maintenance'))
from vjblog_auth_atomic_actions import TOKEN, prepare
import vjblog_auth_atomic_actions_v2 as stronger


class AuthFixtureTests(unittest.TestCase):
    def test_token_state_is_prepared_per_transition(self):
        for action in ('refresh', 'refresh-replay', 'refresh-revoked', 'logout', 'logout-refresh'):
            with self.subTest(action=action), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                (root / 'data').mkdir()
                with sqlite3.connect(root / 'data/vjblog.db') as db:
                    db.execute('CREATE TABLE refresh_tokens(token_hash TEXT,family_id TEXT,user_id INTEGER,'
                               'created_at TEXT,expires_at TEXT,used_at TEXT,revoked_at TEXT)')
                prepare(root, action)
                with sqlite3.connect(root / 'data/vjblog.db') as db:
                    token_hash, used, revoked = db.execute('SELECT token_hash,used_at,revoked_at FROM refresh_tokens').fetchone()
                self.assertEqual(token_hash, hashlib.sha256(TOKEN.encode()).hexdigest())
                self.assertEqual(bool(used), action == 'refresh-replay')
                self.assertEqual(bool(revoked), action in ('refresh-revoked', 'logout-refresh'))

    def test_login_has_no_token_prerequisite(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            prepare(root, 'login')
            prepare(root, 'fresh-login')
            self.assertEqual(list(root.iterdir()), [])

    def test_replay_and_logout_own_a_sibling_token(self):
        for action in ('refresh-replay', 'logout'):
            with self.subTest(action=action), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                (root / 'data').mkdir()
                with sqlite3.connect(root / 'data/vjblog.db') as db:
                    db.execute('CREATE TABLE refresh_tokens(token_hash TEXT,family_id TEXT,user_id INTEGER,'
                               "created_at TEXT,expires_at TEXT,used_at TEXT DEFAULT '',revoked_at TEXT DEFAULT '',"
                               "replaced_by_hash TEXT DEFAULT '')")
                stronger.prepare(root, action)
                with sqlite3.connect(root / 'data/vjblog.db') as db:
                    rows = db.execute('SELECT token_hash,family_id,used_at,replaced_by_hash FROM refresh_tokens ORDER BY rowid').fetchall()
                self.assertEqual(len(rows), 2)
                self.assertEqual(rows[0][1], rows[1][1])
                if action == 'refresh-replay':
                    self.assertTrue(rows[0][2])
                    self.assertEqual(rows[0][3], rows[1][0])


if __name__ == '__main__':
    unittest.main()
