#!/usr/bin/env python3
"""Apply only Zig cache settings from the repository environment file."""

from __future__ import annotations

import os
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/env"))
from env_file import load_env  # noqa: E402

CACHE_KEYS = ("VJ_ZIG_CACHE_MODE", "VJ_ZIG_CACHE_ARCH_SOFT_LIMIT_KB",
              "VJ_ZIG_CACHE_ARCH_HARD_LIMIT_KB", "VJ_BUILD_AUTO_PRUNE")


def build_environment(path: Path, environment: dict[str, str]) -> dict[str, str]:
    defaults: dict[str, str] = {}
    load_env(path, environment=defaults)
    result = environment.copy()
    for key in CACHE_KEYS:
        if key in defaults:
            result.setdefault(key, defaults[key])
    return result


if __name__ == "__main__":
    try:
        environment = build_environment(ROOT / ".env", dict(os.environ))
        os.execvpe("bash", ["bash", sys.argv[1], "--vj-cache-env-loaded", *sys.argv[2:]], environment)
    except (OSError, ValueError, UnicodeError) as error:
        print(f"vj_build: cannot load cache configuration: {error}", file=sys.stderr)
        sys.exit(1)
