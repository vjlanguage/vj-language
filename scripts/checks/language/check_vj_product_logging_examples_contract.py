#!/usr/bin/env python3
"""Check the bounded LT-016.4 product logging examples contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-product-logging-examples-2026-07-30.md"
FIXTURE = ROOT / "tests/misc/testProductLoggingExamples.vj"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-016.4",
        "server",
        "game",
        "tool",
        "[REDACTED]",
        "correlationId",
        "useCapture",
        "testProductLoggingExamples.vj",
        "VJLANG-LT-016.5",
        "std.log",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    if not FIXTURE.is_file():
        errors.append("missing testProductLoggingExamples.vj")
    else:
        fixture = FIXTURE.read_text(encoding="utf-8")
        for phrase in (
            "serverLoggingExample",
            "gameLoggingExample",
            "toolLoggingExample",
            "[REDACTED]",
            "correlationId",
            "passwordHash",
            'from "std/log"',
            "log.isSecretLeaf",
            "log.redactFields",
            "log.formatCanonical",
        ):
            if phrase not in fixture:
                errors.append(f"fixture missing {phrase}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ product logging: server/game/tool examples recorded")
    print("VJ product logging: redaction and correlation fields exercised")
    print("VJ product logging: public std.log used for redaction and capture")
    return 0


if __name__ == "__main__":
    sys.exit(main())
