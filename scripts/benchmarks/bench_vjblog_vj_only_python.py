#!/usr/bin/env python3
"""Measure ordinary VJ Blog source-lane HTTP behavior with a Python client.

This is a load/evidence harness only: the server is always launched as
``vj run api.vj`` and there is no runtime selector or Node server lane.
"""
from __future__ import annotations

import argparse
import concurrent.futures
import atexit
import hashlib
import http.client
import json
import math
import os
from pathlib import Path
import re
import shutil
import signal
import statistics
import subprocess
import threading
import time
from urllib.parse import urlsplit


ROUTES = ("/health", "/api/posts", "/api/metadata")
CHILDREN: set[subprocess.Popen] = set()
PROFILE_REQUEST_SPAN = re.compile(
    r"\[VJ_HTTP_PROFILE\] owner=component-http-transport "
    r"transport_id=(\d+) request_id_hash=([0-9a-f]{16}) request_span_us=(\d+) "
    r"admission_us=(\d+) handler_response_us=(\d+) response_write_us=(\d+)\Z")


def cleanup_children() -> None:
    for child in tuple(CHILDREN):
        if child.poll() is None:
            child.kill()
            child.wait()


atexit.register(cleanup_children)
SECURITY_HEADERS = {
    "x-content-type-options": "nosniff",
    "x-frame-options": "SAMEORIGIN",
    "referrer-policy": "strict-origin-when-cross-origin",
    "permissions-policy": "camera=(), microphone=(), geolocation=()",
    "cache-control": "no-store, max-age=0, must-revalidate",
}
METADATA = {
    "site_title": 'Fixture "title"', "site_tagline": "line one\nline two",
    "site_description": "Escapes: \\ / < > &", "site_about_url": "/about",
    "site_github_url": "", "site_x_url": "",
}
POSTS = {
    "items": [
        {"id": "9001", "title": 'Quoted "post"', "slug": "fixture-one",
         "excerpt": "line one\nline two", "published_at": "2020-02-01 00:00:00",
         "author_username": "fixture-author", "author_display_name": "Fixture Author",
         "cover_media_id": "9001", "cover_storage_path": "media/fixture.png",
         "cover_alt_text": 'An "image"', "cover_mime_type": "image/png",
         "updated_at": "2020-02-02 00:00:00"},
        {"id": "9002", "title": "Second post", "slug": "fixture-two",
         "excerpt": "Backslash: \\ end", "published_at": "2020-01-01 00:00:00",
         "author_username": "", "author_display_name": "", "cover_media_id": "0",
         "cover_storage_path": "", "cover_alt_text": "", "cover_mime_type": "",
         "updated_at": "2020-01-02 00:00:00"},
    ],
    "page": "1", "page_size": "10", "total_items": "2", "total_pages": "1",
}


def digest(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def source_fingerprint(root: Path) -> str:
    h = hashlib.sha256()
    for path in sorted(root.rglob("*.vj")):
        if any(part.startswith(".") for part in path.relative_to(root).parts):
            continue
        relative = path.relative_to(root).as_posix().encode()
        h.update(len(relative).to_bytes(4, "big")); h.update(relative)
        data = path.read_bytes()
        h.update(len(data).to_bytes(8, "big")); h.update(data)
    return h.hexdigest()


def check_headers(path: str, headers: list[tuple[str, str]]) -> None:
    values: dict[str, list[str]] = {}
    for name, value in headers:
        values.setdefault(name.lower(), []).append(value)
    for name, value in SECURITY_HEADERS.items():
        assert values.get(name) == [value], (path, name, values.get(name))
    assert len(values.get("x-request-id", [])) == 1 and values["x-request-id"][0]
    content_types = values.get("content-type", [])
    assert len(content_types) == 1 and content_types[0].lower().startswith("application/json")
    assert "access-control-allow-origin" not in values
    assert "x-powered-by" not in values


def request_id_fingerprint(value: str) -> str:
    encoded = value.encode("ascii")
    if not encoded or len(encoded) > 128 or any(
        byte not in b"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ._-"
        for byte in encoded
    ):
        raise ValueError("response request ID is outside the diagnostic fingerprint contract")
    result = 14695981039346656037
    for byte in encoded:
        result = ((result ^ byte) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{result:016x}"


def benchmark_request_id(sequence: int) -> str:
    return f"00000000-0000-4000-8000-{sequence:012x}"


def correlate_request_spans(http_profile_lines: list[str], responses: list[dict]) -> dict:
    server_spans: dict[str, dict[str, float]] = {}
    for line in http_profile_lines:
        match = PROFILE_REQUEST_SPAN.fullmatch(line)
        if not match:
            continue
        transport_id, request_hash, elapsed_us, admission_us, handler_response_us, response_write_us = match.groups()
        if request_hash in server_spans:
            raise ValueError("HTTP profile contains a duplicate request ID fingerprint")
        server_spans[request_hash] = {
            "transportId": int(transport_id),
            "serverMs": int(elapsed_us) / 1000.0,
            "serverAdmissionMs": int(admission_us) / 1000.0,
            "handlerResponseMs": int(handler_response_us) / 1000.0,
            "responseWriteMs": int(response_write_us) / 1000.0,
        }
    client_spans = {response["requestIdHash"]: response["latencyMs"] for response in responses}
    if len(client_spans) != len(responses):
        raise ValueError("client response request ID fingerprints are not unique")
    response_by_hash = {response["requestIdHash"]: response for response in responses}
    paired = []
    for request_hash in sorted(client_spans.keys() & server_spans.keys()):
        response = response_by_hash[request_hash]
        sample = {
            "requestIdHash": request_hash,
            "clientMs": client_spans[request_hash],
            **server_spans[request_hash],
            "residualMs": client_spans[request_hash] - server_spans[request_hash]["serverMs"],
        }
        for field in ("requestWriteMs", "headersWaitMs", "bodyReadMs", "validationMs"):
            if field in response:
                sample[field] = response[field]
        paired.append(sample)
    client_values = [sample["clientMs"] for sample in paired]
    server_values = [sample["serverMs"] for sample in paired]
    residual_values = [sample["residualMs"] for sample in paired]
    correlation = None
    if len(paired) >= 2 and len(set(client_values)) > 1 and len(set(server_values)) > 1:
        correlation = statistics.correlation(client_values, server_values)
    return {
        "pairedRequestCount": len(paired),
        "clientOnlyRequestCount": len(client_spans.keys() - server_spans.keys()),
        "serverOnlyRequestCount": len(server_spans.keys() - client_spans.keys()),
        "clientP95Ms": quantile(client_values, .95) if paired else None,
        "serverP95Ms": quantile(server_values, .95) if paired else None,
        "clientMinusServerP95Ms": quantile(residual_values, .95) if paired else None,
        "clientServerPearsonCorrelation": correlation,
        "pairedSamples": paired,
    }


def check_response(path: str, status: int, body: bytes) -> dict:
    assert status == 200, (path, status, body[:256])
    actual = json.loads(body)
    if path == "/api/posts":
        expected = POSTS
    elif path == "/api/metadata":
        expected = METADATA
    else:
        assert path == "/health"
        assert actual["status"] == "ok"
        assert actual["app"]["name"] == "vjblog"
        assert actual["app"]["env"] == "development"
        assert all(actual["app"][key] is True for key in (
            "content_dir_ready", "media_dir_ready", "uploads_dir_ready", "derived_dir_ready"))
        assert actual["app"]["status"] == "ok"
        assert actual["database"]["engine"] == "sqlite"
        assert actual["database"]["connected"] is True
        assert actual["database"]["schema_ready"] is True
        assert actual["database"]["required_tables_present"] is True
        assert actual["database"]["schema_version"] == 1
        assert actual["database"]["admin_user_count"] == 1
        assert actual["database"]["published_post_count"] == 2
        assert actual["database"]["site_title_present"] is True
        root_dir = actual["app"]["root_dir"]
        assert actual["database"]["url"] == f"sqlite:{root_dir}/data/vjblog.db"
        return actual
    assert actual == expected, (path, actual)
    return actual


def quantile(values: list[float], probability: float) -> float:
    ordered = sorted(values)
    return ordered[min(len(ordered) - 1, math.floor((len(ordered) - 1) * probability))]


def summarize(values: list[float]) -> dict:
    return {
        "mean": statistics.fmean(values),
        "sd": statistics.stdev(values) if len(values) > 1 else 0.0,
        "p50": quantile(values, .50), "p95": quantile(values, .95),
        "p99": quantile(values, .99), "max": max(values),
    }


def confidence(values: list[float], t95: float) -> dict | None:
    if not values:
        return None
    summary = summarize(values)
    margin = t95 * summary["sd"] / math.sqrt(len(values))
    return {"mean": summary["mean"], "sd": summary["sd"],
            "ci95": [summary["mean"] - margin, summary["mean"] + margin],
            "roundValues": values}


def read_startup_trace(path: Path) -> dict:
    records = [json.loads(line) for line in path.read_text().splitlines() if line.strip()]
    startup_end = next((row.get("elapsed_ms") for row in records
                        if row.get("phase") == "startup.end"), None)
    listener_ready = next((row.get("elapsed_ms") for row in records
                           if row.get("phase") == "listener.ready"), None)
    if not isinstance(startup_end, (int, float)):
        raise RuntimeError(f"startup.end missing from {path}")
    phase_durations: dict[str, list[float]] = {}
    for row in records:
        phase = row.get("phase")
        duration = row.get("duration_ms")
        if isinstance(phase, str) and isinstance(duration, (int, float)):
            phase_durations.setdefault(phase, []).append(float(duration))
    return {
        "path": str(path), "sha256": digest(path), "eventCount": len(records),
        # startup.end is emitted when a long-running server exits, not when it
        # becomes ready. Keep it out of readiness metrics. listener.ready and
        # the independently validated client response define the startup edge.
        "processExitTraceElapsedMs": float(startup_end),
        "listenerReadyMs": float(listener_ready) if isinstance(listener_ready, (int, float)) else None,
        "phaseDurationMs": {name: sum(values) for name, values in phase_durations.items()},
    }


def issue(connection: http.client.HTTPConnection, path: str, request_id: str | None = None) -> dict:
    expected_request_id = request_id
    started = time.perf_counter_ns()
    headers = {"Connection": "keep-alive"}
    if request_id is not None:
        headers["X-Request-ID"] = request_id
    connection.request("GET", path, headers=headers)
    request_sent = time.perf_counter_ns()
    response = connection.getresponse()
    headers_received = time.perf_counter_ns()
    headers = response.getheaders()
    response_request_id = response.getheader("x-request-id")
    body = response.read()
    body_read = time.perf_counter_ns()
    validation_started = body_read
    check_headers(path, headers)
    check_response(path, response.status, body)
    if expected_request_id is not None and response_request_id != expected_request_id:
        raise AssertionError("server did not preserve the supplied valid request ID")
    validation_ended = time.perf_counter_ns()
    return {
        "path": path, "status": response.status,
        "bodySha256": hashlib.sha256(body).hexdigest(),
        "requestIdHash": request_id_fingerprint(response_request_id or ""),
        "headersValidated": True, "bodyValidated": True,
        "latencyMs": (body_read - started) / 1_000_000,
        "requestWriteMs": (request_sent - started) / 1_000_000,
        "headersWaitMs": (headers_received - request_sent) / 1_000_000,
        "bodyReadMs": (body_read - headers_received) / 1_000_000,
        "validationMs": (validation_ended - validation_started) / 1_000_000,
    }


def process_rss(pid: int) -> int | None:
    try:
        import psutil
        return psutil.Process(pid).memory_info().rss
    except Exception:
        try:
            fields = (Path('/proc') / str(pid) / 'statm').read_text().split()
            return int(fields[1]) * os.sysconf('SC_PAGE_SIZE')
        except (OSError, ValueError, IndexError):
            return None


def process_cpu_seconds(pid: int) -> float | None:
    try:
        import psutil
        times = psutil.Process(pid).cpu_times()
        return times.user + times.system
    except Exception:
        try:
            raw = (Path('/proc') / str(pid) / 'stat').read_text()
            # comm is parenthesized and may contain spaces or parentheses.
            fields = raw[raw.rindex(')') + 2:].split()
            return (int(fields[11]) + int(fields[12])) / os.sysconf('SC_CLK_TCK')
        except (OSError, ValueError, IndexError):
            return None


def safe_diagnostic(raw: bytes) -> str:
    text = raw.decode(errors="replace")[-4096:]
    return re.sub(
        r"(?i)((?:password|token|secret|api[_-]?key|authorization)\s*[=:]\s*)[^\s,;]+",
        r"\1[redacted]", text)


def run_round(args: argparse.Namespace, index: int, source_hash: str) -> dict:
    round_dir = args.output / f"round-{index}"
    round_dir.mkdir(parents=True, exist_ok=False)
    runtime = round_dir / "runtime"
    database = runtime / "data" / "vjblog.db"
    database.parent.mkdir(parents=True)
    shutil.copyfile(args.seed, database)
    db_before = digest(database)
    port = args.port_base + index
    env = os.environ.copy()
    # Ordinary measurements must not inherit shell-level runtime profiling.
    # Server transport profiling is available only through the explicit flag.
    for name in (
        "VJBLOG_SQLITE_PROFILE",
        "VJ_HTTP_PROFILE",
        "VJ_HTTP_PROFILE_WINDOW_REQUESTS",
        "VJ_COMPONENT_COST_PROFILE_FILE",
        "VJ_CPP_AOT_PREPARATION_PROFILE_FILE",
        "VJ_CPP_CODE_PROFILE_FILE",
        "VJ_CPP_SQLITE_COST_PROFILE_FILE",
        "VJ_CPP_VALUE_FLOW_PROFILE_FILE",
        "VJ_STARTUP_TRACE_FILE",
        "VJ_STARTUP_TRACE_VERBOSE",
    ):
        env.pop(name, None)
    startup_trace_path = round_dir / "startup.jsonl"
    if args.startup_trace:
        env["VJ_STARTUP_TRACE_FILE"] = str(startup_trace_path)
        env["VJ_STARTUP_TRACE_MAX_BYTES"] = str(args.startup_trace_max_bytes)
        env["VJ_STARTUP_TRACE_MAX_EVENTS"] = str(args.startup_trace_max_events)
    env.update({
        "VJ_ENV": "development", "VJBLOG_ROOT": str(runtime),
        "VJBLOG_PACKAGE_ROOT": str(args.package_root), "VJBLOG_PORT": str(port),
        "VJBLOG_CORS_ORIGIN": "", "VJBLOG_REQUEST_LOG": "0",
        "VJBLOG_RATE_LIMIT_ENABLED": "0",
        "VJBLOG_RATE_LIMIT_MAX_REQUESTS": "0",
        "VJBLOG_COMMENT_RATE_LIMIT_MAX_REQUESTS": "0",
        "VJ_RUN_USE_ADJACENT_ARTIFACT": "0",
    })
    if args.http_profile:
        env["VJ_HTTP_PROFILE"] = "1"
        env["VJ_HTTP_PROFILE_WINDOW_REQUESTS"] = str(args.requests)
    component_cost_path = round_dir / "component-cost.json"
    if args.component_cost_profile:
        env["VJ_COMPONENT_COST_PROFILE_FILE"] = str(component_cost_path)
        env["VJ_COMPONENT_COST_SAMPLE_PERIOD"] = "1"
    child = subprocess.Popen(
        [str(args.binary), "run", str(args.package_root / "api.vj")],
        cwd=args.repo, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE,
        text=False,
    )
    CHILDREN.add(child)
    assert child.stderr is not None
    stderr_chunks: list[bytes] = []
    stderr_done = threading.Event()

    def drain_stderr() -> None:
        while block := child.stderr.read(65536):
            stderr_chunks.append(block)
        stderr_done.set()

    threading.Thread(target=drain_stderr, daemon=True).start()
    process_started = time.perf_counter_ns()
    first_valid = None
    first = None
    deadline = time.monotonic() + args.ready_timeout
    while time.monotonic() < deadline:
        if child.poll() is not None:
            stderr_done.wait(2)
            stderr = b"".join(stderr_chunks)
            failure = {
                "schema": "vj-blog-vj-only-python-failure/v1",
                "round": index,
                "failure": "process_exit_before_readiness",
                "exitCode": child.returncode,
                "binary": str(args.binary),
                "binarySha256": digest(args.binary),
                "packageRoot": str(args.package_root),
                "sourceVjSha256": source_hash,
                "seedSha256": db_before,
                "stderrSha256": hashlib.sha256(stderr).hexdigest(),
                "stderrTailRedacted": safe_diagnostic(stderr),
                "nodeComparison": "not run",
            }
            (round_dir / "failure.json").write_text(json.dumps(failure, indent=2) + "\n")
            CHILDREN.discard(child)
            raise RuntimeError(f"VJ exited before readiness; failure details: {round_dir / 'failure.json'}")
        connection = http.client.HTTPConnection("127.0.0.1", port, timeout=10)
        try:
            first = issue(connection, "/health")
            first_valid = time.perf_counter_ns()
            connection.close()
            break
        except (OSError, AssertionError, ValueError, http.client.HTTPException):
            connection.close()
            time.sleep(.02)
    if first_valid is None:
        if child.poll() is None:
            child.send_signal(signal.SIGTERM)
            try:
                child.wait(timeout=5)
            except subprocess.TimeoutExpired:
                child.kill(); child.wait()
        stderr_done.wait(2)
        stderr = b"".join(stderr_chunks)
        round_dir.mkdir(parents=True, exist_ok=True)
        failure = {
            "schema": "vj-blog-vj-only-python-failure/v1", "round": index,
            "failure": "readiness_timeout", "readyTimeoutSeconds": args.ready_timeout,
            "binary": str(args.binary), "binarySha256": digest(args.binary),
            "packageRoot": str(args.package_root), "sourceVjSha256": source_hash,
            "seedSha256": db_before, "stderrSha256": hashlib.sha256(stderr).hexdigest(),
            "stderrTailRedacted": safe_diagnostic(stderr),
            "nodeComparison": "not run",
        }
        (round_dir / "failure.json").write_text(json.dumps(failure, indent=2) + "\n")
        CHILDREN.discard(child)
        raise RuntimeError(f"VJ readiness timeout; failure details: {round_dir / 'failure.json'}")
    ready_ms = (first_valid - process_started) / 1_000_000
    readiness_rss = process_rss(child.pid)

    # Match the workload's route mix while warming the same source-lane process.
    warmup_started = time.perf_counter_ns()
    warm_connection = http.client.HTTPConnection("127.0.0.1", port, timeout=10)
    for n in range(args.warmup):
        issue(warm_connection, ROUTES[n % len(ROUTES)], benchmark_request_id(n))
    warm_connection.close()
    remaining_ms = args.warmup_settle_ms - (time.perf_counter_ns() - warmup_started) / 1_000_000
    if remaining_ms > 0:
        time.sleep(remaining_ms / 1000)

    rss_peak = process_rss(child.pid)
    rss_lock = threading.Lock()
    sample_stop = threading.Event()

    def sample_memory() -> None:
        nonlocal rss_peak
        while not sample_stop.wait(.01):
            rss = process_rss(child.pid)
            if rss is not None:
                with rss_lock:
                    rss_peak = max(rss_peak or 0, rss)

    sampler = threading.Thread(target=sample_memory, daemon=True)
    sampler.start()
    cpu_before = process_cpu_seconds(child.pid)

    load_started = time.perf_counter_ns()
    next_index = 0
    next_lock = threading.Lock()
    results: list[dict] = []
    errors: list[str] = []

    def worker() -> None:
        nonlocal next_index
        connection = http.client.HTTPConnection("127.0.0.1", port, timeout=20)
        try:
            while True:
                with next_lock:
                    current = next_index
                    next_index += 1
                if current >= args.requests:
                    return
                try:
                    result = issue(connection, ROUTES[current % len(ROUTES)],
                                   benchmark_request_id(args.warmup + current))
                    with next_lock:
                        results.append(result)
                except Exception as error:
                    with next_lock:
                        errors.append(f"request={current}: {error!r}")
                    return
        finally:
            connection.close()

    with concurrent.futures.ThreadPoolExecutor(max_workers=args.concurrency) as pool:
        list(pool.map(lambda _: worker(), range(args.concurrency)))
    load_ended = time.perf_counter_ns()
    assert not errors, errors[:4]
    assert len(results) == args.requests, (len(results), args.requests)
    cpu_after = process_cpu_seconds(child.pid)
    sample_stop.set(); sampler.join()
    child.send_signal(signal.SIGTERM)
    try:
        child.wait(timeout=10)
    except subprocess.TimeoutExpired:
        child.kill(); child.wait()
        raise RuntimeError("VJ shutdown exceeded 10 seconds")
    stderr_done.wait(2)
    stderr = b"".join(stderr_chunks)
    db_after = digest(database)
    assert db_after == db_before, "read workload changed database bytes"
    assert child.returncode == 0, f"VJ shutdown failed ({child.returncode})"
    CHILDREN.discard(child)
    latencies = [entry["latencyMs"] for entry in results]
    load_ms = (load_ended - load_started) / 1_000_000
    cpu_ms = (cpu_after - cpu_before) * 1000 if cpu_before is not None and cpu_after is not None else None
    report = {
        "schema": "vj-blog-vj-only-python-round/v1", "round": index,
        "binary": str(args.binary), "binarySha256": digest(args.binary),
        "target": str(args.binary).split("/targets/")[1].split("/")[0],
        "packageRoot": str(args.package_root), "sourceVjSha256": source_hash,
        "seedSha256": db_before, "command": [str(args.binary), "run", str(args.package_root / "api.vj")],
        "readinessMsToFirstValidatedHealth": ready_ms,
        "startupTrace": read_startup_trace(startup_trace_path) if args.startup_trace else None,
        "firstResponse": first, "warmupRequests": args.warmup, "warmupSettleMs": args.warmup_settle_ms,
        "requests": args.requests, "concurrency": args.concurrency,
        "validatedBodies": len(results), "validatedHeaders": len(results),
        "latencyMs": summarize(latencies), "loadDurationMs": load_ms,
        "throughputPerSecond": len(results) * 1000 / load_ms,
        "serverCpuMs": cpu_ms,
        "serverCpuMsPerValidatedResponse": cpu_ms / len(results) if cpu_ms is not None else None,
        "readinessRssBytes": readiness_rss,
        "peakRssBytesDuringLoad": rss_peak,
        "databaseUnchanged": db_after == db_before,
        "shutdownExitCode": child.returncode,
        "stderrSha256": hashlib.sha256(stderr).hexdigest(),
        "httpProfileLines": [line.decode(errors="replace") for line in stderr.splitlines()
                             if line.startswith(b"[VJ_HTTP_PROFILE]")][-8192:],
        "requestSpanCorrelation": correlate_request_spans(
            [line.decode(errors="replace") for line in stderr.splitlines()
             if line.startswith(b"[VJ_HTTP_PROFILE]")], results) if args.http_profile else None,
        "sourceInterfaceProfileLines": [line.decode(errors="replace") for line in stderr.splitlines()
                                         if line.startswith((b"[VJ_SOURCE_INTERFACE_PROFILE]",
                                                             b"[VJ_SOURCE_INTERFACE_SETUP_PROFILE]",
                                                             b"[VJ_SOURCE_INTERFACE_PASS_PROFILE]"))][-2048:],
        "semanticValidationDetailLines": [line.decode(errors="replace") for line in stderr.splitlines()
                                           if line.startswith((b"[semantic-validation-cost]",
                                                               b"[semantic-detail]"))][-4096:],
        "responseEvidence": results,
        "componentCostProfile": ({"path": str(component_cost_path), "sha256": digest(component_cost_path)}
                                 if args.component_cost_profile else None),
    }
    (round_dir / "round.json").write_text(json.dumps(report, indent=2) + "\n")
    return report


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--repo", type=Path, required=True)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--package-root", type=Path, required=True)
    parser.add_argument("--seed", type=Path, required=True)
    parser.add_argument("--expected-seed-sha256",
                        default="d063ca731af03bd68e40f32944ef8e26fe69d9d61b3d9fad14654fcf051996af",
                        help="required seed identity for this acquisition; defaults to the historical fixture")
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--rounds", type=int, default=5)
    parser.add_argument("--requests", type=int, default=2048)
    parser.add_argument("--warmup", type=int, default=2048)
    parser.add_argument("--warmup-settle-ms", type=int, default=0,
                        help="minimum elapsed warmup window before measured requests")
    parser.add_argument("--concurrency", type=int, default=16)
    parser.add_argument("--port-base", type=int, default=43200)
    parser.add_argument("--ready-timeout", type=int, default=120)
    parser.add_argument("--http-profile", action="store_true",
                        help="explicitly enable server HTTP transport profiling")
    parser.add_argument("--component-cost-profile", action="store_true",
                        help="retain request-tier and component cost diagnostics")
    parser.add_argument("--startup-trace", action="store_true",
                        help="enable bounded startup tracing for phase attribution only")
    parser.add_argument("--startup-trace-max-bytes", type=int, default=4 * 1024 * 1024,
                        help="per-round trace byte limit (runtime hard cap: 16 MiB)")
    parser.add_argument("--startup-trace-max-events", type=int, default=32768,
                        help="per-round trace event limit (runtime hard cap: 100000)")
    args = parser.parse_args()
    if not 1 <= args.startup_trace_max_bytes <= 16 * 1024 * 1024:
        parser.error("--startup-trace-max-bytes must be within the runtime 16 MiB hard cap")
    if not 1 <= args.startup_trace_max_events <= 100000:
        parser.error("--startup-trace-max-events must be within the runtime 100000-event hard cap")
    for key in ("repo", "binary", "package_root", "seed"):
        setattr(args, key, getattr(args, key).resolve(strict=True))
    args.output = args.output.resolve()
    assert "/targets/" in str(args.binary), "binary must be below target-isolated artifact root"
    assert re.fullmatch(r"[0-9a-f]{64}", args.expected_seed_sha256), "expected seed SHA-256 must be 64 lowercase hex characters"
    assert digest(args.seed) == args.expected_seed_sha256, "seed bytes do not match the acquisition's expected SHA-256"
    assert args.rounds >= 2 and args.requests > 0 and args.concurrency > 0 and args.warmup >= 0 and args.warmup_settle_ms >= 0
    args.output.mkdir(parents=True, exist_ok=False)
    source_hash = source_fingerprint(args.package_root)
    rounds = [run_round(args, index, source_hash) for index in range(1, args.rounds + 1)]
    p95_values = [row["latencyMs"]["p95"] for row in rounds]
    mean = statistics.fmean(p95_values)
    sd = statistics.stdev(p95_values)
    # Student-t 95% critical values for n=2..10.
    t95 = {2: 12.706, 3: 4.303, 4: 3.182, 5: 2.776, 6: 2.571,
           7: 2.447, 8: 2.365, 9: 2.306, 10: 2.262}.get(len(rounds), 1.96)
    startup_phase_names = (
        "source.parse", "cpp.package-discovery.total",
        "cpp.package-admission.semantic.setup", "cpp.package-admission.semantic.analyze",
        "cpp.package-admission.semantic.total", "semantic.analysis",
        "cpp.checked-program-lowering", "cpp.checked-program-admission",
        "cpp.component-tier.jit-queue-delay", "cpp.component-tier.jit-compile-duration",
        "cpp.component-tier.native-optimized-published", "cpp.component-tier.trace-published",
    )
    startup_phase_summary = None
    if args.startup_trace:
        startup_phase_summary = {}
        for phase in startup_phase_names:
            values = [row["startupTrace"]["phaseDurationMs"][phase]
                      for row in rounds if row.get("startupTrace") and
                      phase in row["startupTrace"]["phaseDurationMs"]]
            if values:
                startup_phase_summary[phase] = confidence(values, t95)
    summary = {
        "schema": "vj-blog-vj-only-python-summary/v1",
        "target": str(args.binary).split("/targets/")[1].split("/")[0],
        "binary": str(args.binary), "binarySha256": digest(args.binary),
        "sourceVjSha256": source_hash, "packageRoot": str(args.package_root),
        "seedSha256": digest(args.seed), "runtimeLane": "ordinary source: vj run api.vj",
        "client": "Python stdlib http.client with thread-pool concurrency",
        "startupTrace": args.startup_trace,
        "rounds": len(rounds), "requestsPerRound": args.requests,
        "warmupRequestsPerRound": args.warmup, "concurrency": args.concurrency,
        "validatedResponses": sum(row["validatedBodies"] for row in rounds),
        "readyMs": confidence([row["readinessMsToFirstValidatedHealth"] for row in rounds], t95),
        "serverListenerReadyMs": confidence([row["startupTrace"]["listenerReadyMs"] for row in rounds
                                              if row.get("startupTrace") and
                                              row["startupTrace"]["listenerReadyMs"] is not None], t95)
        if args.startup_trace else None,
        "startupPhaseDurationMs": startup_phase_summary,
        "throughputPerSecond": confidence([row["throughputPerSecond"] for row in rounds], t95),
        "latencyP50Ms": confidence([row["latencyMs"]["p50"] for row in rounds], t95),
        "latencyP95Ms": {"mean": mean, "sd": sd,
                          "ci95": [mean - t95 * sd / math.sqrt(len(rounds)),
                                   mean + t95 * sd / math.sqrt(len(rounds))],
                          "roundValues": p95_values},
        "latencyP99Ms": confidence([row["latencyMs"]["p99"] for row in rounds], t95),
        "cpuMsPerValidatedResponse": confidence([
            row["serverCpuMsPerValidatedResponse"] for row in rounds
            if row["serverCpuMsPerValidatedResponse"] is not None], t95)
            if all(row["serverCpuMsPerValidatedResponse"] is not None for row in rounds) else None,
        "peakRssBytes": confidence([row["peakRssBytesDuringLoad"] for row in rounds
                                     if row["peakRssBytesDuringLoad"] is not None], t95)
            if all(row["peakRssBytesDuringLoad"] is not None for row in rounds) else None,
        "nodeComparison": "not run",
        "roundReports": [str(args.output / f"round-{row['round']}" / "round.json") for row in rounds],
    }
    (args.output / "summary.json").write_text(json.dumps(summary, indent=2) + "\n")
    print(json.dumps(summary, indent=2))


if __name__ == "__main__":
    main()
