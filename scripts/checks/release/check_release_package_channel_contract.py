#!/usr/bin/env python3
"""Keep candidate and production package target contracts explicit and aligned."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
MANIFEST = ROOT / "scripts" / "build" / "release" / "stage_manifest.sh"
PACKAGE = ROOT / "scripts" / "build" / "release" / "package_artifacts.sh"
WORKFLOW = ROOT / ".github" / "workflows" / "native-llvm-release-manual.yml"


def require(path: Path, text: str, expected: str, failures: list[str]) -> None:
    if expected not in text:
        failures.append(f"{path.relative_to(ROOT)} is missing: {expected}")


def main() -> int:
    manifest = MANIFEST.read_text()
    package = PACKAGE.read_text()
    workflow = WORKFLOW.read_text()
    failures: list[str] = []

    require(
        MANIFEST,
        manifest,
        "release_candidate_targets=(linux-x86_64 linux-aarch64 macos-aarch64)",
        failures,
    )
    require(
        MANIFEST,
        manifest,
        "release_production_targets=(linux-x86_64 linux-aarch64 macos-x86_64 macos-aarch64)",
        failures,
    )
    for expected in (
        'release_channel="${VJ_RELEASE_CHANNEL:-production}"',
        'candidate)',
        'selected_targets=("${release_candidate_targets[@]}")',
        'production)',
        'selected_targets=("${release_production_targets[@]}")',
        'bash scripts/build/release/stage_artifacts.sh "${selected_targets[@]}"',
    ):
        require(PACKAGE, package, expected, failures)
    require(
        WORKFLOW,
        workflow,
        'if [ "${{ inputs.release_channel }}" = production ]; then',
        failures,
    )
    require(
        WORKFLOW,
        workflow,
        '"target":"macos-x86_64"',
        failures,
    )
    for candidate_target in (
        'matrix={"include":[{"target":"macos-aarch64","runner":"macos-14"',
        '{"target":"linux-x86_64","runner":"ubuntu-22.04"',
        '{"target":"linux-aarch64","runner":"ubuntu-22.04-arm"',
    ):
        require(WORKFLOW, workflow, candidate_target, failures)
    require(
        WORKFLOW,
        workflow,
        "VJ_RELEASE_CHANNEL=${{ inputs.release_channel }}",
        failures,
    )

    if failures:
        print("release package channel contract failed:", file=sys.stderr)
        for failure in failures:
            print(f"- {failure}", file=sys.stderr)
        return 1
    print("release package channel contract passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
