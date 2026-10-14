#!/usr/bin/env python3

import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path


REQUIRED_FILES = [
    "testModuleDiamondImport.vj",
    "diamondEntry.vj",
    "diamondLeaf.vj",
    "diamondLeft.vj",
    "diamondRight.vj",
]

INCREMENTAL_STATS_RE = re.compile(
    r"Incremental run stats \(changed_modules=(.*), dirty_closure_size=(\d+), "
    r"rebuilt_modules=(\d+), reused_modules=(\d+), relink_result=([^)]+)\)"
)


def copy_fixture_tree(src_dir: Path, dst_dir: Path) -> None:
    dst_dir.mkdir(parents=True, exist_ok=True)
    for name in REQUIRED_FILES:
        shutil.copy2(src_dir / name, dst_dir / name)


def run_vj(binary: Path, entry_path: Path, cache_dir: Path) -> subprocess.CompletedProcess[str]:
    env = os.environ.copy()
    env["VJ_STDLIB_SEMANTIC_PACK"] = str(cache_dir.parent / "missing-semantic-pack.vjsi")
    env["VJ_STDLIB_MODULE_PACK_DIR"] = str(cache_dir.parent / "missing-module-pack")
    env["VJ_RUN_CACHE_DIR"] = str(cache_dir)
    return subprocess.run(
        [str(binary), "run", str(entry_path)],
        check=True,
        capture_output=True,
        text=True,
        env=env,
    )


def wait_for_background_prewarm(cache_dir: Path) -> None:
    deadline = time.monotonic() + 60.0
    lock_path: Path | None = None
    while time.monotonic() < deadline:
        if not cache_dir.exists():
            time.sleep(0.01)
            continue
        cache_entries = [path for path in cache_dir.iterdir() if path.is_dir()]
        lock_candidates = [path / ".prewarm.lock" for path in cache_entries]
        active_lock = next((path for path in lock_candidates if path.exists()), None)
        if active_lock is None:
            return
        lock_path = active_lock
        time.sleep(0.01)
    if lock_path is not None and lock_path.exists():
        raise RuntimeError(f"background module prewarm did not finish: {lock_path}")


def parse_incremental_stats(stdout: str) -> tuple[str, int, int, int, str]:
    match = INCREMENTAL_STATS_RE.search(stdout)
    if not match:
        raise RuntimeError(
            "run output did not report Stage12.2 incremental run statistics:\n" + stdout
        )
    return (
        match.group(1),
        int(match.group(2)),
        int(match.group(3)),
        int(match.group(4)),
        match.group(5),
    )


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    binary = Path(os.environ["VJ_ARTIFACT_ROOT"]) / "bin/vj"
    fixture_dir = repo_root / "tests/module/workstream2"

    if not binary.exists():
        print(f"missing binary: {binary}", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="stage12_2_stats_") as tmpdir:
        tmp_root = Path(tmpdir)
        fixture_copy = tmp_root / "fixture"
        cache_dir = tmp_root / "cache"
        copy_fixture_tree(fixture_dir, fixture_copy)

        entry_path = fixture_copy / "testModuleDiamondImport.vj"
        leaf_path = fixture_copy / "diamondLeaf.vj"

        first = run_vj(binary, entry_path, cache_dir)
        if first.returncode != 0:
            raise RuntimeError("initial vj run did not complete successfully")

        # Direct runs publish the executable entry immediately and seed the
        # per-module baseline in a detached compiler. Establish the baseline
        # before editing the fixture so this check measures incremental reuse,
        # rather than racing the intentionally asynchronous first-run seed.
        wait_for_background_prewarm(cache_dir)

        original_source = leaf_path.read_text(encoding="utf-8")
        leaf_path.write_text(
            original_source.replace(
                "export func sharedValue() -> int {\n    return 10;\n}\n",
                "export func sharedValue() -> int {\n    let base = 9;\n    return base + 1;\n}\n",
            ),
            encoding="utf-8",
        )

        second = run_vj(binary, entry_path, cache_dir)
        changed_modules, dirty_closure_size, rebuilt_modules, reused_modules, relink_result = (
            parse_incremental_stats(second.stdout)
        )

        expected_leaf = str(leaf_path.resolve())
        if changed_modules != expected_leaf:
            raise RuntimeError(
                "expected incremental stats to report the edited leaf module as the changed "
                f"module, got: {changed_modules}"
            )
        if dirty_closure_size != 1 or rebuilt_modules != 1 or reused_modules != 4:
            raise RuntimeError(
                "expected leaf edit stats dirty_closure_size=1 rebuilt_modules=1 "
                f"reused_modules=4, got dirty_closure_size={dirty_closure_size} "
                f"rebuilt_modules={rebuilt_modules} reused_modules={reused_modules}"
            )
        if relink_result != "rewritten":
            raise RuntimeError(
                f"expected relink_result=rewritten after incremental relink, got {relink_result}"
            )
        if "Phase 3: Generating" in second.stdout or "Phase 4: Generating" in second.stdout:
            raise RuntimeError("leaf edit unexpectedly fell back to whole-entry code generation")
        if second.returncode != 0:
            raise RuntimeError("incremental vj run did not complete successfully")

        native = tmp_root / "native"
        native_environment = os.environ.copy()
        native_environment.pop("VJ_RUN_CACHE", None)
        native_environment["VJ_RUN_CACHE_DIR"] = str(cache_dir)
        native_build = subprocess.run(
            [str(binary), "build", str(entry_path), "--emit", "exe", "--no-cache", "-o", str(native)],
            check=False,
            capture_output=True,
            text=True,
            env=native_environment,
        )
        if native_build.returncode != 0:
            raise RuntimeError(f"native parity build failed:\n{native_build.stdout}\n{native_build.stderr}")
        native_run = subprocess.run(
            [str(native)], check=False, capture_output=True, text=True, env=native_environment
        )
        if native_run.returncode != 0:
            raise RuntimeError(f"native parity run failed:\n{native_run.stdout}\n{native_run.stderr}")

        print(
            "verified Stage12.2 incremental run stats for a leaf edit: "
            f"changed={changed_modules} dirty_closure_size={dirty_closure_size} "
            f"rebuilt_modules={rebuilt_modules} reused_modules={reused_modules} "
            f"relink_result={relink_result}; native_rc={native_run.returncode}"
        )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
