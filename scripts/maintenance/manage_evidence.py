#!/usr/bin/env python3
"""Inventory, archive, and safely release VJ evidence cohorts.

Evidence is immutable only after its producer writes ``closeout.json``.  The
tool never deletes an active, unsealed, or ambiguous cohort.  Archiving is
content-authenticated: every member is hashed before packing and checked again
from the archive before ``--release-source`` can remove the original cohort.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import sys
import tarfile
import tempfile
import time


SCHEMA = "vj-evidence-archive/v1"
ACTIVE_MARKERS = {".active", ".lease", "acquisition.pending", "closeout.pending"}


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def files(root: Path) -> list[Path]:
    return sorted(path for path in root.rglob("*") if path.is_file())


def cohort_state(cohort: Path) -> tuple[str, str]:
    if any((cohort / marker).exists() for marker in ACTIVE_MARKERS):
        return "active", "active marker present"
    closeout = cohort / "closeout.json"
    if not closeout.is_file():
        return "unsealed", "closeout.json missing"
    try:
        value = json.loads(closeout.read_text())
    except (OSError, ValueError) as exc:
        return "ambiguous", f"invalid closeout.json: {exc}"
    status = str(value.get("status", ""))
    if "sealed" not in status.lower() or not (value.get("verifiedReplay") is True
                                               or value.get("verifiedSeal") is True):
        return "ambiguous", "closeout is not a verified sealed acquisition"
    return "sealed", "verified closeout"


def inventory(evidence_root: Path) -> list[dict[str, object]]:
    rows = []
    if not evidence_root.is_dir():
        return rows
    for cohort in sorted(path for path in evidence_root.iterdir() if path.is_dir()):
        state, reason = cohort_state(cohort)
        entries = files(cohort)
        rows.append({
            "cohort": cohort.name,
            "state": state,
            "reason": reason,
            "files": len(entries),
            "bytes": sum(path.stat().st_size for path in entries),
            "modifiedUnix": max((path.stat().st_mtime for path in entries), default=0),
        })
    return rows


def manifest_for(cohort: Path) -> dict[str, object]:
    entries = [{"path": str(path.relative_to(cohort)), "bytes": path.stat().st_size,
                "sha256": sha256(path)} for path in files(cohort)]
    return {"schema": SCHEMA, "cohort": cohort.name, "createdUnix": time.time(),
            "sourceBytes": sum(entry["bytes"] for entry in entries), "entries": entries}


def verify_archive(archive: Path, manifest: dict[str, object]) -> None:
    expected = {entry["path"]: entry for entry in manifest["entries"]}
    seen = set()
    with tarfile.open(archive, "r:gz") as stream:
        for member in stream:
            if not member.isfile() or member.name not in expected:
                raise RuntimeError(f"unexpected archive member: {member.name}")
            if member.name in seen:
                raise RuntimeError(f"duplicate archive member: {member.name}")
            seen.add(member.name)
            digest = hashlib.sha256()
            payload = stream.extractfile(member)
            if payload is None:
                raise RuntimeError(f"cannot read archive member: {member.name}")
            for block in iter(lambda: payload.read(1024 * 1024), b""):
                digest.update(block)
            entry = expected[member.name]
            if member.size != entry["bytes"] or digest.hexdigest() != entry["sha256"]:
                raise RuntimeError(f"archive digest mismatch: {member.name}")
    if seen != set(expected):
        raise RuntimeError("archive member population differs from manifest")


def verify_stored_archive(archive_root: Path, cohort: str | None = None) -> list[dict[str, object]]:
    """Verify retained archives in place without extracting them."""
    if cohort:
        manifests = [archive_root / f"{cohort}.manifest.json"]
    else:
        manifests = sorted(archive_root.glob("*.manifest.json"))
    results = []
    for manifest_path in manifests:
        manifest = json.loads(manifest_path.read_text())
        if manifest.get("schema") != SCHEMA or not isinstance(manifest.get("archive"), str):
            raise RuntimeError(f"invalid archive manifest: {manifest_path}")
        archive = archive_root / manifest["archive"]
        if not archive.is_file():
            raise RuntimeError(f"archive missing: {archive}")
        expected_archive_sha = manifest.get("archiveSha256")
        if not isinstance(expected_archive_sha, str) or sha256(archive) != expected_archive_sha:
            raise RuntimeError(f"archive file digest mismatch: {archive}")
        verify_archive(archive, manifest)
        results.append({"cohort": manifest.get("cohort"), "archive": str(archive),
                        "sourceBytes": manifest.get("sourceBytes"),
                        "archiveBytes": archive.stat().st_size,
                        "archiveSha256": expected_archive_sha, "verified": True})
    return results


def archive_cohort(cohort: Path, archive_root: Path, release_source: bool) -> dict[str, object]:
    state, reason = cohort_state(cohort)
    if state != "sealed":
        raise RuntimeError(f"refusing {cohort.name}: {state} ({reason})")
    if archive_root.resolve() == cohort.parent.resolve() or archive_root.resolve().is_relative_to(cohort.parent.resolve()):
        raise RuntimeError("archive root must be outside the evidence root")
    archive_root.mkdir(parents=True, exist_ok=True)
    target = archive_root / f"{cohort.name}.tar.gz"
    manifest_path = archive_root / f"{cohort.name}.manifest.json"
    if target.exists() or manifest_path.exists():
        if release_source and target.is_file() and manifest_path.is_file():
            manifest = json.loads(manifest_path.read_text())
            if manifest.get("schema") != SCHEMA or manifest.get("archive") != target.name:
                raise RuntimeError(f"invalid existing archive manifest: {manifest_path}")
            expected_archive_sha = manifest.get("archiveSha256")
            if not isinstance(expected_archive_sha, str) or sha256(target) != expected_archive_sha:
                raise RuntimeError(f"existing archive file digest mismatch: {target}")
            verify_archive(target, manifest)
            if any(path.is_symlink() for path in cohort.rglob("*")):
                raise RuntimeError("refusing source release with symlinks")
            shutil.rmtree(cohort)
            manifest["sourceReleased"] = True
            manifest_path.write_text(json.dumps(manifest, indent=2) + "\n")
            return manifest
        raise RuntimeError(f"archive already exists: {target}")
    manifest = manifest_for(cohort)
    temp_dir = Path(tempfile.mkdtemp(prefix=f".{cohort.name}-", dir=archive_root))
    temp_archive = temp_dir / target.name
    try:
        with tarfile.open(temp_archive, "w:gz", compresslevel=6) as stream:
            for path in files(cohort):
                stream.add(path, arcname=str(path.relative_to(cohort)), recursive=False)
        verify_archive(temp_archive, manifest)
        archive_sha = sha256(temp_archive)
        manifest.update({"archive": target.name, "archiveSha256": archive_sha,
                         "verifiedUnix": time.time(), "sourceReleased": False})
        temp_manifest = temp_dir / manifest_path.name
        temp_manifest.write_text(json.dumps(manifest, indent=2) + "\n")
        temp_manifest.replace(manifest_path)
        temp_archive.replace(target)
        if release_source:
            if any(path.is_symlink() for path in cohort.rglob("*")):
                raise RuntimeError("refusing source release with symlinks")
            shutil.rmtree(cohort)
            manifest["sourceReleased"] = True
            manifest_path.write_text(json.dumps(manifest, indent=2) + "\n")
        return manifest
    finally:
        shutil.rmtree(temp_dir, ignore_errors=True)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("inventory", "archive", "verify"))
    parser.add_argument("--evidence-root", type=Path, default=Path("docs/plan/evidence"))
    parser.add_argument("--archive-root", type=Path,
                        default=Path(os.environ.get("VJ_EVIDENCE_ARCHIVE_ROOT",
                                                   "~/.local/share/vj/evidence-archive")).expanduser())
    parser.add_argument("--cohort", help="cohort directory name; archive all sealed cohorts when omitted")
    parser.add_argument("--release-source", action="store_true",
                        help="remove a sealed source only after archive verification")
    parser.add_argument("--apply", action="store_true",
                        help="perform archival; without this flag only print the plan")
    parser.add_argument("--json", action="store_true", help="emit machine-readable output")
    args = parser.parse_args()
    evidence_root = args.evidence_root.resolve()
    if args.cohort:
        requested = (evidence_root / args.cohort).resolve()
        if not requested.is_relative_to(evidence_root) or requested == evidence_root:
            raise ValueError("--cohort must name a directory below --evidence-root")
    if args.command == "inventory":
        result = {"schema": SCHEMA, "evidenceRoot": str(evidence_root),
                  "archiveRoot": str(args.archive_root.resolve()), "cohorts": inventory(evidence_root)}
        print(json.dumps(result, indent=2) if args.json else json.dumps(result, indent=2))
        return 0
    if args.command == "verify":
        results = verify_stored_archive(args.archive_root.resolve(), args.cohort)
        print(json.dumps({"schema": SCHEMA, "verified": results}, indent=2))
        return 0
    cohorts = ([requested] if args.cohort else
               [evidence_root / row["cohort"] for row in inventory(evidence_root)
                if row["state"] == "sealed"])
    if not cohorts:
        print("no sealed cohorts eligible for archival")
        return 0
    if not args.apply:
        plan = [{"cohort": cohort.name, "state": cohort_state(cohort)[0],
                 "bytes": sum(path.stat().st_size for path in files(cohort)),
                 "releaseSource": args.release_source} for cohort in cohorts]
        print(json.dumps({"dryRun": True, "archiveRoot": str(args.archive_root.resolve()),
                          "cohorts": plan}, indent=2))
        return 0
    results = []
    for cohort in cohorts:
        result = archive_cohort(cohort.resolve(), args.archive_root.resolve(), args.release_source)
        results.append(result)
    print(json.dumps(results, indent=2) if args.json else
          "\n".join(f"archived {row['cohort']}: {row['archive']}" for row in results))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, RuntimeError, ValueError) as exc:
        print(f"manage_evidence: {exc}", file=sys.stderr)
        raise SystemExit(2)
