#!/usr/bin/env python3
"""Check the bounded LT-016.2 logging sinks/ownership contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-logging-sinks-ownership-2026-07-30.md"
LOGGING_H = ROOT / "include/vj/logging.hpp"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-016.2",
        "VJLANG-LT-016.1",
        "vj_log_handler_console",
        "vj_log_handler_file",
        "vj_log_handler_rotating_file",
        "vj_log_handler_callback",
        "vj_log_handler_null",
        "vj_logger_flush",
        "vj_logger_shutdown",
        "vj_logger_free",
        "defer",
        "VJLANG-FOUNDATION-008",
        "fclose(stdout/stderr)",
        "single-logger",
        "print",
        "std.fs.write",
        "Network syslog",
        "VJLANG-LT-016.3",
        "best-effort",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    header = LOGGING_H.read_text(encoding="utf-8")
    for phrase in (
        "vj_log_handler_console",
        "vj_log_handler_file",
        "vj_log_handler_rotating_file",
        "vj_log_handler_callback",
        "vj_log_handler_null",
        "vj_log_handler_free",
        "vj_logger_flush",
        "vj_logger_shutdown",
        "vj_logger_free",
    ):
        if phrase not in header:
            errors.append(f"logging.h missing {phrase}")

    if "| Sink kind | C baseline | Public product role |" not in text:
        errors.append("sink inventory table missing")
    if "| Resource | Owner | Cleanup |" not in text:
        errors.append("ownership matrix missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ logging sinks: console/file/rotating/callback/null inventory recorded")
    print("VJ logging sinks: explicit flush/free/shutdown ownership recorded")
    print("VJ logging sinks: network/shell sinks and print-as-sink rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())
