#!/usr/bin/env python3
"""Remove one build-owned install subtree before copying current inputs."""
from __future__ import annotations

import argparse
import re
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
    # A bounded experiment may use an explicit isolated prefix below
    # zig-out/targets; Zig then adds its own target/configuration namespace.
    # Admit only the named release-experiment shape, not arbitrary nested
    # directories which happen to contain a component called targets.
    if (targets_index > 0 and root.parts[targets_index - 1] == "zig-out" and
            len(root.parts) > targets_index + 2 and
            re.fullmatch(r"vj-release-[A-Za-z0-9-]+\.[A-Za-z0-9]+",
                         root.parts[targets_index + 1]) and
            root.parts[targets_index + 2] == "targets"):
        targets_index += 2
    # Accept the canonical product root and its one-level release target
    # child, both of which are used by the Zig graph:
    # .../zig-out/targets/<triple>/<variant>[/<release-target>].
    depth = len(root.parts) - targets_index - 1
    if targets_index == 0 or depth not in (2, 3):
        parser.error("refusing to clean a non-canonical artifact root")
    artifact_parent = root.parts[targets_index - 1]
    # Normal builds use the repository-owned zig-out namespace. The guarded
    # release validator intentionally supplies an isolated vj-release-raw.*
    # prefix, which is equally build-owned but must not be mistaken for an
    # arbitrary directory containing a targets tree.  The release validator
    # uses `raw`; focused debug runs use another explicit `vj-release-*`
    # namespace.
    if artifact_parent != "zig-out" and re.fullmatch(r"vj-release-[A-Za-z0-9-]+\.[A-Za-z0-9]+", artifact_parent) is None:
        parser.error("refusing to clean a non-canonical artifact root")
    subtree = root.joinpath(relative)
    if subtree == root or not subtree.is_relative_to(root):
        parser.error("install subtree escaped artifact root")
    current = root
    for part in relative.parts:
        current = current / part
        if current.is_symlink():
            parser.error(f"refusing to follow install subtree symlink: {current}")
    if subtree.exists() or subtree.is_symlink():
        if subtree.is_symlink() or not subtree.is_dir():
            parser.error(f"refusing to remove non-directory install subtree: {subtree}")
        shutil.rmtree(subtree)


if __name__ == "__main__":
    main()
