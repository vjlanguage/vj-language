#!/usr/bin/env python3
"""Write every tracked and nonignored Markdown file with its repository scope."""
import csv
import os
from pathlib import Path
import subprocess
import sys



def classify(path: Path) -> str:
    parts = set(path.parts)
    if "evidence" in parts:
        return "captured evidence snapshot"
    if "node_modules" in parts or "vendor" in parts or "third_party" in parts:
        return "vendored dependency"
    if "zig-out" in parts or "build" in parts:
        return "generated or build output"
    return "maintained repository documentation"


def main() -> None:
    root = Path.cwd()
    target = Path(sys.argv[1])
    paths = subprocess.check_output(
        ["git", "ls-files", "--cached", "--others", "--exclude-standard", "-z", "--", "*.md"]
    ).decode().split("\0")
    selected = {Path(path) for path in paths if path and Path(path).is_file()}
    evidence = root / "docs/plan/evidence"
    if evidence.is_dir():
        for directory, subdirectories, filenames in os.walk(evidence, followlinks=False):
            subdirectories[:] = [name for name in subdirectories if name not in {".git", "node_modules"}]
            selected.update(
                Path(directory).relative_to(root) / name
                for name in filenames
                if name.lower().endswith(".md")
            )
    with target.open("w", newline="") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(("path", "bytes", "classification"))
        for path in sorted(selected):
            writer.writerow((path.as_posix(), os.path.getsize(root / path), classify(path)))


if __name__ == "__main__":
    main()
