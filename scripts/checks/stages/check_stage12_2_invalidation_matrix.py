#!/usr/bin/env python3

import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path


DIAMOND_FILES = (
    "testModuleDiamondImport.vj",
    "diamondEntry.vj",
    "diamondLeaf.vj",
    "diamondLeft.vj",
    "diamondRight.vj",
)

STAGE_CHECKS = (
    "check_stage12_2_leaf_dirty_closure.py",
    "check_stage12_2_api_dirty_closure.py",
    "check_stage12_2_artifact_identity.py",
)


def copy_fixture(source: Path, destination: Path) -> None:
    destination.mkdir(parents=True, exist_ok=True)
    for name in DIAMOND_FILES:
        shutil.copy2(source / name, destination / name)


def run_vj(
    binary: Path,
    entry: Path,
    cache: Path,
    *,
    check: bool = True,
) -> subprocess.CompletedProcess[str]:
    environment = os.environ.copy()
    environment["VJ_RUN_CACHE_DIR"] = str(cache)
    environment["VJ_RUN_AUTO_IMAGE"] = "0"
    return subprocess.run(
        [str(binary), "run", "--prepare-module-cache", str(entry)],
        check=check,
        capture_output=True,
        text=True,
        env=environment,
    )


def cache_counts(stdout: str) -> tuple[int, int, int, int]:
    plan = re.search(r"Module cache plan: ready=\d+ changed=(\d+) dirty=(\d+)", stdout)
    cache = re.search(
        r"(?:Split images ready|Direct-run module cache ready|Module bytecode cache ready) "
        r"\(.*?reused=(\d+), rebuilt=(\d+)",
        stdout,
    )
    if not cache:
        cache = re.search(
            r"(?:Split images ready|Direct-run module cache ready|Module bytecode cache ready) "
            r"\(.*?rebuilt=(\d+), reused=(\d+)",
            stdout,
        )
    if not plan or not cache:
        raise RuntimeError(f"run output did not report invalidation statistics:\n{stdout}")
    if "reused=" in cache.group(0) and cache.group(0).find("reused=") < cache.group(0).find("rebuilt="):
        rebuilt, reused = int(cache.group(2)), int(cache.group(1))
    else:
        rebuilt, reused = int(cache.group(1)), int(cache.group(2))
    return int(plan.group(1)), int(plan.group(2)), rebuilt, reused


def run_focused_checks(repo: Path, artifact_root: str) -> None:
    for name in STAGE_CHECKS:
        result = subprocess.run(
            [sys.executable, str(repo / "scripts/checks/stages" / name)],
            check=False,
            capture_output=True,
            text=True,
            env={**os.environ, "VJ_ARTIFACT_ROOT": artifact_root},
        )
        if result.returncode != 0:
            raise RuntimeError(f"{name} failed:\n{result.stdout}{result.stderr}")


def runtime_dependency_invalidation(binary: Path, fixture_source: Path, root: Path) -> str:
    fixture = root / "runtime-fixture"
    cache = root / "runtime-cache"
    copy_fixture(fixture_source, fixture)
    entry = fixture / "testModuleDiamondImport.vj"
    first = run_vj(binary, entry, cache)
    _, first_dirty, first_rebuilt, _ = cache_counts(first.stdout)
    if first_dirty != 5 or first_rebuilt != 5:
        raise RuntimeError(
            f"runtime dependency setup did not compile the complete local graph: "
            f"dirty={first_dirty} rebuilt={first_rebuilt}"
        )

    runtime_root = root / "runtime-artifact"
    source_root = binary.parent.parent
    shutil.copytree(source_root, runtime_root)
    runtime_binary = runtime_root / "bin/vj"
    core_candidates = (runtime_root / "lib/libvj_core.dylib", runtime_root / "lib/libvj_core.a")
    core = next((candidate for candidate in core_candidates if candidate.is_file()), None)
    if core is None:
        raise RuntimeError(f"runtime core input is missing: {core_candidates}")
    core.write_bytes(core.read_bytes() + b"\nVJ runtime ABI invalidation probe\n")

    changed = run_vj(runtime_binary, entry, cache)
    changed_modules, dirty, rebuilt, reused = cache_counts(changed.stdout)
    if changed_modules != 5 or dirty != 5 or rebuilt != 5:
        raise RuntimeError(
            "runtime ABI/dependency input did not invalidate exactly the local graph: "
            f"changed={changed_modules} dirty={dirty} rebuilt={rebuilt} reused={reused}"
        )
    return f"runtime-core-input dirty={dirty} rebuilt={rebuilt} reused={reused}"


def deleted_module_rejection(binary: Path, fixture_source: Path, root: Path) -> str:
    fixture = root / "deleted-fixture"
    cache = root / "deleted-cache"
    copy_fixture(fixture_source, fixture)
    entry = fixture / "testModuleDiamondImport.vj"
    first = run_vj(binary, entry, cache)
    if first.returncode != 0:
        raise RuntimeError("deleted-module setup run failed")
    leaf = fixture / "diamondLeaf.vj"
    leaf.unlink()
    failed = run_vj(binary, entry, cache, check=False)
    combined = f"{failed.stdout}\n{failed.stderr}".lower()
    if failed.returncode == 0:
        raise RuntimeError("deleted imported module was accepted")
    if not any(
        token in combined
        for token in ("missing", "not found", "cannot open", "could not read module file", "resolve")
    ):
        raise RuntimeError(f"deleted imported module failed without an owning diagnostic:\n{combined}")
    if "rebuilt module cache" in failed.stdout.lower():
        raise RuntimeError("deleted imported module triggered a partial stale rebuild")
    return f"deleted-module returncode={failed.returncode} fail-closed"


def target_identity(binary: Path, fixture_source: Path, root: Path) -> str:
    fixture = root / "target-fixture"
    copy_fixture(fixture_source, fixture)
    entry = fixture / "testModuleDiamondImport.vj"
    host_output = root / "target-host.o"
    cross_output = root / "target-macos-x64.o"
    environment = os.environ.copy()
    environment["VJ_CACHE"] = str(root / "target-build-cache")

    host = subprocess.run(
        [str(binary), "build", str(entry), "--emit", "obj", "--target", "host", "-o", str(host_output)],
        check=False,
        capture_output=True,
        text=True,
        env=environment,
    )
    if host.returncode != 0 or not host_output.is_file():
        raise RuntimeError(f"host target object build failed:\n{host.stdout}{host.stderr}")

    cross = subprocess.run(
        [
            str(binary),
            "build",
            str(entry),
            "--emit",
            "obj",
            "--target",
            "macos-x64",
            "-o",
            str(cross_output),
        ],
        check=False,
        capture_output=True,
        text=True,
        env=environment,
    )
    if cross.returncode != 0 or not cross_output.is_file():
        raise RuntimeError(f"x86_64-macos target object build failed:\n{cross.stdout}{cross.stderr}")

    if "target=host" not in host.stdout or "target=macos-x64" not in cross.stdout:
        raise RuntimeError("native target selection was not reported by the owning build path")
    if host_output.read_bytes() == cross_output.read_bytes():
        raise RuntimeError("different native targets produced byte-identical object artifacts")
    return "native-target host!=macos-x64 object identity"


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT")
    if not artifact_root:
        print("VJ_ARTIFACT_ROOT is required", file=sys.stderr)
        return 1
    binary = Path(artifact_root) / "bin/vj"
    if not binary.is_file():
        print(f"missing binary: {binary}", file=sys.stderr)
        return 1

    repo = Path(__file__).resolve().parents[3]
    fixture_source = repo / "tests/module/workstream2"
    with tempfile.TemporaryDirectory(prefix="stage12_2_invalidation_matrix_") as temporary:
        root = Path(temporary)
        run_focused_checks(repo, artifact_root)
        runtime_result = runtime_dependency_invalidation(binary, fixture_source, root)
        deleted_result = deleted_module_rejection(binary, fixture_source, root)
        target_result = target_identity(binary, fixture_source, root)
        print(
            "verified P1-02 invalidation matrix: leaf/API/compiler identity gates passed; "
            f"{runtime_result}; {target_result}; {deleted_result}; VM/native evidence retained"
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
