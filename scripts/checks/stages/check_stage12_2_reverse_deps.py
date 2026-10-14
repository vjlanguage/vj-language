#!/usr/bin/env python3

from __future__ import annotations

import os
import argparse
import sys
from collections import defaultdict
from pathlib import Path


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Verify persisted Stage12.2 reverse-dependency records for one module."
    )
    parser.add_argument("entry", help="Entry program used to populate the run cache manifest.")
    parser.add_argument(
        "module",
        help="Module path whose reverse dependents should be enumerated from persisted data.",
    )
    parser.add_argument(
        "expected_dependents",
        nargs="+",
        help="Expected canonical reverse dependents for the target module.",
    )
    parser.add_argument(
        "--cache-dir",
        default=os.environ.get("VJ_RUN_CACHE_DIR", ".vj-run-cache"),
        help="Run cache directory to scan. Defaults to VJ_RUN_CACHE_DIR or .vj-run-cache.",
    )
    return parser.parse_args()


def resolve_path(path: str) -> str:
    return str(Path(path).resolve())


def find_manifest(cache_dir: Path, entry_path: str) -> Path:
    manifests = sorted(
        cache_dir.glob("*/entry.manifest"), key=lambda path: path.stat().st_mtime, reverse=True
    )
    entry_prefix = f"dep\t{entry_path}\t"
    for manifest_path in manifests:
        with manifest_path.open("r", encoding="utf-8") as handle:
            for raw_line in handle:
                if raw_line.startswith(entry_prefix):
                    return manifest_path
    raise FileNotFoundError(
        f"no run-cache manifest in {cache_dir} records entry dependency {entry_path}"
    )


def load_reverse_dependents(manifest_path: Path) -> dict[str, set[str]]:
    reverse_dependents: dict[str, set[str]] = defaultdict(set)
    with manifest_path.open("r", encoding="utf-8") as handle:
        for raw_line in handle:
            line = raw_line.rstrip("\r\n")
            parts = line.split("\t")
            if len(parts) != 3 or parts[0] != "rdep":
                continue
            reverse_dependents[parts[1]].add(parts[2])
    return reverse_dependents


def main() -> int:
    args = parse_args()
    cache_dir = Path(args.cache_dir).resolve()
    if not cache_dir.is_dir():
        print(f"cache directory not found: {cache_dir}", file=sys.stderr)
        return 1

    entry_path = resolve_path(args.entry)
    module_path = resolve_path(args.module)
    expected = {resolve_path(path) for path in args.expected_dependents}

    manifest_path = find_manifest(cache_dir, entry_path)
    reverse_dependents = load_reverse_dependents(manifest_path)
    actual = reverse_dependents.get(module_path, set())

    print(f"manifest: {manifest_path}")
    print(f"module: {module_path}")
    print("persisted reverse dependents:")
    for dependent_path in sorted(actual):
        print(dependent_path)

    if actual != expected:
        missing = sorted(expected - actual)
        extra = sorted(actual - expected)
        if missing:
            print("missing:", *missing, sep="\n", file=sys.stderr)
        if extra:
            print("extra:", *extra, sep="\n", file=sys.stderr)
        return 1

    return 0


if __name__ == "__main__":
    sys.exit(main())
