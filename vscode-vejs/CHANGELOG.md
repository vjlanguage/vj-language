# Changelog

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Unreleased

- Closed the legacy `.vjes` Explorer icon defect after live local-plugin verification on 2026-07-09.
- Confirmed the final surface contract in a real editor session: `.vj` stayed correct, `.vejs` stayed correct, and `.vjes` now shows the same VEJS icon instead of the generic plain-text icon.
- Recorded the root cause boundary clearly: this was extension contribution metadata ownership, not a parser, grammar, or syntax-highlighting problem.
- Recorded final close-out acceptance: the current local environment is back to normal with no extra workaround settings.
- Captured one more operator confirmation after local reinstall/use: the fix held, `.vjes` stayed on the VEJS file icon, and the issue is closed.
- Recorded final user-side acceptance: the active workspace is now normal in real use, so this incident is fully closed unless a later package build regresses it.

## 0.1.0

- Initial standalone VEJS extension scaffold
- Added dedicated `.vejs` language registration
- Added compatibility registration for legacy `.vjes` files
- Added explicit VEJS Explorer file icon contribution for `.vejs` and `.vjes`
- Added HTML + VEJS mixed TextMate grammar
- Added starter snippets for includes, loops, and output tags
- Added packaging scripts for local install and VSIX distribution
- Added regression coverage for `.vjes` language association and shared file icon metadata
