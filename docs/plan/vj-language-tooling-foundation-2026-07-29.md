# VJ developer-tool foundation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29  
**Owner:** `VJLANG-FOUNDATION-013`

## Contract

The supported developer path is a source-checkout path until the auxiliary
tools receive a separate public distribution contract:

```text
write .vj -> $VJ_ARTIFACT_ROOT/bin/vj run file.vj
        -> $VJ_ARTIFACT_ROOT/bin/vj build file.vj --emit exe
        -> zig build test-test-runner
        -> source diagnostics / VS Code LSP
        -> debugger diagnostics ABI / profiler and memory-profile tools
```

Compiler diagnostics are the language source of truth for spans, type
explanations, module paths, and runtime failures. The formatter uses the same
AST comment-trivia surface as the parser. `vjfmt` remains a source/developer
tool, not a public bundle claim.

## Verification

The current tool-owned lanes passed:

- `zig build vjfmt` — formatter builds;
- `zig build test-test-runner` — `22/22` runner tests;
- `zig build test-diagnostics-abi` — diagnostics ABI tests passed;
- `zig build test-vm-debug` — debugger, execution-profile, memory-profile, and
  performance-counter tests all passed;
- `zig build test-mem-profile` — `23/23` memory-profile tests;
- `./tools/profiler/run_profiler.sh -t vj -o <temp>/profile.txt
  $VJ_ARTIFACT_ROOT/bin/vj run examples/advanced/01Generics.vj` — profile output
  contains the `VJ Profile Report` and `vj.profile.total` row;
- `$VJ_ARTIFACT_ROOT/bin/vjfmt --diff tests/parser/fixtures/task042FormatterRoundtrip.vj`
  — comment-preserving formatter fixture produces no unintended diff.

`test-profiler` is not a valid build step in the current build graph; debugger
profiling coverage is provided by `test-vm-debug`, while standalone profiler
coverage is provided by the real `vj profile` command, its integration script,
and the memory-profile lane instead of claiming a nonexistent build step. The
prior formatter guide also claimed comment stripping and absent TOML
configuration even though the current implementation preserves comment trivia
and parses `.vjfmt.toml`; those stale claims were corrected.
