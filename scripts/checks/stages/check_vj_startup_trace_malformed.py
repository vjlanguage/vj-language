#!/usr/bin/env python3
"""Verify that malformed startup trace records are rejected by the reader."""

from __future__ import annotations

import json
from pathlib import Path
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "scripts" / "checks" / "stages"))
from check_vj_startup_trace import REQUIRED_PHASES, read_trace  # noqa: E402


def expect_rejection(records: list[object], label: str) -> None:
    with tempfile.NamedTemporaryFile("w", encoding="utf-8", suffix=".jsonl") as stream:
        for record in records:
            if isinstance(record, str):
                stream.write(record + "\n")
            else:
                stream.write(json.dumps(record) + "\n")
        stream.flush()
        try:
            read_trace(Path(stream.name), REQUIRED_PHASES)
        except (RuntimeError, ValueError, json.JSONDecodeError):
            return
    raise RuntimeError(f"malformed startup trace was accepted: {label}")


def valid_records() -> list[dict[str, object]]:
    return [
        {"schema": "vj.startup.v1", "phase": phase, "duration_ms": 0.1}
        for phase in sorted(REQUIRED_PHASES)
    ]


def main() -> int:
    records = valid_records()

    unknown_schema = [dict(record, schema="vj.startup.unknown") for record in records]
    expect_rejection(unknown_schema, "unknown schema")

    missing_phase = [record for record in records if record["phase"] != "startup.end"]
    expect_rejection(missing_phase, "missing required phase")

    non_numeric = [dict(record, duration_ms="0.1") for record in records]
    expect_rejection(non_numeric, "non-numeric duration")

    expect_rejection(["not-json"], "invalid JSON")
    print("VJ startup trace malformed-input check: PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
