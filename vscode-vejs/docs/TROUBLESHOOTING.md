# Troubleshooting

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## `.vejs` files open as plain text

Check that:

- the `VEJS Template` extension is installed
- the current window has the extension enabled
- the file really ends with `.vejs`

Legacy `.vjes` files are also supported and should open in `VEJS` language mode.

## `.vejs` or `.vjes` shows a plain text file icon

Check that:

- the `VEJS Template` extension is installed
- the current window has reloaded after install or upgrade
- the language contribution still declares the shared icon in `package.json`

Important distinction:

- if the file opens in `VEJS`, language association is already working
- if the Explorer icon is still plain text, the remaining problem is icon metadata or a stale window state, not grammar ownership

Fix flow:

1. Reinstall or upgrade the extension with `npm run vs:local`
2. Run `Developer: Reload Window`
3. Close and reopen the affected `.vejs` or `.vjes` file if the Explorer icon still looks stale

Root cause from the first product build:

- language association alone was not enough
- the `vejs` language contribution also needed an explicit `icon` entry, matching the shipped `VJ Language` file icon pattern

Latest live confirmation on 2026-07-09:

- `.vj` remained correct
- `.vejs` remained correct
- `.vjes` returned to the same VEJS Explorer icon as `.vejs` after local plugin reinstall and window reload
- final user confirmation recorded the live workspace as already back to normal, so this incident is closed for the current local build

Resolution summary for this defect:

- symptom: `.vjes` showed the generic plain-text file icon while `.vj` and `.vejs` were already correct
- root cause: incomplete ownership in the VS Code extension contribution metadata, not a parser or grammar bug
- correct fix: keep `.vejs` and `.vjes` on the same `vejs` language contribution and attach the shared `icon` metadata there
- final acceptance: the rebuilt local plugin was reinstalled, the window reloaded, and `.vjes` now matches the same VEJS Explorer icon contract as `.vejs`
- current operational state: if your workspace already shows `.vjes` with the VEJS icon again, no further action is required for this incident

## Embedded VJ tokens are not highlighted well

Check that:

- `VJ Language` is installed and enabled
- the VEJS file is opened in `VEJS` language mode

## Local install does not update

Use the local reinstall command:

```bash
cd vscode-vejs
npm run vs:local
```

For Cursor:

```bash
cd vscode-vejs
npm run cursor:local
```

## Packaging fails

Run the standard local validation flow:

```bash
cd vscode-vejs
npm install
npm run test
npm run package
```

If packaging still fails, inspect:

- `package.json`
- `.vscodeignore`
- `syntaxes/vejs.tmLanguage.json`
- `snippets/vejs.code-snippets`

Also verify:

- the `vejs` language contribution includes both `.vejs` and `.vjes`
- the same contribution declares `icon.light` and `icon.dark`
