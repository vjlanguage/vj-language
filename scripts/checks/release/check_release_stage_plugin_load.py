#!/usr/bin/env python3
"""Validate the unified staged runtime without a split plugin/core ABI."""

from __future__ import annotations

from pathlib import Path
import subprocess
import sys


def main() -> int:
    if len(sys.argv) != 2:
        print(f"usage: {sys.argv[0]} <release-stage-root>", file=sys.stderr)
        return 2
    root = Path(sys.argv[1]).resolve()
    vj = root / "bin/vj"
    if not vj.is_file() or not vj.stat().st_mode & 0o111:
        print(f"missing staged vj executable: {vj}", file=sys.stderr)
        return 1
    if any(root.glob("lib/libvj_core.*")) or any(root.glob("lib/vj/libvj_network_backend.*")):
        print("split core/network plugin artifacts must not be staged", file=sys.stderr)
        return 1
    probe = root / ".release-plugin-probe.vj"
    probe.write_text("func main() -> int { return 0; }\n", encoding="utf-8")
    try:
        result = subprocess.run([str(vj), "run", str(probe)], capture_output=True, text=True)
    finally:
        probe.unlink(missing_ok=True)
    if result.returncode != 0:
        print(result.stderr, file=sys.stderr, end="")
        return result.returncode
    print(f"release unified runtime load passed: {vj}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
