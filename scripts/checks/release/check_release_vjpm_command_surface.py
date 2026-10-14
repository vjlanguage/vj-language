#!/usr/bin/env python3
"""Lock the documented Stage 9 vjpm command surface to the shipped CLI inventory."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
VJPM_CPP = ROOT / "src/package/vjpm.cpp"
PACKAGE_DOC = ROOT / "docs/features/package-manager.md"
BUILD_GRAPH_FILES = (
    ROOT / "build.zig",
    ROOT / "build/tests/semantic.zig",
)

SUPPORTED_HELP_LINES = [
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
    'printf("  help              Show this help message\\n");',
    'printf("\\nStage 9 support-tier note:\\n");',
    'printf("  No current vjpm command is GA; the shipped command surface remains Beta/experimental only.\\n");',
    'printf("  vjpm itself remains a source/dev-install-only auxiliary tool; Stage 9 public install stays on\\n");',
    'printf("  the unpacked release bundle\'s bin/vj path instead of package-manager onboarding.\\n");',
    'printf("  Final Stage 9 GA decision: public onboarding stays on the release bundle path, and the first\\n");',
    'printf("  shipped public package-distribution lane may be an explicit npm-style transition path.\\n");',
    'printf("  A VJ-owned public registry remains later ecosystem work, not a first-GA requirement.\\n");',
    'printf("  Without a shipped public package-distribution lane, this package-manager lane remains a Beta/manual source contract,\\n");',
    'printf("  and it does not by itself close the GA distribution gate.\\n");',
    'printf("\\nRegistry/public-package surfaces still not shipped at Stage 9:\\n");',
    'printf("  publish remains limited to the focused VJPM_REGISTRY=file://... validation lane,\\n");',
    'printf("  not a shipped default-onboarding or public package-distribution command.\\n");',
    'printf("  search, info, login, config\\n");',
    'printf("  global package installation via -g/--global\\n");',
    'printf("  registry/private-package CLI flows that depend on those commands\\n");',
    'printf("  Each dependency must already exist under vj_packages/<name> or a configured\\n");',
    'printf("  %s=file://... registry source.\\n", VJPM_REGISTRY_ENV);',
    'printf("  install/add/update only read from those shipped sources; there is no authenticated\\n");',
    'printf("  remote/private package-source CLI path yet.\\n");',
    'printf("  Missing dependencies fail closed; vjpm does not synthesize placeholder packages.\\n");',
    'printf("  Non-file VJPM_REGISTRY values fail closed instead of pretending a remote/auth registry\\n");',
    'printf("  workflow exists.\\n");',
    'printf("  vjpm add demo-pkg@1.2.3                  # Add a dependency that already exists in a staged/manual source\\n");',
    'printf("  vjpm add -D demo-dev-tool@0.4.0          # Add a dev dependency from the same shipped source contract\\n");',
    'printf("  VJPM_REGISTRY=file:///tmp/vj-registry \\\\\\n");',
    'printf("    vjpm install                           # Install from the configured file-backed registry\\n");',
    'printf("  vjpm install                             # Install only when dependencies are already staged under vj_packages/\\n");',
    'printf("  vjpm run test                # Run test script\\n");',
]

SUPPORTED_DOC_HEADINGS = [
    "### `vjpm init`",
    "### `vjpm install`",
    "### `vjpm add <package>`",
    "### `vjpm remove <package>`",
    "### `vjpm update [package]`",
    "### `vjpm list`",
    "### `vjpm run <script>`",
    "### `vjpm outdated`",
    "### `vjpm audit`",
    "### `vjpm cache clean`",
]

REQUIRED_DOC_LINES = [
    "At Stage 9, the implemented CLI inventory is limited to the commands wired in `src/package/vjpm.cpp`:",
    "The shipped `vjpm --help` output now mirrors the same manual-source contract so the CLI surface and package docs stay on one truth source.",
    "At Stage 9, this is not a turnkey public-registry flow.",
    "Package-name examples below are illustrative only; they are not promises of a live public",
    "Until a broader registry story ships, that means the package-manager lane remains Beta/manual only",
    "and does not by itself close the GA distribution gate.",
    "VJPM_REGISTRY=file:///absolute/path/to/vj-registry vjpm install",
    "vjpm add demo-pkg@1.2.3",
    "vjpm add -D demo-dev-tool@0.4.0",
    "## Not In The Current CLI Inventory",
    "The shipped `vjpm --help` output mirrors this exact not-shipped list so the auxiliary-tool CLI and package docs stay on the same truth surface.",
    "- `publish`",
    "- `search`",
    "- `info`",
    "- `login`",
    "- `config`",
    "- global package installation via `-g` / `--global`",
    "- custom registry configuration from the CLI",
    "- private-package flows that depend on unsupported CLI registry/config commands",
]

REQUIRED_BUILD_SNIPPETS = [
    'const vjpm_run_step = b.step("vjpm",',
    'const install_vjpm_artifact = b.addInstallArtifact(vjpm_exe, .{});',
]

FORBIDDEN_SOURCE_SNIPPETS = [
    'printf("  publish           Publish package to registry\\n");',
    'printf("  search <query>    Search for packages\\n");',
    'printf("  info <package>    Show package information\\n");',
    'printf("  -g, --global      Install globally\\n");',
]

FORBIDDEN_DOC_SNIPPETS = [
    "### `vjpm publish`",
    "### `vjpm search <query>`",
    "### `vjpm info <package>`",
    "vjpm login",
    "vjpm config set registry",
    "vjpm add -g",
    "vjpm add lodash",
    "vjpm add -D jest",
    '"lodash": "^4.17.0"',
    '"axios": ">=1.0.0 <2.0.0"',
    '"test-framework": "~2.0.0"',
    "prepublish",
    "postpublish",
]


def main() -> int:
    source_text = VJPM_CPP.read_text()
    doc_text = PACKAGE_DOC.read_text()
    build_text = "\n".join(path.read_text() for path in BUILD_GRAPH_FILES)
    failures: list[str] = []

    for line in SUPPORTED_HELP_LINES:
        if line not in source_text:
            failures.append(f"missing vjpm help line: {line}")

    for heading in SUPPORTED_DOC_HEADINGS:
        if heading not in doc_text:
            failures.append(f"missing package doc heading: {heading}")

    for line in REQUIRED_DOC_LINES:
        if line not in doc_text:
            failures.append(f"missing package doc inventory line: {line}")

    for snippet in REQUIRED_BUILD_SNIPPETS:
        if snippet not in build_text:
            failures.append(f"missing focused vjpm build lane snippet: {snippet}")

    for snippet in FORBIDDEN_SOURCE_SNIPPETS:
        if snippet in source_text:
            failures.append(f"stale unsupported vjpm help claim still present: {snippet}")

    for snippet in FORBIDDEN_DOC_SNIPPETS:
        if snippet in doc_text:
            failures.append(f"stale unsupported package doc claim still present: {snippet}")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("vjpm Stage 9 command surface matches the shipped CLI inventory.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
