#!/usr/bin/env python3
"""Bind project include namespaces and bytes to an aggregate C++ compile key."""
from __future__ import annotations

import hashlib
import errno
import os
from pathlib import Path
import stat
import sys


def identities(roots: list[Path]) -> tuple[str, str]:
    """Use ordered root-relative names; stream contents and retain link identity."""
    result = hashlib.sha256(b"vj.cpp-header-inputs/v1\0")
    namespace = hashlib.sha256(b"vj.cpp-include-namespace/v1\0")

    def field(value: bytes, *, content_only: bool = False) -> None:
        result.update(len(value).to_bytes(8, "big"))
        result.update(value)
        if not content_only:
            namespace.update(len(value).to_bytes(8, "big"))
            namespace.update(value)

    directories: dict[tuple[int, int], Path] = {}

    def visit(root: Path, path: Path) -> None:
        field(os.fsencode(path.relative_to(root)))
        if path.is_symlink():
            field(b"symlink")
            field(os.fsencode(os.readlink(path)))
        try:
            status = path.stat()
        except FileNotFoundError:
            field(b"absent")
            return
        except OSError as error:
            if error.errno != errno.ELOOP:
                raise
            field(b"unresolvable-symlink-cycle")
            return
        if stat.S_ISDIR(status.st_mode):
            key = status.st_dev, status.st_ino
            if key in directories:
                field(b"directory-alias")
                field(os.fsencode(directories[key].relative_to(root)))
                return
            directories[key] = path
            field(b"directory")
            for child in sorted(path.iterdir(), key=lambda item: os.fsencode(item.name)):
                if child.name in {".git", "node_modules", ".zig-cache", "zig-out"}:
                    continue
                visit(root, child)
        elif stat.S_ISREG(status.st_mode):
            field(b"file")
            content = hashlib.sha256()
            with path.open("rb") as stream:
                for chunk in iter(lambda: stream.read(1024 * 1024), b""):
                    content.update(chunk)
            field(content.digest(), content_only=True)
        else:
            raise ValueError("project include namespace contains a non-file entry")

    for index, root in enumerate(roots):
        directories.clear()
        field(str(index).encode("ascii"))
        visit(root, root)
    return result.hexdigest(), namespace.hexdigest()


def fingerprint(roots: list[Path]) -> str:
    """Return the aggregate namespace and content identity."""
    return identities(roots)[0]


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit("expected at least one project include root")
    print(*identities([Path(value) for value in sys.argv[1:]]))
