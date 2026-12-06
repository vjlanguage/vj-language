#!/usr/bin/env python3
"""Keep the portable-release `vj` command owner and checked-package smoke explicit."""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_BUILD_LINES = (
    'pub const default_canonical_release_cli_driver = "src/main.cpp";',
    'const install_vj_release_step = b.step("install-vj-release",',
)
REQUIRED_GUIDE_LINES = (
    "- `bin/vj` is the sole stable primary CLI and owns the unified checked-program runtime.",
    "- Every extracted archive must preserve successful `vj --version`, `vj --help`, `vj run <program.vj>`, and `vj build <program.vj> -o <output>` behavior. The build output is a checked `VJCP` program package and is executed with `vj run <output>`; an unknown command must still fail.",
    "- Linux archives also support `vj build <program.vj> --emit executable -o <output>` and the same command with `--aot`. The private `bin/vj-run` runtime and bundled LLD make both outputs runnable without Zig, LLVM, or a system compiler.",
    "- The first line of `vj --version` must identify the release declared by the archive's `VERSION` file.",
    "- The GA archive gate covers the shipped `vj` command, ordinary source execution, checked `VJCP` build/run, and Linux standalone executable build/run with and without `--aot`. Workflow-control and optional network-plugin selectors are not part of this package contract; they must not be represented as shipped archive capabilities until they have a current unified-runtime implementation and dedicated evidence.",
)
REQUIRED_SMOKE_LINES = (
    'reported_version="$(run_release_tool "$bundle_root/bin/vj" --version)"',
    '${reported_version%%$\'\\n\'*}" != "vjlanguage $release_identity"',
    'run_release_tool "$bundle_root/bin/vj" --help >/dev/null',
    'run_release_tool "$bundle_root/bin/vj" __vj_cli_contract_unknown_command__ >/dev/null 2>&1',
    'run_release_tool "$bundle_root/bin/vj" run app.vj >/dev/null',
    'run_release_tool "$bundle_root/bin/vj" build app.vj -o native-app >/dev/null',
    'run_release_tool "$bundle_root/bin/vj" run native-app >/dev/null',
    'test -x "$bundle_root/bin/vj-run"',
    'run_release_tool "$bundle_root/bin/vj" build app.vj --emit executable -o native-executable >/dev/null',
    'run_release_tool ./native-executable >/dev/null',
    'run_release_tool "$bundle_root/bin/vj" build app.vj --emit executable --aot -o native-aot-executable >/dev/null',
    'run_release_tool ./native-aot-executable >/dev/null',
)


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    build_text = (repo_root / "build/context.zig").read_text(encoding="utf-8", errors="ignore")
    runtime_text = (repo_root / "build/runtime.zig").read_text(encoding="utf-8", errors="ignore")
    guide_text = (repo_root / "docs/guides/native-release.md").read_text(encoding="utf-8", errors="ignore")
    smoke_text = (repo_root / "scripts/checks/release/check_release_archive_clean_host_smoke.sh").read_text(
        encoding="utf-8", errors="ignore"
    )
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []
    for line in REQUIRED_BUILD_LINES:
        source = build_text if line.startswith("pub ") else runtime_text
        if line not in source:
            failures.append(f"missing vj CLI build contract: {line}")
    for line in REQUIRED_GUIDE_LINES:
        if line not in guide_text:
            failures.append(f"missing native release guide contract: {line}")
    for line in REQUIRED_SMOKE_LINES:
        if line not in smoke_text:
            failures.append(f"missing archive CLI smoke contract: {line}")
    if (
        "check-release-vj-cli-contract:" not in makefile_text
        or "check_release_vj_cli_contract.py" not in makefile_text
    ):
        failures.append("missing Makefile target: check-release-vj-cli-contract")

    if failures:
        print("status=FAILED")
        print("\n".join(failures))
        return 1
    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
