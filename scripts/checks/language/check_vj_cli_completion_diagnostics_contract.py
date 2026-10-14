#!/usr/bin/env python3
"""Check the bounded LT-020.4 CLI completion/diagnostics contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-cli-completion-diagnostics-contract-2026-07-30.md"
EXIT_CODE = ROOT / "docs/plan/vj-language-cli-exit-code-contract-2026-07-30.md"
ARGS_HELP = ROOT / "docs/plan/vj-language-cli-argument-help-contract-2026-07-30.md"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-020.4",
        "VJLANG-LT-020.1",
        "VJLANG-LT-020.3",
        "VJLANG-LT-020.5",
        "stderr",
        "stdout",
        "<program>: <kind>: <message>",
        "usageError",
        "configError",
        "[REDACTED]",
        "Machine-readable completion data",
        "Bash completion script emitter",
        "Zsh completion script emitter",
        "Fish / PowerShell",
        "the **same** declarative parser",
        "--generate-completion",
        "Printing usage errors only to stdout",
        "Hand-written completion scripts",
        "Claiming Fish/PowerShell completion as shipped",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    if not EXIT_CODE.is_file():
        errors.append("020.3 exit-code contract missing")
    if not ARGS_HELP.is_file():
        errors.append("020.1 argument/help contract missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ CLI diagnostics: stderr kind/message shape recorded")
    print("VJ CLI completion: bash/zsh emitters and data API recorded")
    print("VJ CLI completion: Fish/TUI and hand-maintained scripts rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())
