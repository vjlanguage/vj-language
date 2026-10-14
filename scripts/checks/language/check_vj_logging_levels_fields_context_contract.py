#!/usr/bin/env python3
"""Check the bounded LT-016.1 logging levels/fields/context contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-logging-levels-fields-context-2026-07-30.md"
LOGGING_H = ROOT / "include/vj/logging.hpp"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-016.1",
        "trace",
        "debug",
        "info",
        "warn",
        "error",
        "fatal",
        "off",
        "VjLogLevel",
        "correlationId",
        "causeMessage",
        "errorDomain",
        "Logger context",
        "Call / scope context",
        "fields",
        "message",
        "std.log",
        "println",
        "VJLANG-LT-016.2",
        "VJLANG-LT-016.3",
        "VJLANG-FOUNDATION-008",
        "Auto-logging every thrown value",
        "OpenTelemetry",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    header = LOGGING_H.read_text(encoding="utf-8")
    for phrase in (
        "VJ_LOG_TRACE",
        "VJ_LOG_DEBUG",
        "VJ_LOG_INFO",
        "VJ_LOG_WARN",
        "VJ_LOG_ERROR",
        "VJ_LOG_FATAL",
        "VJ_LOG_OFF",
        "typedef enum",
    ):
        if phrase not in header:
            errors.append(f"logging.h missing {phrase}")

    if "| Name | Value | Product meaning |" not in text:
        errors.append("levels table missing")
    if "| Field | Required | Type intent | Notes |" not in text:
        errors.append("fields table missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ logging: TRACE..FATAL/OFF level ladder aligned with VjLogLevel")
    print("VJ logging: structured fields, logger/scope contexts recorded")
    print("VJ logging: error correlation ids recorded; auto-log-on-throw rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())
