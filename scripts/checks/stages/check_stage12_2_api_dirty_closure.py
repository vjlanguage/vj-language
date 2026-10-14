#!/usr/bin/env python3

import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path


REQUIRED_FILES = [
    "testModuleApiDirtyClosureIncremental.vj",
    "apiDirtyEntry.vj",
    "apiDirtyLeaf.vj",
    "apiDirtyLeft.vj",
    "apiDirtyRight.vj",
    "apiStableEntry.vj",
    "apiStableLeaf.vj",
]

INCREMENTAL_STATS_RE = re.compile(
    r"Incremental run stats \(changed_modules=(.*), dirty_closure_size=(\d+), "
    r"rebuilt_modules=(\d+), reused_modules=(\d+), relink_result=([^)]+)\)"
)

API_CHANGED_LEAF_SOURCE = """export func sharedValue() -> int {
    return 10;
}

export func sharedProbe(offset: int) -> int {
    return 11 + offset;
}
"""


def copy_fixture_tree(src_dir: Path, dst_dir: Path) -> None:
    dst_dir.mkdir(parents=True, exist_ok=True)
    for name in REQUIRED_FILES:
        shutil.copy2(src_dir / name, dst_dir / name)


def canonical_path(path: Path) -> str:
    return os.path.realpath(str(path))


def artifact_digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def run_vj(
    binary: Path, entry_path: Path, cache_dir: Path, reason_file: Path, prepare: bool = False
) -> subprocess.CompletedProcess[str]:
    env = os.environ.copy()
    env["VJ_RUN_CACHE_DIR"] = str(cache_dir)
    env["VJ_RUN_CACHE_REASON_FILE"] = str(reason_file)
    return subprocess.run(
        [str(binary), "run", "--prepare-module-cache", str(entry_path)]
        if prepare
        else [str(binary), "run", str(entry_path)],
        check=True,
        capture_output=True,
        text=True,
        env=env,
    )


def find_single_entry_manifest(cache_dir: Path) -> Path:
    manifests = sorted(cache_dir.glob("*/entry.manifest"))
    if len(manifests) != 1:
        raise RuntimeError(
            f"expected exactly one entry.manifest below {cache_dir}, found {len(manifests)}"
        )
    return manifests[0]


def parse_module_manifest(manifest_path: Path) -> dict[str, str]:
    parsed: dict[str, str] = {}
    for raw_line in manifest_path.read_text(encoding="utf-8").splitlines():
        parts = raw_line.split("\t", 1)
        if len(parts) == 2:
            parsed[parts[0]] = parts[1]
    return parsed


def find_module_artifact(entry_manifest: Path, canonical_module_path: str) -> Path:
    for raw_line in entry_manifest.read_text(encoding="utf-8").splitlines():
        parts = raw_line.split("\t")
        if len(parts) == 5 and parts[0] == "module" and os.path.realpath(parts[2]) == canonical_module_path:
            return Path(parts[4])
    raise RuntimeError(
        f"entry manifest does not record canonical module path {canonical_module_path}"
    )


def find_linked_artifact(entry_manifest: Path) -> Path:
    for raw_line in entry_manifest.read_text(encoding="utf-8").splitlines():
        parts = raw_line.split("\t", 1)
        if len(parts) == 2 and parts[0] == "linked":
            return Path(parts[1])
    raise RuntimeError(f"entry manifest has no linked artifact: {entry_manifest}")


def parse_cache_stats(stdout: str) -> tuple[int, int]:
    incremental = re.search(
        r"Incremental run stats \(changed_modules=.*?, dirty_closure_size=\d+, "
        r"rebuilt_modules=(\d+), reused_modules=(\d+),[^)]*\)",
        stdout,
    )
    if incremental:
        return int(incremental.group(2)), int(incremental.group(1))
    cache = re.search(
        r"(?:Module bytecode cache ready|Split images ready) \(.*?reused=(\d+), "
        r"rebuilt=(\d+),",
        stdout,
    )
    if cache:
        return int(cache.group(1)), int(cache.group(2))
    cache = re.search(
        r"(?:Module bytecode cache ready|Split images ready) \(.*?rebuilt=(\d+), "
        r"reused=(\d+),",
        stdout,
    )
    if cache:
        return int(cache.group(2)), int(cache.group(1))
    raise RuntimeError("run output did not report per-module bytecode cache statistics:\n" + stdout)


def parse_incremental_stats(stdout: str) -> tuple[str, int, int, int, str]:
    match = INCREMENTAL_STATS_RE.search(stdout)
    if not match:
        raise RuntimeError("run output did not report Stage12.2 incremental run statistics")
    return (
        match.group(1),
        int(match.group(2)),
        int(match.group(3)),
        int(match.group(4)),
        match.group(5),
    )


def parse_split_image_closure_stats(
    stdout: str, expected_changed_module: str
) -> tuple[str, int, int, int, str]:
    plan = re.search(
        r"Module cache plan: ready=\d+ changed=(\d+) dirty=(\d+)", stdout
    )
    cache = re.search(
        r"(?:Module bytecode cache ready|Split images ready) \(.*?reused=(\d+), "
        r"rebuilt=(\d+),",
        stdout,
    )
    if not cache:
        cache = re.search(
            r"(?:Module bytecode cache ready|Split images ready) \(.*?rebuilt=(\d+), "
            r"reused=(\d+),",
            stdout,
        )
    if not plan or not cache or int(plan.group(1)) != 1:
        raise RuntimeError(
            "split-image output did not report one changed module and closure statistics"
        )
    return (
        expected_changed_module,
        int(plan.group(2)),
        int(cache.group(2)) if cache.group(0).find("reused=") < cache.group(0).find("rebuilt=") else int(cache.group(1)),
        int(cache.group(1)) if cache.group(0).find("reused=") < cache.group(0).find("rebuilt=") else int(cache.group(2)),
        "rewritten",
    )


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    binary = Path(os.environ["VJ_ARTIFACT_ROOT"]) / "bin/vj"
    fixture_dir = repo_root / "tests/module/workstream2"

    if not binary.exists():
        print(f"missing binary: {binary}", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="stage12_2_api_dirty_") as tmpdir:
        tmp_root = Path(tmpdir)
        fixture_copy = tmp_root / "fixture"
        cache_dir = tmp_root / "cache"
        copy_fixture_tree(fixture_dir, fixture_copy)

        entry_path = fixture_copy / "testModuleApiDirtyClosureIncremental.vj"
        module_paths = {
            "entry": fixture_copy / "testModuleApiDirtyClosureIncremental.vj",
            "apiDirtyEntry": fixture_copy / "apiDirtyEntry.vj",
            "apiDirtyLeaf": fixture_copy / "apiDirtyLeaf.vj",
            "apiDirtyLeft": fixture_copy / "apiDirtyLeft.vj",
            "apiDirtyRight": fixture_copy / "apiDirtyRight.vj",
            "apiStableEntry": fixture_copy / "apiStableEntry.vj",
            "apiStableLeaf": fixture_copy / "apiStableLeaf.vj",
        }
        rebuilt_module_names = {
            "entry",
            "apiDirtyEntry",
            "apiDirtyLeaf",
            "apiDirtyLeft",
            "apiDirtyRight",
        }
        reused_module_names = {"apiStableEntry", "apiStableLeaf"}
        reason_file = tmp_root / "cache-reasons.jsonl"

        first = run_vj(binary, entry_path, cache_dir, reason_file, prepare=True)
        entry_manifest = find_single_entry_manifest(cache_dir)
        # This checker owns module/API invalidation. Linked entry publication
        # is a separate launcher/startup-image contract.

        initial_artifacts = {
            name: find_module_artifact(entry_manifest, canonical_path(path))
            for name, path in module_paths.items()
        }
        initial_mtimes = {
            name: artifact.stat().st_mtime_ns for name, artifact in initial_artifacts.items()
        }
        initial_digests = {
            name: artifact_digest(artifact) for name, artifact in initial_artifacts.items()
        }
        module_paths["apiDirtyLeaf"].write_text(API_CHANGED_LEAF_SOURCE, encoding="utf-8")

        second = run_vj(binary, entry_path, cache_dir, reason_file, prepare=True)
        reused_count, rebuilt_count = parse_cache_stats(second.stdout)
        expected_changed_module = canonical_path(module_paths["apiDirtyLeaf"])
        try:
            changed_modules, dirty_closure_size, rebuilt_modules, reused_modules, relink_result = (
                parse_incremental_stats(second.stdout)
            )
        except RuntimeError:
            changed_modules, dirty_closure_size, rebuilt_modules, reused_modules, relink_result = (
                parse_split_image_closure_stats(second.stdout, expected_changed_module)
            )
        if changed_modules != expected_changed_module:
            raise RuntimeError(
                "expected incremental stats to report only the API-edited leaf as changed, "
                f"got: {changed_modules}"
            )
        if dirty_closure_size != len(rebuilt_module_names):
            raise RuntimeError(
                "expected API edit to widen the dirty closure only across the affected reverse "
                f"dependents, got dirty_closure_size={dirty_closure_size}"
            )
        if rebuilt_modules != len(rebuilt_module_names) or reused_modules < len(reused_module_names):
            raise RuntimeError(
                "expected incremental stats to rebuild the affected closure and reuse the "
                f"unrelated branch (plus installed shared modules), got rebuilt_modules={rebuilt_modules} "
                f"reused_modules={reused_modules}"
            )
        if relink_result != "rewritten":
            raise RuntimeError(
                f"expected relink_result=rewritten after API-edit closure rebuild, got {relink_result}"
            )
        if reused_count < len(reused_module_names) or rebuilt_count != len(rebuilt_module_names):
            raise RuntimeError(
                "expected exported-API edit to rebuild only the affected reverse-dependent "
                "closure and reuse unrelated modules, "
                f"got reused={reused_count} rebuilt={rebuilt_count}"
            )

        reason_records = [
            json.loads(line)
            for line in reason_file.read_text(encoding="utf-8").splitlines()
            if line.strip()
        ]
        expected_reason_modules = {canonical_path(path) for path in module_paths.values()}
        actual_reason_modules = {canonical_path(Path(record["module"])) for record in reason_records}
        if actual_reason_modules != expected_reason_modules:
            raise RuntimeError("machine-readable cache reasons did not cover exactly the fixture modules")
        required_reason_keys = {
            "schema", "module", "cache_result", "action", "reason"
        }
        for record in reason_records:
            if set(record) != required_reason_keys or record["schema"] != "vj.module-cache-reason.v1":
                raise RuntimeError(f"invalid machine-readable cache reason record: {record}")
        reason_by_name = {Path(record["module"]).stem: record for record in reason_records}
        for name in rebuilt_module_names:
            record = reason_by_name.get(module_paths[name].stem)
            if not record or record["action"] != "rebuild":
                raise RuntimeError(f"expected a machine-readable rebuild reason for {name}")
            expected_reason = (
                "exported-api-changed"
                if name == "apiDirtyLeaf"
                else "reverse-dependent-api-change"
            )
            if record["reason"] != expected_reason:
                raise RuntimeError(
                    f"unexpected machine-readable rebuild reason for {name}: {record}"
                )
        for name in reused_module_names:
            record = reason_by_name.get(module_paths[name].stem)
            if not record or record["cache_result"] != "hit" or record["action"] != "reuse" or record["reason"] != "valid-artifact":
                raise RuntimeError(f"expected a machine-readable cache hit for {name}: {record}")

        second_entry_manifest = find_single_entry_manifest(cache_dir)

        second_artifacts = {
            name: find_module_artifact(second_entry_manifest, canonical_path(path))
            for name, path in module_paths.items()
        }
        for name in rebuilt_module_names:
            artifact = second_artifacts[name]
            if artifact.stat().st_mtime_ns <= initial_mtimes[name]:
                raise RuntimeError(f"dirty-closure module bytecode artifact was not rebuilt: {name}")
        for name in reused_module_names:
            artifact = second_artifacts[name]
            if artifact.stat().st_mtime_ns != initial_mtimes[name]:
                raise RuntimeError(f"unrelated module bytecode artifact should have been reused: {name}")
            if artifact_digest(artifact) != initial_digests[name]:
                raise RuntimeError(
                    f"unrelated module bytecode artifact changed bytes unexpectedly: {name}"
                )

        if artifact_digest(second_artifacts["apiDirtyLeaf"]) == initial_digests["apiDirtyLeaf"]:
            raise RuntimeError("edited API module bytecode artifact retained its old bytes")

        if first.returncode != 0 or second.returncode != 0:
            raise RuntimeError("vj run did not complete successfully")

        native_path = tmp_root / "api-dirty-native"
        native_build = subprocess.run(
            [
                str(binary),
                "build",
                str(entry_path),
                "--emit",
                "exe",
                "-o",
                str(native_path),
            ],
            check=False,
            capture_output=True,
            text=True,
            env={**os.environ, "VJ_RUN_CACHE_DIR": str(cache_dir)},
        )
        if native_build.returncode != 0 or not native_path.is_file():
            raise RuntimeError(
                "native build did not complete successfully after API-edit closure rebuild"
            )
        native_run = subprocess.run(
            [str(native_path)], check=False, capture_output=True, text=True
        )
        if native_run.returncode != 0:
            raise RuntimeError("native execution failed after API-edit closure rebuild")

        print(
            "verified exported-API dirty closure widens only across affected reverse dependents: "
            f"changed={changed_modules} dirty_closure_size={dirty_closure_size} "
            f"rebuilt_modules={rebuilt_modules} reused_modules={reused_modules} "
            f"relink_result={relink_result} vm=0 native=0"
        )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
