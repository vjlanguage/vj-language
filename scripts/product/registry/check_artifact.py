"""Check the deployable registry archive inventory and target identity."""

import argparse
import json
from pathlib import Path
import struct
import tarfile


ROOT = "vj-registry/"
REQUIRED = {
    "BUILD-INFO.json",
    "DEPLOYMENT.md",
    ROOT + "LICENSE",
    ROOT + "bin/vj-run",
    ROOT + "program/registry-api.vjp",
    ROOT + "web/index.html",
    ROOT + "web/llms.txt",
    ROOT + "web/agent-install.txt",
    ROOT + "deploy/nginx.conf",
    ROOT + "deploy/vj-registry.service",
    ROOT + "deploy/registry.env.example",
}
WEB_SUFFIXES = {".css", ".gif", ".html", ".ico", ".jpg", ".jpeg", ".js", ".png", ".svg", ".webp", ".woff", ".woff2"}


def check(path: Path) -> None:
    with tarfile.open(path, "r:gz") as archive:
        members = archive.getmembers()
        files = {member.name: member for member in members if member.isfile()}
        if len(files) != sum(member.isfile() for member in members):
            raise ValueError("duplicate archive member")
        for member in members:
            name = member.name.rstrip("/")
            if name.startswith("/") or ".." in Path(name).parts or not (member.isfile() or member.isdir()):
                raise ValueError(f"unapproved archive member: {member.name}")
            if member.isfile() and member.name not in REQUIRED:
                if not member.name.startswith(ROOT + "web/") or Path(member.name).suffix not in WEB_SUFFIXES:
                    raise ValueError(f"unapproved archive file: {member.name}")
        missing = REQUIRED - files.keys()
        if missing:
            raise ValueError(f"missing archive files: {sorted(missing)}")
        runner = archive.extractfile(files[ROOT + "bin/vj-run"]).read(20)
        if runner[:4] != b"\x7fELF" or struct.unpack_from("<H", runner, 18)[0] != 62:
            raise ValueError("runner must be a Linux x86_64 ELF")
        if not files[ROOT + "bin/vj-run"].mode & 0o111:
            raise ValueError("runner is not executable")
        info = json.load(archive.extractfile(files["BUILD-INFO.json"]))
        if info.get("schema") != "vj-registry-deployment-artifact/v1" or info.get("target") != "linux-x86_64-gnu.2.35":
            raise ValueError("incorrect artifact identity")
        if not archive.extractfile(files[ROOT + "web/index.html"]).read().strip():
            raise ValueError("empty web entry point")
        print(f"Registry archive inventory accepted: {len(files)} files, Linux x86_64 runner")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    check(parser.parse_args().archive)
