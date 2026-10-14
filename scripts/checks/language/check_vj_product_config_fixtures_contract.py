#!/usr/bin/env python3
"""Check the bounded LT-015.4 product configuration fixtures contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-product-config-fixtures-2026-07-30.md"
FIXTURE = ROOT / "tests/misc/testProductConfigFixtures.vj"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-015.4",
        "std.fs.readChecked",
        "std.json.parseValue",
        "std.env.get",
        "VJ_SERVER_CONFIG_PORT",
        "no `std.config` module",
        "extraFeature",
        "testProductConfigFixtures.vj",
        "Server",
        "Game",
        "Tool",
        "VJLANG-LT-015.5",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    if not FIXTURE.is_file():
        errors.append("missing testProductConfigFixtures.vj")
    else:
        fixture = FIXTURE.read_text(encoding="utf-8")
        for phrase in (
            "loadServerConfig",
            "loadGameConfig",
            "loadToolConfig",
            "VJ_SERVER_CONFIG_PORT",
            "missing required config field: workDir",
            "readChecked",
            "parseValue",
            "objectGetIntDefault",
        ):
            if phrase not in fixture:
                errors.append(f"fixture missing {phrase}")
        if 'from "std/config"' in fixture or 'from "std.config"' in fixture:
            errors.append("fixture must not import std.config")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ product config: server/game/tool composed ingress recorded")
    print("VJ product config: env override and required-field fail-closed recorded")
    print("VJ product config: std.config remains non-goal")
    return 0


if __name__ == "__main__":
    sys.exit(main())
