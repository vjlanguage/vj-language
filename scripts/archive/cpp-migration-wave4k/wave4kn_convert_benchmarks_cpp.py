#!/usr/bin/env python3
"""Wave 4kn: convert benchmarks/*.c -> .cpp."""

from __future__ import annotations

import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BENCH = ROOT / "benchmarks"

sys.path.insert(0, str(ROOT / "scripts"))
from wave4kl_convert_project_cpp import convert_file  # noqa: E402


def main() -> None:
    targets = sorted(BENCH.glob("*.c"))
    print(f"Converting {len(targets)} benchmark files...")
    for c_path in targets:
        convert_file(c_path)
    print("Done")


if __name__ == "__main__":
    main()
