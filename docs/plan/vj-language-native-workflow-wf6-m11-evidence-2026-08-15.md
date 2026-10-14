# WF6-M11 Public Example Evidence

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-08-15

## Scope

`WF6-M11` owns public workflow examples and tutorials. The public surface now
contains:

- `examples/tutorial/13Workflow.vj`, a first-use tutorial for `join all` and
  `choose`;
- `examples/workflow/nativeComposition.vj`, a reference example for `parallel`,
  `race firstSuccess`, and a sequential Activity;
- `examples/workflow/README.md`, which documents the workflow entry name and
  VM/native commands;
- links from both `examples/README.md` and `examples/tutorial/README.md`.

All examples use native VJ workflow headers and local Activities. No JSON
workflow definition or helper-call compatibility path is used.

## macOS arm64 evidence

The following focused checks passed for both public source files:

- `vjfmt --check`: `2/2`;
- VM execution with `vj run --workflow release`: `2/2`;
- native executable build and execution with
  `vj build --workflow release`: `2/2`;
- native `vjls` LSP corpus requests (symbols, completion, formatting, and
  clean shutdown): `2/2`.

The native executables produced the expected Activity output. VM and native
parallel/race output ordering is intentionally not compared byte-for-byte;
workflow control semantics allow branch completion order to differ.

## Linux container evidence

Using the existing Linux arm64 release container, an LLVM-enabled prefix was
built with LLVM 18.1.8. The initial native link exposed an incomplete focused
install graph: `libvj_libuv.a` and `libnet_backend.a` were absent. The build
graph was corrected to install those archives with the focused workflow
verification target. After rebuilding, the same source files passed all Linux
gates:

- `vjfmt --check`: `2/2`;
- VM execution: `2/2`;
- native executable build and execution: `2/2`;
- native `vjls` LSP requests: `2/2`.

The native executables produced the expected Activity output.

## Remaining gate

`WF6-M11` is closed. Both macOS arm64 and Linux arm64 have formatter, VM,
native executable, and native `vjls` evidence for the focused public example
set.
