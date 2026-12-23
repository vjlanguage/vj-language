#!/usr/bin/env python3
"""Publish an admitted source-free VJ package through the operator API."""

import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile
from urllib.error import HTTPError
from urllib.parse import urlsplit
from urllib.request import Request, urlopen


def inspect_archive(path: Path, name: str, version: str) -> int:
    with tarfile.open(path, "r:gz") as archive:
        members = archive.getmembers()
        if not members or any(not item.isfile() for item in members):
            raise ValueError("Package archive must contain regular files only")
        root = f"{name}/"
        paths = [item.name for item in members]
        if len(paths) != len(set(paths)) or any(not item.startswith(root) for item in paths):
            raise ValueError("Package archive has duplicate or foreign paths")
        relative = {item[len(root):] for item in paths}
        manifest_path = root + "vj.json"
        manifest_member = archive.getmember(manifest_path)
        manifest_file = archive.extractfile(manifest_member)
        if manifest_file is None:
            raise ValueError("Package manifest is missing")
        manifest = json.load(manifest_file)
        if not isinstance(manifest, dict) or not isinstance(manifest.get("checked"), dict):
            raise ValueError("Package manifest must contain a checked object")
        if manifest.get("name") != name or manifest.get("version") != version:
            raise ValueError("Package manifest identity differs from publication")
        checked = manifest.get("checked", {})
        interface = checked.get("interface")
        program = checked.get("program")
        if not isinstance(interface, str) or not isinstance(program, str):
            raise ValueError("Package archive lacks its declared checked pair")
        pair = {interface, program}
        if len(pair) != 2 or not pair <= relative:
            raise ValueError("Package archive lacks its declared checked pair")
        if not checked["interface"].endswith(".vjsi") or not checked["program"].endswith(".vjp"):
            raise ValueError("Package checked pair has invalid types")
        approved_licenses = {
            "licenses/LICENSE", "licenses/LICENSE.txt", "licenses/THIRD_PARTY_LICENSES.txt",
            "licenses/MIME-LICENSE.txt",
        }
        licenses = relative & approved_licenses
        if not licenses or not any("LICENSE" in item for item in licenses):
            raise ValueError("Package archive lacks a license")
        allowed = {"vj.json", *pair, *licenses}
        if relative != allowed:
            raise ValueError("Package archive contains unapproved files")
        if any(".." in Path(item).parts or item.startswith("/") for item in paths):
            raise ValueError("Package archive has invalid paths")
    return path.stat().st_size


def check_clean_import(path: Path, name: str, version: str, vj: Path, consumer: Path):
    with tempfile.TemporaryDirectory(prefix="vj-registry-admission-") as temporary:
        root = Path(temporary)
        package = root / "vj_packages" / name
        package.mkdir(parents=True)
        with tarfile.open(path, "r:gz") as archive:
            manifest_file = archive.extractfile(f"{name}/vj.json")
            if manifest_file is None:
                raise ValueError("Package manifest is missing")
            manifest = json.load(manifest_file)
            for member in archive.getmembers():
                relative = Path(member.name).relative_to(name)
                destination = package / relative
                destination.parent.mkdir(parents=True, exist_ok=True)
                source = archive.extractfile(member)
                if source is None:
                    raise ValueError("Package archive contains a non-file member")
                with source, destination.open("wb") as output:
                    shutil.copyfileobj(source, output)
        (root / "vj.json").write_text(json.dumps({
            "manifestVersion": 1, "name": "registryAdmission", "version": "0.1.0",
            "entry": "main.vj", "exports": {".": "main.vj"},
            "dependencies": {name: {"path": f"vj_packages/{name}"}},
        }))
        shutil.copyfile(consumer, root / "main.vj")
        exports = manifest.get("exports", {})
        if not isinstance(exports, dict) or not exports:
            raise ValueError("Package has no declared exports")
        for index, public_name in enumerate(exports):
            if public_name != "." and not public_name.startswith("./"):
                raise ValueError("Package export name is invalid")
            specifier = name if public_name == "." else f"{name}/{public_name[2:]}"
            entry = root / f"export{index}.vj"
            entry.write_text(f'import packageModule from "{specifier}"; func main() -> int {{ return 0; }}\n')
            built = subprocess.run([str(vj.resolve()), "build", str(entry), "--emit", "program",
                                    "-o", str(root / f"export{index}.vjp")], cwd=root,
                                   capture_output=True, text=True, timeout=180, check=False)
            if built.returncode != 0:
                raise ValueError(f"Clean import failed for {specifier}: {built.stderr[-500:]}")
        result = subprocess.run([str(vj.resolve()), "run", "--no-env", str(root / "main.vj")],
                                cwd=root, capture_output=True, text=True, timeout=180, check=False)
        if result.returncode != 0:
            raise ValueError(f"Clean import failed for {name}@{version}: {result.stderr[-500:]}")


def json_request(url: str, token: str, payload: dict) -> dict:
    request = Request(url, data=json.dumps(payload).encode(), method="POST", headers={
        "authorization": f"Bearer {token}", "content-type": "application/json",
    })
    with urlopen(request, timeout=60) as response:
        return json.load(response)


def publish(args):
    api = args.api.rstrip("/")
    validate_api(api)
    token = os.environ.get("VJ_REGISTRY_OPERATOR_TOKEN", "")
    if not token:
        raise ValueError("VJ_REGISTRY_OPERATOR_TOKEN is required")
    targets = {}
    for item in args.target:
        target, separator, filename = item.partition("=")
        if not separator or not target or not filename or target in targets:
            raise ValueError("Each --target must be a distinct TARGET=ARCHIVE path")
        archive = Path(filename)
        targets[target] = (archive, inspect_archive(archive, args.name, args.version))
    if len(targets) != 1:
        raise ValueError("The initial operator client publishes one verified target per version")
    archive = next(iter(targets.values()))[0]
    check_clean_import(archive, args.name, args.version, args.vj, args.consumer)
    declared = {
        "name": args.name, "version": args.version, "summary": args.summary,
        "license": args.license, "documentationUrl": args.documentation_url,
        "requiredVj": args.required_vj,
        "targets": [{"target": target, "size": size} for target, (_, size) in targets.items()],
    }
    created = json_request(api + "/api/v1/operator/publications", token, declared)
    for upload in created["uploads"]:
        archive = targets[upload["target"]][0]
        request = Request(upload["url"], data=archive.read_bytes(), method="PUT", headers=upload["headers"])
        with urlopen(request, timeout=300) as response:
            if response.status != 200:
                raise ValueError(f"OSS upload failed for {upload['target']}")
    json_request(api + f"/api/v1/operator/publications/{created['id']}/complete", token, {})
    print(f"Published {args.name}@{args.version}")


def validate_api(api: str):
    parsed = urlsplit(api)
    if not parsed.hostname or parsed.username is not None or parsed.password is not None:
        raise ValueError("Registry API URL has an invalid host")
    try:
        port = parsed.port
    except ValueError as error:
        raise ValueError("Registry API URL has an invalid port") from error
    if parsed.scheme == "https":
        return
    if parsed.scheme != "http" or parsed.hostname != "127.0.0.1" or port is None:
        raise ValueError("Registry API must use HTTPS outside loopback")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--api", required=True)
    parser.add_argument("--name", required=True)
    parser.add_argument("--version", required=True)
    parser.add_argument("--summary", default="")
    parser.add_argument("--license", required=True)
    parser.add_argument("--documentation-url", required=True)
    parser.add_argument("--required-vj", required=True)
    parser.add_argument("--target", action="append", required=True, metavar="TARGET=ARCHIVE")
    parser.add_argument("--vj", required=True, type=Path)
    parser.add_argument("--consumer", required=True, type=Path)
    args = parser.parse_args()
    try:
        publish(args)
    except (OSError, ValueError, KeyError, HTTPError, tarfile.TarError, subprocess.TimeoutExpired) as error:
        parser.exit(1, f"Publication failed: {error}\n")


if __name__ == "__main__":
    main()
