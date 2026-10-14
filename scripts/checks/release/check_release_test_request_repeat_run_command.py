#!/usr/bin/env python3
"""
Keep the deferred testRequest repeat-run lane split into one executable setup
child and one still-open explicit stress child under the default no-stress policy.
"""

from __future__ import annotations

from pathlib import Path
import sys


RUN_COMMAND = (
    "python3 scripts/tests/run_test_request_repeat_runs.py --runs 100 -- "
    "./$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRequest.vj"
)

REQUIRED_GA_LINES: tuple[str, ...] = (
    "- [ ] `testRequest.vj` smoke form now survives `100` repeated runs in one recent loop",
    "    - Current turn note (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `tests/express/testRequest.vj` and ruled out because the focused request smoke regression already stays green on the current source/build path; the remaining blocker on this GA child is no longer another compiler/runtime defect but the missing named repeat-run closure path under the default no-stress policy.",
    f"    - [x] the named isolated-repeat command `{RUN_COMMAND}` exists for the eventual stress closure turn",
    "      - Verification: `python3 scripts/checks/release/check_release_test_request_repeat_run_command.py`",
    f"    - [ ] run `{RUN_COMMAND}` on an explicitly authorized stress turn and confirm zero reproductions across 100 isolated runs",
)

REQUIRED_STATE_LINES: tuple[str, ...] = (
    "2. `docs/stages/stage9-ga-launch-gate.md` - active (the earliest unresolved GA child `run python3 scripts/tests/run_test_request_repeat_runs.py --runs 100 -- ./$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRequest.vj and confirm zero reproductions across 100 isolated runs` remains open, but it is a no-stress stall on this turn because the current user authorization did not include this repeat-run command)",
    f"- Current active item: run `{RUN_COMMAND}` on an explicitly authorized stress turn and confirm zero reproductions across 100 isolated runs",
    "- 2026-07-03: Doc path `docs/stages/stage9-ga-launch-gate.md`; parent umbrella item `release gate still has unresolved quick/stress instability clusters even after retry masking was removed`; current smallest checkbox `the named isolated-repeat command python3 scripts/tests/run_test_request_repeat_runs.py --runs 100 -- ./$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRequest.vj exists for the eventual stress closure turn`; verification command `python3 scripts/checks/release/check_release_test_request_repeat_run_command.py`;",
)

REQUIRED_SCRIPT_LINES: tuple[str, ...] = (
    "DEFAULT_RUNS = 100",
    '"tests/express/testRequest.vj"',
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
    runner_text = (repo_root / "scripts/tests/run_test_request_repeat_runs.py").read_text(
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
    print("checked=testRequest repeat-run lane is split into a named setup child and an explicit future stress child")
    return 0


if __name__ == "__main__":
    sys.exit(main())
