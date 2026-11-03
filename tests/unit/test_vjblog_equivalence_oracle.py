"""Adversarial controls for Blog token, clock and whole-effect validation."""
from __future__ import annotations

import base64
from contextlib import closing
import hashlib
import json
from pathlib import Path
import sqlite3
import sys
import tempfile
import time
import unittest
from unittest.mock import patch

from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
import check_vjblog_application_equivalence as oracle


def jwt(jti="11111111-2222-4333-8444-555555555555", **overrides):
    now = int(time.time())
    claims = {"iss": "vjblog", "sub": "1", "aud": "vjblog-api", "iat": now, "nbf": now,
              "exp": now + 900, "jti": jti, "role": "admin", "ver": 0, "typ": "access", **overrides}
    encode = lambda value: base64.urlsafe_b64encode(json.dumps(value).encode()).rstrip(b"=")
    data = encode({"alg": "EdDSA", "typ": "JWT", "kid": "default"}) + b"." + encode(claims)
    key = Ed25519PrivateKey.from_private_bytes(bytes.fromhex(oracle.PRIVATE[:64]))
    return (data + b"." + base64.urlsafe_b64encode(key.sign(data)).rstrip(b"=")).decode()


class BlogOracleTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        root = Path(self.temp.name); (root / "data").mkdir(); (root / "media/uploads").mkdir(parents=True)
        self.flow = oracle.Flow.__new__(oracle.Flow)
        self.flow.owner = "vj"
        self.flow.request_input_store = None
        self.flow.runtime = root; self.flow.database = root / "data/vjblog.db"
        self.flow.started = time.time() - 1; self.flow.values = {}; self.flow.jtis = set(); self.flow.access_tokens = set()
        self.flow.fixed_times = {oracle.SEED, "", None}; self.flow.refresh = {}; self.flow.families = {}; self.flow.media = {}
        with closing(sqlite3.connect(self.flow.database)) as db, db:
            db.executescript("""CREATE TABLE media(id INTEGER PRIMARY KEY, storage_path TEXT, size_bytes INTEGER);
                CREATE TABLE refresh_tokens(token_hash TEXT, family_id TEXT, user_id INTEGER, used_at TEXT,
                  revoked_at TEXT, expires_at TEXT, replaced_by_hash TEXT DEFAULT '');""")

    def test_signed_token_verifies_but_reuse_and_wrong_claim_types_fail(self):
        token = jwt(); self.flow.token(token, "login")
        with self.assertRaisesRegex(ValueError, "reused"): self.flow.token(token, "again")
        with self.assertRaisesRegex(ValueError, "principal"): self.flow.token(jwt(ver=False), "bad-version")
        with self.assertRaisesRegex(ValueError, "lifetime"): self.flow.token(jwt(exp=int(time.time()) + 9000), "bad-expiry")
        parts = token.split("."); signature = bytearray(base64.urlsafe_b64decode(parts[2] + "==")); signature[0] ^= 1
        forged = ".".join(parts[:2] + [base64.urlsafe_b64encode(signature).rstrip(b"=").decode()])
        with self.assertRaises(Exception): self.flow.token(forged, "forged")

    def test_unknown_clock_values_are_not_silently_normalized(self):
        self.assertEqual(self.flow.now(oracle.SEED, "created_at"), oracle.SEED)
        self.assertEqual(self.flow.now(time.strftime("%Y-%m-%d %H:%M:%S", time.gmtime()), "updated_at"), "@current-time")
        with self.assertRaisesRegex(ValueError, "outside"): self.flow.now("2001-01-01 00:00:00", "created_at")
        with self.assertRaisesRegex(ValueError, "invalid"): self.flow.now("not-a-date", "created_at")

    def test_unexpected_data_directory_files_remain_in_complete_effects(self):
        file = self.flow.runtime / "data/unexpected.bin"; file.write_bytes(b"unexpected")
        state = self.flow.effects()
        self.assertEqual(state["files"]["/data/unexpected.bin"]["sha256"], hashlib.sha256(b"unexpected").hexdigest())
        self.assertNotIn("/data/vjblog.db", state["files"])

    def test_orphan_media_path_cannot_overwrite_live_canonical_file(self):
        old = self.flow.runtime / "media/uploads/old.png"; new = self.flow.runtime / "media/uploads/new.png"
        old.write_bytes(b"old"); new.write_bytes(b"new")
        self.flow.media = {"/media/uploads/old.png": "@media-file-1"}
        with closing(sqlite3.connect(self.flow.database)) as db, db: db.execute("INSERT INTO media VALUES(1,?,3)", ("/media/uploads/new.png",))
        state = self.flow.effects()
        self.assertEqual(len(state["files"]), 2)
        self.assertIn("/media/uploads/old.png", state["files"]); self.assertIn("@media-file-1", state["files"])

    def test_duplicate_media_file_ownership_rejects(self):
        file = self.flow.runtime / "media/uploads/shared.png"; file.write_bytes(b"png")
        with closing(sqlite3.connect(self.flow.database)) as db, db: db.executemany("INSERT INTO media VALUES(?,?,3)", [(1, "/media/uploads/shared.png"), (2, "/media/uploads/shared.png")])
        with self.assertRaisesRegex(ValueError, "multiple media"): self.flow.effects()

    def put_refresh(self, token, family, *, used="", revoked="", replaced=""):
        expiry = time.strftime("%Y-%m-%d %H:%M:%S", time.gmtime(time.time() + 2592000))
        with closing(sqlite3.connect(self.flow.database)) as db, db:
            db.execute("INSERT INTO refresh_tokens VALUES(?,?,?,?,?,?,?)", (hashlib.sha256(token.encode()).hexdigest(), family, 1, used, revoked, expiry, replaced))

    def test_new_login_cannot_reuse_existing_refresh_family(self):
        family = "11111111-2222-4333-8444-555555555555"; token = "A" * 63
        self.flow.families[family] = "@family-login"; self.put_refresh(token, family)
        with self.assertRaisesRegex(ValueError, "reused refresh family"):
            self.flow.register_tokens({"access_token": jwt(), "refresh_token": token}, "fresh")

    def test_rotation_requires_same_family_and_prior_token_link(self):
        old, replacement = "A" * 63, "B" * 63
        family = "11111111-2222-4333-8444-555555555555"
        self.flow.values["login-refresh"] = old; self.flow.families[family] = "@family-login"
        self.put_refresh(old, family); self.put_refresh(replacement, family)
        with self.assertRaisesRegex(ValueError, "prior-token transition"):
            self.flow.register_tokens({"access_token": jwt(), "refresh_token": replacement}, "rotation")

    def test_large_input_retention_preserves_http_target_and_output_scope(self):
        self.flow.directory = self.flow.runtime / "run/vj"; self.flow.directory.mkdir(parents=True)
        self.flow.port = 1234; self.flow.records = []
        body = b"x" * (2 * 1024 * 1024 + 1)
        with patch.object(oracle, "response", side_effect=RuntimeError("deliberate transport probe")) as send:
            self.flow.step("large-target", "POST", "/api/auth/login", 400, raw=body)
        self.assertEqual(send.call_args.args[2], "/api/auth/login")
        self.assertEqual(send.call_args.args[3], body)
        record = self.flow.records[0]; retained = Path(record["inputFile"])
        self.assertTrue(retained.is_relative_to(self.flow.directory.parent))
        self.assertEqual(retained.read_bytes(), body)
        self.assertEqual(record["inputSha256"], hashlib.sha256(body).hexdigest())

    def test_shared_large_witness_preserves_paths_bytes_and_transport(self):
        body = b"x" * (2 * 1024 * 1024 + 1)
        self.flow.port = 1234
        self.flow.request_input_store = self.flow.runtime / "shared-inputs"
        retained = []
        with patch.object(oracle, "response", side_effect=RuntimeError("transport probe")) as send:
            for lane in ("source", "program", "aot"):
                self.flow.directory = self.flow.runtime / lane / "vj"
                self.flow.directory.mkdir(parents=True)
                self.flow.records = []
                self.flow.step("large-target", "POST", "/api/auth/login", 400, raw=body)
                record = self.flow.records[0]
                path = Path(record["inputFile"])
                self.assertTrue(path.is_relative_to(self.flow.directory.parent))
                self.assertEqual(path.read_bytes(), body)
                self.assertEqual(record["inputBytes"], len(body))
                retained.append(path)
        self.assertEqual(send.call_count, 3)
        self.assertTrue(all(call.args[3] == body for call in send.call_args_list))
        self.assertEqual(len({(p.stat().st_dev, p.stat().st_ino) for p in retained}), 1)
        self.assertTrue(all(p.stat().st_mode & 0o222 == 0 for p in retained))

    def test_corrupt_shared_input_rejects_before_transport(self):
        body = b"x" * (2 * 1024 * 1024 + 1)
        store = self.flow.runtime / "shared-inputs"; store.mkdir()
        (store / (hashlib.sha256(body).hexdigest() + ".bin")).write_bytes(b"corrupt")
        self.flow.request_input_store = store
        self.flow.directory = self.flow.runtime / "source/vj"; self.flow.directory.mkdir(parents=True)
        self.flow.records = []; self.flow.port = 1234
        with patch.object(oracle, "response") as send:
            with self.assertRaisesRegex(ValueError, "retained request input differs"):
                self.flow.step("large-target", "POST", "/api/auth/login", 400, raw=body)
        send.assert_not_called()

    def test_fixture_launch_explicitly_disables_ambient_env_file(self):
        # Exercise the real Process owner; stop only at the OS launch boundary.
        with patch("check_vj_service_correctness.subprocess.Popen",
                   side_effect=OSError("launch blocked")) as launch:
            with self.assertRaisesRegex(OSError, "launch blocked"):
                oracle.Flow("vj", self.flow.runtime / "run", self.flow.runtime,
                            Path("/tool/bin/vj"), "", program=Path("/fixture.vjp"))
        self.assertEqual(launch.call_args.args[0],
                         ["/tool/bin/vj", "run", "--no-env", "/fixture.vjp"])

    def test_failed_prelaunch_database_inventory_does_not_leak_process(self):
        gate = self.flow.runtime / "pinned-gate.json"
        with patch.object(oracle, "require_current_admission") as admitted, patch.object(oracle, "database_rows", side_effect=ValueError("invalid seed")), patch.object(oracle, "Process") as process:
            with self.assertRaisesRegex(ValueError, "invalid seed"):
                oracle.Flow("node", self.flow.runtime / "run", self.flow.runtime, Path("/nonexistent-vj"), "node", correctness_gate=gate)
        admitted.assert_called_once_with(gate)
        process.assert_not_called()

    def test_duplicate_output_keys_rejected(self):
        with self.assertRaises(Exception): oracle.strict_json(b'{"ok":true,"ok":false}')


if __name__ == "__main__": unittest.main()
