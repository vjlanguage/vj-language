# Stage12.1 Overview

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Goal

Close the remaining `vjblog` server-rendered architecture debt so the product is fully aligned to the intended MVC/MVP + VEJS rendering model:

- `model`: repositories, domain rules, services
- `view`: `.vejs` templates and partials
- `process/controller`: request parsing, auth, list state, redirects, page-request shaping, and render dispatch

The hard product rule for this stage is:

- first-party page/document rendering in `vjblog` must not live as inline HTML string assembly inside `.vj` route/controller code

## Why Stage12.1 Exists

Stage10 made `vjblog` product-grade.

Stage11 made repo-facing VJ naming more coherent.

The remaining gap is architectural convergence:

- large parts of `vjblog` already render through `vjblog/views/**/*.vejs`
- many handler and surface boundaries were already split into view-model, request-support, and execution-support owners
- but the MVC/MVP convergence is still not fully locked because some public execution/request owners are still shared too broadly, and the repo still needs an explicit anti-regression loop for preventing new inline page/document HTML assembly inside `.vj`

This stage exists to finish that convergence truthfully instead of stopping at "mostly migrated".

## Current State Snapshot

As of 2026-07-09:

- admin and public page families already have broad VEJS coverage under `vjblog/views/`
- the main remaining debt is no longer "move hundreds of inline templates out of handlers"
- the real remaining debt is:
  - shared request/execution owners that are still broader than the final MVC/MVP target
  - discovery/document surfaces whose fallback execution is still shared too centrally
  - markdown/system rendering helpers that still need clearer long-term boundaries
  - protection against owner drift or future reintroduction of inline page/document markup in `.vj`

## Stage12.1 Scope

This stage covers:

- `vjblog`
- VEJS/SSR owner boundaries used by `vjblog`
- request/execution support modules that still sit between controller/process and template/view ownership
- guardrails that keep `.vj` code from sliding back into inline page/document string rendering

This stage does not reopen unrelated product work unless it is required to finish the MVC/MVP rendering split correctly.

## Stage12.1 Canonical Queue

Use this queue document as the active work list:

- [stage12-1-vjblog-mvc-vejs-convergence.md](stage12-1-vjblog-mvc-vejs-convergence.md)

Use this loop contract for repeated execution:

- [stage12-1-loop-engineering.md](stage12-1-loop-engineering.md)
