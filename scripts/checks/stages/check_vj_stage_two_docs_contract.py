#!/usr/bin/env python3
"""Check Stage Two stdlib modules are documented in the language reference."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
LANG_REF = ROOT / "docs/reference/language-reference.md"


def main() -> int:
    text = LANG_REF.read_text(encoding="utf-8")
    required = (
        "| `std.collections` |",
        "| `std.path` |",
        "| `std.fs` |",
        "| `std.process` |",
        "| `std.socket` |",
        "| `std.db` |",
        "| `std.task` |",
        "| `std.env` |",
        "| `std.args` |",
        "| `std.jsonValue` |",
        "| `std.time` |",
        "| `std.crypto` |",
        "Not shipped yet; logging contracts",
        "Current-process argv snapshot",
        "current-process `exit`",
        "Argv-only child process",
        "Lexical path normalize",
        "HTTP remains a library layer",
    )
    missing = [phrase for phrase in required if phrase not in text]
    if missing:
        for phrase in missing:
            print(f"ERROR: language-reference missing: {phrase}")
        return 1

    print("VJ Stage Two docs: language-reference Core Modules list Stage Two stdlib")
    print("VJ Stage Two docs: std.args/exit shipped; std.log remains unshipped")
    return 0


if __name__ == "__main__":
    sys.exit(main())
