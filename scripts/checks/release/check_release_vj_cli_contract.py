#!/usr/bin/env python3
"""Keep the portable-release `vj` command owner and smoke contract explicit."""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_BUILD_LINES = (
    'const canonical_release_cli_driver = "src/main.cpp";',
    'exe.root_module.addCSourceFile(.{ .file = b.path(canonical_release_cli_driver), .flags = cpp_flags });',
    'exe.root_module.linkLibrary(vj_core);',
    'const install_vj_release_step = b.step("install-vj-release",',
)

REQUIRED_GUIDE_LINES = (
    "- `bin/vj` remains the stable primary CLI after the shared-core split; `libvj_core` changes implementation ownership, not the user command surface.",
    "- Every extracted archive must preserve successful `vj --version`, `vj --help`, `vj run <program.vj>`, and `vj build <program.vj> -o <output>` behavior; an unknown command must still fail.",
    "- Run `make check-release-vj-cli-contract` after editing `src/main.cpp`, the `vj` release wiring in `build.zig`, or portable CLI contract wording.",
)

REQUIRED_SMOKE_LINES = (
    'run_release_tool "$bundle_root/bin/vj" --version >/dev/null',
    'run_release_tool "$bundle_root/bin/vj" --help >/dev/null',
    'run_release_tool "$bundle_root/bin/vj" __vj_cli_contract_unknown_command__ >/dev/null 2>&1',
    'run_release_tool "$bundle_root/bin/vj" run app.vj >/dev/null',
    'run_release_tool "$bundle_root/bin/vj" build app.vj -o native-app >/dev/null',
)


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    build_text = (repo_root / "build.zig").read_text(encoding="utf-8", errors="ignore")
    guide_text = (repo_root / "docs/guides/native-release.md").read_text(encoding="utf-8", errors="ignore")
    smoke_text = (repo_root / "scripts/checks/release/check_release_archive_clean_host_smoke.sh").read_text(
        encoding="utf-8", errors="ignore"
    )
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []
    for line in REQUIRED_BUILD_LINES:
        if line not in build_text:
            failures.append(f"missing vj CLI build contract: {line}")
    for line in REQUIRED_GUIDE_LINES:
        if line not in guide_text:
            failures.append(f"missing native release guide contract: {line}")
    for line in REQUIRED_SMOKE_LINES:
        if line not in smoke_text:
            failures.append(f"missing archive CLI smoke contract: {line}")
    if (
        "check-release-vj-cli-contract:" not in makefile_text
        or "\t@python3 scripts/checks/release/check_release_vj_cli_contract.py" not in makefile_text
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
