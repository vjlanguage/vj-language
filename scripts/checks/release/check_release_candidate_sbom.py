#!/usr/bin/env python3
"""Verify candidate archive checksums and SPDX file coverage against release stages."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import sys


CHECKSUM_LINE = re.compile(r"^([0-9a-f]{64})  ([^/ ]+\.(?:tar\.gz|tgz))$")


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def fail(message: str) -> None:
    raise SystemExit(f"candidate SBOM acceptance failed: {message}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--candidate-dir", required=True, type=Path)
    parser.add_argument("--stage-dir", required=True, type=Path)
    arguments = parser.parse_args()
    candidate = arguments.candidate_dir.resolve()
    stage = arguments.stage_dir.resolve()
    checksum_path = candidate / "SHA256SUMS"
    if not checksum_path.is_file():
        fail(f"missing {checksum_path}")

    records: dict[str, str] = {}
    for line in checksum_path.read_text(encoding="utf-8").splitlines():
        match = CHECKSUM_LINE.fullmatch(line)
        if not match:
            fail(f"invalid checksum record: {line}")
        digest, archive_name = match.groups()
        if archive_name in records:
            fail(f"duplicate checksum archive record: {archive_name}")
        records[archive_name] = digest
    expected_targets = {
        "linux-x86_64", "linux-aarch64", "linux-musl-x86_64",
        "linux-musl-aarch64", "macos-aarch64",
    }
    release = (Path(__file__).resolve().parents[3] / "VERSION").read_text().strip()
    compiler_archives = {f"vj-{release}-{target}.tar.gz" for target in expected_targets}
    agent_archives = {f"vjlanguage-docs-mcp-{release.removeprefix('v')}.tgz",
                      f"vj-skills-{release}.tar.gz"}
    if records.keys() != compiler_archives | agent_archives:
        fail(f"candidate checksum manifest differs from the {release} compiler and Agent archive set")

    for archive_name, archive_digest in sorted(records.items()):
        archive = candidate / archive_name
        if not archive.is_file():
            fail(f"missing archive {archive_name}")
        if sha256(archive) != archive_digest:
            fail(f"checksum mismatch for {archive_name}")
        if archive_name in agent_archives:
            continue
        bundle_name = archive_name.removesuffix(".tar.gz")
        sbom_path = candidate / "sbom" / f"{bundle_name}.spdx.json"
        if not sbom_path.is_file():
            fail(f"missing SBOM {sbom_path.name}")
        stage_bundle = stage / bundle_name
        if not stage_bundle.is_dir():
            fail(f"missing stage bundle {stage_bundle}")
        sbom = json.loads(sbom_path.read_text(encoding="utf-8"))
        if sbom.get("spdxVersion") != "SPDX-2.3":
            fail(f"{sbom_path.name} is not SPDX-2.3")
        packages = {item.get("name"): item for item in sbom.get("packages", [])}
        if "libhv" in packages:
            fail(f"{sbom_path.name} identifies retired libhv content")
        annotations = sbom.get("annotations", [])
        if not any(f"Archive SHA256: {archive_digest}" in item.get("comment", "") for item in annotations):
            fail(f"{sbom_path.name} does not bind {archive_name} checksum")
        sbom_files = {
            item.get("fileName", "").removeprefix("./"): item
            for item in sbom.get("files", [])
        }
        staged_files = {
            path.relative_to(stage_bundle).as_posix(): path
            for path in stage_bundle.rglob("*") if path.is_file()
        }
        if any(Path(path).name == "libvj_libuv.a" for path in staged_files):
            if packages.get("libuv", {}).get("licenseConcluded") != "MIT":
                fail(f"{sbom_path.name} must identify the bundled libuv archive with its MIT license")
        if set(sbom_files) != set(staged_files):
            missing = sorted(set(staged_files) - set(sbom_files))
            extra = sorted(set(sbom_files) - set(staged_files))
            fail(f"{sbom_path.name} file coverage mismatch: missing={missing[:3]} extra={extra[:3]}")
        for relative, staged_file in staged_files.items():
            checksums = sbom_files[relative].get("checksums", [])
            values = [entry.get("checksumValue") for entry in checksums if entry.get("algorithm") == "SHA256"]
            if values != [sha256(staged_file)]:
                fail(f"{sbom_path.name} SHA256 mismatch for {relative}")
        if "MODULES.sha256" not in sbom_files:
            fail(f"{sbom_path.name} does not cover MODULES.sha256")
        print(f"SBOM verified: {archive_name} files={len(staged_files)}")
    print("candidate SBOM acceptance passed")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError, json.JSONDecodeError) as error:
        print(f"candidate SBOM acceptance failed: {error}", file=sys.stderr)
        raise SystemExit(1)
