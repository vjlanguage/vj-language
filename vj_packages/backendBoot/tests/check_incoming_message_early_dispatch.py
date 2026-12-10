#!/usr/bin/env python3
"""Record whether Express and backendBoot dispatch before a request body ends."""

import argparse
import json
import os
from pathlib import Path
import platform
import select
import shutil
import socket
import subprocess
import time


FIXTURE = Path(__file__).with_name("incomingMessageEarlyDispatchService.vj")
REFERENCE = Path(__file__).with_name("incomingMessageEarlyDispatchReference.cjs")
OBSERVE_SECONDS = 0.35
RUNS = 3
REQUEST_HEAD = (
    b"POST /upload HTTP/1.1\r\n"
    b"Host: localhost\r\n"
    b"Content-Length: 8\r\n"
    b"Connection: close\r\n\r\n"
)
EMPTY_BODY_REQUEST_HEAD = (
    b"POST /upload HTTP/1.1\r\n"
    b"Host: localhost\r\n"
    b"Content-Length: 0\r\n"
    b"Connection: close\r\n\r\n"
)
FIRST_BODY_FRAGMENT = b"ab"
REMAINING_BODY = b"cdefgh"


def free_port():
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        return listener.getsockname()[1]


def wait_ready(process, port, log):
    deadline = time.monotonic() + 20
    while time.monotonic() < deadline:
        if process.poll() is not None:
            raise AssertionError(f"server exited before listening: {log.read_text(errors='replace')}")
        try:
            with socket.create_connection(("127.0.0.1", port), timeout=0.2):
                return
        except OSError:
            time.sleep(0.025)
    raise AssertionError(f"server did not listen on {port}: {log.read_text(errors='replace')}")


def read_response(sock, prefix=b""):
    wire = bytearray(prefix)
    deadline = time.monotonic() + 3
    while b"\r\n\r\n" not in wire and time.monotonic() < deadline:
        chunk = sock.recv(4096)
        if not chunk:
            raise AssertionError(f"connection closed before response headers: {wire.hex()}")
        wire.extend(chunk)
    marker = wire.find(b"\r\n\r\n")
    if marker < 0:
        raise AssertionError(f"response headers did not complete: {wire.hex()}")
    header = bytes(wire[:marker + 4])
    content_length = None
    for line in header.split(b"\r\n")[1:]:
        if line.lower().startswith(b"content-length:"):
            content_length = int(line.split(b":", 1)[1].strip())
            break
    if content_length is None:
        raise AssertionError(f"response has no Content-Length: {header!r}")
    total = marker + 4 + content_length
    while len(wire) < total and time.monotonic() < deadline:
        chunk = sock.recv(4096)
        if not chunk:
            break
        wire.extend(chunk)
    if len(wire) < total:
        raise AssertionError(f"incomplete response: {wire.hex()}")
    return bytes(wire[:total])


def run_server(args, mode, attempt):
    port = free_port()
    repository = args.repository.resolve()
    evidence = args.evidence.resolve()
    environment = dict(
        os.environ,
        VJ_REPOSITORY_ROOT=str(repository),
        VJ_INCOMING_STREAM_PORT=str(port),
        VJ_ENV_FILE=os.devnull,
        VJ_DISABLE_INSTALLED_PACKAGES="1",
        VJ_RUN_USE_ADJACENT_ARTIFACT="0",
        VJ_STDLIB_PATH=str(repository / "engine/vj/rust/std"),
    )
    if mode == "express":
        command = ["node", str(REFERENCE.resolve()), str(args.reference.resolve())]
    elif mode == "source":
        command = [str(args.runtime.resolve()), "run", "--no-env", str(FIXTURE.resolve())]
    else:
        command = [str(args.runtime.resolve()), "run", "--no-env", str(args.program.resolve())]

    log = evidence / f"server-{attempt}-{mode}.log"
    with log.open("w") as output:
        process = subprocess.Popen(command, cwd=repository, env=environment,
                                   stdout=output, stderr=subprocess.STDOUT)
    try:
        wait_ready(process, port, log)
        with socket.create_connection(("127.0.0.1", port), timeout=3) as client:
            client.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            client.settimeout(3)
            client.sendall(REQUEST_HEAD + FIRST_BODY_FRAGMENT)
            started = time.monotonic()
            readable, _, _ = select.select([client], [], [], OBSERVE_SECONDS)
            elapsed_ms = round((time.monotonic() - started) * 1000)
            early = b""
            if readable:
                early = client.recv(4096)
            if not early:
                client.sendall(REMAINING_BODY)
            if early:
                response = read_response(client, early)
            else:
                response = read_response(client)
        status = response.split(b"\r\n", 1)[0]
        body = response.split(b"\r\n\r\n", 1)[1]
        assert status.startswith(b"HTTP/1.1 200"), response.hex()
        assert body == b"ready", response.hex()
        return {
            "mode": mode,
            "earlyResponseBeforeBodyEnd": bool(early),
            "observationMs": elapsed_ms,
            "rawResponseHex": response.hex(),
            "status": status.decode("latin1"),
            "bodyHex": body.hex(),
        }
    finally:
        if process.poll() is None:
            process.terminate()
            try:
                process.wait(timeout=4)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()


def run_empty_body(args, mode, attempt):
    port = free_port()
    repository = args.repository.resolve()
    environment = dict(
        os.environ,
        VJ_REPOSITORY_ROOT=str(repository),
        VJ_INCOMING_STREAM_PORT=str(port),
        VJ_ENV_FILE=os.devnull,
        VJ_DISABLE_INSTALLED_PACKAGES="1",
        VJ_RUN_USE_ADJACENT_ARTIFACT="0",
        VJ_STDLIB_PATH=str(repository / "engine/vj/rust/std"),
    )
    if mode == "express":
        command = ["node", str(REFERENCE.resolve()), str(args.reference.resolve())]
    elif mode == "source":
        command = [str(args.runtime.resolve()), "run", "--no-env", str(FIXTURE.resolve())]
    else:
        command = [str(args.runtime.resolve()), "run", "--no-env", str(args.program.resolve())]

    log = args.evidence / f"empty-body-server-{attempt}-{mode}.log"
    with log.open("w") as output:
        process = subprocess.Popen(command, cwd=repository, env=environment,
                                   stdout=output, stderr=subprocess.STDOUT)
    try:
        wait_ready(process, port, log)
        with socket.create_connection(("127.0.0.1", port), timeout=3) as client:
            client.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            client.settimeout(3)
            client.sendall(EMPTY_BODY_REQUEST_HEAD)
            started = time.monotonic()
            readable, _, _ = select.select([client], [], [], 1.0)
            elapsed_ms = round((time.monotonic() - started) * 1000)
            assert readable, f"server did not complete an empty request body in {elapsed_ms} ms"
            response = read_response(client, client.recv(4096))
        status = response.split(b"\r\n", 1)[0]
        body = response.split(b"\r\n\r\n", 1)[1]
        assert status.startswith(b"HTTP/1.1 200"), response.hex()
        assert body == b"eof", response.hex()
        return {
            "mode": mode,
            "responseAfterEmptyBodyEnd": True,
            "observationMs": elapsed_ms,
            "rawRequestHex": EMPTY_BODY_REQUEST_HEAD.hex(),
            "rawResponseHex": response.hex(),
            "status": status.decode("latin1"),
            "bodyHex": body.hex(),
        }
    finally:
        if process.poll() is None:
            process.terminate()
            try:
                process.wait(timeout=4)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("reference", type=Path)
    parser.add_argument("evidence", type=Path)
    parser.add_argument("--repository", type=Path, default=Path.cwd())
    args = parser.parse_args()
    args.evidence.mkdir(parents=True, exist_ok=True)
    inputs = args.evidence / "inputs"
    inputs.mkdir(exist_ok=True)
    for source in (FIXTURE, REFERENCE, Path(__file__).resolve()):
        shutil.copy2(source, inputs / source.name)

    args.program = args.evidence / "incomingMessageEarlyDispatchService.vjp"
    build_environment = dict(
        os.environ,
        VJ_REPOSITORY_ROOT=str(args.repository.resolve()),
        VJ_ENV_FILE=os.devnull,
        VJ_DISABLE_INSTALLED_PACKAGES="1",
        VJ_RUN_USE_ADJACENT_ARTIFACT="0",
        VJ_STDLIB_PATH=str(args.repository.resolve() / "engine/vj/rust/std"),
    )
    with (args.evidence / "build.log").open("w") as output:
        subprocess.run(
            [str(args.runtime.resolve()), "build", "--no-env", str(FIXTURE.resolve()),
             "-o", str(args.program)],
            cwd=args.repository.resolve(), env=build_environment,
            stdout=output, stderr=subprocess.STDOUT,
            check=True, timeout=120,
        )

    results = {
        "node": subprocess.check_output(["node", "--version"], text=True).strip(),
        "express": "5.3.0",
        "referencePackages": str(args.reference.resolve()),
        "packageVersions": {
            name: json.loads((args.reference.resolve() / name / "package.json").read_text())["version"]
            for name in ("express", "router", "path-to-regexp", "body-parser", "finalhandler", "iconv-lite")
        },
        "runtimePath": str(args.runtime.resolve()),
        "runtimeVersion": subprocess.check_output(
            [str(args.runtime.resolve()), "--version"], text=True).strip(),
        "repositoryHead": subprocess.check_output(
            ["git", "rev-parse", "HEAD"], cwd=args.repository.resolve(), text=True
        ).strip(),
        "target": {
            "platform": platform.platform(),
            "machine": platform.machine(),
            "macOSProductVersion": subprocess.check_output(
                ["sw_vers", "-productVersion"], text=True
            ).strip(),
        },
        "bodyParserInstalled": False,
        "contentLength": 8,
        "firstBodyBytes": 2,
        "requestPrefixHex": (REQUEST_HEAD + FIRST_BODY_FRAGMENT).hex(),
        "emptyBodyRequestHex": EMPTY_BODY_REQUEST_HEAD.hex(),
        "remainingBodyHex": REMAINING_BODY.hex(),
        "observationWindowMs": int(OBSERVE_SECONDS * 1000),
        "modes": {},
        "emptyBody": {},
    }
    try:
        for mode in ("express", "source", "vjp"):
            samples = [run_server(args, mode, attempt) for attempt in range(1, RUNS + 1)]
            results["modes"][mode] = samples
        assert all(sample["earlyResponseBeforeBodyEnd"]
                   for sample in results["modes"]["express"]), results
        for mode in ("source", "vjp"):
            assert all(sample["earlyResponseBeforeBodyEnd"]
                       for sample in results["modes"][mode]), results
        for mode in ("express", "source", "vjp"):
            samples = [run_empty_body(args, mode, attempt) for attempt in range(1, RUNS + 1)]
            results["emptyBody"][mode] = samples
            assert all(sample["responseAfterEmptyBodyEnd"] for sample in samples), results
        results["finding"] = (
            "Express and backendBoot source/VJP run the route handler, read the first request "
            "body chunk, and respond before the request body ends; Content-Length: 0 reaches EOF."
        )
    except Exception as error:
        results["failure"] = repr(error)
        raise
    finally:
        (args.evidence / "results.json").write_text(json.dumps(results, indent=2) + "\n")
    print("PASS: all modes matched early dispatch and empty-body completion in three runs")


if __name__ == "__main__":
    main()
