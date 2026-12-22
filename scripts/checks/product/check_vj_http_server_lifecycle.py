#!/usr/bin/env python3
"""Exercise public Server ownership through TCP, SQLite, and awaited cleanup."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import http.client
import json
import os
from pathlib import Path
import re
import socket
import sqlite3
import struct
import subprocess
import time

ROOT = Path(__file__).resolve().parents[3]
ENTRY = ROOT / "tests/integration/http/serverLifecycle.vj"


def wait_until(predicate, process, timeout=15):
    deadline = time.monotonic() + timeout
    while True:
        value = predicate()
        if value:
            return value
        if process.poll() is not None:
            raise AssertionError(f"server exited early with {process.returncode}")
        if time.monotonic() >= deadline:
            raise AssertionError("server observation timed out")
        time.sleep(0.01)


def request(port, path):
    connection = http.client.HTTPConnection("127.0.0.1", port, timeout=8)
    try:
        connection.request("GET", path)
        response = connection.getresponse()
        return [response.status, response.read().decode()]
    finally:
        connection.close()


def refused(port):
    try:
        connection = socket.create_connection(("127.0.0.1", port), timeout=0.2)
    except OSError:
        return True
    connection.close()
    return False


def run_case(args, entry, name):
    folder = args.evidence / name
    folder.mkdir()
    database = folder.resolve() / "writes.sqlite"
    cleanup = folder.resolve() / "request-cleanup.txt"
    overlap_release = folder.resolve() / "overlap-release.txt"
    bind_release = folder.resolve() / "bind-release.txt"
    log_path = folder / "server.log"
    result = {"case": name, "workers": args.workers, "defaultReactor": args.default_reactor}
    blocker = None
    if name == "bind":
        blocker = socket.socket()
        blocker.bind(("127.0.0.1", 0))
        blocker.listen()
    env = dict(os.environ, VJ_ENV_FILE=os.devnull,
               VJ_DISABLE_INSTALLED_PACKAGES="1", VJ_RUN_USE_ADJACENT_ARTIFACT="0",
               VJ_STDLIB_PATH=str(ROOT / "engine/vj/cpp/product/std"),
               VJ_HTTP_EXECUTION_WORKERS=str(args.workers),
               HTTP_LIFECYCLE_MODE=name, HTTP_LIFECYCLE_DATABASE=str(database),
               HTTP_LIFECYCLE_CLEANUP=str(cleanup),
               HTTP_LIFECYCLE_OVERLAP_RELEASE=str(overlap_release),
               HTTP_LIFECYCLE_BIND_RELEASE=str(bind_release),
               HTTP_LIFECYCLE_BLOCKED_PORT=str(blocker.getsockname()[1] if blocker else 0))
    if args.default_reactor:
        env.pop("VJ_HTTP_EXECUTION_WORKERS", None)
    command = [str(args.runtime.resolve()), "run", str(entry)]
    result["command"] = command
    process = None
    try:
        with log_path.open("w") as log:
            process = subprocess.Popen(command, cwd=ROOT, env=env, stdout=log, stderr=log)
            def lines():
                return log_path.read_text().splitlines()
            def marker(value):
                return wait_until(lambda: value in lines(), process)
            def address(label):
                pattern = re.compile(rf"^ready:{label}:127\.0\.0\.1:IPv4:(\d+)$")
                def announced():
                    ports = [int(m.group(1)) for line in lines() if (m := pattern.fullmatch(line))]
                    return ports if len(ports) == args.workers else None
                matches = wait_until(announced, process)
                assert len(set(matches)) == 1, matches
                assert matches[0] > 0, matches
                return matches[0]
            first = address("A")
            result["firstPort"] = first
            if name == "bind":
                wait_until(lambda: lines().count("bind-first-owned") == args.workers, process)
                bind_release.write_text("release")
                result["exit"] = process.wait(timeout=15)
                text = log_path.read_text()
                assert result["exit"] > 0
                assert "HTTP listener bind failed" in text, text
                assert lines().count("first-server-stopped") == args.workers, text
                assert lines().count("storage-stopped") == args.workers, text
                with sqlite3.connect(database) as connection:
                    result["committedRows"] = connection.execute("SELECT COUNT(*) FROM writes").fetchone()[0]
                assert result["committedRows"] == 0
                assert refused(first), "first acquisition leaked after second bind failed"
                result["firstClosed"] = True
            else:
                marker("source-continued")
                if name == "dual":
                    second = address("B")
                    result["secondPort"] = second
                    assert first != second
                    # The first transport request on each listener has the same local ID.
                    with ThreadPoolExecutor(max_workers=2) as pool:
                        a = pool.submit(request, first, "/overlap")
                        b = pool.submit(request, second, "/overlap")
                        marker("overlap-admitted:A")
                        marker("overlap-admitted:B")
                        overlap_release.write_text("release")
                        assert a.result() == [200, "A"]
                        assert b.result() == [200, "B"]
                    assert request(first, "/stop") == [202, "stopping"]
                    marker("source-after-first-close")
                    marker("first-address-cleared")
                    marker("first-again:Drained")
                    assert refused(first)
                    assert request(second, "/health") == [200, "B"]
                    assert request(second, "/stop") == [202, "stopping"]
                elif name == "dynamic":
                    spawned = request(first, "/spawn")
                    assert spawned[0] == 201, spawned
                    child = int(spawned[1])
                    result["childPort"] = child
                    assert child > 0 and child != first
                    assert request(child, "/health") == [200, "C"]
                    assert request(child, "/stop") == [202, "stopping"]
                    wait_until(lambda: refused(child), process)
                    assert request(first, "/health") == [200, "A"]
                    assert request(first, "/stop") == [202, "stopping"]
                elif name == "observer":
                    observer = socket.create_connection(("127.0.0.1", first), timeout=3)
                    try:
                        observer.sendall(b"GET /observe HTTP/1.1\r\nHost: localhost\r\n\r\n")
                        marker("observer-admitted")
                        observer.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
                    finally:
                        observer.close()
                    marker("observer-settled")
                    assert request(first, "/health") == [200, "A"]
                    assert request(first, "/stop") == [202, "stopping"]
                elif name in ("drain", "signalDrain", "deadline", "childDeadline"):
                    with ThreadPoolExecutor(max_workers=1) as pool:
                        write = pool.submit(request, first, "/write")
                        marker("write-admitted")
                        if name in ("drain", "signalDrain"):
                            if name == "signalDrain":
                                process.terminate()
                            else:
                                assert request(first, "/stop") == [202, "stopping"]
                            result["writeResponse"] = write.result(timeout=8)
                            assert result["writeResponse"] == [201, "saved"]
                        else:
                            assert request(first, "/deadline") == [202, "deadline"]
                            try:
                                result["writeResponse"] = write.result(timeout=8)
                            except (OSError, http.client.HTTPException) as error:
                                result["writeDisconnected"] = type(error).__name__
                            assert result.get("writeResponse") != [201, "saved"]
                elif name == "return":
                    assert request(first, "/health") == [200, "A"]
                    assert process.poll() is None, "returning source killed listener"
                    process.terminate()
                else:
                    assert request(first, "/health") == [200, "A"]
                    assert request(first, "/stop") == [202, "stopping"]
                result["exit"] = process.wait(timeout=15)
                assert result["exit"] == 0, log_path.read_text()
                if name not in ("dual", "return"):
                    outcome = "DeadlineExceeded" if name in ("deadline", "childDeadline") else "Drained"
                    assert f"closed:{outcome}" in lines()
                    assert f"closed-again:{outcome}" in lines()
                    assert "address-cleared" in lines()
                if name == "dual":
                    assert "second:Drained" in lines()
                    assert refused(second)
                assert refused(first)
            if name in ("drain", "signalDrain", "deadline", "childDeadline"):
                with sqlite3.connect(database) as connection:
                    result["committedRows"] = connection.execute("SELECT COUNT(*) FROM writes").fetchone()[0]
                assert result["committedRows"] == (1 if name in ("drain", "signalDrain") else 0)
                assert cleanup.read_text() == "request-cleanup"
                observed = lines()
                assert observed.count("request-cleanup") == 1
                outcome = "Drained" if name in ("drain", "signalDrain") else "DeadlineExceeded"
                assert observed.index("request-cleanup") < observed.index(f"closed:{outcome}")
                assert observed.index("request-cleanup") < observed.index("storage-stopped")
                if name in ("drain", "signalDrain"):
                    assert observed.index("write-committed") < observed.index("storage-stopped")
            for label, expected in (("A", first), ("B", result.get("secondPort"))):
                observed_ports = [int(match.group(1)) for line in lines()
                                  if (match := re.fullmatch(rf"ready:{label}:127\.0\.0\.1:IPv4:(\d+)", line))]
                if expected is not None:
                    assert len(observed_ports) == args.workers and set(observed_ports) == {expected}, observed_ports
            result["passed"] = True
    except BaseException as error:
        result["passed"] = False
        result["failure"] = f"{type(error).__name__}: {error}"
        raise
    finally:
        if process is not None:
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait(timeout=3)
            result["finalExit"] = process.returncode
        if blocker is not None:
            blocker.close()
        (folder / "results.json").write_text(json.dumps(result, indent=2) + "\n")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--program", action="store_true")
    parser.add_argument("--workers", type=int, choices=range(1, 5), default=1)
    parser.add_argument("--default-reactor", action="store_true",
                        help="omit the execution-worker override and exercise the default transport reactor")
    parser.add_argument("--case", choices=("stop", "dual", "dynamic", "observer", "drain", "signalDrain", "deadline", "childDeadline", "bind", "return"))
    args = parser.parse_args()
    if args.default_reactor and args.workers != 1:
        parser.error("--default-reactor requires --workers 1")
    args.evidence.mkdir(parents=True, exist_ok=False)
    entry = ENTRY
    result = {"lane": "program" if args.program else "source", "workers": args.workers, "defaultReactor": args.default_reactor, "cases": []}
    try:
        if args.program:
            entry = args.evidence.resolve() / "serverLifecycle.vjp"
            command = [str(args.runtime.resolve()), "build", str(ENTRY), "--emit", "program", "-o", str(entry)]
            with (args.evidence / "build.log").open("w") as log:
                completed = subprocess.run(command, cwd=ROOT, stdout=log, stderr=log, timeout=90,
                                           env=dict(os.environ, VJ_ENV_FILE=os.devnull,
                                                    VJ_DISABLE_INSTALLED_PACKAGES="1",
                                                    VJ_STDLIB_PATH=str(ROOT / "engine/vj/cpp/product/std")))
            result["buildExit"] = completed.returncode
            assert completed.returncode == 0, "checked artifact build failed; see build.log"
        for name in ([args.case] if args.case else ["stop", "dual", "dynamic", "observer", "drain", "signalDrain", "deadline", "childDeadline", "bind", "return"]):
            result["cases"].append(run_case(args, entry, name))
        result["passed"] = True
    except BaseException as error:
        result["passed"] = False
        result["failure"] = f"{type(error).__name__}: {error}"
        raise
    finally:
        (args.evidence / "results.json").write_text(json.dumps(result, indent=2) + "\n")
    print(f"HTTP Server lifecycle passed ({result['lane']}, {args.workers} workers)")


if __name__ == "__main__":
    main()
