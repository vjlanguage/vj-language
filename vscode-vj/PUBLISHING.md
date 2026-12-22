# Publishing VJ Language Extension to VS Code Marketplace

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.

This guide documents the real publish flow for the shipped `vscode-vj` extension. It is intentionally tied to the current package structure in this repository, not a generic VS Code extension template.

The platform VSIX includes the TypeScript language server and a standalone
`vjfmt` built for the packaging host. Native `vjls` is a separately configured executable.

## GitHub Actions release workflow

Run **VS Code extension distribution** with the `candidate` channel to stage
the macOS ARM64, Linux ARM64, and Linux x64 VSIXs. Each native runner builds
its target archive, checks its package identity and platform, and installs the
archive into a fresh VS Code profile outside the checkout. The smoke test uses
a matching Rust release built from the same commit. Download the candidate
archives with their source commit, editor version, extension version, and smoke
report from the workflow run.

For Marketplace release, dispatch the same workflow with `marketplace` on the
tag `vscode-vj-v<extension-version>` and supply the full frozen source commit.
The runner validates the tag and commit and runs all target checks. The
`vscode-marketplace` GitHub environment owns the `VSCE_PAT` secret and can
require reviewer approval before the publish job. The publish job uploads the
verified archives from that run and does not rebuild them.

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
npm ci
npm --prefix server ci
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

1. Select the VSIX target for the current macOS or Linux host.
2. Run the prepublish script to compile the TypeScript server, build and stage
   standalone `vjfmt`, and bundle the extension.
3. Package the host-specific VSIX with `vsce`.

Use `npm run package -- --out vj-language-<version>.vsix` to specify the output path.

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

The archive must contain executable `extension/bin/vjfmt` and exclude native
`vjls` and shared `libvj_core` libraries.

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

Use the GitHub Actions release workflow above. For an authorized manual upload,
pass the exact verified platform archives to `npx vsce publish --packagePath`.

## After publish

1. Wait for marketplace indexing
2. Verify the listing at `https://marketplace.visualstudio.com/items?itemName=vj-lang.vj-language`
3. Confirm the marketplace page still matches the shipped README, changelog, version, and documented feature scope

## NPM script reference

| Script | Purpose |
|--------|---------|
| `npm run package` | Build the extension and standalone formatter and create a target VSIX |
| `npm run publish` | Build and publish directly through `vsce` on the current host |
| `npm run vs:local` | Rebuild, package, and force-install the VSIX into VS Code |
| `npm run cursor:local` | Rebuild, package, and force-install the VSIX into Cursor |
| `npm run compile` | TypeScript project build used for local development checks |
| `npm run prepare:vjls` | Build and stage the standalone formatter before packaging |

## Troubleshooting

### PAT login fails

- confirm the token is still valid
- confirm the token includes `Marketplace -> Manage`
- confirm you logged into the expected publisher `vj-lang`

### Packaged VSIX is missing runtime files

- rerun `npm run package`
- inspect `.vscodeignore`
- confirm `dist/**`, `dist/debug/**`, and `server/dist/**` are present
- confirm `bin/vjfmt` is executable and native `vjls` is configured separately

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
