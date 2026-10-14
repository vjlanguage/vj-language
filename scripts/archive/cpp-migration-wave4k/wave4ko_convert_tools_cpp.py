#!/usr/bin/env python3
"""Wave 4ko: convert tools/*.c -> .cpp."""

from __future__ import annotations

import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "tools"

sys.path.insert(0, str(ROOT / "scripts"))
from wave4kl_convert_project_cpp import convert_file  # noqa: E402


def main() -> None:
    targets = sorted(TOOLS.glob("*.c"))
    print(f"Converting {len(targets)} tool files...")
    for c_path in targets:
        convert_file(c_path)
    print("Done")


if __name__ == "__main__":
    main()
