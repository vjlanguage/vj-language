#!/usr/bin/env python3
"""
Lock the shipped hello-world compile/run smoke commands to the real release-artifact layout.

This Stage 9 check keeps the second shipped-smoke owner explicit: every concrete
`release-*` artifact must document the exact `vj run examples/tutorial/01HelloWorld.vj`
command that matches the shipped release binary path and the canonical hello-world example.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_BUILD_LINES: tuple[object, ...] = (
    'const install_vj_release_step = b.step("install-vj-release",',
    'release_cmd.addArg(b.fmt("-Drelease_subpath={s}", .{ct.name}));',
    ('const vj_exe_name = if (target.result.os.tag == .windows) "vj.exe" else "vj";',
     'const command_name = if (target.result.os.tag == .windows) "vj.exe" else "vj";'),
    ('.dest_sub_path = b.fmt("{s}/bin/{s}", .{ sub, vj_exe_name }),',
     'b.fmt("{s}/bin/{s}", .{ sub, command_name })'),
    '"tutorial/01HelloWorld.vj",',
    'run_example.addArg("run");',
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Shipped Artifact Smoke Commands",
    "Treat `vj run examples/tutorial/01HelloWorld.vj` as the canonical hello-world compile/run smoke for the shipped `vj` executable: it exercises the release-line CLI compile+execute path through the same artifact users download, rather than a repo-only helper or auxiliary tool.",
    "| `document the shipped hello-world compile/run smoke command for each release artifact` | `release-linux-x86_64` | `zig-out/linux-x86_64/bin/vj` | `zig-out/linux-x86_64/bin/vj run examples/tutorial/01HelloWorld.vj` |",
    "| `document the shipped hello-world compile/run smoke command for each release artifact` | `release-linux-aarch64` | `zig-out/linux-aarch64/bin/vj` | `zig-out/linux-aarch64/bin/vj run examples/tutorial/01HelloWorld.vj` |",
    "| `document the shipped hello-world compile/run smoke command for each release artifact` | `release-linux-musl-x86_64` | `zig-out/linux-musl-x86_64/bin/vj` | `zig-out/linux-musl-x86_64/bin/vj run examples/tutorial/01HelloWorld.vj` |",
    "| `document the shipped hello-world compile/run smoke command for each release artifact` | `release-linux-musl-aarch64` | `zig-out/linux-musl-aarch64/bin/vj` | `zig-out/linux-musl-aarch64/bin/vj run examples/tutorial/01HelloWorld.vj` |",
    "| `document the shipped hello-world compile/run smoke command for each release artifact` | `release-macos-x86_64` | `zig-out/macos-x86_64/bin/vj` | `zig-out/macos-x86_64/bin/vj run examples/tutorial/01HelloWorld.vj` |",
    "| `document the shipped hello-world compile/run smoke command for each release artifact` | `release-macos-aarch64` | `zig-out/macos-aarch64/bin/vj` | `zig-out/macos-aarch64/bin/vj run examples/tutorial/01HelloWorld.vj` |",
    "Run `make check-release-smoke-hello-world` after editing this table, the release output layout, the canonical hello-world example, or the `install-vj-release` wrapper so shipped hello-world compile/run smoke ownership stays tied to the real artifacts.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-smoke-hello-world` after editing shipped hello-world smoke docs, the canonical hello-world example, the release output layout, or `install-vj-release` wrapper assumptions.",
    "- Treat `docs/project/RELEASE.md#shipped-artifact-smoke-commands` as the canonical owner for concrete shipped hello-world compile/run smoke commands too; the shipped `vj` binary must use `run examples/tutorial/01HelloWorld.vj` rather than a repo-only helper or an auxiliary-tool shortcut.",
)

REQUIRED_STEP5_LINES: tuple[str, ...] = (
    "# Reconfirm the documented host prerequisites and validation-host classification",
    "make check-release-host-prerequisites",
    "make check-release-target-verification",
    "# Run the canonical native-host staged-bundle validation lane",
    "make release-validate",
)

REQUIRED_EXAMPLE_LINES: tuple[str, ...] = (
    'import io from "std.io"',
    "func main() -> int {",
    'io.print("Hello, World!")',
    "return 0",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    build_graph_files = (
        repo_root / "build.zig",
        repo_root / "build/release.zig",
        repo_root / "build/runtime.zig",
        repo_root / "build/examples_poc.zig",
    )
    makefile = repo_root / "Makefile"
    release_doc = repo_root / "docs/project/RELEASE.md"
    contributing_doc = repo_root / "docs/CONTRIBUTING.md"
    hello_example = repo_root / "examples/tutorial/01HelloWorld.vj"

    build_text = "\n".join(
        path.read_text(encoding="utf-8", errors="ignore")
        for path in build_graph_files
    )
    makefile_text = makefile.read_text(encoding="utf-8", errors="ignore")
    release_text = release_doc.read_text(encoding="utf-8", errors="ignore")
    contributing_text = contributing_doc.read_text(encoding="utf-8", errors="ignore")
    example_text = hello_example.read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_BUILD_LINES:
        print(f"required_build={line}")
        if isinstance(line, tuple):
            found = any(option in build_text for option in line)
        else:
            found = line in build_text
        if not found:
            failures.append(f"missing build.zig hello-world smoke anchor: {line}")

    required_make_line = "check-release-smoke-hello-world:"
    print(f"required_make={required_make_line}")
    if required_make_line not in makefile_text or "\t@python3 scripts/checks/release/check_release_smoke_hello_world_policy.py" not in makefile_text:
        failures.append("missing Makefile target: check-release-smoke-hello-world")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release hello-world smoke line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing hello-world smoke line: {line}")

    for line in REQUIRED_STEP5_LINES:
        print(f"required_step5={line}")
        if line not in release_text:
            failures.append(f"missing release procedure hello-world line: {line}")

    for line in REQUIRED_EXAMPLE_LINES:
        print(f"required_example={line}")
        if line not in example_text:
            failures.append(f"missing canonical hello-world example line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
