# WF-POSTGA B01 Evidence — Release-Profile Foundation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-08-16
**Cells:** `WF-POSTGA-001..003`
**Platforms:** macOS arm64 and Linux arm64

## WF-POSTGA-001 — owner inventory

The residual inventory is separated into four independent owners:

| Residual | Owning seam | Matrix cells |
| --- | --- | --- |
| Linux standalone static closure | `build/runtime.zig`, `build/compiler_core.zig` | 002–003 |
| Alternative join policies | grammar, semantic analysis, Workflow IR, runtime | 004–007 |
| Contextual controls | grammar, durable identity, runtime, tooling | 008–011 |
| Standalone artifact/release selection | build/install graph, VSIX packaging, docs | 012–014 |

No WF6 cell was reopened and no product integration scope was added. The
first executable owner was the Linux static-link closure because it had a
reproducible linker failure and was independent of the language-contract
proposals in B02 and B03.

## WF-POSTGA-002 — static dependency closure

Before the fix, the Linux arm64 command:

```text
zig build install-vj-workflow-verify -Dsingle_file_native=true -Dllvm=false
```

failed while linking `vj` with **94 undefined symbols**. The unresolved
symbols were grouped into CAF, libsodium, RE2, and Abseil. `libvj_core.a`
itself compiled successfully; the failure was at the final product boundary.

The build owner now explicitly carries target-matched external archives to
each static-core consumer:

```text
libcaf_core.a
libsodium.a
libre2.a
libabseil_vj.a
```

The clean Linux arm64 rerun passed:

```text
Build Summary: 22/22 steps succeeded
install-vj-workflow-verify success
```

The same clean macOS arm64 rerun passed:

```text
Build Summary: 22/22 steps succeeded
install-vj-workflow-verify success
```

The implementation is in `build/runtime.zig` and exposes the CAF build
descriptor from `build/compiler_core.zig` so final static consumers retain the
correct build dependency as well as the archive input.

The Linux linker reports non-fatal archive-member warnings for nested system
and vendor archives inside `libvj_core.a`; the final link succeeds and the
standalone runtime is exercised below. These warnings remain a release-quality
follow-up for archive flattening, but are not unresolved dependencies and do
not invalidate this cell's closure condition.

## WF-POSTGA-003 — standalone runtime execution

Linux arm64 standalone checks passed:

```text
vj --help: PASS
workflowDynamicSchemaResultIndex.vj: PASS (memberResult=42)
workflowDynamicSchemaResultIndexes.vj: PASS (selected=21)
```

macOS arm64 standalone checks passed:

```text
vj --help: PASS
workflowDynamicSchemaResultIndex.vj: PASS (memberResult=42)
```

Both executions used the generated standalone `vj` binary and the real VJ
workflow parser, semantic analyzer, IR builder, bytecode generator, and VM;
no helper-call compatibility path was used.

## Closure

`WF-POSTGA-001`, `WF-POSTGA-002`, and `WF-POSTGA-003` are closed. B01 is
complete at `3/3`; the next ordered task is `WF-POSTGA-004`, the alternative
join-policy syntax contract.
