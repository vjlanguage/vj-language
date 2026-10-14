# Stage 11 Loop Engineering

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose

This loop exists to close Stage 11 whole-surface camelCase convergence for:

1. `stdlib`
2. `stdlib/express`
3. `vjblog`
4. public examples
5. canonical tests
6. naming gates and docs snippets

The loop must keep the work small, truthful, and naming-convergence oriented.

## Non-Negotiable Rules

- Read these three files before every turn:
  - [stage11-overview.md](stage11-overview.md)
  - [stage11-vj-camelcase-convergence.md](stage11-vj-camelcase-convergence.md)
  - [stage9-vj-camelcase-migration.md](stage9-vj-camelcase-migration.md)
- Work from the exact smallest unchecked checkbox only.
- Keep the same item active until it is complete.
- Check `VJ Language C++ source-layer root cause` first when the blocker is really in parser behavior, module resolution, formatter/linter behavior, diagnostics, import resolution, runtime symbol loading, or other language/tooling ownership.
- Do not hide language/tooling naming defects behind alias exports, wrapper helpers, duplicate module surfaces, or docs-only wording patches.
- `stdlib/express` and `vjblog` are first-class Stage 11 product surfaces, not exceptions.
- One successful turn means: one checkbox advanced, one focused verification step, one docs/state update, one commit.

## Queue Order

1. close `stdlib` fully
2. close active `stdlib/express` and `vjblog` naming debt
3. close public examples
4. close canonical tests
5. close gates/docs/deferred debt bookkeeping

## Completion Signal

When every Stage 11 checkbox in the queue document is closed, emit exactly one standalone line:

`STAGE11_COMPLETE`

## Default Commands

Start the Stage 11 loop:

`make stage11-loop-auto MODEL=gpt-5.3-codex-spark`

Check loop status:

`make stage11-loop-status`

Follow loop events:

`make stage11-loop-events`

Follow the latest turn log:

`make stage11-loop-logs`

The project-local Stage 11 skill is:

`/Users/linkworld01/lab/vj/.codex/skills/stage11-loop-engineering/SKILL.md`
