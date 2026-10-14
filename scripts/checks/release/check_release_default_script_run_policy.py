#!/usr/bin/env python3
"""
Lock the default product script-run lane to the real release CLI owner.

This Stage 9 check keeps the default user-facing script execution path tied to:
- the canonical `src/main.cpp` release-line driver
- the checkout-built `./$VJ_ARTIFACT_ROOT/bin/vj run <program>.vj` lane
- the shipped `<release-identity>/bin/vj[.exe] run <program>.vj` lane

It prevents docs from drifting toward repo helpers, auxiliary tools, or legacy
benchmark harnesses when describing the default way users run VJ scripts.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_BUILD_LINES: tuple[str, ...] = (
    'pub const default_canonical_release_cli_driver = "src/main.cpp";',
    'const install_vj_release_step = b.step("install-vj-release",',
    'const vj_exe_name = if (target.result.os.tag == .windows) "vj.exe" else "vj";',
    '.dest_sub_path = b.fmt("{s}/bin/{s}", .{ sub, vj_exe_name }),',
    'run_example.addArg("run");',
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Default Product Script-Run Path",
    "Use `./$VJ_ARTIFACT_ROOT/bin/vj run <program>.vj` as the default repo-checkout script-run path when the user is building and iterating from this repository.",
    "Use `<release-identity>/bin/vj run <program>.vj` as the default public script-run path when the user is running a shipped unpacked release bundle without a repo checkout.",
    "Treat the shipped script-run contract as the same `src/main.cpp` release-line CLI owner that powers the version, hello-world, and basic-module-import smoke lanes; do not redefine the default script execution path around `make run`, repo-dev install helpers, auxiliary tools, or benchmark harnesses when making product claims.",
    "If a product-facing document needs one concrete shipped script-run example, use `vj run examples/tutorial/01HelloWorld.vj` first, because that is already the canonical shipped compile-and-run smoke lane for the released CLI.",
    "Run `make check-release-default-script-run` after editing this section, the release-line CLI ownership wording, the release bundle `bin/vj[.exe]` path, or product-facing default script-run claims so the default execution lane stays tied to the real build graph.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-default-script-run` after editing default script-run docs, release-line CLI ownership wording, the release bundle `bin/vj[.exe]` path, or product-facing default script-run claims.",
    "- Treat `docs/project/RELEASE.md#default-product-script-run-path` as the canonical owner for the default product script-run lane: repo-checkout users run `./$VJ_ARTIFACT_ROOT/bin/vj run <program>.vj`, shipped-bundle users run `<release-identity>/bin/vj[.exe] run <program>.vj`, and product claims must not silently swap that lane to `make run`, repo-dev install helpers, auxiliary tools, or benchmark harnesses.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    build_text = "\n".join(
        (repo_root / relative_path).read_text(encoding="utf-8", errors="ignore")
        for relative_path in (
            "build/context.zig",
            "build/runtime.zig",
            "build/examples_poc.zig",
        )
    )
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_BUILD_LINES:
        print(f"required_build={line}")
        if line not in build_text:
            failures.append(f"missing script-run build anchor: {line}")

    if "check-release-default-script-run:" not in makefile_text or "\t@python3 scripts/checks/release/check_release_default_script_run_policy.py" not in makefile_text:
        failures.append("missing Makefile target: check-release-default-script-run")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release script-run line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing script-run line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
