# VJ Language Demos

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

**Truth-Source Status**: Below-GA public demo lane.

These demos remain public reference material and must not be treated as the default GA onboarding path for the current release line even though the runnable demo files and local helper names are now camelCase-first.

For current GA-facing onboarding, start with:

- `examples/tutorial/**` for the language first path
- `examples/express/**` for the GA Express onboarding set
- `docs/project/RELEASE.md` for the current release-owned support boundary

This directory is still useful for broader product storytelling, experiments, and multi-surface reference material, but any future promotion back into GA onboarding still needs an explicit release-owned promotion decision.

## Representative demos

- `hello.vj` - basic language showcase
- `httpServer.vj` - low-level network server demo
- `expressDemo.vj` - original Express demo kept outside the GA onboarding path
- `calculator/` - multi-file module-system demo
