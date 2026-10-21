#!/usr/bin/env python3
"""Derive platform linker export maps from the supported VJ C ABI manifest."""
from __future__ import annotations

import argparse
from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[2]
DEFAULT_MANIFEST = ROOT / "docs/design/vj-public-abi-exports-2026-10-21.txt"
SYMBOL = re.compile(r"vj_[A-Za-z0-9_]+\Z")


def read_manifest(path: Path) -> list[str]:
    names = [line.strip() for line in path.read_text(encoding="utf-8").splitlines()
             if line.strip() and not line.lstrip().startswith("#")]
    if len(names) != len(set(names)):
        raise ValueError("manifest contains duplicate symbols")
    invalid = [name for name in names if not SYMBOL.fullmatch(name)]
    if invalid:
        raise ValueError(f"manifest contains invalid symbols: {invalid}")
    if names != sorted(names):
        raise ValueError("manifest must be sorted")
    return names


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--manifest", type=Path, default=DEFAULT_MANIFEST)
    parser.add_argument("--output-dir", type=Path, required=True)
    args = parser.parse_args()
    names = read_manifest(args.manifest.resolve(strict=True))
    output = args.output_dir.resolve()
    output.mkdir(parents=True, exist_ok=True)

    (output / "vj_public_abi.macos.exports").write_text(
        "\n".join(f"_{name}" for name in names) + "\n", encoding="utf-8")
    (output / "vj_public_abi.elf.map").write_text(
        "VJ_1 {\n  global:\n" +
        "".join(f"    {name};\n" for name in names) +
        "  local:\n    *;\n};\n", encoding="utf-8")
    (output / "vj_public_abi.windows.def").write_text(
        "LIBRARY vj\nEXPORTS\n" +
        "\n".join(f"    {name}" for name in names) + "\n", encoding="utf-8")
    print(f"generated {len(names)} exports in {output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
