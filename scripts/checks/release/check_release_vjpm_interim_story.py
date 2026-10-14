#!/usr/bin/env python3
"""
Lock the Stage 9 interim `vjpm` story across the owner help surface and the
high-traffic public docs.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-vjpm-interim-story:",
    "\t@python3 scripts/checks/release/check_release_vjpm_interim_story.py",
)

REQUIRED_VJPM_LINES: tuple[str, ...] = (
    'printf("  vjpm itself remains a source/dev-install-only auxiliary tool; Stage 9 public install stays on\\n");',
    "printf(\"  the unpacked release bundle's bin/vj path instead of package-manager onboarding.\\n\");",
)

REQUIRED_PACKAGE_DOC_LINES: tuple[str, ...] = (
    "`vjpm` itself remains a source/dev-install-only auxiliary tool at Stage 9; supported public",
    "release onboarding still starts from the unpacked release bundle `bin/vj` path, not from a",
    "package-manager installer flow.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] define the Beta registry/distribution story if no public registry is available",
    "`make check-release-vjpm-interim-story` now keeps the product queue child,",
    "`docs/project/RELEASE.md#package-manager-install-mode-decision`, the owner `vjpm` help text,",
)

REQUIRED_README_LINES: tuple[str, ...] = (
    "Stage 9 packaging note: the supported public install/onboarding path is still the unpacked",
    "release bundle `bin/vj` executable. `vjpm` remains a Beta/manual source/dev-install-only",
    "auxiliary tool, not a public release installer or turnkey public-registry onboarding path.",
    "- **`vjpm`** - Beta/manual package manager for source checkouts and developer install lanes",
    "./$VJ_ARTIFACT_ROOT/bin/vjpm install                        # Install from staged or file-backed Stage 9 sources",
    "./$VJ_ARTIFACT_ROOT/bin/vjpm add demo-pkg@1.2.3            # Add from the same staged/manual source contract",
)

REQUIRED_FAQ_LINES: tuple[str, ...] = (
    "Yes, VJ has `vjpm`, but at Stage 9 it is still a Beta/manual source/dev-install-only auxiliary",
    "tool rather than the public release installer. Supported public onboarding remains the unpacked",
    "[`docs/project/RELEASE.md`](../project/RELEASE.md#package-manager-install-mode-decision).",
    "vjpm init -y",
    "vjpm add demo-pkg@1.2.3",
    "VJPM_REGISTRY=file:///absolute/path/to/vj-registry vjpm install",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-vjpm-interim-story` after editing `src/package/vjpm.cpp`, package-manager onboarding wording, or contributor-facing claims about the current Beta/manual no-public-registry story.",
    "- Treat `docs/project/RELEASE.md#package-manager-install-mode-decision` as the canonical owner for the Stage 9 package-manager child `define the Beta registry/distribution story if no public registry is available`: keep the source/dev-install-only auxiliary-tool boundary aligned with the owner `vjpm` help surface, the package docs, the README/FAQ onboarding wording, and the focused file-backed `VJPM_REGISTRY=file://...` validation lane.",
)

FORBIDDEN_README_SNIPPETS: tuple[str, ...] = (
    "- **`vjpm`** - Package manager with dependency resolution",
    "./$VJ_ARTIFACT_ROOT/bin/vjpm add module@1.0.0              # Add package",
)

FORBIDDEN_FAQ_SNIPPETS: tuple[str, ...] = (
    "Yes, VJ has a built-in package manager:",
    "vj init my-project",
    "vj add http json",
    "vj install",
    "vj update",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    vjpm_text = (repo_root / "src/package/vjpm.cpp").read_text(encoding="utf-8", errors="ignore")
    package_doc_text = (repo_root / "docs/features/package-manager.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    readme_text = (repo_root / "README.md").read_text(encoding="utf-8", errors="ignore")
    faq_text = (repo_root / "docs/guides/FAQ.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile vjpm interim-story line: {line}")

    for line in REQUIRED_VJPM_LINES:
        print(f"required_vjpm={line}")
        if line not in vjpm_text:
            failures.append(f"missing vjpm owner-surface line: {line}")

    for line in REQUIRED_PACKAGE_DOC_LINES:
        print(f"required_package_doc={line}")
        if line not in package_doc_text:
            failures.append(f"missing package doc interim-story line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product-todo interim-story line: {line}")

    for line in REQUIRED_README_LINES:
        print(f"required_readme={line}")
        if line not in readme_text:
            failures.append(f"missing README interim-story line: {line}")

    for line in REQUIRED_FAQ_LINES:
        print(f"required_faq={line}")
        if line not in faq_text:
            failures.append(f"missing FAQ interim-story line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing CONTRIBUTING interim-story line: {line}")

    for snippet in FORBIDDEN_README_SNIPPETS:
        print(f"forbidden_readme={snippet}")
        if snippet in readme_text:
            failures.append(f"forbidden stale README package-manager wording still present: {snippet}")

    for snippet in FORBIDDEN_FAQ_SNIPPETS:
        print(f"forbidden_faq={snippet}")
        if snippet in faq_text:
            failures.append(f"forbidden stale FAQ package-manager wording still present: {snippet}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
