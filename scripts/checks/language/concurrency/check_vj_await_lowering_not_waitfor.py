#!/usr/bin/env python3
"""A1: language await must lower to promise.awaitValue, not task.waitFor."""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[4]
ANALYZER = ROOT / "src" / "semantic" / "semantic_analyzer.cpp"


def main() -> int:
    text = ANALYZER.read_text(encoding="utf-8")
    if "async_await_make_wait_for_call" in text:
        print("ERROR: waitFor await lowering helper still present", file=sys.stderr)
        return 1
    if "async_await_make_await_value_call" not in text:
        print("ERROR: awaitValue lowering helper missing", file=sys.stderr)
        return 1
    if not re.search(r'awaitValue",\s*10', text):
        print("ERROR: await desugar does not call promise.awaitValue", file=sys.stderr)
        return 1
    if re.search(r'waitFor",\s*7', text):
        print("ERROR: await desugar still references waitFor", file=sys.stderr)
        return 1
    print("PASS: await lowers to promise.awaitValue (not waitFor)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
