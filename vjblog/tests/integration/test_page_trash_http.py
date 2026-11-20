"""Verify page Trash and recovery on an isolated API process."""

import json
import os
from pathlib import Path
import socket
import subprocess
from tempfile import TemporaryDirectory
from urllib.error import HTTPError
from urllib.request import ProxyHandler, Request, build_opener

from test_media_plugin_control_http import wait_for

REPO = Path(__file__).resolve().parents[3]
ADMIN = "/api/v1/admin/"


def run_fixture(runtime, api, migration, root):
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        port = listener.getsockname()[1]
    environment = {
        **os.environ, "VJ_ENV": "development", "VJ_ENV_FILE": os.devnull,
        "VJBLOG_ROOT": str(root), "VJBLOG_HOST": "127.0.0.1", "VJBLOG_PORT": str(port),
        "VJBLOG_ADMIN_USERNAME": "admin", "VJBLOG_ADMIN_PASSWORD": "admin", "VJBLOG_ADMIN_PASSWORD_HASH": "",
    }
    opener = build_opener(ProxyHandler({}))

    def request(path, token=None, data=None, method=None):
        headers = {"Authorization": f"Bearer {token}"} if token else {}
        if data is not None:
            headers["Content-Type"] = "application/json"
            data = json.dumps(data).encode()
        with opener.open(Request(f"http://127.0.0.1:{port}{path}", data, headers, method=method), timeout=5) as response:
            return json.load(response)

    def health_ready():
        try:
            request("/health")
        except OSError:
            return False
        return True

    subprocess.run([runtime, "run", migration], env=environment, check=True)
    server = subprocess.Popen([runtime, "run", api], env=environment)
    try:
        wait_for(health_ready)
        token = request("/api/auth/login", data={"username": "admin", "password": "admin"})["access_token"]
        created = request(ADMIN + "pages", token, {
            "title": "Trash fixture", "slug": "trash-fixture", "body_source": "Page content",
            "status": "published", "show_in_nav": "1", "nav_label": "Trash test",
        })["page"]
        endpoint = f"{ADMIN}pages/{created['id']}"
        public = "/api/pages/trash-fixture"
        assert "Page content" in request(public)["page"]["body_html"]
        assert any(row["slug"] == "trash-fixture" for row in request("/api/navigation")["items"])
        request(endpoint + "/trash", token, {"expected_updated_at": created["updated_at"]})
        assert all(row["id"] != created["id"] for row in request(ADMIN + "pages?page=1", token)["items"])
        trashed, = request(ADMIN + "pages?status=trash", token)["items"]
        assert trashed["status"] == "trash"
        assert all(row["slug"] != "trash-fixture" for row in request("/api/navigation")["items"])
        for path, expected in ((public, 404), (endpoint, 409)):
            try:
                request(path, token)
            except HTTPError as error:
                assert error.code == expected
            else:
                raise AssertionError("Trashed page remained accessible")
        try:
            request(endpoint + "/quick-edit", token, {
                "mode": "status", "status": "published", "expected_updated_at": trashed["updated_at"],
            }, method="PATCH")
        except HTTPError as error:
            assert error.code == 409
        else:
            raise AssertionError("Quick Edit published a trashed page")
        request(endpoint + "/recover", token, {"expected_updated_at": trashed["updated_at"]})
        restored = request(public)["page"]
        assert restored["nav_label"] == "Trash test" and "Page content" in restored["body_html"]
        assert any(row["slug"] == "trash-fixture" for row in request("/api/navigation")["items"])
        assert request(ADMIN + "pages?status=trash", token)["total_items"] == "0"
        second = request(ADMIN + "pages", token, {
            "title": "Second trash fixture", "slug": "second-trash-fixture",
        })["page"]
        batch = ADMIN + "pages/batch-trash"
        moved = request(batch, token, {"operation": "trash", "items": [
            {"id": created["id"], "expected_updated_at": created["updated_at"]},
            {"id": second["id"], "expected_updated_at": second["updated_at"]},
        ]})["results"]
        assert [item["id"] for item in moved] == [created["id"], second["id"]]
        assert moved[0]["outcome"] == "The page or its Trash state changed." and moved[1]["outcome"] == ""
        trashed, = request(ADMIN + "pages?status=trash", token)["items"]
        assert trashed["id"] == second["id"]
        recovered = request(batch, token, {"operation": "recover", "items": [
            {"id": second["id"], "expected_updated_at": trashed["updated_at"]},
        ]})["results"]
        assert recovered == [{"id": second["id"], "outcome": ""}]
        second_endpoint = f"{ADMIN}pages/{second['id']}"
        current = request(second_endpoint, token)["page"]
        assert current["status"] == "draft"
        try:
            request(second_endpoint, token, {"expected_updated_at": current["updated_at"]}, method="DELETE")
        except HTTPError as error:
            assert error.code == 409
        else:
            raise AssertionError("Permanently deleted a page outside Trash")
        request(second_endpoint + "/trash", token, {"expected_updated_at": current["updated_at"]})
        latest, = request(ADMIN + "pages?status=trash", token)["items"]
        try:
            request(second_endpoint, token, {"expected_updated_at": trashed["updated_at"]}, method="DELETE")
        except HTTPError as error:
            assert error.code == 409
        else:
            raise AssertionError("A stale action deleted the page after it returned to Trash")
        assert request(second_endpoint, token, {"expected_updated_at": latest["updated_at"]}, method="DELETE")["ok"]
        assert request(ADMIN + "pages?status=trash", token)["total_items"] == "0"
    finally:
        server.terminate()
        server.wait(timeout=8)


if __name__ == "__main__":
    artifact_root = Path(subprocess.check_output(
        ["bash", str(REPO / "scripts/lib/artifacts/resolve_root.sh")], text=True
    ).strip())
    api_artifact = Path(os.environ.get("VJBLOG_API_BINARY", REPO / "vjblog/.vjbuild/api")).resolve()
    migration_artifact = Path(os.environ.get("VJBLOG_MIGRATE_BINARY", api_artifact.parent / "migrate")).resolve()
    with TemporaryDirectory(prefix="vjblog-page-trash-") as directory:
        run_fixture(artifact_root / "bin/vj", api_artifact, migration_artifact, Path(directory))
    print("Verified page Trash, public visibility and recovery.")
