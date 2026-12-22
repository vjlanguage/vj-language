#!/usr/bin/env python3
"""Keep candidate and production package target contracts explicit and aligned."""

import json
from pathlib import Path
import re
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[3]
MANIFEST = ROOT / "scripts" / "build" / "release" / "stage_manifest.sh"
PACKAGE = ROOT / "scripts" / "build" / "release" / "package_artifacts.sh"
WORKFLOW = ROOT / ".github" / "workflows" / "native-llvm-release-manual.yml"
BUILD_TARGETS = ROOT / "build" / "release.zig"


def require(path: Path, text: str, expected: str, failures: list[str]) -> None:
    if expected not in text:
        failures.append(f"{path.relative_to(ROOT)} is missing: {expected}")


def check_production_source_guard(workflow: str, failures: list[str]) -> None:
    guard = re.search(
        r"(?m)^      - name: Verify frozen production source\n"
        r"        if: inputs.release_channel == 'production'\n"
        r"        shell: bash\n        env:\n"
        r"          EXPECTED_SOURCE_COMMIT: \$\{\{ inputs\.expected_source_commit \}\}\n"
        r"        run: \|\n((?:^          [^\n]*\n)+)",
        workflow,
    )
    matrix_start = workflow.find("      - id: targets")
    if guard is None or matrix_start < 0 or guard.end() > matrix_start:
        failures.append("production source validation must gate matrix preparation")
        return
    commit = "a" * 40
    version = (ROOT / "VERSION").read_text().strip()
    for name, ref_type, ref_name, expected, actual, exit_code in (
        ("matching tag", "tag", version, commit, commit, 0),
        ("different version", "tag", f"{version}-wrong", commit, commit, 1),
        ("different commit", "tag", version, commit, "b" * 40, 1),
        ("branch dispatch", "branch", version, commit, commit, 1),
        ("missing commit", "tag", version, "", commit, 1),
    ):
        result = subprocess.run(
            ["bash", "-c", guard[1]],
            env={
                "GITHUB_REF_TYPE": ref_type,
                "GITHUB_REF_NAME": ref_name,
                "EXPECTED_SOURCE_COMMIT": expected,
                "GITHUB_SHA": actual,
            },
            capture_output=True,
            check=False,
            cwd=ROOT,
        )
        if result.returncode != exit_code:
            failures.append(f"production source validation failed for {name}")


def main() -> int:
    manifest = MANIFEST.read_text()
    package = PACKAGE.read_text()
    workflow = WORKFLOW.read_text()
    failures: list[str] = []
    check_production_source_guard(workflow, failures)

    require(
        MANIFEST,
        manifest,
        "release_candidate_targets=(linux-x86_64 linux-aarch64 linux-musl-x86_64 linux-musl-aarch64 macos-aarch64)",
        failures,
    )
    require(
        MANIFEST,
        manifest,
        "release_production_targets=(linux-x86_64 linux-aarch64 linux-musl-x86_64 linux-musl-aarch64 macos-aarch64)",
        failures,
    )
    for expected in (
        'release_channel="${VJ_RELEASE_CHANNEL:-production}"',
        'candidate)',
        'selected_targets=("${release_candidate_targets[@]}")',
        'production)',
        'selected_targets=("${release_production_targets[@]}")',
        'bash scripts/build/release/stage_artifacts.sh "$target"',
    ):
        require(PACKAGE, package, expected, failures)
    matrices = re.findall(r"echo 'matrix=(\{[^\n]+\})' >> ", workflow)
    if len(matrices) != 1:
        failures.append("release workflow must declare one shared five-target matrix")
    else:
        linux_triples = dict(re.findall(
            r'\.name = "(linux-[^"]+)", \.triple = "([^"]+)"', BUILD_TARGETS.read_text(),
        ))
        release_triples = {
            **linux_triples,
            "macos-aarch64": "aarch64-macos.11.0.0",
        }
        candidate_runners = {
            "macos-aarch64": "macos-15",
            "linux-x86_64": "ubuntu-22.04",
            "linux-aarch64": "ubuntu-22.04-arm",
            "linux-musl-x86_64": "ubuntu-24.04",
            "linux-musl-aarch64": "ubuntu-24.04-arm",
        }
        rows = json.loads(matrices[0])["include"]
        observed = {row["target"]: (row["runner"], row["zig_target"]) for row in rows}
        expected = {target: (runner, release_triples.get(target)) for target, runner in candidate_runners.items()}
        if len(rows) != len(expected) or observed != expected:
            failures.append("release workflow targets, runners, or Zig triples differ from the release build")
    require(
        WORKFLOW,
        workflow,
        "VJ_RELEASE_CHANNEL=${{ inputs.release_channel }}",
        failures,
    )
    require(WORKFLOW, workflow, 'VJ_RELEASE_CODESIGN_IDENTITY: "-"', failures)
    if "VJ_MACOS_CODESIGN_" in workflow or "notarytool" in workflow:
        failures.append("GitHub Release must use ad-hoc signing without Apple credentials")
    if "NOTARIZATION.json" in package:
        failures.append("GitHub Release packaging must accept the ad-hoc signed bundle")
    package_job = workflow.partition("\n  package:\n")[2]
    package_steps = (
        "bash scripts/build/release/package_artifacts.sh",
        "bash scripts/checks/release/check_agent_release_install.sh",
        "- uses: actions/upload-artifact@v4",
    )
    positions = [package_job.find(step) for step in package_steps]
    if -1 in positions or positions != sorted(positions):
        failures.append("the aggregate release must verify packaged Agent assets before upload")

    transport_steps = (
        "- name: Package verified target stage for transport",
        "- name: Verify extracted target release transport",
        "- uses: actions/upload-artifact@v4",
    )
    positions = [workflow.find(step) for step in transport_steps]
    if -1 in positions or positions != sorted(positions):
        failures.append("release transport must package and verify the staged bundle before upload")

    if failures:
        print("release package channel contract failed:", file=sys.stderr)
        for failure in failures:
            print(f"- {failure}", file=sys.stderr)
        return 1
    print("release package channel contract passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
