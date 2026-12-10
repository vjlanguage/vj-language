"""Compare live JSON middleware ordering against the pinned Express runtime."""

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


FIXTURE = Path(__file__).with_name("incomingMessageBodyParserService.vj")
REFERENCE = Path(__file__).with_name("incomingMessageBodyParserReference.cjs")
RUNS = 3
OBSERVE_SECONDS = 0.35
REQUEST_HEAD = (
    b"POST /upload HTTP/1.1\r\n"
    b"Host: localhost\r\n"
    b"Content-Type: application/json\r\n"
    b"Content-Length: 7\r\n"
    b"Connection: close\r\n\r\n"
)
FIRST_BODY_FRAGMENT = b'{"a"'
REMAINING_BODY = b":1}"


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
    environment = dict(
        os.environ,
        VJ_REPOSITORY_ROOT=str(repository),
        VJ_INCOMING_BODY_PARSER_PORT=str(port),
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

    log = args.evidence / f"server-{attempt}-{mode}.log"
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
            early = client.recv(4096) if readable else b""
            if early:
                response = read_response(client, early)
                early_response = True
            else:
                client.sendall(REMAINING_BODY)
                response = read_response(client)
                early_response = False
        header, body = response.split(b"\r\n\r\n", 1)
        status = response.split(b"\r\n", 1)[0]
        content_type = next(
            (line.split(b":", 1)[1].strip().lower()
             for line in header.split(b"\r\n")[1:]
             if line.lower().startswith(b"content-type:")),
            b"",
        )
        assert status.startswith(b"HTTP/1.1 200"), response.hex()
        assert body == b'{"a":1}', response.hex()
        assert content_type.startswith(b"application/json"), response.hex()
        return {
            "mode": mode,
            "responseBeforeBodyEnd": early_response,
            "observationMs": elapsed_ms,
            "status": status.decode("latin1"),
            "contentType": content_type.decode("latin1"),
            "bodyHex": body.hex(),
            "rawResponseHex": response.hex(),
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

    args.program = args.evidence / "incomingMessageBodyParserService.vjp"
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
        "contentLength": 7,
        "firstBodyFragmentHex": FIRST_BODY_FRAGMENT.hex(),
        "remainingBodyHex": REMAINING_BODY.hex(),
        "observationWindowMs": int(OBSERVE_SECONDS * 1000),
        "modes": {},
    }
    try:
        for mode in ("express", "source", "vjp"):
            samples = [run_server(args, mode, attempt) for attempt in range(1, RUNS + 1)]
            results["modes"][mode] = samples
            assert all(not sample["responseBeforeBodyEnd"] for sample in samples), results
        results["finding"] = (
            "Express and backendBoot source/VJP keep the route downstream of JSON parsing "
            "until the request entity reaches EOF, then return identical parsed JSON bytes."
        )
    except Exception as error:
        results["failure"] = repr(error)
        raise
    finally:
        (args.evidence / "results.json").write_text(json.dumps(results, indent=2) + "\n")
    print("PASS: parser waited for body completion in all nine Express/source/VJP runs")


if __name__ == "__main__":
    main()
