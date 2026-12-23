#!/usr/bin/env python3
"""Check bounded binary std.fs reads in source and checked programs."""

import argparse
from pathlib import Path
import subprocess
import tempfile


def run(vj: Path, root: Path, *arguments: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [str(vj), *arguments], cwd=root, text=True, capture_output=True, check=False,
        timeout=120,
    )


def expect_failure(vj: Path, root: Path, source: Path, label: str) -> None:
    if run(vj, root, "run", "--no-env", str(source)).returncode == 0:
        raise AssertionError(f"{label} source read unexpectedly succeeded")
    program = root / f"{source.stem}.vjp"
    built = run(vj, root, "build", str(source), "--emit", "program", "-o", str(program))
    if built.returncode:
        raise AssertionError(f"{label} checked program build failed: {built.stderr}")
    if run(vj, root, "run", "--no-env", str(program)).returncode == 0:
        raise AssertionError(f"{label} checked read unexpectedly succeeded")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--vj", required=True, type=Path)
    args = parser.parse_args()
    vj = args.vj.resolve()
    with tempfile.TemporaryDirectory(prefix="vj-fs-read-bytes-") as temporary:
        root = Path(temporary)
        binary = root / "binary.dat"
        binary.write_bytes(bytes((0, 255, 128, 65)))
        source = root / "main.vj"
        source.write_text(
            'import fs from "std.fs"\n'
            'import bytes from "std.bytes"\n'
            'func main() -> int {\n'
            f'    let content = fs.readBytes("{binary}", 4)\n'
            '    assert(bytes.len(content) == 4, "binary length")\n'
            '    assert(bytes.at(content, 0) == 0, "NUL byte")\n'
            '    assert(bytes.at(content, 1) == 255, "non-UTF-8 byte")\n'
            '    assert(bytes.at(content, 2) == 128, "high byte")\n'
            '    return 0\n'
            '}\n'
        )
        source_run = run(vj, root, "run", "--no-env", str(source))
        if source_run.returncode:
            raise AssertionError(f"source byte read failed: {source_run.stderr}")
        program = root / "program.vjp"
        built = run(vj, root, "build", str(source), "--emit", "program", "-o", str(program))
        if built.returncode:
            raise AssertionError(f"checked byte read build failed: {built.stderr}")
        checked_run = run(vj, root, "run", "--no-env", str(program))
        if checked_run.returncode:
            raise AssertionError(f"checked byte read failed: {checked_run.stderr}")

        too_small = root / "too-small.vj"
        too_small.write_text(
            f'import fs from "std.fs"\nfunc main() -> int {{ fs.readBytes("{binary}", 3); return 0 }}\n'
        )
        expect_failure(vj, root, too_small, "oversized binary")
        directory = root / "directory"
        directory.mkdir()
        non_file = root / "non-file.vj"
        non_file.write_text(
            f'import fs from "std.fs"\nfunc main() -> int {{ fs.readBytes("{directory}", 4); return 0 }}\n'
        )
        expect_failure(vj, root, non_file, "directory")
    print("std.fs.readBytes preserves binary data and enforces its limit")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
