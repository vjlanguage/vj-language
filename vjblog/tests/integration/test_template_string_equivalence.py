"""Compare HTTP outputs and database effects from two checked VJBlog programs."""

import os
import json
from pathlib import Path
import shutil
import socket
import sqlite3
import subprocess
import sys
import tempfile
import time
from uuid import UUID
from urllib.error import HTTPError, URLError
from urllib.request import HTTPRedirectHandler, ProxyHandler, Request, build_opener

from test_public_discovery_http import seed


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


def free_port():
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        return listener.getsockname()[1]


def capture(runtime, program, root, fixture, log):
    database = root / "data" / "vjblog.db"
    shutil.copy2(fixture, database)
    for suffix in ("-wal", "-shm"):
        Path(str(database) + suffix).unlink(missing_ok=True)
    port = free_port()
    env = dict(os.environ, VJ_ENV_FILE="/dev/null", VJ_ENV="development",
               VJBLOG_ROOT=str(root), VJBLOG_HOST="127.0.0.1", VJBLOG_PORT=str(port),
               VJBLOG_PUBLIC_ORIGIN="https://discovery.example.test",
               VJBLOG_ADMIN_USERNAME="admin", VJBLOG_ADMIN_PASSWORD="admin",
               VJBLOG_ADMIN_PASSWORD_HASH="")
    requests = {
        "/health": 200,
        "/api/posts?limit=100": 200,
        "/api/posts/%E5%85%AC%E5%BC%80%2Burl?body_page=2": 200,
        "/api/search?q=Escaped": 200,
        "/api/feed": 200,
        "/api/archive": 200,
        "/api/archive/2026/11": 200,
        "/api/categories/general": 200,
        "/api/tags/foundation": 200,
        "/rss.xml": 200,
        "/feed.xml": 200,
        "/sitemap.xml": 200,
        "/robots.txt": 200,
        "/posts/%E5%85%AC%E5%BC%80%2Burl?body_page=2": 200,
        "/pages/docs%20%26%20notes": 200,
        "/archive/2026/11": 200,
        "/categories/general": 200,
        "/tags/foundation": 200,
        "/search?q=Escaped": 200,
        "/old-story?ref=one%20two": 301,
        "/posts/not-found": 404,
    }
    opener = build_opener(ProxyHandler({}), NoRedirect())

    def request(path, token=None, data=None, method=None):
        headers = {"Authorization": f"Bearer {token}"} if token else {}
        if data is not None:
            headers["Content-Type"] = "application/json"
            data = json.dumps(data).encode()
        try:
            response = opener.open(Request(f"http://127.0.0.1:{port}{path}", data, headers, method=method), timeout=10)
        except HTTPError as error:
            response = error
        with response:
            return response.code, response.headers.get("content-type", ""), response.headers.get("location", ""), response.read()

    def browser_login(origin):
        data = json.dumps({"username": "admin", "password": "admin"}).encode()
        headers = {"Content-Type": "application/json", "X-VJBlog-Auth": "browser",
                   "Origin": origin, "Sec-Fetch-Site": "same-origin"}
        try:
            response = opener.open(Request(f"http://127.0.0.1:{port}/api/auth/login", data, headers), timeout=10)
        except HTTPError as error:
            response = error
        with response:
            body = json.loads(response.read())
            cookie = response.headers.get("set-cookie", "")
            if response.code == 200:
                assert body.get("access_token") and "refresh_token" not in body
                body["access_token"] = "<access token>"
                name_value, separator, attributes = cookie.partition(";")
                assert separator and name_value.startswith("vjblog_refresh=") and len(name_value) > len("vjblog_refresh=")
                cookie = "vjblog_refresh=<refresh token>;" + attributes
                assert "; Path=/api/auth; HttpOnly; Secure; SameSite=Strict; Max-Age=" in cookie
            return response.code, response.headers.get("content-type", ""), cookie, body

    with log.open("wb") as output:
        server = subprocess.Popen([str(runtime), "run", str(program)], env=env, stdout=output, stderr=subprocess.STDOUT)
        try:
            deadline = time.monotonic() + 20
            while True:
                try:
                    if request("/health")[0] == 200:
                        break
                except (URLError, ConnectionError, OSError):
                    pass
                if server.poll() is not None or time.monotonic() >= deadline:
                    raise AssertionError(f"server did not become ready: {log.read_text(errors='replace')}")
                time.sleep(0.05)
            captured = {}
            for path, expected in requests.items():
                result = request(path)
                assert result[0] == expected, (path, expected, result[0], result[3], log.read_text(errors="replace"))
                captured[path] = result
            assert captured["/old-story?ref=one%20two"][2].endswith("?ref=one%20two")
            assert b'canonical' in captured["/posts/%E5%85%AC%E5%BC%80%2Burl?body_page=2"][3]
            login = request("/api/auth/login", data={"username": "admin", "password": "admin"})
            assert login[0] == 200, (login, log.read_text(errors="replace"))
            token = json.loads(login[3])["access_token"]
            browser = browser_login(f"http://127.0.0.1:{port}")
            assert browser[0] == 200, (browser, log.read_text(errors="replace"))
            captured["browser login"] = browser
            cross_origin = browser_login("https://other.example.test")
            assert cross_origin[0] == 403 and not cross_origin[2], (cross_origin, log.read_text(errors="replace"))
            captured["cross-origin browser login"] = cross_origin
            admin = "/api/v1/admin/"
            working_copy = "working-copies/posts/new"
            draft = {"title": "Draft & notes", "body_source": "# Verify"}
            version = "0"
            operations = [
                ("GET", "posts?status=published&page_size=20", None, 200),
                ("GET", "pages?page_size=20", None, 200),
                ("GET", "categories?page_size=20", None, 200),
                ("GET", "tags?page_size=20", None, 200),
                ("GET", "comments?page_size=20", None, 200),
                ("GET", "media?reference=referenced", None, 200),
                ("PATCH", working_copy, {"version": "0", "content": draft}, 200),
                ("PATCH", working_copy, {"version": "0", "content": draft}, 409),
                ("PATCH", working_copy, {"content": draft}, 200),
                ("GET", working_copy, None, 200),
                ("GET", "preferences/posts", None, 200),
                ("PATCH", "preferences/posts/columns", {"hidden_columns": "Status,Updated"}, 200),
                ("GET", "preferences/posts/columns", None, 200),
                ("POST", "templates", {"name": "Release checklist", "body_source": "# Verify"}, 201),
                ("GET", "templates?q=checklist&page_size=1", None, 200),
                ("POST", "posts", {"title": "Template fixture", "slug": "template-fixture", "status": "draft"}, 201),
            ]
            for method, path, data, expected in operations:
                if path == working_copy and method == "PATCH" and "version" not in data:
                    data = {**data, "version": version}
                result = request(admin + path, token, data, method)
                assert result[0] == expected, (method, path, result, log.read_text(errors="replace"))
                if method == "POST" and path == "posts":
                    body = json.loads(result[3])
                    assert body["post"]["updated_at"]
                    body["post"]["updated_at"] = "<creation time>"
                    result = (*result[:3], body)
                if path == working_copy and expected == 200:
                    body = json.loads(result[3])
                    assert body["draft"]["content"] == draft
                    assert body["draft"]["updated_at"]
                    saved_version = body["draft"]["version"]
                    assert UUID(saved_version).version == 4
                    if method == "PATCH":
                        assert saved_version != version
                        version = saved_version
                    else:
                        assert saved_version == version
                    body["draft"]["version"] = "<generated version>"
                    body["draft"]["updated_at"] = "<save time>"
                    result = (*result[:3], body)
                captured[f"{method} {admin}{path} {expected} {len(captured)}"] = result
            with sqlite3.connect(database) as db:
                kind, key, content, persisted_version = db.execute(
                    "SELECT document_kind, document_key, content, version FROM working_copies"
                ).fetchone()
                assert (kind, key, json.loads(content), persisted_version) == ("posts", "new", draft, version)
                captured["admin database effects"] = (
                    db.execute("SELECT collection, page_size, hidden_columns FROM admin_list_preferences ORDER BY collection").fetchall(),
                    db.execute("SELECT name, body_source FROM markdown_templates ORDER BY name").fetchall(),
                    db.execute("SELECT title, slug, status FROM posts WHERE slug = 'template-fixture'").fetchall(),
                    (kind, key, content),
                )
            assert captured["admin database effects"][2] == [("Template fixture", "template-fixture", "draft")]
            return captured
        finally:
            if server.poll() is None:
                server.terminate()
            try:
                server.wait(timeout=8)
            except subprocess.TimeoutExpired:
                server.kill()
                server.wait()


def migrate_schema(runtime, program, root):
    env = dict(os.environ, VJ_ENV_FILE="/dev/null", VJ_ENV="development", VJBLOG_ROOT=str(root))
    database = root / "data" / "vjblog.db"
    for _ in range(2):
        subprocess.run([str(runtime), "run", str(program)], env=env, check=True)
    with sqlite3.connect(database) as db:
        schema = db.execute("SELECT type, name, tbl_name, sql FROM sqlite_schema ORDER BY type, name").fetchall()
    return database, schema


def compare_review_backfill(runtime, before, after, initial, root):
    fixture = root / "migration-fixture.db"
    shutil.copy2(initial, fixture)
    with sqlite3.connect(fixture) as db:
        db.execute("DELETE FROM post_review_history")
        db.execute("INSERT INTO post_reviews(post_id,post_version,state,actor,changed_at,return_note) "
                   "SELECT id,'fixture-version','returned','editor','2026-01-02 03:04:05','Needs revision' "
                   "FROM posts WHERE slug='hello-vjblog'")
    results = []
    for name, program in (("before", before), ("after", after)):
        target = root / f"backfill-{name}"
        (target / "data").mkdir(parents=True)
        database = target / "data/vjblog.db"
        shutil.copy2(fixture, database)
        env = dict(os.environ, VJ_ENV_FILE="/dev/null", VJ_ENV="development", VJBLOG_ROOT=str(target))
        subprocess.run([str(runtime), "run", str(program)], env=env, check=True)
        with sqlite3.connect(database) as db:
            results.append(db.execute(
                "SELECT p.slug,h.post_version,h.state,h.actor,h.changed_at,h.return_note "
                "FROM post_review_history h JOIN posts p ON p.id=h.post_id ORDER BY h.id"
            ).fetchall())
    expected = [("hello-vjblog", "fixture-version", "returned", "editor", "2026-01-02 03:04:05", "Needs revision")]
    assert results == [expected, expected], results
    print("Matched legacy review-history backfill for both migrations.")


def main():
    if len(sys.argv) != 6:
        raise SystemExit("usage: test_template_string_equivalence.py VJ BEFORE AFTER MIGRATE_BEFORE MIGRATE_AFTER")
    runtime, before, after, migrate_before, migrate_after = (Path(value).resolve() for value in sys.argv[1:])
    with tempfile.TemporaryDirectory(prefix="vjblog-template-equivalence-") as directory:
        root = Path(directory)
        before_database, before_schema = migrate_schema(runtime, migrate_before, root / "baseline-migration")
        database, after_schema = migrate_schema(runtime, migrate_after, root)
        assert before_schema == after_schema, (
            sorted(set(before_schema) - set(after_schema)),
            sorted(set(after_schema) - set(before_schema)),
        )
        print(f"Matched {len(after_schema)} SQLite schema definitions after two migrations per program.")
        compare_review_backfill(runtime, migrate_before, migrate_after, before_database, root)
        seed(database)
        with sqlite3.connect(database) as db:
            db.execute("UPDATE posts SET body_html = body_html || ? WHERE slug = ?",
                       ('<hr data-page-break="true"><p>Second segment</p>', "公开+url"))
            db.execute("INSERT INTO permalink_redirects(path,kind,content_id) SELECT '/old-story','post',id FROM posts WHERE slug=?", ("公开+url",))
        fixture = root / "fixture.db"
        shutil.copy2(database, fixture)
        dist = root / "client" / "dist"
        dist.mkdir(parents=True)
        (dist / "index.html").write_text('<!doctype html><html><head><title>VJ Blog</title><meta name="description" content="Articles and technical notes from VJ Blog."></head><body>fixture</body></html>')
        original = capture(runtime, before, root, fixture, root / "before.log")
        modified = capture(runtime, after, root, fixture, root / "after.log")
        for path in original:
            assert original[path] == modified[path], (path, original[path], modified[path])
        print(f"Matched {len(original) - 1} HTTP responses and admin database effects (write times and working copy UUIDs normalized).")


if __name__ == "__main__":
    main()
