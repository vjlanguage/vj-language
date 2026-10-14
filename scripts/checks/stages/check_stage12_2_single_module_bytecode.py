#!/usr/bin/env python3

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path


REQUIRED_FILES = [
    "testModuleDiamondImport.vj",
    "diamondEntry.vj",
    "diamondLeaf.vj",
    "diamondLeft.vj",
    "diamondRight.vj",
]


def copy_fixture_tree(src_dir: Path, dst_dir: Path) -> None:
    dst_dir.mkdir(parents=True, exist_ok=True)
    for name in REQUIRED_FILES:
        shutil.copy2(src_dir / name, dst_dir / name)


def main() -> int:
    repo_root = Path(__file__).resolve().parent.parent.parent
    binary = Path(os.environ["VJ_ARTIFACT_ROOT"]) / "bin/vj"
    fixture_dir = repo_root / "tests/module/workstream2"

    if not binary.exists():
        print(f"missing binary: {binary}", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="stage12_2_single_module_") as tmpdir:
        tmp_root = Path(tmpdir)
        fixture_copy = tmp_root / "fixture"
        copy_fixture_tree(fixture_dir, fixture_copy)

        entry_path = fixture_copy / "testModuleDiamondImport.vj"
        leaf_path = fixture_copy / "diamondLeaf.vj"
        output_path = tmp_root / "diamondLeaf.vjbc"

        result = subprocess.run(
            [
                str(binary),
                "run",
                "--emit-module-bytecode",
                str(entry_path),
                str(leaf_path),
                str(output_path),
            ],
            check=True,
            capture_output=True,
            text=True,
        )

        if not output_path.is_file():
            raise RuntimeError(f"expected bytecode artifact {output_path} to exist")
        if output_path.stat().st_size == 0:
            raise RuntimeError(f"expected bytecode artifact {output_path} to be non-empty")

        stdout = result.stdout
        canonical_leaf = str(leaf_path.resolve())
        if "Phase 3: Generating single-module bytecode..." not in stdout:
            raise RuntimeError("single-module bytecode phase banner was not printed")
        if canonical_leaf not in stdout:
            raise RuntimeError(
                "single-module bytecode output did not report the canonical leaf module path"
            )
        if "Phase 4: Generating bytecode..." in stdout:
            raise RuntimeError("single-module compile unexpectedly fell back to whole-entry bytecode")
        if "Phase 5: Executing in VM..." in stdout:
            raise RuntimeError("single-module compile unexpectedly executed the entry program")

        print(
            "verified single-module bytecode compile for "
            f"{canonical_leaf} -> {output_path} without whole-entry bytecode generation"
        )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
