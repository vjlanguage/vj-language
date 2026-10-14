# Stage 10 Loop Engineering

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose

This loop exists to close Stage 10 product checkboxes for:

1. `vscode-vj`
2. `vjblog`
3. `website`

The loop must keep the work small, truthful, and product-oriented.

## Non-Negotiable Rules

- Read these four files before every turn:
  - [stage10-overview.md](stage10-overview.md)
  - [stage10-vscode-vj.md](stage10-vscode-vj.md)
  - [stage10-vjblog.md](stage10-vjblog.md)
  - [stage10-website.md](stage10-website.md)
- Work from the exact smallest unchecked checkbox only.
- Keep the same item active until it is complete.
- Check `VJ Language C++ source-layer root cause` first when the failure or limitation comes from compiler, runtime, formatter, diagnostics, symbol resolution, module resolution, or debug/runtime behavior.
- Do not hide language/tooling defects behind plugin-layer or app-layer workaround code.
- `website` work must stay subordinate to the real product truth of `vscode-vj` and `vjblog`.
- One successful turn means: one checkbox advanced, one focused verification step, one docs/state update, one commit.

## Completion Signal

When every Stage 10 checkbox across the three track documents is closed, emit exactly one standalone line:

`STAGE10_COMPLETE`
