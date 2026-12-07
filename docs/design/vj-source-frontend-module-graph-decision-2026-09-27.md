# Source Frontend and Module Graph Decision

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->
Date: 2026-09-27
Status: Selected; used by the ordinary source execution path.
Scope: Static source imports, whole-graph checking, and module initialization.

## Decision

One compilation session owns the canonical static import graph. The compiler
checks declarations and every reachable function body before it publishes a
`CheckedProgram`; source initializers and user functions do not run during
checking. Static import cycles are errors. Source modules initialize once, in
dependency-first order, with import source order breaking ties. Host modules
contribute declarations but have no source initializer. Entry functions are
called by explicit source code, not implicitly by the launcher.

This is a semantic contract, not a choice of execution backend or persistent
artifact format. Dynamic loading is outside this decision.

## Owners and regression coverage

- [`ModuleGraph`](../../engine/rust/src/module_graph.rs) loads canonical source
  identities once and records imports.
- [`plan_module_initialization`](../../engine/rust/src/module_initialization.rs)
  defines cycle rejection and dependency-first order.
- [`CheckedProgram`](../../engine/rust/src/checked_program.rs) is the atomic
  graph-wide checking and publication boundary; [`module analysis`](../../engine/rust/src/module_analysis.rs)
  resolves declarations and types before body analysis.
- Graph fixtures cover canonical aliases, dependency ordering, and cycle
  rejection in [`module_graph.rs`](../../engine/rust/src/module_graph.rs).
- The ordinary CLI test
  [`ordinary_run_rejects_an_invalid_uncalled_function_before_output`](../../engine/rust/tests/cli.rs)
  verifies that an uncalled body error prevents output.

Legacy timing claims are not current frontend performance evidence.

## Open decisions

The checked-program boundary does not select the runtime value model, memory
management, backend tiers, or persistent artifact format. Those choices need
separate semantic and workload evidence.
