#!/usr/bin/env python3

import os
import pty
import re
import select
import shutil
import signal
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path


DIAMOND_FILES = [
    "testModuleDiamondImport.vj",
    "diamondEntry.vj",
    "diamondLeaf.vj",
    "diamondLeft.vj",
    "diamondRight.vj",
]

API_FILES = [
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
MODULE_CACHE_RE = re.compile(
    r"Module bytecode cache ready \(reused=(\d+), rebuilt=(\d+),"
)

LEAF_EDIT_SOURCE = """export func sharedValue() -> int {
    let base = 9;
    return base + 1;
}
"""

API_EDIT_SOURCE = """export func sharedValue() -> int {
    return 10;
}

export func sharedProbe(offset: int) -> int {
    return 11 + offset;
}
"""


def copy_fixture_tree(src_dir: Path, dst_dir: Path, filenames: list[str]) -> None:
    dst_dir.mkdir(parents=True, exist_ok=True)
    for name in filenames:
        shutil.copy2(src_dir / name, dst_dir / name)


def run_vj(binary: Path, entry_path: Path, cache_dir: Path) -> subprocess.CompletedProcess[str]:
    env = os.environ.copy()
    env["VJ_RUN_CACHE_DIR"] = str(cache_dir)
    return subprocess.run(
        [str(binary), "run", str(entry_path)],
        check=True,
        capture_output=True,
        text=True,
        env=env,
    )


def parse_incremental_stats(stdout: str) -> tuple[list[str], int, int, int, str]:
    match = INCREMENTAL_STATS_RE.search(stdout)
    if not match:
        raise RuntimeError("run output did not report Stage12.2 incremental run statistics")
    changed_modules = [value.strip() for value in match.group(1).split(", ") if value.strip()]
    return (
        changed_modules,
        int(match.group(2)),
        int(match.group(3)),
        int(match.group(4)),
        match.group(5),
    )


def parse_module_cache_counts(stdout: str) -> tuple[int, int]:
    match = MODULE_CACHE_RE.search(stdout)
    if not match:
        raise RuntimeError("run output did not report per-module bytecode cache statistics")
    return int(match.group(1)), int(match.group(2))


def find_free_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as sock:
        sock.bind(("127.0.0.1", 0))
        return int(sock.getsockname()[1])


def write_watch_entry(entry_path: Path, imports: str, body: str) -> None:
    entry_path.write_text(
        f"""import * as net from "std.net"
{imports}

func handleRequest(request: any, response: any) -> void {{
    return;
}}

func main() -> int {{
{body}

    let server = net.listen("http://127.0.0.1:{find_free_port()}")
    assert(str(server) != "null" && str(server) != "-1", "watch proof server started")

    println("WATCH_PROOF_SERVER_READY")
    let running = net.runNativeWorkers(server, 1, handleRequest, 0)
    assert(running, "watch proof server owner loop started")
    return 0
}}
""",
        encoding="utf-8",
    )


def read_until(fd: int, buffer: str, predicate, timeout_seconds: float) -> str:
    deadline = time.monotonic() + timeout_seconds
    while time.monotonic() < deadline:
        if predicate(buffer):
            return buffer
        remaining = deadline - time.monotonic()
        ready, _, _ = select.select([fd], [], [], max(0.0, min(0.2, remaining)))
        if not ready:
            continue
        chunk = os.read(fd, 4096).decode("utf-8", errors="replace")
        if not chunk:
            break
        buffer += chunk
    raise RuntimeError(f"timed out waiting for watch output.\nCurrent output:\n{buffer}")


def stop_process(process: subprocess.Popen[str]) -> None:
    if process.poll() is not None:
        return
    process.send_signal(signal.SIGINT)
    try:
        process.wait(timeout=10)
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait(timeout=10)


def run_watch_process(binary: Path, entry_path: Path, cache_dir: Path) -> tuple[subprocess.Popen[str], int]:
    env = os.environ.copy()
    env["VJ_RUN_CACHE_DIR"] = str(cache_dir)
    master_fd, slave_fd = pty.openpty()
    process = subprocess.Popen(
        [str(binary), "run", "--watch", str(entry_path)],
        stdin=slave_fd,
        stdout=slave_fd,
        stderr=slave_fd,
        text=False,
        env=env,
        start_new_session=True,
    )
    os.close(slave_fd)
    return process, master_fd


def run_cold_and_warm_audit(binary: Path, fixture_dir: Path) -> str:
    with tempfile.TemporaryDirectory(prefix="stage12_2_closure_coldwarm_") as tmpdir:
        tmp_root = Path(tmpdir)
        fixture_copy = tmp_root / "fixture"
        cache_dir = tmp_root / "cache"
        copy_fixture_tree(fixture_dir, fixture_copy, DIAMOND_FILES)

        entry_path = fixture_copy / "testModuleDiamondImport.vj"
        cold = run_vj(binary, entry_path, cache_dir)
        changed_modules, dirty_closure_size, rebuilt_modules, reused_modules, relink_result = (
            parse_incremental_stats(cold.stdout)
        )
        cache_reused, cache_rebuilt = parse_module_cache_counts(cold.stdout)

        expected_changed = {
            str((fixture_copy / "testModuleDiamondImport.vj").resolve()),
            str((fixture_copy / "diamondEntry.vj").resolve()),
            str((fixture_copy / "diamondLeaf.vj").resolve()),
            str((fixture_copy / "diamondLeft.vj").resolve()),
            str((fixture_copy / "diamondRight.vj").resolve()),
        }
        if set(changed_modules) != expected_changed:
            raise RuntimeError(
                "cold run did not report the full entry graph as changed on first compile"
            )
        if dirty_closure_size != 5 or rebuilt_modules != 5 or reused_modules != 0:
            raise RuntimeError(
                "cold run did not rebuild the full entry graph as expected: "
                f"dirty_closure_size={dirty_closure_size} rebuilt_modules={rebuilt_modules} "
                f"reused_modules={reused_modules}"
            )
        if cache_reused != 0 or cache_rebuilt != 5 or relink_result != "rewritten":
            raise RuntimeError(
                "cold run cache/relink stats were unexpected: "
                f"cache_reused={cache_reused} cache_rebuilt={cache_rebuilt} "
                f"relink_result={relink_result}"
            )

        prepare_cache_dir = tmp_root / "prepare-cache"
        prepared = run_prepare(binary, entry_path, prepare_cache_dir)
        assert_prepare_closure(prepared.stdout, expected_dirty=5, expected_reused_at_least=0)

        warm = run_vj(binary, entry_path, cache_dir)
        if "Phase 1: Reusing cached bytecode..." not in warm.stdout or "Cache hit (" not in warm.stdout:
            raise RuntimeError("warm run did not reuse the linked entry cache artifact")
        if "Incremental run stats" in warm.stdout:
            raise RuntimeError("warm run unexpectedly re-entered incremental rebuild flow")

        return (
            "cold run rebuilt full entry graph once, then warm run hit the linked entry cache"
        )


def verify_watch_edit(
    binary: Path,
    fixture_dir: Path,
    fixture_files: list[str],
    entry_filename: str,
    entry_imports: str,
    entry_body: str,
    edited_file: str,
    edited_source: str,
    verifier,
) -> str:
    with tempfile.TemporaryDirectory(prefix="stage12_2_closure_watch_") as tmpdir:
        tmp_root = Path(tmpdir)
        fixture_copy = tmp_root / "fixture"
        cache_dir = tmp_root / "cache"
        copy_fixture_tree(fixture_dir, fixture_copy, fixture_files)

        entry_path = fixture_copy / entry_filename
        edited_path = fixture_copy / edited_file
        write_watch_entry(entry_path, entry_imports, entry_body)

        process, master_fd = run_watch_process(binary, entry_path, cache_dir)
        output = ""
        try:
            output = read_until(
                master_fd,
                output,
                lambda text: "WATCH_PROOF_SERVER_READY" in text
                and "[watch] hot reload watching" in text,
                timeout_seconds=20,
            )

            edited_path.write_text(edited_source, encoding="utf-8")

            output_after_edit_start = len(output)
            output = read_until(
                master_fd,
                output,
                lambda text: "[watch] restarting" in text[output_after_edit_start:]
                and "Incremental run stats" in text[output_after_edit_start:]
                and text[output_after_edit_start:].count("WATCH_PROOF_SERVER_READY") >= 1,
                timeout_seconds=30,
            )

            stats = parse_incremental_stats(output[output_after_edit_start:])
            verifier(edited_path, stats)
        finally:
            stop_process(process)
            os.close(master_fd)

    return verifier.__name__


def verify_leaf_watch_stats(
    edited_path: Path, stats: tuple[list[str], int, int, int, str]
) -> None:
    changed_modules, dirty_closure_size, rebuilt_modules, reused_modules, relink_result = stats
    if changed_modules != [str(edited_path.resolve())]:
        raise RuntimeError(
            f"watch leaf edit reported wrong changed_modules: {changed_modules}"
        )
    if dirty_closure_size != 1 or rebuilt_modules != 1:
        raise RuntimeError(
            "watch leaf edit did not stay inside the leaf dirty closure: "
            f"dirty_closure_size={dirty_closure_size} rebuilt_modules={rebuilt_modules}"
        )
    if reused_modules < 1 or relink_result != "rewritten":
        raise RuntimeError(
            "watch leaf edit did not reuse clean modules and relink correctly: "
            f"reused_modules={reused_modules} relink_result={relink_result}"
        )


def verify_api_watch_stats(
    edited_path: Path, stats: tuple[list[str], int, int, int, str]
) -> None:
    changed_modules, dirty_closure_size, rebuilt_modules, reused_modules, relink_result = stats
    if changed_modules != [str(edited_path.resolve())]:
        raise RuntimeError(
            f"watch exported-API edit reported wrong changed_modules: {changed_modules}"
        )
    if dirty_closure_size != 5 or rebuilt_modules != 5:
        raise RuntimeError(
            "watch exported-API edit did not widen to the exact reverse-dependent closure: "
            f"dirty_closure_size={dirty_closure_size} rebuilt_modules={rebuilt_modules} "
            f"reused_modules={reused_modules}"
        )
    if reused_modules < 2:
        raise RuntimeError(
            "watch exported-API edit did not preserve reuse for the unrelated stable branch: "
            f"reused_modules={reused_modules}"
        )
    if relink_result != "rewritten":
        raise RuntimeError(
            f"watch exported-API edit did not relink correctly: relink_result={relink_result}"
        )


MODULE_PLAN_RE = re.compile(r"Module cache plan: ready=(\d+) changed=(\d+) dirty=(\d+)")
MODULE_GRAPH_RE = re.compile(
    r"Module graph ready \(changed=(.*), rebuilt=(\d+), reused=(\d+)\)"
)
WATCH_HOT_SWAP_RE = re.compile(
    r"\[watch\] worker hot swap changed=(\d+) rebuilt=(\d+) reused=(\d+)"
)


def run_prepare(binary: Path, entry_path: Path, cache_dir: Path) -> subprocess.CompletedProcess[str]:
    env = os.environ.copy()
    env["VJ_RUN_CACHE_DIR"] = str(cache_dir)
    return subprocess.run(
        [str(binary), "run", "--prepare-module-cache", str(entry_path)],
        check=True,
        capture_output=True,
        text=True,
        env=env,
    )


def parse_module_graph(stdout: str) -> tuple[str, int, int]:
    match = MODULE_GRAPH_RE.search(stdout)
    if match:
        return match.group(1), int(match.group(2)), int(match.group(3))
    hot_swap = WATCH_HOT_SWAP_RE.search(stdout)
    if hot_swap:
        return "watch-hot-swap", int(hot_swap.group(2)), int(hot_swap.group(3))
    raise RuntimeError("run output did not report VM module-graph statistics")


def assert_prepare_closure(stdout: str, expected_dirty: int, expected_reused_at_least: int) -> None:
    plan = MODULE_PLAN_RE.search(stdout)
    if not plan:
        raise RuntimeError("prepare output did not report a module cache plan")
    if int(plan.group(3)) != expected_dirty:
        raise RuntimeError(f"expected dirty closure {expected_dirty}, got {plan.group(3)}")
    graph_match = re.search(r"Module bytecode cache ready \(reused=(\d+), rebuilt=(\d+),", stdout)
    if not graph_match:
        raise RuntimeError("prepare output did not report module cache reuse")
    if int(graph_match.group(2)) != expected_dirty or int(graph_match.group(1)) < expected_reused_at_least:
        raise RuntimeError(
            "unexpected module cache reuse: "
            f"reused={graph_match.group(1)} rebuilt={graph_match.group(2)}"
        )


def verify_persistent_watch_edit(
    binary: Path,
    fixture_dir: Path,
    fixture_files: list[str],
    entry_filename: str,
    entry_imports: str,
    entry_body: str,
    edited_file: str,
    setup_source: str,
    final_source: str,
    expect_api_fallback: bool,
) -> None:
    with tempfile.TemporaryDirectory(prefix="stage12_2_persistent_watch_") as tmpdir:
        tmp_root = Path(tmpdir)
        fixture_copy = tmp_root / "fixture"
        cache_dir = tmp_root / "cache"
        copy_fixture_tree(fixture_dir, fixture_copy, fixture_files)
        entry_path = fixture_copy / entry_filename
        edited_path = fixture_copy / edited_file
        write_watch_entry(entry_path, entry_imports, entry_body)

        # Prime persisted module artifacts before creating the long-lived watch graph.
        run_prepare(binary, entry_path, cache_dir)
        process, master_fd = run_watch_process(binary, entry_path, cache_dir)
        output = ""
        try:
            output = read_until(
                master_fd,
                output,
                lambda text: "WATCH_PROOF_SERVER_READY" in text
                and "[watch] hot reload watching" in text,
                timeout_seconds=30,
            )

            edited_path.write_text(setup_source, encoding="utf-8")
            first_start = len(output)
            output = read_until(
                master_fd,
                output,
                lambda text: "[watch] worker hot swap" in text[first_start:],
                timeout_seconds=30,
            )

            edited_path.write_text(final_source, encoding="utf-8")
            second_start = len(output)
            output = read_until(
                master_fd,
                output,
                lambda text: "[watch] worker hot swap" in text[second_start:],
                timeout_seconds=30,
            )
            second_output = output[second_start:]
            changed, rebuilt, reused = parse_module_graph(second_output)
            if expect_api_fallback:
                if rebuilt != 5 or reused < 2:
                    raise RuntimeError(
                        f"API edit dependency frontier was wrong: rebuilt={rebuilt} reused={reused} changed={changed}"
                    )
            else:
                if "Phase 1: Parsing source file" in second_output or "Phase 2: Semantic analysis" in second_output:
                    raise RuntimeError("content-only edit unexpectedly rebuilt entry semantic state")
                if rebuilt != 1 or reused < 1:
                    raise RuntimeError(
                        f"leaf edit closure was wrong: rebuilt={rebuilt} reused={reused} changed={changed}"
                    )
        finally:
            stop_process(process)
            os.close(master_fd)


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    binary = Path(os.environ["VJ_ARTIFACT_ROOT"]) / "bin/vj"
    fixture_dir = repo_root / "tests/module/workstream2"

    if not binary.exists():
        print(f"missing binary: {binary}", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="stage12_2_closure_coldwarm_") as tmpdir:
        tmp_root = Path(tmpdir)
        fixture_copy = tmp_root / "fixture"
        cache_dir = tmp_root / "cache"
        copy_fixture_tree(fixture_dir, fixture_copy, DIAMOND_FILES)
        entry_path = fixture_copy / "testModuleDiamondImport.vj"
        run_vj(binary, entry_path, cache_dir)
        prepared = run_prepare(binary, entry_path, tmp_root / "prepare-cache")
        assert_prepare_closure(prepared.stdout, expected_dirty=5, expected_reused_at_least=0)
        warm = run_vj(binary, entry_path, cache_dir)
        if "Phase 1: Reusing cached bytecode" not in warm.stdout:
            raise RuntimeError("warm run did not reuse the linked entry cache")

    verify_persistent_watch_edit(
        binary=binary,
        fixture_dir=fixture_dir,
        fixture_files=DIAMOND_FILES,
        entry_filename="watchLeafClosureAudit.vj",
        entry_imports='import { diamondValue } from "./diamondEntry"',
        entry_body='    assert(diamondValue() == 23, "watch leaf audit keeps the diamond graph valid")',
        edited_file="diamondLeaf.vj",
        setup_source=LEAF_EDIT_SOURCE,
        final_source=LEAF_EDIT_SOURCE + "\n",
        expect_api_fallback=False,
    )

    verify_persistent_watch_edit(
        binary=binary,
        fixture_dir=fixture_dir,
        fixture_files=API_FILES,
        entry_filename="watchApiClosureAudit.vj",
        entry_imports=(
            'import { apiDirtyValue } from "./apiDirtyEntry"\n'
            'import { stableBranchValue } from "./apiStableEntry"'
        ),
        entry_body=(
            '    let value = apiDirtyValue() + stableBranchValue()\n'
            '    assert(value == 57, "watch API audit keeps unrelated branch cached")'
        ),
        edited_file="apiDirtyLeaf.vj",
        setup_source=LEAF_EDIT_SOURCE,
        final_source=API_EDIT_SOURCE,
        expect_api_fallback=True,
    )

    print(
        "verified Stage12.2 closure audit: "
        "cold preparation and warm entry cache passed; "
        "second watch leaf edit reused persistent semantics; "
        "watch exported-API edit rebuilt the affected dependency frontier while reusing stable modules"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
