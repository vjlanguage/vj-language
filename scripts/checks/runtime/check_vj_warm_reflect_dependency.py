#!/usr/bin/env python3
"""Check that an ordinary warm run preserves a standard-library dependency."""

from __future__ import annotations

import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time


SOURCE = """import reflect from "std.reflect"

func main() -> int {
    assert(reflect.typeId(42) > 0, "reflection capability must be registered")
    return 0
}

main()
"""


def main() -> int:
    if len(sys.argv) != 2:
        print(f"usage: {sys.argv[0]} /absolute/path/to/vj", file=sys.stderr)
        return 2
    binary = Path(sys.argv[1]).resolve()
    if not binary.is_file():
        print(f"missing VJ binary: {binary}", file=sys.stderr)
        return 2

    with tempfile.TemporaryDirectory(prefix="vj-capability-manifest-") as temporary:
        entry = Path(temporary) / "reflectCapability.vj"
        entry.write_text(SOURCE, encoding="utf-8")
        environment = os.environ.copy()
        environment.pop("VJ_STDLIB_CAPABILITIES", None)
        environment.pop("VJ_RUN_CACHE", None)
        environment.pop("VJ_RUN_USE_ADJACENT_ARTIFACT", None)
        environment["VJ_LAUNCHER_CACHE_DEBUG"] = "1"
        environment["VJ_RUN_CACHE_DEBUG"] = "1"
        captures: list[subprocess.CompletedProcess[str]] = []

        for attempt in range(4):
            if attempt == 2:
                cache_roots = list(Path(temporary).glob(".vj-run-cache/*"))
                deadline = time.monotonic() + 30.0
                while time.monotonic() < deadline:
                    if cache_roots and all(
                        (root / "entry.manifest").is_file()
                        and not (root / ".prewarm.lock").exists()
                        for root in cache_roots
                    ):
                        break
                    time.sleep(0.05)
                else:
                    print("background artifact producer did not complete", file=sys.stderr)
                    return 1
            run_environment = environment.copy()
            if attempt == 3:
                run_environment["VJ_RUN_USE_ADJACENT_ARTIFACT"] = "0"
            result = subprocess.run(
                [str(binary), "run", str(entry)],
                cwd=temporary,
                env=run_environment,
                text=True,
                capture_output=True,
                timeout=120,
                check=False,
            )
            captures.append(result)
            if result.returncode != 0:
                print(f"ordinary run {attempt + 1} failed", file=sys.stderr)
                for index, captured in enumerate(captures, start=1):
                    print(f"run {index} stdout:\n{captured.stdout}", file=sys.stderr)
                    print(f"run {index} stderr:\n{captured.stderr}", file=sys.stderr)
                for log in Path(temporary).glob(".vj-run-cache/*/module-prewarm.log"):
                    print(f"prewarm log {log}:\n{log.read_text(errors='replace')}",
                          file=sys.stderr)
                return 1
            if attempt >= 1 and not any(
                marker in result.stdout + result.stderr
                for marker in ("startup-image-hit", "Cache hit")
            ):
                print("second ordinary run did not select a reusable artifact", file=sys.stderr)
                print(result.stderr, file=sys.stderr)
                return 1

    print("Ordinary warm run preserved its reflection dependency.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
