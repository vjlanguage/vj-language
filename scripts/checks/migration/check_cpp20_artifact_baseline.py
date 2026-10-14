#!/usr/bin/env python3
"""Create and compare deterministic C++20 build-artifact manifests.

This checker intentionally requires an explicit B0 manifest for comparison.
It never creates or replaces a baseline as a side effect of a comparison.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import sys
from pathlib import Path


SCHEMA = "vj.cpp20.artifact-manifest.v1"


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def build_manifest(root: Path) -> dict:
    if not root.is_dir():
        raise ValueError(f"artifact root is not a directory: {root}")

    files = []
    for path in sorted(root.rglob("*")):
        if not path.is_file() or path.name == ".DS_Store":
            continue
        relative = path.relative_to(root).as_posix()
        files.append({
            "path": relative,
            "size": path.stat().st_size,
            "sha256": sha256(path),
        })
    return {
        "schema": SCHEMA,
        "artifact_root": root.name,
        "files": files,
    }


def read_manifest(path: Path) -> dict:
    if not path.is_file():
        raise FileNotFoundError(f"manifest not found: {path}")
    try:
        value = json.loads(path.read_text())
    except (OSError, json.JSONDecodeError) as exc:
        raise ValueError(f"invalid manifest: {path}: {exc}") from exc
    if value.get("schema") != SCHEMA or not isinstance(value.get("files"), list):
        raise ValueError(f"unsupported manifest schema: {path}")
    return value


def compare(baseline: dict, current: dict) -> int:
    baseline_files = {item["path"]: item for item in baseline["files"]}
    current_files = {item["path"]: item for item in current["files"]}
    missing = sorted(set(baseline_files) - set(current_files))
    added = sorted(set(current_files) - set(baseline_files))
    changed = sorted(
        path for path in set(baseline_files) & set(current_files)
        if baseline_files[path] != current_files[path]
    )

    if not (missing or added or changed):
        print("artifact baseline comparison: PASS (all files and hashes match)")
        return 0

    print("artifact baseline comparison: FAIL")
    for path in missing:
        print(f"  missing: {path}")
    for path in added:
        print(f"  added:   {path}")
    for path in changed:
        old = baseline_files[path]
        new = current_files[path]
        print(f"  changed: {path}")
        print(f"    baseline size/sha256: {old['size']} {old['sha256']}")
        print(f"    current  size/sha256: {new['size']} {new['sha256']}")
    return 1


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    subparsers = parser.add_subparsers(dest="command", required=True)

    create = subparsers.add_parser("create", help="write a manifest for an artifact root")
    create.add_argument("--artifact-root", type=Path, required=True)
    create.add_argument("--output", type=Path, required=True)

    check = subparsers.add_parser("compare", help="compare an explicit baseline and current manifest")
    check.add_argument("--baseline", type=Path, required=True)
    check.add_argument("--current", type=Path, required=True)

    args = parser.parse_args()
    try:
        if args.command == "create":
            manifest = build_manifest(args.artifact_root)
            args.output.parent.mkdir(parents=True, exist_ok=True)
            args.output.write_text(json.dumps(manifest, indent=2) + "\n")
            print(f"artifact manifest written: {args.output} ({len(manifest['files'])} files)")
            return 0
        return compare(read_manifest(args.baseline), read_manifest(args.current))
    except (FileNotFoundError, OSError, ValueError) as exc:
        print(f"artifact baseline comparison: BLOCKED ({exc})")
        return 2


if __name__ == "__main__":
    sys.exit(main())
