# Stage12.3 Task 04: Isolate Single-Module Compilation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

Status: complete

## Objective

Make the existing single-module bytecode compiler safe to execute inside a
worker by giving every job private compiler state and immutable dependency
interfaces.

## Output

- Worker-safe compile entrypoint
- Private arena/parser/semantic/type/IR state per job
- Diagnostics and timing returned in the artifact
- Worker stack sizing that supports the compiler's existing recursive IR/type
  traversal

## Acceptance

- Two independent module jobs can compile concurrently without races.
- The live `VJModuleLoader` is not mutated by workers.
- Existing single-module and cache tests remain green.

## Implemented So Far

- Each split compilation owns a normal C++-constructed `IRBuilder`; its
  internal vectors are no longer used before construction via `calloc`.
- Worker IR lookup uses cloned symbol scopes while sharing immutable AST/type
  payloads.
- POSIX workers use an explicit 8 MiB stack by default. The previous default
  stack was 512 KiB and overflowed in `ir_builder_get_expr_type` on the
  vjblog module graph.
- Cold preparation of the 204-module vjblog graph passes with one and four
  workers.

The read-only loader view now replaces the live loader in every worker input.
The view shares only the frozen ready-module cache and owns its own error and
cycle bookkeeping; source loading, reload, CLI registration, and cache
mutation are rejected by the view.
