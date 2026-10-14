# Stage12.2 Loop Engineering

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose

This loop exists to close Stage12.2 incremental `vj run` graph work:

1. persist the right module graph and cache metadata
2. extract reusable per-module bytecode compilation
3. rebuild only the dirty module closure after source changes
4. prove correctness for both leaf edits and exported-API edits

The loop must stay architecture-first, product-honest, and performance-oriented.

## Non-Negotiable Rules

- Read these four files before every turn:
  - [stage12-2-overview.md](stage12-2-overview.md)
  - [stage12-2-incremental-run-graph.md](stage12-2-incremental-run-graph.md)
  - [stage12-2-loop-engineering.md](stage12-2-loop-engineering.md)
  - [stage12-2-incremental-run-graph-plan.md](../plan/stage12-2-incremental-run-graph-plan.md)
- Work from the exact smallest unchecked checkbox only.
- Keep the same item active until it is actually complete.
- Check `VJ Language C++ source-layer root cause` first when the blocker is really in parser behavior, module resolution, semantic ownership, linker behavior, bytecode serialization, cache identity, or VM/runtime ownership.
- Do not call the stage complete while `vj run` still recompiles the full entry graph after a simple leaf-module edit.
- Do not hide correctness holes behind stale-cache bypasses, compatibility shims, or "fast path unless unsafe" fallbacks that quietly revert to unconditional full recompilation.
- One successful turn means: one checkbox advanced, one focused verification step, one docs/state update, one commit.

## Queue Order

1. freeze the current `vj run` cache and graph contract
2. persist stable graph and fingerprint metadata
3. extract per-module bytecode units
4. compute dirty closures correctly
5. switch watch-mode restart onto the incremental planner
6. prove correctness and closure

## Completion Signal

When every Stage12.2 checkbox in the queue document is closed, emit exactly one standalone line:

`STAGE12_2_COMPLETE`

## Default Commands

Start the Stage12.2 loop:

`make stage12_2-loop-auto MODEL=gpt-5.3-codex-spark`

Check loop status:

`make stage12_2-loop-status`

Follow loop events:

`make stage12_2-loop-events`

Follow the latest turn log:

`make stage12_2-loop-logs`

The generated runtime slug is `stage12_2` even though the human stage label is `Stage12.2`, because the automation layer must stay safe for environment-variable and filesystem naming.
