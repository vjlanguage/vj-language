# Stage12.2 Overview

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Goal

Close the next `vj run` developer-experience gap after Stage12.1:

- a single-file source edit must not force unconditional whole-entry bytecode recompilation
- `vj run` and `vj run --watch` must rebuild only the affected module closure
- unchanged modules must reuse stable cached bytecode artifacts
- the final execution module may still be relinked at the entry boundary, but compilation work must scale with the dirty graph instead of the full program root

The hard product rule for this stage is:

- for source-compatible leaf edits, `vj run` recompilation cost must track the changed module closure, not the entire entry program

## Why Stage12.2 Exists

The current `vj run` loop is already safer and more observable than before:

- phase logs are visible
- bytecode cache reuse exists
- watch-mode restart is stable

But the current cache unit is still too coarse:

- change detection is file-aware
- recompilation is still entry-oriented
- watch-mode restart still re-enters full parse, semantic, IR, and bytecode work from the root entry

That means local development cost grows with total app size instead of the actual dirty module closure.

## Current State Snapshot

As of 2026-07-09:

- `vj run` can reuse a whole-entry cached `.vjbc` artifact when nothing changed
- `vj run --watch` can detect changed files and restart safely
- module loader state can reuse module AST and semantic state within a single compile pass
- `build` already has more explicit module discovery and link steps than `run`
- `run` still recompiles from the entry root after a source change instead of rebuilding only the affected graph slice

## Stage12.2 Scope

This stage covers:

- `src/main.cpp` run-pipeline cache ownership
- module graph persistence for `vj run`
- per-module bytecode cache artifacts
- dirty-closure planning for source edits and exported-API edits
- watch-mode restart integration for incremental recompilation
- correctness and developer-facing logging for incremental runs

This stage does not require:

- in-process VM module hot swap
- native-code incremental compilation parity
- reopening unrelated parser or frontend product work unless a true tooling root cause blocks the stage goal

## Stage12.2 Canonical Queue

Use this queue document as the active work list:

- [stage12-2-incremental-run-graph.md](stage12-2-incremental-run-graph.md)

Use this loop contract for repeated execution:

- [stage12-2-loop-engineering.md](stage12-2-loop-engineering.md)
