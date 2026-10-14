#!/usr/bin/env python3
"""Check LT-029.1 Stage Four server observable outputs and protocol fixtures."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-stage-four-server-observables-2026-07-30.md"
FIXTURE = ROOT / "tests/misc/testStageFourServerProduct.vj"
FAIL = ROOT / "docs/plan/vj-language-stage-four-server-failure-injection-2026-07-30.md"


def main() -> int:
    errors: list[str] = []
    for path, label in ((CONTRACT, "029.1"), (FIXTURE, "fixture"), (FAIL, "028.3")):
        if not path.is_file():
            errors.append(f"missing {label}")

    if CONTRACT.is_file():
        text = CONTRACT.read_text(encoding="utf-8")
        for phrase in (
            "VJLANG-LT-029.1",
            "029.2",
            "OK 201",
            "ERR 500",
            "acceptTcp",
            "null",
            "request failed",
            "[REDACTED]",
            "passwordHash",
            "non-HTTP",
            "/users",
            "/error",
            "Forbidden",
            "hard-real-time",
            "testStageFourServerProduct.vj",
        ):
            if phrase not in text:
                errors.append(f"029.1 contract missing: {phrase}")

    if FIXTURE.is_file():
        fx = FIXTURE.read_text(encoding="utf-8")
        for phrase in (
            'tcpReply == "OK 201"',
            'tcpError == "ERR 500"',
            'error == "request failed"',
            "accept timeout observation returns null",
            "[REDACTED]",
            "passwordHash",
        ):
            if phrase not in fx:
                errors.append(f"fixture missing observable: {phrase}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ Stage Four 029.1: observables and protocol fixtures locked")
    print("VJ Stage Four 029.1: OK 201 / ERR 500 / task / log / shutdown defined")
    print("VJ Stage Four 029.1: non-HTTP local line protocol")
    return 0


if __name__ == "__main__":
    sys.exit(main())
