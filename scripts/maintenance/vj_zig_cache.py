#!/usr/bin/env python3
"""Bound target-isolated Zig caches used by guarded VJ builds."""

from __future__ import annotations

import argparse
import fcntl
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time


IDENTITY_PATTERN = re.compile(r"^.+-[0-9a-f]{20}$")
GIB = 1024 * 1024 * 1024
DEFAULT_ARCH_SOFT_LIMIT_KB = 4 * 1024 * 1024
DEFAULT_ARCH_HARD_LIMIT_KB = 6 * 1024 * 1024
MANAGED_ARCHITECTURES = {"aarch64", "x86_64"}


def architecture(identity: str) -> str:
    candidate = identity.split("-", 1)[0]
    return candidate if candidate in MANAGED_ARCHITECTURES else "unclassified"


def cache_bases(environment: dict[str, str]) -> list[Path]:
    repository = Path.cwd().resolve()
    values = [environment.get("VJ_ZIG_LOCAL_CACHE_BASE_DIR")
              or environment.get("ZIG_LOCAL_CACHE_DIR") or str(repository / ".zig-cache"),
              environment.get("VJ_ZIG_GLOBAL_CACHE_BASE_DIR")
              or environment.get("ZIG_GLOBAL_CACHE_DIR")
              or str(repository / ".zig-cache" / "global")]
    return sorted({Path(value).expanduser().resolve() for value in values if value})


def allocated_sizes(paths: list[Path]) -> dict[Path, int]:
    if not paths:
        return {}
    result = subprocess.run(["du", "-sk", *(str(path) for path in paths)],
                            check=True, capture_output=True, text=True, timeout=120)
    sizes: dict[Path, int] = {}
    for line in result.stdout.splitlines():
        size_text, separator, path_text = line.partition("\t")
        if not separator:
            fields = line.split(maxsplit=1)
            if len(fields) != 2:
                raise ValueError(f"unexpected du output: {line!r}")
            size_text, path_text = fields
        sizes[Path(path_text)] = int(size_text) * 1024
    missing = [path for path in paths if path not in sizes]
    if missing:
        raise ValueError(f"du omitted cache roots: {missing}")
    return sizes


def lock_path(base: Path, identity: str) -> Path:
    return base / ".vj-zig-cache-state" / f"{identity}.lock"


def open_lock(path: Path, *, exclusive: bool, nonblocking: bool = False) -> int:
    path.parent.mkdir(parents=True, exist_ok=True)
    descriptor = os.open(path, os.O_CREAT | os.O_RDWR, 0o600)
    operation = fcntl.LOCK_EX if exclusive else fcntl.LOCK_SH
    if nonblocking:
        operation |= fcntl.LOCK_NB
    try:
        fcntl.flock(descriptor, operation)
    except BaseException:
        os.close(descriptor)
        raise
    return descriptor


def touch_metadata(bases: list[Path], identity: str, target: str) -> None:
    now = time.time_ns()
    metadata = json.dumps({"schema": "vj-zig-cache/v1", "identity": identity,
                           "target": target, "lastUsedNs": now}, sort_keys=True) + "\n"
    for base in bases:
        cache_root = base / "targets" / identity
        if not cache_root.is_dir() or cache_root.is_symlink():
            continue
        state = base / ".vj-zig-cache-state"
        state.mkdir(parents=True, exist_ok=True)
        temporary = state / f"{identity}.{os.getpid()}.tmp"
        destination = state / f"{identity}.json"
        try:
            temporary.write_text(metadata, encoding="utf-8")
            os.replace(temporary, destination)
        except OSError:
            temporary.unlink(missing_ok=True)


def last_used(bases: list[Path], identity: str, roots: list[Path]) -> int:
    timestamps: list[int] = []
    for base in bases:
        metadata = base / ".vj-zig-cache-state" / f"{identity}.json"
        try:
            value = json.loads(metadata.read_text(encoding="utf-8"))
            timestamps.append(int(value["lastUsedNs"]))
        except (OSError, ValueError, KeyError, TypeError):
            pass
    if timestamps:
        return max(timestamps)
    return max((root.stat().st_mtime_ns for root in roots if root.exists()), default=0)


def candidate_roots(bases: list[Path]) -> dict[str, list[Path]]:
    candidates: dict[str, list[Path]] = {}
    for base in bases:
        targets = base / "targets"
        try:
            entries = list(os.scandir(targets))
        except (FileNotFoundError, NotADirectoryError, PermissionError):
            continue
        for entry in entries:
            if not IDENTITY_PATTERN.fullmatch(entry.name) or not entry.is_dir(follow_symlinks=False):
                continue
            if architecture(entry.name) == "unclassified":
                continue
            candidates.setdefault(entry.name, []).append(Path(entry.path))
    return candidates


def protected_roots(bases: list[Path], candidates: dict[str, list[Path]]) -> dict[str, list[Path]]:
    known = {root for roots in candidates.values() for root in roots}
    roots_by_arch: dict[str, list[Path]] = {}
    for base in bases:
        targets = base / "targets"
        try:
            entries = list(os.scandir(targets))
        except (FileNotFoundError, NotADirectoryError, PermissionError):
            continue
        for entry in entries:
            path = Path(entry.path)
            if path in known or path.is_symlink():
                continue
            if entry.is_dir(follow_symlinks=False):
                arch = architecture(entry.name)
                roots_by_arch.setdefault(arch, []).append(path)
    return roots_by_arch


def measure_sizes(candidates: dict[str, list[Path]], protected: dict[str, list[Path]]) \
        -> tuple[dict[str, int], dict[str, int]]:
    identity_roots = {identity: roots for identity, roots in candidates.items()}
    all_paths = [path for roots in identity_roots.values() for path in roots]
    protected_paths = [path for roots in protected.values() for path in roots]
    measured = allocated_sizes(all_paths + protected_paths)
    sizes = {identity: sum(measured[path] for path in roots)
             for identity, roots in identity_roots.items()}
    protected_sizes = {arch: sum(measured[path] for path in roots)
                       for arch, roots in protected.items()}
    return sizes, protected_sizes


def remove_identity(bases: list[Path], identity: str, roots: list[Path]) -> bool:
    descriptors: list[int] = []
    try:
        for base in bases:
            descriptors.append(open_lock(lock_path(base, identity), exclusive=True, nonblocking=True))
    except BlockingIOError:
        for descriptor in descriptors:
            os.close(descriptor)
        return False
    except OSError:
        for descriptor in descriptors:
            os.close(descriptor)
        return False
    try:
        # Refuse symlinks and remove only complete directories produced by the
        # target/configuration-specific resolver.
        for root in roots:
            if root.is_symlink() or not root.is_dir():
                continue
            shutil.rmtree(root)
        for base in bases:
            state = base / ".vj-zig-cache-state"
            (state / f"{identity}.json").unlink(missing_ok=True)
        return True
    except OSError as error:
        print(f"Zig cache: could not remove idle identity {identity}: {error}", file=sys.stderr)
        return False
    finally:
        for descriptor in descriptors:
            os.close(descriptor)


def prune(phase: str, environment: dict[str, str], *, check_only: bool = False) -> int:
    bases = cache_bases(environment)
    if not bases:
        return 0
    identity = environment.get("VJ_ZIG_CACHE_IDENTITY", "")
    target = environment.get("VJ_ZIG_TARGET_TRIPLE", "")
    if identity and IDENTITY_PATTERN.fullmatch(identity):
        touch_metadata(bases, identity, target)

    try:
        soft = int(environment.get("VJ_ZIG_CACHE_ARCH_SOFT_LIMIT_KB",
                                   str(DEFAULT_ARCH_SOFT_LIMIT_KB))) * 1024
        hard = int(environment.get("VJ_ZIG_CACHE_ARCH_HARD_LIMIT_KB",
                                   str(DEFAULT_ARCH_HARD_LIMIT_KB))) * 1024
        if soft <= 0 or hard < soft:
            raise ValueError("cache limits must satisfy 0 < soft <= hard")
    except ValueError as error:
        print(f"Zig cache: invalid storage budget ({error})", file=sys.stderr)
        return 2

    manager_descriptors: list[int] = []
    try:
        for base in bases:
            manager_descriptors.append(open_lock(base / ".vj-zig-cache-state" / "manager.lock",
                                                 exclusive=True))
        candidates = candidate_roots(bases)
        protected = protected_roots(bases, candidates)
        sizes, protected_sizes = measure_sizes(candidates, protected)
        groups = {architecture(key) for key in sizes} | set(protected)
        totals = {arch: protected_sizes.get(arch, 0) + sum(
            size for key, size in sizes.items() if architecture(key) == arch)
            for arch in groups}
        summary = ", ".join(f"{arch}={size / GIB:.2f} GiB" for arch, size in sorted(totals.items()))
        print(f"Zig target cache: {summary or 'empty'}; {len(sizes)} managed identities "
              f"(per-architecture soft {soft / GIB:.0f} GiB, hard {hard / GIB:.0f} GiB)")
        if "unclassified" in totals:
            print(f"Zig target cache: preserving {totals['unclassified'] / GIB:.2f} GiB in unclassified roots")
        if check_only:
            over_hard = [arch for arch, size in totals.items() if size > hard]
            if over_hard and phase == "before":
                print("Zig cache: refusing build; hard limit cannot be reclaimed while another build is active "
                      f"for: {', '.join(sorted(over_hard))}", file=sys.stderr)
                return 75
            return 0
        for arch in sorted(groups):
            if arch not in MANAGED_ARCHITECTURES:
                continue
            total = totals[arch]
            if total <= soft:
                continue
            ordered = sorted((key for key in candidates if architecture(key) == arch),
                             key=lambda key: last_used(bases, key, candidates[key]))
            for candidate in ordered:
                if candidate == identity:
                    continue
                if total <= soft:
                    break
                if remove_identity(bases, candidate, candidates[candidate]):
                    removed = sizes[candidate]
                    total = max(protected_sizes.get(arch, 0), total - removed)
                    print(f"Zig target cache: removed idle {arch} identity {candidate} "
                          f"({removed / GIB:.2f} GiB)")
            # The active identity is normally retained so a successful build
            # stays warm. If it alone leaves the target above the hard limit,
            # the post-build pass runs after its shared cache lock is released;
            # evict that complete identity rather than allowing unbounded
            # growth or deleting files from inside Zig's cache while compiling.
            if (phase == "after" and total > hard and identity in candidates
                    and architecture(identity) == arch):
                if remove_identity(bases, identity, candidates[identity]):
                    removed = sizes[identity]
                    total = max(protected_sizes.get(arch, 0), total - removed)
                    print(f"Zig target cache: removed oversized completed {arch} identity {identity} "
                          f"({removed / GIB:.2f} GiB)")
            if total > soft:
                print(f"Zig target cache: {arch} remains at {total / GIB:.2f} GiB; "
                      "active or locked caches were preserved")
            if total > hard:
                message = (f"{arch} cache remains above hard limit ({total / GIB:.2f} > "
                           f"{hard / GIB:.2f} GiB)")
                if phase == "before":
                    print(f"Zig cache: refusing build; {message}", file=sys.stderr)
                    return 75
                print(f"Zig cache: warning; {message}", file=sys.stderr)
        return 0
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f"Zig cache: unable to establish cache-manager lock ({error})", file=sys.stderr)
        return 75 if phase == "before" else 0
    finally:
        for descriptor in manager_descriptors:
            os.close(descriptor)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prune", choices=["prune"])
    parser.add_argument("--phase", choices=["before", "after", "maintenance"], default="maintenance")
    parser.add_argument("--check-only", action="store_true")
    arguments = parser.parse_args()
    return prune(arguments.phase, dict(os.environ), check_only=arguments.check_only)


if __name__ == "__main__":
    raise SystemExit(main())
