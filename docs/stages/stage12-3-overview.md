# Stage12.3: Compiler Worker Pool

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Reduce `vj run` and `vj run --watch` compile latency by compiling independent
modules concurrently without moving VM execution or network polling off the
single owning thread.

Stage12.3 builds on the Stage12.2 dirty-closure planner. It does not replace
the module graph, cache, or invalidation contract.

## Architectural Contract

```text
source watcher / CLI
        |
        v
module graph planner (main thread)
        |
        v
compiler worker pool
  parse -> semantic -> IR -> bytecode
        |
        v
immutable module artifacts
        |
        v
deterministic relinker (main thread)
        |
        v
persistent VM + persistent HTTP server
```

Workers are compile-only. They must not execute VJ code, poll the network,
mutate the live VM, or mutate shared loader state. Each job owns its parser,
semantic analyzer, IR builder, and compilation arena. Dependency information is
provided as immutable interface metadata.

## Scheduling Model

1. The main thread discovers the graph and computes the Stage12.2 dirty closure.
2. Ready modules are grouped by dependency level.
3. Workers compile modules in the same level concurrently.
4. The next level starts only after the previous level publishes its immutable
   exported interface metadata.
5. The main thread sorts artifacts by canonical module path and performs the
   final deterministic relink and VM load.

## Safety Invariants

- No `Arena`, `SemanticAnalyzer`, `SymbolTable`, `TypeContext`, `IRBuilder`, or
  mutable `VJModule` is shared between worker jobs.
- A worker never calls `vj_vm_*` or network APIs.
- Failed jobs publish diagnostics and do not partially update the cache.
- A cancelled watch generation cannot publish artifacts into a newer generation.
- Artifact ownership is explicit: the pool owns pending results until the main
  thread adopts or destroys them.
- VM hot replacement remains at request-safe boundaries; the server socket and
  event loop remain alive.

## Non-Goals

- Do not parallelize one module's parser or IR instruction stream first.
- Do not reuse the existing JIT worker pool for source compilation.
- Do not make the VM multi-threaded as part of this stage.
- Do not weaken semantic isolation by adding global locks around the current
  compiler objects.

## Current Status

The worker boundary, artifact ownership, bounded worker pool, read-only symbol
snapshots, and module-cache worker integration are implemented. The pool is
now exercised by `vj run --prepare-module-cache`; cold preparation of the
204-module vjblog graph passes with one and four workers. Workers use an
explicit 8 MiB POSIX stack because the compiler's recursive IR/type traversal
overflows the platform's default 512 KiB worker stack.

The live-loader-to-immutable-lookup boundary, dependency-level scheduling,
transactional cache publication, scheduler unit coverage, generation checks,
non-entry API closure hot replacement, and leaf VM hot replacement are now
implemented. Background watch compilation, queued-generation coalescing, and
cancelled-generation rejection are also implemented. Entry-module fallback is
now audited and stops the owning event loop before the safe outer restart.
Queue wait, worker execution, IR, bytecode, publish, and generation wall time
are all reported. Stage12.3 completion evidence is recorded in task 09.

## Completion Evidence

- A cold graph with independent modules shows more than one compiler worker
  active.
- A leaf edit compiles only its dirty closure and uses multiple workers when
  the closure contains independent modules.
- An exported-API edit preserves dependency-level ordering.
- Watch reload keeps the same VM and listening socket alive.
- `zig build test`, focused worker tests, and a representative `vj run --watch`
  audit pass.
- `scripts/checks/stages/check_stage12_3_failed_generation.py` proves an invalid generation
  preserves the previous module cache generation.
