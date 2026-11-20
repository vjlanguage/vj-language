#!/usr/bin/env python3
"""Verify that rebuilding a standard-library package does not import an installed pack."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
BUILDER = ROOT / "scripts/build/release/build_stdlib_package.py"


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("stdlib", type=Path)
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    stdlib = args.stdlib.resolve(strict=True)
    with tempfile.TemporaryDirectory(prefix="vj-stdlib-source-isolation-") as temporary:
        root = Path(temporary)
        old, current, output = (root / name for name in ("old", "current", "output"))
        for installation in (old, current):
            (installation / "bin").mkdir(parents=True)
            shutil.copy2(binary, installation / "bin/vj")
            shutil.copytree(stdlib, installation / "cpp-runtime/stdlib/std")
        output.mkdir()
        environment = os.environ.copy()
        for key in ("VJ_DISABLE_INSTALLED_PACKAGES", "VJ_STDLIB_SEMANTIC_PACK",
                    "VJ_STDLIB_SEMANTIC_PACK_FINGERPRINT", "VJ_BYTECODE_AGGREGATE_OUTPUT",
                    "VJ_ARTIFACT_ROOT", "VJ_STDLIB_PATH"):
            environment.pop(key, None)

        def build(installation: Path, destination: Path) -> None:
            subprocess.run(["python3", str(BUILDER), "--binary", str(installation / "bin/vj"),
                            "--stdlib-root", str(installation / "cpp-runtime/stdlib/std"),
                            "--output-root", str(destination)], cwd=ROOT, env=environment, check=True)

        build(old, old)
        shutil.copytree(old / "stdlib", current / "stdlib")
        prior = (current / "stdlib/stdlib.vjp").read_bytes()
        assert str(old / "cpp-runtime/stdlib/std").encode() in prior
        build(current, output)
        rebuilt = (output / "stdlib/stdlib.vjp").read_bytes()
        assert str(old / "cpp-runtime/stdlib/std").encode() not in rebuilt
        assert str(current / "cpp-runtime/stdlib/std").encode() in rebuilt
        print("standard-library package uses the selected source root")


if __name__ == "__main__":
    main()
