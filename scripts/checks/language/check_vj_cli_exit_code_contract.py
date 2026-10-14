#!/usr/bin/env python3
"""Check the bounded LT-020.3 CLI exit-code contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-cli-exit-code-contract-2026-07-30.md"
ARGS_HELP = ROOT / "docs/plan/vj-language-cli-argument-help-contract-2026-07-30.md"
OVERLAY = ROOT / "docs/plan/vj-language-cli-subcommand-env-config-contract-2026-07-30.md"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-020.3",
        "VJLANG-LT-020.1",
        "VJLANG-LT-020.2",
        "std.process.exit",
        "0..255",
        "modulo 256",
        "success",
        "generalFailure",
        "usageError",
        "configError",
        "ioError",
        "timeoutFailure",
        "Help printed successfully",
        "Unknown flag",
        "Required config file missing",
        "Uncaught exception",
        "Exiting `1` for `--help` success",
        "Auto-propagating child exit codes",
        "Placing current-process exit on `std.args`",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    if not ARGS_HELP.is_file():
        errors.append("020.1 argument/help contract missing")
    if not OVERLAY.is_file():
        errors.append("020.2 subcommand/env/config contract missing")

    if "| `0` |" not in text or "| `2` |" not in text or "| `5` |" not in text:
        errors.append("stable exit code table incomplete")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ CLI exit: 0-5 product vocabulary recorded")
    print("VJ CLI exit: usage/config/io/timeout mapping recorded")
    print("VJ CLI exit: help-as-failure and auto child-code rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())
