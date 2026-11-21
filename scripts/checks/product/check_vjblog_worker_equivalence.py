#!/usr/bin/env python3
"""Validate ordinary worker outputs and complete effects, never performance."""
from __future__ import annotations

import argparse
from contextlib import closing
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
from correctness_admission import finish_candidate_correctness, qualify_gate, require_candidate_correctness
from vjblog_worker_result_contract import ERROR_RESULT, POLICY, result, timing_contract, validate_stderr

def inventory(runtime: Path) -> dict:
    skipped = {"data/vjblog.db" + suffix for suffix in ("", "-wal", "-shm", "-journal")}
    return {"directories": sorted(str(p.relative_to(runtime)) for p in runtime.rglob("*") if p.is_dir()),
            "files": {str(p.relative_to(runtime)): digest(p) for p in runtime.rglob("*")
                      if p.is_file() and str(p.relative_to(runtime)) not in skipped}}


from vjblog_worker_raw_contract import MISSING, canonical_state, read_output


def make_seed(original: Path, target: Path) -> None:
    shutil.copyfile(original, target)
    require(digest(original) == digest(target), "seed copy differs")
    with closing(sqlite3.connect(target)) as db:
        db.execute("UPDATE posts SET status='scheduled',published_at='2000-01-01 00:00:00' WHERE id=1")
        db.execute("UPDATE posts SET status='scheduled',published_at='2999-01-01 00:00:00' WHERE id=2")
        for identity, status, published_at in ((3, "scheduled", None), (4, "draft", "2000-01-01 00:00:00"),
                                               (5, "archived", "2000-01-01 00:00:00"),
                                               (6, "published", "2000-01-01 00:00:00"),
                                               (7, "scheduled", "2000-01-01 00:00:00")):
            inserted = db.execute(
                """
                INSERT INTO posts (
                    id, title, slug, excerpt, body_source, body_html, status, cover_media_id,
                    seo_title, seo_description, author_id, published_at, created_at, updated_at
                )
                SELECT ?, title, ?, excerpt, body_source, body_html, ?, cover_media_id,
                       seo_title, seo_description, author_id, ?, created_at, updated_at
                FROM posts WHERE id = 1
                """,
                (identity, f"worker-case-{identity}", status, published_at),
            )
            require(inserted.rowcount == 1, "seed post 1 is missing")
        db.commit()


def acquire_owner(owner: str, directory: Path, program: Path, binary: Path, node: Path, seed: Path, lane: str, *, gate: Path | None,
                 diagnostic_tiers: bool = False, cases: tuple[str, ...] | None = None) -> dict:
    directory.mkdir(parents=True)
    records = {}
    base_command = [str(binary), "run", str(program)] if owner == "vj" else [str(node), str(ROOT / "benchmarks/http/nodeVjblogPublishWorker.mjs")]
    for case in cases or ("missing", "once", "idempotent", "loop", "sqlFailure", "nativeCancel"):
        runtime = directory / (case + "-runtime")
        case_started_monotonic = time.monotonic()
        timing = {"firstPublicationMs": None, "secondPublicationMs": None,
                  "cancellationReadyMs": None, "processLifetimeMs": None}
        (runtime / "data").mkdir(parents=True)
        if case != "missing":
            shutil.copyfile(seed, runtime / "data/vjblog.db")
        database = runtime / "data/vjblog.db"
        if case == "idempotent":
            with closing(sqlite3.connect(database)) as db:
                db.execute("UPDATE posts SET status='published',updated_at='2000-01-01 00:00:00' WHERE id IN (1,7)")
                db.commit()
        interval = "1000" if case == "loop" else "60000" if case == "nativeCancel" else ""
        if case in ("sqlFailure", "nativeCancel"):
            with closing(sqlite3.connect(database)) as db:
                sql = ("SELECT RAISE(ABORT,'diagnostic publication failure');" if case == "sqlFailure" else
                       "SELECT (WITH RECURSIVE counter(n) AS (SELECT 1 UNION ALL SELECT n+1 FROM counter WHERE n<1000000000) SELECT sum(n) FROM counter);")
                db.executescript("CREATE TRIGGER publication_control BEFORE UPDATE ON posts BEGIN " + sql + " END;")
        before = snapshot(database) if case != "missing" else {"schema": [], "rows": {}}
        before_files = inventory(runtime)
        started = time.time()
        write_json(directory / (case + "-before.json"), {"database": before, "files": before_files,
                                                          "startedUnixSeconds": started})
        environment = {"VJ_ENV": "production", "VJBLOG_ROOT": str(runtime), "VJ_ARTIFACT_ROOT": str(binary.parent.parent),
                       "VJBLOG_SQLITE_PROFILE": "rollback-full", "VJBLOG_WORKER_INTERVAL_MS": interval}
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
                            canonical_state(before, snapshot(database), {1, 7}, started, time.time(),
                                            publication_batches=(2,))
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
            batches = (2,) if case == "once" else (2, 1) if case == "loop" else ()
            normalized = canonical_state(before, after, published, started, stopped,
                                         released=case == "loop", publication_batches=batches)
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
        write_json(directory / (case + "-after.json"), {"database": after, "files": after_files,
                                                        "stoppedUnixSeconds": stopped})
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
    parser.add_argument("--lane", choices=("source", "program", "aot"),
                        help="run one independent VJ execution lane")
    parser.add_argument("--case", choices=("missing", "once", "idempotent", "loop", "sqlFailure", "nativeCancel"),
                        help="run one independent worker case")
    parser.add_argument("--candidate-correctness", action="store_true")
    parser.add_argument("--prerequisite-lease", type=Path)
    parser.add_argument("--lease-snapshots", type=Path)
    args = parser.parse_args()
    require((args.lane is None) == (args.case is None), "--lane and --case must be selected together")
    require(args.vj_only or args.gate is not None, "--gate is required unless --vj-only is selected")
    if args.candidate_correctness:
        os.environ["VJ_ALLOW_CANDIDATE_CORRECTNESS"] = "1"
    binary, node, directory = args.binary.resolve(), args.node.resolve(), args.evidence.resolve()
    candidate_mode = os.environ.get("VJ_ALLOW_CANDIDATE_CORRECTNESS") == "1"
    gate = (qualify_gate(args.gate.resolve(), binary, candidate_mode=candidate_mode,
                         lease_receipt=args.prerequisite_lease, lease_snapshots=args.lease_snapshots)
            if not args.vj_only else None)
    if not args.vj_only:
        prerequisite = {"status": gate["status"], "performance": "unknown"}
    directory.mkdir(parents=True, exist_ok=False)
    base = {binary, args.seed.resolve(), Path(sys.executable).resolve(), Path(__file__).resolve(), GROUP_OWNER_PATH,
            Path(__file__).parent / "check_http_application_equivalence.py", Path(__file__).parent / "check_vjblog_application_equivalence.py",
            Path(__file__).parent / "check_vjblog_worker_ownership.py", Path(__file__).parent / "check_vj_service_correctness.py"}
    if not args.vj_only:
        base.update({node, args.gate.resolve()})
        if args.prerequisite_lease is not None:
            base.add(args.prerequisite_lease.resolve(strict=True))
        if args.lease_snapshots is not None:
            base.add(args.lease_snapshots.resolve(strict=True))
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
        for lane in ((args.lane,) if args.lane else ("source", "program", "aot")):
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
                               diagnostic_tiers=args.diagnostic_tiers,
                               cases=(args.case,) if args.case else None)
            if args.vj_only:
                report["lanes"][lane] = {"validatedCases": len(vj), "nodeComparisons": "not run"}
            else:
                node_result = acquire_owner("node", directory / lane / "node", program, binary, node, seed, lane,
                                            gate=args.gate.resolve(), diagnostic_tiers=False,
                                            cases=(args.case,) if args.case else None)
                comparable_vj = {case: {key: value for key, value in record.items() if key != "timing"}
                                 for case, record in vj.items()}
                comparable_node = {case: {key: value for key, value in record.items() if key != "timing"}
                                   for case, record in node_result.items()}
                require(json_equal(json.loads(json.dumps(comparable_vj)),
                                   json.loads(json.dumps(comparable_node))),
                        "worker outputs/effects differ: " + lane)
                report["lanes"][lane] = {"matchingCasePairs": len(vj), "mismatches": 0,
                                         "timingContract": timing_contract(
                                             vj, node_result,
                                             cases=((args.case,) if args.case in ("loop", "nativeCancel") else ())
                                             if args.case else ("loop", "nativeCancel"))}
            write_json(directory / "acceptance.json", report)
        require(input_inventory(base, dependencies) == before_inputs,
                "consumed inputs changed")
        require(all(digest(Path(name)) == sha for name, sha in generated.items()), "generated inputs changed")
        if not args.vj_only:
            finish_candidate_correctness(args.gate.resolve(), binary)
            report.update(status="passed-bounded-worker-module" if args.case else "passed-bounded-worker-equivalence",
                          matchingCasePairs=sum(row["matchingCasePairs"] for row in report["lanes"].values()),
                          inputStability="verified")
        else:
            report.update(status="passed-vj-only-worker-module" if args.case else "passed-vj-only-worker-equivalence", validatedCases=sum(row["validatedCases"] for row in report["lanes"].values()), inputStability="verified", nodeComparisons="not run")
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
