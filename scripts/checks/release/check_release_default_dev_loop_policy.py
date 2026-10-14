#!/usr/bin/env python3
"""
Lock the default contributor dev loop to the real checkout build/run owner.

This Stage 9 check keeps the contributor iteration lane tied to:
- the canonical `src/main.cpp` CLI owner
- the `build.zig` `run` step that rebuilds and executes that CLI
- the explicit `zig build run -- run <program>.vj` checkout workflow

It prevents docs from drifting toward wrappers, helpers, release validation,
benchmark lanes, or already-built script-run shortcuts when describing the
default rebuild-and-run loop for contributors working from a checkout.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_BUILD_LINES: tuple[str, ...] = (
    'const run_step = b.step("run",',
    "const run_cmd = b.addRunArtifact(exe);",
    "run_cmd.step.dependOn(b.getInstallStep());",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Default Contributor Dev Loop Path",
    "Use `zig build run -- run <program>.vj` as the default contributor dev-loop path when iterating from a source checkout and expecting checkout edits to rebuild into the next run.",
    "Treat this dev loop as the same `src/main.cpp`-backed `run` step in `build.zig`: it must rebuild and then execute the canonical `vj` CLI instead of drifting onto `make run`, repo-dev install helpers, `make release-validate`, auxiliary tools, or benchmark runners when describing the default contributor iteration lane.",
    "Use the script-run lane above only when the checkout-built binary is already current and no rebuild is part of the claim; do not collapse the contributor dev loop and the already-built script-run lane into one undocumented shortcut.",
    "If a contributor-facing document needs one concrete dev-loop example, use `zig build run -- run examples/tutorial/01HelloWorld.vj` first so the rebuild-plus-run lane stays tied to the same canonical hello-world proof shape.",
    "Run `make check-release-default-dev-loop` after editing this section, the `build.zig` run-step ownership, or contributor-facing default dev-loop claims so the checkout iteration lane stays tied to the real canonical driver.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-default-dev-loop` after editing default contributor dev-loop docs, the `build.zig` `run` step, or contributor-facing checkout iteration claims.",
    "- Treat `docs/project/RELEASE.md#default-contributor-dev-loop-path` as the canonical owner for the default contributor dev loop: use `zig build run -- run <program>.vj` when checkout edits should rebuild into the next run, and do not silently swap that lane to `make run`, repo-dev install helpers, `make release-validate`, auxiliary tools, benchmark runners, or the already-built script-run shortcut.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    build_text = (repo_root / "build.zig").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_BUILD_LINES:
        print(f"required_build={line}")
        if line not in build_text:
            failures.append(f"missing dev-loop build anchor: {line}")

    if "check-release-default-dev-loop:" not in makefile_text or "\t@python3 scripts/checks/release/check_release_default_dev_loop_policy.py" not in makefile_text:
        failures.append("missing Makefile target: check-release-default-dev-loop")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release dev-loop line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing dev-loop line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
