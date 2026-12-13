#!/usr/bin/env python3
"""Capture complete Blog responses/effects without producing performance scores."""
from __future__ import annotations

import argparse
import base64
from contextlib import closing
import datetime as dt
import hashlib
import json
import os
import tempfile
from pathlib import Path
import re
import shutil
import sqlite3
import sys
import time
from typing import Any

from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PublicKey
import cryptography
from correctness_admission import (qualify_gate, require_candidate_correctness,
                                   require_current_admission as _require_current_admission)
from vjblog_route_catalog import routes

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_http_application_equivalence import input_inventory, response
from check_vj_service_correctness import Process, Client, free_port, json_equal, strict_json, write_json

ROOT = Path(__file__).resolve().parents[3]
SEED = "2025-01-01 00:00:00"
PUBLIC = "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a"
PRIVATE = "9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60" + PUBLIC
POLICIES = {
    "cache-control": "no-store, max-age=0, must-revalidate", "x-content-type-options": "nosniff",
    "x-frame-options": "SAMEORIGIN", "referrer-policy": "strict-origin-when-cross-origin",
    "permissions-policy": "camera=(), microphone=(), geolocation=()",
}
CLOCK_FIELDS = {"created_at", "updated_at", "used_at", "revoked_at", "published_at", "expires_at"}
PUBLIC_CASES = {
    "health": ("/health", 200), "metadata": ("/api/metadata", 200),
    "posts": ("/api/posts", 200), "post-detail": ("/api/posts/hello-vjblog", 200),
    "categories": ("/api/categories", 200), "tags": ("/api/tags", 200),
    "archive": ("/api/archive", 200), "archive-year": ("/api/archive/2025", 200),
    "archive-month": ("/api/archive/2025/1", 200), "feed": ("/api/feed", 200),
    "search": ("/api/search?q=Hello", 200), "page-detail": ("/api/pages/about", 404),
    "missing": ("/missing", 404), "future": ("/api/posts/scheduled-example", 404),
    "bad-id": ("/api/posts/no-such-post", 404),
}
AUTH_READ_CASES = {
    "session": ("/api/auth/session", 200),
    **{f"admin-{kind}": (f"/api/v1/admin/{kind}", 200)
       for kind in ("posts", "pages", "categories", "tags", "media", "settings")},
    "admin-post-detail": ("/api/v1/admin/posts/1", 200),
    "admin-missing-pages": ("/api/v1/admin/pages/99999", 404),
    "admin-missing-posts": ("/api/v1/admin/posts/99999", 404),
}
MUTATION_CASES = ("write-categories", "write-tags", "write-posts", "write-pages")
SPECIAL_CASES = ("media-lifecycle", "auth-lifecycle", "write-settings")
POLICY_CASES = {
    "method-POST": ("POST", "/health", 405), "method-PUT": ("PUT", "/health", 405),
    "method-OPTIONS": ("OPTIONS", "/health", 405), "head-health": ("HEAD", "/health", 405),
    "health-case": ("GET", "/HEALTH", 404), "health-slash": ("GET", "/health/", 404),
    "origin-denied": ("POST", "/api/auth/login", 403), "origin-allowed": ("GET", "/health", 200),
    "preflight": ("OPTIONS", "/api/posts", 204), "coding-rejection": ("GET", "/health", 415),
    "large-invalid-json": ("POST", "/api/auth/login", 400),
    "transport-body-limit": ("POST", "/api/auth/login", 413),
    "session-denied": ("GET", "/api/auth/session", 401),
    "login-malformed": ("POST", "/api/auth/login", 400),
    "login-empty": ("POST", "/api/auth/login", 400), "login-array": ("POST", "/api/auth/login", 400),
    "login-number": ("POST", "/api/auth/login", 400), "login-text": ("POST", "/api/auth/login", 400),
    "login-wrong": ("POST", "/api/auth/login", 401),
}


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def require(value: bool, message: str) -> None:
    if not value:
        raise ValueError(message)


def require_current_admission(path: Path) -> None:
    """Require the pinned correctness admission before starting a Node flow.

    Keep this boundary separate from the broader producer qualification check so
    pre-launch failures can be tested without constructing a child process.
    """
    _require_current_admission(path)


def database_rows(database: Path) -> dict[str, list[dict[str, Any]]]:
    with closing(sqlite3.connect(database, timeout=2)) as db:
        db.row_factory = sqlite3.Row
        tables = [row[0] for row in db.execute("SELECT name FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%' ORDER BY name")]
        without_rowid = {row["name"] for row in db.execute("PRAGMA table_list") if row["wr"]}
        result = {}
        for table in tables:
            quoted = '"' + table.replace('"', '""') + '"'
            ordering = "rowid"
            if table in without_rowid:
                columns = sorted((row["pk"], row["name"]) for row in db.execute(f"PRAGMA table_info({quoted})") if row["pk"])
                ordering = ", ".join('"' + name.replace('"', '""') + '"' for _, name in columns)
            result[table] = [dict(row) for row in db.execute(f"SELECT * FROM {quoted} ORDER BY {ordering}")]
        return result


def retain_request_input(body: bytes, path: Path, store: Path | None = None) -> None:
    """Retain exact input bytes; an acquisition may own one immutable shared blob."""
    expected = hashlib.sha256(body).hexdigest()
    path.parent.mkdir(parents=True, exist_ok=True)
    require(not path.is_symlink(), "request input path must not be a symlink")
    if store is None:
        if not path.exists():
            path.write_bytes(body)
    else:
        require(not store.is_symlink(), "request input store must not be a symlink")
        store = store.resolve()
        store.mkdir(parents=True, exist_ok=True)
        canonical = store / (expected + ".bin")
        if not canonical.exists():
            temporary = None
            try:
                with tempfile.NamedTemporaryFile(dir=store, prefix=".publishing-", delete=False) as output:
                    temporary = Path(output.name)
                    output.write(body)
                    output.flush()
                    os.fsync(output.fileno())
                try:
                    os.link(temporary, canonical)
                except FileExistsError:
                    pass
            finally:
                if temporary is not None:
                    temporary.unlink(missing_ok=True)
        require(not canonical.is_symlink() and canonical.is_file() and
                canonical.stat().st_size == len(body) and digest(canonical) == expected,
                "retained request input differs")
        canonical.chmod(0o444)
        if not path.exists():
            try:
                os.link(canonical, path)
            except FileExistsError:
                pass
        require(not path.is_symlink() and path.is_file() and
                (path.stat().st_dev, path.stat().st_ino) ==
                (canonical.stat().st_dev, canonical.stat().st_ino),
                "retained request input storage identity differs")
    require(not path.is_symlink() and path.is_file() and
            path.stat().st_size == len(body) and digest(path) == expected,
            "retained request input differs")


class Flow:
    def __init__(self, owner: str, directory: Path, runtime: Path, binary: Path, node: str,
                 *, program: Path | None = None, correctness_gate: Path | None = None,
                 diagnostic_tiers: bool = False, candidate_mode: bool = False,
                 request_input_store: Path | None = None, package_root: Path = ROOT / "vjblog"):
        if owner == "node":
            require(correctness_gate is not None, "Node acquisition requires its pinned correctness gate")
            (require_candidate_correctness if candidate_mode else require_current_admission)(correctness_gate)
        self.correctness_gate = correctness_gate
        self.candidate_mode = candidate_mode
        self.request_input_store = request_input_store
        self.registered_routes = routes(package_root.parent)
        self.owner, self.directory, self.runtime = owner, directory, runtime
        self.database = runtime / "data/vjblog.db"
        self.port = free_port()
        self.env = {"VJ_ARTIFACT_ROOT": str(binary.parent.parent), "VJ_ENV": "development",
                    "VJBLOG_ROOT": str(runtime), "VJBLOG_PACKAGE_ROOT": str(package_root),
                    "VJBLOG_MAX_UPLOAD_MB": "128", "VJBLOG_MAX_REQUEST_BODY_MB": "129",
                    "VJBLOG_PORT": str(self.port), "VJBLOG_RATE_LIMIT_ENABLED": "0",
                    "VJBLOG_RATE_LIMIT_MAX_REQUESTS": "0",
                    "VJBLOG_COMMENT_RATE_LIMIT_MAX_REQUESTS": "0",
                    "VJBLOG_CORS_ORIGIN": "http://localhost:4321", "VJBLOG_JWT_ALLOW_EPHEMERAL": "0",
                    "VJBLOG_JWT_PRIVATE_KEY_HEX": PRIVATE, "VJBLOG_JWT_PUBLIC_KEY_HEX": PUBLIC}
        command = [str(binary), "run", str(program or package_root / "api.vj")] if owner == "vj" else [node, str(ROOT / "benchmarks/http/nodeVjblogExpressEquivalentServer.mjs")]
        self.started = time.time()
        self.records: list[dict[str, Any]] = []
        self.refresh: dict[str, str] = {}
        self.families: dict[str, str] = {}
        self.media: dict[str, str] = {}
        self.values: dict[str, Any] = {}
        self.jtis: set[str] = set()
        self.access_tokens: set[str] = set()
        self.fixed_times = {value for rows in database_rows(self.database).values() for row in rows for key, value in row.items() if key in CLOCK_FIELDS}

        self.covered: set[tuple[str, str]] = set()
        self.server = Process(directory, command, self.env, diagnostic_tiers=diagnostic_tiers)

    def now(self, value: Any, field: str) -> Any:
        if field not in CLOCK_FIELDS or value in (None, "", SEED) or not isinstance(value, str):
            return value
        stamp = None
        for date_format in ("%Y-%m-%d %H:%M:%S", "%Y-%m-%d %H:%M:%S.%f"):
            try:
                stamp = dt.datetime.strptime(value, date_format).replace(
                    tzinfo=dt.timezone.utc
                ).timestamp()
                break
            except ValueError:
                pass
        if stamp is None:
            raise ValueError("invalid generated UTC field: " + field)
        if value in self.fixed_times:
            return value
        # Fixed workload dates remain literal. Only bounded generated timestamps
        # are normalized; far-future schedules are not masked as current time.
        offset = 2592000 if field == "expires_at" else 0
        if self.started - 2 + offset <= stamp <= time.time() + 2 + offset:
            return "@refresh-expiry" if offset else "@current-time"
        raise ValueError("generated clock field outside acquisition window: " + field)

    def token(self, token: str, label: str) -> dict[str, Any]:
        parts = token.split(".")
        require(len(parts) == 3, "access token shape")
        decode = lambda raw: base64.urlsafe_b64decode(raw + "=" * (-len(raw) % 4))
        head, payload = strict_json(decode(parts[0])), strict_json(decode(parts[1]))
        require(head == {"alg": "EdDSA", "typ": "JWT", "kid": "default"}, "access token header")
        Ed25519PublicKey.from_public_bytes(bytes.fromhex(PUBLIC)).verify(decode(parts[2]), (parts[0] + "." + parts[1]).encode())
        require(set(payload) == {"iss", "sub", "aud", "iat", "nbf", "exp", "jti", "role", "ver", "typ"}, "access token claims")
        require(payload["iss"] == "vjblog" and payload["aud"] == "vjblog-api" and payload["typ"] == "access", "token audience/type")
        require(str(payload["sub"]) == "1" and payload["role"] == "admin" and type(payload["ver"]) is int and payload["ver"] == 0, "token principal")
        require(all(type(payload[key]) is int for key in ["iat", "nbf", "exp"]), "token time types")
        require(self.started - 2 <= payload["iat"] <= time.time() + 2 and payload["nbf"] == payload["iat"] and payload["exp"] - payload["iat"] == 900, "token lifetime")
        require(bool(re.fullmatch(r"[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}", payload["jti"])), "token UUID")
        require(payload["jti"] not in self.jtis and token not in self.access_tokens, "access token/JTI reused")
        self.jtis.add(payload["jti"]); self.access_tokens.add(token)
        self.values[label + "-access"] = token
        return {**payload, "iat": "@issued", "nbf": "@issued", "exp": "@issued+900", "jti": "@fresh-uuid"}

    def canonical(self, value: Any, field: str = "") -> Any:
        if isinstance(value, dict):
            return {key: self.canonical(item, key) for key, item in value.items()}
        if isinstance(value, list):
            return [self.canonical(item, field) for item in value]
        if isinstance(value, bytes):
            return {"blobBase64": base64.b64encode(value).decode()}
        if isinstance(value, str):
            if field in {"root_dir", "url"}:
                return value.replace(str(self.runtime), "@runtime")
            if value in self.refresh:
                return self.refresh[value]
            if value in self.families:
                return self.families[value]
            if value in self.media:
                return self.media[value]
        return self.now(value, field)

    def effects(self) -> dict[str, Any]:
        rows = database_rows(self.database)
        self.media = {}
        for row in rows.get("media", []):
            path = row["storage_path"]
            stored = (self.runtime / path.lstrip("/")).resolve()
            require(stored.is_relative_to(self.runtime.resolve()) and stored.is_file(), "media file missing or escaped")
            require(stored.stat().st_size == row["size_bytes"], "media size effect differs")
            require(path not in self.media, "multiple media rows share a file path")
            self.media[path] = "@media-file-" + str(row["id"])
        files = {}
        for path in sorted(self.runtime.rglob("*")):
            if path.is_file() and path not in {self.database, Path(str(self.database) + "-wal"), Path(str(self.database) + "-shm"), Path(str(self.database) + "-journal")}:
                relative = "/" + str(path.relative_to(self.runtime))
                canonical = self.media.get(relative, relative)
                require(canonical not in files, "canonical file identity collision")
                files[canonical] = {"sha256": digest(path), "bytes": path.stat().st_size}
        return {"tables": self.canonical(rows), "files": files}

    def register_tokens(self, payload: dict[str, Any], label: str) -> dict[str, Any]:
        access = self.token(payload["access_token"], label)
        refresh = payload["refresh_token"]
        require(isinstance(refresh, str) and bool(re.fullmatch(r"[A-Za-z0-9_-]{63}", refresh)), "refresh token shape")
        require(refresh not in self.values.values(), "refresh token reused")
        hashed = hashlib.sha256(refresh.encode()).hexdigest()
        with closing(sqlite3.connect(self.database)) as db:
            row = db.execute("SELECT family_id,user_id,used_at,revoked_at,expires_at FROM refresh_tokens WHERE token_hash=?", (hashed,)).fetchall()
        require(len(row) == 1 and row[0][1:4] == (1, "", ""), "refresh token storage")
        require(self.now(row[0][4], "expires_at") == "@refresh-expiry", "refresh expiry effect")
        family = row[0][0]
        require(bool(re.fullmatch(r"[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}", family)), "refresh family shape")
        if label == "rotation":
            require(self.families.get(family) == "@family-login", "refresh rotation changed family")
            with closing(sqlite3.connect(self.database)) as db:
                previous = db.execute("SELECT used_at,revoked_at,replaced_by_hash FROM refresh_tokens WHERE token_hash=?", (hashlib.sha256(self.values["login-refresh"].encode()).hexdigest(),)).fetchall()
            require(len(previous) == 1 and self.now(previous[0][0], "used_at") == "@current-time" and previous[0][1:] == ("", hashed), "rotation failed prior-token transition")
        else:
            require(family not in self.families, "independent login reused refresh family")
        self.families.setdefault(family, "@family-" + label)
        self.refresh[hashed] = "@refresh-hash-" + label
        self.refresh[refresh] = "@refresh-" + label
        self.values[label + "-refresh"] = refresh
        return {**payload, "access_token": access, "refresh_token": "@refresh-" + label}

    def step(self, label: str, method: str, path: str, expected: int, *, data: Any = None,
             raw: bytes | None = None, content_type: str = "application/json", auth: str = "", headers: dict[str, str] | None = None,
             token_label: str = "", effect=None, capture=None) -> Any:
        if self.owner == "node":
            (require_candidate_correctness if getattr(self, "candidate_mode", False)
             else require_current_admission)(self.correctness_gate)
        item: dict[str, Any] = {"label": label, "method": method, "path": path, "expectedStatus": expected, "valid": False}
        body = raw if raw is not None else json.dumps(data).encode() if data is not None else None
        extra = {"X-Request-ID": label, **(headers or {})}
        if auth:
            if auth not in self.values:
                item["blocked"] = "authentication prerequisite: " + auth
                self.records.append(item); write_json(self.directory / f"case-{len(self.records):03d}.json", item)
                return None
            extra["Authorization"] = "Bearer " + self.values[auth]
        item.update(requestContentType=content_type, requestHeaders=extra)
        if body is not None and len(body) > 2 * 1024 * 1024:
            hashed = hashlib.sha256(body).hexdigest()
            input_path = self.directory.parent / "request-inputs" / (hashed + ".bin")
            retain_request_input(body, input_path, self.request_input_store)
            item.update(inputFile=str(input_path), inputSha256=hashed, inputBytes=len(body))
        else:
            item["inputBase64"] = base64.b64encode(body or b"").decode()
        payload = None
        try:
            record = response(self.port, method, path, body, content_type, extra)
            item["response"] = record
            require("error" not in record, "transport/decode error: " + str(record.get("error")))
            require(record["status"] == expected, "unexpected status")
            require(record["validLength"] and record["codingContractValid"] and record["requiredHeadersValid"] and record["validRejectionBody"], "invalid response framing/coding")
            if expected == 413:
                require(record.get("payload") == "request body limit exceeded" and record.get("closedAfterResponse") is True, "body-limit bytes/EOF differ")
                require([v.lower() for k, v in record["headers"] if k.lower() == "connection"] == ["close"], "body-limit connection did not close")
            policy = expected not in {413, 415}
            selected = {key: [value for name, value in record["headers"] if name.lower() == key] for key in POLICIES}
            request_id = [value for name, value in record["headers"] if name.lower() == "x-request-id"]
            if policy:
                for key, value in POLICIES.items():
                    require(selected[key] == [value], "required policy header differs: " + key)
                require(request_id == [extra["X-Request-ID"]], "request ID header differs")
            selected["x-request-id"] = request_id
            for name in ["access-control-allow-origin", "access-control-allow-methods", "access-control-allow-headers", "access-control-max-age", "vary", "allow", "retry-after", "content-type", "accept-encoding"]:
                selected[name] = [v for k, v in record["headers"] if k.lower() == name]
            payload = record.get("payload")
            if expected not in {204, 413, 415} and method != "HEAD":
                require(isinstance(payload, dict), "expected object JSON payload")
            if expected == 415 and "Content-Encoding" not in extra:
                require(isinstance(payload, dict) and isinstance(payload.get("error"), str), "expected JSON validation rejection")
            if token_label and record["status"] == 200:
                payload = self.register_tokens(payload, token_label)
            if capture:
                capture(record.get("payload"))
            effects = self.effects()
            item["effects"] = effects
            if effect:
                require(effect(), "independent business effect failed")
            item["canonical"] = {"status": record["status"], "headers": selected, "payload": self.canonical(payload), "effects": effects}
            item["valid"] = True
            for route in self.registered_routes:
                pattern = re.sub(r":[^/]+", "[^/]+", route["path"])
                if route["method"] == method and re.fullmatch(pattern, path.split("?", 1)[0]):
                    self.covered.add((method, route["path"]))
        except Exception as error:
            item["failure"] = type(error).__name__ + ": " + str(error)
            # Retain complete side effects even when status/headers/body failed.
            try:
                item.setdefault("effects", self.effects())
            except Exception as effect_error:
                item["effectFailure"] = str(effect_error)
        self.records.append(item)
        write_json(self.directory / f"case-{len(self.records):03d}.json", item)
        return payload

    def sql(self, query: str, params=()) -> list[tuple[Any, ...]]:
        with closing(sqlite3.connect(self.database)) as db:
            return db.execute(query, params).fetchall()

    def run(self, selected_case: str | None = None) -> None:
        self.server.__enter__()
        try:
            Client(self.server, self.port, blog=True).ready(lambda value: value["status"] == "ok")
            if selected_case is not None:
                if selected_case in POLICY_CASES:
                    self.policy_case(selected_case)
                elif selected_case in AUTH_READ_CASES or selected_case in MUTATION_CASES or selected_case in SPECIAL_CASES:
                    self.step("login", "POST", "/api/auth/login", 200,
                              data={"username": "admin", "password": "admin"}, token_label="login")
                    require(self.records[-1].get("valid") is True and "login-access" in self.values,
                            "module authentication setup failed")
                    if selected_case in MUTATION_CASES:
                        self.mutation_case(selected_case)
                    elif selected_case in SPECIAL_CASES:
                        self.special_case(selected_case)
                    else:
                        path, status = AUTH_READ_CASES[selected_case]
                        self.step(selected_case, "GET", path, status, auth="login-access")
                else:
                    path, status = PUBLIC_CASES[selected_case]
                    self.step(selected_case, "GET", path, status)
                return
            self.step("health", "GET", "/health", 200)
            for label, path in [("metadata", "/api/metadata"), ("posts", "/api/posts"), ("post-detail", "/api/posts/hello-vjblog"),
                                ("categories", "/api/categories"), ("tags", "/api/tags"), ("archive", "/api/archive"),
                                ("archive-year", "/api/archive/2025"), ("archive-month", "/api/archive/2025/1"),
                                ("feed", "/api/feed"), ("search", "/api/search?q=Hello"), ("page-detail", "/api/pages/about")]:
                self.step(label, "GET", path, 200 if label != "page-detail" else 404)
            for label, path in [("missing", "/missing"), ("future", "/api/posts/scheduled-example"), ("bad-id", "/api/posts/no-such-post")]:
                self.step(label, "GET", path, 404)
            for method in ["POST", "PUT", "OPTIONS"]:
                self.step("method-" + method, method, "/health", 405)
            self.step("head-health", "HEAD", "/health", 405)
            self.step("health-case", "GET", "/HEALTH", 404)
            self.step("health-slash", "GET", "/health/", 404)
            self.step("origin-denied", "POST", "/api/auth/login", 403, raw=b"{", headers={"Origin": "https://untrusted.invalid"})
            self.step("origin-allowed", "GET", "/health", 200, headers={"Origin": "http://localhost:4321"})
            self.step("preflight", "OPTIONS", "/api/posts", 204, headers={"Origin": "http://localhost:4321"})
            self.step("coding-rejection", "GET", "/health", 415, headers={"Content-Encoding": "gzip"})
            self.step("large-invalid-json", "POST", "/api/auth/login", 400, raw=b"x" * 1048577)
            self.step("transport-body-limit", "POST", "/api/auth/login", 413, raw=b"x" * 135266305, headers={"Connection": "keep-alive"})
            self.step("session-denied", "GET", "/api/auth/session", 401)
            for label, raw in [("login-malformed", b"{"), ("login-empty", b""), ("login-array", b"[]"), ("login-number", b"4")]:
                self.step(label, "POST", "/api/auth/login", 400, raw=raw)
            self.step("login-text", "POST", "/api/auth/login", 400, data={"username": "admin", "password": "admin"}, content_type="text/plain")
            self.step("login-wrong", "POST", "/api/auth/login", 401, data={"username": "admin", "password": "wrong"})
            self.step("login", "POST", "/api/auth/login", 200, data={"username": "admin", "password": "admin"}, token_label="login")
            self.step("session", "GET", "/api/auth/session", 200, auth="login-access")
            for kind in ["posts", "pages", "categories", "tags", "media", "settings"]:
                self.step("admin-" + kind, "GET", "/api/v1/admin/" + kind, 200, auth="login-access")
            self.step("admin-post-detail", "GET", "/api/v1/admin/posts/1", 200, auth="login-access")
            for kind in ["pages", "posts"]:
                self.step("admin-missing-" + kind, "GET", "/api/v1/admin/" + kind + "/99999", 404, auth="login-access")
            for kind in ["categories", "tags"]:
                name = "equivalence-" + kind
                self.step("create-" + kind, "POST", "/api/v1/admin/" + kind, 201, auth="login-access", data={"name": name, "slug": name, "description": "Created"},
                          effect=lambda kind=kind, name=name: self.sql(f"SELECT slug FROM {kind} WHERE slug=?", (name,)) == [(name,)],
                          capture=lambda payload, kind=kind: self.values.__setitem__(kind, payload["item"]["id"]))
                identity = self.values.get(kind, "99999")
                self.step("update-" + kind, "PATCH", f"/api/v1/admin/{kind}/{identity}", 200, auth="login-access", data={"name": name, "slug": name, "description": "Updated"})
            post = {"title": "Equivalence post", "slug": "equivalence-post", "excerpt": "Complete effect", "body_source": "# Equivalence", "status": "draft",
                    "category_ids": [self.values.get("categories", "99999")], "tag_ids": [self.values.get("tags", "99999")]}
            self.step("create-post", "POST", "/api/v1/admin/posts", 201, auth="login-access", data=post,
                      capture=lambda payload: self.values.__setitem__("post", payload["post"]["id"]),
                      effect=lambda: self.sql("SELECT status FROM posts WHERE slug='equivalence-post'") == [("draft",)])
            identity = self.values.get("post", "99999")
            self.step("update-post", "PATCH", f"/api/v1/admin/posts/{identity}", 200, auth="login-access", data={**post, "status": "published", "published_at": SEED},
                      effect=lambda: self.sql("SELECT status,body_html FROM posts WHERE slug='equivalence-post'") == [("published", '<h1 id="equivalence">Equivalence</h1>')])
            self.step("read-created-post", "GET", "/api/posts/equivalence-post", 200)
            page = {"title": "Equivalence page", "slug": "equivalence-page", "excerpt": "Page effect", "body_source": "# Page", "status": "draft", "show_in_nav": "1", "nav_order": "1",
                    "nav_label": "Page", "cover_media_id": "0", "seo_title": "", "seo_description": ""}
            self.step("create-page", "POST", "/api/v1/admin/pages", 201, auth="login-access", data=page, capture=lambda payload: self.values.__setitem__("page", payload["page"]["id"]))
            identity = self.values.get("page", "99999")
            self.step("update-page", "PATCH", f"/api/v1/admin/pages/{identity}", 200, auth="login-access", data={**page, "status": "published"},
                      effect=lambda: self.sql("SELECT status,body_html FROM pages WHERE slug='equivalence-page'") == [("published", '<h1 id="page">Page</h1>')])
            self.step("read-created-page", "GET", "/api/pages/equivalence-page", 200)
            self.step("admin-created-page", "GET", f"/api/v1/admin/pages/{identity}", 200, auth="login-access")
            settings = {"site_title": "Equivalent site", "site_tagline": "Same effects", "site_description": "Checked", "site_footer_text": "", "site_about_url": "/about", "site_github_url": "", "site_x_url": "",
                        "site_logo_media_id": "0", "site_favicon_media_id": "0", "public_theme": "default", "author_display_name": "Admin", "author_bio": "", "author_avatar_media_id": "0",
                        "author_website_url": "", "author_github_url": "", "author_x_url": ""}
            self.step("update-settings", "PATCH", "/api/v1/admin/settings", 200, auth="login-access", data=settings,
                      effect=lambda: self.sql("SELECT value FROM site_settings WHERE key='site_title'") == [("Equivalent site",)])
            self.media_flow()
            self.step("refresh", "POST", "/api/auth/refresh", 200, data={"refresh_token": self.values.get("login-refresh", "missing")}, token_label="rotation")
            self.step("refresh-replay", "POST", "/api/auth/refresh", 401, data={"refresh_token": self.values.get("login-refresh", "missing")},
                      effect=lambda: all(bool(row[0]) for row in self.sql("SELECT revoked_at FROM refresh_tokens")) and bool(self.sql("SELECT id FROM refresh_tokens")))
            self.step("refresh-revoked", "POST", "/api/auth/refresh", 401, data={"refresh_token": self.values.get("rotation-refresh", "missing")})
            self.step("fresh-login", "POST", "/api/auth/login", 200, data={"username": "admin", "password": "admin"}, token_label="fresh")
            self.step("logout", "POST", "/api/auth/logout", 200, data={"refresh_token": self.values.get("fresh-refresh", "missing")})
            self.step("logout-refresh", "POST", "/api/auth/refresh", 401, data={"refresh_token": self.values.get("fresh-refresh", "missing")})
            for kind, key in [("posts", "post"), ("pages", "page"), ("categories", "categories"), ("tags", "tags")]:
                identity = self.values.get(key, "99999")
                self.step("delete-" + kind, "DELETE", f"/api/v1/admin/{kind}/{identity}", 200, auth="login-access",
                          effect=lambda kind=kind, identity=identity: not self.sql(f"SELECT id FROM {kind} WHERE id=?", (identity,)))
        finally:
            self.server.__exit__(*sys.exc_info())
            write_json(self.directory / "final-effects.json", self.effects())
            with closing(sqlite3.connect(self.database)) as db:
                require(db.execute("PRAGMA integrity_check").fetchall() == [("ok",)], "shutdown database integrity")
            write_json(self.directory / "coverage.json", {"covered": sorted(self.covered), "registered": self.registered_routes,
                       "uncovered": [row for row in self.registered_routes if (row["method"], row["path"]) not in self.covered]})

    def policy_case(self, selected_case: str) -> None:
        """Exercise one admission or rejection policy against a fresh runtime."""
        method, path, status = POLICY_CASES[selected_case]
        options: dict[str, Any] = {}
        if selected_case == "origin-denied":
            options = {"raw": b"{", "headers": {"Origin": "https://untrusted.invalid"}}
        elif selected_case == "origin-allowed":
            options = {"headers": {"Origin": "http://localhost:4321"}}
        elif selected_case == "preflight":
            options = {"headers": {"Origin": "http://localhost:4321"}}
        elif selected_case == "coding-rejection":
            options = {"headers": {"Content-Encoding": "gzip"}}
        elif selected_case == "large-invalid-json":
            options = {"raw": b"x" * 1048577}
        elif selected_case == "transport-body-limit":
            options = {"raw": b"x" * 135266305, "headers": {"Connection": "keep-alive"}}
        elif selected_case in {"login-malformed", "login-empty", "login-array", "login-number"}:
            options = {"raw": {"login-malformed": b"{", "login-empty": b"", "login-array": b"[]",
                               "login-number": b"4"}[selected_case]}
        elif selected_case == "login-text":
            options = {"data": {"username": "admin", "password": "admin"}, "content_type": "text/plain"}
        elif selected_case == "login-wrong":
            options = {"data": {"username": "admin", "password": "wrong"}}
        self.step(selected_case, method, path, status, **options)

    def mutation_case(self, selected_case: str) -> None:
        """Exercise one resource lifecycle in its own authenticated runtime."""
        def checked(*args, **kwargs):
            result = self.step(*args, **kwargs)
            require(self.records[-1].get("valid") is True, "resource setup or mutation failed")
            return result

        def make_taxonomy(kind: str) -> Any:
            name = "equivalence-" + kind
            checked("create-" + kind, "POST", "/api/v1/admin/" + kind, 201, auth="login-access",
                    data={"name": name, "slug": name, "description": "Created"},
                    effect=lambda: self.sql(f"SELECT slug FROM {kind} WHERE slug=?", (name,)) == [(name,)],
                    capture=lambda payload: self.values.__setitem__(kind, payload["item"]["id"]))
            return self.values[kind]

        kind = selected_case.removeprefix("write-")
        if kind in {"categories", "tags"}:
            identity = make_taxonomy(kind)
            name = "equivalence-" + kind
            checked("update-" + kind, "PATCH", f"/api/v1/admin/{kind}/{identity}", 200,
                    auth="login-access", data={"name": name, "slug": name, "description": "Updated"})
        elif kind == "posts":
            category, tag = make_taxonomy("categories"), make_taxonomy("tags")
            post = {"title": "Equivalence post", "slug": "equivalence-post", "excerpt": "Complete effect",
                    "body_source": "# Equivalence", "status": "draft", "category_ids": [category], "tag_ids": [tag]}
            checked("create-post", "POST", "/api/v1/admin/posts", 201, auth="login-access", data=post,
                    capture=lambda payload: self.values.__setitem__("post", payload["post"]["id"]),
                    effect=lambda: self.sql("SELECT status FROM posts WHERE slug='equivalence-post'") == [("draft",)])
            identity = self.values["post"]
            checked("update-post", "PATCH", f"/api/v1/admin/posts/{identity}", 200, auth="login-access",
                    data={**post, "status": "published", "published_at": SEED},
                    effect=lambda: self.sql("SELECT status,body_html FROM posts WHERE slug='equivalence-post'") ==
                    [("published", '<h1 id="equivalence">Equivalence</h1>')])
            checked("read-created-post", "GET", "/api/posts/equivalence-post", 200)
        else:
            page = {"title": "Equivalence page", "slug": "equivalence-page", "excerpt": "Page effect",
                    "body_source": "# Page", "status": "draft", "show_in_nav": "1", "nav_order": "1",
                    "nav_label": "Page", "cover_media_id": "0", "seo_title": "", "seo_description": ""}
            checked("create-page", "POST", "/api/v1/admin/pages", 201, auth="login-access", data=page,
                    capture=lambda payload: self.values.__setitem__("page", payload["page"]["id"]))
            identity = self.values["page"]
            checked("update-page", "PATCH", f"/api/v1/admin/pages/{identity}", 200, auth="login-access",
                    data={**page, "status": "published"},
                    effect=lambda: self.sql("SELECT status,body_html FROM pages WHERE slug='equivalence-page'") ==
                    [("published", '<h1 id="page">Page</h1>')])
            checked("read-created-page", "GET", "/api/pages/equivalence-page", 200)
            checked("admin-created-page", "GET", f"/api/v1/admin/pages/{identity}", 200, auth="login-access")
        checked("delete-" + kind, "DELETE", f"/api/v1/admin/{kind}/{identity}", 200, auth="login-access",
                effect=lambda: not self.sql(f"SELECT id FROM {kind} WHERE id=?", (identity,)))

    def special_case(self, selected_case: str) -> None:
        """Exercise one authenticated state transition in an isolated runtime."""
        if selected_case == "media-lifecycle":
            self.media_flow()
            require(all(record.get("valid") is True for record in self.records), "media lifecycle failed")
            return
        if selected_case == "write-settings":
            settings = {"site_title": "Equivalent site", "site_tagline": "Same effects", "site_description": "Checked",
                        "site_footer_text": "", "site_about_url": "/about", "site_github_url": "", "site_x_url": "",
                        "site_logo_media_id": "0", "site_favicon_media_id": "0", "public_theme": "default",
                        "author_display_name": "Admin", "author_bio": "", "author_avatar_media_id": "0",
                        "author_website_url": "", "author_github_url": "", "author_x_url": ""}
            self.step("update-settings", "PATCH", "/api/v1/admin/settings", 200, auth="login-access", data=settings,
                      effect=lambda: self.sql("SELECT value FROM site_settings WHERE key='site_title'") == [("Equivalent site",)])
            require(self.records[-1].get("valid") is True, "settings mutation failed")
            return
        self.step("refresh", "POST", "/api/auth/refresh", 200,
                  data={"refresh_token": self.values["login-refresh"]}, token_label="rotation")
        require(self.records[-1].get("valid") is True, "refresh rotation failed")
        self.step("refresh-replay", "POST", "/api/auth/refresh", 401,
                  data={"refresh_token": self.values["login-refresh"]},
                  effect=lambda: all(bool(row[0]) for row in self.sql("SELECT revoked_at FROM refresh_tokens"))
                  and bool(self.sql("SELECT id FROM refresh_tokens")))
        self.step("refresh-revoked", "POST", "/api/auth/refresh", 401,
                  data={"refresh_token": self.values["rotation-refresh"]})
        self.step("fresh-login", "POST", "/api/auth/login", 200,
                  data={"username": "admin", "password": "admin"}, token_label="fresh")
        require(self.records[-1].get("valid") is True, "fresh login failed")
        self.step("logout", "POST", "/api/auth/logout", 200,
                  data={"refresh_token": self.values["fresh-refresh"]})
        self.step("logout-refresh", "POST", "/api/auth/refresh", 401,
                  data={"refresh_token": self.values["fresh-refresh"]})
        require(all(record.get("valid") is True for record in self.records), "token lifecycle failed")

    def media_flow(self) -> None:
        png = base64.b64decode("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMCAO+jWTkAAAAASUVORK5CYII=")
        invalid_boundary = "vj-blog-equivalence-invalid-upload"
        empty_multipart = (f'--{invalid_boundary}\r\nContent-Disposition: form-data; name="file"; filename="empty.png"\r\nContent-Type: image/png\r\n\r\n\r\n--{invalid_boundary}--\r\n').encode()
        bad_mime = (f'--{invalid_boundary}\r\nContent-Disposition: form-data; name="file"; filename="bad.bin"\r\nContent-Type: application/octet-stream\r\n\r\nnot-an-image\r\n--{invalid_boundary}--\r\n').encode()
        self.step("upload-not-multipart", "POST", "/api/v1/admin/media", 400, auth="login-access", raw=b"{}", content_type="application/json",
                  effect=lambda: self.sql("SELECT id FROM media WHERE original_name IN ('empty.png','bad.bin')") == [])
        self.step("upload-empty-file", "POST", "/api/v1/admin/media", 400, auth="login-access", raw=empty_multipart,
                  content_type="multipart/form-data; boundary=" + invalid_boundary,
                  effect=lambda: self.sql("SELECT id FROM media WHERE original_name='empty.png'") == [])
        self.step("upload-invalid-mime", "POST", "/api/v1/admin/media", 415, auth="login-access", raw=bad_mime,
                  content_type="multipart/form-data; boundary=" + invalid_boundary,
                  effect=lambda: self.sql("SELECT id FROM media WHERE original_name='bad.bin'") == [])
        boundary = "vj-blog-equivalence-fixture"
        multipart = (f'--{boundary}\r\nContent-Disposition: form-data; name="file"; filename="equivalence.png"\r\nContent-Type: image/png\r\n\r\n').encode() + png + f"\r\n--{boundary}--\r\n".encode()
        def stored(payload):
            row = payload["media"][0]; self.values["media"] = row["id"]
            path = self.runtime / row["storage_path"].lstrip("/")
            require(path.resolve().is_relative_to(self.runtime.resolve()) and path.read_bytes() == png, "uploaded bytes differ")
            stored = self.sql("SELECT storage_path,size_bytes,mime_type,original_name FROM media WHERE id=?", (row["id"],))
            require(stored == [(row["storage_path"], len(png), "image/png", "equivalence.png")], "upload response/database binding differs")
            require(row["size_bytes"] == str(len(png)) and row["mime_type"] == "image/png" and row["original_name"] == "equivalence.png", "upload response metadata differs")
            self.values["media-path"] = str(path)
        self.step("upload-media", "POST", "/api/v1/admin/media", 201, auth="login-access", raw=multipart, content_type="multipart/form-data; boundary=" + boundary, capture=stored)
        identity = self.values.get("media", "99999")
        self.step("preview-media", "GET", f"/api/v1/admin/media/{identity}/preview", 200, auth="login-access")
        self.step("update-media", "PATCH", f"/api/v1/admin/media/{identity}", 200, auth="login-access", data={"alt_text": "Updated alt"})
        self.step("bulk-media", "POST", "/api/v1/admin/media/bulk", 200, auth="login-access", data={"operation": "update_alt_text", "ids": [identity], "alt_text": "Bulk alt"})
        self.step("delete-media", "DELETE", f"/api/v1/admin/media/{identity}", 200, auth="login-access", effect=lambda: not self.sql("SELECT id FROM media WHERE id=?", (identity,)) and "media-path" in self.values and not Path(self.values["media-path"]).exists())


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vj", type=Path, required=True)
    parser.add_argument("--correctness-gate", type=Path)
    parser.add_argument("--lane", choices=("source", "program", "aot"), default="source",
                        help="run the same complete VJ flow from source, checked program, or AOT artifact")
    parser.add_argument("--vj-only", action="store_true",
                        help="run the complete VJ flow without starting Node or bypassing Node admission")
    parser.add_argument("--candidate-correctness", action="store_true",
                        help="explicitly acquire correctness-only candidate evidence; never permits performance")
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--case", choices=tuple(PUBLIC_CASES) + tuple(AUTH_READ_CASES) + MUTATION_CASES + SPECIAL_CASES + tuple(POLICY_CASES),
                        help="acquire one independent VJ correctness workflow")
    parser.add_argument("--request-input-store", type=Path,
                        help="one acquisition-owned store on the same filesystem as its lane payloads")
    args = parser.parse_args(); binary = args.vj.resolve(); output = args.output.resolve()
    require(not args.case or args.vj_only, "--case requires --vj-only")
    require(args.vj_only or args.correctness_gate is not None,
            "--correctness-gate is required unless --vj-only is selected")
    require(not args.candidate_correctness or not args.vj_only,
            "--candidate-correctness requires a Node comparison lane")
    gate = None if args.vj_only else qualify_gate(args.correctness_gate.resolve(), binary,
                                                  candidate_mode=args.candidate_correctness)
    output.mkdir(parents=True, exist_ok=False)
    # Artifact lanes compare the VJ checked artifact/AOT image with the same
    # ordinary Node product path.  The Flow already selects `program` only for
    # the VJ owner, so keeping this acquisition VJ-only would leave the
    # cross-runtime artifact contract permanently untested.
    state = {"state": "running", "performance": "unknown", "fullBlogEquivalence": False,
             "lane": args.lane}
    write_json(output / "state.json", state)
    try:
        node = shutil.which("node")
        if not args.vj_only:
            require(node is not None, "Node executable missing")
        base = [binary, Path(sys.executable).resolve(), Path(__file__).resolve()]
        if not args.vj_only:
            base += [Path(node).resolve(), args.correctness_gate.resolve()]
            if gate.get("sourceManifest"):
                base.append(Path(gate["sourceManifest"]))
        base += [
                ROOT / "scripts/checks/product/check_http_application_equivalence.py", ROOT / "scripts/checks/product/check_vj_service_correctness.py",
                ROOT / "tests/unit/test_vjblog_equivalence_oracle.py"]
        trees = [ROOT / "vjblog", ROOT / "engine/vj"]
        if not args.vj_only:
            trees += [ROOT / "benchmarks/http/node_modules", Path(cryptography.__file__).parent]
        trees += [
                 binary.parent.parent / "stdlib", binary.parent.parent / "cpp-runtime/stdlib"]
        if not args.vj_only:
            base += [path for path in (ROOT / "benchmarks/http").iterdir() if path.is_file() and path.suffix in {".mjs", ".cjs", ".json"}]
        identities = input_inventory(base, trees); write_json(output / "identities.json", identities)
        program = None
        if args.lane != "source":
            program = output / (args.lane + ".vjp")
            build_command = [str(binary), "build", str(ROOT / "vjblog/api.vj"), "--emit", "program"]
            if args.lane == "aot":
                build_command.append("--aot")
            build_command += ["-o", str(program)]
            with Process(output / "build", build_command,
                         {"VJ_ARTIFACT_ROOT": str(binary.parent.parent),
                          "VJBLOG_PACKAGE_ROOT": str(ROOT / "vjblog")}) as build:
                build.finish(180)
            require(program.is_file(), "complete Blog lane artifact was not produced")
            write_json(output / "artifact.json", {"lane": args.lane, "path": str(program), "sha256": digest(program)})
        seed = output / "seed"; seed.mkdir()
        with Process(output / "migration", [str(binary), "run", str(ROOT / "vjblog/migrate.vj")],
                     {"VJ_ARTIFACT_ROOT": str(binary.parent.parent), "VJBLOG_ROOT": str(seed), "VJBLOG_PACKAGE_ROOT": str(ROOT / "vjblog"), "VJ_ENV": "development", "VJBLOG_ADMIN_USERNAME": "admin", "VJBLOG_ADMIN_PASSWORD": "admin"}) as migration:
            migration.finish(120)
        database = seed / "data/vjblog.db"
        with closing(sqlite3.connect(database)) as db:
            for table in database_rows(database):
                columns = [row[1] for row in db.execute('PRAGMA table_info("' + table + '")')]
                for column in {"created_at", "updated_at"}.intersection(columns):
                    db.execute(f'UPDATE "{table}" SET "{column}"=?', (SEED,))
            db.execute("UPDATE posts SET published_at=? WHERE status='published'", (SEED,)); db.commit()
        write_json(output / "seed-database.json", database_rows(database))
        write_json(output / "seed-files.json", {str(path.relative_to(seed)): digest(path) for path in seed.rglob("*") if path.is_file()})
        flows = {}
        owners = ["vj"] if args.vj_only else ["vj", "node"]
        for owner in owners:
            runtime = output / (owner + "-runtime"); shutil.copytree(seed, runtime)
            flow = Flow(owner, output / owner, runtime, binary, node or "", program=program,
                        correctness_gate=None if args.vj_only else args.correctness_gate.resolve(),
                        candidate_mode=args.candidate_correctness,
                        request_input_store=args.request_input_store); flows[owner] = flow; flow.run(args.case)
        differences = []
        if not args.vj_only:
            for a, b in zip(flows["vj"].records, flows["node"].records, strict=True):
                require(a["label"] == b["label"], "case identity differs")
                if not a["valid"] or not b["valid"] or not json_equal(a.get("canonical"), b.get("canonical")):
                    differences.append({"label": a["label"], "vjValid": a["valid"], "nodeValid": b["valid"], "vjFailure": a.get("failure"), "nodeFailure": b.get("failure"),
                                        "responseEqual": json_equal(a.get("canonical", {}).get("payload"), b.get("canonical", {}).get("payload")),
                                        "headersEqual": json_equal(a.get("canonical", {}).get("headers"), b.get("canonical", {}).get("headers")),
                                        "effectsEqual": json_equal(a.get("effects"), b.get("effects"))})
        if not args.vj_only:
            qualify_gate(args.correctness_gate.resolve(), binary, candidate_mode=args.candidate_correctness)
        require(input_inventory(base, trees) == identities, "inputs changed during acquisition")
        for input_path in (output / "request-inputs").glob("*.bin"):
            require(digest(input_path) == input_path.stem, "retained large request input changed")
        full_equivalence = (not args.vj_only and not differences and
                            all(all(record.get("valid") for record in flow.records)
                                for flow in flows.values()) and
                            all(not json.loads((output / owner / "coverage.json").read_text(encoding="utf-8")).get("uncovered")
                                for owner in flows))
        result = {"scope": "VJ-only" if args.vj_only else "VJ-vs-Node", "lane": args.lane,
                  "casesPerRuntime": len(flows["vj"].records),
                  "matchingPairs": None if args.vj_only else len(flows["vj"].records) - len(differences), "differences": differences,
                  "fullBlogEquivalence": full_equivalence, "nodeComparisons": "not run" if args.vj_only else "acquired",
                  "performance": "unknown", "remaining": ["Cross-runtime response/effect equivalence" if args.vj_only else "All diagnostic mismatches and route gaps", "Background publication equivalence", "Actual pending-work cancellation and shutdown equivalence", "Separate startup/artifact/runtime lanes and six independent metrics"]}
        if args.case:
            result["moduleCase"] = args.case
        if program is not None:
            result["artifact"] = {"path": str(program), "sha256": digest(program)}
        write_json(output / "result.json", result)
        state.update(state=("complete-vj-only-module" if args.case else "complete-vj-only-acquisition")
                     if args.vj_only else "complete-diagnostic-acquisition",
                     mismatches=len(differences), fullBlogEquivalence=full_equivalence)
        print(json.dumps({key: value for key, value in result.items() if key != "differences"}))
        return 0 if not differences and all(all(record.get("valid") for record in flow.records)
                                            for flow in flows.values()) else 1
    except Exception as error:
        state.update(state="failed", error=type(error).__name__ + ": " + str(error)); raise
    finally:
        write_json(output / "state.json", state)


if __name__ == "__main__":
    raise SystemExit(main())
