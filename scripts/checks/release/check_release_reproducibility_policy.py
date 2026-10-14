#!/usr/bin/env python3
"""
Lock the Stage 9 release reproducibility promise.

This focused checker keeps the GA release contract honest by verifying that the
docs promise functionally equivalent rebuilds rather than byte-identical
published archives until packaging metadata and host/toolchain inputs are
explicitly pinned more tightly.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Reproducibility Expectations",
    "For the first GA release line, VJ promises functionally equivalent rebuilds, not byte-identical published archives.",
    "A rebuild satisfies this Stage 9 contract when it reproduces the same `release-*` target identity, shipped `vj[.exe]` path, bundle-root layout, checksum-manifest scope, and documented shipped smoke behavior, even if the final archive bytes differ.",
    "Do not claim byte-identical release artifacts yet: the current release packaging examples still use ordinary `zip -r` and `tar -czvf` archive creation, and the release lane still allows host-specific SDK/toolchain inputs for cross-built artifacts, so archive bytes are not pinned tightly enough to be stable across rebuilds.",
    "For the current functional-rebuild promise, the following inputs are allowed to vary across rebuilds without breaking the Stage 9 contract:",
    "- timestamps: archive member mtimes, extraction mtimes, and release-publication timestamps may differ",
    "- host toolchain: the host-side Zig / linker / C++ toolchain instance used to produce the same documented `release-*` target may differ",
    "- SDK inputs: the host SDK or target-family SDK/toolchain revision used by the documented release wrapper may differ",
    "- archive metadata: file ordering, compression headers, uid/gid ownership fields, mode normalization, and zip/tar extra metadata may differ",
    "- path embedding: absolute checkout paths, temporary staging paths, and other host-local path text that may appear in debug/build metadata may differ",
    "Those variations are acceptable only while the rebuilt artifact still preserves the documented release-line behavior above; they are not evidence that the archive bytes themselves are stable or interchangeable for a future byte-identical guarantee.",
    "For reproducibility claims, the minimum evidence depends on whether the artifact is native-verified or still cross-built on the current maintainer host:",
    "- native-verified artifact: the matching native host reruns the documented `release-*` wrapper, confirms the rebuilt artifact still matches the documented `release-*` identity, shipped `vj[.exe]` path, bundle-root layout, and checksum-manifest scope, then records the shipped smoke proof (`--version`, hello-world compile/run, and basic module import) plus runtime proof for that rebuilt artifact on the same host",
    "- cross-built artifact: a non-matching host may claim only packaging-level reproducibility after rerunning the documented `release-*` wrapper, confirming the rebuilt archive still matches the documented `release-*` identity, shipped path, bundle-root layout, and checksum-manifest scope, and recording that the artifact remains cross-built rather than native-verified in the current host classification tables",
    "- cross-built packaging evidence alone is not enough to claim native runtime reproducibility, shipped smoke proof on that host, or `first-class` release evidence for that target; those stronger claims remain blocked until a matching native host records the rebuilt smoke and runtime proof",
    "Run `make check-release-reproducibility` after editing this section, GA artifact-equivalence claims, or packaging-determinism assumptions so the release reproducibility promise stays locked to one contract.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-reproducibility` after editing release reproducibility docs, GA artifact-equivalence claims, or packaging-determinism assumptions.",
    "- Treat `docs/project/RELEASE.md#reproducibility-expectations` as the canonical owner for whether the GA release line promises byte-identical artifacts or only functionally equivalent rebuilds.",
    "- Treat the current GA reproducibility promise as functionally equivalent rebuilds only. Do not claim byte-identical published archives until the release contract also pins archive timestamps, file ordering, owner/group metadata, path embedding, and host toolchain or SDK inputs tightly enough to keep rebuilt bytes stable.",
    "- Treat archive timestamps, host toolchain/SDK choice, archive metadata, and host-local path embedding as currently allowed-to-vary inputs under the functional-rebuild promise, not as proof that archive bytes are pinned.",
    "- Treat native-verified reproducibility evidence as a matching native host rerunning the documented `release-*` wrapper and then recording bundle/layout/checksum-scope confirmation plus shipped smoke and runtime proof for the rebuilt artifact on that same host.",
    "- Treat cross-built reproducibility evidence as packaging-only on the current non-matching host: rerun the documented `release-*` wrapper, confirm bundle/layout/checksum scope, and keep the artifact classified as cross-built until a matching native host records rebuilt smoke and runtime proof.",
    "- If you tighten or relax that allowed-to-vary list, update `docs/project/RELEASE.md#reproducibility-expectations` and rerun `make check-release-reproducibility` in the same change.",
)

FORBIDDEN_RELEASE_LINES: tuple[str, ...] = (
    "For the first GA release line, VJ promises byte-identical published archives.",
    "A rebuild satisfies this Stage 9 contract only when the final archive bytes are identical.",
    "Byte-identical published archives are already guaranteed by the current release packaging examples.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    required_make_line = "check-release-reproducibility:"
    print(f"required_make={required_make_line}")
    if required_make_line not in makefile_text or "\t@python3 scripts/checks/release/check_release_reproducibility_policy.py" not in makefile_text:
        failures.append("missing Makefile target: check-release-reproducibility")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release reproducibility line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing reproducibility line: {line}")

    for line in FORBIDDEN_RELEASE_LINES:
        print(f"forbidden_release={line}")
        if line in release_text:
            failures.append(f"stale byte-identical reproducibility claim still present: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
