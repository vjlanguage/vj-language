#!/usr/bin/env python3
"""Check the bounded LT-020.2 CLI subcommand/env/config contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-cli-subcommand-env-config-contract-2026-07-30.md"
ARGS_HELP = ROOT / "docs/plan/vj-language-cli-argument-help-contract-2026-07-30.md"
SERIALIZATION = ROOT / "docs/plan/vj-language-serialization-config-boundary-2026-07-30.md"
ENV = ROOT / "engine/vj/cpp/std/env.vj"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-020.2",
        "VJLANG-LT-020.1",
        "VJLANG-LT-020.3",
        "VJLANG-LT-015.1",
        "Subcommands",
        "Precedence (configuration overlay)",
        "Built-in defaults",
        "Config file",
        "Environment overrides",
        "Argv / subcommand options",
        "auto-discovery of `config.json`",
        "std.config",
        "envsubst",
        "Undeclared environment variables",
        "unset** means",
        "Boolean flags from env",
        "std.fs.read",
        "std.json.parseValue",
        "Nested command trees deeper than one level",
        "Inventing `std.config`",
        "unknown subcommands as root positionals",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    if not ARGS_HELP.is_file():
        errors.append("020.1 argument/help contract missing")
    if not SERIALIZATION.is_file():
        errors.append("015.1 serialization/config boundary missing")
    if not ENV.is_file():
        errors.append("engine/vj/cpp/std/env.vj missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ CLI overlay: subcommand dispatch rules recorded")
    print("VJ CLI overlay: defaults < file < env < argv precedence recorded")
    print("VJ CLI overlay: std.config auto-load and envsubst rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())
