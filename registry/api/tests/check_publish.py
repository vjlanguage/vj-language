#!/usr/bin/env python3
"""Exercise operator publication against a private loopback TLS OSS service."""

import argparse
import gzip
import http.client
import io
import json
import os
from pathlib import Path
import socket
import sqlite3
import subprocess
import sys
import tarfile
import tempfile
import time
from urllib.parse import urlsplit

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "website/api/tests"))
from oss_fixture import endpoint, upstream  # noqa: E402
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "scripts/product/registry"))
from publish import check_clean_import, inspect_archive, validate_api  # noqa: E402


ENTRY = Path(__file__).resolve().parents[1] / "server.vj"
TOKEN = "local-fixture-operator-token"


def free_port():
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        return listener.getsockname()[1]


def request(port, method, path, expected, body=None, token=None):
    connection = http.client.HTTPConnection("127.0.0.1", port, timeout=15)
    headers = {}
    if body is not None:
        headers["content-type"] = "application/json"
        body = json.dumps(body).encode()
    if token is not None:
        headers["authorization"] = f"Bearer {token}"
    try:
        connection.request(method, path, body=body, headers=headers)
        reply = connection.getresponse()
        payload = reply.read()
        assert reply.status == expected, (method, path, reply.status, payload[:500])
        if reply.status == 307:
            return reply.getheader("location")
        return json.loads(payload)
    finally:
        connection.close()


def ready(port, process):
    for _ in range(100):
        if process.poll() is not None:
            raise AssertionError(f"registry exited: {process.returncode}")
        try:
            assert request(port, "GET", "/api/health", 200) == {"ok": True}
            return
        except (OSError, ConnectionError, TimeoutError):
            time.sleep(0.2)
    raise AssertionError("registry did not start")


def publication(version, targets):
    return {
        "name": "fixturePackage", "version": version, "summary": "Operator fixture",
        "license": "MIT", "documentationUrl": "https://docs.example.test/fixturePackage",
        "requiredVj": "v1.0.0-rc.3", "targets": [
            {"target": target, "size": len(data)} for target, data in targets.items()
        ],
    }


def archive_inventory(root, version):
    archive = root / f"fixturePackage-{version}-macos-aarch64.tar.gz"
    manifest = json.dumps({
        "manifestVersion": 1, "name": "fixturePackage", "version": version,
        "entry": "src/main.vj", "exports": {".": "src/main.vj"},
        "checked": {"interface": "interfaces/package.vjsi", "program": "programs/package.vjp"},
    }).encode()
    files = {
        "fixturePackage/vj.json": manifest,
        "fixturePackage/interfaces/package.vjsi": b"interface",
        "fixturePackage/programs/package.vjp": b"program",
        "fixturePackage/licenses/LICENSE": b"fixture license",
    }
    with tarfile.open(archive, "w:gz") as output:
        for name, data in files.items():
            member = tarfile.TarInfo(name)
            member.size = len(data)
            member.pax_headers = {"mtime": "1780000000.123456"}
            output.addfile(member, io.BytesIO(data))
    assert inspect_archive(archive, "fixturePackage", version) == archive.stat().st_size
    valid = archive.read_bytes()
    files["fixturePackage/licenses/secret-LICENSE.vj"] = b"source code"
    with tarfile.open(archive, "w:gz") as output:
        for name, data in files.items():
            member = tarfile.TarInfo(name)
            member.size = len(data)
            member.pax_headers = {"mtime": "1780000000.123456"}
            output.addfile(member, io.BytesIO(data))
    try:
        inspect_archive(archive, "fixturePackage", version)
    except ValueError:
        pass
    else:
        raise AssertionError("Source files must not enter the public archive")
    return valid, archive.read_bytes()


def unsafe_archive(root, version, *, traversal=False, pax_path=False):
    archive = root / f"unsafe-{version}.tar.gz"
    checked_program = "../evil.vjp" if traversal else "programs/package.vjp"
    manifest = json.dumps({
        "manifestVersion": 1, "name": "fixturePackage", "version": version,
        "entry": "src/main.vj", "exports": {".": "src/main.vj"},
        "checked": {"interface": "interfaces/package.vjsi", "program": checked_program},
    }).encode()
    files = {
        "fixturePackage/vj.json": manifest,
        "fixturePackage/interfaces/package.vjsi": b"interface",
        f"fixturePackage/{checked_program}": b"program",
        "fixturePackage/licenses/LICENSE": b"license",
    }
    with tarfile.open(archive, "w:gz") as output:
        for name, data in files.items():
            member = tarfile.TarInfo(name)
            member.size = len(data)
            member.pax_headers = ({"path": "fixturePackage/secret.vj"}
                                  if pax_path and name.endswith("LICENSE") else
                                  {"mtime": "1780000000.123456"})
            output.addfile(member, io.BytesIO(data))
    return archive.read_bytes()


def cli_archive(root, vj):
    producer = root / "producer"
    (producer / "src").mkdir(parents=True)
    (producer / "src/main.vj").write_text("export func answer() -> int { return 42; }\n")
    manifest = {
        "manifestVersion": 1, "name": "fixturePackage", "version": "1.0.7",
        "entry": "src/main.vj", "exports": {".": "src/main.vj"},
        "checked": {"interface": "interfaces/package.vjsi", "program": "programs/package.vjp"},
    }
    (producer / "vj.json").write_text(json.dumps(manifest))
    (producer / "privateFactory.vj").write_text(
        'import fixture from "./src/main.vj"; func main() -> int { return 0; }\n')
    files = {"vj.json": producer / "vj.json"}
    for kind, relative in (("program", "programs/package.vjp"),
                           ("semantic-interface", "interfaces/package.vjsi")):
        destination = producer / relative
        destination.parent.mkdir(parents=True, exist_ok=True)
        result = subprocess.run([str(vj.resolve()), "build", "privateFactory.vj", "--emit", kind,
                                 "-o", str(destination)], cwd=producer, capture_output=True, text=True)
        assert result.returncode == 0, result.stderr
        files[relative] = destination
    license_file = producer / "LICENSE"
    license_file.write_text("Fixture license\n")
    files["licenses/LICENSE"] = license_file
    archive = root / "cli-1.0.7.tar.gz"
    with tarfile.open(archive, "w:gz") as output:
        for relative, source in files.items():
            output.add(source, arcname=f"fixturePackage/{relative}", recursive=False)
    consumer = root / "cli-consumer.vj"
    consumer.write_text('import fixture from "fixturePackage"; func main() -> int { return fixture.answer() - 42; }\n')
    return archive, consumer


def start(vj, database, port, environment, log):
    output = log.open("a")
    process = None
    try:
        process = subprocess.Popen(
            [str(vj), "run", "--no-env", str(ENTRY)],
            cwd=ENTRY.parents[2], env=environment, stdout=output, stderr=subprocess.STDOUT,
        )
        ready(port, process)
        return process, output
    except BaseException:
        if process is not None:
            process.terminate()
            process.wait(timeout=10)
        output.close()
        raise


def stop(process, output):
    process.terminate()
    process.wait(timeout=10)
    output.close()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--vj", required=True, type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="vj-registry-publish-") as temporary:
        root = Path(temporary)
        for invalid_url in ("http://127.0.0.1:80@evil.example/api", "http://127.0.0.1/api",
                            "http://localhost:8797/api"):
            try:
                validate_api(invalid_url)
            except ValueError:
                pass
            else:
                raise AssertionError(f"Unsafe API URL accepted: {invalid_url}")
        validate_api("http://127.0.0.1:8797")
        validate_api("https://registry.example.test")
        for malformed in ([], {"name": "fixturePackage", "version": "1.0.0", "checked": []}):
            malformed_path = root / "malformed.tar.gz"
            data = json.dumps(malformed).encode()
            with tarfile.open(malformed_path, "w:gz") as output:
                member = tarfile.TarInfo("fixturePackage/vj.json")
                member.size = len(data)
                output.addfile(member, io.BytesIO(data))
            try:
                inspect_archive(malformed_path, "fixturePackage", "1.0.0")
            except ValueError:
                pass
            else:
                raise AssertionError("Malformed manifest was accepted")
        valid_archive, _ = archive_inventory(root, "1.0.0")
        next_archive, _ = archive_inventory(root, "1.0.1")
        _, source_archive = archive_inventory(root, "1.0.2")
        traversal_archive = unsafe_archive(root, "1.0.4", traversal=True)
        pax_archive = unsafe_archive(root, "1.0.5", pax_path=True)
        valid_tail, _ = archive_inventory(root, "1.0.6")
        trailing_archive = gzip.compress(gzip.decompress(valid_tail) + b"source.vj\n")
        local_archive = root / "invalid-checked.tar.gz"
        local_archive.write_bytes(valid_archive)
        no_op = root / "no-op.vj"
        no_op.write_text("func main() -> int { return 0; }\n")
        try:
            check_clean_import(local_archive, "fixturePackage", "1.0.0", args.vj, no_op)
        except ValueError:
            pass
        else:
            raise AssertionError("A no-op consumer cannot admit an invalid checked package")
        database = root / "registry.sqlite"
        port = free_port()
        with endpoint(root) as (oss_server, oss_env):
            environment = dict(os.environ, VJ_REGISTRY_DB=str(database),
                               VJ_REGISTRY_PORT=str(port), VJ_REGISTRY_OPERATOR_TOKEN=TOKEN)
            environment.update({key.replace("WEBSITE_OSS_", "VJ_REGISTRY_OSS_"): value
                                for key, value in oss_env.items() if key.startswith("WEBSITE_OSS_")})
            environment["SSL_CERT_FILE"] = oss_env["SSL_CERT_FILE"]
            process, output = start(args.vj, database, port, environment, root / "server.log")
            try:
                archive = valid_archive
                targets = {"macos-aarch64": archive, "linux-x86_64": archive}
                path = "/api/v1/operator/publications"
                assert request(port, "POST", path, 401, publication("1.0.0", targets))["error"] == "unauthorized"
                assert request(port, "POST", path, 401, publication("1.0.0", targets), "wrong")["error"] == "unauthorized"
                for invalid in ("1.0", "01.0.0", "1..0", "v1.0.0", "1.0.0-", "1.0.0+", "1.0.0-01"):
                    assert request(port, "POST", path, 400, publication(invalid, targets), TOKEN)["error"] == "invalid_publication"
                invalid_vj = publication("1.0.8", targets)
                invalid_vj["requiredVj"] = "foo"
                assert request(port, "POST", path, 400, invalid_vj, TOKEN)["error"] == "invalid_publication"
                oversized = publication("1.0.9", targets)
                oversized["targets"][0]["size"] = 33554433
                assert request(port, "POST", path, 400, oversized, TOKEN)["error"] == "invalid_publication"
                created = request(port, "POST", path, 201, publication("1.0.0", targets), TOKEN)
                identifier = created["id"]
                assert request(port, "POST", path, 201, publication("1.0.0", targets), TOKEN)["id"] == identifier
                different = publication("1.0.0", targets)
                different["summary"] = "Changed reservation"
                assert request(port, "POST", path, 409, different, TOKEN)["error"] == "version_reserved"
                next_targets = {"macos-aarch64": next_archive}
                abandoned = request(port, "POST", path, 201, publication("1.0.1", next_targets), TOKEN)
                assert request(port, "POST", f"{path}/{abandoned['id']}/abort", 200, token=TOKEN)["id"] == abandoned["id"]
                next_meta = publication("1.0.1", next_targets)
                next_meta["summary"] = "New version summary"
                next = request(port, "POST", path, 201, next_meta, TOKEN)
                assert next["id"] != abandoned["id"]
                assert len(created["uploads"]) == 2
                assert request(port, "GET", "/api/v1/packages", 200)["items"] == []
                complete = f"{path}/{identifier}/complete"
                assert request(port, "POST", complete, 401)["error"] == "unauthorized"
                assert request(port, "POST", complete, 409, token=TOKEN)["error"] == "upload_incomplete"
                first = created["uploads"][0]
                upstream("PUT", first["url"], 200, oss_env["SSL_CERT_FILE"],
                         targets[first["target"]], first["headers"])
                assert request(port, "POST", complete, 409, token=TOKEN)["error"] == "upload_incomplete"
                for item in created["uploads"][1:]:
                    upstream("PUT", item["url"], 200, oss_env["SSL_CERT_FILE"],
                             targets[item["target"]], item["headers"])
                assert request(port, "POST", complete, 200, token=TOKEN) == {
                    "name": "fixturePackage", "version": "1.0.0",
                }
                assert request(port, "GET", "/api/v1/packages", 200)["items"][0]["name"] == "fixturePackage"
                assert request(port, "GET", "/api/v1/packages/fixturePackage/versions/1.0.0", 200)["targets"] == sorted(targets)
                download = request(port, "GET", "/api/v1/packages/fixturePackage/versions/1.0.0/artifacts/macos-aarch64", 307)
                body, _ = upstream("GET", download, 200, oss_env["SSL_CERT_FILE"])
                assert body == archive
                next_upload = next["uploads"][0]
                upstream("PUT", next_upload["url"], 200, oss_env["SSL_CERT_FILE"],
                         next_archive, next_upload["headers"])
                assert request(port, "POST", f"{path}/{next['id']}/complete", 200, token=TOKEN)["version"] == "1.0.1"
                assert request(port, "GET", "/api/v1/packages/fixturePackage/versions/1.0.0", 200)["summary"] == "Operator fixture"
                assert request(port, "GET", "/api/v1/packages/fixturePackage/versions/1.0.1", 200)["summary"] == "New version summary"
                invalid = request(port, "POST", path, 201,
                                  publication("1.0.2", {"macos-aarch64": source_archive}), TOKEN)
                upload = invalid["uploads"][0]
                upstream("PUT", upload["url"], 200, oss_env["SSL_CERT_FILE"],
                         source_archive, upload["headers"])
                assert request(port, "POST", f"{path}/{invalid['id']}/complete", 409,
                               token=TOKEN)["error"] == "invalid_archive"
                assert request(port, "GET", "/api/v1/packages/fixturePackage/versions/1.0.2", 404)["error"] == "not_found"
                garbage = b"not a package archive"
                rejected = request(port, "POST", path, 201,
                                   publication("1.0.3", {"macos-aarch64": garbage}), TOKEN)
                upload = rejected["uploads"][0]
                upstream("PUT", upload["url"], 200, oss_env["SSL_CERT_FILE"], garbage, upload["headers"])
                assert request(port, "POST", f"{path}/{rejected['id']}/complete", 409,
                               token=TOKEN)["error"] == "invalid_archive"
                for version, payload in (("1.0.4", traversal_archive), ("1.0.5", pax_archive),
                                         ("1.0.6", trailing_archive)):
                    rejected = request(port, "POST", path, 201,
                                       publication(version, {"macos-aarch64": payload}), TOKEN)
                    upload = rejected["uploads"][0]
                    upstream("PUT", upload["url"], 200, oss_env["SSL_CERT_FILE"], payload, upload["headers"])
                    assert request(port, "POST", f"{path}/{rejected['id']}/complete", 409,
                                   token=TOKEN)["error"] == "invalid_archive"
                    assert request(port, "GET", f"/api/v1/packages/fixturePackage/versions/{version}", 404)["error"] == "not_found"
                assert request(port, "POST", path, 409, publication("1.0.0", targets), TOKEN)["error"] == "version_exists"
                assert request(port, "POST", complete, 404, token=TOKEN)["error"] == "not_found"
                cli_package, cli_consumer = cli_archive(root, args.vj)
                command = [sys.executable, str(Path(__file__).resolve().parents[3] / "scripts/product/registry/publish.py"),
                           "--api", f"http://127.0.0.1:{port}", "--name", "fixturePackage", "--version", "1.0.7",
                           "--summary", "CLI fixture", "--license", "MIT", "--documentation-url",
                           "https://docs.example.test/fixturePackage", "--required-vj", "v1.0.0-rc.3",
                           "--target", f"macos-aarch64={cli_package}", "--vj", str(args.vj),
                           "--consumer", str(cli_consumer)]
                published = subprocess.run(command, env=environment, capture_output=True, text=True, timeout=180)
                assert published.returncode == 0, published.stderr
                assert "Published fixturePackage@1.0.7" in published.stdout
                assert request(port, "GET", "/api/v1/packages/fixturePackage/versions/1.0.7", 200)["summary"] == "CLI fixture"
            finally:
                stop(process, output)
            port = free_port()
            environment["VJ_REGISTRY_PORT"] = str(port)
            process, output = start(args.vj, database, port, environment, root / "server.log")
            try:
                location = request(port, "GET", "/api/v1/packages/fixturePackage/versions/1.0.0/artifacts/linux-x86_64", 307)
                body, _ = upstream("GET", location, 200, oss_env["SSL_CERT_FILE"])
                assert body == targets["linux-x86_64"]
            finally:
                stop(process, output)
            assert not oss_server.rejected, oss_server.rejected
    print("Registry operator publication fixture passed")


if __name__ == "__main__":
    main()
