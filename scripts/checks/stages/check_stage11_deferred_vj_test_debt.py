#!/usr/bin/env python3
from __future__ import annotations

import sys
from collections import Counter
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[3]
CANONICAL_MANIFEST = REPO_ROOT / "scripts" / "stage11_canonical_vj_usage_tests.txt"
DEFERRED_MANIFEST = REPO_ROOT / "scripts" / "stage11_deferred_vj_test_debt.txt"
ALLOWED_BUCKETS = {
    "historical-repros",
    "stress-fixtures",
    "synthetic-large-files",
    "scratch-temp",
}
ALLOWED_KINDS = {"file", "glob"}


def load_canonical_entries() -> set[str]:
    entries: set[str] = set()
    for raw_line in CANONICAL_MANIFEST.read_text(encoding="utf-8").splitlines():
        line = raw_line.strip()
        if not line or line.startswith("#"):
            continue
        entries.add(line)
    return entries


def load_deferred_entries() -> list[tuple[str, str, str]]:
    entries: list[tuple[str, str, str]] = []
    for lineno, raw_line in enumerate(DEFERRED_MANIFEST.read_text(encoding="utf-8").splitlines(), start=1):
        line = raw_line.strip()
        if not line or line.startswith("#"):
            continue
        parts = [part.strip() for part in line.split("|")]
        if len(parts) != 3:
            raise ValueError(f"invalid_manifest_line:{lineno}:{line}")
        entries.append((parts[0], parts[1], parts[2]))
    return entries


def main() -> int:
    canonical_entries = load_canonical_entries()
    try:
        deferred_entries = load_deferred_entries()
    except ValueError as exc:
        print(f"status=ERROR {exc}")
        return 1

    invalid_buckets: list[str] = []
    invalid_kinds: list[str] = []
    missing: list[str] = []
    empty_globs: list[str] = []
    canonical_overlap: list[str] = []
    duplicate_files: list[str] = []
    bucket_counter: Counter[str] = Counter()
    seen_files: set[str] = set()

    for bucket, kind, value in deferred_entries:
        if bucket not in ALLOWED_BUCKETS:
            invalid_buckets.append(f"{bucket}|{kind}|{value}")
            continue
        if kind not in ALLOWED_KINDS:
            invalid_kinds.append(f"{bucket}|{kind}|{value}")
            continue

        if kind == "file":
            matches = [REPO_ROOT / value]
        else:
            matches = sorted(REPO_ROOT.glob(value))
            if not matches:
                empty_globs.append(f"{bucket}|{value}")
                continue

        for match in matches:
            if not match.is_file():
                missing.append(match.relative_to(REPO_ROOT).as_posix() if match.exists() else value)
                continue
            rel_path = match.relative_to(REPO_ROOT).as_posix()
            if match.suffix != ".vj":
                missing.append(rel_path)
                continue
            if rel_path in seen_files:
                duplicate_files.append(rel_path)
                continue
            seen_files.add(rel_path)
            bucket_counter[bucket] += 1
            if rel_path in canonical_entries:
                canonical_overlap.append(rel_path)

    if invalid_buckets or invalid_kinds or missing or empty_globs or canonical_overlap or duplicate_files:
        for item in invalid_buckets:
            print(f"invalid_bucket={item}")
        for item in invalid_kinds:
            print(f"invalid_kind={item}")
        for item in empty_globs:
            print(f"empty_glob={item}")
        for item in missing:
            print(f"missing={item}")
        for item in duplicate_files:
            print(f"duplicate={item}")
        for item in canonical_overlap:
            print(f"canonical_overlap={item}")
        print("status=ERROR")
        return 1

    for bucket in sorted(ALLOWED_BUCKETS):
        print(f"bucket={bucket} count={bucket_counter[bucket]}")
    print(
        "status=OK "
        f"deferred_entries={len(seen_files)} "
        f"manifest={DEFERRED_MANIFEST.relative_to(REPO_ROOT).as_posix()}"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
