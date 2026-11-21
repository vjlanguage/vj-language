#!/usr/bin/env python3
"""Verify real Blog worker environment precedence across execution lanes."""

import argparse
import json
import os
from pathlib import Path
import shutil
import signal
import sqlite3
import subprocess
import sys
import tempfile
import time


ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
from check_vjblog_worker_equivalence import make_seed  # noqa: E402
from check_vjblog_worker_ownership import snapshot  # noqa: E402
from vjblog_worker_raw_contract import canonical_state  # noqa: E402


def run_worker(binary: Path, program: Path, seed: Path, directory: Path, override: bool) -> tuple:
    runtime = directory / ("override" if override else "loop")
    (runtime / "data").mkdir(parents=True)
    (runtime / "home").mkdir()
    (runtime / "tmp").mkdir()
    database = runtime / "data/vjblog.db"
    shutil.copyfile(seed, database)
    before = snapshot(database)
    envfile = runtime / "worker.env"
    envfile.write_text(f"VJ_ENV=production\nVJBLOG_ROOT={runtime}\n"
                       "VJBLOG_SQLITE_PROFILE=rollback-full\nVJBLOG_WORKER_INTERVAL_MS=1000\n")
    selected_env = runtime / "preselected.env"
    selected_env.write_text(f"VJBLOG_ROOT={runtime / 'wrong-root'}\nVJBLOG_WORKER_INTERVAL_MS=\n")
    environment = {"HOME": str(runtime / "home"), "TMPDIR": str(runtime / "tmp"),
                   "VJ_RUN_CACHE_DIR": str(runtime / "run-cache"),
                   "VJ_RUN_USE_ADJACENT_ARTIFACT": "0", "PATH": "/usr/bin:/bin:/usr/sbin:/sbin",
                   "VJ_ARTIFACT_ROOT": str(binary.parent.parent), "VJ_ENV_FILE": str(selected_env)}
    if override:
        environment["VJBLOG_WORKER_INTERVAL_MS"] = ""
    stdout = runtime / "stdout"
    stderr = runtime / "stderr"
    started = time.time()
    with stdout.open("wb") as output, stderr.open("wb") as errors:
        process = subprocess.Popen([str(binary), "run", "--env-file", str(envfile), str(program)],
                                   cwd=runtime, env=environment, stdout=output, stderr=errors,
                                   start_new_session=True)
        try:
            if override:
                if process.wait(timeout=15) != 0:
                    raise RuntimeError("worker with shell override failed")
            else:
                deadline = time.monotonic() + 20
                while True:
                    lines = [line for line in stdout.read_text().splitlines() if line.startswith("{")]
                    if len(lines) >= 2:
                        break
                    if process.poll() is not None or time.monotonic() >= deadline:
                        raise RuntimeError("worker did not complete two loop iterations")
                    time.sleep(.05)
                os.killpg(process.pid, signal.SIGTERM)
                if process.wait(timeout=15) != 0:
                    raise RuntimeError("worker did not shut down cleanly")
        finally:
            if process.poll() is None:
                os.killpg(process.pid, signal.SIGKILL)
                process.wait()
    stopped = time.time()
    text = stdout.read_text()
    if stderr.read_text():
        raise RuntimeError("worker emitted unexpected diagnostics")
    if override:
        if "Starting background publish loop" in text:
            raise RuntimeError("empty shell value did not override the environment file")
        lines = [line.removeprefix("[publish-worker] ") for line in text.splitlines()
                 if line.startswith("[publish-worker] ")]
        if len(lines) != 1:
            raise RuntimeError("expected one one-shot publication")
    else:
        lines = [line for line in text.splitlines() if line.startswith("{")][:2]
    events = [json.loads(line) for line in lines]
    if any(event.get("status") != "ok" for event in events):
        raise RuntimeError("worker publication failed")
    canonical_state(before, snapshot(database), {1, 7}, started, stopped, publication_batches=(2,))
    with sqlite3.connect(database) as connection:
        if connection.execute("PRAGMA integrity_check").fetchone()[0] != "ok":
            raise RuntimeError("worker database integrity failed")
        posts = connection.execute("SELECT id,status FROM posts ORDER BY id").fetchall()
    return tuple(event["published_count"] for event in events), posts


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, required=True)
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    with tempfile.TemporaryDirectory(prefix="vj-env-worker-integration-") as temporary:
        directory = Path(temporary)
        migration_root = directory / "migration"
        (migration_root / "data").mkdir(parents=True)
        migrated = migration_root / "data/vjblog.db"
        shutil.copyfile(ROOT / "vjblog/data/vjblog.db", migrated)
        environment = {
            "HOME": str(Path.home()),
            "PATH": "/usr/bin:/bin:/usr/sbin:/sbin",
            "VJ_ARTIFACT_ROOT": str(binary.parent.parent),
            "VJ_ENV": "development",
            "VJBLOG_ROOT": str(migration_root),
        }
        subprocess.run([str(binary), "run", "--no-env", str(ROOT / "vjblog/migrate.vj")],
                       cwd=migration_root, env=environment, check=True, timeout=60)
        seed = directory / "seed.db"
        make_seed(migrated, seed)
        programs = {"source": ROOT / "vjblog/worker.vj"}
        for lane in ("program", "aot"):
            artifact = directory / (lane + ".vjp")
            command = [str(binary), "build", "--no-env", str(programs["source"]), "--emit", "program", "-o", str(artifact)]
            if lane == "aot":
                command.append("--aot")
            subprocess.run(command, cwd=directory, env=environment, check=True, capture_output=True, timeout=120)
            programs[lane] = artifact
        observed = {}
        for lane, program in programs.items():
            lane_root = directory / lane
            observed[lane] = (run_worker(binary, program, seed, lane_root, False),
                              run_worker(binary, program, seed, lane_root, True))
        if not all(value == observed["source"] for value in observed.values()):
            raise RuntimeError("worker results or database effects differ across lanes")
        loop, override = observed["source"]
        expected = [(1, "published"), (2, "scheduled"), (3, "scheduled"),
                    (4, "draft"), (5, "archived"), (6, "published"), (7, "published")]
        if loop != ((2, 0), expected) or override != ((2,), expected):
            raise RuntimeError("worker publication effects differ from the fixed fixture")
    print("shared env worker loop and shell override: PASS (source, program, AOT)")


if __name__ == "__main__":
    main()
