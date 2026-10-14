# Stage12.1 Loop Engineering

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose

This loop exists to close Stage12.1 `vjblog` MVC/MVP + VEJS convergence work:

1. finish the remaining public/admin render-owner narrowing
2. remove the last high-signal mixed `.vj` page/document render boundaries
3. add anti-regression guardrails so inline page/document HTML assembly does not come back

The loop must keep the work small, truthful, and architecture-oriented.

## Non-Negotiable Rules

- Read these four files before every turn:
  - [stage12-1-overview.md](stage12-1-overview.md)
  - [stage12-1-vjblog-mvc-vejs-convergence.md](stage12-1-vjblog-mvc-vejs-convergence.md)
  - [stage12-1-loop-engineering.md](stage12-1-loop-engineering.md)
  - [vjblog-ssr-template-mvc-refactor-plan.md](../plan/vjblog-ssr-template-mvc-refactor-plan.md)
- Work from the exact smallest unchecked checkbox only.
- Keep the same item active until it is actually complete.
- Check `VJ Language C++ source-layer root cause` first when the blocker is really in parser behavior, runtime behavior, template engine behavior, formatter/linter behavior, module resolution, or other language/tooling ownership.
- Do not hide render-boundary debt behind wrapper facades, duplicate request builders, or docs-only reframing.
- One successful turn means: one checkbox advanced, one focused verification step, one docs/state update, one commit.

## Queue Order

1. freeze the live Stage12.1 inventory and owner map
2. narrow the remaining public request/execution seams
3. narrow markdown/system mixed render boundaries
4. add anti-regression guardrails
5. run final closure audit

## Completion Signal

When every Stage12.1 checkbox in the queue document is closed, emit exactly one standalone line:

`STAGE12_1_COMPLETE`

## Default Commands

Start the Stage12.1 loop:

`make stage12_1-loop-auto MODEL=gpt-5.3-codex-spark`

Check loop status:

`make stage12_1-loop-status`

Follow loop events:

`make stage12_1-loop-events`

Follow the latest turn log:

`make stage12_1-loop-logs`

The generated runtime slug is `stage12_1` even though the human stage label is `Stage12.1`, because the automation layer must stay safe for environment-variable and filesystem naming.
