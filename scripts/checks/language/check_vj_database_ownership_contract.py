#!/usr/bin/env python3
"""Check the bounded LT-014.2 database ownership contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-database-ownership-contract-2026-07-30.md"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-014.2",
        "DbConnection",
        "DbResult",
        "DbStatement",
        "DbPool",
        "connect(url)",
        "close(conn)",
        "resultFree",
        "Internal URL-keyed pool",
        "Explicit `DbPool`",
        "begin(conn)",
        "commit",
        "rollback",
        "must not commit implicitly",
        "transferred to the result",
        "released in `resultFree`",
        "defer",
        "closeOnCancel",
        "interchangeable",
        "VJLANG-LT-014.1",
        "VJLANG-LT-014.3",
        "VJLANG-LT-014.5",
        "VJLANG-LT-013.3",
        "VJLANG-LT-005.3.4.2",
    )
    missing = [phrase for phrase in required if phrase not in text]
    if missing:
        for phrase in missing:
            print(f"ERROR: database ownership contract is missing: {phrase}")
        return 1

    if text.count("| `DbConnection` |") < 1 or text.count("| `DbResult` |") < 1:
        print("ERROR: database ownership type table is incomplete")
        return 1
    if "Internal URL-keyed pool" not in text or "Explicit `DbPool`" not in text:
        print("ERROR: pool ownership shapes are incomplete")
        return 1

    print("VJ database ownership: connection/result defer-first rules recorded")
    print("VJ database ownership: internal vs explicit pool shapes separated")
    print("VJ database ownership: transaction/statement/result release points recorded")
    return 0


if __name__ == "__main__":
    sys.exit(main())
