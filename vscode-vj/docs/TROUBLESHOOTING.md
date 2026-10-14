# VJ Language Extension Troubleshooting

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

This guide matches the currently shipped VS Code extension layout and debug/runtime contract.

## Packaged Extension Layout

The packaged VSIX ships bundled runtime artifacts, not a source tree with unpacked runtime dependencies.

Expected packaged surfaces:

- `dist/extension.js`
- `dist/debug/*`
- `bin/vjls`
- `lib/libvj_core.*`
- `package.json`, `README.md`, `CHANGELOG.md`, `docs/*`, grammars, snippets, and icons

The language server is a bundled native C++20 `vjls` executable launched over
stdio; the debug adapter ships from `dist/debug/*`.

## Common Checks

### Extension activates but language features do not appear

1. Open a real `.vj` file so the `onLanguage:vj` activation event fires.
2. Check `View -> Output` and choose `VJ Language`.
3. Run `VJ: Restart VJ Language Server`.
4. Rebuild the extension if the output indicates stale local artifacts:

```bash
cd vscode-vj
npm run compile
```

### Packaged VSIX does not behave like the development host

Rebuild the shipped artifact and inspect the included files:

```bash
cd vscode-vj
npm run package
unzip -l vj-language-$(node -p "require('./package.json').version").vsix
```

The VSIX should include bundled `dist/extension.js`, `dist/debug/*`, `bin/vjls`, and `lib/libvj_core.*`.

### Debug launch fails because `vj` cannot be found

The debugger launches the real VJ runtime with:

```text
vj debug <program>
```

Binary resolution order is:

1. `vj.compiler.path` from VS Code settings
2. Workspace build outputs such as `$VJ_ARTIFACT_ROOT/bin/vj`, `build/vj`, `bin/vj`, or `v/bin/vj`
3. `vj` from `PATH`

If debug launch cannot find the compiler/runtime, set the path explicitly:

```json
{
  "vj.compiler.path": "/absolute/path/to/vj"
}
```

### Debug launch starts but the wrong program path is used

The shipped launch configuration expects `program` to resolve to a real `.vj` file. The default launch config is `${file}` and `cwd` defaults to `${workspaceFolder}`.

If the active file is not a VJ file, or the workspace folder is missing, open the target `.vj` file directly and retry the launch.

### Breakpoints or stepping controls look limited

That is expected in the shipped debugger surface.

- Supported: launch, stop on entry, continue, pause, line breakpoints with
  conditions / hit counts, step over / step in / step out, exception
  breakpoints, Variables-panel set-variable, and data breakpoints
  (value-change watchpoints)
- Function breakpoints: use the function name as declared (`helper`), not a
  qualified path; rebuild `vj` after pulling debugger entry-matching fixes

See `docs/KNOWN_LIMITATIONS.md` for the authoritative current gaps.

## Local Verification Commands

### Build extension bundles

```bash
cd vscode-vj
npm run compile
```

### Build and package the shipped VSIX

```bash
cd vscode-vj
npm run package
```

### Force-install the local VSIX into VS Code

```bash
cd vscode-vj
npm run vs:local
```

This is the documented local install and local upgrade path for VS Code. The script rebuilds the package, emits `vj-language-<version>.vsix`, and replaces any existing local copy with `code --install-extension ... --force`.

### Force-install the local VSIX into Cursor

```bash
cd vscode-vj
npm run cursor:local
```

This is the documented local install and local upgrade path for Cursor. The script uses `cursor --install-extension ... --force` to replace an existing local copy with the newly packaged VSIX.

## Release Sanity Check

Before publishing, verify all of the following are true:

1. `npm run package` succeeds.
2. The VSIX includes bundled `dist/debug/*`, `bin/vjls`, and `lib/libvj_core.*`.
3. A local install from the VSIX succeeds.
4. Debug launch works when `vj.compiler.path` or a workspace `vj` binary is available.
