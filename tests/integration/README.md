# Integration test harness

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## What runs in CI

Primary integration coverage uses the Week 15 harnesses wired in `build.zig`:

- `test_w15_backend_run_batch.c` — batch `vj run` over `tests/**/*.vj`
- `test_w15_midend_integration.c`, `test_generics_integration.c`, etc.

## Legacy harness (`integration.c`)

`integration.c` + `integration.h` provide a **standalone compile→bytecode→VM** API used by `tests/e2e/test_e2e.c`. This harness is **not** linked into `zig build test`.

### Arena lifetime

`integration_compile()` stores the compilation `Arena*` in `CompileResult.arena` and frees it in `integration_compile_result_free()` after destroying the `BCModule`. Do not destroy the arena before freeing the compile result.

### VM output capture

`integration_execute()` does not yet capture VM stdout; use `vj run` subprocess tests for output assertions.

## E2E runner

`tests/e2e/test_e2e.c` is optional/local. Prefer `test_w15_backend_run_batch.c` for CI-style coverage.
