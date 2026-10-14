# Native Code Generation Enablement History

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

> Historical note. This document records an earlier LLVM enablement effort and
> is not current setup guidance.

## Current Contract

VJ native emission is truthful:

- `vj build --emit asm`, `vj build --emit llvm-ir`, `vjc --emit-asm`, and
  `vjc --emit-llvm` require a VJ binary built with a target-compatible LLVM
  backend.
- When LLVM is unavailable or disabled, these commands fail with a nonzero
  exit status before creating a native output file.
- Use `--emit-ir` for VJ IR text or bytecode output when native LLVM emission
  is unavailable.

## Build Configuration

The build detects LLVM automatically by default. `LLVM_CONFIG` can select a
specific compatible `llvm-config` binary. Use `-Dllvm=false` to build a VJ
binary without LLVM native code generation; this is useful for verifying the
explicit rejection path.

Formal release builds use `-Drequire_llvm=true` and fail if the selected target
does not have compatible LLVM libraries.

## Historical Behavior Retired

Earlier builds could serialize VJ IR into files named `.s` or `.ll` when LLVM
was unavailable. That behavior was removed by `NATIVE-PLATFORM-001`; those
files were not native assembly or LLVM IR and must not be recreated.

## Current Verification

See `docs/plan/vj-native-platform-product-audit-plan-2026-07-18.md` for the
current evidence and release criteria.
