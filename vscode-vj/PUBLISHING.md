# Publishing VJ Language Extension to VS Code Marketplace

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../docs/design/vj-current-state-2026-10-02.md) for current entry points.

This guide documents the real publish flow for the shipped `vscode-vj` extension. It is intentionally tied to the current package structure in this repository, not a generic VS Code extension template.

The VSIX is TypeScript-only. Native `vjls` and `vjfmt` are optional external
executables selected through user configuration; `libvj_core` is never shipped
inside the VSIX.

## Real extension structure

The publish path is driven by the `vscode-vj/` root package plus bundled runtime artifacts:

- `package.json`: marketplace metadata, activation events, debugger contribution, and publish scripts
- `README.md`: marketplace-facing product description
- `CHANGELOG.md`: release notes shipped inside the VSIX
- `images/icon.png`: marketplace icon referenced by `package.json`
- `dist/extension.js`: bundled extension entrypoint
- `dist/debug/*`: bundled debug adapter/session/runtime files
- `docs/KNOWN_LIMITATIONS.md` and `docs/TROUBLESHOOTING.md`: shipped support docs included in the VSIX

Files such as `src/**`, TypeScript build metadata, and development scripts are
excluded by `.vscodeignore` and must stay out of the shipped package.

## Prerequisites

### 1. Create or access the Marketplace publisher

The current package metadata expects this publisher:

- `publisher`: `vj-lang`
- marketplace id: `vj-lang.vj-language`

Create or verify it at [VS Code Marketplace Publisher Management](https://marketplace.visualstudio.com/manage).

### 2. Create a Personal Access Token

Use Azure DevOps to create a PAT with Marketplace manage scope:

1. Go to [Azure DevOps](https://dev.azure.com/)
2. Open **Personal access tokens**
3. Create a token with **Marketplace -> Manage**
4. Copy the token immediately

### 3. Install dependencies

Local project scripts are the source of truth. A global `vsce` install is optional.

```bash
cd /path/to/vscode-vj
npm install
```

## Real publish checklist

### Step 1: Align release metadata before packaging

Update the shipped version and release text in the extension root:

- `package.json` -> `version`
- `CHANGELOG.md` -> release notes for that exact version
- `README.md` / docs if the shipped feature surface changed

Use semantic versioning for the extension package:

- `major`: breaking product or compatibility shift
- `minor`: new supported feature surface
- `patch`: bug fix or doc-only release within the same supported surface

### Step 2: Authenticate `vsce`

```bash
npx vsce login vj-lang
```

Enter the PAT when prompted.

### Step 3: Build the exact shipped package

```bash
npm run package
```

This is the canonical packaging path. It runs the same structure the publish flow depends on:

1. `npm run prepare:vjls` (removes stale native payloads)
2. `node esbuild.js --production`
3. `vsce package`

Expected output:

- `vj-language-<version>.vsix`

### Step 4: Verify the VSIX matches the real runtime structure

Inspect the generated archive:

```bash
unzip -l vj-language-$(node -p "require('./package.json').version").vsix
```

Confirm it includes at least these shipped paths:

- `extension/package.json`
- `extension/readme.md`
- `extension/changelog.md`
- `extension/dist/extension.js`
- `extension/dist/debug/vjDebugAdapter.js`
- `extension/dist/debug/vjDebugRuntime.js`
- the TypeScript server runtime under `extension/server/dist/`

The archive must not contain `extension/bin/vjls`, `extension/bin/vjfmt`,
`extension/lib/libvj_core.dylib`, or `extension/lib/libvj_core.so`.

Confirm it does not rely on unpacked development-only inputs such as:

- `extension/src/**`
- development-only source and dependency trees

The current package boundary also requires these development-only trees to be
absent:

- `extension/vj_packages/**`
- `extension/scripts/**`

The verified `0.2.27` package contained 28 files and 227.3 KB. Treat any test
file, placeholder package, source tree, or packaging script in a new VSIX as a
release failure, not as harmless extra content.

### Step 5: Verify local install / upgrade path

Install the generated VSIX into VS Code:

```bash
npm run vs:local
```

This is also the real local upgrade path. It rebuilds the package and force-installs `vj-language-<version>.vsix` over the currently installed local copy.

For Cursor, use:

```bash
npm run cursor:local
```

### Step 6: Verify runtime prerequisites before publish

The shipped debug adapter launches the real VJ runtime with `vj debug <program>`. Before publishing, confirm the debugger can resolve a compiler/runtime from one of these locations:

1. `vj.compiler.path`
2. workspace binaries such as `$VJ_ARTIFACT_ROOT/bin/vj`, `build/vj`, `bin/vj`, or `v/bin/vj`
3. `PATH`

### Step 7: Publish the already-verified package

```bash
npm run publish
```

Equivalent direct command:

```bash
npx vsce publish
```

If the version bump should be applied by `vsce` itself:

```bash
npx vsce publish patch
npx vsce publish minor
npx vsce publish major
```

## After publish

1. Wait for marketplace indexing
2. Verify the listing at `https://marketplace.visualstudio.com/items?itemName=vj-lang.vj-language`
3. Confirm the marketplace page still matches the shipped README, changelog, version, and documented feature scope

## NPM script reference

| Script | Purpose |
|--------|---------|
| `npm run package` | Build the TypeScript extension/debug artifacts and create the native-free VSIX |
| `npm run publish` | Run the production bundle path and publish through `vsce` |
| `npm run vs:local` | Rebuild, package, and force-install the VSIX into VS Code |
| `npm run cursor:local` | Rebuild, package, and force-install the VSIX into Cursor |
| `npm run compile` | TypeScript project build used for local development checks |
| `npm run prepare:vjls` | Remove stale native payloads before packaging |

## Troubleshooting

### PAT login fails

- confirm the token is still valid
- confirm the token includes `Marketplace -> Manage`
- confirm you logged into the expected publisher `vj-lang`

### Packaged VSIX is missing runtime files

- rerun `npm run package`
- inspect `.vscodeignore`
- confirm `dist/**`, `dist/debug/**`, and `server/dist/**` are present
- confirm `bin/**` and `lib/**` are absent; native `vjls`/`vjfmt` are configured separately

### Local install does not replace the prior build

- use `npm run vs:local` or `npm run cursor:local`
- these commands pass `--force` and are the supported local upgrade path

## Unpublish

To remove a published extension version:

```bash
npx vsce unpublish vj-lang.vj-language
```

This is irreversible for the marketplace listing state.

## Resources

- [VS Code Publishing Extensions](https://code.visualstudio.com/api/working-with-extensions/publishing-extension)
- [vsce Documentation](https://github.com/microsoft/vscode-vsce)
- [Marketplace Publisher Portal](https://marketplace.visualstudio.com/manage)
