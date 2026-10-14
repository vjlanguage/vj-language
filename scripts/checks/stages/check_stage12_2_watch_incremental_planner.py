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


def find_free_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as sock:
        sock.bind(("127.0.0.1", 0))
        return int(sock.getsockname()[1])


def write_watch_entry(entry_path: Path, port: int) -> None:
    entry_path.write_text(
        f"""import * as net from "std.net"
import {{ diamondValue }} from "./diamondEntry"

func main() -> int {{
    assert(diamondValue() == 23, "diamond import resolves the full dependency graph")

    let server = net.listen("http://127.0.0.1:{port}")
    assert(str(server) != "null" && str(server) != "-1", "watch proof server started")

    println("WATCH_PROOF_SERVER_READY")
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


def parse_latest_incremental_stats(output: str) -> tuple[str, int, int, int, str]:
    matches = list(INCREMENTAL_STATS_RE.finditer(output))
    if not matches:
        raise RuntimeError("watch output did not report Stage12.2 incremental run statistics")
    match = matches[-1]
    return (
        match.group(1),
        int(match.group(2)),
        int(match.group(3)),
        int(match.group(4)),
        match.group(5),
    )


def stop_process(process: subprocess.Popen[str]) -> None:
    if process.poll() is not None:
        return
    process.send_signal(signal.SIGINT)
    try:
        process.wait(timeout=10)
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait(timeout=10)


def main() -> int:
    repo_root = Path(__file__).resolve().parent.parent.parent
    binary = Path(os.environ["VJ_ARTIFACT_ROOT"]) / "bin/vj"
    fixture_dir = repo_root / "tests/module/workstream2"

    if not binary.exists():
        print(f"missing binary: {binary}", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="stage12_2_watch_incremental_") as tmpdir:
        tmp_root = Path(tmpdir)
        fixture_copy = tmp_root / "fixture"
        cache_dir = tmp_root / "cache"
        copy_fixture_tree(fixture_dir, fixture_copy)

        port = find_free_port()
        entry_path = fixture_copy / "watchIncrementalEntry.vj"
        leaf_path = fixture_copy / "diamondLeaf.vj"
        write_watch_entry(entry_path, port)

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

        output = ""
        try:
            output = read_until(
                master_fd,
                output,
                lambda text: "WATCH_PROOF_SERVER_READY" in text
                and "[watch] hot reload watching" in text,
                timeout_seconds=20,
            )

            original_source = leaf_path.read_text(encoding="utf-8")
            leaf_path.write_text(
                original_source.replace(
                    "export func sharedValue() -> int {\n    return 10;\n}\n",
                    "export func sharedValue() -> int {\n    let base = 9;\n    return base + 1;\n}\n",
                ),
                encoding="utf-8",
            )

            output_after_edit_start = len(output)
            output = read_until(
                master_fd,
                output,
                lambda text: "[watch] restarting" in text[output_after_edit_start:]
                and "Incremental run stats" in text[output_after_edit_start:]
                and text[output_after_edit_start:].count("WATCH_PROOF_SERVER_READY") >= 1,
                timeout_seconds=30,
            )

            changed_modules, dirty_closure_size, rebuilt_modules, reused_modules, relink_result = (
                parse_latest_incremental_stats(output[output_after_edit_start:])
            )

            expected_leaf = str(leaf_path.resolve())
            if changed_modules != expected_leaf:
                raise RuntimeError(
                    "expected watch restart incremental stats to report the edited leaf module "
                    f"as changed, got: {changed_modules}"
                )
            if dirty_closure_size != 1 or rebuilt_modules != 1:
                raise RuntimeError(
                    "expected watch restart to rebuild exactly the leaf dirty closure, got "
                    f"dirty_closure_size={dirty_closure_size} rebuilt_modules={rebuilt_modules}"
                )
            if reused_modules < 1:
                raise RuntimeError(
                    "expected watch restart incremental planner to reuse at least one clean "
                    f"module, got reused_modules={reused_modules}"
                )
            if relink_result != "rewritten":
                raise RuntimeError(
                    "expected watch restart incremental relink_result=rewritten, got "
                    f"{relink_result}"
                )
            if process.poll() is not None and process.returncode not in (0, None):
                raise RuntimeError(
                    f"watch process exited unexpectedly before verification finished: {process.returncode}"
                )
        finally:
            stop_process(process)
            os.close(master_fd)

        print(
            "verified Stage12.2 watch restart uses the incremental planner: "
            f"changed={changed_modules} dirty_closure_size={dirty_closure_size} "
            f"rebuilt_modules={rebuilt_modules} reused_modules={reused_modules} "
            f"relink_result={relink_result}"
        )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
