# Typed CFG Native Baseline and Value Architecture

<!-- VJ-DOC-SCOPE: historical-record; reviewed 2026-12-05 -->

This file records the September 2026 Rust Cranelift native-baseline experiment.
Its prototype limits, test counts, benchmark results, and migration sequence
describe dated snapshots and are not current product or performance guidance.

The Rust backend remains a separate Cargo feature in
[`engine/Cargo.toml`](../../engine/rust/Cargo.toml), implemented by
[`native_baseline.rs`](../../engine/rust/src/native_baseline.rs) over the typed CFG
in [`cfg_ir.rs`](../../engine/rust/src/cfg_ir.rs). The ordinary product route is
the Zig-built C++ `component-runtime` described in the
[`current architecture map`](vj-current-architecture-2026-11-09.md).

The historical performance-stage record remains linked from existing plans;
its results must be read with their original workload and provenance limits.
