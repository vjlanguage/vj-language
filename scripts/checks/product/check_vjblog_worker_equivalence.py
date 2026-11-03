#!/usr/bin/env python3
"""Validate ordinary worker outputs and complete effects, never performance."""
from __future__ import annotations

import argparse
from contextlib import closing
import copy
import datetime as dt
import json
import os
from pathlib import Path
import shutil
import signal
import sqlite3
import sys
import time
import cryptography

from check_http_application_equivalence import input_inventory
from check_vj_service_correctness import Process, REPOSITORY_ROOT as ROOT, digest, json_equal, require, strict_json, verify_lane_trace, write_json
from check_vjblog_worker_ownership import GROUP_OWNER_PATH, exclusive, interrupted, snapshot
from correctness_admission import qualify_gate, require_candidate_correctness

POLICY = "SQLite storage: profile=rollback-full journal=delete synchronous=2 autocheckpoint=0 ephemeral=0"
ERROR_RESULT = {"status": "error", "published_count": 0, "message": "Failed to publish due scheduled posts."}
MISSING = "VJBlog schema is not ready; run vjblog/migrate.vj before starting the publish worker"


def validate_stderr(owner: str, case: str, lines: list[str]) -> None:
    """Require the expected native failure identity without admitting arbitrary logs."""
    if owner == "vj":
        require(not lines, "unexpected worker stderr")
        return
    require(owner == "node" and bool(lines) and POLICY in lines, "unexpected worker stderr")
    diagnostics = [line for line in lines if line != POLICY]
    expected = {"sqlFailure": ("SQLITE_CONSTRAINT_TRIGGER", sqlite3.SQLITE_CONSTRAINT_TRIGGER),
                "nativeCancel": ("SQLITE_INTERRUPT", sqlite3.SQLITE_INTERRUPT)}
    require(len(diagnostics) == (1 if case in expected else 0), "unexpected worker native diagnostics")
    for line in diagnostics:
        prefix = "SQLite operation failure: "
        require(line.startswith(prefix), "unexpected worker stderr")
        value = strict_json(line[len(prefix):].encode())
        require(isinstance(value, dict) and set(value) ==
                {"code", "errno", "lastNativeOperation", "writer", "leaseId"},
                "worker native diagnostic fields differ")
        code, errno = expected[case]
        lease = value["leaseId"]
        require(value["code"] == code and type(value["errno"]) is int and value["errno"] == errno and
                value["lastNativeOperation"] == "run" and value["writer"] is True and
                isinstance(lease, str) and 0 < len(lease) <= 32 and lease.isascii() and
                lease.isdigit() and not lease.startswith("0"), "worker native failure identity differs")


def result(count: int) -> dict:
    return {"status": "ok", "published_count": count, "message": ""}


def inventory(runtime: Path) -> dict:
    skipped = {"data/vjblog.db" + suffix for suffix in ("", "-wal", "-shm", "-journal")}
    return {"directories": sorted(str(p.relative_to(runtime)) for p in runtime.rglob("*") if p.is_dir()),
            "files": {str(p.relative_to(runtime)): digest(p) for p in runtime.rglob("*")
                      if p.is_file() and str(p.relative_to(runtime)) not in skipped}}


def canonical_state(before: dict, after: dict, published: set[int], started: float, stopped: float,
                    released: bool = False) -> dict:
    """Validate complete effects before normalizing only proven commit clocks."""
    expected = copy.deepcopy(before)
    columns = None
    for entry in before["schema"]:
        if entry[0] == "table" and entry[1] == "posts":
            columns = entry
    require(columns is not None, "missing posts schema")
    # The fixed migrated Blog schema is explicit; do not omit unknown columns.
    names = ["id", "title", "slug", "excerpt", "body_source", "body_html", "status", "cover_media_id",
             "seo_title", "seo_description", "author_id", "published_at", "created_at", "updated_at"]
    require(all(len(row) == len(names) for row in before["rows"]["posts"]), "post layout differs from fixed dataset")
    require({row[0] for row in before["rows"]["posts"]} == set(range(1, 8)), "post population differs")
    require(before["schema"] == after["schema"], "publication changed schema")
    actual = copy.deepcopy(after)
    old_rows = {row[0]: list(row) for row in expected["rows"]["posts"]}
    new_rows = {row[0]: list(row) for row in actual["rows"]["posts"]}
    require(old_rows.keys() == new_rows.keys(), "publication changed post population")
    for identity, old in old_rows.items():
        new = new_rows[identity]
        if identity in published:
            stamp = dt.datetime.strptime(new[13], "%Y-%m-%d %H:%M:%S").replace(tzinfo=dt.timezone.utc).timestamp()
            require(int(started) <= stamp <= int(stopped), "unvalidated publication timestamp")
            old[6] = "published"
            old[13] = new[13] = "<validated-publication-clock>"
        if released and identity == 2:
            old[11] = "2000-01-01 00:00:00"
        require(json_equal(old, new), "unexpected post effect: " + str(identity))
    expected["rows"]["posts"] = [old_rows[key] for key in sorted(old_rows)]
    actual["rows"]["posts"] = [new_rows[key] for key in sorted(new_rows)]
    # sqlite tuples become arrays for the type-preserving JSON oracle.
    require(json_equal(json.loads(json.dumps(expected)), json.loads(json.dumps(actual))), "unrelated database effects")
    return actual


def read_output(process: Process, runtime: Path, *, interval: str = "", missing: bool = False,
                captured: str | None = None) -> list[dict]:
    lines = ((process.directory / "stdout").read_text() if captured is None else captured).splitlines()
    prefix = ["=== VJ Blog Publish Worker ===", "Root: " + str(runtime)]
    if interval:
        prefix.append("Starting background publish loop (interval_ms=" + interval + ")")
    if missing:
        prefix.append(MISSING)
    require(lines[:len(prefix)] == prefix, "worker header/mode/diagnostic differs")
    values = []
    for line in lines[len(prefix):]:
        raw = line if interval else line.removeprefix("[publish-worker] ")
        require(bool(interval) or line.startswith("[publish-worker] "), "unknown worker output")
        values.append(strict_json(raw.encode()))
    return values


def make_seed(original: Path, target: Path) -> None:
    shutil.copyfile(original, target)
    require(digest(original) == digest(target), "seed copy differs")
    with closing(sqlite3.connect(target)) as db:
        require([row[1] for row in db.execute("PRAGMA table_info(posts)")] ==
                ["id", "title", "slug", "excerpt", "body_source", "body_html", "status", "cover_media_id",
                 "seo_title", "seo_description", "author_id", "published_at", "created_at", "updated_at"], "seed schema changed")
        db.execute("UPDATE posts SET status='scheduled',published_at='2000-01-01 00:00:00' WHERE id=1")
        db.execute("UPDATE posts SET status='scheduled',published_at='2999-01-01 00:00:00' WHERE id=2")
        base = list(db.execute("SELECT * FROM posts WHERE id=1").fetchone())
        for identity, status, published_at in ((3, "scheduled", None), (4, "draft", "2000-01-01 00:00:00"),
                                               (5, "archived", "2000-01-01 00:00:00"),
                                               (6, "published", "2000-01-01 00:00:00"),
                                               (7, "scheduled", "2000-01-01 00:00:00")):
            row = base.copy()
            row[0], row[2], row[6], row[11] = identity, "worker-case-" + str(identity), status, published_at
            db.execute("INSERT INTO posts VALUES(" + ",".join("?" for _ in row) + ")", row)
        db.commit()


def timing_contract(vj: dict, node: dict) -> dict:
    """Compare lifecycle ordering/bounds without requiring equal wall clocks."""
    observations = {}
    for case in ("loop", "nativeCancel"):
        left = vj[case]["timing"]
        right = node[case]["timing"]
        if case == "loop":
            for owner, timing in (("vj", left), ("node", right)):
                require(timing["firstPublicationMs"] is not None and
                        timing["secondPublicationMs"] is not None,
                        f"{owner} loop publication timing is incomplete")
                require(0 < timing["firstPublicationMs"] < timing["secondPublicationMs"] <= 15_000,
                        f"{owner} loop publication ordering/bound violated")
        else:
            for owner, timing in (("vj", left), ("node", right)):
                require(timing["cancellationReadyMs"] is not None and
                        0 < timing["cancellationReadyMs"] <= 15_000,
                        f"{owner} cancellation timing is incomplete or out of bounds")
        observations[case] = {"vj": left, "node": right}
    return observations


def acquire_owner(owner: str, directory: Path, program: Path, binary: Path, node: Path, seed: Path, lane: str, *, gate: Path | None,
                 diagnostic_tiers: bool = False) -> dict:
    directory.mkdir(parents=True)
    records = {}
    retained_clocks = {}
    base_command = [str(binary), "run", str(program)] if owner == "vj" else [str(node), str(ROOT / "benchmarks/http/nodeVjblogPublishWorker.mjs")]
    for case in ("missing", "once", "idempotent", "loop", "sqlFailure", "nativeCancel"):
        runtime = directory / ("once-runtime" if case == "idempotent" else case + "-runtime")
        case_started_monotonic = time.monotonic()
        timing = {"firstPublicationMs": None, "secondPublicationMs": None,
                  "cancellationReadyMs": None, "processLifetimeMs": None}
        if case != "idempotent":
            (runtime / "data").mkdir(parents=True)
            if case != "missing":
                shutil.copyfile(seed, runtime / "data/vjblog.db")
        database = runtime / "data/vjblog.db"
        interval = "1000" if case == "loop" else "60000" if case == "nativeCancel" else ""
        if case in ("sqlFailure", "nativeCancel"):
            with closing(sqlite3.connect(database)) as db:
                sql = ("SELECT RAISE(ABORT,'diagnostic publication failure');" if case == "sqlFailure" else
                       "SELECT (WITH RECURSIVE counter(n) AS (SELECT 1 UNION ALL SELECT n+1 FROM counter WHERE n<1000000000) SELECT sum(n) FROM counter);")
                db.executescript("CREATE TRIGGER publication_control BEFORE UPDATE ON posts BEGIN " + sql + " END;")
        before = snapshot(database) if case != "missing" else {"schema": [], "rows": {}}
        before_files = inventory(runtime)
        write_json(directory / (case + "-before.json"), {"database": before, "files": before_files})
        environment = {"VJ_ENV": "production", "VJBLOG_ROOT": str(runtime), "VJ_ARTIFACT_ROOT": str(binary.parent.parent),
                       "VJBLOG_SQLITE_PROFILE": "rollback-full", "VJBLOG_WORKER_INTERVAL_MS": interval}
        started = time.time()
        if owner == "node":
            require(gate is not None, "Node worker acquisition requires its pinned gate")
            require_candidate_correctness(gate)
        with Process(directory / case, base_command, environment,
                     diagnostic_tiers=diagnostic_tiers) as worker:
            if case in ("loop", "nativeCancel"):
                deadline = time.monotonic() + 15
                consecutive, released, probes = 0, False, []
                while True:
                    require(worker.process.poll() is None and time.monotonic() < deadline, "worker did not reach pending/iteration boundary")
                    text = (worker.directory / "stdout").read_text()
                    if "Starting background publish loop" not in text or not text.endswith("\n"):
                        time.sleep(0.01)
                        continue
                    if case == "loop":
                        outputs = read_output(worker, runtime, interval=interval, captured=text)
                        if outputs and not released:
                            require(json_equal(outputs, [result(2)]), "first loop result differs")
                            timing["firstPublicationMs"] = (time.monotonic() - case_started_monotonic) * 1000
                            canonical_state(before, snapshot(database), {1, 7}, started, time.time())
                            with closing(sqlite3.connect(database)) as db:
                                db.execute("UPDATE posts SET published_at='2000-01-01 00:00:00' WHERE id=2")
                                db.commit()
                            released = True
                            write_json(worker.directory / "external-release.json", {"afterValidatedIteration": 1, "sql": "UPDATE posts SET published_at='2000-01-01 00:00:00' WHERE id=2"})
                        if len(outputs) >= 2:
                            require(json_equal(outputs, [result(2), result(1)]), "loop output population differs")
                            timing["secondPublicationMs"] = (time.monotonic() - case_started_monotonic) * 1000
                            break
                    else:
                        with closing(sqlite3.connect(database, timeout=0)) as db:
                            try:
                                db.execute("BEGIN IMMEDIATE")
                                db.rollback()
                                consecutive = 0
                                code = sqlite3.SQLITE_OK
                            except sqlite3.OperationalError as error:
                                require(error.sqlite_errorcode == sqlite3.SQLITE_BUSY, "unexpected native witness failure")
                                consecutive += 1
                                code = error.sqlite_errorcode
                        probes.append({"monotonic": time.monotonic(), "sqliteCode": code})
                        write_json(worker.directory / "writer-probes.json", {"observations": probes, "consecutiveBusy": consecutive})
                        if consecutive == 3:
                            timing["cancellationReadyMs"] = (time.monotonic() - case_started_monotonic) * 1000
                            break
                    time.sleep(0.02)
                worker.finish(10, terminate=True)
            else:
                worker.finish(30, expected_exit=1 if case == "missing" else 0)
        stopped = time.time()
        timing["processLifetimeMs"] = (time.monotonic() - case_started_monotonic) * 1000
        values = read_output(worker, runtime, interval=interval, missing=case == "missing")
        expected = [result(2)] if case == "once" else [result(0)] if case == "idempotent" else [result(2), result(1)] if case == "loop" else [ERROR_RESULT] if case == "sqlFailure" else []
        require(json_equal(values, expected), "worker result differs: " + case)
        stderr = (worker.directory / "stderr").read_text().splitlines()
        validate_stderr(owner, case, stderr)
        after = snapshot(database)
        if case == "missing":
            require(after == before, "worker repaired missing schema")
            normalized = after
        else:
            published = {1, 7} if case == "once" else {1, 2, 7} if case == "loop" else set()
            normalized = canonical_state(before, after, published, started, stopped, released=case == "loop")
            if case == "once":
                retained_clocks = {row[0]: row[13] for row in after["rows"]["posts"] if row[0] in published}
            if case == "idempotent":
                normalized["rows"]["posts"] = [list(row) for row in normalized["rows"]["posts"]]
                for row in normalized["rows"]["posts"]:
                    if row[0] in retained_clocks:
                        require(row[13] == retained_clocks[row[0]], "idempotent run changed a proven prior commit clock")
                        row[13] = "<validated-publication-clock>"
        after_files = inventory(runtime)
        require(after_files == before_files, "unexpected owned file/directory effects")
        exclusive(database)
        if owner == "vj":
            verify_lane_trace(worker.directory, lane, diagnostic_tiers=diagnostic_tiers,
                              allow_forced_exit=case in ("loop", "nativeCancel"),
                              expected_exit=1 if case == "missing" else 0)
        records[case] = {"exit": 1 if case == "missing" else 0, "results": values,
                         "database": normalized, "files": after_files, "timing": timing,
                         "validated": True}
        write_json(directory / (case + "-after.json"), {"database": after, "files": after_files})
        write_json(directory / "validated-cases.json", records)
    return records


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--gate", type=Path)
    parser.add_argument("--vj-only", action="store_true",
                        help="acquire all three VJ worker lanes without admitting a Node comparison")
    parser.add_argument("--seed", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--node", type=Path, default=Path(shutil.which("node") or "node"))
    parser.add_argument("--diagnostic-tiers", action="store_true",
                        help="record tier counters for the real worker loop and cancellation cases")
    args = parser.parse_args()
    require(args.vj_only or args.gate is not None, "--gate is required unless --vj-only is selected")
    binary, node, directory = args.binary.resolve(), args.node.resolve(), args.evidence.resolve()
    candidate_mode = os.environ.get("VJ_ALLOW_CANDIDATE_CORRECTNESS") == "1"
    gate = (qualify_gate(args.gate.resolve(), binary, candidate_mode=candidate_mode)
            if not args.vj_only else None)
    if not args.vj_only:
        prerequisite = {"status": gate["status"], "performance": "unknown"}
    directory.mkdir(parents=True, exist_ok=False)
    base = {binary, args.seed.resolve(), Path(sys.executable).resolve(), Path(__file__).resolve(), GROUP_OWNER_PATH,
            Path(__file__).parent / "check_http_application_equivalence.py", Path(__file__).parent / "check_vjblog_application_equivalence.py",
            Path(__file__).parent / "check_vjblog_worker_ownership.py", Path(__file__).parent / "check_vj_service_correctness.py"}
    if not args.vj_only:
        base.update({node, args.gate.resolve()})
        base.update(p for p in (ROOT / "benchmarks/http").iterdir() if p.is_file() and p.suffix in (".mjs", ".cjs", ".json"))
    base.update(p for p in (ROOT / "vjblog").rglob("*.vj"))
    dependencies = [binary.parent.parent / "stdlib", binary.parent.parent / "cpp-runtime/stdlib", Path(cryptography.__file__).parent]
    if not args.vj_only:
        dependencies.append(ROOT / "benchmarks/http/node_modules")
    before_inputs = input_inventory(base, dependencies)
    write_json(directory / "inputs.json", before_inputs)
    if not args.vj_only:
        write_json(directory / "prerequisite-admission.json", prerequisite)
    seed = directory / "seed.db"
    make_seed(args.seed.resolve(), seed)
    write_json(directory / "seed-provenance.json", {"source": str(args.seed.resolve()), "sourceSha256": digest(args.seed),
               "resultSha256": digest(seed), "postIds": list(range(1, 8)), "due": [1, 7], "future": [2], "nullTime": [3], "unchangedStatuses": [4, 5, 6]})
    report = {"status": "running", "scope": "VJ-only" if args.vj_only else "VJ-vs-Node",
              "fullBlogEquivalence": False, "performance": "unknown", "nodeRatios": "unknown", "lanes": {}}
    generated = {str(seed): digest(seed)}
    try:
        for lane in ("source", "program", "aot"):
            program = ROOT / "vjblog/worker.vj"
            if lane != "source":
                program = directory / (lane + ".vjp")
                command = [str(binary), "build", str(ROOT / "vjblog/worker.vj"), "--emit", "program", "-o", str(program)]
                if lane == "aot":
                    command.append("--aot")
                with Process(directory / (lane + "-build"), command, {"VJ_ARTIFACT_ROOT": str(binary.parent.parent)}) as build:
                    build.finish(120)
                for artifact in program.parent.glob(program.name + "*"):
                    if artifact.is_file():
                        require(str(artifact) not in generated or generated[str(artifact)] == digest(artifact), "generated artifact identity changed")
                        generated[str(artifact)] = digest(artifact)
                write_json(directory / "generated-inputs.json", generated)
            vj = acquire_owner("vj", directory / lane / "vj", program, binary, node, seed, lane,
                               gate=args.gate.resolve() if args.gate is not None else None,
                               diagnostic_tiers=args.diagnostic_tiers)
            if args.vj_only:
                report["lanes"][lane] = {"validatedCases": len(vj), "nodeComparisons": "not run"}
            else:
                node_result = acquire_owner("node", directory / lane / "node", program, binary, node, seed, lane,
                                            gate=args.gate.resolve(), diagnostic_tiers=False)
                comparable_vj = {case: {key: value for key, value in record.items() if key != "timing"}
                                 for case, record in vj.items()}
                comparable_node = {case: {key: value for key, value in record.items() if key != "timing"}
                                   for case, record in node_result.items()}
                require(json_equal(json.loads(json.dumps(comparable_vj)),
                                   json.loads(json.dumps(comparable_node))),
                        "worker outputs/effects differ: " + lane)
                report["lanes"][lane] = {"matchingCasePairs": len(vj), "mismatches": 0,
                                         "timingContract": timing_contract(vj, node_result)}
            write_json(directory / "acceptance.json", report)
        require(input_inventory(base, dependencies) == before_inputs,
                "consumed inputs changed")
        require(all(digest(Path(name)) == sha for name, sha in generated.items()), "generated inputs changed")
        if not args.vj_only:
            qualify_gate(args.gate.resolve(), binary, candidate_mode=candidate_mode)
            report.update(status="passed-bounded-worker-equivalence", matchingCasePairs=18, inputStability="verified")
        else:
            report.update(status="passed-vj-only-worker-equivalence", validatedCases=sum(row["validatedCases"] for row in report["lanes"].values()), inputStability="verified", nodeComparisons="not run")
    except BaseException as error:
        report.update(status="failed", error=repr(error))
        raise
    finally:
        write_json(directory / "generated-inputs.json", generated)
        write_json(directory / "acceptance.json", report)


if __name__ == "__main__":
    for name in (signal.SIGTERM, signal.SIGHUP):
        signal.signal(name, interrupted)
    main()
