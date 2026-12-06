#!/usr/bin/env python3
"""
Lock release support-tier terminology to the real release graph.

This Stage 9 check governs the meaning of:
- first-class
- best-effort
- unsupported

for maintainer-host plus release-target proof combinations. It does not change
the public GA matrix by itself; it makes the support-tier wording explicit and
executable so later host/target classification work has one canonical contract.
"""

from __future__ import annotations

from pathlib import Path
import platform
import sys


EXPECTED_CROSS_TARGETS: tuple[tuple[str, str, str, str], ...] = (
    ("linux-x86_64", "x86_64-linux-gnu", "linux", "x86_64"),
    ("linux-aarch64", "aarch64-linux-gnu", "linux", "aarch64"),
    ("linux-musl-x86_64", "x86_64-linux-musl", "linux", "x86_64"),
    ("linux-musl-aarch64", "aarch64-linux-musl", "linux", "aarch64"),
    ("macos-x86_64", "x86_64-macos-none", "macos", "x86_64"),
    ("macos-aarch64", "aarch64-macos-none", "macos", "aarch64"),
)

REQUIRED_BUILD_LINES: tuple[object, ...] = (
    "const cross_targets = [_]CrossTarget{",
    (
        'const target_step = b.step("release-" ++ ct.name, "Build release for " ++ ct.name);',
        'const target_step = b.step(\n                "release-" ++ ct.name,\n                "Build supported release for " ++ ct.name,',
    ),
    'release_cmd.addArg("install-vj-release");',
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Release Combination Support Tiers",
    "These tiers classify a maintainer host plus release-target proof combination; they do not replace or rewrite the public GA platform matrix.",
    "- `first-class`: the release target is in the Supported GA Platform Matrix, the maintainer host matches the target `os/arch`, and the same host can carry packaging, smoke, and runtime proof for that artifact.",
    "- `best-effort`: the release target is still in the Supported GA Platform Matrix, but the current maintainer host can only cross-build it on the same SDK family, so the artifact is packaging evidence only until a matching native host validates runtime behavior.",
    "- `unsupported`: the maintainer host/target combination is outside the GA matrix or depends on a different OS-family SDK/toolchain path that the current host cannot validate directly, so it must not be presented as first-class release proof on that host.",
    "A target can therefore stay GA-supported in the public matrix while still being only `best-effort` or `unsupported` on a specific maintainer host until matching native-host evidence exists.",
    "### Promotion Rule For First-Class Evidence",
    "A `best-effort` or `unsupported` host/target combination may only move into `first-class` evidence when all of the following are true on the same matching native host for that target:",
    "- the release target is already listed in the `Supported GA Platform Matrix`",
    "- the validating maintainer host matches the target `os/arch`",
    "- that same host completes the release packaging path for the artifact",
    "- that same host records the shipped smoke proof for the artifact: version, hello-world compile/run, and basic module import",
    "- that same host records runtime proof for the artifact without relying on cross-family SDK/toolchain substitution",
    "- `Current Validation-Host Support Tier Classification` is updated in the same change so the host-specific tier table reflects the newly promoted proof status",
    "Cross-build success by itself does not promote a combination into `first-class` evidence.",
    "Public GA support claims also do not promote a combination by themselves; the promotion happens only after the matching native-host proof bundle exists and the host-specific classification table is updated to reflect it.",
    "Run `make check-release-support-tiers` after editing this section, release-wrapper assumptions, or host/target support-tier wording so these terms keep one executable meaning.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-support-tiers` after editing release support-tier docs, host/target proof wording, or release-wrapper assumptions.",
    "- Treat `first-class`, `best-effort`, and `unsupported` as maintainer host plus release-target proof tiers, not as alternate public GA matrices.",
    "- A GA-matrix target may still be only `best-effort` or `unsupported` on the current maintainer host until matching native-host evidence exists.",
    "- Treat `Current Validation-Host Support Tier Classification` in `docs/project/RELEASE.md` as the canonical per-host table for the maintainer machine that is currently running the release lane.",
    "- Promote a `best-effort` or `unsupported` combination to `first-class` only after the same matching native host records packaging, shipped smoke proof (`--version`, hello-world compile/run, and basic module import), and runtime proof for that exact `release-*` artifact.",
    "- Do not treat cross-build success, same-SDK-family packaging, or public GA wording by itself as enough to promote a combination into `first-class`; the host-specific classification table must be updated in the same change as the native-host proof bundle.",
)


def normalize_host_os(value: str) -> str:
    lowered = value.strip().lower()
    mapping = {
        "darwin": "macos",
        "macos": "macos",
        "linux": "linux",
        "windows": "windows",
    }
    if lowered not in mapping:
        raise ValueError(f"unsupported host OS for release support-tier policy: {value}")
    return mapping[lowered]


def normalize_host_arch(value: str) -> str:
    lowered = value.strip().lower()
    mapping = {
        "arm64": "aarch64",
        "aarch64": "aarch64",
        "x86_64": "x86_64",
        "amd64": "x86_64",
    }
    if lowered not in mapping:
        raise ValueError(f"unsupported host arch for release support-tier policy: {value}")
    return mapping[lowered]


def host_display_name(host_os: str, host_arch: str) -> str:
    os_display = {
        "macos": "Darwin",
        "linux": "Linux",
        "windows": "Windows",
    }[host_os]
    arch_display = {
        "aarch64": "arm64",
        "x86_64": "x86_64",
    }[host_arch]
    return f"{os_display} {arch_display}"


def classify_target(host_os: str, host_arch: str, target_os: str, target_arch: str) -> str:
    if host_os == target_os and host_arch == target_arch:
        return "first-class"
    if host_os == target_os:
        return "best-effort"
    return "unsupported"


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    build_sources = (
        repo_root / "build/release.zig",
    )
    makefile = repo_root / "Makefile"
    release_doc = repo_root / "docs/project/RELEASE.md"
    contributing_doc = repo_root / "docs/CONTRIBUTING.md"

    host_os = normalize_host_os(platform.system())
    host_arch = normalize_host_arch(platform.machine())
    host_label = host_display_name(host_os, host_arch)

    build_text = "\n".join(path.read_text(encoding="utf-8", errors="ignore") for path in build_sources)
    makefile_text = makefile.read_text(encoding="utf-8", errors="ignore")
    release_text = release_doc.read_text(encoding="utf-8", errors="ignore")
    contributing_text = contributing_doc.read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []
    expected_rows: list[str] = []

    for name, triple, target_os, target_arch in EXPECTED_CROSS_TARGETS:
        classification = classify_target(host_os, host_arch, target_os, target_arch)
        row = (
            f"| `release-{name}` | `{classification}` | "
            f"`{host_label}` {'matches' if classification == 'first-class' else 'has'}"
        )
        if classification == "first-class":
            row += " the target `os/arch`, so the same host can carry packaging, smoke, and runtime proof. |"
        elif classification == "best-effort":
            row += " the target OS family but not the target arch, so the current host can only cross-build packaging evidence on the same SDK family. |"
        else:
            row += " a different target OS family, so this host cannot validate first-class runtime proof without target-specific host/toolchain evidence. |"
        expected_rows.append(row)
        print(f"target_classification=release-{name}:{classification}:{triple}")

    for line in REQUIRED_BUILD_LINES:
        if isinstance(line, tuple):
            print("required_build=target step (legacy/current)")
            if not any(option in build_text for option in line):
                failures.append("missing build.zig support-tier anchor (legacy/current)")
        else:
            print(f"required_build={line}")
            if line not in build_text:
                failures.append(f"missing build.zig support-tier anchor: {line}")

    required_make_line = "check-release-support-tiers:"
    print(f"required_make={required_make_line}")
    if required_make_line not in makefile_text or "\t@python3 scripts/checks/release/check_release_support_tier_policy.py" not in makefile_text:
        failures.append("missing Makefile target: check-release-support-tiers")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release support-tier line: {line}")

    required_classification_lines = (
        "## Current Validation-Host Support Tier Classification",
        f"Current validation host: `{host_label}`.",
        "This table applies the support-tier definitions above to every currently shipped `release-*` target on the current maintainer host. The GA matrix stays unchanged; this is the host-specific proof classification for the maintainer machine that is running the release lane today.",
        "| Release target | Current validation-host tier | Why |",
        *expected_rows,
        "Run `make check-release-support-tiers` after editing this table, the support-tier definitions above, or the release-wrapper assumptions so the current host classification stays tied to the real release graph.",
    )
    for line in required_classification_lines:
        print(f"required_classification={line}")
        if line not in release_text:
            failures.append(f"missing release support-tier classification line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing support-tier line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
