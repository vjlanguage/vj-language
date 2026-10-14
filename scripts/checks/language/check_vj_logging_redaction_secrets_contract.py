#!/usr/bin/env python3
"""Check the bounded LT-016.3 logging redaction/secrets contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-logging-redaction-secrets-2026-07-30.md"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-016.3",
        "VJLANG-LT-016.1",
        "VJLANG-LT-016.2",
        "[REDACTED]",
        "password",
        "passwd",
        "secret",
        "token",
        "accessToken",
        "refreshToken",
        "authorization",
        "apiKey",
        "privateKey",
        "clientSecret",
        "cookie",
        "setCookie",
        "case-insensitive",
        "leaf name",
        "passwordHash",
        "before formatter + sink write",
        "correlationId",
        "causeMessage",
        "print",
        "std.env",
        "Regex-scanning",
        "secure memory wipe",
        "VJLANG-LT-016.4",
        "minimum denylist",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    if "| Key | Examples / notes |" not in text:
        errors.append("secret key table missing")
    if "| Replacement value |" not in text and "| Concern | Rule |" not in text:
        errors.append("redaction representation table missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ logging redaction: minimum secret leaf denylist recorded")
    print("VJ logging redaction: [REDACTED] pre-sink replacement recorded")
    print("VJ logging redaction: message auto-scan and memory-wipe claims rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())
