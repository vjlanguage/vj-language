#!/usr/bin/env python3
"""Prove hot-trace cancellation for VJ Blog worker source/program/AOT lanes."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import signal
import sqlite3
import subprocess
import time


def digest(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def write_json(path: Path, value: object) -> None:
    path.write_text(json.dumps(value, ensure_ascii=False, indent=2) + "\n")


def run_lane(binary: Path, evidence: Path, lane: str, post_publication_ms: int) -> dict:
    root = evidence / lane
    root.mkdir(parents=True, exist_ok=False)
    runtime = root / "runtime"
    runtime.mkdir()
    migrate = root / "migrate.log"
    with migrate.open("w") as out:
        result = subprocess.run(
            [str(binary), "run", str(Path("vjblog/migrate.vj").resolve())],
            env={**os.environ, "VJ_ENV": "test", "VJBLOG_ROOT": str(runtime)},
            stdout=out, stderr=subprocess.STDOUT, check=False, timeout=120,
        )
    if result.returncode != 0:
        raise RuntimeError(f"{lane} migration failed: {result.returncode}")
    database = runtime / "data" / "vjblog.db"
    with sqlite3.connect(database) as db:
        db.execute("UPDATE posts SET status='scheduled', published_at='2000-01-01 00:00:00' WHERE slug='hello-vjblog'")
        db.commit()
    program = root / f"{lane}.vjp"
    command = [str(binary), "run", str(Path("vjblog/worker.vj").resolve())]
    if lane != "source":
        build = [str(binary), "build", str(Path("vjblog/worker.vj").resolve()), "--emit", "program", "-o", str(program)]
        if lane == "aot":
            build.append("--aot")
        with (root / "build.log").open("w") as out:
            result = subprocess.run(build, env={**os.environ, "VJ_ENV": "test", "VJBLOG_ROOT": str(runtime)}, stdout=out, stderr=subprocess.STDOUT, check=False, timeout=120)
        if result.returncode != 0:
            raise RuntimeError(f"{lane} build failed: {result.returncode}")
        command = [str(binary), "run", str(program)]
    trace = root / "trace.jsonl"
    cost = root / "cost.json"
    env = {**os.environ, "VJ_ENV": "test", "VJBLOG_ROOT": str(runtime),
           "VJBLOG_WORKER_INTERVAL_MS": "1000", "VJ_STARTUP_TRACE_FILE": str(trace),
           "VJ_COMPONENT_COST_PROFILE_FILE": str(cost)}
    started = time.monotonic()
    process = subprocess.Popen(command, env=env, stdout=(root / "stdout").open("w"), stderr=(root / "stderr").open("w"))
    published = None
    deadline = time.monotonic() + 90
    while time.monotonic() < deadline:
        if trace.exists():
            for line in trace.read_text(errors="replace").splitlines():
                try:
                    event = json.loads(line)
                except json.JSONDecodeError:
                    continue
                if event.get("phase") == "cpp.component-tier.trace-published":
                    published = event
                    break
        if published:
            break
        if process.poll() is not None:
            raise RuntimeError(f"{lane} exited before trace publication: {process.returncode}")
        time.sleep(0.05)
    if not published:
        process.terminate()
        process.wait(timeout=10)
        raise RuntimeError(f"{lane} did not publish a trace before cancellation")
    # Publication is asynchronous. Give the ordinary worker loop a bounded
    # post-publication window so an AOT image is measured for actual trace
    # execution rather than being cancelled at the publication boundary.
    post_publish_deadline = time.monotonic() + post_publication_ms / 1000.0
    while time.monotonic() < post_publish_deadline:
        if process.poll() is not None:
            raise RuntimeError(f"{lane} exited after trace publication: {process.returncode}")
        time.sleep(0.05)
    process.send_signal(signal.SIGTERM)
    try:
        process.wait(timeout=10)
        forced = False
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait(timeout=10)
        forced = True
    elapsed = (time.monotonic() - started) * 1000
    execution = None
    if cost.exists():
        try:
            execution = json.loads(cost.read_text()).get("execution", {})
        except (OSError, json.JSONDecodeError):
            execution = None
    result = {"status": "passed" if process.returncode == 0 and not forced else "failed",
              "lane": lane, "pid": process.pid, "exit": process.returncode,
              "forced": forced, "tracePublished": published, "elapsedMs": elapsed,
              "postPublicationWindowMs": post_publication_ms,
              "traceExecution": None if execution is None else {
                  "attempts": execution.get("nativeTraceAttempts"),
                  "completedInstructions": execution.get("nativeTraceCompletedInstructions"),
                  "exits": execution.get("nativeTraceExits"),
              },
              "traceSha256": digest(trace), "costSha256": digest(cost) if cost.exists() else None,
              "databaseSha256": digest(database)}
    write_json(root / "acceptance.json", result)
    return result


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("binary", type=Path)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--post-publication-ms", type=int, default=5000)
    parser.add_argument("--lanes", nargs="+", choices=("source", "program", "aot"),
                        default=("source", "program", "aot"))
    args = parser.parse_args()
    if args.post_publication_ms < 0:
        parser.error("--post-publication-ms must be non-negative")
    args.evidence.mkdir(parents=True, exist_ok=False)
    results = {lane: run_lane(args.binary.resolve(), args.evidence.resolve(), lane, args.post_publication_ms)
               for lane in args.lanes}
    write_json(args.evidence / "acceptance.json", {"status": "passed" if all(r["status"] == "passed" for r in results.values()) else "failed", "lanes": results})
    print(json.dumps(results, ensure_ascii=False))


if __name__ == "__main__":
    main()
