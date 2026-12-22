#!/usr/bin/env python3
"""Verify typed JSON field lookup through ordinary source and artifact modes."""
from __future__ import annotations

import argparse
from pathlib import Path

from check_vj_service_correctness import (
    REPOSITORY_ROOT as ROOT, Process, digest, require, verify_lane_trace, write_json,
)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    binary, evidence = args.binary.resolve(), args.evidence.resolve()
    evidence.mkdir(parents=True, exist_ok=False)
    source = ROOT / "tests/integration/jsonObjectLookup.vj"
    inputs = [binary, source, Path(__file__).resolve(),
              ROOT / "scripts/checks/product/check_vj_service_correctness.py",
              ROOT / "engine/vj/cpp/product/std/json.vj", ROOT / "engine/vj/cpp/product/std/jsonValue.vj",
              binary.parent.parent / "stdlib/stdlib.vjp", binary.parent.parent / "stdlib/stdlib.vjsi"]
    identities = {str(path): digest(path) for path in inputs}
    write_json(evidence / "identities.json", identities)
    report = {"status": "running", "lanes": {}, "performance": "unknown"}
    write_json(evidence / "result.json", report)
    environment = {"VJ_ARTIFACT_ROOT": str(binary.parent.parent)}
    lane = "initialization"
    try:
        for lane in ("source", "program", "aot"):
            selected = source
            if lane != "source":
                selected = evidence / (lane + ".vjp")
                command = [str(binary), "build", str(source), "--emit", "program",
                           *(["--aot"] if lane == "aot" else []), "-o", str(selected)]
                with Process(evidence / ("build-" + lane), command, environment) as process:
                    process.finish(120)
            with Process(evidence / lane, [str(binary), "run", str(selected)], environment) as process:
                process.finish(60)
            # A main function result is not a shell exit-status oracle. This marker
            # is reached only after every semantic check in the fixture succeeds.
            require((evidence / lane / "stdout").read_bytes() == b"JSON_OBJECT_LOOKUP_PASS\n",
                    lane + ": typed JSON lookup acceptance marker missing")
            verify_lane_trace(evidence / lane, lane)
            report["lanes"][lane] = {"status": "passed", "semanticChecks": 12,
                                     "programSha256": digest(selected)}
            write_json(evidence / "result.json", report)
        require(all(digest(Path(path)) == sha for path, sha in identities.items()),
                "lookup inputs changed during acquisition")
    except BaseException as error:
        report.update(status="failed", failedLane=lane, error=repr(error))
        write_json(evidence / "result.json", report)
        raise
    report["status"] = "passed"
    write_json(evidence / "result.json", report)
    print("typed JSON lookup: source/program/AOT passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
