#!/usr/bin/env python3
"""Remove one build-owned install subtree before copying current inputs."""
from __future__ import annotations

import argparse
import shutil
from pathlib import Path


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, required=True)
    parser.add_argument("--relative", required=True)
    args = parser.parse_args()

    root = args.root.resolve(strict=False)
    relative = Path(args.relative)
    if relative.is_absolute() or ".." in relative.parts or not relative.parts:
        parser.error("relative install subtree must stay below the requested root")
    try:
        targets_index = root.parts.index("targets")
    except ValueError:
        parser.error("refusing to clean a non-canonical artifact root")
    # Accept the canonical product root and its one-level release target
    # child, both of which are used by the Zig graph:
    # .../zig-out/targets/<triple>/<variant>[/<release-target>].
    depth = len(root.parts) - targets_index - 1
    if targets_index == 0 or root.parts[targets_index - 1] != "zig-out" or depth not in (2, 3):
        parser.error("refusing to clean a non-canonical artifact root")
    subtree = root.joinpath(relative)
    if subtree == root or not subtree.is_relative_to(root):
        parser.error("install subtree escaped artifact root")
    if subtree.exists() or subtree.is_symlink():
        if subtree.is_symlink() or not subtree.is_dir():
            parser.error(f"refusing to remove non-directory install subtree: {subtree}")
        shutil.rmtree(subtree)


if __name__ == "__main__":
    main()
