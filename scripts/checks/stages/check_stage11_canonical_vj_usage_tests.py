#!/usr/bin/env python3
from __future__ import annotations

import sys
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[3]
MANIFEST = REPO_ROOT / "scripts" / "stage11_canonical_vj_usage_tests.txt"


def load_manifest() -> list[str]:
    entries: list[str] = []
    for raw_line in MANIFEST.read_text(encoding="utf-8").splitlines():
        line = raw_line.strip()
        if not line or line.startswith("#"):
            continue
        entries.append(line)
    return entries


def main() -> int:
    entries = load_manifest()
    if not entries:
        print("status=ERROR empty_manifest")
        return 1

    seen: set[str] = set()
    missing: list[str] = []
    invalid_scope: list[str] = []
    duplicates: list[str] = []

    for entry in entries:
        if entry in seen:
            duplicates.append(entry)
            continue
        seen.add(entry)

        if not entry.startswith("tests/express/"):
            invalid_scope.append(entry)

        if not (REPO_ROOT / entry).is_file():
            missing.append(entry)

    if duplicates or invalid_scope or missing:
        for entry in duplicates:
            print(f"duplicate={entry}")
        for entry in invalid_scope:
            print(f"invalid_scope={entry}")
        for entry in missing:
            print(f"missing={entry}")
        print("status=ERROR")
        return 1

    print(f"status=OK canonical_tests={len(entries)} manifest={MANIFEST.relative_to(REPO_ROOT).as_posix()}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
