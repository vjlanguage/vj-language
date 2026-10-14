#!/usr/bin/env python3
"""
Lock the aggregate Stage 9 shipped-artifact smoke lane.

This focused checker turns the Stage 9 shipped-smoke acceptance umbrella into
one executable proof lane by requiring a single Makefile entrypoint plus the
release/contributing owner text that ties the concrete version, hello-world,
and basic-module-import smoke commands together.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Shipped Artifact Smoke Closure Lane",
    "At Stage 9, treat `each shipped artifact has a smoke test` as closed only when one focused proof lane keeps the concrete shipped `--version`, hello-world compile/run, and basic module import smoke commands green together for the release-line `vj[.exe]` artifacts.",
    "The aggregate shipped-artifact-smoke lane is `make check-release-shipped-artifact-smoke`.",
    "That aggregate lane must keep these focused checks green together before the Stage 9 acceptance lane may treat shipped artifact smoke coverage as closed:",
    "- `make check-release-smoke-version`",
    "- `make check-release-smoke-hello-world`",
    "- `make check-release-smoke-basic-module-import`",
    "Treat this section together with `Shipped Artifact Smoke Commands` as the canonical owner for the Stage 9 shipped-artifact smoke acceptance lane.",
    "Run `make check-release-shipped-artifact-smoke` after editing shipped release-smoke docs, the canonical smoke examples, the release output layout, or `install-vj-release` wrapper assumptions so the Stage 9 shipped-artifact smoke lane stays executable instead of depending on three separate child checks.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-shipped-artifact-smoke` after editing shipped release-smoke docs, the canonical smoke examples, the release output layout, or `install-vj-release` wrapper assumptions.",
    "- Treat `docs/project/RELEASE.md#shipped-artifact-smoke-closure-lane` as the canonical owner for the Stage 9 shipped-artifact smoke acceptance lane: keep the shipped `--version`, hello-world compile/run, and basic module import smoke commands green together before treating shipped artifact smoke coverage as closed.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Add smoke commands for each shipped artifact: version, hello-world compile/run, basic module import",
)

REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-shipped-artifact-smoke:",
    "\t@python3 scripts/checks/release/check_release_shipped_artifact_smoke_policy.py",
    "\t@$(MAKE) check-release-smoke-version",
    "\t@$(MAKE) check-release-smoke-hello-world",
    "\t@$(MAKE) check-release-smoke-basic-module-import",
)

REQUIRED_VALIDATION_LINES: tuple[str, ...] = (
    '"check-release-shipped-artifact-smoke"',
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    validation_text = (repo_root / "scripts/build/tooling/release_validate.sh").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release shipped-artifact-smoke line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing shipped-artifact-smoke line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 shipped-artifact-smoke line: {line}")

    for line in REQUIRED_MAKE_LINES:
        print(f"required_make={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile shipped-artifact-smoke line: {line}")

    for line in REQUIRED_VALIDATION_LINES:
        print(f"required_validation={line}")
        if line not in validation_text:
            failures.append(f"missing release_validate.sh shipped-artifact-smoke line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
