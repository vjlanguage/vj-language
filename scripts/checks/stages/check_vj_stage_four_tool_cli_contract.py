#!/usr/bin/env python3
"""VJLANG-LT-035.1/035.2: Stage Four tool CLI contract checker."""

from __future__ import annotations

from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
DOC = ROOT / "docs/plan/vj-language-stage-four-tool-cli-contract-2026-07-30.md"

REQUIRED = (
    "scan",
    "check",
    "--help",
    "--config",
    "EXIT_OK",
    "EXIT_GENERAL",
    "EXIT_USAGE",
    "EXIT_CONFIG",
    "EXIT_IO",
    "EXIT_TIMEOUT",
    "permissionDenied",
    "testStageFourToolCli.vj",
    "check-vj-stage-four-tool-cli",
)


def main() -> int:
    text = DOC.read_text(encoding="utf-8")
    missing = [item for item in REQUIRED if item not in text]
    if missing:
        print("FAIL: missing Stage Four tool CLI contract:", ", ".join(missing))
        return 1
    print("PASS: Stage Four tool CLI contract locked")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
