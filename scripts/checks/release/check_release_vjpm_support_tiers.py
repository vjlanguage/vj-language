#!/usr/bin/env python3
"""Lock Stage 9 vjpm support-tier classification to the shipped CLI help and docs."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
VJPM_CPP = ROOT / "src/package/vjpm.cpp"
PACKAGE_DOC = ROOT / "docs/features/package-manager.md"
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"

REQUIRED_HELP_LINES = [
    'printf("Commands (Stage 9 tier):\\n");',
    'printf("  init              [Beta]         Initialize a new project (creates vj.json)\\n");',
    'printf("  install, i        [Beta]         Install from staged vj_packages/ or VJPM_REGISTRY, reusing vj.lock when present\\n");',
    'printf("  add <package>     [Beta]         Add and install a dependency from staged vj_packages/ or VJPM_REGISTRY\\n");',
    'printf("  remove <package>  [Beta]         Remove a dependency; does not run package scripts\\n");',
    'printf("  update [package]  [experimental] Update dependencies only; does not run package scripts\\n");',
    'printf("  list, ls          [Beta]         List installed packages; read-only, no package scripts\\n");',
    'printf("  run <script>      [experimental] Run a package script\\n");',
    'printf("  outdated          [experimental] Check for outdated packages; no package scripts\\n");',
    'printf("  audit             [experimental] Check for security vulnerabilities; no package scripts\\n");',
    'printf("  cache clean       [experimental] Clean the package cache; no package scripts\\n");',
    'printf("  No current vjpm command is GA; the shipped command surface remains Beta/experimental only.\\n");',
]

REQUIRED_DOC_LINES = [
    "`src/package/vjpm.cpp` and `vjpm --help` are the Stage 9 command-tier owner for this auxiliary tool surface.",
    "No current `vjpm` command is GA; every shipped command is explicitly `Beta` or `experimental` until the package-manager truth/e2e items in the Stage 9 gate are closed.",
    "## Stage 9 Support Tiers",
    "| `init` | `Beta` | Dedicated CLI end-to-end tests cover `vjpm init -y` and `vjpm init --yes` manifest creation/defaults in `tests/package/test_vjpm.cpp`; still not promoted to GA because clean-machine package lifecycle proof is incomplete. |",
    "| `install` / `i` | `Beta` | Dedicated CLI tests cover no-dependency install, `--production` omitting `devDependencies`, and lockfile creation, with explicit Stage 9 lockfile semantics: graph-level reinstall fidelity and explicit `--frozen` behavior are documented below. |",
    "| `add` | `Beta` | Dedicated CLI end-to-end tests now cover `vjpm add`, `vjpm add -D`, and `vjpm add --dev` rewriting `vj.json` and installing the requested package through the real `vjpm` binary; the broader GA lifecycle/install story is still open. |",
    "| `remove` / `rm` | `Beta` | Dedicated CLI end-to-end tests cover shipped dependency removal and manifest rewrite through both `vjpm remove` and `vjpm rm`; the broader GA lifecycle/install story is still open. |",
    "| `list` / `ls` | `Beta` | Dedicated CLI end-to-end tests cover both `vjpm list` and `vjpm ls` reading installed package manifests from `vj_packages/`; broader package-manager GA scope remains open. |",
    "| `update` | `experimental` | Dedicated CLI end-to-end tests now cover reinstalling a claimed package through `vjpm update <package>`, and the lockfile/reproducibility behavior is explicit for reinstall baselines and drift checks. |",
    "| `run` | `experimental` | Dedicated CLI end-to-end tests cover `vjpm run <script>` dispatch from the project root; it remains experimental because broader lifecycle/script-contract promotion is still open. |",
    "| `outdated` | `experimental` | Dedicated CLI end-to-end tests cover the current no-dependency reporting lane; broader registry-metadata freshness claims remain out of scope. |",
    "| `audit` | `experimental` | Dedicated CLI end-to-end tests cover the current clean local audit-report lane; the broader vulnerability/registry security story remains provisional. |",
    "| `cache clean` | `experimental` | Dedicated CLI end-to-end tests cover cache-directory cleanup behavior; the command remains an experimental maintenance helper outside the GA package lifecycle. |",
    "Stage 9 support tier: `Beta`",
    "Stage 9 support tier: `experimental`",
]

REQUIRED_RELEASE_LINES = [
    "## Stage 9 VJPM Support Tiers",
    "Use this section as the single release-governance owner for the Stage 9 package-manager child",
    "`release support-tier inventory matches the shipped list/ls proof owners`.",
    "No current `vjpm` command is GA; the shipped command surface remains `Beta` / `experimental` only",
    "| `list` / `ls` | `Beta` | Dedicated CLI end-to-end tests cover both `vjpm list` and `vjpm ls` reading installed package manifests from `vj_packages/`; broader package-manager GA scope remains open. |",
    "Run `make check-release-vjpm-support-tiers` after editing `src/package/vjpm.cpp`,",
]

REQUIRED_CONTRIBUTING_LINES = [
    "- Run `make check-release-vjpm-support-tiers` after editing `src/package/vjpm.cpp`, `docs/features/package-manager.md`, `docs/project/RELEASE.md`, or contributor-facing wording about the current Stage 9 `vjpm` command tiers.",
    "- Treat `docs/project/RELEASE.md#stage-9-vjpm-support-tiers` as the canonical owner for the Stage 9 package-manager child `release support-tier inventory matches the shipped list/ls proof owners`: keep the shipped `vjpm` help tiers, the package-manager docs, and the dedicated `list` / `ls` proof owners aligned on the same Beta-versus-experimental inventory.",
]


def main() -> int:
    source_text = VJPM_CPP.read_text()
    doc_text = PACKAGE_DOC.read_text()
    release_text = RELEASE_DOC.read_text()
    contributing_text = CONTRIBUTING_DOC.read_text()
    failures: list[str] = []

    for line in REQUIRED_HELP_LINES:
        if line not in source_text:
            failures.append(f"missing vjpm Stage 9 help-tier line: {line}")

    for line in REQUIRED_DOC_LINES:
        if line not in doc_text:
            failures.append(f"missing package-manager support-tier doc line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        if line not in release_text:
            failures.append(f"missing release support-tier owner line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        if line not in contributing_text:
            failures.append(f"missing contributing support-tier line: {line}")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("vjpm Stage 9 support tiers match the shipped CLI help and package docs.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
