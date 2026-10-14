#!/usr/bin/env python3
"""Check the bounded LT-013.3 network resource/task integration contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-network-resource-task-contract-2026-07-30.md"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-013.3",
        "TcpListener",
        "TcpConnection",
        "UdpSocket",
        "defer",
        "typed capture record",
        "does not invent close",
        "Task cancel does not close",
        "spawnOpts",
        "closeOnCancel",
        "closeOnCancel",
        "GC timing is not a product cleanup protocol",
        "Abandoned foundation handles",
        "HTTP server `int` id",
        "invalidHandle",
        "VJLANG-LT-013.2",
        "VJLANG-LT-013.4",
        "VJLANG-LT-013.6",
        "VJLANG-LT-005.3.4.2",
        "std.task",
    )
    missing = [phrase for phrase in required if phrase not in text]
    if missing:
        for phrase in missing:
            print(f"ERROR: network resource/task contract is missing: {phrase}")
        return 1

    if text.count("| `TcpListener` |") < 1 or text.count("| `TcpConnection` |") < 1:
        print("ERROR: network capture table is incomplete")
        return 1

    print("VJ network resources: defer-first ownership and typed task capture recorded")
    print("VJ network resources: default cancel does not auto-close; closeOnCancel is opt-in")
    print("VJ network resources: fixtures, native verification, and HTTP boundary remain deferred")
    return 0


if __name__ == "__main__":
    sys.exit(main())
