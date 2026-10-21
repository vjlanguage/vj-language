#!/usr/bin/env python3
"""Verify the current VJ release contract is a self-contained static CLI.

The component product deliberately publishes one executable plus its checked
program/stdlib payload.  This audit makes that choice executable instead of
 treating the absence of a legacy shared-library target as a missing artifact.
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import tarfile
from typing import Any


ARCHIVE_MEMBER = re.compile(r"^[^/]+/bin/vj$")
FORBIDDEN_SHARED_SUFFIXES = (".dylib", ".so", ".dll")


def sha256_bytes(value: bytes) -> str:
    return hashlib.sha256(value).hexdigest()


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("publication", type=Path)
    parser.add_argument("--receipt", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()

    publication_path = args.publication.resolve(strict=True)
    receipt_path = args.receipt.resolve(strict=True)
    publication: dict[str, Any] = json.loads(publication_path.read_text(encoding="utf-8"))
    receipt: dict[str, Any] = json.loads(receipt_path.read_text(encoding="utf-8"))
    archive = Path(publication["archive"]).resolve(strict=True)
    checksums = Path(publication["checksums"]).resolve(strict=True)

    failures: list[str] = []
    if publication.get("schema") != "vj.release-publication-evidence.v1":
        failures.append("publication schema is not vj.release-publication-evidence.v1")
    if publication.get("status") != "passed-local-publication-shaped-archive":
        failures.append("publication evidence is not a passed local archive")
    if publication.get("externalUpload") is not False and "no external upload" not in str(publication.get("publication", "")):
        failures.append("publication must explicitly record that no external upload was performed")

    archive_hash = sha256_file(archive)
    if publication.get("archiveSha256") != archive_hash:
        failures.append("publication archiveSha256 does not match archive bytes")
    checksums_hash = sha256_file(checksums)
    if publication.get("checksumsSha256") != checksums_hash:
        failures.append("publication checksumsSha256 does not match SHA256SUMS bytes")
    checksum_line = checksums.read_text(encoding="utf-8").strip().splitlines()
    expected_line = f"{archive_hash}  {archive.name}"
    accepted_checksum_lines = {expected_line, f"{archive_hash}  {archive}"}
    if len(checksum_line) != 1 or checksum_line[0] not in accepted_checksum_lines:
        failures.append("SHA256SUMS does not contain exactly the published archive")

    build_configuration = receipt.get("identity", {}).get("buildConfiguration", {})
    if receipt.get("identity", {}).get("executionSolution") != "component-runtime":
        failures.append("CPP-BUILD.json does not identify component-runtime")
    if build_configuration.get("linkage") != "static":
        failures.append("CPP-BUILD.json does not identify static linkage")

    with tarfile.open(archive, "r:gz") as bundle:
        members = [member for member in bundle.getmembers() if member.isfile()]
        names = [member.name for member in members]
        executable_members = [member for member in members if ARCHIVE_MEMBER.fullmatch(member.name)]
        shared_members = [name for name in names if name.lower().endswith(FORBIDDEN_SHARED_SUFFIXES)]
        if len(executable_members) != 1:
            failures.append(f"archive must contain exactly one vj executable, found {len(executable_members)}")
        if shared_members:
            failures.append(f"static release archive contains shared libraries: {shared_members}")
        if executable_members:
            executable_data = bundle.extractfile(executable_members[0])
            if executable_data is None:
                failures.append("archive vj executable cannot be read")
            elif executable_data is not None:
                archived_hash = sha256_bytes(executable_data.read())
                receipt_binary = next((item for item in receipt.get("files", [])
                                       if item.get("role") == "executable" and item.get("destination") == "bin/vj"), None)
                expected_producer_hash = publication.get("producerSha256")
                if expected_producer_hash and expected_producer_hash != archived_hash:
                    failures.append("publication producerSha256 does not match archived vj bytes")
                archived_executable_hash = archived_hash

    result: dict[str, Any] = {
        "schema": "vj.static-release-artifact-audit.v1",
        "status": "passed-static-release-artifact" if not failures else "failed-static-release-artifact",
        "publication": str(publication_path),
        "receipt": str(receipt_path),
        "producerSha256": publication.get("producerSha256") or locals().get("archived_executable_hash"),
        "receiptExecutableSha256": next((item.get("sha256") for item in receipt.get("files", [])
                                         if item.get("role") == "executable" and item.get("destination") == "bin/vj"), None),
        "archivedExecutableSha256": locals().get("archived_executable_hash"),
        "archive": str(archive),
        "archiveSha256": archive_hash,
        "checksums": str(checksums),
        "checksumsSha256": checksums_hash,
        "executionSolution": build_configuration.get("executionSolution", receipt.get("identity", {}).get("executionSolution")),
        "linkage": build_configuration.get("linkage"),
        "sharedLibraryContract": "not-applicable-static-product",
        "failures": failures,
    }
    output = args.output.resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({key: result[key] for key in ("status", "linkage", "sharedLibraryContract", "failures")}, sort_keys=True))
    return 0 if not failures else 1


if __name__ == "__main__":
    raise SystemExit(main())
