"""Verify that restoring a VJBlog backup preserves SQLite file generations."""

from contextlib import closing
import os
from pathlib import Path
import sqlite3
import subprocess
import sys
import tarfile
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
RESTORE = ROOT / "scripts/product/vjblog/vjblog_restore.sh"


class VjBlogRestoreTests(unittest.TestCase):
    def test_restore_keeps_pending_wal_with_previous_database(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            backup = root / "backup"
            runtime = root / "runtime"
            home = root / "home"
            scratch = root / "tmp"
            for directory in (backup, runtime / "data", home, scratch):
                directory.mkdir(parents=True)
            env = {
                "PATH": os.defpath,
                "HOME": str(home),
                "TMPDIR": str(scratch),
                "LANG": "C",
                "TZ": "UTC",
            }

            backup_database = backup / "vjblog.db"
            with closing(sqlite3.connect(backup_database)) as connection:
                connection.executescript(
                    "CREATE TABLE items (value TEXT NOT NULL);"
                    "INSERT INTO items VALUES ('backup');"
                )
            with tarfile.open(backup / "runtime-files.tar", "w") as archive:
                for name in ("content", "media"):
                    directory = root / name
                    directory.mkdir()
                    archive.add(directory, arcname=name)

            database = runtime / "data/vjblog.db"
            subprocess.run(
                [
                    sys.executable,
                    "-B",
                    "-c",
                    "import os, sqlite3, sys\n"
                    "db = sqlite3.connect(sys.argv[1])\n"
                    "assert db.execute('PRAGMA journal_mode=WAL').fetchone() == ('wal',)\n"
                    "db.execute('PRAGMA wal_autocheckpoint=0')\n"
                    "db.executescript('CREATE TABLE items (value TEXT NOT NULL);"
                    " INSERT INTO items VALUES (\"current\");')\n"
                    "os._exit(0)\n",
                    str(database),
                ],
                env=env,
                check=True,
            )
            self.assertGreater(Path(f"{database}-wal").stat().st_size, 0)

            subprocess.run(
                ["/bin/bash", str(RESTORE), str(backup), str(runtime)],
                env=env,
                cwd=root,
                check=True,
                capture_output=True,
            )

            previous, = [
                path for path in database.parent.glob("vjblog.db.pre-restore-*")
                if not path.name.endswith(("-wal", "-shm", "-journal"))
            ]
            for suffix in ("-wal", "-shm"):
                self.assertFalse(Path(f"{database}{suffix}").exists())
                self.assertTrue(Path(f"{previous}{suffix}").is_file())
            with closing(sqlite3.connect(database.as_uri() + "?mode=ro", uri=True)) as restored:
                self.assertEqual(restored.execute("SELECT value FROM items").fetchall(), [("backup",)])
            with closing(sqlite3.connect(previous.as_uri() + "?mode=ro", uri=True)) as retained:
                self.assertEqual(retained.execute("SELECT value FROM items").fetchall(), [("current",)])


if __name__ == "__main__":
    unittest.main()
