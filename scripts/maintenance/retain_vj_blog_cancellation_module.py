#!/usr/bin/env python3
"""Retain one authenticated Blog cancellation module as a correctness cohort."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import shutil
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
from check_vj_service_correctness import inspect_lane_trace


def digest(path: Path) -> str:
    value = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            value.update(block)
    return value.hexdigest()


def read(path: Path) -> dict:
    return json.loads(path.read_text(encoding="utf-8"))


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--modules", required=True, type=Path)
    parser.add_argument("--binary", required=True, type=Path)
    parser.add_argument("--lane", required=True, choices=("source", "program", "aot"))
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    modules = args.modules.resolve(strict=True)
    binary = args.binary.resolve(strict=True)
    output = args.output.absolute()
    if output.exists() or output.is_symlink():
        raise ValueError("cancellation cohort output already exists")
    parent = read(modules / "acquisition-plan.json")
    if parent.get("status") != "completed-scoped" or parent["producer"]["sha256"] != digest(binary):
        raise ValueError("cancellation modules do not match the current producer")
    authenticated = {}
    for row in read(modules / "evidence-manifest.json"):
        path = Path(row["path"]).resolve(strict=True)
        if not path.is_relative_to(modules) or digest(path) != row["sha256"] or path in authenticated:
            raise ValueError("cancellation evidence manifest differs")
        authenticated[path] = row["sha256"]

    def verified(path: Path) -> Path:
        path = path.resolve(strict=True)
        if path not in authenticated:
            raise ValueError("cancellation input is absent from the evidence manifest")
        return path

    module = modules / args.lane
    plan_path = verified(module / "acquisition-plan.json")
    plan = read(plan_path)
    payload = module / "evidence"
    acceptance = read(verified(payload / "acceptance.json"))
    if not (plan.get("status") == "passed-scoped" and plan.get("exitCode") == 0
            and plan.get("producer", {}).get("sha256") == parent["producer"]["sha256"]
            and acceptance.get("status") == "passed-scoped"
            and acceptance.get("inputStability") == "verified"
            and acceptance.get("workloads") == ["blog-cancellation"]
            and set(acceptance.get("lanes", {})) == {args.lane}
            and acceptance["lanes"][args.lane].get("blogCancellationValidatedResponses") == 4):
        raise ValueError("cancellation module is incomplete")
    api = payload / args.lane / "blog-cancellation/api"
    probe = read(verified(api / "cancellation.json"))
    if not (probe.get("status") == "passed" and probe.get("resetAttempted") is True
            and probe.get("completionBeforeReset") is None
            and probe.get("independentRequest", {}).get("beforeLockRelease") is True):
        raise ValueError("cancellation probe is incomplete")
    inspect_lane_trace(api, args.lane, diagnostic_tiers=True)
    for path in payload.rglob("*"):
        if path.is_file():
            verified(path)
    shutil.copytree(payload, output)
    for source in payload.rglob("*"):
        if source.is_file() and digest(source) != digest(output / source.relative_to(payload)):
            raise ValueError("cancellation cohort copy differs")
    (output / "input-module.json").write_text(json.dumps({
        "lane": args.lane, "plan": str(plan_path), "planSha256": digest(plan_path),
        "manifest": str((modules / "evidence-manifest.json").resolve()),
        "manifestSha256": digest(modules / "evidence-manifest.json"),
    }, indent=2) + "\n")
    print(f"{args.lane} cancellation cohort passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
