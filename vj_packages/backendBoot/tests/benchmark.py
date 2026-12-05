"""Measure paired raw and package HTTP request paths on the selected runtime."""
import argparse
import http.client
import json
import os
from pathlib import Path
import socket
import statistics
import subprocess
import time

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("runtime", type=Path)
parser.add_argument("--evidence", type=Path, required=True)
args = parser.parse_args()
args.evidence.mkdir(parents=True, exist_ok=True)
records = {"load": subprocess.check_output(["uptime"], text=True), "runs": [],
           "executionWorkers": 1, "processExits": [],
           "claim": "Paired sequential loopback latency for equal parameter responses with one no-op package middleware"}
for repetition in range(5):
    for variant in (("raw", "package") if repetition % 2 == 0 else ("package", "raw")):
        entry = Path(__file__).parent / ("rawBenchmark/server.vj" if variant == "raw" else "benchmarkService.vj")
        with socket.socket() as lease:
            lease.bind(("127.0.0.1", 0))
            port = lease.getsockname()[1]
        env = dict(os.environ, VJ_ENV_FILE=os.devnull, VJ_ROUTE_TEST_PORT=str(port), VJ_HTTP_EXECUTION_WORKERS="1")
        conn = http.client.HTTPConnection("127.0.0.1", port, timeout=2)
        def request():
            conn.request("GET", "/api/objects/a%2Bb")
            result = conn.getresponse()
            assert (result.status, result.read()) == (200, b"a+b")
        with (args.evidence / f"{variant}-{repetition}.log").open("w") as log:
            started = time.perf_counter_ns()
            process = subprocess.Popen([str(args.runtime.resolve()), "run", str(entry)], env=env, stdout=log, stderr=log)
            try:
                deadline = time.monotonic() + 8
                while True:
                    try:
                        request()
                        break
                    except OSError:
                        conn.close()
                        if process.poll() is not None or time.monotonic() >= deadline:
                            raise
                        time.sleep(.005)
                ready_ms = (time.perf_counter_ns() - started) / 1e6
                for _ in range(100):
                    request()
                samples = []
                started = time.perf_counter_ns()
                for _ in range(500):
                    call_started = time.perf_counter_ns()
                    request()
                    samples.append((time.perf_counter_ns() - call_started) / 1e6)
                duration = (time.perf_counter_ns() - started) / 1e9
                records["runs"].append({"variant": variant, "entry": str(entry.resolve()), "repetition": repetition, "requests": 500,
                    "errors": 0, "readyMs": ready_ms, "medianMs": statistics.median(samples),
                    "p95Ms": sorted(samples)[474], "requestsPerSecond": 500 / duration, "samplesMs": samples,
                    "rssKiB": int(subprocess.check_output(["ps", "-o", "rss=", "-p", str(process.pid)]))})
            finally:
                conn.close()
                process.terminate()
                try:
                    process.wait(5)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()
                records["processExits"].append({"variant": variant, "repetition": repetition, "exit": process.returncode})
                (args.evidence / "results.json").write_text(json.dumps(records, indent=2) + "\n")
            assert process.returncode == 0, records["processExits"][-1]
for variant in ("raw", "package"):
    rows = [r for r in records["runs"] if r["variant"] == variant]
    print(variant, {key: {"median": statistics.median(r[key] for r in rows),
                         "min": min(r[key] for r in rows), "max": max(r[key] for r in rows)}
                    for key in ("medianMs", "p95Ms", "rssKiB")})
