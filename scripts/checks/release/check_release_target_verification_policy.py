#!/usr/bin/env python3
"""
Lock release-target verification ownership to the real build graph.

This Stage 9 check separates:
- native-host-verified targets
- same-SDK-family cross-built targets that are still not native-host proof
- cross-targets that require external SDK/toolchains on the current host

The policy is derived from the real `build/release.zig` release wrapper plus
the current maintainer host, so the release docs cannot drift into hand-wavy
platform claims.
"""

from __future__ import annotations

from pathlib import Path
import platform
import re
import sys


EXPECTED_CROSS_TARGETS: tuple[tuple[str, str, str, str], ...] = (
    ("linux-x86_64", "x86_64-linux-gnu", "linux", "x86_64"),
    ("linux-aarch64", "aarch64-linux-gnu", "linux", "aarch64"),
    ("macos-x86_64", "x86_64-macos.10.15.0", "macos", "x86_64"),
    ("macos-aarch64", "aarch64-macos.11.0.0", "macos", "aarch64"),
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
        raise ValueError(f"unsupported host OS for release verification policy: {value}")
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
        raise ValueError(f"unsupported host arch for release verification policy: {value}")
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
        return "native-host-verified"
    if host_os == "macos" and target_os == "macos":
        return "cross-built on host SDK family"
    return "cross-target requiring external SDK/toolchains"


def format_release_list(values: list[str]) -> str:
    return ", ".join(f"`release-{value}`" for value in values)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    build_sources = (
        repo_root / "build.zig",
        repo_root / "build/release.zig",
    )
    makefile = repo_root / "Makefile"
    release_doc = repo_root / "docs/project/RELEASE.md"
    contributing_doc = repo_root / "docs/CONTRIBUTING.md"

    build_text = "\n".join(path.read_text(encoding="utf-8", errors="ignore") for path in build_sources)
    makefile_text = makefile.read_text(encoding="utf-8", errors="ignore")
    release_doc_text = release_doc.read_text(encoding="utf-8", errors="ignore")
    contributing_text = contributing_doc.read_text(encoding="utf-8", errors="ignore")
    failures: list[str] = []

    host_os = normalize_host_os(platform.system())
    host_arch = normalize_host_arch(platform.machine())
    host_label = host_display_name(host_os, host_arch)

    native_targets: list[str] = []
    same_sdk_targets: list[str] = []
    external_targets: list[str] = []
    for name, triple, target_os, target_arch in EXPECTED_CROSS_TARGETS:
        classification = classify_target(host_os, host_arch, target_os, target_arch)
        print(f"target_classification=release-{name}:{classification}:{triple}")
        if classification == "native-host-verified":
            native_targets.append(name)
        elif classification == "cross-built on host SDK family":
            same_sdk_targets.append(name)
        else:
            external_targets.append(name)

    required_build_lines = (
        "const cross_targets = [_]CrossTarget{",
        (
            "const host_matches = target.result.cpu.arch == ct.arch and target.result.os.tag == ct.os;",
            "const host_matches = context.base.target.result.cpu.arch == ct.arch and",
        ),
        'release_cmd.addArg(b.fmt("-Drelease_subpath={s}", .{ct.name}));',
        "if (!host_matches or ct.os == .macos) {",
        'release_cmd.addArg(b.fmt("-Dtarget={s}", .{ct.triple}));',
    )
    for line in required_build_lines:
        print(f"required_build={line}")
        if isinstance(line, tuple):
            found = any(option in build_text for option in line)
        else:
            found = line in build_text
        if not found:
            failures.append(f"missing build.zig verification anchor: {line}")

    if re.search(r"const host_matches = .*?ct\.name", build_text):
        failures.append("host_matches calculation unexpectedly drifted to name-based matching")

    required_make_line = "check-release-target-verification:"
    print(f"required_make={required_make_line}")
    if required_make_line not in makefile_text or "\t@python3 scripts/checks/release/check_release_target_verification_policy.py" not in makefile_text:
        failures.append("missing Makefile target: check-release-target-verification")

    required_contributing_lines = (
        "- Run `make check-release-target-verification` after editing release verification docs, host-classification rules, or `build.zig` release-wrapper logic.",
        "- Treat native-host verification as only the target whose OS/arch matches the current maintainer host. Same-SDK-family cross-builds and external-toolchain cross-builds are useful packaging evidence, but they are not native-host proof.",
    )
    for line in required_contributing_lines:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing release verification policy line: {line}")

    required_doc_lines = (
        "## Release Verification Ownership",
        "Native-host-verified means the maintainer host OS/arch already matches the release target OS/arch. macOS wrappers still add their versioned `-Dtarget=<triple>` so native archives retain the declared deployment target.",
        "Cross-built on the host SDK family means the maintainer host OS family matches but the CPU arch differs, so the artifact is still not native-host verification evidence even if it can reuse the same SDK family.",
        "Cross-target requiring external SDK/toolchains means the maintainer host OS family differs from the release target OS family, so the wrapper adds `-Dtarget=<triple>` and the artifact stays cross-built evidence until a matching host or target SDK/toolchain validates it.",
        f"Current validation host: `{host_label}`.",
        "Run `make check-release-target-verification` after editing this section, the host-classification policy, or `build.zig` release-wrapper logic so native-vs-cross validation evidence stays explicit.",
        "| Verification class | Rule | Release targets on current validation host |",
        f"| Native-host-verified | Host `os/arch` matches target `os/arch`; macOS wrapper pins the declared deployment target with `-Dtarget=<triple>` | {format_release_list(native_targets)} |",
        f"| Cross-built on host SDK family | Host `os` matches target `os` but `arch` differs; artifact is packaging evidence only and still needs a matching native host for runtime proof | {format_release_list(same_sdk_targets)} |",
        f"| Cross-target requiring external SDK/toolchains | Host `os` differs from target `os`; wrapper adds `-Dtarget=<triple>` and the artifact needs target-specific SDK/toolchain-backed validation | {format_release_list(external_targets)} |",
    )
    for line in required_doc_lines:
        print(f"required_doc={line}")
        if line not in release_doc_text:
            failures.append(f"missing release verification doc line: {line}")

    build_target_rows = re.findall(r'\.name = "([^"]+)", \.triple = "([^"]+)", \.arch = \.([^,]+), \.os = \.([^ }\n]+)', build_text)
    if build_target_rows:
        normalized = tuple((name, triple, os_name, arch) for name, triple, arch, os_name in build_target_rows)
        expected = tuple((name, triple, os_name, arch) for name, triple, os_name, arch in EXPECTED_CROSS_TARGETS)
        print(f"found_cross_targets={len(normalized)}")
        if normalized != expected:
            failures.append(
                "cross target classification rows drifted from expected release verification policy: "
                + ", ".join(f"{name}:{triple}:{os_name}:{arch}" for name, triple, os_name, arch in normalized)
            )
    else:
        failures.append("could not parse cross target rows from build.zig")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
