#!/usr/bin/env python3
"""
Lock the default shipped-bundle deployment lane to the canonical release graph.

This Stage 9 check keeps the default deployment launch path tied to:
- the canonical `src/main.cpp` release-line driver
- the `install-vj-release` build/install graph in `build.zig`
- the shipped `<release-identity>/bin/vj[.exe]` bundle path

It prevents deployment-facing docs from drifting toward checkout binaries,
repo helpers, validation wrappers, package-manager shims, auxiliary tools, or
benchmark lanes when describing the supported shipped-bundle launch path.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_BUILD_LINES: tuple[str, ...] = (
    'pub const default_canonical_release_cli_driver = "src/main.cpp";',
    'const vj_exe_name = if (target.result.os.tag == .windows) "vj.exe" else "vj";',
    'const install_vj_release_step = b.step("install-vj-release",',
    '.dest_sub_path = b.fmt("{s}/bin/{s}", .{ sub, vj_exe_name }),',
    'release_cmd.addArg("install-vj-release");',
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Default Supported Deployment Path",
    "Use the shipped `<release-identity>/bin/vj` or `<release-identity>/bin/vj.exe` path as the default deployment launch path for every supported unpacked-bundle deployment.",
    "Treat this deployment lane as the same `install-vj-release`-owned `src/main.cpp` release graph in `build.zig`: deployment launch configs must point directly at that shipped bundle binary instead of drifting onto `./$VJ_ARTIFACT_ROOT/bin/vj`, `zig build run`, `make release-validate`, repo-dev install helpers, package-manager shims, auxiliary tools, or benchmark lanes.",
    "Keep the deployment contract focused on the shipped executable path itself: service units, container entrypoints, launch scripts, and deployment manifests may choose their own app/program argument, but the owned binary path must stay `<release-identity>/bin/vj[.exe]` until another public install mode is explicitly supported.",
    "Use `make release-validate` only as the maintainer proof lane for rebuilding and smoke-checking the current native release artifact; it is not a deployed runtime entrypoint and must not replace the shipped bundle launch path in product docs.",
    "If a deployment-facing document needs one concrete launch example, pin the service or container command to `<release-identity>/bin/vj[.exe] run <app-entry>.vj` first so the deployment lane stays tied to the same shipped bundle binary rather than a repo-local helper or build wrapper.",
    "Run `make check-release-default-deployment` after editing this section, `build.zig` release-wrapper ownership, the shipped bundle `bin/vj[.exe]` path, or deployment-facing default launch claims so the deployment lane stays tied to the real shipped release graph.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-default-deployment` after editing default deployment docs, `build.zig` release-wrapper ownership, the shipped bundle `bin/vj[.exe]` path, or deployment-facing default launch claims.",
    "- Treat `docs/project/RELEASE.md#default-supported-deployment-path` as the canonical owner for the default deployment lane: supported shipped-bundle launches point service units, container entrypoints, launch scripts, and deployment manifests directly at `<release-identity>/bin/vj[.exe]`, and product claims must not silently swap that lane to `./$VJ_ARTIFACT_ROOT/bin/vj`, `zig build run`, `make release-validate`, repo-dev install helpers, package-manager shims, auxiliary tools, or benchmark lanes.",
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
            "build/release.zig",
        )
    )
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_BUILD_LINES:
        print(f"required_build={line}")
        if line not in build_text:
            failures.append(f"missing deployment build anchor: {line}")

    if "check-release-default-deployment:" not in makefile_text or "\t@python3 scripts/checks/release/check_release_default_deployment_policy.py" not in makefile_text:
        failures.append("missing Makefile target: check-release-default-deployment")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release deployment line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing deployment line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
