#!/usr/bin/env python3
"""
Lock per-target release-driver ownership to the canonical src/main.cpp pipeline.

This check exists for the Stage 9 release-matrix child item that requires every
shipped release target to prove it still builds the same vj executable through
the canonical src/main.cpp driver, without reviving legacy driver assumptions or
drifting onto auxiliary tool entrypoints.
"""

from __future__ import annotations

from pathlib import Path
import re
import sys


EXPECTED_RELEASE_ROWS: tuple[tuple[str, str, str], ...] = (
    ("release-linux-x86_64", "make release-linux", "src/main.cpp"),
    ("release-linux-aarch64", "make release-linux-arm", "src/main.cpp"),
    ("release-linux-musl-x86_64", "make release-linux-musl", "src/main.cpp"),
    ("release-linux-musl-aarch64", "make release-linux-musl-arm", "src/main.cpp"),
    ("release-macos-x86_64", "make release-macos", "src/main.cpp"),
    ("release-macos-aarch64", "make release-macos-arm", "src/main.cpp"),
)

REQUIRED_DOC_LINES: tuple[str, ...] = (
    "## Release Target Driver Ownership",
    "Every shipped `release-*` target resolves to the same `install-vj-release` pipeline and the same canonical `src/main.cpp` driver.",
    "Only the target triple and output subpath are allowed to differ across Linux and macOS GA release targets.",
    "Run `make check-release-target-drivers` after editing `build.zig`, `Makefile`, or release-driver docs so per-target driver ownership stays locked.",
)

FORBIDDEN_DRIVER_TOKENS: tuple[str, ...] = (
    '"src/main.c"',
    "tool_entrypoints.package_manager",
    "tool_entrypoints.standalone_compiler",
    "tool_entrypoints.project_builder",
    "tool_entrypoints.formatter",
    "tool_entrypoints.docgen",
    "tool_entrypoints.test_runner",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def extract_slice(text: str, start: str, end: str, label: str) -> str:
    start_idx = text.find(start)
    if start_idx == -1:
        raise ValueError(f"missing start marker for {label}: {start}")
    end_idx = text.find(end, start_idx)
    if end_idx == -1:
        raise ValueError(f"missing end marker for {label}: {end}")
    return text[start_idx:end_idx]


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    build_sources = (
        repo_root / "build/release.zig",
        repo_root / "build/runtime.zig",
        repo_root / "build/context.zig",
    )
    makefile = repo_root / "Makefile"
    release_doc = repo_root / "docs/project/RELEASE.md"

    build_text = "\n".join(path.read_text(encoding="utf-8", errors="ignore") for path in build_sources)
    makefile_text = makefile.read_text(encoding="utf-8", errors="ignore")
    release_doc_text = release_doc.read_text(encoding="utf-8", errors="ignore")
    failures: list[str] = []

    for required_line in REQUIRED_DOC_LINES:
        print(f"required_doc={required_line}")
        if required_line not in release_doc_text:
            failures.append(f"missing release driver doc line: {required_line}")

    canonical_driver_assignment = 'default_canonical_release_cli_driver = "src/main.cpp"'
    print(f"required_build={canonical_driver_assignment}")
    if canonical_driver_assignment not in build_text:
        failures.append("build.zig no longer defines canonical_release_cli_driver as src/main.cpp")

    try:
        main_exe_slice = extract_slice(
            build_text,
            'const exe = b.addExecutable(.{',
            'const product = host_link.finish(b, exe, host_tools, host_sanitizers);',
            "main executable",
        )
        release_wrapper_slice = (repo_root / "build/release.zig").read_text(
            encoding="utf-8", errors="ignore"
        )
    except ValueError as exc:
        return fail([str(exc)])

    canonical_driver_wirings = (
        'exe.addCSourceFile(.{ .file = b.path(canonical_release_cli_driver), .flags = cpp_flags });',
        'exe.root_module.addCSourceFile(.{ .file = b.path(canonical_release_cli_driver), .flags = cpp_flags });',
    )
    print(f"required_main_exe={canonical_driver_wirings}")
    if not any(wiring in main_exe_slice for wiring in canonical_driver_wirings):
        failures.append("main executable no longer wires canonical_release_cli_driver into the shipped vj build")

    for forbidden_token in FORBIDDEN_DRIVER_TOKENS:
        print(f"forbidden_main_exe={forbidden_token}")
        if forbidden_token in main_exe_slice:
            failures.append(f"main executable unexpectedly references stale/secondary driver token: {forbidden_token}")

    required_release_wrapper_tokens = (
        'release_cmd.addArg(b.fmt("-Drelease_subpath={s}", .{ct.name}));',
        'release_cmd.addArg("install-vj-release");',
        (
            'const target_step = b.step("release-" ++ ct.name, "Build release for " ++ ct.name);',
            'const target_step = b.step(\n                "release-" ++ ct.name,\n                "Build supported release for " ++ ct.name,',
            'const target_step = b.step(\n                "release-" ++ ct.name,\n                "Build supported release for " ++ ct.name,',
        ),
    )
    for token in required_release_wrapper_tokens:
        if isinstance(token, tuple):
            print("required_release_wrapper=target step (legacy/current)")
            if not any(option in release_wrapper_slice for option in token):
                failures.append("release wrapper block missing target step (legacy/current)")
        else:
            print(f"required_release_wrapper={token}")
            if token not in release_wrapper_slice:
                failures.append(f"release wrapper block missing token: {token}")

    for forbidden_token in FORBIDDEN_DRIVER_TOKENS:
        print(f"forbidden_release_wrapper={forbidden_token}")
        if forbidden_token in release_wrapper_slice:
            failures.append(f"release wrapper unexpectedly references stale/secondary driver token: {forbidden_token}")

    for release_target, make_wrapper, canonical_source in EXPECTED_RELEASE_ROWS:
        print(f"required_release_row={release_target}:{make_wrapper}:{canonical_source}")
        row_pattern = re.compile(
            r"\| `"
            + re.escape(release_target)
            + r"` \| `"
            + re.escape(make_wrapper)
            + r"` \| .*? \| .*? \| .*? \| `"
            + re.escape(canonical_source)
            + r"` \|"
        )
        if not row_pattern.search(release_doc_text):
            failures.append(
                f"release doc row missing or drifted for {release_target} -> {make_wrapper} -> {canonical_source}"
            )

    required_make_wrappers = (
        ("release-linux", "release-linux-x86_64"),
        ("release-linux-arm", "release-linux-aarch64"),
        ("release-linux-musl", "release-linux-musl-x86_64"),
        ("release-linux-musl-arm", "release-linux-musl-aarch64"),
        ("release-macos", "release-macos-x86_64"),
        ("release-macos-arm", "release-macos-aarch64"),
    )
    for wrapper, target in required_make_wrappers:
        print(f"required_make_wrapper={wrapper}->{target}")
        wrapper_pattern = re.compile(
            rf"^{re.escape(wrapper)}:\n(?:\t[^\n]*\n)*\t@(?:\$\(ZIG\)|zig) build {re.escape(target)}$|"
            rf"^{re.escape(wrapper)}:\n(?:\t[^\n]*\n)*\t@\$\(VJ_BUILD\) {re.escape(target)}$",
            re.MULTILINE,
        )
        if not wrapper_pattern.search(makefile_text):
            failures.append(f"Makefile wrapper drifted: {wrapper} -> {target}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
