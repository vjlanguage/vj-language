#!/usr/bin/env python3
"""Prove source edits reuse the stable run-cache namespace and clean modules."""

from __future__ import annotations

import os
from pathlib import Path
import re
import subprocess
import tempfile


SUMMARY = re.compile(r"reused=(\d+), rebuilt=(\d+)")


def prepare(binary: Path, entry: Path, cache_root: Path) -> tuple[int, int, str]:
    environment = os.environ.copy()
    environment["VJ_RUN_CACHE_DIR"] = str(cache_root)
    result = subprocess.run(
        [str(binary), "run", "--prepare-module-cache", str(entry)],
        cwd=entry.parent,
        env=environment,
        capture_output=True,
        text=True,
        check=False,
    )
    output = result.stdout + result.stderr
    if result.returncode != 0:
        raise RuntimeError(f"module-cache preparation failed:\n{output}")
    matches = SUMMARY.findall(output)
    if not matches:
        raise RuntimeError(f"module-cache summary missing:\n{output}")
    reused, rebuilt = (int(value) for value in matches[-1])
    return reused, rebuilt, output


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT", "")
    binary = Path(artifact_root) / "bin/vj"
    if not binary.is_file():
        raise SystemExit("VJ_ARTIFACT_ROOT/bin/vj is required")

    with tempfile.TemporaryDirectory(prefix="vj-run-cache-namespace-") as temporary:
        root = Path(temporary)
        package = root / "stdlib/demo"
        package.mkdir(parents=True)
        (root / "engine/vj/cpp/std").mkdir()
        (package / "leaf.vj").write_text(
            "export func portableValue() -> int { return 7; }\n",
            encoding="utf-8",
        )
        entry = root / "entry.vj"
        entry.write_text(
            'import { portableValue } from "demo/leaf";\n'
            "func main() -> int { return portableValue() == 7 ? 0 : 1; }\n",
            encoding="utf-8",
        )
        cache_root = root / "run-cache"

        reused_first, rebuilt_first, _ = prepare(binary, entry, cache_root)
        if (reused_first, rebuilt_first) != (0, 2):
            raise RuntimeError(
                "initial graph expected reused=0 rebuilt=2, got "
                f"reused={reused_first} rebuilt={rebuilt_first}"
            )
        entry_directories = sorted(path for path in cache_root.iterdir() if path.is_dir())
        if len(entry_directories) != 1:
            raise RuntimeError(
                f"expected one stable entry cache namespace, found {entry_directories}"
            )
        initial_namespace = entry_directories[0].name

        entry.write_text(
            'import { portableValue } from "demo/leaf";\n'
            "func main() -> int { return portableValue() == 8 ? 0 : 1; }\n",
            encoding="utf-8",
        )
        reused_changed, rebuilt_changed, changed_output = prepare(
            binary, entry, cache_root
        )
        current_directories = sorted(path for path in cache_root.iterdir() if path.is_dir())
        if len(current_directories) != 1 or current_directories[0].name != initial_namespace:
            raise RuntimeError(
                "entry content change created a new cache namespace instead of using "
                f"manifest validation: {current_directories}\n{changed_output}"
            )
        if (reused_changed, rebuilt_changed) != (1, 1):
            raise RuntimeError(
                "editing only the entry must reuse its unchanged dependency and rebuild "
                f"only the entry; got reused={reused_changed} rebuilt={rebuilt_changed}:\n"
                f"{changed_output}"
            )

    print("VJ run-cache namespace and entry-only invalidation: PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
