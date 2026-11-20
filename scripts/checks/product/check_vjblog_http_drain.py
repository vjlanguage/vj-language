#!/usr/bin/env python3
"""Validate ordinary pending Blog write drain and client cancellation equivalence."""
from __future__ import annotations
import argparse
import base64
from contextlib import closing
import cryptography
import http.client
import json
import os
from pathlib import Path
import select
import shutil
import signal
import socket
import sqlite3
import struct
import sys
import time
from check_http_application_equivalence import input_inventory
from check_vj_service_correctness import Client, Process, Response, REPOSITORY_ROOT as ROOT, digest, json_equal, require, validate_response, verify_lane_trace, write_json
from check_vjblog_application_equivalence import Flow, POLICIES
from correctness_admission import finish_candidate_correctness, qualify_gate
from check_vjblog_worker_equivalence import inventory
from check_vjblog_worker_ownership import exclusive, interrupted, snapshot

CASES = ("drainComplete", "clientCancel", "drainCancel")
LANES = ("source", "program", "aot")


def selected_matrix(lane: str | None, case: str | None) -> tuple[tuple[str, str], ...]:
    """Select independent lane/case pairs without changing their owners."""
    if lane is not None and lane not in LANES:
        raise ValueError(f"unknown HTTP drain lane: {lane}")
    if case is not None and case not in CASES:
        raise ValueError(f"unknown HTTP drain case: {case}")
    return tuple((selected_lane, selected_case)
                 for selected_lane in LANES if lane is None or selected_lane == lane
                 for selected_case in CASES if case is None or selected_case == case)


BODY = {"title": "Drain post", "slug": "drain-post", "excerpt": "Drain effect", "body_source": "# Drain", "status": "draft", "category_ids": [], "tag_ids": []}
# Keep the ordinary insert path unchanged while giving the cancellation/drain
# witness enough bounded work to observe an active transaction on fast builds.
TRIGGER = "CREATE TRIGGER pending_post_insert BEFORE INSERT ON posts BEGIN SELECT (WITH RECURSIVE counter(n) AS (SELECT 1 UNION ALL SELECT n+1 FROM counter WHERE n<200000000) SELECT sum(n) FROM counter); END;"


def completion_status(matrix: tuple[tuple[str, str], ...], vj_only: bool) -> str:
    complete = matrix == tuple((lane, case) for lane in LANES for case in CASES)
    prefix = "passed-vj-only-http-drain" if vj_only else "passed-bounded-http-drain"
    return prefix if complete else prefix + "-module"


def wait_listener_refused(port: int, record: dict) -> int:
    """Only refusal proves closure; resets and handshake timeouts are inconclusive."""
    deadline = time.monotonic() + 5
    probes = record.setdefault("listenerCloseProbes", [])
    while time.monotonic() < deadline:
        outcome = "connected"
        try:
            with socket.create_connection(("127.0.0.1", port), timeout=min(.1, max(.001, deadline - time.monotonic()))): pass
        except ConnectionRefusedError: outcome = "refused"
        except ConnectionResetError: outcome = "reset"
        except TimeoutError: outcome = "timeout"
        observed = time.time_ns() // 1000
        probes.append({"outcome": outcome, "observedUnixUs": observed})
        if outcome == "refused": return observed
        time.sleep(.001)
    raise RuntimeError("listener refusal not observed before deadline")


def receive_response(connection: socket.socket, directory: Path) -> Response:
    record = {"validated": False}
    try:
        with http.client.HTTPResponse(connection) as reply:
            reply.begin()
            record.update(status=reply.status, headers=reply.getheaders())
            try:
                body = reply.read()
            except http.client.IncompleteRead as error:
                record["bodyBase64"] = base64.b64encode(error.partial).decode()
                raise
        record["bodyBase64"] = base64.b64encode(body).decode()
    except BaseException as error:
        record["transportError"] = repr(error)
        raise
    finally:
        write_json(directory / "response.json", record)
    return Response("pending-drain", record["status"], record["headers"], body)


def canonical_snapshot(flow: Flow, raw: dict) -> dict:
    tables = {}
    with closing(sqlite3.connect(flow.database)) as db:
        for table, rows in raw["rows"].items():
            quoted = '"' + table.replace('"', '""') + '"'
            columns = [row[1] for row in db.execute("PRAGMA table_info(" + quoted + ")")]
            tables[table] = [flow.canonical(dict(zip(columns, row, strict=True))) for row in rows]
    return {"schema": json.loads(json.dumps(raw["schema"])), "rows": tables}


def validate_effects(before: dict, after: dict, schema_before: dict, schema_after: dict, complete: bool) -> None:
    require(schema_before["schema"] == schema_after["schema"], "request changed schema")
    require(before["files"] == after["files"], "request changed unrelated files")
    if not complete:
        require(json_equal(before, after) and json_equal(schema_before, schema_after), "canceled insertion persisted effects")
        return
    require(before["tables"].keys() == after["tables"].keys(), "table population differs")
    for table, old in before["tables"].items():
        new = after["tables"][table]
        if table in ("posts", "post_revisions"):
            require(len(new) == len(old) + 1 and json_equal(new[:-1], old), "post/revision population differs: " + table)
        else:
            require(json_equal(new, old), "unrelated table changed: " + table)
    post = after["tables"]["posts"][-1]
    require(post["slug"] == "drain-post" and post["title"] == BODY["title"] and post["status"] == "draft"
            and post["body_source"] == BODY["body_source"] and post["body_html"] == '<h1 id="drain">Drain</h1>'
            and post["created_at"] == "@current-time" and post["updated_at"] == "@current-time", "created post business effect differs")
    revision = after["tables"]["post_revisions"][-1]
    require(revision["post_id"] == post["id"] and revision["slug"] == post["slug"] and revision["body_html"] == post["body_html"], "post revision effect differs")
    # Include internal SQLite bookkeeping in the paired snapshot too. Only the
    # two insert-owned sequence entries may change within an owner's execution.
    if "sqlite_sequence" in schema_before["rows"]:
        old = dict(schema_before["rows"]["sqlite_sequence"])
        new = dict(schema_after["rows"]["sqlite_sequence"])
        for name in new.keys() | old.keys():
            expected = post["id"] if name == "posts" else revision["id"] if name == "post_revisions" else old.get(name)
            require(new.get(name) == expected, "unexpected sequence effect: " + name)


def pending_writer(database: Path, connection: socket.socket, process: Process, directory: Path) -> None:
    # The component scheduler admits the HTTP task asynchronously.  Give the
    # request one bounded scheduling quantum before probing SQLite; otherwise
    # a fast producer can complete the socket response before the witness has
    # observed the transaction lock, producing a false negative.
    time.sleep(0.02)
    probes, consecutive, deadline = [], 0, time.monotonic() + 10
    while consecutive < 3:
        require(time.monotonic() < deadline and process.process.poll() is None, "missing active native writer")
        if select.select([connection], [], [], 0)[0]:
            try:
                preview = connection.recv(4096, socket.MSG_PEEK)
                write_json(directory / "pending-response-preview.json", {
                    "bytesBase64": base64.b64encode(preview).decode(),
                })
            except OSError as error:
                write_json(directory / "pending-response-preview.json", {"error": repr(error)})
            require(False, "request completed before pending witness")
        with closing(sqlite3.connect(database, timeout=0)) as db:
            try:
                db.execute("BEGIN IMMEDIATE"); db.rollback(); code, consecutive = sqlite3.SQLITE_OK, 0
            except sqlite3.OperationalError as error:
                require(error.sqlite_errorcode == sqlite3.SQLITE_BUSY, "unexpected writer witness error")
                code, consecutive = error.sqlite_errorcode, consecutive + 1
        probes.append({"unixUs": time.time_ns() // 1000, "sqliteCode": code})
        write_json(directory / "writer-probes.json", {"observations": probes, "consecutiveBusy": consecutive})
        time.sleep(.02)


def observe(owner: str, directory: Path, binary: Path, node: Path, seed: Path, program: Path, lane: str, case: str, *, gate: Path | None, package_root: Path = ROOT / "vjblog") -> dict:
    runtime = directory / "runtime"
    shutil.copytree(seed, runtime)
    database = runtime / "data/vjblog.db"
    with closing(sqlite3.connect(database)) as db:
        db.execute("DROP TRIGGER IF EXISTS pending_post_insert")
    flow = Flow(owner, directory / "process", runtime, binary, str(node), program=program, package_root=package_root,
                correctness_gate=gate,
                candidate_mode=os.environ.get("VJ_ALLOW_CANDIDATE_CORRECTNESS") == "1")
    record = {"status": "acquiring", "owner": owner, "case": case, "lane": lane}
    try:
        with flow.server as process:
            client = Client(process, flow.port, blog=True)
            client.ready(lambda value: value["status"] == "ok")
            # Install the bounded writer witness after the application has
            # opened its pool.  This makes the trigger visible to already
            # initialized SQLite connections as well as newly opened ones.
            with closing(sqlite3.connect(database)) as db:
                db.executescript(TRIGGER)
            flow.step("login", "POST", "/api/auth/login", 200, data={"username": "admin", "password": "admin"}, token_label="login")
            require(flow.records[-1]["valid"], "login prerequisite failed")
            before, full_before, files_before = flow.effects(), snapshot(database), inventory(runtime)
            expected_post_id = max((int(row[0]) for row in full_before["rows"].get("posts", [])), default=0) + 1
            write_json(directory / "before.json", {"effects": before, "snapshot": full_before, "files": files_before})
            body = json.dumps(BODY).encode()
            response_body = None
            with socket.create_connection(("127.0.0.1", flow.port), timeout=120 if case == "drainComplete" else 30) as connection:
                request = (f"POST /api/v1/admin/posts HTTP/1.1\r\nHost: 127.0.0.1:{flow.port}\r\nContent-Type: application/json\r\nContent-Length: {len(body)}\r\nConnection: close\r\nX-Request-ID: pending-drain\r\nAuthorization: Bearer " + flow.values["login-access"] + "\r\n\r\n").encode() + body
                write_json(directory / "request.json", {"method": "POST", "path": "/api/v1/admin/posts", "inputBase64": base64.b64encode(body).decode(), "requestId": "pending-drain"})
                connection.sendall(request)
                pending_writer(database, connection, process, directory)
                require(not select.select([connection], [], [], 0)[0], "request completed before action")
                if case != "clientCancel":
                    record["signalStartedUnixUs"] = time.time_ns() // 1000
                    os.killpg(process.process.pid, signal.SIGTERM)
                    record["listenerClosedUnixUs"] = wait_listener_refused(flow.port, record)
                if case == "drainComplete":
                    response = receive_response(connection, directory)
                    response_body = validate_response(response, 201, lambda value: json_equal(value, {"post": {"id": str(expected_post_id), "slug": "drain-post", "status": "draft"}}), required_headers={**POLICIES, "x-request-id": "pending-drain"})
                    write_json(directory / "response.json", {"status": response.status, "headers": response.headers, "bodyBase64": base64.b64encode(response.body).decode(), "validated": True})
                    process.finish(15)
                else:
                    require(process.process.poll() is None and not select.select([connection], [], [], 0)[0], "request retired before client reset")
                    record["resetStartedUnixUs"] = time.time_ns() // 1000
                    connection.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0)); connection.close()
                    deadline = time.monotonic() + 10
                    while True:
                        try:
                            exclusive(database); break
                        except sqlite3.OperationalError as error:
                            require(error.sqlite_errorcode == sqlite3.SQLITE_BUSY and time.monotonic() < deadline, "native cancellation did not release database")
                            time.sleep(.01)
                    if case == "clientCancel":
                        flow.step("after-reset", "GET", "/health", 200)
                        require(flow.records[-1]["valid"], "application did not recover after cancellation")
                        process.finish(10, terminate=True)
                        record["listenerClosedUnixUs"] = wait_listener_refused(flow.port, record)
                    else:
                        process.finish(10)
            after, full_after, files_after = flow.effects(), snapshot(database), inventory(runtime)
            validate_effects(before, after, full_before, full_after, case == "drainComplete")
            require(files_before == files_after, "owned file/directory effects differ")
            exclusive(database)
            if owner == "vj": verify_lane_trace(process.directory, lane)
            # Canonicalize only the application-owned values already proved by
            # Flow's token, family and bounded-clock validation.
            paired = {"response": response_body, "effects": after, "snapshot": canonical_snapshot(flow, full_after), "files": files_after, "exit": 0}
            write_json(directory / "after.json", {"effects": after, "snapshot": full_after, "files": files_after})
            record.update(status="passed-scoped", paired=paired)
    except BaseException as error:
        record.update(status="failed", error=repr(error)); raise
    finally:
        write_json(directory / "observation.json", record)
    return paired


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--gate", type=Path)
    parser.add_argument("--seed", type=Path, required=True)
    parser.add_argument("--package-root", type=Path, default=ROOT / "vjblog")
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--lane", choices=LANES,
                        help="run one execution lane; omit to run all lanes")
    parser.add_argument("--case", choices=CASES,
                        help="run one drain scenario; omit to run all scenarios")
    parser.add_argument("--vj-only", action="store_true", help="run only the current VJ lanes without starting Node or changing comparison admission")
    parser.add_argument("--candidate-correctness", action="store_true")
    parser.add_argument("--prerequisite-lease", type=Path)
    parser.add_argument("--lease-snapshots", type=Path)
    args = parser.parse_args()
    require(args.lane is not None and args.case is not None, "one lane and scenario are required")
    if args.candidate_correctness:
        os.environ["VJ_ALLOW_CANDIDATE_CORRECTNESS"] = "1"
    binary, seed, directory = args.binary.resolve(), args.seed.resolve(), args.evidence.resolve()
    package_root = args.package_root.resolve(strict=True)
    entry = package_root / "api.vj"
    require(entry.is_file() and (package_root / "vj.json").is_file(), "Blog package inputs are missing")
    matrix = selected_matrix(args.lane, args.case)
    node = Path(shutil.which("node") or "node").resolve()
    require(args.vj_only or args.gate is not None, "--gate is required unless --vj-only is selected")
    if not args.vj_only:
        qualify_gate(args.gate.resolve(), binary,
                     candidate_mode=os.environ.get("VJ_ALLOW_CANDIDATE_CORRECTNESS") == "1",
                     lease_receipt=args.prerequisite_lease, lease_snapshots=args.lease_snapshots)
    directory.mkdir(parents=True, exist_ok=False)
    owners = ("vj",) if args.vj_only else ("vj", "node")
    paths = {binary, Path(sys.executable).resolve(), Path(__file__).resolve(), ROOT / "vj.json", ROOT / "scripts/lib/maintenance/with_vj_build_lock.py"}
    if args.gate is not None:
        paths.add(args.gate.resolve())
    if args.prerequisite_lease is not None:
        paths.add(args.prerequisite_lease.resolve(strict=True))
    if args.lease_snapshots is not None:
        paths.add(args.lease_snapshots.resolve(strict=True))
    if not args.vj_only:
        paths.add(node)
        paths.update(p for p in (ROOT / "benchmarks/http").iterdir() if p.is_file() and p.suffix in {".mjs", ".cjs", ".json"})
    paths.add(package_root / "vj.json")
    paths.update(package_root.rglob("*.vj"))
    paths.update(ROOT / "scripts/checks/product" / name for name in ("check_vj_service_correctness.py", "check_vjblog_application_equivalence.py", "check_vjblog_worker_equivalence.py", "check_vjblog_worker_ownership.py", "check_http_application_equivalence.py", "check_vj_http_computation_cancellation.py"))
    dependencies = [seed, ROOT / "benchmarks/http/node_modules", Path(cryptography.__file__).parent, binary.parent.parent / "stdlib", binary.parent.parent / "cpp-runtime/stdlib"]
    identities = input_inventory(paths, dependencies); write_json(directory / "inputs.json", identities)
    generated, report = {}, {"status": "acquiring", "scope": {"lanes": sorted({lane for lane, _ in matrix}),
        "cases": sorted({case for _, case in matrix})}, "pairs": {}, "fullBlogEquivalence": False,
        "performance": "unknown"}
    try:
        for lane in dict.fromkeys(selected_lane for selected_lane, _ in matrix):
            program = entry
            if lane != "source":
                program = directory / (lane + ".vjp")
                command = [str(binary), "build", str(entry), "--emit", "program", "-o", str(program)] + (["--aot"] if lane == "aot" else [])
                build_env = {"VJ_ARTIFACT_ROOT": str(binary.parent.parent), "VJBLOG_PACKAGE_ROOT": str(package_root)}
                with Process(directory / (lane + "-build"), command, build_env) as build: build.finish(120)
                for artifact in program.parent.glob(program.name + "*"):
                    if artifact.is_file(): generated[str(artifact)] = digest(artifact)
                write_json(directory / "generated-inputs.json", generated)
            for selected_lane, case in matrix:
                if selected_lane != lane:
                    continue
                observed = {owner: observe(owner, directory / lane / case / owner, binary, node, seed, program, lane, case,
                                            gate=args.gate.resolve() if args.gate is not None else None,
                                            package_root=package_root) for owner in owners}
                if not args.vj_only:
                    require(json_equal(observed["vj"], observed["node"]), "pending write effects or response differs: " + lane + "/" + case)
                    report["pairs"][lane + "/" + case] = {"status": "matched", "mismatches": 0}
                else:
                    report["pairs"][lane + "/" + case] = {"status": "passed-vj-only", "mismatches": "unknown"}
                write_json(directory / "acceptance.json", report)
        require(input_inventory(paths, dependencies) == identities and all(digest(Path(name)) == sha for name, sha in generated.items()), "consumed inputs changed")
        if not args.vj_only:
            finish_candidate_correctness(args.gate.resolve(), binary)
            report.update(status=completion_status(matrix, False),
                          matchingCasePairs=len(report["pairs"]), mismatches=0,
                          inputStability="verified")
        else:
            report.update(status=completion_status(matrix, True),
                          matchingCasePairs=None, selectedScenarios=len(report["pairs"]),
                          mismatches="unknown",
                          inputStability="verified", nodeComparisons="not run")
    except BaseException as error:
        report.update(status="failed", error=repr(error)); raise
    finally:
        write_json(directory / "generated-inputs.json", generated); write_json(directory / "acceptance.json", report)


if __name__ == "__main__":
    for name in (signal.SIGTERM, signal.SIGHUP): signal.signal(name, interrupted)
    main()
