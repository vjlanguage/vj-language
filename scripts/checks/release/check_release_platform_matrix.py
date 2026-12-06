#!/usr/bin/env python3
"""
Lock the public GA platform matrix to the shipped release graph.

This Stage 9 check keeps the public support matrix honest by verifying that the
documented GA-supported `release-*` targets still match the real release
registrar under `build/release.zig` and the canonical release inventory/docs.
"""

from __future__ import annotations

from pathlib import Path
import re
import sys


EXPECTED_GA_ROWS: tuple[tuple[str, str, str], ...] = (
    ("Linux x86_64 glibc", "release-linux-x86_64", "x86_64-linux-gnu.2.35"),
    ("Linux ARM64 glibc", "release-linux-aarch64", "aarch64-linux-gnu.2.35"),
    ("Linux musl x86_64", "release-linux-musl-x86_64", "x86_64-linux-musl"),
    ("Linux musl ARM64", "release-linux-musl-aarch64", "aarch64-linux-musl"),
    ("macOS x86_64", "release-macos-x86_64", "x86_64-macos.10.15.0"),
    ("macOS ARM64", "release-macos-aarch64", "aarch64-macos.11.0.0"),
)

REQUIRED_DOC_LINES: tuple[str, ...] = (
    "## Supported GA Platform Matrix",
    "The GA release line supports the following platform matrix:",
    "This section is the canonical public support list for shipped `release-*` artifacts.",
    "This matrix defines the supported GA targets for the release line. Artifact naming and directory layout are tracked separately.",
    "Buildable targets that are not listed in the matrix above must be documented as non-matrix targets, not as GA-supported release artifacts.",
    "That includes ad-hoc `zig build -Dtarget=...` outputs, WebAssembly/WASI workflows, and other runtime or experimental targets that can be built in this repository but are not shipped through the GA `release-*` matrix.",
    "If a target is buildable but not in the matrix, docs may describe it as implementation coverage, experimental validation, or local buildability only; they must not present it as a shipped GA support promise until it is added to the matrix above.",
    "Run `make check-release-platform-matrix` after editing this section, `build.zig` release targets, or contributor-facing GA support claims so the public platform matrix stays locked to the shipped release graph.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-platform-matrix` after editing GA support-matrix docs, `build.zig` release targets, or public release-target claims.",
    "- Treat the `Supported GA Platform Matrix` in `docs/project/RELEASE.md` as the canonical public list of GA-supported `release-*` artifacts; if a shipped target is added, removed, or retargeted, update that matrix and rerun its checker in the same change.",
    "- If a target is buildable but not listed in the Supported GA Platform Matrix, document it as non-matrix implementation/runtime coverage only; do not present it as a shipped GA `release-*` artifact or support promise.",
)

REQUIRED_README_LINES: tuple[str, ...] = (
    "For shipped GA `release-*` artifacts, treat the [Supported GA Platform Matrix](docs/project/RELEASE.md#supported-ga-platform-matrix) in `docs/project/RELEASE.md` as the canonical public support list.",
    "Current implementation/platform docs may mention additional runtime or experimental targets, but shipped GA support claims must stay aligned to the canonical matrix above.",
    "Buildable non-matrix targets such as WebAssembly/WASI flows or ad-hoc `zig build -Dtarget=...` outputs count only as implementation/runtime coverage until they are promoted into the GA matrix.",
    "This WebAssembly/WASI lane is buildable repository coverage, not a shipped GA `release-*` platform promise unless it is later promoted into the Supported GA Platform Matrix.",
)

REQUIRED_FAQ_LINES: tuple[str, ...] = (
    "For shipped GA `release-*` artifacts, the canonical public support list lives in the [Supported GA Platform Matrix](../project/RELEASE.md#supported-ga-platform-matrix).",
    "Current implementation/platform coverage includes:",
    "Buildable non-matrix targets such as WebAssembly (browser/WASI) can still appear in docs as implementation/runtime coverage, but they are not GA-supported `release-*` artifacts unless they are promoted into the matrix above.",
)

REQUIRED_ENTERPRISE_LINES: tuple[str, ...] = (
    "For shipped GA `release-*` artifacts, the canonical public support list is the [Supported GA Platform Matrix](../project/RELEASE.md#supported-ga-platform-matrix).",
)

REQUIRED_BUILD_LINES: tuple[object, ...] = (
    "const cross_targets = [_]CrossTarget{",
    (
        'const release_all_step = b.step("release-all",',
        'const release_all_step = b.step(\n        "release-all",',
    ),
    (
        '"Build release binaries for all platforms");',
        '"Build release binaries for all declared supported targets");',
        '"Build release binaries for all declared supported targets",',
    ),
    (
        'const target_step = b.step("release-" ++ ct.name, "Build release for " ++ ct.name);',
        'const target_step = b.step(\n                "release-" ++ ct.name,\n                "Build supported release for " ++ ct.name,',
    ),
)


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
    readme = repo_root / "README.md"
    faq_doc = repo_root / "docs/guides/FAQ.md"
    enterprise_doc = repo_root / "docs/business/enterprise-readiness.md"

    build_text = "\n".join(path.read_text(encoding="utf-8", errors="ignore") for path in build_sources)
    makefile_text = makefile.read_text(encoding="utf-8", errors="ignore")
    release_doc_text = release_doc.read_text(encoding="utf-8", errors="ignore")
    contributing_text = contributing_doc.read_text(encoding="utf-8", errors="ignore")
    readme_text = readme.read_text(encoding="utf-8", errors="ignore")
    faq_text = faq_doc.read_text(encoding="utf-8", errors="ignore")
    enterprise_text = enterprise_doc.read_text(encoding="utf-8", errors="ignore")
    failures: list[str] = []

    for line in REQUIRED_BUILD_LINES:
        if isinstance(line, tuple):
            print("required_build=platform-matrix anchor (legacy/current)")
            if not any(option in build_text for option in line):
                failures.append("missing build.zig platform-matrix anchor (legacy/current)")
        else:
            print(f"required_build={line}")
            if line not in build_text:
                failures.append(f"missing build.zig platform-matrix anchor: {line}")

    required_make_line = "check-release-platform-matrix:"
    print(f"required_make={required_make_line}")
    if required_make_line not in makefile_text or "\t@python3 scripts/checks/release/check_release_platform_matrix.py" not in makefile_text:
        failures.append("missing Makefile target: check-release-platform-matrix")

    for line in REQUIRED_DOC_LINES:
        print(f"required_doc={line}")
        if line not in release_doc_text:
            failures.append(f"missing release doc platform-matrix line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing platform-matrix line: {line}")

    for line in REQUIRED_README_LINES:
        print(f"required_readme={line}")
        if line not in readme_text:
            failures.append(f"missing README platform-matrix line: {line}")

    for line in REQUIRED_FAQ_LINES:
        print(f"required_faq={line}")
        if line not in faq_text:
            failures.append(f"missing FAQ platform-matrix line: {line}")

    for line in REQUIRED_ENTERPRISE_LINES:
        print(f"required_enterprise={line}")
        if line not in enterprise_text:
            failures.append(f"missing enterprise-readiness platform-matrix line: {line}")

    for platform_name, release_target, triple in EXPECTED_GA_ROWS:
        row = f"| {platform_name} | `{release_target}` | `{triple}` |"
        print(f"required_matrix_row={row}")
        if row not in release_doc_text:
            failures.append(f"missing GA platform matrix row: {row}")

        inventory_row_fragment = f"| `{release_target}` |"
        print(f"required_inventory_fragment={inventory_row_fragment}")
        if inventory_row_fragment not in release_doc_text:
            failures.append(f"release inventory no longer documents {release_target}")

        cross_target_fragment = f'.{{ .name = "{release_target.removeprefix("release-")}", .triple = "{triple}",'
        print(f"required_cross_target={cross_target_fragment}")
        if cross_target_fragment not in build_text:
            failures.append(f"build.zig no longer defines cross-target row for {release_target} / {triple}")

    matrix_section_match = re.search(
        r"## Supported GA Platform Matrix\n(?P<body>.*?)\n## Release Target Inventory",
        release_doc_text,
        re.DOTALL,
    )
    if not matrix_section_match:
        failures.append("could not isolate Supported GA Platform Matrix section in docs/project/RELEASE.md")
    else:
        matrix_rows = re.findall(
            r"\| ([^|]+?) \| `([^`]+)` \| `([^`]+)` \|",
            matrix_section_match.group("body"),
        )
        filtered_rows = tuple(
            (platform_name.strip(), release_target.strip(), triple.strip())
            for platform_name, release_target, triple in matrix_rows
            if release_target.startswith("release-")
        )
        print(f"found_matrix_rows={len(filtered_rows)}")
        if filtered_rows != EXPECTED_GA_ROWS:
            failures.append(
                "GA platform matrix drifted from expected rows: "
                + ", ".join(f"{platform_name}:{release_target}:{triple}" for platform_name, release_target, triple in filtered_rows)
            )

    cross_targets_match = re.search(
        r"const cross_targets = \[_\]CrossTarget\{(?P<body>.*?)\n    \};",
        build_text,
        re.DOTALL,
    )
    if not cross_targets_match:
        failures.append("could not isolate cross_targets array in build.zig")
    else:
        found_cross_targets = tuple(
            re.findall(r'\.name = "([^"]+)", \.triple = "([^"]+)",', cross_targets_match.group("body"))
        )
        expected_cross_targets = tuple(
            (release_target.removeprefix("release-"), triple)
            for _, release_target, triple in EXPECTED_GA_ROWS
        )
        print(f"found_matching_cross_targets={len(found_cross_targets)}")
        if set(found_cross_targets) != set(expected_cross_targets):
            failures.append(
                "build.zig cross-target rows drifted from expected GA platform matrix: "
                + ", ".join(f"{name}:{triple}" for name, triple in found_cross_targets)
            )

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
