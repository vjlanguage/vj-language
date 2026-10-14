#!/usr/bin/env python3
"""
Lock the canonical native-host release validation entrypoint and step order.

This Stage 9 check keeps the release-validation lane executable by ensuring one
repo-owned `make release-validate` path exists, that it runs the documented
policy/build/smoke order, and that the same order is reflected in the release
docs and contributor guidance.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_SCRIPT_LINES: tuple[str, ...] = (
    'policy_checks=(',
    '"check-release-target-sources"',
    '"check-release-platform-matrix"',
    '"check-release-target-inventory"',
    '"check-release-target-drivers"',
    '"check-release-target-verification"',
    '"check-release-support-tiers"',
    '"check-release-artifact-layout"',
    '"check-release-archive-naming"',
    '"check-release-bundle-layout"',
    '"check-release-checksum-manifest"',
    '"check-release-reproducibility"',
    '"check-release-host-prerequisites"',
    '"check-release-smoke-version"',
    '"check-release-smoke-hello-world"',
    '"check-release-smoke-basic-module-import"',
    '"check-release-install-binary-inventory"',
    '"check-release-unpack-and-run"',
    '"check-release-ga-naming-scope"',
    '"check-release-validation-sequence"',
    'release_build_prefix="$(mktemp -d "${TMPDIR:-/tmp}/vj-release-raw.XXXXXX")"',
    'release_target_args+=(--prefix "${release_build_prefix}")',
    'run_cmd zig build "${release_target_args[@]}" install-vj-release',
    'find "${release_build_prefix}/targets" -type f',
    'release_root="${release_roots[0]}"',
    'release_binary="${release_root}/bin/${release_exe_name}"',
    'release_stdlib_dir="${release_root}/stdlib"',
    'release_identity="$(tr -d \'\\r\\n\' < VERSION)"',
    'bundle_root="${bundle_stage_dir}/${release_identity}"',
    'bundle_binary="${bundle_root}/bin/${release_exe_name}"',
    'bundle_stdlib_dir="${bundle_root}/stdlib"',
    'smoke_work_dir="${bundle_stage_dir}/smoke"',
    'smoke_home_dir="${bundle_stage_dir}/home"',
    'clean_smoke_path="/usr/bin:/bin:/usr/sbin:/sbin:/usr/local/bin"',
    'run_cmd mkdir -p "${bundle_root}/bin"',
    'run_cmd cp "${release_binary}" "${bundle_binary}"',
    'run_cmd cp -R "${release_stdlib_dir}" "${bundle_stdlib_dir}"',
    'run_cmd mkdir -p "${smoke_home_dir}"',
    'run_cmd env HOME="${smoke_home_dir}" PATH="${clean_smoke_path}" "${bundle_binary}" --version',
    'run_cmd_in_dir "${smoke_work_dir}" env HOME="${smoke_home_dir}" PATH="${clean_smoke_path}" "${bundle_binary}" run "${hello_smoke}"',
    'run_cmd_in_dir "${smoke_work_dir}" env HOME="${smoke_home_dir}" PATH="${clean_smoke_path}" "${bundle_binary}" run "${module_import_smoke}"',
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Release Validation Entry Point",
    "Use `make release-validate` as the canonical native-host Stage 9 release-validation entrypoint for the current maintainer machine.",
    "This entrypoint is intentionally native-host only: it reruns the release-policy checks, rebuilds the current host's `release-*` artifact through `install-vj-release`, stages a temporary unpacked bundle with `bin/vj` or `bin/vj.exe` plus the sibling `stdlib/` tree from that rebuilt artifact, and then runs the three shipped smoke behaviors from a clean temporary home directory and clean temporary working directory against that staged unpack-and-run binary.",
    "The prerequisites for this validation are exactly the shared `Release Host Prerequisites` section plus the host-family prerequisites for the active native target in `Release Verification Ownership`; do not substitute repo-helper install flows or repo-relative smoke paths when claiming fresh-machine unpacked-release proof.",
    "On the current `Darwin arm64` validation host, `make release-validate` resolves to the native `release-macos-aarch64` lane, rebuilds one isolated raw artifact root below a temporary prefix, stages a temporary `<release-identity>/bin/vj` path plus `stdlib/`, and validates that staged bundle binary from a clean temporary home directory and clean temporary working directory.",
    "The exact command order is:",
    "1. `make check-release-target-sources` through `make check-release-smoke-basic-module-import`, plus `make check-release-install-binary-inventory`, `make check-release-unpack-and-run`, `make check-release-ga-naming-scope`, and `make check-release-validation-sequence`, to keep the documented native-host release contract executable before any new artifact claim is made.",
    "2. `zig build -Doptimize=ReleaseFast -Drelease_subpath=macos-aarch64 install-vj-release` to rebuild the native-host release artifact on the canonical `src/main.cpp` release line.",
    "3. Resolve the unique isolated raw release artifact root below the temporary build prefix, then stage `<release-identity>/bin/vj` plus its sibling `stdlib/` tree.",
    "4. Create a clean temporary home directory plus temporary `hello_world.vj` and `basic_module_import_smoke.vj` smoke sources in a clean temporary working directory outside the repo checkout.",
    "5. Run `<release-identity>/bin/vj --version` with `HOME=<temp-home>` and a minimal PATH so the staged bundle proof does not inherit caller shell state or repo-dev helper discovery.",
    "6. From that clean temporary working directory, run `<release-identity>/bin/vj run hello_world.vj` with `HOME=<temp-home>` and the same minimal PATH.",
    "7. From that clean temporary working directory, run `<release-identity>/bin/vj run basic_module_import_smoke.vj` with `HOME=<temp-home>` and the same minimal PATH.",
    "Treat `scripts/build/tooling/release_validate.sh` plus `make release-validate` as the canonical owner for this native-host release-validation sequence; if the sequence changes, update that script, this section, and the focused checker in the same change.",
    "Run `make check-release-validation-sequence` after editing this section, `scripts/build/tooling/release_validate.sh`, the native-host release-validation order, or the `make release-validate` entrypoint so the maintainer-facing validation lane stays exact.",
)

REQUIRED_RELEASE_PROCEDURE_LINES: tuple[str, ...] = (
    "### Step 5: Test Release Build",
    "Use the documented prerequisites and canonical fresh-machine proof lane instead of repo-relative smoke commands:",
    "# Reconfirm the documented host prerequisites and validation-host classification",
    "make check-release-host-prerequisites",
    "make check-release-target-verification",
    "# Re-run the exact candidate package-manager smoke lane on the same commit",
    "make check-release-vjpm-candidate-smoke",
    "# Re-run the current validation-host candidate release build matrix on the same commit",
    "make check-release-candidate-build-matrix",
    "zig build candidate-release-matrix",
    "# Run the canonical native-host staged-bundle validation lane",
    "make release-validate",
    "# Re-lock the exact staged-bundle validation contract",
    "make check-release-validation-sequence",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-validation-sequence` after editing the native-host release-validation docs, `scripts/build/tooling/release_validate.sh`, or the `make release-validate` entrypoint.",
    "- Treat `make release-validate` as the canonical native-host Stage 9 release-validation entrypoint for the current maintainer machine; keep it wired to `scripts/build/tooling/release_validate.sh` instead of re-spreading the release lane across ad-hoc shell history.",
    "- Treat `docs/project/RELEASE.md#release-host-prerequisites`, the matching host-family prerequisite section, and `docs/project/RELEASE.md#canonical-release-validation-entry-point` as the canonical owner for the exact prerequisites and commands used to prove fresh-machine unpacked-release setup.",
    "- Treat `scripts/build/tooling/release_validate.sh` plus `docs/project/RELEASE.md#canonical-release-validation-entry-point` as the canonical owner for the exact native-host validation order: release policy checks first, including the GA naming-scope policy gate, then the native `install-vj-release` rebuild, then temporary staging of the unpacked bundle `bin/vj[.exe]` path plus sibling `stdlib/`, then `--version`, hello-world compile/run, and basic module import smoke behavior from a clean temporary home directory and clean temporary working directory on that staged bundle binary.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Validate fresh-machine setup from release artifact without relying on repo checkout",
)

FORBIDDEN_SCRIPT_LINES: tuple[str, ...] = (
    'release_binary="zig-out/',
    'release_stdlib_dir="zig-out/',
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    script_text = (repo_root / "scripts/build/tooling/release_validate.sh").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    release_lines = {line.strip() for line in release_text.splitlines()}
    stage9_lines = {line.strip() for line in stage9_text.splitlines()}
    contributing_lines = {line.strip() for line in contributing_text.splitlines()}

    failures: list[str] = []

    if "release-validate:" not in makefile_text or "\t@bash scripts/build/tooling/release_validate.sh" not in makefile_text:
        failures.append("missing Makefile target: release-validate")
    if "check-release-validation-sequence:" not in makefile_text or "\t@python3 scripts/checks/release/check_release_validation_sequence.py" not in makefile_text:
        failures.append("missing Makefile target: check-release-validation-sequence")

    for line in REQUIRED_SCRIPT_LINES:
        print(f"required_script={line}")
        if line not in script_text:
            failures.append(f"missing release_validate.sh line: {line}")

    for line in FORBIDDEN_SCRIPT_LINES:
        print(f"forbidden_script={line}")
        if line in script_text:
            failures.append(f"release_validate.sh still hardcodes a shared output path: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_lines:
            failures.append(f"missing release validation doc line: {line}")

    for line in REQUIRED_RELEASE_PROCEDURE_LINES:
        print(f"required_release_procedure={line}")
        if line not in release_lines:
            failures.append(f"missing release procedure validation line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing contributing release-validation line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_lines:
            failures.append(f"missing release-validation Stage 9 queue line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
