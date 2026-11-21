#!/usr/bin/env python3
"""Validate the ordinary publication worker without running a Node comparison."""
from __future__ import annotations

import argparse
from contextlib import closing
import json
from pathlib import Path
import signal
import shutil
import sqlite3
import sys
import time

from check_vj_service_correctness import GROUP_OWNER_PATH, Process, REPOSITORY_ROOT as ROOT, digest, json_equal, require, strict_json, write_json

from vjblog_worker_raw_contract import require_publication_clock


class AcquisitionInterrupted(BaseException):
    pass


def interrupted(number: int, _frame: object) -> None:
    for name in (signal.SIGTERM, signal.SIGHUP):
        signal.signal(name, signal.SIG_IGN)
    raise AcquisitionInterrupted("acquisition interrupted by signal " + str(number))


def inputs(binary: Path) -> dict[str, str]:
    paths = {binary, Path(sys.executable).resolve(), Path(__file__).resolve(), GROUP_OWNER_PATH,
             ROOT / "scripts/checks/product/check_vj_service_correctness.py",
             ROOT / "scripts/checks/product/vjblog_worker_raw_contract.py", ROOT / "vj.json",
             binary.parent.parent / "CPP-BUILD.json"}
    for root in (ROOT / "vjblog", binary.parent.parent / "stdlib", binary.parent.parent / "cpp-runtime/stdlib"):
        paths.update(path for path in root.rglob("*") if path.is_file() and
                     path.suffix in {".vj", ".json", ".vjp", ".vjsi"} and
                     not set(path.relative_to(root).parts) & {"node_modules", ".git", ".cache", ".vjbuild"})
    prefix = binary.parent.parent
    paths.update(path for path in prefix.rglob("*") if path.is_file() and
                 not set(path.relative_to(prefix).parts) & {".vj-stdlib-dependency-diagnostic", ".cache", ".vjbuild"})
    return {str(path): digest(path) for path in sorted(paths)}


def snapshot(path: Path) -> dict:
    with closing(sqlite3.connect(path)) as db:
        tables = [row[0] for row in db.execute("SELECT name FROM sqlite_master WHERE type='table' ORDER BY name")]
        state = {"schema": db.execute("SELECT type,name,tbl_name,sql FROM sqlite_master ORDER BY type,name").fetchall(),
                 "rows": {table: db.execute('SELECT * FROM "' + table.replace('"', '""') + '" ORDER BY rowid').fetchall()
                          for table in tables}}
        if "posts" in tables:
            state["postColumns"] = [column[0] for column in db.execute("SELECT * FROM posts LIMIT 0").description]
        return state


def exclusive(path: Path) -> None:
    with closing(sqlite3.connect(path, timeout=1)) as db:
        db.execute("BEGIN EXCLUSIVE")
        db.rollback()


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--seed", type=Path, required=True, help="Closed migrated database file")
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    binary, directory = args.binary.resolve(), args.evidence.resolve()
    directory.mkdir(parents=True, exist_ok=False)
    source = ROOT / "vjblog/worker.vj"
    seed = directory / "seed.db"
    shutil.copyfile(args.seed, seed)
    seed_source = {"path": str(args.seed.resolve()), "sha256": digest(args.seed)}
    with closing(sqlite3.connect(seed)) as db:
        db.execute("UPDATE posts SET published_at='2999-01-01 00:00:00' WHERE status='scheduled' AND published_at IS NOT NULL")
        db.commit()
    write_json(directory / "seed-provenance.json", {"source": seed_source,
               "transformation": "UPDATE posts SET published_at='2999-01-01 00:00:00' WHERE status='scheduled' AND published_at IS NOT NULL",
               "resultSha256": digest(seed)})
    consumed = inputs(binary)
    identities = {**consumed, str(seed): digest(seed)}
    write_json(directory / "inputs.json", identities)
    report = {"status": "in-progress", "performance": "unknown", "nodeComparisons": "not run", "lanes": {}}
    try:
        for lane in ("source", "program", "aot"):
            program = source
            if lane != "source":
                program = directory / (lane + ".vjp")
                command = [str(binary), "build", str(source), "--emit", "program", "-o", str(program)]
                if lane == "aot":
                    command.append("--aot")
                with Process(directory / lane / "build", command, {"VJ_ARTIFACT_ROOT": str(binary.parent.parent)}) as build:
                    build.finish(120)
                identities[str(program)] = digest(program)
            runtime = directory / lane / "runtime"
            (runtime / "data").mkdir(parents=True)
            database = runtime / "data/vjblog.db"
            shutil.copyfile(seed, database)
            environment = {"VJ_ARTIFACT_ROOT": str(binary.parent.parent), "VJ_ENV": "production", "VJBLOG_ROOT": str(runtime)}
            before = snapshot(database)
            with closing(sqlite3.connect(database)) as db:
                require(db.execute("SELECT status FROM posts WHERE id=1").fetchone() == ("published",), "seed lacks published post id=1")
                require(db.execute("SELECT count(*) FROM posts WHERE id!=1 AND status='scheduled' AND published_at='2999-01-01 00:00:00'").fetchone()[0] > 0,
                        "seed lacks distinct future scheduled post")
            with Process(directory / lane / "once", [str(binary), "run", str(program)], environment) as once:
                once.finish(30)
            lines = (once.directory / "stdout").read_text().splitlines()
            outputs = [strict_json(line.removeprefix("[publish-worker] ").encode()) for line in lines if line.startswith("[publish-worker] ")]
            require(json_equal(outputs, [{"status": "ok", "published_count": 0, "message": ""}]), "production worker requires credentials or mutates seed")
            require(snapshot(database) == before, "readiness/idle publication changed schema or rows")
            exclusive(database)

            with closing(sqlite3.connect(database)) as db:
                db.execute("UPDATE posts SET status='scheduled',published_at='2000-01-01 00:00:00' WHERE id=1")
                db.commit()
            started = time.time()
            with Process(directory / lane / "loop", [str(binary), "run", str(program)],
                         {**environment, "VJBLOG_WORKER_INTERVAL_MS": "1000"}) as loop:
                deadline = time.monotonic() + 15
                while True:
                    with closing(sqlite3.connect(database)) as db:
                        published = db.execute("SELECT status FROM posts WHERE id=1").fetchone() == ("published",)
                    emitted = [strict_json(line.encode()) for line in (loop.directory / "stdout").read_text().splitlines()
                               if line.startswith('{"')]
                    if published and emitted:
                        require(json_equal(emitted[0], {"status": "ok", "published_count": 1, "message": ""}), "loop output does not validate publication")
                        break
                    require(loop.process.poll() is None and time.monotonic() < deadline, "worker did not publish due post")
                    time.sleep(0.02)
                loop.finish(10, terminate=True)
            finished = time.time()
            after = snapshot(database)
            require(after["schema"] == before["schema"], "worker performed schema migration")
            for table in before["rows"]:
                if table != "posts":
                    require(after["rows"][table] == before["rows"][table], "worker changed non-publication table " + table)
            columns = before["postColumns"]
            require(columns == after["postColumns"], "worker changed post columns")
            old_posts = [dict(zip(columns, row)) for row in before["rows"]["posts"]]
            new_posts = [dict(zip(columns, row)) for row in after["rows"]["posts"]]
            require(len(old_posts) == len(new_posts), "worker changed post population")
            for old, new in zip(old_posts, new_posts):
                if old["id"] == 1:
                    require(new["status"] == "published" and new["published_at"] == "2000-01-01 00:00:00", "due publication failed")
                    require_publication_clock(new["updated_at"], started, finished)
                    old = {**old, "published_at": new["published_at"], "updated_at": new["updated_at"]}
                require(old == new, "worker changed unrelated post data")
            exclusive(database)

            busy_root = directory / lane / "native-cancellation-runtime"
            (busy_root / "data").mkdir(parents=True)
            busy_database = busy_root / "data/vjblog.db"
            shutil.copyfile(seed, busy_database)
            with closing(sqlite3.connect(busy_database)) as db:
                db.executescript("""UPDATE posts SET status='scheduled',published_at='2000-01-01 00:00:00' WHERE id=1;
                    CREATE TRIGGER slow_publication BEFORE UPDATE ON posts BEGIN
                    SELECT (WITH RECURSIVE counter(n) AS (SELECT 1 UNION ALL SELECT n+1 FROM counter WHERE n<1000000000) SELECT sum(n) FROM counter);
                    END;""")
            busy_before = snapshot(busy_database)
            probes = []
            with Process(directory / lane / "native-cancellation", [str(binary), "run", str(program)],
                         {**environment, "VJBLOG_ROOT": str(busy_root), "VJBLOG_WORKER_INTERVAL_MS": "60000"}) as busy:
                deadline = time.monotonic() + 15
                consecutive = 0
                write_json(busy.directory / "writer-probes.json", {"observations": probes, "consecutiveBusy": consecutive})
                while consecutive < 3:
                    require(busy.process.poll() is None and time.monotonic() < deadline, "worker did not enter native UPDATE")
                    if "Starting background publish loop" in (busy.directory / "stdout").read_text():
                        with closing(sqlite3.connect(busy_database, timeout=0)) as db:
                            try:
                                db.execute("BEGIN IMMEDIATE")
                                db.rollback()
                                consecutive = 0
                                probes.append({"monotonic": time.monotonic(), "sqliteCode": sqlite3.SQLITE_OK})
                            except sqlite3.OperationalError as error:
                                require(error.sqlite_errorcode == sqlite3.SQLITE_BUSY, "unexpected writer probe failure")
                                consecutive += 1
                                probes.append({"monotonic": time.monotonic(), "sqliteCode": error.sqlite_errorcode})
                        write_json(busy.directory / "writer-probes.json", {"observations": probes, "consecutiveBusy": consecutive})
                    time.sleep(0.02)
                # This isolated database has exactly one writer. Readiness already
                # returned; the slow publication trigger holds its write lease.
                busy.finish(10, terminate=True)
            require(snapshot(busy_database) == busy_before, "cancelled native UPDATE changed database")
            require(not any(line.startswith('{"') for line in (busy.directory / "stdout").read_text().splitlines()),
                    "cancelled publication emitted a completed result")
            exclusive(busy_database)

            empty = directory / lane / "empty-runtime"
            with Process(directory / lane / "missing-schema", [str(binary), "run", str(program)],
                         {**environment, "VJBLOG_ROOT": str(empty)}) as missing:
                missing.finish(30, expected_exit=1)
            require("schema is not ready" in (missing.directory / "stdout").read_text(), "missing schema diagnostic absent")
            require(snapshot(empty / "data/vjblog.db") == {"schema": [], "rows": {}}, "worker bootstrapped missing schema")
            report["lanes"][lane] = {"productionWithoutAdmin": "passed", "schemaAndSeedPreserved": "passed",
                                     "dueAndFutureEffects": "passed", "loopSignalShutdownAndClose": "passed",
                                     "activeNativeCancellationAndRollback": "passed; isolated writer lease witnessed after readiness",
                                     "missingSchemaDiagnostic": "passed", "missingSchemaExit": 1,
                                     "failureExitContract": "passed for missing required schema"}
        require(inputs(binary) == consumed, "consumed input closure changed")
        for path, sha in identities.items():
            require(digest(Path(path)) == sha, "input changed: " + path)
        report["status"] = "passed-scoped"
    except BaseException as error:
        report.update(status="failed", error=str(error))
        raise
    finally:
        write_json(directory / "inputs.json", identities)
        write_json(directory / "acceptance.json", report)
    print(json.dumps(report))


if __name__ == "__main__":
    for name in (signal.SIGTERM, signal.SIGHUP):
        signal.signal(name, interrupted)
    main()
