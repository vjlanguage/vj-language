#!/usr/bin/env python3
"""Prove hot-trace cancellation for VJ Blog worker source/program/AOT lanes."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import signal
import sqlite3
import subprocess
import time

TRACE_EXIT_NAMES = {
    0: "Handoff", 1: "Yield", 2: "Return", 3: "Await",
    4: "Uninitialized", 5: "InvalidCursor", 6: "HelperRejected", 7: "Continue",
}
TRACE_PUBLISHED_PHASE = "cpp.component-tier.trace-published"
REPOSITORY_ROOT = Path(__file__).resolve().parents[3]


def is_trace_publication(event: dict) -> bool:
    phase = event.get("phase")
    return isinstance(phase, str) and phase.startswith(
        TRACE_PUBLISHED_PHASE + ".function.publishWorker::")


def worker_trace_activity(profile: dict, package: Path) -> dict:
    owner = (package / "src/services/publishWorker.vj").resolve()
    functions = []
    for row in profile.get("functions", []):
        try:
            name = bytes.fromhex(row.get("nameHex", "")).decode("utf-8")
            source = Path(bytes.fromhex(row.get("sourcePathHex", "")).decode("utf-8")).resolve()
        except (TypeError, ValueError, UnicodeDecodeError):
            continue
        attempts, instructions = row.get("nativeTraceAttempts"), row.get("nativeTraceInstructions")
        if (name.startswith("publishWorker::") and source == owner and
            type(attempts) is int and attempts > 0 and type(instructions) is int and instructions > 0):
            functions.append({"function": name, "attempts": attempts, "completedInstructions": instructions})
    return {"functions": functions, "valid": bool(functions)}


def read_trace_updates(path: Path, offset: int, pending: bytes) -> tuple[list[dict], int, bytes]:
    if not path.exists():
        return [], offset, pending
    with path.open("rb") as stream:
        stream.seek(offset)
        chunk = stream.read()
    lines = (pending + chunk).split(b"\n")
    events = []
    for line in lines[:-1]:
        try:
            event = json.loads(line)
        except (json.JSONDecodeError, UnicodeDecodeError):
            continue
        if isinstance(event, dict):
            events.append(event)
    return events, offset + len(chunk), lines[-1]


def digest(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def write_json(path: Path, value: object) -> None:
    path.write_text(json.dumps(value, ensure_ascii=False, indent=2) + "\n")


def lane_environment(binary: Path, root: Path, runtime: Path) -> dict[str, str]:
    env = {key: value for key, value in os.environ.items()
           if not key.startswith(("VJ_", "VJBLOG_", "XDG_"))}
    home = root / "home"
    temporary = root / "tmp"
    home.mkdir()
    temporary.mkdir()
    env_file = root / "module.env"
    env_file.write_text("")
    env.update({
        "HOME": str(home), "TMPDIR": str(temporary), "TMP": str(temporary), "TEMP": str(temporary),
        "XDG_CACHE_HOME": str(home / ".cache"), "VJ_RUN_CACHE_DIR": str(root / "run-cache"),
        "VJ_RUN_USE_ADJACENT_ARTIFACT": "0", "VJ_ENV_FILE": str(env_file),
        "VJ_ARTIFACT_ROOT": str(binary.parent.parent), "VJ_ENV": "test", "VJBLOG_ROOT": str(runtime),
    })
    return env


def snapshot_package(root: Path, source: Path | None = None) -> Path:
    package = root / "package"
    shutil.copytree(source or REPOSITORY_ROOT / "vjblog", package, ignore=shutil.ignore_patterns(
        "node_modules", "dist", ".cache", ".vjbuild", "data", "uploads", "derived", ".env*"
    ))
    return package


def run_lane(binary: Path, evidence: Path, lane: str, post_publication_ms: int,
             package_source: Path | None = None) -> dict:
    root = evidence / lane
    root.mkdir(parents=True, exist_ok=False)
    runtime = root / "runtime"
    runtime.mkdir()
    package = snapshot_package(root, package_source)
    env = lane_environment(binary, root, runtime)
    env["VJ_WORKSPACE_ROOT"] = str(package.parent)
    migrate = root / "migrate.log"
    with migrate.open("w") as out:
        result = subprocess.run(
            [str(binary), "run", str(package / "migrate.vj")],
            env=env,
            stdout=out, stderr=subprocess.STDOUT, check=False, timeout=120,
        )
    if result.returncode != 0:
        raise RuntimeError(f"{lane} migration failed: {result.returncode}")
    database = runtime / "data" / "vjblog.db"
    with sqlite3.connect(database) as db:
        db.execute("UPDATE posts SET published_at='2999-01-01 00:00:00' WHERE status='scheduled'")
        changed = db.execute("UPDATE posts SET status='scheduled', published_at='2000-01-01 00:00:00' WHERE slug='hello-vjblog'")
        if changed.rowcount != 1:
            raise RuntimeError("Migration did not create the worker fixture post")
    program = root / f"{lane}.vjp"
    command = [str(binary), "run", str(package / "worker.vj")]
    if lane != "source":
        build = [str(binary), "build", str(package / "worker.vj"), "--emit", "program", "-o", str(program)]
        if lane == "aot":
            build.append("--aot")
        with (root / "build.log").open("w") as out:
            result = subprocess.run(build, env=env, stdout=out, stderr=subprocess.STDOUT, check=False, timeout=120)
        if result.returncode != 0:
            raise RuntimeError(f"{lane} build failed: {result.returncode}")
        command = [str(binary), "run", str(program)]
    trace = root / "trace.jsonl"
    cost = root / "cost.json"
    env = {**env,
           "VJBLOG_WORKER_INTERVAL_MS": "1000", "VJ_STARTUP_TRACE_FILE": str(trace),
           "VJ_COMPONENT_COST_PROFILE_FILE": str(cost)}
    started = time.monotonic()
    with (root / "stdout").open("w") as stdout, (root / "stderr").open("w") as stderr:
        process = subprocess.Popen(command, env=env, stdout=stdout, stderr=stderr)
    try:
        output_offset = 0
        output_pending = b""

        def advance_fixture() -> None:
            nonlocal output_offset, output_pending
            events, output_offset, output_pending = read_trace_updates(
                root / "stdout", output_offset, output_pending)
            for event in events:
                if event.get("status") != "ok" or event.get("published_count") != 1:
                    raise RuntimeError(f"{lane} did not publish the scheduled fixture")
                with sqlite3.connect(database, timeout=2) as db:
                    changed = db.execute(
                        "UPDATE posts SET status='scheduled', published_at='2000-01-01 00:00:00' "
                        "WHERE slug='hello-vjblog' AND status='published'")
                    if changed.rowcount != 1:
                        raise RuntimeError(f"{lane} fixture publication was not committed")

        published = None
        trace_offset = 0
        trace_pending = b""
        deadline = time.monotonic() + 90
        while time.monotonic() < deadline:
            advance_fixture()
            events, trace_offset, trace_pending = read_trace_updates(trace, trace_offset, trace_pending)
            for event in events:
                if is_trace_publication(event):
                    published = event
                    break
            if published:
                break
            if process.poll() is not None:
                raise RuntimeError(f"{lane} exited before trace publication: {process.returncode}")
            time.sleep(0.05)
        # Publication is asynchronous. Give the ordinary worker loop a bounded
        # post-publication window so an AOT image is measured for actual trace
        # execution rather than being cancelled at the publication boundary.
        if published:
            post_publish_deadline = time.monotonic() + post_publication_ms / 1000.0
            while time.monotonic() < post_publish_deadline:
                advance_fixture()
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
        worker_trace = {"functions": [], "valid": False}
        if cost.exists():
            try:
                profile = json.loads(cost.read_text())
                execution = profile.get("execution", {})
                worker_trace = worker_trace_activity(profile, package)
            except (OSError, json.JSONDecodeError):
                execution = None
        trace_execution = None
        trace_accounting_valid = False
        if isinstance(execution, dict):
            attempts = execution.get("nativeTraceAttempts")
            completed = execution.get("nativeTraceCompletedInstructions")
            exits = execution.get("nativeTraceExits")
            reason_counts = execution.get("nativeTraceExitReasons", {})
            reasons_well_formed = isinstance(reason_counts, dict)
            if isinstance(reason_counts, dict):
                named_reasons = {}
                for reason, count in reason_counts.items():
                    if not str(reason).isdigit() or type(count) is not int or count < 0:
                        reasons_well_formed = False
                        continue
                    named_reasons[TRACE_EXIT_NAMES.get(int(reason), f"Unknown({reason})")] = count
                reasons_total = sum(named_reasons.values())
            else:
                named_reasons = {}
                reasons_total = -1
            orphan_exits = execution.get("nativeTraceOrphanExits")
            orphan_completions = execution.get("nativeTraceOrphanCompletions")
            trace_accounting_valid = (
                isinstance(attempts, int) and attempts > 0 and
                isinstance(completed, int) and completed > 0 and
                isinstance(exits, int) and exits == attempts and
                orphan_exits == 0 and orphan_completions == 0 and
                reasons_well_formed and reasons_total == exits
            )
            trace_execution = {
                "attempts": attempts,
                "completedInstructions": completed,
                "exits": exits,
                "exitReasons": named_reasons,
                "orphanExits": orphan_exits,
                "orphanCompletions": orphan_completions,
                "accountingValid": trace_accounting_valid,
            }
        publications, _, _ = read_trace_updates(root / "stdout", 0, b"")
        publications_valid = bool(publications) and all(
            event.get("status") == "ok" and event.get("published_count") == 1
            for event in publications)
        with sqlite3.connect(database) as db:
            revisions = db.execute(
                "SELECT count(*) FROM post_revisions r JOIN posts p ON p.id=r.post_id "
                "WHERE p.slug='hello-vjblog' AND r.editor_display_name='Scheduled publisher'"
            ).fetchone()[0]
        passed = (process.returncode == 0 and not forced and published is not None and
                  trace_accounting_valid and worker_trace["valid"] and
                  publications_valid and revisions == len(publications))
        result = {"status": "passed" if passed else "failed",
                  "lane": lane, "pid": process.pid, "exit": process.returncode,
                  "forced": forced, "tracePublished": published, "elapsedMs": elapsed,
                  "postPublicationWindowMs": post_publication_ms,
                  "observedPublications": len(publications), "committedRevisions": revisions,
                  "traceExecution": trace_execution,
                  "workerTraceExecution": worker_trace,
                  "traceSha256": digest(trace), "costSha256": digest(cost) if cost.exists() else None,
                  "databaseSha256": digest(database)}
        write_json(root / "acceptance.json", result)
        return result
    finally:
        if process.poll() is None:
            process.terminate()
            try:
                process.wait(timeout=10)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait(timeout=10)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("binary", type=Path)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--post-publication-ms", type=int, default=5000)
    parser.add_argument("--package-root", type=Path, default=REPOSITORY_ROOT / "vjblog")
    parser.add_argument("--lanes", nargs=1, choices=("source", "program", "aot"),
                        default=("source",))
    args = parser.parse_args()
    if args.post_publication_ms < 0:
        parser.error("--post-publication-ms must be non-negative")
    args.evidence.mkdir(parents=True, exist_ok=False)
    results = {}
    for lane in args.lanes:
        try:
            results[lane] = run_lane(args.binary.resolve(), args.evidence.resolve(), lane,
                                     args.post_publication_ms, args.package_root.resolve())
        except Exception as error:
            results[lane] = {"status": "failed", "lane": lane,
                             "error": f"{type(error).__name__}: {error}"}
    passed = all(r["status"] == "passed" for r in results.values())
    write_json(args.evidence / "acceptance.json", {"status": "passed" if passed else "failed", "lanes": results})
    print(json.dumps(results, ensure_ascii=False))
    return 0 if passed else 1


if __name__ == "__main__":
    raise SystemExit(main())
