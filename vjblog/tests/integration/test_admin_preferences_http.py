"""Verify durable per-account settings for admin lists."""

from contextlib import contextmanager
import json
import os
from pathlib import Path
import socket
import sqlite3
import subprocess
from tempfile import TemporaryDirectory
from urllib.error import HTTPError
from urllib.request import ProxyHandler, Request, build_opener

from test_media_plugin_control_http import wait_for

REPO = Path(__file__).resolve().parents[3]
PREFERENCES = "/api/v1/admin/preferences/"
SCREENS = ("posts", "pages", "categories", "tags", "media")


def verify(runtime, api, migration, root):
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        port = listener.getsockname()[1]
    environment = {
        **os.environ,
        "VJ_ENV": "development",
        "VJ_ENV_FILE": os.devnull,
        "VJBLOG_ROOT": str(root),
        "VJBLOG_HOST": "127.0.0.1",
        "VJBLOG_PORT": str(port),
        "VJBLOG_ADMIN_USERNAME": "admin",
        "VJBLOG_ADMIN_PASSWORD": "admin",
        "VJBLOG_ADMIN_PASSWORD_HASH": "",
    }
    opener = build_opener(ProxyHandler({}))

    def request(path, token=None, data=None, method="GET"):
        headers = {"Authorization": f"Bearer {token}"} if token else {}
        if data is not None:
            headers["Content-Type"] = "application/json"
            data = json.dumps(data).encode()
        call = Request(f"http://127.0.0.1:{port}{path}", data, headers, method=method)
        try:
            with opener.open(call, timeout=5) as response:
                if path.startswith(PREFERENCES):
                    assert "no-store" in response.headers["Cache-Control"].split(", ")
                return response.status, json.load(response)
        except HTTPError as error:
            return error.code, json.load(error)

    def ready():
        try:
            return request("/health")[0] == 200
        except OSError:
            return False

    @contextmanager
    def serving():
        server = subprocess.Popen([runtime, "run", api], env=environment)
        try:
            wait_for(ready)
            yield
        finally:
            server.terminate()
            server.wait(timeout=8)

    def login(username):
        status, body = request("/api/auth/login", data={"username": username, "password": "admin"}, method="POST")
        assert status == 200, body
        return body["access_token"]

    def size(screen, token):
        status, body = request(PREFERENCES + screen, token)
        assert status == 200, body
        return body["page_size"]

    def save(screen, token, value):
        return request(PREFERENCES + screen, token, {"page_size": value}, "PATCH")

    subprocess.run([runtime, "run", migration], env=environment, check=True)
    with sqlite3.connect(root / "data/vjblog.db") as database:
        database.execute(
            "INSERT INTO users(username,password_hash,role) "
            "SELECT 'second-editor',password_hash,'editor' FROM users WHERE username='admin'"
        )

    with serving():
        admin, editor = login("admin"), login("second-editor")
        assert request(PREFERENCES + "posts")[0] == 401
        assert save("posts", None, "50")[0] == 401
        assert request(PREFERENCES + "unknown", admin)[0] == 404
        assert all(size(screen, admin) == "20" for screen in SCREENS)
        assert save("posts", admin, "100") == (200, {"page_size": "100"})
        assert save("posts", admin, "50") == (200, {"page_size": "50"})
        assert save("media", admin, "100") == (200, {"page_size": "100"})
        assert size("posts", editor) == "20"
        assert size("media", editor) == "20"
        assert save("posts", editor, "100") == (200, {"page_size": "100"})
        for invalid in (50, "25", "", None):
            status, body = save("posts", admin, invalid)
            assert status == 400 and body["error"] == "invalid_page_size", body

    with serving():
        admin, editor = login("admin"), login("second-editor")
        assert size("posts", admin) == "50"
        assert size("posts", editor) == "100"
        assert size("media", admin) == "100"
        assert size("media", editor) == "20"
        assert size("pages", admin) == "20"


if __name__ == "__main__":
    artifact_root = Path(subprocess.check_output(
        ["bash", str(REPO / "scripts/lib/artifacts/resolve_root.sh")], text=True
    ).strip())
    api = Path(os.environ.get("VJBLOG_API_BINARY", REPO / "vjblog/.vjbuild/api")).resolve()
    migration = Path(os.environ.get("VJBLOG_MIGRATE_BINARY", api.parent / "migrate")).resolve()
    with TemporaryDirectory(prefix="vjblog-admin-preferences-") as directory:
        verify(artifact_root / "bin/vj", api, migration, Path(directory))
    print("Verified list preferences across accounts, collections, and API restarts.")
