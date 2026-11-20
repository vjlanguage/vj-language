#!/usr/bin/env python3
"""Safety tests for the build-owned install subtree cleaner."""
from __future__ import annotations

import subprocess
import sys
import tempfile
from pathlib import Path


SCRIPT = Path(__file__).with_name("clean_managed_install_subtree.py")


def run(root: Path, relative: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [sys.executable, str(SCRIPT), "--root", str(root), "--relative", relative],
        text=True,
        capture_output=True,
        check=False,
    )


def main() -> None:
    with tempfile.TemporaryDirectory() as temporary:
        base = Path(temporary) / "zig-out" / "targets" / "host" / "ReleaseFast"
        stale = base / "cpp-runtime" / "stdlib" / "vj-express"
        stale.mkdir(parents=True)
        (stale / "app.vj").write_text("retired\n")
        result = run(base, "cpp-runtime/stdlib")
        assert result.returncode == 0, result.stderr
        assert not stale.exists()

        stale.mkdir(parents=True)
        result = run(Path(temporary) / "targets" / "host" / "ReleaseFast", "cpp-runtime/stdlib")
        assert result.returncode != 0
        isolated = Path(temporary) / "vj-release-raw.A1b2C3" / "targets" / "host" / "ReleaseFast"
        stale_isolated = isolated / "cpp-runtime" / "stdlib" / "vj-express"
        stale_isolated.mkdir(parents=True)
        result = run(isolated, "cpp-runtime/stdlib")
        assert result.returncode == 0, result.stderr
        assert not stale_isolated.exists()
        nested = (Path(temporary) / "zig-out" / "targets" /
                  "vj-release-segmentfix.A1b2C3" / "targets" / "host" / "ReleaseFast" / "macos-aarch64")
        stale_nested = nested / "cpp-runtime" / "stdlib"
        stale_nested.mkdir(parents=True)
        result = run(nested, "cpp-runtime/stdlib")
        assert result.returncode == 0, result.stderr
        assert not stale_nested.exists()
        unsafe_nested = (Path(temporary) / "zig-out" / "targets" /
                         "unowned" / "targets" / "host" / "ReleaseFast")
        (unsafe_nested / "cpp-runtime" / "stdlib").mkdir(parents=True)
        assert run(unsafe_nested, "cpp-runtime/stdlib").returncode != 0
        result = run(base, "../outside")
        assert result.returncode != 0
        import shutil

        shutil.rmtree(base / "cpp-runtime" / "stdlib")
        (base / "cpp-runtime" / "stdlib").write_text("not a directory\n")
        result = run(base, "cpp-runtime/stdlib")
        assert result.returncode != 0
        (base / "cpp-runtime" / "stdlib").unlink()
        target = Path(temporary) / "outside-stdlib"
        target.mkdir()
        (base / "cpp-runtime" / "stdlib").symlink_to(target, target_is_directory=True)
        result = run(base, "cpp-runtime/stdlib")
        assert result.returncode != 0
        (base / "cpp-runtime" / "stdlib").unlink()
        (base / "cpp-runtime").rmdir()
        (target / "stdlib").mkdir()
        (base / "cpp-runtime").symlink_to(target, target_is_directory=True)
        result = run(base, "cpp-runtime/stdlib")
        assert result.returncode != 0
        assert (target / "stdlib").is_dir()


if __name__ == "__main__":
    main()
