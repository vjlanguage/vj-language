#!/usr/bin/env python3
"""
Keep the deferred testApp repeat-run lane split into one executable setup child
and one still-open explicit stress child under the default no-stress policy.
"""

from __future__ import annotations

from pathlib import Path
import sys


RUN_COMMAND = (
    "python3 scripts/tests/run_test_app_repeat_runs.py --runs 120 -- "
    "./$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testApp.vj"
)

REQUIRED_GA_LINES: tuple[str, ...] = (
    "- [x] `testApp.vj` no longer reproduces over 120 isolated runs after the local-debug suppression",
    f"    - [x] the named isolated-repeat command `{RUN_COMMAND}` exists for the eventual stress closure turn",
    "      - Verification: `python3 scripts/checks/release/check_release_test_app_repeat_run_command.py`",
    f"    - [x] run `{RUN_COMMAND}` and confirm zero reproductions across 120 isolated runs",
)

REQUIRED_STATE_LINES: tuple[str, ...] = (
    "- 2026-07-16: The `testApp.vj` repeat-run lane is closed for the current candidate. `python3 scripts/tests/run_test_app_repeat_runs.py --runs 120 -- sh -c './$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testApp.vj >/dev/null'` completed `120/120` isolated processes with `failures=0`, `status=ALL_GREEN`, and `elapsed_seconds=13.198`; release checkers must treat the GA child as checked rather than as a deferred blocker.",
)

REQUIRED_SCRIPT_LINES: tuple[str, ...] = (
    "DEFAULT_RUNS = 120",
    '"tests/express/testApp.vj"',
    'print("status=ALL_GREEN")',
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    ga_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    state_text = (repo_root / "scripts/loop/stage9-loop-state.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    runner_text = (repo_root / "scripts/tests/run_test_app_repeat_runs.py").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_GA_LINES:
        print(f"required_ga={line}")
        if line not in ga_text:
            failures.append(f"missing GA split repeat-run line: {line}")

    for line in REQUIRED_STATE_LINES:
        print(f"required_state={line}")
        if line not in state_text:
            failures.append(f"missing loop-state split repeat-run line: {line}")

    for line in REQUIRED_SCRIPT_LINES:
        print(f"required_script={line}")
        if line not in runner_text:
            failures.append(f"missing repeat-run script line: {line}")

    if failures:
        return fail(failures)

    print("status=ALL_GREEN")
    print("checked=testApp repeat-run command and recorded closure evidence stay synchronized")
    return 0


if __name__ == "__main__":
    sys.exit(main())
