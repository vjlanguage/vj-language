#!/usr/bin/env python3
"""Check the bounded LT-020.1 CLI argument/help contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-cli-argument-help-contract-2026-07-30.md"
ENV = ROOT / "engine/vj/cpp/std/env.vj"
ARGS_STDLIB = ROOT / "engine/vj/cpp/std/args.vj"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-020.1",
        "VJLANG-LT-020.2",
        "VJLANG-LT-020.3",
        "std.args",
        "std.env",
        "std.process",
        "`args()` returns",
        "Index `0`",
        "Long options use `--name`",
        "Combined short clusters",
        "Unknown options fail closed",
        "`--` ends option scanning",
        "`-h` / `--help`",
        "stdout",
        "stderr",
        "returned parse-result",
        "CLI11",
        "Auto-exiting the process inside `args()`",
        "raw `args()` snapshot",
        "VJLANG-STDLIB-LAYER-002.1",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    if not ENV.is_file():
        errors.append("std.env missing (ownership boundary)")

    if not ARGS_STDLIB.is_file():
        errors.append("engine/vj/cpp/std/args.vj missing after 002.1")
    elif "export func args(" not in ARGS_STDLIB.read_text(encoding="utf-8"):
        errors.append("engine/vj/cpp/std/args.vj exists without args() export")

    if "Module ownership" not in text:
        errors.append("module ownership section missing")
    if "Help output" not in text:
        errors.append("help section missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ CLI args: argv snapshot and declarative parse rules recorded")
    print("VJ CLI args: help stdout / error stderr convention recorded")
    print("VJ CLI args: shell/CLI11/auto-exit alternatives rejected; args() shipped")
    return 0


if __name__ == "__main__":
    sys.exit(main())
