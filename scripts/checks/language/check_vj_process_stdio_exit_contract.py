#!/usr/bin/env python3
"""Check the bounded LT-012.2 process stdio and exit-status contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-process-stdio-exit-contract-2026-07-30.md"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-012.2",
        "VJLANG-LT-012.1",
        "inherit",
        "pipe",
        "null",
        "capture",
        "binary mode",
        "open with process -> live -> closing -> closed",
        "brokenPipe",
        "`kind`",
        "`code`",
        "`signal`",
        "`success`",
        "exited",
        "signaled",
        "tooLarge",
        "lastProcessError",
        "VJLANG-LT-012.3",
    )
    missing = [phrase for phrase in required if phrase not in text]
    if missing:
        for phrase in missing:
            print(f"ERROR: process stdio/exit contract is missing: {phrase}")
        return 1

    if text.count("| `") < 8:
        print("ERROR: process stdio/exit tables are incomplete")
        return 1

    print("VJ process stdio: inherit/pipe/null/capture modes and ownership recorded")
    print("VJ process exit status: portable kind/code/signal/success record recorded")
    print("VJ process stdio/exit: timeout, signal, shell rejection, and implementation deferred")
    return 0


if __name__ == "__main__":
    sys.exit(main())
