#!/usr/bin/env python3
"""Record include lookup names, independently of depfile-owned file contents."""
from __future__ import annotations

import json
import os
from pathlib import Path
import sys


def identity(directory: Path) -> dict[str, object]:
    root = directory.absolute()
    if not root.exists():
        return {"root": str(root), "exists": False, "entries": []}
    if not root.is_dir():
        raise ValueError("include namespace must be a directory")
    pending = [root]
    visited: set[tuple[int, int]] = set()
    entries: list[tuple[str, str, str | None]] = []
    while pending:
        parent = pending.pop()
        stat = parent.stat()
        key = (stat.st_dev, stat.st_ino)
        if key in visited:
            continue
        visited.add(key)
        with os.scandir(parent) as scan:
            children = sorted(scan, key=lambda entry: entry.name)
        for entry in children:
            path = Path(entry.path)
            kind = "directory" if entry.is_dir(follow_symlinks=True) else "file"
            target = os.readlink(path) if entry.is_symlink() else None
            entries.append((str(path.relative_to(root)), kind, target))
            if kind == "directory":
                pending.append(path)
    return {"root": str(root), "exists": True, "entries": sorted(entries)}


if __name__ == "__main__":
    print(json.dumps(identity(Path(sys.argv[1])), sort_keys=True))
