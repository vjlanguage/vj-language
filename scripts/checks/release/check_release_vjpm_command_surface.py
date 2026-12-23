#!/usr/bin/env python3
"""Lock the documented Stage 9 vjpm command surface to the shipped CLI inventory."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
VJPM_CPP = ROOT / "src/package/vjpm.cpp"
PACKAGE_DOC = ROOT / "docs/features/package-manager.md"
BUILD_GRAPH_FILES = (
    ROOT / "build/tools.zig",
)

SUPPORTED_HELP_LINES = [
    'printf("Commands (Stage 9 tier):\\n");',
    'printf("  init              [Beta]         Initialize a new project (creates vj.json)\\n");',
    'printf("  install, i        [Beta]         Install legacy packages or resolve a v1 workspace path graph\\n");',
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
    'vjpm is bundled with the VJ release for local package and workspace installation.',
    'Online registry installation and third-party publishing are not supported yet.',
    'printf("\\nRegistry/public-package surfaces still not shipped at Stage 9:\\n");',
    'printf("  publish remains limited to the focused VJPM_REGISTRY=file://... validation lane,\\n");',
    'printf("  not a shipped default-onboarding or public package-distribution command.\\n");',
    'printf("  search, info, login, config\\n");',
    'printf("  global package installation via -g/--global\\n");',
    'printf("  registry/private-package CLI flows that depend on those commands\\n");',
    'printf("  Legacy unversioned manifests install from vj_packages/<name> or a configured\\n");',
    'printf("  A v1 workspace root can run install or install --frozen with declared members\\n");',
    'printf("  Workspace install writes one root vj.lock and does not copy member packages.\\n");',
    'printf("  Missing dependencies fail closed; vjpm does not synthesize placeholder packages.\\n");',
    'printf("  Non-file VJPM_REGISTRY values fail closed instead of pretending a remote/auth registry\\n");',
    'printf("  workflow exists.\\n");',
    'printf("  vjpm add demo-pkg@1.2.3                  # Add a dependency that already exists in a staged/manual source\\n");',
    'printf("  vjpm add -D demo-dev-tool@0.4.0          # Add a dev dependency from the same shipped source contract\\n");',
    'printf("  VJPM_REGISTRY=file:///tmp/vj-registry \\\\\\n");',
    'printf("    vjpm install                           # Install from the configured file-backed registry\\n");',
    'printf("  vjpm install                             # Install legacy staged packages or resolve a v1 workspace\\n");',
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
    "Legacy unversioned `vj.json` manifests install packages staged under `vj_packages/<name>`",
    "A schema-marked v1 workspace root supports `vjpm install`",
    "remote registry installs are not supported",
    "VJPM_REGISTRY=file:///absolute/path/to/vj-registry vjpm install",
    "vjpm add demo-pkg@1.2.3",
    "vjpm add -D demo-dev-tool@0.4.0",
    "## Not In The Current CLI Inventory",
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
    'addToolStep(b, "vjpm", "Build the VJ package manager", vjpm);',
    'b.fmt("{s}/bin/vjpm", .{sub}),',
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
