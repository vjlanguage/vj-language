# VEJS Template for Visual Studio Code

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../docs/design/vj-current-state-2026-10-02.md) for current entry points.

Commercial-grade editor support for `VEJS` server-side templates used by `vjexpress` and `vjblog`.

Canonical extension: `.vejs`
Compatibility extension: `.vjes`

## What This Extension Ships

- Dedicated `.vejs` language mode
- Compatibility association for legacy `.vjes` files
- Dedicated file icon contribution for both `.vejs` and `.vjes`
- HTML + VEJS mixed syntax highlighting
- Embedded VJ highlighting inside:
  - `<% ... %>`
  - `<%= ... %>`
  - `<%- ... %>`
- Snippets for common SSR template flows
- Product separation from `VJ Language` while staying ecosystem-compatible

## Why This Is Separate From `VJ Language`

`VJ Language` owns `.vj` source editing, LSP, diagnostics, debugging, and formatting.

`VEJS Template` owns the template authoring surface:

- page shells
- includes
- view partials
- template loops and conditionals
- escaped vs raw output boundaries

This keeps the product line clean and lets template tooling evolve on its own release cycle.

## Current Scope

This first release intentionally focuses on the commercial MVP:

- strong file association for `.vejs` and `.vjes`
- matching VEJS file icons in the Explorer after window reload
- reliable mixed highlighting
- starter snippets for real SSR work

Follow-up releases can add:

- include path completion
- layout/partial navigation
- template diagnostics
- view-model awareness
- template formatting

## Dependency Model

This extension depends on the `VJ Language` extension so embedded VJ template expressions reuse the canonical VJ grammar.

## Supported Template Forms

```vejs
<section class="hero">
  <h1><%= page.title %></h1>
  <% if page.showSubtitle %>
    <p><%= page.subtitle %></p>
  <% end %>
  <% include "partials/card" %>
</section>
```

## Local Development

```bash
cd vscode-vejs
npm install
npm run test
npm run package
```

## Packaging

```bash
cd vscode-vejs
npm run package
```

The generated VSIX will be named:

```text
vejs-template-<version>.vsix
```

## Local Install Verification

```bash
cd vscode-vejs
npm run vs:local
```

This rebuilds, packages, and force-installs the local VSIX into VS Code.

After installing or upgrading the extension, run `Developer: Reload Window` once so file associations and Explorer icons refresh immediately.

Acceptance checklist after reload:

- `.vejs` opens in `VEJS` language mode
- `.vjes` opens in `VEJS` language mode
- `.vejs` shows the VEJS file icon in Explorer
- `.vjes` shows the same VEJS file icon instead of the generic text icon

Latest live workspace acceptance on 2026-07-09:

- the local VSIX install was confirmed working in a real editor session
- `.vj` kept its expected VJ icon
- `.vejs` kept its expected VEJS icon
- `.vjes` no longer showed the generic text icon
- `.vjes` matched the same VEJS Explorer icon contract as `.vejs`
- final operator acceptance: the workspace is now fully normal again
- final user confirmation: the current local environment is already back to the intended healthy state

Incident close-out:

- only `.vjes` regressed; `.vj` and `.vejs` remained correct
- the root cause was extension contribution metadata ownership, not parser or grammar behavior
- the durable rule is shared `vejs` language-plus-icon ownership for both `.vejs` and `.vjes`
- the issue is now considered closed for this build because local VSIX reinstall, window reload, and live Explorer confirmation all passed
- latest user acceptance confirmed the environment is already normal again, so no extra mitigation or editor override is part of the fix

If `.vj` still looks correct but `.vjes` shows a generic text icon, treat that as an Explorer presentation or extension metadata problem, not a VJ parser problem. The first recovery path is still:

1. reinstall the local VSIX
2. run `Developer: Reload Window`
3. reopen the affected `.vjes` file if the icon view still looks stale

## Docs

- [Troubleshooting](./docs/TROUBLESHOOTING.md)
- [Known Limitations](./docs/KNOWN_LIMITATIONS.md)
- [`.vjes` icon association fix note](./docs/VJES_ICON_ASSOCIATION_FIX.md)
- [Workspace completion report](../docs/completed/vscode-vejs-vjes-icon-association-fix.md)
