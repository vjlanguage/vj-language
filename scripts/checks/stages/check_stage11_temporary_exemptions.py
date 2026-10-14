#!/usr/bin/env python3
from __future__ import annotations

import sys
from collections import Counter
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[3]
ALLOWLIST = REPO_ROOT / "scripts" / "stage11_vj_camelcase_allowlist.txt"
DEFERRED_MANIFEST = REPO_ROOT / "scripts" / "stage11_deferred_vj_test_debt.txt"
EXEMPTIONS = REPO_ROOT / "scripts" / "stage11_temporary_exemptions.txt"

ALLOWED_SURFACES = {"examples", "deferred-fixtures"}
ALLOWED_KINDS = {"file", "func", "bucket"}
ALLOWED_BUCKETS = {
    "historical-repros",
    "stress-fixtures",
    "synthetic-large-files",
    "scratch-temp",
}


def load_allowlist_entries() -> set[str]:
    entries: set[str] = set()
    for raw_line in ALLOWLIST.read_text(encoding="utf-8").splitlines():
        line = raw_line.strip()
        if not line or line.startswith("#"):
            continue
        entries.add(line)
    return entries


def load_deferred_buckets() -> set[str]:
    buckets: set[str] = set()
    for lineno, raw_line in enumerate(DEFERRED_MANIFEST.read_text(encoding="utf-8").splitlines(), start=1):
        line = raw_line.strip()
        if not line or line.startswith("#"):
            continue
        parts = [part.strip() for part in line.split("|")]
        if len(parts) != 3:
            raise ValueError(f"invalid_deferred_manifest_line:{lineno}:{line}")
        bucket, kind, _value = parts
        if kind not in {"file", "glob"}:
            raise ValueError(f"invalid_deferred_manifest_kind:{lineno}:{line}")
        buckets.add(bucket)
    return buckets


def load_exemptions() -> list[tuple[str, str, str, str, str, str]]:
    entries: list[tuple[str, str, str, str, str, str]] = []
    for lineno, raw_line in enumerate(EXEMPTIONS.read_text(encoding="utf-8").splitlines(), start=1):
        line = raw_line.strip()
        if not line or line.startswith("#"):
            continue
        parts = [part.strip() for part in line.split("|")]
        if len(parts) != 6:
            raise ValueError(f"invalid_exemptions_line:{lineno}:{line}")
        entries.append((parts[0], parts[1], parts[2], parts[3], parts[4], parts[5]))
    return entries


def main() -> int:
    allowlist_entries = load_allowlist_entries()
    try:
        deferred_buckets = load_deferred_buckets()
        exemptions = load_exemptions()
    except ValueError as exc:
        print(f"status=ERROR {exc}")
        return 1

    invalid_surface: list[str] = []
    invalid_kind: list[str] = []
    invalid_reference: list[str] = []
    empty_owner: list[str] = []
    empty_reason: list[str] = []
    empty_exit: list[str] = []
    duplicate_reference: list[str] = []
    missing_allowlist: list[str] = []
    missing_bucket: list[str] = []

    seen_refs: set[str] = set()
    documented_allowlist: set[str] = set()
    documented_buckets: set[str] = set()
    surface_counter: Counter[str] = Counter()

    for surface, kind, match, owner, reason, exit_criteria in exemptions:
        ref = f"{surface}|{kind}|{match}"
        if surface not in ALLOWED_SURFACES:
            invalid_surface.append(ref)
            continue
        if kind not in ALLOWED_KINDS:
            invalid_kind.append(ref)
            continue
        if ref in seen_refs:
            duplicate_reference.append(ref)
            continue
        seen_refs.add(ref)

        if not owner:
            empty_owner.append(ref)
        if not reason:
            empty_reason.append(ref)
        if not exit_criteria:
            empty_exit.append(ref)

        surface_counter[surface] += 1

        if kind == "bucket":
            if surface != "deferred-fixtures" or match not in ALLOWED_BUCKETS:
                invalid_reference.append(ref)
                continue
            documented_buckets.add(match)
            continue

        if kind == "file":
            key = f"file|{match}"
        else:
            if "::" not in match:
                invalid_reference.append(ref)
                continue
            path, name = match.split("::", 1)
            if not path or not name:
                invalid_reference.append(ref)
                continue
            key = f"func|{path}|{name}"

        if surface != "examples":
            invalid_reference.append(ref)
            continue
        if key not in allowlist_entries:
            invalid_reference.append(ref)
            continue
        documented_allowlist.add(key)

    for entry in sorted(allowlist_entries):
        if entry not in documented_allowlist:
            missing_allowlist.append(entry)

    for bucket in sorted(deferred_buckets):
        if bucket not in documented_buckets:
            missing_bucket.append(bucket)

    errors = (
        invalid_surface
        or invalid_kind
        or invalid_reference
        or empty_owner
        or empty_reason
        or empty_exit
        or duplicate_reference
        or missing_allowlist
        or missing_bucket
    )
    if errors:
        for item in invalid_surface:
            print(f"invalid_surface={item}")
        for item in invalid_kind:
            print(f"invalid_kind={item}")
        for item in invalid_reference:
            print(f"invalid_reference={item}")
        for item in empty_owner:
            print(f"empty_owner={item}")
        for item in empty_reason:
            print(f"empty_reason={item}")
        for item in empty_exit:
            print(f"empty_exit={item}")
        for item in duplicate_reference:
            print(f"duplicate_reference={item}")
        for item in missing_allowlist:
            print(f"missing_allowlist_doc={item}")
        for item in missing_bucket:
            print(f"missing_bucket_doc={item}")
        print("status=ERROR")
        return 1

    for surface in sorted(surface_counter):
        print(f"surface={surface} documented_entries={surface_counter[surface]}")
    print(
        "status=OK "
        f"documented_allowlist={len(documented_allowlist)} "
        f"documented_buckets={len(documented_buckets)} "
        f"manifest={EXEMPTIONS.relative_to(REPO_ROOT).as_posix()}"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
