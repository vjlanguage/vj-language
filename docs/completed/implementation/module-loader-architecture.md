# Module loader architecture

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> Historical record of the retired C module-loader design. Its API inventory,
> parser coverage percentage, path limits, cache behavior, and integration status
> are not current contracts.

Current source-module graph loading and initialization live in the separate Rust
package: [module graph](../../../engine/rust/src/module_graph.rs), [initialization
planner](../../../engine/rust/src/module_initialization.rs), and [analysis](../../../engine/rust/src/module_analysis.rs).
The package's library and CLI targets are defined in
[Cargo.toml](../../../engine/rust/Cargo.toml); its focused and integration tests run
with `cargo test --manifest-path engine/rust/Cargo.toml --lib` and the corresponding
CLI test target.

The current ordinary product route remains the C++ component runtime, as recorded
in the [current architecture map](../../design/vj-current-architecture-2026-11-09.md).
Rust module-graph behavior does not by itself establish ordinary product or
VJBlog integration acceptance.
