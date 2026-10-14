#!/usr/bin/env python3
"""
Audit test/dev-only build targets for accidental use of stale or secondary sources.

This keeps developer convenience and non-release test lanes explicit: `run`
must stay on the canonical `src/main.cpp` driver, while dedicated tool/test
targets may use their own owning entrypoints without masquerading as release
proof or reviving deleted legacy mains.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_CONTRIBUTING_NOTES: tuple[str, ...] = (
    "Test/dev-only target ownership audit:",
    "- Run `make check-dev-target-sources` after editing `build.zig`, dev/test entrypoints, or tool-driver docs.",
    "- Treat `zig build run` as the developer convenience lane for the canonical `vj` driver: it must keep using the same `src/main.cpp`-backed executable as the shipped release line instead of drifting onto auxiliary tool mains or deleted `src/main.c`.",
    "- Treat `zig build vjc`, `zig build vjbuild`, `zig build vjfmt`, `zig build doc`, `zig build test-vjpm`, and `zig build test-test-runner` as dedicated tool/test-only lanes. They may exercise their own owning tool entrypoints or implementation cores, but they must not be counted as release-line proof for shipped `vj` behavior.",
    "- When auditing test/dev-only targets, check the `VJ Language C++ source-layer root cause` build graph first: dedicated tool/test lanes may keep their own owners, but no dev/test target may revive deleted `src/main.c` or silently stand in for the release-line `src/main.cpp` proof path.",
)

REQUIRED_BUILD_SNIPPETS: tuple[str, ...] = (
    'const run_step = b.step("run",',
    "const run_cmd = b.addRunArtifact(exe);",
    'const vjc_run_step = b.step("vjc",',
    'const vjbuild_run_step = b.step("vjbuild",',
    'const vjfmt_run_step = b.step("vjfmt",',
    'const vjdoc_run_step = b.step("doc",',
    'const test_vjpm_step = b.step("test-vjpm",',
    'const test_test_runner_step = b.step("test-test-runner",',
)


def require_slice(text: str, start: str, end: str, label: str) -> str:
    start_idx = text.find(start)
    if start_idx == -1:
        raise ValueError(f"missing start marker for {label}: {start}")
    end_idx = text.find(end, start_idx)
    if end_idx == -1:
        raise ValueError(f"missing end marker for {label}: {end}")
    return text[start_idx:end_idx]


def require_contains(slice_text: str, snippet: str, label: str, missing: list[str]) -> None:
    print(f"{label}_requires={snippet}")
    if snippet not in slice_text:
        missing.append(f"{label} is missing required snippet: {snippet}")


def forbid_contains(slice_text: str, snippet: str, label: str, missing: list[str]) -> None:
    print(f"{label}_forbidden={snippet}")
    if snippet in slice_text:
        missing.append(f"{label} unexpectedly uses stale/secondary source: {snippet}")


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    contributing = repo_root / "docs/CONTRIBUTING.md"
    if not contributing.is_file():
        print("status=FAILED")
        print("missing file: docs/CONTRIBUTING.md")
        return 1
    build_sources = (
        repo_root / "build.zig",
        repo_root / "build/tests/semantic.zig",
        repo_root / "build/tests/module_stdlib_tools.zig",
        repo_root / "build/tests/aggregate.zig",
        repo_root / "build/tests/midend_backend_runtime.zig",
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
        print(f"build_snippet={snippet}")
        if snippet not in build_text:
            missing.append(f"missing build.zig dev/test snippet: {snippet}")

    try:
        root_text = (repo_root / "build.zig").read_text(encoding="utf-8", errors="ignore")
        semantic_text = (repo_root / "build/tests/semantic.zig").read_text(encoding="utf-8", errors="ignore")
        module_tools_text = (repo_root / "build/tests/module_stdlib_tools.zig").read_text(encoding="utf-8", errors="ignore")
        aggregate_text = (repo_root / "build/tests/aggregate.zig").read_text(encoding="utf-8", errors="ignore")
        midend_text = (repo_root / "build/tests/midend_backend_runtime.zig").read_text(encoding="utf-8", errors="ignore")
        run_slice = require_slice(
            root_text,
            'const run_step = b.step("run",',
            'const test_step = b.step("test",',
            "run step",
        )
        vjc_slice = require_slice(
            semantic_text,
            'const vjc_tool = build_tools.addCoreTool',
            '// vjbuild - Build Tool',
            "vjc step",
        )
        vjbuild_slice = require_slice(
            semantic_text,
            'const vjbuild_tool = build_tools.addCoreTool',
            '// vjfmt - Code Formatter',
            "vjbuild step",
        )
        vjfmt_slice = require_slice(
            semantic_text,
            'const vjfmt_tool = build_tools.addCoreTool',
            'context.aggregate_test_step.dependOn',
            "vjfmt step",
        )
        vjdoc_slice = require_slice(
            module_tools_text,
            'const vjdoc_tool = build_tools.addDocumentationGenerator',
            '// REPL tests',
            "vjdoc step",
        )
        test_vjpm_slice = require_slice(
            module_tools_text,
            'const test_vjpm_exe = b.addExecutable(.{',
            '// ========================================================================\n    // Build System Tests',
            "test-vjpm step",
        )
        test_test_runner_slice = require_slice(
            midend_text,
            'const test_test_runner_exe = b.addExecutable(.{',
            '// Compiler worker pool tests.',
            "test-test-runner step",
        )
    except ValueError as exc:
        print("status=FAILED")
        print(str(exc))
        return 1

    require_contains(run_slice, "const run_cmd = b.addRunArtifact(exe);", "run_step", missing)
    require_contains(run_slice, "run_cmd.step.dependOn(b.getInstallStep());", "run_step", missing)
    forbid_contains(run_slice, "tool_entrypoints.", "run_step", missing)
    forbid_contains(run_slice, '"src/main.c"', "run_step", missing)

    require_contains(vjc_slice, ".source_path = standalone_compiler_entrypoint", "vjc_step", missing)
    require_contains(vjc_slice, "const vjc_run_cmd = b.addRunArtifact(vjc_exe);", "vjc_step", missing)
    forbid_contains(vjc_slice, "canonical_release_cli_driver", "vjc_step", missing)
    forbid_contains(vjc_slice, '"src/main.c"', "vjc_step", missing)

    require_contains(vjbuild_slice, ".source_path = project_builder_entrypoint", "vjbuild_step", missing)
    require_contains(vjbuild_slice, "const vjbuild_run_cmd = b.addRunArtifact(vjbuild_exe);", "vjbuild_step", missing)
    forbid_contains(vjbuild_slice, "canonical_release_cli_driver", "vjbuild_step", missing)
    forbid_contains(vjbuild_slice, '"src/main.c"', "vjbuild_step", missing)

    require_contains(vjfmt_slice, ".source_path = formatter_entrypoint", "vjfmt_step", missing)
    require_contains(vjfmt_slice, "const vjfmt_run_cmd = b.addRunArtifact(vjfmt_exe);", "vjfmt_step", missing)
    forbid_contains(vjfmt_slice, "canonical_release_cli_driver", "vjfmt_step", missing)
    forbid_contains(vjfmt_slice, '"src/main.c"', "vjfmt_step", missing)

    require_contains(vjdoc_slice, "build_tools.addDocumentationGenerator(tools_context)", "vjdoc_step", missing)
    require_contains(vjdoc_slice, "const vjdoc_run_cmd = b.addRunArtifact(vjdoc_exe);", "vjdoc_step", missing)
    forbid_contains(vjdoc_slice, "canonical_release_cli_driver", "vjdoc_step", missing)
    forbid_contains(vjdoc_slice, '"src/main.c"', "vjdoc_step", missing)

    require_contains(test_vjpm_slice, '.file = b.path("src/package/package.cpp")', "test_vjpm_step", missing)
    require_contains(test_vjpm_slice, "const run_test_vjpm = b.addRunArtifact(test_vjpm_exe);", "test_vjpm_step", missing)
    forbid_contains(test_vjpm_slice, "tool_entrypoints.package_manager", "test_vjpm_step", missing)
    forbid_contains(test_vjpm_slice, "canonical_release_cli_driver", "test_vjpm_step", missing)
    forbid_contains(test_vjpm_slice, '"src/main.c"', "test_vjpm_step", missing)

    require_contains(test_test_runner_slice, ".file = b.path(test_runner_entrypoint)", "test_test_runner_step", missing)
    require_contains(test_test_runner_slice, 'const test_test_runner_step = b.step("test-test-runner",', "test_test_runner_step", missing)
    forbid_contains(test_test_runner_slice, "canonical_release_cli_driver", "test_test_runner_step", missing)
    forbid_contains(test_test_runner_slice, '"src/main.c"', "test_test_runner_step", missing)

    if missing:
        print("status=FAILED")
        for item in missing:
            print(item)
        return 1

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
