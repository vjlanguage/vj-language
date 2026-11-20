"""Verify native plugin administration against an isolated storage queue."""

from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import socket
import sqlite3
import subprocess
from tempfile import TemporaryDirectory
from time import monotonic, sleep
from urllib.error import HTTPError
from urllib.request import ProxyHandler, Request, build_opener

REPO = Path(__file__).resolve().parents[3]
PLUGINS = "/api/v1/admin/plugins"
TEST_CREDENTIALS = {
    "VJBLOG_OSS_ACCESS_KEY_ID": "plugin-test-access-key",
    "VJBLOG_OSS_ACCESS_KEY_SECRET": "plugin-test-secret",
}


def wait_for(observe, timeout=8):
    deadline = monotonic() + timeout
    while monotonic() < deadline:
        result = observe()
        if result:
            return result
        sleep(0.025)
    raise AssertionError("Timed out waiting for the native service")


def run_fixture(runtime, api, migration, root):
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        port = listener.getsockname()[1]

    environment = {
        **os.environ,
        "VJ_ENV": "development",
        "VJBLOG_ROOT": str(root),
        "VJBLOG_HOST": "127.0.0.1",
        "VJBLOG_PORT": str(port),
        "VJBLOG_ADMIN_USERNAME": "admin",
        "VJBLOG_ADMIN_PASSWORD": "admin",
        "VJBLOG_ADMIN_PASSWORD_HASH": "",
        "VJBLOG_OSS_REGION": "oss-cn-hangzhou",
        "VJBLOG_OSS_ENDPOINT": "https://oss-cn-hangzhou.aliyuncs.com",
        "VJBLOG_OSS_BUCKET": "vjblog-test",
        "VJBLOG_OSS_PREFIX": "plugin-test",
        **TEST_CREDENTIALS,
    }
    opener = build_opener(ProxyHandler({}))

    def request(path, method="GET", body=None, token=None):
        headers = {"Authorization": f"Bearer {token}"} if token else {}
        data = None
        if body is not None:
            headers["Content-Type"] = "application/json"
            data = json.dumps(body).encode("utf-8")
        call = Request(f"http://127.0.0.1:{port}{path}", data, headers, method=method)
        try:
            response = opener.open(call, timeout=24)
        except HTTPError as error:
            response = error
        with response:
            content = response.read().decode("utf-8")
            assert all(value not in content for value in TEST_CREDENTIALS.values())
            return response.code, json.loads(content)

    def health_ready():
        try:
            return request("/health")[0] == 200
        except OSError:
            return False

    def login(username):
        status, result = request(
            "/api/auth/login", "POST", {"username": username, "password": "admin"}
        )
        assert status == 200
        return result["access_token"]

    def acknowledge_probe(ready):
        request_file = ready.with_suffix(".json")
        assert json.loads(request_file.read_text())["operation"] == "probe"
        ready.unlink()
        request_file.unlink()
        ready.with_suffix(".ok").touch()

    subprocess.run([runtime, "run", migration], env=environment, check=True)
    queue = root / ".oss-media-requests"
    queue.mkdir()
    database = root / "data/vjblog.db"
    with sqlite3.connect(database) as connection:
        connection.execute(
            "INSERT INTO users(username,password_hash,role) "
            "SELECT 'editor',password_hash,'editor' FROM users WHERE username='admin'"
        )
        connection.execute(
            "INSERT INTO users(username,password_hash,role) "
            "SELECT 'writer',password_hash,'author' FROM users WHERE username='admin'"
        )
        connection.execute(
            "INSERT INTO users(username,password_hash,role) "
            "SELECT 'second-writer',password_hash,'author' FROM users WHERE username='admin'"
        )

    server = subprocess.Popen([runtime, "run", api], env=environment)
    try:
        wait_for(health_ready)
        assert request(PLUGINS)[0] == 401
        admin = login("admin")
        editor = login("editor")
        author = login("writer")
        second_author = login("second-writer")
        copies = "/api/v1/admin/working-copies"
        copy_input = {"version": "0", "content": {"title": "Unsaved draft"}}
        status, saved_copy = request(copies + "/posts/new", "PATCH", copy_input, author)
        assert status == 200
        assert request(copies + "/posts/new", token=author)[1]["draft"] == saved_copy["draft"]
        assert request(copies + "/posts/new", token=editor)[1]["draft"] is None
        assert request(copies + "/posts/new", token=second_author)[1]["draft"] is None
        assert request(copies + "/pages/new", "PATCH", copy_input, author)[0] == 403
        status, draft = request("/api/v1/admin/posts", "POST", {"title": "Writer draft", "slug": "writer-draft"}, author)
        assert status == 201
        draft_id = draft["post"]["id"]
        draft_url = f"/api/v1/admin/posts/{draft_id}"
        version = {"expected_updated_at": draft["post"]["updated_at"]}
        posts_url = "/api/v1/admin/posts?q=writer-draft&status_counts=1"
        assert request(posts_url, token=author)[1]["status_counts"] == {"draft": "1"}
        assert request(posts_url, token=second_author)[1]["total_items"] == "0"
        assert request(draft_url, token=second_author)[0] == 404
        assert request(draft_url, "PATCH", {
            **version, "title": "Other writer edit", "slug": "writer-draft", "status": "draft",
        }, second_author)[0] == 404
        assert request(f"{copies}/posts/{draft_id}", "PATCH", copy_input, second_author)[0] == 404
        assert request(draft_url + "/trash", "POST", version, second_author)[0] == 404
        assert request(draft_url + "/review", "PATCH", {**version, "action": "submit"}, second_author)[0] == 409
        assert request(draft_url + "/quick-edit", "PATCH", {**version, "status": "published"}, author)[0] == 403
        assert request(draft_url + "/review/publish", "POST", version, author)[0] == 403
        assert request("/api/v1/admin/posts/batch-status", "PATCH", {
            "status": "published", "items": [{"id": draft_id, **version}],
        }, author)[0] == 403
        assert request(draft_url, "DELETE", version, author)[0] == 403
        status, trashed = request(draft_url + "/trash", "POST", version, author)
        assert status == 200 and trashed["post"]["status"] == "trash"
        status, draft = request(draft_url + "/recover", "POST", {
            "expected_updated_at": trashed["post"]["updated_at"],
        }, author)
        assert status == 200 and draft["post"]["status"] == "draft"
        status, copy = request(f"{copies}/posts/{draft_id}", "PATCH", copy_input, author)
        assert status == 200
        update = {**copy_input, "version": copy["draft"]["version"]}
        assert request(f"{copies}/posts/{draft_id}", "PATCH", update, author)[0] == 200
        status, _ = request(f"/api/v1/admin/posts/{draft_id}/review", "PATCH", {
            "action": "submit", "expected_updated_at": draft["post"]["updated_at"],
        }, author)
        assert status == 200
        assert request(draft_url + "/trash", "POST", {
            "expected_updated_at": draft["post"]["updated_at"],
        }, author)[0] == 404
        current = request(f"{copies}/posts/{draft_id}", token=author)[1]["draft"]
        assert request(f"{copies}/posts/{draft_id}", "PATCH", {**update, "version": current["version"]}, author)[0] == 409
        assert request(draft_url + "/review", "PATCH", {
            "action": "return", "expected_updated_at": draft["post"]["updated_at"], "return_note": "Add a source.",
        }, editor)[0] == 200
        history_url = draft_url + "/review/history?page_size=1"
        history = request(history_url, token=author)[1]
        assert history["total_items"] == "2" and history["items"][0]["return_note"] == "Add a source."
        revisions = draft_url + "/revisions"
        status, revision_page = request(revisions + "?page=1", token=author)
        assert status == 200 and revision_page["total_items"] == "1"
        revision_url = f"{revisions}/{revision_page['items'][0]['id']}"
        assert request(revision_url, token=author)[0] == 200
        status, restored = request(revision_url + "/restore", "POST", {
            "expected_updated_at": draft["post"]["updated_at"],
        }, author)
        assert status == 200 and restored["post"]["status"] == "draft"
        with sqlite3.connect(database) as connection:
            connection.execute("UPDATE posts SET author_id = (SELECT id FROM users WHERE username = 'editor') WHERE id = ?", (draft_id,))
        history = request(history_url, token=author)[1]
        assert history["total_items"] == "0" and history["items"] == []
        assert request(revisions + "?page=1", token=author)[0] == 404
        assert request(revision_url, token=author)[0] == 404
        for collection, name in (("categories", "General"), ("tags", "foundation")):
            path = f"/api/v1/admin/{collection}"
            status, terms = request(path, token=author)
            assert status == 200 and terms["items"][0]["name"] == name
            assert request(path + "?ids=" + terms["items"][0]["id"], token=author)[1]["items"] == terms["items"]
            assert request(path, "POST", {"name": "Writer term"}, author)[0] == 403
        image = bytes.fromhex(
            "89504e470d0a1a0a0000000d49484452000000010000000108060000001f15c489"
            "0000000a49444154789c63000100000500010d0a2db40000000049454e44ae426082"
        )
        media = "/api/v1/admin/media"
        for filename, mime, payload, expected in (
            ("writer.png", "image/png", image, 201),
            ("writer.txt", "text/plain", b"Text file", 403),
        ):
            multipart = (
                f'--fixture\r\nContent-Disposition: form-data; name="file"; filename="{filename}"\r\n'
                f"Content-Type: {mime}\r\n\r\n"
            ).encode() + payload + b"\r\n--fixture--\r\n"
            upload = Request(f"http://127.0.0.1:{port}{media}", multipart, {
                "Authorization": f"Bearer {author}", "Content-Type": "multipart/form-data; boundary=fixture",
            }, method="POST")
            try:
                result = opener.open(upload, timeout=5)
            except HTTPError as error:
                result = error
            with result:
                assert result.code == expected
                if expected == 201:
                    uploaded, = json.load(result)["media"]
                    assert uploaded["storage_path"].startswith("/media/uploads/")
                    assert request(f"{media}/{uploaded['id']}/preview", token=author)[1]["media"] == uploaded
                    assert request(f"{media}/{uploaded['id']}", "DELETE", token=author)[0] == 403
        with sqlite3.connect(database) as connection:
            attachment_id = connection.execute(
                "INSERT INTO media(storage_path, original_name, mime_type) "
                "VALUES('/media/uploads/writer-attachment.txt','writer-attachment.txt','text/plain') RETURNING id"
            ).fetchone()[0]
        assert request(media + "?references=1", token=author)[1]["total_items"] == "1"
        assert request(media + "?mime=text", token=author)[1]["total_items"] == "0"
        assert request(f"{media}/{attachment_id}/preview", token=author)[0] == 404
        author_session = request("/api/auth/login", "POST", {"username": "writer", "password": "admin"})[1]
        with sqlite3.connect(database) as connection:
            writer_id = connection.execute("SELECT id FROM users WHERE username='writer'").fetchone()[0]
        role_url = f"/api/v1/admin/users/{writer_id}/role"
        change = {"role": "editor", "expected_role": "author"}
        assert request(role_url, "PATCH", change, editor)[0] == 403
        assert request(role_url, "PATCH", change, admin)[0] == 200
        assert request(role_url, "PATCH", change, admin)[0] == 409
        assert request("/api/auth/session", token=author_session["access_token"])[0] == 403
        assert request("/api/auth/refresh", "POST", {"refresh_token": author_session["refresh_token"]})[0] == 401
        assert request("/api/auth/session", token=login("writer"))[1]["user"]["role"] == "editor"
        assert request(PLUGINS, token=editor)[0] == 403
        assert request(PLUGINS, "PATCH", {}, editor)[0] == 403
        assert request(PLUGINS + "/oss/test", "POST", {}, editor)[0] == 403
        local = {"oss_enabled": False, "default_media_storage": "local"}
        oss = {"oss_enabled": True, "default_media_storage": "oss"}
        assert request(PLUGINS, token=admin)[1]["default_media_storage"] == "local"
        assert request(PLUGINS, "PATCH", {**local, "local_enabled": False}, admin)[0] == 409
        assert request(PLUGINS, "PATCH", {**local, "oss_upload_prefix": "../old"}, admin)[0] == 400

        def pending_probe():
            return next(queue.glob("*.ready"), None)

        with ThreadPoolExecutor(max_workers=1) as pool:
            candidate = pool.submit(request, PLUGINS, "PATCH", oss, admin)
            ready = wait_for(pending_probe)
            saved = request(PLUGINS, "PATCH", {**local, "oss_upload_prefix": "images"}, admin)
            assert saved[0] == 200 and saved[1]["items"][1]["configuration"]["upload_folder"] == "images"
            acknowledge_probe(ready)
            status, conflict = candidate.result()
            assert status == 409 and conflict["error"] == "plugin_settings_changed"

            candidate = pool.submit(request, PLUGINS, "PATCH", {**oss, "local_enabled": False}, admin)
            acknowledge_probe(wait_for(pending_probe))
            status, result = candidate.result()
            assert status == 200 and result["default_media_storage"] == "oss"
            assert result["items"][1]["configuration"]["upload_folder"] == "images"

            candidate = pool.submit(request, PLUGINS + "/oss/test", "POST", {}, admin)
            acknowledge_probe(wait_for(pending_probe))
            assert candidate.result() == (200, {"ok": True})

        with sqlite3.connect(database) as connection:
            assert connection.execute(
                "SELECT local_enabled,oss_enabled,default_provider,oss_upload_prefix FROM media_plugin_settings"
            ).fetchone() == (0, 1, "oss", "images")

        saved = request(PLUGINS, "PATCH", {**local, "local_enabled": True}, admin)
        assert saved[0] == 200 and saved[1]["default_media_storage"] == "local"
        assert saved[1]["items"][1]["configuration"]["upload_folder"] == "images"
    finally:
        server.terminate()
        server.wait(timeout=8)


if __name__ == "__main__":
    artifact_root = Path(subprocess.check_output(
        ["bash", str(REPO / "scripts/lib/artifacts/resolve_root.sh")], text=True
    ).strip())
    build_path = REPO / "vjblog/.vjbuild"
    api_artifact = Path(os.environ.get("VJBLOG_API_BINARY", build_path / "api")).resolve()
    migration_artifact = Path(os.environ.get("VJBLOG_MIGRATE_BINARY", api_artifact.parent / "migrate")).resolve()
    with TemporaryDirectory(prefix="vjblog-plugin-control-") as directory:
        run_fixture(artifact_root / "bin/vj", api_artifact, migration_artifact, Path(directory))
    print("Verified plugin access, probe, concurrent update handling, and saved provider and folder.")
