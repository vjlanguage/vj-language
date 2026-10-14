#!/usr/bin/env python3
"""Check the bounded LT-012.3 process timeout/signal/environment contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-process-timeout-signal-env-contract-2026-07-30.md"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-012.3",
        "timeoutMs == 0",
        "timeoutMs > 0",
        "Kill-on-timeout",
        "does not, by default, kill the child",
        "SIGTERM",
        "SIGKILL",
        "SIGINT",
        "unsupported",
        "copied snapshot",
        "std.env.set",
        "task-local",
        "invalidArgument",
        "process groups",
        "VJLANG-LT-012.4",
        "VJLANG-LT-012.5",
    )
    missing = [phrase for phrase in required if phrase not in text]
    if missing:
        for phrase in missing:
            print(f"ERROR: process timeout/signal/env contract is missing: {phrase}")
        return 1

    if text.count("| terminate |") < 1 or text.count("| kill |") < 1:
        print("ERROR: process signal mapping table is incomplete")
        return 1

    print("VJ process control: timeout, cancel-vs-kill, and signal mappings recorded")
    print("VJ process environment: inherit snapshot and explicit overlay rules recorded")
    print("VJ process control: shell rejection and implementation remain deferred")
    return 0


if __name__ == "__main__":
    sys.exit(main())
