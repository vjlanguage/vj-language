#!/usr/bin/env python3
"""Run and validate the shared VJBlog public-read route contract for a C++ build."""

import argparse
from collections import Counter
import hashlib
import json
import os
import pathlib
import random
import signal
import socket
import subprocess
import tempfile
import time
import urllib.error
import urllib.request


ROUTES = ("/health", "/api/posts", "/api/metadata")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("binary", type=pathlib.Path)
    parser.add_argument("--source", type=pathlib.Path, default=pathlib.Path("vjblog/api.vj"))
    parser.add_argument("--timeout", type=float, default=30.0)
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    source = args.source.resolve(strict=True)
    port = random.SystemRandom().randrange(32000, 52000)
    base_url = f"http://127.0.0.1:{port}"
    env = os.environ.copy()
    env["VJBLOG_PORT"] = str(port)
    trace_path = None
    if env.get("VJ_CPP_STRATEGY_TRACE") == "1":
        with tempfile.NamedTemporaryFile(prefix="vj-cpp-strategy-trace-", delete=False) as trace:
            trace_path = pathlib.Path(trace.name)
        env["VJ_CPP_STRATEGY_TRACE_FILE"] = str(trace_path)

    def read_trace_events() -> list[dict]:
        if trace_path is None or not trace_path.exists():
            return []
        events = []
        for line in trace_path.read_text().splitlines():
            try:
                events.append(json.loads(line))
            except json.JSONDecodeError:
                continue
        return events

    with tempfile.TemporaryFile(mode="w+") as log:
        process = subprocess.Popen(
            [str(binary), "run", str(source)],
            cwd=source.parent.parent,
            env=env,
            stdout=log,
            stderr=subprocess.STDOUT,
        )
        try:
            deadline = time.monotonic() + args.timeout
            while time.monotonic() < deadline and process.poll() is None:
                try:
                    with socket.create_connection(("127.0.0.1", port), timeout=0.2):
                        break
                except OSError:
                    time.sleep(0.05)
            else:
                log.seek(0)
                trace_tail = read_trace_events()[-24:]
                raise RuntimeError(
                    f"server did not become ready:\n{log.read()[-6000:]}"
                    + (f"\nstrategy trace tail: {json.dumps(trace_tail, sort_keys=True)}"
                       if trace_tail else ""))

            startup_events = read_trace_events()
            route_events = {}
            if trace_path is not None:
                trace_path.write_text("")
            results = []
            for route in ROUTES:
                request = urllib.request.Request(base_url + route, method="GET")
                with urllib.request.urlopen(request, timeout=5) as response:
                    body = response.read()
                    value = json.loads(body)
                    if response.status != 200:
                        raise RuntimeError(f"{route}: unexpected HTTP {response.status}")
                    if response.headers.get_content_type() != "application/json":
                        raise RuntimeError(f"{route}: unexpected content type")
                    if response.headers.get("x-content-type-options") != "nosniff":
                        raise RuntimeError(f"{route}: missing nosniff header")
                    if not isinstance(value, dict):
                        raise RuntimeError(f"{route}: expected a JSON object")
                    results.append({
                        "path": route,
                        "status": response.status,
                        "content_type": response.headers.get("content-type"),
                        "x_content_type_options": response.headers.get("x-content-type-options"),
                        "body_bytes": len(body),
                        "body_sha256": hashlib.sha256(body).hexdigest(),
                        "top_level_fields": sorted(value),
                    })
                if trace_path is not None:
                    route_events[route] = read_trace_events()
                    trace_path.write_text("")
            if process.poll() is None:
                shutdown_name = os.environ.get("VJ_CPP_PROBE_SHUTDOWN_SIGNAL", "SIGINT")
                process.send_signal(getattr(signal, shutdown_name))
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
            report = {
                "binary": str(binary),
                "source": str(source),
                "routes": results,
                "child_exit_code": process.returncode,
            }
            if trace_path is not None:
                def call_counts(events):
                    counts = Counter(
                        f"{event['function']}:{event.get('name', '')}"
                        for event in events if event.get("event") in ("fallback", "backend_call")
                    )
                    return dict(sorted(counts.items()))

                def backend_call_counts(events):
                    counts = Counter(
                        f"{event['function']}:{event.get('name', '')}"
                        for event in events if event.get("event") == "backend_call"
                    )
                    return dict(sorted(counts.items()))

                events = startup_events + [event for group in route_events.values() for event in group]
                backend_calls = [event for event in events if event.get("event") == "backend_call"]
                fallback_calls = [event for event in events if event.get("event") == "fallback"]
                eligible_functions = [event for event in events if event.get("event") == "eligible"]
                compiled_functions = [event for event in events if event.get("event") == "compiled"]
                compile_failures = [event for event in events if event.get("event") == "compile_failed"]
                ineligible_functions = [
                    event for event in events
                    if event.get("event", "").startswith("ineligible_")
                ]
                report["strategy_coverage"] = {
                    "event_counts": dict(Counter(event.get("event", "unknown") for event in events)),
                    "startup_event_counts": dict(Counter(event.get("event", "unknown") for event in startup_events)),
                    "eligible_functions": sorted({event["function"] for event in eligible_functions}),
                    "compiled_functions": sorted({event["function"] for event in compiled_functions}),
                    "compile_failures": sorted({
                        f"{event['function']}:{event.get('name', '')}" for event in compile_failures
                    }),
                    "compile_failure_details": sorted({
                        f"{event['function']}:{event.get('name', '')}:{event.get('detail', '')}"
                        for event in compile_failures
                    }),
                    "ineligible_functions": sorted({
                        f"{event['event']}:{event['function']}:{event.get('name', '')}"
                        for event in ineligible_functions
                    }),
                    "backend_calls": len(backend_calls),
                    "backend_functions": sorted({event["function"] for event in backend_calls}),
                    "fallback_calls": len(fallback_calls),
                    "fallback_function_call_counts": call_counts(fallback_calls),
                    "startup_call_counts": call_counts(startup_events),
                    "startup_backend_call_counts": backend_call_counts(startup_events),
                    "route_call_counts": {route: call_counts(events)
                        for route, events in route_events.items()},
                    "route_backend_call_counts": {route: backend_call_counts(events)
                        for route, events in route_events.items()},
                    "backends": sorted({event.get("backend") for event in events}),
                }
            print(json.dumps(report, sort_keys=True))
            return 0
        finally:
            if process.poll() is None:
                process.terminate()
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
            if trace_path is not None:
                trace_path.unlink(missing_ok=True)


if __name__ == "__main__":
    raise SystemExit(main())
