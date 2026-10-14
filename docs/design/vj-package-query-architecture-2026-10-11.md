# VJ Package Query Architecture

Status: proposed replacement design. This document records the architecture
that follows the measured source-startup bottleneck; it is not an implemented
performance result.

## Problem confirmed by measurement

The ordinary source path retains every reachable module as an AST owned by one
loader, then performs semantic admission and later executable lowering against
those mutable owners. `applicationRoutes.vj` currently spends about 14.5 ms in
semantic analysis, including about 7.8 ms in body type checking. The expensive
work is route-call resolution, generic argument specialization, and array
method typing. A type-comparison cache change and imported-signature reuse
control did not reduce the measured phases.

The current ownership model therefore makes a package interface look like a
source declaration and makes a checked function body look like the only source
of its signature. Consumers repeatedly recover and structurally rebuild facts
that should be immutable package data.

## Replacement model

A package is compiled through four authenticated query products:

1. **Syntax index** — source fingerprint, module identity, imports, declaration
   identities, spans, and export names. It contains no executable authority.
2. **Interface summary** — canonical exported types, generic parameters,
   effects, ownership, visibility, nominal identities, and deep dependency
   summaries. It is immutable and independently authenticated.
3. **Body-check result** — complete static checking of every function body in
   the package, including uncalled bodies. The result references interface
   identities instead of rebuilding imported signatures from AST nodes.
4. **Executable lowering result** — typed HIR/checked CFG and tier metadata for
   the selected execution product. Lowering consumes only checked results and
   cannot trigger source semantic analysis.

Each product is keyed by:

```text
(package identity, source fingerprint, compiler contract, target contract)
```

A result is usable only when all dependency keys and the semantic contract
match exactly. A mismatch invalidates the dependent query and fails closed.

## Ownership and invariants

- The package session owns module identities and dependency edges.
- The interface store owns immutable declaration and type records.
- A body-check session owns local scopes and temporary substitutions.
- Typed HIR owns canonical expression and call facts after body checking.
- Lowering and runtime tiers borrow typed HIR; they never mutate interface data.
- A declaration identity is `(package identity, module identity, source span,
  declaration kind)` and cannot be replaced by a raw AST pointer.
- Imported calls resolve an interface record directly. They do not scan module
  symbol arrays, reopen source files, or rebuild a function signature from its
  declaration unless the interface query is invalid.
- Complete static checking remains mandatory before the entry point or any
  user-visible effect.
- Interface, body-check, and lowering failures are terminal for that query and
  are never cached as successful owners.

## Query scheduler

Queries form a dependency DAG:

```text
source -> syntax index -> interface summary -> body check -> typed HIR -> lowering
                                ^                 |
                                +-- dependency --+
```

The scheduler deduplicates an in-flight key, records dependency keys, and
publishes a result only after all dependencies are valid. Independent module
body checks may run concurrently after interface summaries are immutable. A
shared mutable `TypeContext` is not used as the synchronization mechanism;
canonical type identities are read-only in consumer queries and local
substitutions are query-owned.

This design follows Go's deep export-data boundary and lazy indexed decoding,
and Rustc's demand-driven query graph with reusable green results. It does not
copy either implementation's file format or language semantics.

## Migration sequence

1. Define package and declaration identity types beside the existing checked
   graph; add fail-closed serialization and fingerprint tests.
2. Emit and load an interface summary for one package without changing the
   ordinary product owner. Compare every imported signature against the
   authenticated summary in a shadow verifier.
3. Replace package-indexed import binding with interface-record lookup. Keep
   the old path only as a verifier and delete it after parity tests pass.
4. Move body checking behind a query boundary. Ensure dependencies are checked
   once and the root consumes their summaries without re-entering source
   semantic code.
5. Lower typed HIR from query results and make checked CFG admission reject any
   source or legacy owner that is not query-authenticated.
6. Connect the five execution tiers to the same lowered program and value,
   scheduler, GC, ownership, host-effect, cancellation, and shutdown contracts.
7. Retire the old loader-owned semantic execution path after Express-shaped HTTP
   and VJ Blog pass correctness, lifecycle, artifact invalidation, and ordinary
   source/artifact startup gates.

## Acceptance gates

- A deliberately corrupted interface summary is rejected before execution.
- A changed dependency fingerprint invalidates all dependent interface, body,
  and lowering queries.
- Every reachable function body is checked exactly once in a source-cold run.
- Imported calls use declaration identities from the interface store, with no
  AST signature reconstruction on the hot query path.
- The complete VJ Blog HTTP contract remains valid, including status, body,
  required headers, database effects, cancellation, and shutdown.
- Startup phase traces show separate syntax, interface, body-check, and
  lowering costs. Node.js comparisons resume only after these correctness gates.
