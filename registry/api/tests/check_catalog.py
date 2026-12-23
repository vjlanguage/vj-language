#!/usr/bin/env python3
"""Exercise the independent package catalog through its public HTTP routes."""

import argparse
import http.client
import json
import os
from pathlib import Path
import socket
import sqlite3
import subprocess
import tempfile
import time


ENTRY = Path(__file__).resolve().parents[1] / "server.vj"


def port_number():
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        return listener.getsockname()[1]


def request(port, path, expected):
    connection = http.client.HTTPConnection("127.0.0.1", port, timeout=10)
    try:
        connection.request("GET", path)
        reply = connection.getresponse()
        body = reply.read()
        assert reply.status == expected, (path, reply.status, body[:300])
        assert reply.getheader("content-type", "").startswith("application/json")
        return json.loads(body)
    finally:
        connection.close()


def wait_for_server(port, process):
    for _ in range(80):
        if process.poll() is not None:
            raise AssertionError(f"Registry exited with {process.returncode}")
        try:
            return request(port, "/api/health", 200)
        except (ConnectionError, TimeoutError, OSError):
            time.sleep(0.25)
    raise AssertionError("Registry did not start")


def seed(path):
    with sqlite3.connect(path) as connection:
        for number in range(51):
            name = f"fixture{number:02d}"
            connection.execute(
                "INSERT INTO registry_packages VALUES (?, ?, ?, ?, 'published')",
                (name, f"Fixture package {number}", "MIT", f"https://docs.example.test/{name}"),
            )
            connection.execute(
                "INSERT INTO registry_versions (package_name, version, required_vj, summary, license, documentation_url, status, published_at) VALUES (?, '1.2.3', 'v1.0.0-rc.3', '', 'MIT', '', 'published', '2026-01-01T00:00:00Z')",
                (name,),
            )
            connection.execute(
                "INSERT INTO registry_artifacts VALUES (?, '1.2.3', 'macos-aarch64', ?, 'admitted')",
                (name, f"fixture/{name}/1.2.3/macos-aarch64"),
            )
        connection.execute("INSERT INTO registry_packages VALUES ('draftOnly', '', 'MIT', '', 'draft')")
        connection.execute(
            "INSERT INTO registry_versions (package_name, version, required_vj, summary, license, documentation_url, status, published_at) VALUES ('draftOnly', '1.0.0', 'v1.0.0-rc.3', '', 'MIT', '', 'published', '2026-01-01T00:00:00Z')"
        )
        connection.execute(
            "INSERT INTO registry_artifacts VALUES ('draftOnly', '1.0.0', 'macos-aarch64', 'draft/key', 'admitted')"
        )
        connection.execute("INSERT INTO registry_packages VALUES ('unadmitted', '', 'MIT', '', 'published')")
        connection.execute(
            "INSERT INTO registry_versions (package_name, version, required_vj, summary, license, documentation_url, status, published_at) VALUES ('unadmitted', '1.0.0', 'v1.0.0-rc.3', '', 'MIT', '', 'published', '2026-01-01T00:00:00Z')"
        )
        connection.execute(
            "INSERT INTO registry_artifacts VALUES ('unadmitted', '1.0.0', 'macos-aarch64', 'pending/key', 'staged')"
        )


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--vj", required=True, type=Path)
    parser.add_argument("--entry", type=Path, default=ENTRY)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="vj-registry-catalog-") as temporary:
        root = Path(temporary)
        database = root / "catalog.sqlite"
        port = port_number()
        environment = dict(os.environ, VJ_REGISTRY_DB=str(database), VJ_REGISTRY_PORT=str(port))
        log = root / "server.log"
        with log.open("w+") as output:
            process = subprocess.Popen(
                [str(args.vj), "run", "--no-env", str(args.entry)],
                cwd=ENTRY.parents[2], env=environment, stdout=output, stderr=subprocess.STDOUT,
            )
            try:
                assert wait_for_server(port, process) == {"ok": True}
                assert request(port, "/api/v1/packages", 200) == {"items": [], "nextCursor": ""}
                seed(database)
                first = request(port, "/api/v1/packages", 200)
                assert len(first["items"]) == 50
                assert first["items"][0]["name"] == "fixture00"
                assert first["nextCursor"] == "fixture49"
                second = request(port, f"/api/v1/packages?cursor={first['nextCursor']}", 200)
                assert [item["name"] for item in second["items"]] == ["fixture50"]
                assert second["nextCursor"] == ""
                matched = request(port, "/api/v1/packages?query=fixture50", 200)
                assert [item["name"] for item in matched["items"]] == ["fixture50"]
                package = request(port, "/api/v1/packages/fixture00", 200)
                assert package["versions"] == ["1.2.3"]
                version = request(port, "/api/v1/packages/fixture00/versions/1.2.3", 200)
                assert version["targets"] == ["macos-aarch64"]
                assert version["requiredVj"] == "v1.0.0-rc.3"
                assert request(port, "/api/v1/packages/draftOnly", 404)["error"] == "not_found"
                assert request(port, "/api/v1/packages/unadmitted", 404)["error"] == "not_found"
                assert request(port, "/api/v1/packages/fixture00/versions/9.9.9", 404)["error"] == "not_found"
                assert request(port, "/api/v1/packages?query=" + "x" * 81, 400)["error"] == "invalid_query"
            finally:
                process.terminate()
                process.wait(timeout=10)
                output.flush()
                if process.returncode not in (0, -15):
                    print(log.read_text())
    print("Registry catalog HTTP fixture passed")


if __name__ == "__main__":
    main()
