# Semantic Checker Architecture Decision

Status: selected static-checking boundary for the Rust/Cargo engine; semantic
coverage remains limited to rules implemented by that engine.

Before execution, check the complete reachable static-import graph, including
uncalled bodies. A form without an implemented semantic rule must fail checking;
it cannot pass through an unknown or `Any` fallback. This boundary does not
select the ordinary C++ product path.

Current owners:

- [`module_graph.rs`](../../engine/rust/src/module_graph.rs): reachable source and
  host-module graph;
- [`semantic.rs`](../../engine/rust/src/semantic.rs): declarations, imports, and
  value binding;
- [`type_resolver.rs`](../../engine/rust/src/type_resolver.rs) and
  [`body_analysis.rs`](../../engine/rust/src/body_analysis.rs): type and body rules;
- [`checked_program.rs`](../../engine/rust/src/checked_program.rs): publishes only
  after module and body analysis succeed;
- [`driver.rs`](../../engine/rust/src/driver.rs): checked source execution.

Focused evidence includes the uncalled-body name-resolution test in
[`semantic.rs`](../../engine/rust/src/semantic.rs), unsupported-type diagnostics in
[`type_resolver.rs`](../../engine/rust/src/type_resolver.rs), and the CLI regression
that rejects an invalid uncalled function before output in
[`cli.rs`](../../engine/rust/tests/cli.rs). These fixtures establish the tested
boundary, not complete VJ language coverage.

The ordinary selected product route and its separate Rust scope are shown in
the [current architecture map](vj-current-architecture-2026-11-09.md).
