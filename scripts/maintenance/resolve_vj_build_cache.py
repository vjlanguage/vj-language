#!/usr/bin/env python3
"""Resolve persistent Zig cache roots for one complete target/build identity."""

from __future__ import annotations

import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
from typing import Sequence


BUILD_ENVIRONMENT_KEYS = (
    "CC", "CXX", "AR", "CFLAGS", "CXXFLAGS", "CPPFLAGS", "LDFLAGS",
    "ZIG_LIBC", "VJ_DIRECT_CXX_COMPILER", "VJ_DIRECT_AR", "VJ_DIRECT_RANLIB", "VJ_LLVM_BINDIR",
    "VJ_ARTIFACT_CONFIGURATION",
)


def host_target(zig: str) -> str:
    result = subprocess.run([zig, "env"], check=True, capture_output=True, text=True)
    match = re.search(r'^\s*\.target\s*=\s*"([^"]+)"\s*,?$', result.stdout, re.MULTILINE)
    if not match:
        raise ValueError("zig env output has no target triple")
    return match.group(1)


def build_identity(zig: str, arguments: Sequence[str], environment: dict[str, str]) -> tuple[str, str]:
    target = None
    options: list[str] = []
    args = list(arguments)
    index = 0
    while index < len(args):
        value = args[index]
        if value.startswith("-Dtarget="):
            target = value.split("=", 1)[1]
        elif value == "-Dtarget" and index + 1 < len(args):
            index += 1
            target = args[index]
        if value.startswith("-D"):
            options.append(value)
        index += 1
    resolved_target = host_target(zig) if not target or target == "native" else target
    arch = resolved_target.split("-", 1)[0]
    os_name = resolved_target.split("-", 2)[1] if "-" in resolved_target else "unknown-os"
    zig_executable = shutil.which(zig) or str(Path(zig).expanduser().resolve())
    version = subprocess.run([zig, "version"], check=True, capture_output=True, text=True).stdout.strip()
    identity = {
        "target": resolved_target,
        "zigExecutable": str(Path(zig_executable).resolve()),
        "zigVersion": version,
        "buildOptions": sorted(options),
        "toolchainEnvironment": {key: environment.get(key) for key in BUILD_ENVIRONMENT_KEYS},
    }
    fingerprint = hashlib.sha256(json.dumps(identity, sort_keys=True, separators=(",", ":")).encode()).hexdigest()[:20]
    label = "".join(character if character.isalnum() or character in "-_" else "-"
                    for character in f"{arch}-{os_name}")
    return resolved_target, f"{label}-{fingerprint}"


def resolve_roots(repository: Path, identity: str, environment: dict[str, str]) \
        -> tuple[Path, Path, Path, Path, Path | None]:
    mode = environment.get("VJ_ZIG_CACHE_MODE", "persistent")
    if mode not in {"persistent", "ephemeral"}:
        raise ValueError("VJ_ZIG_CACHE_MODE must be persistent or ephemeral")
    temporary_root: Path | None = None
    if mode == "ephemeral":
        temporary_root = Path(tempfile.mkdtemp(prefix="vj-zig-cache.",
                                               dir=environment.get("TMPDIR") or None)).resolve()
        local_base = temporary_root / "local"
        global_base = temporary_root / "global"
    else:
        local_base = Path(environment.get("ZIG_LOCAL_CACHE_DIR", repository / ".zig-cache")).expanduser()
        global_base = Path(environment.get("ZIG_GLOBAL_CACHE_DIR", repository / ".zig-cache" / "global")).expanduser()
    local_base = local_base.resolve()
    global_base = global_base.resolve()
    return (local_base / "targets" / identity,
            global_base / "targets" / identity,
            local_base,
            global_base,
            temporary_root)


def main() -> int:
    try:
        separator = sys.argv.index("--")
    except ValueError:
        print("usage: resolve_vj_build_cache.py -- zig-executable build-args...", file=sys.stderr)
        return 2
    args = sys.argv[separator + 1:]
    if not args:
        print("resolve_vj_build_cache.py: missing Zig build command", file=sys.stderr)
        return 2
    zig, *build_args = args
    repository = Path.cwd().resolve()
    environment = dict(os.environ)
    temporary_root: Path | None = None
    try:
        target, identity = build_identity(zig, build_args, environment)
        local_root, global_root, local_base, global_base, temporary_root = resolve_roots(
            repository, identity, environment)
        local_root.mkdir(parents=True, exist_ok=True)
        global_root.mkdir(parents=True, exist_ok=True)
    except (OSError, KeyError, ValueError, json.JSONDecodeError, subprocess.SubprocessError) as error:
        if temporary_root is not None:
            shutil.rmtree(temporary_root, ignore_errors=True)
        print(f"resolve_vj_build_cache.py: cannot determine isolated target cache ({error})", file=sys.stderr)
        return 2
    print(f"{target}\t{identity}\t{local_root}\t{global_root}\t{local_base}\t{global_base}\t"
          f"{temporary_root or ''}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
