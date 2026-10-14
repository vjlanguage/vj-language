# Stage 10 Overview

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Stage 10 shifts the product focus from Stage 9 Express/GA closure to three product-grade delivery tracks:

1. `vscode-vj`
2. `vjblog`
3. `website`

The goal is not broad exploration. The goal is to close the smallest product-critical checkbox, one at a time, until each track is publishable.

## Product Rules

- Work only from already-written Stage 10 checkboxes.
- The active item must be the exact text of the smallest unchecked checkbox.
- Keep one active item until it is actually complete.
- Prefer root-cause fixes in `VJ Language C++ source-layer` and language tooling first when the failure comes from compiler, formatter, diagnostics, symbol resolution, or runtime behavior.
- Do not use compatibility shims or workaround patches just to make a product surface look complete.
- `website` work must not get ahead of the real underlying product truth of `vscode-vj` or `vjblog`.
- A turn is successful only when it advances one exact checkbox and records the result.

## Queue Order

1. [stage10-vscode-vj.md](stage10-vscode-vj.md)
2. [stage10-vjblog.md](stage10-vjblog.md)
3. [stage10-website.md](stage10-website.md)

## Delivery Strategy

- `vscode-vj` goes first because it is the fastest developer-facing product surface to reach publishable quality.
- `vjblog` goes second because it proves VJ can deliver a real application stack.
- `website` goes third as the public distribution and presentation layer that must reflect the real state of the other two products.

## Completion Signal

When every checkbox across the three Stage 10 track documents is complete, the automation output must emit exactly one standalone line:

`STAGE10_COMPLETE`
