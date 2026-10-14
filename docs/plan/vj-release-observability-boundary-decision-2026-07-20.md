# VJ Release Observability Boundary Decision

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-07-20  
Task: `MOD-006`

## Decision

Do not create `libvj_observability_backend` in this release. This is an
evidence-based conditional non-extraction, not a placeholder module and not a
claim that diagnostics do not exist.

## Measured command and ownership evidence

- `src/main.cpp` dispatches the stable `vj debug <file>` command to
  `vj_debug_server_start` and `vj debug-server <port>` to
  `vj_debug_server_start_tcp`.
- `src/debug/debug_server.cpp` is 1,979 source lines. Its launch/attach path
  creates a `VjVM` and debugger, drives lexing/parsing, semantic analysis, IR
  generation, bytecode emission and VM module loading, and integrates hot
  reload.
- The same source directly operates on compiler and runtime graph types such
  as `ASTProgram`, `SemanticAnalyzer`, `IRBuilder`, `BCModule`, `VjVM`,
  `VjDebugger`, and `VjHotReload`; it also directly accesses VM state.
- `src/utils/profiler.cpp` is 587 source lines and implements the existing
  public declarations in `include/vj/profiler.hpp`. A repository production
  call-site scan found no released profiler CLI, exporter, or VJ runtime
  command that requests it on demand.
- The `MOD-001` extracted-archive report records no separately shipped
  debug/profiler release tool on `macos-aarch64`, `linux-aarch64`, or the
  Linux x86_64 Compose baseline. Its stable-CLI gate rejects direct debug,
  profiler, and observability module dependencies.

## Why extraction is rejected now

The modularization contract keeps parser, semantics, IR, VM, GC, runtime, and
their live object graph in `libvj_core`. Moving the current debug server behind
a loader would require one of two invalid designs:

1. Passing its live compiler, AST, VM, debugger, bytecode, or hot-reload
   objects across the optional-module boundary.
2. Duplicating those implementations in the optional module.

The first breaks the required C-compatible opaque/fixed-layout ABI. The second
breaks the one-owner rule and risks two live runtime implementations. Keeping
the public profiler implementation in core also preserves its existing public
C ABI without introducing a hidden dynamic fallback or a silent missing-module
failure path.

## Verification

The following local checks completed on 2026-07-20:

```bash
$VJ_ARTIFACT_ROOT/bin/vj debug
# Error: 'vj debug' requires a filename
# Usage: vj debug <filename>

cat >/tmp/vj-mod006-normal-run.vj <<'EOF'
func main() -> int {
    return 0;
}
EOF
$VJ_ARTIFACT_ROOT/bin/vj run /tmp/vj-mod006-normal-run.vj
# === Run Succeeded ===
```

`otool -L $VJ_ARTIFACT_ROOT/bin/vj` reports only `@rpath/libvj_core.dylib` plus the
macOS system library. This matches the existing MOD-002 stable CLI boundary;
ordinary execution does not acquire a direct observability dependency.

## Future admission criterion

A future observability extraction requires all of the following before a
module is created:

- a shipped diagnostic command or exporter with a measured on-demand use case;
- a versioned ABI containing only opaque handles and fixed-layout C data;
- no AST, semantic, IR, VM, GC, debugger, allocator, or ownership-bearing C++
  object crossing the loader boundary;
- missing-module and ABI-mismatch diagnostics plus extracted-release smoke
  evidence; and
- whole-package size and ordinary-run timing evidence showing that the new
  boundary is beneficial rather than merely moving bytes.
