# Known Limitations

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

This document describes the current shipped scope of the standalone `VEJS Template` extension.

## Current Scope

- `.vejs` file association
- compatibility `.vjes` file association
- mixed HTML + VEJS tag highlighting
- embedded VJ grammar reuse inside server-side tags
- starter snippets
- lightweight activation command

## Not Shipped Yet

- template-aware IntelliSense for include paths
- navigation from `<% include "..." %>` to target file
- unmatched block diagnostics for `<% if %>` / `<% for %>` / `<% end %>`
- view-model field completion
- formatter integration
- semantic token classification beyond TextMate grammar support

## Dependency Note

The extension declares a dependency on `VJ Language` so embedded `vj` expressions inside VEJS tags can reuse the canonical VJ grammar surface. If the VJ extension is missing or disabled, VEJS still opens, but embedded VJ tokenization may degrade.
