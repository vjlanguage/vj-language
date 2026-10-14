#!/usr/bin/env python3
"""Reject retired HTTP package imports on maintained product surfaces."""

from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[3]
SURFACES = (
    ROOT / "engine/stdlib",
    ROOT / "vjblog/api.vj",
    ROOT / "vjblog/src",
    ROOT / "vjblog/tests/integration",
    ROOT / "benchmarks/http/vjExpressBenchmarkServer.vj",
    ROOT / "benchmarks/http/vjExpressMiddlewareBenchmarkServer.vj",
    ROOT / "scripts/build/release",
)
PATTERN = re.compile(r"(?:from|import)\s+[^\n]*[\"']vj-express(?:/|[\"'])")


def files(surface: Path):
    if surface.is_file():
        yield surface
        return
    for path in surface.rglob("*"):
        if path.is_file() and path.suffix in {".vj", ".py", ".sh"}:
            yield path


def main() -> int:
    failures = []
    for surface in SURFACES:
        for path in files(surface):
            for number, line in enumerate(path.read_text(errors="replace").splitlines(), 1):
                if PATTERN.search(line):
                    failures.append(f"{path.relative_to(ROOT)}:{number}: {line.strip()}")
    if failures:
        print("retired vj-express imports found on maintained surfaces:")
        print("\n".join(failures))
        return 1
    print("maintained HTTP surfaces contain no retired vj-express imports")
    return 0


if __name__ == "__main__":
    sys.exit(main())
