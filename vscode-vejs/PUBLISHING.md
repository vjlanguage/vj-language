# Publishing VEJS Template

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Local Validation

```bash
cd vscode-vejs
npm install
npm run test
npm run package
```

## Local Install

```bash
cd vscode-vejs
npm run vs:local
```

## Cursor Local Install

```bash
cd vscode-vejs
npm run cursor:local
```

## Marketplace Publish

```bash
cd vscode-vejs
npm run publish
```

## Product Positioning

- `VJ Language` stays focused on `.vj`
- `VEJS Template` stays focused on `.vejs`
- publish both as separate marketplace products
- keep naming, docs, screenshots, and release notes distinct
