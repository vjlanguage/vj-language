#!/usr/bin/env python3
"""Check the bounded LT-012.4 process shell-string rejection contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-process-shell-rejection-contract-2026-07-30.md"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-012.4",
        "must not default to shell-string execution",
        "system(commandString)",
        "popen(commandString",
        "cmd.exe /c",
        "PowerShell",
        "spawn(program, args)",
        "run(program, args)",
        "fail closed",
        "shellRejected",
        "Space splitting",
        "VJLANG-LT-012.5",
    )
    missing = [phrase for phrase in required if phrase not in text]
    if missing:
        for phrase in missing:
            print(f"ERROR: process shell-rejection contract is missing: {phrase}")
        return 1

    print("VJ process shell rejection: no system/popen/shell-default spawn path")
    print("VJ process shell rejection: argv-only spawn/run shapes required")
    print("VJ process shell rejection: implementation evidence remains LT-012.5")
    return 0


if __name__ == "__main__":
    sys.exit(main())
