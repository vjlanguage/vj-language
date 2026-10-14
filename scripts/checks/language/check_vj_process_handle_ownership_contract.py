#!/usr/bin/env python3
"""Check the bounded LT-012.1 process handle and ownership contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-process-handle-ownership-contract-2026-07-30.md"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-012.1",
        "opaque `Process` handle",
        "new -> spawning -> running -> exiting -> closed",
        "pid_t",
        "invalidHandle",
        "finalizer may stop and reap",
        "spawn(program, args)",
        "shell command line",
        "VJLANG-LT-012.4",
        "std.env",
        "std.task",
        "lastProcessError",
        "system()",
        "no zombie child",
    )
    missing = [phrase for phrase in required if phrase not in text]
    if missing:
        for phrase in missing:
            print(f"ERROR: process handle ownership contract is missing: {phrase}")
        return 1

    if text.count("| `") < 5:
        print("ERROR: process handle state table is incomplete")
        return 1

    print("VJ process handles: opaque Process ownership and state machine recorded")
    print("VJ process handles: argv spawn boundary and rejected shell/pid alternatives recorded")
    print("VJ process handles: stdio, timeout, signal, and implementation remain deferred owners")
    return 0


if __name__ == "__main__":
    sys.exit(main())
