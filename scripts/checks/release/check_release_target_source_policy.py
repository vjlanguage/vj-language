#!/usr/bin/env python3
"""
Audit release-line build targets for accidental use of stale or secondary sources.

This check keeps the shipped `vj` / `release-*` lane tied to the canonical
`src/main.cpp` driver instead of silently drifting onto deleted legacy mains,
auxiliary tool entrypoints, or opt-in install paths.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_CONTRIBUTING_NOTES: tuple[str, ...] = (
    "Release target ownership audit:",
    "- Run `make check-release-target-sources` after editing `build.zig`, release wrappers, or release-driver docs.",
    "- Treat `install-vj-release` and every `release-*` wrapper as the shipped release-line path for `vj` only; they must not install `vjpm`, `vjc`, `vjbuild`, `vjfmt`, `vjdoc`, the test runner, or revive deleted `src/main.c` ownership.",
    "- When auditing release targets, check the `VJ Language C++ source-layer root cause` build graph first: the canonical `vj` executable must stay wired to `src/main.cpp`, while auxiliary tool mains remain opt-in `-Dinstall_aux_tools=true` entrypoints outside the release line.",
)

REQUIRED_BUILD_SNIPPETS: tuple[object, ...] = (
    'pub const default_canonical_release_cli_driver = "src/main.cpp";',
    ('b.option(bool, "install_aux_tools",', 'install_aux_tools: bool,'),
    'const release_subpath = b.option(\n        []const u8,\n        "release_subpath",',
    'const install_vj_release_step = b.step("install-vj-release",',
    'const release_all_step = b.step(\n        "release-all",',
    'release_cmd.addArg(b.fmt("-Drelease_subpath={s}", .{ct.name}));',
    'release_cmd.addArg("install-vj-release");',
    'if (options.install_on_default and',
    '(context.base.install_aux_tools or context.base.release_subpath != null))',
)

FORBIDDEN_MAIN_EXE_SNIPPETS: tuple[str, ...] = (
    "tool_entrypoints.package_manager",
    "tool_entrypoints.standalone_compiler",
    "tool_entrypoints.project_builder",
    "tool_entrypoints.formatter",
    "tool_entrypoints.docgen",
    "tool_entrypoints.test_runner",
    '"src/main.c"',
)

FORBIDDEN_RELEASE_WRAPPER_SNIPPETS: tuple[str, ...] = (
    "install_aux_tools",
    "tool_entrypoints.",
    '"src/main.c"',
)


def require_slice(text: str, start: str, end: str, label: str) -> str:
    start_idx = text.find(start)
    if start_idx == -1:
        raise ValueError(f"missing start marker for {label}: {start}")
    end_idx = text.find(end, start_idx)
    if end_idx == -1:
        raise ValueError(f"missing end marker for {label}: {end}")
    return text[start_idx:end_idx]


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    contributing = repo_root / "docs/CONTRIBUTING.md"
    if not contributing.is_file():
        print("status=FAILED")
        print("missing file: docs/CONTRIBUTING.md")
        return 1
    build_sources = (
        repo_root / "build/context.zig",
        repo_root / "build/options.zig",
        repo_root / "build/runtime.zig",
        repo_root / "build/release.zig",
        repo_root / "build/tests/semantic.zig",
        repo_root / "build/tools.zig",
    )
    if any(not path.is_file() for path in build_sources):
        print("status=FAILED")
        print("missing one or more module source files")
        return 1

    contributing_text = contributing.read_text(encoding="utf-8", errors="ignore")
    build_text = "\n".join(path.read_text(encoding="utf-8", errors="ignore") for path in build_sources)
    missing: list[str] = []

    print("required_contributing_notes=%d" % len(REQUIRED_CONTRIBUTING_NOTES))
    for note in REQUIRED_CONTRIBUTING_NOTES:
        print(f"required_note={note}")
        if note not in contributing_text:
            missing.append(f"missing contributing note: {note}")

    print("required_build_snippets=%d" % len(REQUIRED_BUILD_SNIPPETS))
    for snippet in REQUIRED_BUILD_SNIPPETS:
        if isinstance(snippet, tuple):
            print("build_snippet=module-aware anchor (legacy/new)")
            if not any(alt in build_text for alt in snippet):
                missing.append("missing build.zig auxiliary-tool install snippet (legacy/new)")
        else:
            print(f"build_snippet={snippet}")
            if snippet not in build_text:
                missing.append(f"missing build.zig release snippet: {snippet}")

    runtime_text = (repo_root / "build/runtime.zig").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "build/release.zig").read_text(encoding="utf-8", errors="ignore")
    try:
        main_exe_slice = require_slice(
            runtime_text,
            'const exe = b.addExecutable(.{',
            'const product = host_link.finish(b, exe, host_tools, host_sanitizers);',
            "main executable",
        )
        release_start = release_text.find('const cross_targets = [_]CrossTarget{')
        if release_start == -1:
            raise ValueError("missing start marker for release wrapper: const cross_targets = [_]CrossTarget{")
        release_wrapper_slice = release_text[release_start:]
    except ValueError as exc:
        print("status=FAILED")
        print(str(exc))
        return 1

    canonical_driver_lines = (
        'exe.addCSourceFile(.{ .file = b.path(canonical_release_cli_driver), .flags = cpp_flags });',
        'exe.root_module.addCSourceFile(.{ .file = b.path(canonical_release_cli_driver), .flags = cpp_flags });',
    )
    print(f"main_exe_requires={canonical_driver_lines}")
    if not any(line in main_exe_slice for line in canonical_driver_lines):
        missing.append("main executable is missing canonical_release_cli_driver wiring")

    print("forbidden_main_exe_snippets=%d" % len(FORBIDDEN_MAIN_EXE_SNIPPETS))
    for snippet in FORBIDDEN_MAIN_EXE_SNIPPETS:
        print(f"forbidden_main_exe={snippet}")
        if snippet in main_exe_slice:
            missing.append(f"main executable unexpectedly uses stale/secondary source: {snippet}")

    print("forbidden_release_wrapper_snippets=%d" % len(FORBIDDEN_RELEASE_WRAPPER_SNIPPETS))
    for snippet in FORBIDDEN_RELEASE_WRAPPER_SNIPPETS:
        print(f"forbidden_release_wrapper={snippet}")
        if snippet in release_wrapper_slice:
            missing.append(f"release wrapper unexpectedly uses stale/secondary source: {snippet}")

    if 'release_cmd.addArg("install-vj-release");' not in release_wrapper_slice:
        missing.append("release wrapper no longer delegates to install-vj-release")

    if missing:
        print("status=FAILED")
        for item in missing:
            print(item)
        return 1

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
