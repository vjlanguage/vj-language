#!/usr/bin/env python3

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path


REQUIRED_FILES = (
    "testModuleDiamondImport.vj",
    "diamondEntry.vj",
    "diamondLeaf.vj",
    "diamondLeft.vj",
    "diamondRight.vj",
)


def canonical(path: Path) -> str:
    return str(path.resolve())


def copy_fixture(source: Path, destination: Path) -> None:
    destination.mkdir(parents=True, exist_ok=True)
    for name in REQUIRED_FILES:
        shutil.copy2(source / name, destination / name)


def manifest(cache: Path) -> Path:
    candidates = sorted(cache.glob("*/entry.manifest"))
    if len(candidates) != 1:
        raise RuntimeError(f"expected one entry manifest, found {len(candidates)}")
    return candidates[0]


def persisted_edges(path: Path) -> tuple[set[tuple[str, str]], set[tuple[str, str]]]:
    direct: set[tuple[str, str]] = set()
    reverse: set[tuple[str, str]] = set()
    for raw_line in path.read_text(encoding="utf-8").splitlines():
        parts = raw_line.split("\t")
        if len(parts) != 3:
            continue
        if parts[0] == "edge":
            direct.add((parts[1], parts[2]))
        elif parts[0] == "rdep":
            reverse.add((parts[1], parts[2]))
    return direct, reverse


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    binary = Path(os.environ["VJ_ARTIFACT_ROOT"]) / "bin/vj"
    if not binary.is_file():
        print(f"missing binary: {binary}", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="stage12_2_import_edges_") as temporary:
        root = Path(temporary)
        fixture = root / "fixture"
        cache = root / "cache"
        native = root / "native-entry"
        copy_fixture(repo_root / "tests/module/workstream2", fixture)
        entry = fixture / "testModuleDiamondImport.vj"
        diamond_entry = fixture / "diamondEntry.vj"
        leaf = fixture / "diamondLeaf.vj"
        left = fixture / "diamondLeft.vj"
        right = fixture / "diamondRight.vj"

        environment = {**os.environ, "VJ_RUN_CACHE_DIR": str(cache)}
        vm_run = subprocess.run(
            [str(binary), "run", str(entry)],
            cwd=repo_root,
            env=environment,
            check=False,
            capture_output=True,
            text=True,
        )
        if vm_run.returncode != 0:
            raise RuntimeError(f"VM graph fixture failed:\n{vm_run.stdout}{vm_run.stderr}")

        direct, reverse = persisted_edges(manifest(cache))
        expected_direct = {
            (canonical(entry), canonical(diamond_entry)),
            (canonical(diamond_entry), canonical(left)),
            (canonical(diamond_entry), canonical(right)),
            (canonical(left), canonical(leaf)),
            (canonical(right), canonical(leaf)),
        }
        expected_reverse = {
            (canonical(diamond_entry), canonical(entry)),
            (canonical(left), canonical(diamond_entry)),
            (canonical(right), canonical(diamond_entry)),
            (canonical(leaf), canonical(left)),
            (canonical(leaf), canonical(right)),
        }
        if direct != expected_direct:
            raise RuntimeError(
                f"persisted direct-import graph mismatch: missing={expected_direct - direct} "
                f"extra={direct - expected_direct}"
            )
        if reverse != expected_reverse:
            raise RuntimeError(
                f"persisted reverse-dependency graph mismatch: missing={expected_reverse - reverse} "
                f"extra={reverse - expected_reverse}"
            )
        if (canonical(entry), canonical(leaf)) in direct:
            raise RuntimeError("manifest persisted an invalid transitive entry-to-leaf edge")

        native_build = subprocess.run(
            [str(binary), "build", str(entry), "--emit", "exe", "-o", str(native)],
            cwd=repo_root,
            env=environment,
            check=False,
            capture_output=True,
            text=True,
        )
        if native_build.returncode != 0 or not native.is_file():
            raise RuntimeError(
                f"native graph fixture failed:\n{native_build.stdout}{native_build.stderr}"
            )
        native_run = subprocess.run([str(native)], cwd=repo_root, check=False, capture_output=True, text=True)
        if native_run.returncode != 0:
            raise RuntimeError(f"native graph fixture failed:\n{native_run.stdout}{native_run.stderr}")

        print(
            "stage12.2 persisted import graph: PASS "
            f"vm=0 native=0 direct_edges={len(direct)} reverse_edges={len(reverse)}"
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
