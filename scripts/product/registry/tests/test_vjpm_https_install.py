#!/usr/bin/env python3
"""Exercise exact HTTPS registry installs and clean frozen graph replay."""

from __future__ import annotations

import argparse
from contextlib import contextmanager
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import io
import json
import os
from pathlib import Path
import platform
import shutil
import ssl
import subprocess
import sys
import tarfile
import tempfile
from threading import Thread

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "vjblog/tests/integration"))
from oss_http_fixture import fixture_certificate  # noqa: E402

TARGET = ("macos" if sys.platform == "darwin" else "linux") + "-" + (
    "aarch64" if platform.machine().lower() in {"arm64", "aarch64"} else "x86_64")


def package_archive(name: str, dependencies: dict[str, str] | None = None,
                    version: str = "1.0.0") -> bytes:
    manifest = {
        "manifestVersion": 1, "name": name, "version": version,
        "entry": "src/main.vj", "exports": {".": "src/main.vj"},
        "checked": {"interface": "interfaces/package.vjsi", "program": "programs/package.vjp"},
    }
    if dependencies:
        manifest["dependencies"] = dependencies
    files = {
        f"{name}/vj.json": json.dumps(manifest).encode(),
        f"{name}/interfaces/package.vjsi": b"fixture-interface",
        f"{name}/programs/package.vjp": b"fixture-program",
        f"{name}/licenses/LICENSE": b"fixture-license",
    }
    output = io.BytesIO()
    with tarfile.open(fileobj=output, mode="w:gz") as archive:
        for path, body in files.items():
            entry = tarfile.TarInfo(path)
            entry.size = len(body)
            archive.addfile(entry, io.BytesIO(body))
    return output.getvalue()


class Registry(ThreadingHTTPServer):
    def __init__(self, cert: Path, key: Path, release: str):
        super().__init__(("127.0.0.1", 0), Request)
        self.packages = {
            "fixturePackage": package_archive("fixturePackage", {"fixtureUtil": "1.0.0"}),
            "fixtureUtil": package_archive("fixtureUtil"),
        }
        self.required_vj = release
        self.target = TARGET
        self.redirect_origin = ""
        self.requests: list[str] = []
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.load_cert_chain(cert, key)
        self.socket = context.wrap_socket(self.socket, server_side=True)


class Request(BaseHTTPRequestHandler):
    def do_GET(self):  # noqa: N802
        self.server.requests.append(self.path)
        parts = self.path.split("/")
        if len(parts) == 7 and parts[1:4] == ["api", "v1", "packages"] and parts[5] == "versions":
            name, version = parts[4], parts[6]
            if name not in self.server.packages or version != "1.0.0":
                return self.reply(404)
            return self.reply(200, json.dumps({
                "name": name, "version": version, "summary": "fixture", "license": "MIT",
                "documentationUrl": "https://docs.example.test/", "requiredVj": self.server.required_vj,
                "targets": [self.server.target],
            }).encode())
        if len(parts) == 9 and parts[1:4] == ["api", "v1", "packages"] and parts[5] == "versions" and parts[7] == "artifacts":
            name, version, target = parts[4], parts[6], parts[8]
            if name not in self.server.packages or version != "1.0.0" or target != TARGET:
                return self.reply(404)
            self.send_response(307)
            self.send_header("Location", f"{self.server.redirect_origin}/download/{name}")
            self.end_headers()
            return
        if len(parts) == 3 and parts[1] == "download" and parts[2] in self.server.packages:
            return self.reply(200, self.server.packages[parts[2]], "application/gzip")
        return self.reply(404)

    def reply(self, status: int, body: bytes = b"", kind: str = "application/json"):
        self.send_response(status)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *_args):
        pass


@contextmanager
def server(root: Path, release: str):
    cert, key = fixture_certificate(root)
    running = Registry(cert, key, release)
    origin = f"https://127.0.0.1:{running.server_port}"
    running.redirect_origin = origin
    thread = Thread(target=running.serve_forever, daemon=True)
    thread.start()
    try:
        yield running, origin, cert
    finally:
        running.shutdown()
        running.server_close()
        thread.join(timeout=5)


def install(vjpm: Path, root: Path, origin: str, cert: Path, frozen: bool = False,
            expected: int = 0) -> str:
    env = {**os.environ, "VJPM_REGISTRY": origin, "VJPM_ARTIFACT_ORIGIN": origin,
           "SSL_CERT_FILE": str(cert)}
    result = subprocess.run([str(vjpm), "install", *(["--frozen"] if frozen else [])],
                            cwd=root, env=env, text=True, capture_output=True, timeout=45)
    assert result.returncode == expected, (result.stdout, result.stderr)
    return result.stderr


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("vjpm", type=Path)
    args = parser.parse_args()
    vjpm = args.vjpm.resolve(strict=True)
    release = subprocess.check_output([str(vjpm), "--version"], text=True).strip().split()[1]
    with tempfile.TemporaryDirectory(prefix="vjpm-https-") as temporary:
        root = Path(temporary)
        project = root / "project"
        project.mkdir()
        (project / "vj.json").write_text(json.dumps({
            "manifestVersion": 1, "name": "consumer", "version": "1.0.0",
            "entry": "src/main.vj", "exports": {".": "src/main.vj"},
            "dependencies": {"fixturePackage": "1.0.0"},
        }))
        with server(root, release) as (registry, origin, cert):
            install(vjpm, project, origin, cert)
            lock = (project / "vj.lock").read_text()
            assert lock.count("[[package]]") == 2, lock
            assert f"{origin}/api/v1/packages/fixturePackage/versions/1.0.0/artifacts/{TARGET}" in lock
            assert f"{origin}/api/v1/packages/fixtureUtil/versions/1.0.0/artifacts/{TARGET}" in lock
            shutil.rmtree(project / "vj_packages")
            install(vjpm, project, origin, cert, frozen=True)
            assert (project / "vj.lock").read_text() == lock
            assert (project / "vj_packages/fixturePackage/programs/package.vjp").read_bytes() == b"fixture-program"
            assert (project / "vj_packages/fixtureUtil/interfaces/package.vjsi").read_bytes() == b"fixture-interface"
            registry.target = "linux-aarch64" if TARGET != "linux-aarch64" else "macos-aarch64"
            assert "no artifact for this target" in install(vjpm, project, origin, cert, frozen=True, expected=1)
            registry.target = TARGET
            registry.required_vj = "v9.9.9"
            assert "required VJ release differs" in install(vjpm, project, origin, cert, frozen=True, expected=1)
            registry.required_vj = release
            registry.redirect_origin = "https://untrusted.example.test"
            assert "outside the trusted origin" in install(vjpm, project, origin, cert, frozen=True, expected=1)
            registry.redirect_origin = origin
            registry.packages["fixtureUtil"] = package_archive("fixtureUtil", version="2.0.0")
            assert "not an admitted source-free" in install(vjpm, project, origin, cert, frozen=True, expected=1)
            assert (project / "vj.lock").read_text() == lock
    print("vjpm HTTPS install: exact graph, clean frozen replay, target, release, redirect, archive passed")


if __name__ == "__main__":
    main()
