#!/usr/bin/env python3
"""Authenticate SDK link stubs so cached host links cannot outlive their SDK."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path


def identity(sdk: Path) -> dict[str, object]:
    root = sdk.resolve(strict=True)
    settings = root / "SDKSettings.json"
    if not root.is_dir() or not settings.is_file():
        raise ValueError("macOS host linking requires SDKSettings.json")
    files: list[Path] = []
    links: dict[str, dict[str, str]] = {}
    pending = [root]
    visited: set[tuple[int, int]] = set()
    while pending:
        directory = pending.pop()
        stat = directory.stat()
        key = (stat.st_dev, stat.st_ino)
        if key in visited:
            continue
        visited.add(key)
        with os.scandir(directory) as entries:
            ordered = sorted(entries, key=lambda entry: entry.name)
        children = []
        for entry in ordered:
            path = Path(entry.path)
            if entry.is_symlink():
                links[str(path.relative_to(root))] = {
                    "target": os.readlink(path), "resolved": str(path.resolve(strict=True))}
            if entry.is_dir(follow_symlinks=True):
                children.append(path)
            elif entry.name.endswith(".tbd"):
                files.append(path)
        pending.extend(reversed(children))
    files.sort()
    if not files:
        raise ValueError("macOS SDK contains no link stubs")
    files.append(settings)
    return {"schema": 1, "sdkRoot": str(root), "links": links, "files": {
        str(path.relative_to(root)): hashlib.sha256(path.read_bytes()).hexdigest()
        for path in files}}


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    args = parser.parse_args()
    print(json.dumps(identity(args.sdk), sort_keys=True))


if __name__ == "__main__":
    main()
