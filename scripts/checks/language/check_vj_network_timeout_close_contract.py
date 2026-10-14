#!/usr/bin/env python3
"""Check the bounded LT-013.2 network timeout/cancellation/close contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-network-timeout-close-contract-2026-07-30.md"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-013.2",
        "timeoutMs < 0",
        "timeoutMs == 0",
        "timeoutMs > 0",
        "non-terminal",
        "does not, by default, close or abort the socket",
        "shutdownWrite(connection)",
        "shutdownRead(connection)",
        "close(connection)",
        "Half-close is TCP-only",
        "idempotent",
        "accept(listener, timeoutMs)",
        "connect(address, timeoutMs)",
        "fails closed",
        "connectionReset",
        "invalidHandle",
        "VJLANG-LT-013.3",
        "VJLANG-LT-013.6",
        "std.task",
    )
    missing = [phrase for phrase in required if phrase not in text]
    if missing:
        for phrase in missing:
            print(f"ERROR: network timeout/close contract is missing: {phrase}")
        return 1

    if text.count("| `shutdownWrite") < 1 or text.count("| `close(connection)") < 1:
        print("ERROR: network close operation table is incomplete")
        return 1

    print("VJ network control: timeout and non-terminal observation rules recorded")
    print("VJ network control: half-close vs full-close and default task-cancel rules recorded")
    print("VJ network control: resource/task, fixtures, and HTTP boundary remain deferred")
    return 0


if __name__ == "__main__":
    sys.exit(main())
