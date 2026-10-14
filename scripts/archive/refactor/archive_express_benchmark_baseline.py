#!/usr/bin/env python3
"""Archive and validate the reproducible Express benchmark baseline."""

from __future__ import annotations

import argparse
import datetime as dt
import hashlib
import json
import platform
import subprocess
import sys
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[3]
DEFAULT_BASELINE = REPO_ROOT / "benchmarks/benchmark_express_cpp20.json"
FIXTURES = (
    Path("benchmarks/express/routerProfileBench.vj"),
    Path("benchmarks/express/smallProdAppBench.vj"),
    Path("benchmarks/express/nestedRouterErrorBench.vj"),
)
BENCHMARK_OWNER = Path("benchmarks/bench_express.cpp")
EXPECTED_BENCHMARKS = {
    "express/run_router_profile_matrix",
    "express/run_small_prod_app_cycle",
    "express/run_nested_router_error_cycle",
}
MIN_ITERATIONS = 5
MIN_WARMUP_ITERATIONS = 2
CANONICAL_COMMAND = "zig build bench-express -- -i 5 -f json -o <baseline-raw.json>"
BUILD_MODE = "Debug (zig build default)"


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def command_output(*args: str) -> str:
    return subprocess.check_output(args, cwd=REPO_ROOT, text=True).strip()


def expected_provenance() -> dict[str, object]:
    return {
        "schema_version": 1,
        "canonical_command": CANONICAL_COMMAND,
        "build_mode": BUILD_MODE,
        "fixture_sha256": {str(path): sha256(REPO_ROOT / path) for path in FIXTURES},
        "benchmark_owner_sha256": sha256(REPO_ROOT / BENCHMARK_OWNER),
    }


def validate_payload(payload: object, *, require_current_host: bool) -> list[str]:
    failures: list[str] = []
    if not isinstance(payload, dict):
        return ["baseline must be a JSON object"]

    entries = payload.get("benchmarks")
    if not isinstance(entries, list):
        failures.append("baseline is missing its benchmarks array")
        entries = []

    names: set[str] = set()
    for entry in entries:
        if not isinstance(entry, dict):
            failures.append("baseline contains a non-object benchmark entry")
            continue
        name = entry.get("name")
        if isinstance(name, str):
            names.add(name)
        else:
            failures.append("baseline benchmark entry is missing a name")
        if not isinstance(entry.get("mean_ns"), (int, float)) or entry["mean_ns"] <= 0:
            failures.append(f"{name!r}: mean_ns must be positive")
        if entry.get("iterations", 0) < MIN_ITERATIONS:
            failures.append(f"{name!r}: iterations must be at least {MIN_ITERATIONS}")
        if entry.get("warmup_iterations", 0) < MIN_WARMUP_ITERATIONS:
            failures.append(
                f"{name!r}: warmup_iterations must be at least {MIN_WARMUP_ITERATIONS}"
            )

    if names != EXPECTED_BENCHMARKS:
        failures.append(
            "baseline workload set differs from the canonical Express suite: "
            f"expected {sorted(EXPECTED_BENCHMARKS)}, got {sorted(names)}"
        )

    provenance = payload.get("provenance")
    if not isinstance(provenance, dict):
        return failures + ["baseline is missing its provenance object"]

    for key, value in expected_provenance().items():
        if provenance.get(key) != value:
            failures.append(f"baseline provenance mismatch for {key}")

    for key in ("source_commit", "collected_at", "zig_version"):
        if not isinstance(provenance.get(key), str) or not provenance[key]:
            failures.append(f"baseline provenance is missing {key}")

    host = provenance.get("host")
    if not isinstance(host, dict) or not all(
        isinstance(host.get(key), str) and host[key] for key in ("system", "machine", "platform")
    ):
        failures.append("baseline provenance is missing host identity")
    elif require_current_host:
        current_host = {
            "system": platform.system(),
            "machine": platform.machine(),
            "platform": platform.platform(),
        }
        if host != current_host:
            failures.append("baseline host identity differs from the current release-comparison host")

    return failures


def archive(input_path: Path, output_path: Path) -> int:
    raw = json.loads(input_path.read_text(encoding="utf-8"))
    raw_failures = validate_payload(
        {**raw, "provenance": {**expected_provenance(), "source_commit": "raw", "collected_at": "raw", "zig_version": "raw", "host": {"system": "raw", "machine": "raw", "platform": "raw"}}},
        require_current_host=False,
    )
    if raw_failures:
        for failure in raw_failures:
            print(f"error: {failure}", file=sys.stderr)
        return 1

    payload = {
        "name": raw.get("name", "Representative Express/Web Benchmark Suite"),
        "provenance": {
            **expected_provenance(),
            "source_commit": command_output("git", "rev-parse", "HEAD"),
            "collected_at": dt.datetime.now(dt.timezone.utc).replace(microsecond=0).isoformat(),
            "zig_version": command_output("zig", "version"),
            "host": {
                "system": platform.system(),
                "machine": platform.machine(),
                "platform": platform.platform(),
            },
        },
        "benchmarks": raw["benchmarks"],
    }
    output_path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")
    print(f"archived provenance-complete Express baseline: {output_path.relative_to(REPO_ROOT)}")
    return 0


def check(path: Path, require_current_host: bool) -> int:
    failures = validate_payload(json.loads(path.read_text(encoding="utf-8")), require_current_host=require_current_host)
    if failures:
        for failure in failures:
            print(f"error: {failure}", file=sys.stderr)
        return 1
    print(f"validated provenance-complete Express baseline: {path.relative_to(REPO_ROOT)}")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--input", type=Path)
    parser.add_argument("--output", type=Path, default=DEFAULT_BASELINE)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--require-current-host", action="store_true")
    args = parser.parse_args()
    if args.check == (args.input is not None):
        parser.error("use either --check or --input <raw-result.json>")
    if args.check:
        return check(args.output, args.require_current_host)
    return archive(args.input, args.output)


if __name__ == "__main__":
    raise SystemExit(main())
