"""Canonical successful and scheduled-post failure outputs for worker checks."""
from __future__ import annotations

import sqlite3
from typing import Any

from check_vj_service_correctness import require, strict_json

POLICY = "SQLite storage: profile=rollback-full journal=delete synchronous=2 autocheckpoint=0 ephemeral=0"
ERROR_RESULT = {"status": "error", "published_count": 0, "message": "Failed to publish due scheduled posts."}


def result(count: int) -> dict[str, object]:
    return {"status": "ok", "published_count": count, "message": ""}


def validate_stderr(owner: str, case: str, lines: list[str]) -> None:
    """Require the expected native failure identity without admitting arbitrary logs."""
    if owner == "vj":
        require(not lines, "unexpected worker stderr")
        return
    require(owner == "node" and bool(lines) and POLICY in lines, "unexpected worker stderr")
    diagnostics = [line for line in lines if line != POLICY]
    expected = {"sqlFailure": ("SQLITE_CONSTRAINT_TRIGGER", sqlite3.SQLITE_CONSTRAINT_TRIGGER),
                "nativeCancel": ("SQLITE_INTERRUPT", sqlite3.SQLITE_INTERRUPT)}
    require(len(diagnostics) == (1 if case in expected else 0), "unexpected worker native diagnostics")
    for line in diagnostics:
        prefix = "SQLite operation failure: "
        require(line.startswith(prefix), "unexpected worker stderr")
        value = strict_json(line[len(prefix):].encode())
        require(isinstance(value, dict) and set(value) ==
                {"code", "errno", "lastNativeOperation", "writer", "leaseId"},
                "unexpected worker native diagnostic fields")
        code, error_number = expected[case]
        lease = value["leaseId"]
        require(value["code"] == code and type(value["errno"]) is int and value["errno"] == error_number and
                value["lastNativeOperation"] == "run" and value["writer"] is True and
                isinstance(lease, str) and 0 < len(lease) <= 32 and lease.isascii() and
                lease.isdigit() and not lease.startswith("0"), "worker native failure identity differs")


def timing_contract(vj: dict[str, Any], node: dict[str, Any], *,
                    cases: tuple[str, ...] = ("loop", "nativeCancel")) -> dict[str, Any]:
    """Compare lifecycle ordering/bounds without requiring equal wall clocks."""
    observations = {}
    require(len(set(cases)) == len(cases) and set(cases) <= {"loop", "nativeCancel"},
            "unknown worker timing case")
    for case in cases:
        left = vj[case]["timing"]
        right = node[case]["timing"]
        if case == "loop":
            for owner, timing in (("vj", left), ("node", right)):
                require(timing["firstPublicationMs"] is not None and timing["secondPublicationMs"] is not None,
                        f"{owner} loop publication timing is incomplete")
                require(0 < timing["firstPublicationMs"] < timing["secondPublicationMs"] <= 15_000,
                        f"{owner} loop publication ordering/bound violated")
        else:
            for owner, timing in (("vj", left), ("node", right)):
                require(timing["cancellationReadyMs"] is not None and
                        0 < timing["cancellationReadyMs"] <= 15_000,
                        f"{owner} cancellation timing is incomplete or out of bounds")
        observations[case] = {"vj": left, "node": right}
    return observations
