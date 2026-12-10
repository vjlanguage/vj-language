#!/usr/bin/env python3
"""Compare Node and backendBoot keep-alive refresh during a fragmented request."""

import argparse
import json
import os
import socket
import statistics
import subprocess
import time
from pathlib import Path

from check_keepalive_config import (
    contract,
    free_port,
    prepare_evidence,
    provenance,
    read_response,
    server,
)


def run_once(args, mode, evidence, attempt):
    port = free_port()
    repository = args.repository.resolve()
    environment = dict(
        os.environ,
        VJ_REPOSITORY_ROOT=str(repository),
        VJ_KEEPALIVE_PORT=str(port),
        VJ_KEEPALIVE_TIMEOUT="600",
        VJ_KEEPALIVE_BUFFER="0",
        VJ_ENV_FILE=os.devnull,
        VJ_DISABLE_INSTALLED_PACKAGES="1",
        VJ_RUN_USE_ADJACENT_ARTIFACT="0",
        VJ_STDLIB_PATH=str(repository / "engine/vj/rust/std"),
    )
    fixture = Path(__file__).resolve().parent
    if mode == "node":
        command = ["node", str(fixture / "keepAliveConfigReference.cjs"), str(args.reference.resolve())]
    elif mode == "source":
        command = [str(args.runtime.resolve()), "run", "--no-env",
                   str(fixture / "keepAliveConfigService.vj")]
    else:
        command = [str(args.runtime.resolve()), "run", "--no-env", str(args.program.resolve())]

    log = evidence / f"partial-request-{attempt}-{mode}.log"
    fragments = []
    with server(command, environment, port, log):
        with socket.create_connection(("127.0.0.1", port), timeout=3) as sock:
            sock.settimeout(3)
            sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            sock.sendall(b"GET / HTTP/1.1\r\nHost: localhost\r\nConnection: keep-alive\r\n\r\n")
            first, surplus = read_response(sock)
            assert not surplus, f"unexpected bytes after first response: {surplus.hex()}"
            origin = time.monotonic()
            pieces = [b"GET /", b" HTTP/1.1\r\nHost: local", b"host\r\nConnection: keep-alive\r\n\r\n"]
            for index, piece in enumerate(pieces):
                time.sleep(0.22)
                sock.sendall(piece)
                fragments.append({"elapsedMs": round((time.monotonic() - origin) * 1000),
                                  "bytesHex": piece.hex()})
            second, surplus = read_response(sock)
            assert not surplus, f"unexpected bytes after second response: {surplus.hex()}"
            elapsed_ms = round((time.monotonic() - origin) * 1000)
    assert elapsed_ms > 600, f"probe did not outlast the original idle deadline: {elapsed_ms}ms"
    return {"responses": [contract(first), contract(second)],
            "rawWireHex": [first.hex(), second.hex()],
            "fragmentWrites": fragments, "elapsedMs": elapsed_ms}


def run_stall(args, mode, evidence, attempt):
    port = free_port()
    repository = args.repository.resolve()
    environment = dict(
        os.environ,
        VJ_REPOSITORY_ROOT=str(repository),
        VJ_KEEPALIVE_PORT=str(port),
        VJ_KEEPALIVE_TIMEOUT="600",
        VJ_KEEPALIVE_BUFFER="0",
        VJ_ENV_FILE=os.devnull,
        VJ_DISABLE_INSTALLED_PACKAGES="1",
        VJ_RUN_USE_ADJACENT_ARTIFACT="0",
        VJ_STDLIB_PATH=str(repository / "engine/vj/rust/std"),
    )
    fixture = Path(__file__).resolve().parent
    if mode == "node":
        command = ["node", str(fixture / "keepAliveConfigReference.cjs"), str(args.reference.resolve())]
    elif mode == "source":
        command = [str(args.runtime.resolve()), "run", "--no-env",
                   str(fixture / "keepAliveConfigService.vj")]
    else:
        command = [str(args.runtime.resolve()), "run", "--no-env", str(args.program.resolve())]

    log = evidence / f"partial-stall-{attempt}-{mode}.log"
    with server(command, environment, port, log):
        with socket.create_connection(("127.0.0.1", port), timeout=3) as sock:
            sock.settimeout(3)
            sock.sendall(b"GET / HTTP/1.1\r\nHost: localhost\r\nConnection: keep-alive\r\n\r\n")
            first, surplus = read_response(sock)
            assert not surplus, f"unexpected bytes after first response: {surplus.hex()}"
            origin = time.monotonic()
            time.sleep(0.22)
            fragment = b"GET /"
            sock.sendall(fragment)
            fragment_at = time.monotonic()
            sock.settimeout(2)
            extra = bytearray()
            closed = False
            while True:
                chunk = sock.recv(4096)
                if not chunk:
                    closed = True
                    break
                extra.extend(chunk)
            close_after_fragment_ms = round((time.monotonic() - fragment_at) * 1000)
    assert closed, "incomplete request socket did not close"
    assert 450 <= close_after_fragment_ms <= 750, (
        f"incomplete request did not retain a 600ms idle deadline after its fragment: "
        f"{close_after_fragment_ms}ms")
    return {"firstResponse": contract(first), "extraWireHex": bytes(extra).hex(),
            "fragmentAtMs": round((fragment_at - origin) * 1000),
            "fragmentHex": fragment.hex(),
            "closedByServer": closed, "closeAfterFragmentMs": close_after_fragment_ms}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("reference", type=Path)
    parser.add_argument("evidence", type=Path)
    parser.add_argument("--program", action="store_true")
    parser.add_argument("--repository", type=Path, default=Path.cwd())
    args = parser.parse_args()
    mode = "vjp" if args.program else "source"
    fixture = Path(__file__).resolve().parent / "keepAliveConfigService.vj"
    config_checker = Path(__file__).with_name("check_keepalive_config.py").resolve()
    prepare_evidence(args.evidence, [Path(__file__).resolve(), config_checker, fixture,
                                     fixture.with_name("keepAliveConfigReference.cjs")])
    program = args.evidence / "keepAliveConfigService.vjp"
    if args.program:
        with (args.evidence / "build.log").open("w") as output:
            subprocess.run([str(args.runtime.resolve()), "build", "--no-env", str(fixture),
                            "-o", str(program)], cwd=args.repository,
                           stdout=output, stderr=subprocess.STDOUT, check=True, timeout=120)
        args.program = program
    results = {"node": "v26.13.0", "express": "5.3.0", "keepAliveTimeoutMs": 600,
               "fragmentDelayMs": 220, "mode": mode, "runs": [],
               "provenance": provenance(args.runtime, args.reference, args.repository,
                                         fixture, Path(__file__).resolve(),
                                         extra_inputs=[config_checker])}
    try:
        for attempt in range(1, 4):
            expected = run_once(args, "node", args.evidence, attempt)
            actual = run_once(args, mode, args.evidence, attempt)
            assert actual["responses"] == expected["responses"], (actual, expected)
            results["runs"].append({"attempt": attempt, "express": expected,
                                    "backendBoot": actual})
            expected_stall = run_stall(args, "node", args.evidence, attempt)
            actual_stall = run_stall(args, mode, args.evidence, attempt)
            assert actual_stall["firstResponse"] == expected_stall["firstResponse"], (
                actual_stall, expected_stall)
            assert actual_stall["extraWireHex"] == expected_stall["extraWireHex"], (
                actual_stall, expected_stall)
            results.setdefault("stalledRuns", []).append({
                "attempt": attempt, "express": expected_stall,
                "backendBoot": actual_stall})
        expected_times = [row["express"]["closeAfterFragmentMs"]
                          for row in results["stalledRuns"]]
        actual_times = [row["backendBoot"]["closeAfterFragmentMs"]
                        for row in results["stalledRuns"]]
        expected_median = statistics.median(expected_times)
        actual_median = statistics.median(actual_times)
        expected_jitter = max(abs(value - expected_median) for value in expected_times)
        actual_jitter = max(abs(value - actual_median) for value in actual_times)
        tolerance_ms = max(25, round(10 + 3 * max(expected_jitter, actual_jitter)))
        assert tolerance_ms <= 100, (expected_times, actual_times, tolerance_ms)
        assert abs(actual_median - expected_median) <= tolerance_ms, (
            expected_times, actual_times, tolerance_ms)
        results["stallTiming"] = {
            "expressMedianMs": expected_median,
            "backendBootMedianMs": actual_median,
            "expressJitterMs": expected_jitter,
            "backendBootJitterMs": actual_jitter,
            "acceptedDeltaMs": tolerance_ms,
        }
    except Exception as error:
        results["failure"] = repr(error)
        raise
    finally:
        (args.evidence / "results.json").write_text(json.dumps(results, indent=2) + "\n")
    print(f"PASS fragmented keep-alive request and idle reset in {mode} mode (3 paired runs)")


if __name__ == "__main__":
    main()
