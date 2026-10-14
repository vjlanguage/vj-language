# Replacement Implementation Language Decision

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-27
Status: Selected for the replacement engine; implementation is beginning
Scope: Host implementation language and build graph for the new compiler/runtime

## Decision

Implement the replacement compiler and runtime in Rust and build it with Cargo. Start with one package under `engine/`; introduce a Cargo workspace only when independently versioned or separately built components justify it. The new owner is isolated from the legacy C++/Zig product and does not link to its parser, VM, standard library, or build graph.

This selects the implementation language, not VJ's own language semantics or execution engine. Cranelift is a candidate native-code backend for evaluation, not a selected dependency or JIT requirement.

## Workload and engineering requirements

The first implementation must support a canonical static module graph, eager full static checking before execution, and later ordinary execution of real applications. The workload includes function values, records and collections, dynamic JSON/database boundaries, async I/O, and deterministic failure before user-visible side effects. Product startup and request performance remain unproven.

The host implementation needs predictable ownership boundaries for source graphs, immutable checked programs, runtime values, tasks, and external resources. It must support macOS arm64 now and retain a credible path to Linux and Windows builds. Runtime performance and cold application startup will be measured through the actual VJ/Node workload, not inferred from implementation-language benchmarks.

## Comparison

| Candidate | Useful properties | Material costs or mismatch | Decision |
| --- | --- | --- | --- |
| Rust + Cargo | Compile-time ownership and borrowing checks; native binaries; explicit control over allocation and FFI; Cranelift has a Rust API and supports JIT/object-code generation for major targets. Arena indices can make compiler graph ownership explicit without pointer lifetimes crossing mutable vectors. | Rust toolchain was absent and had to be installed; build times and learning cost exceed Go; unsafe boundaries require discipline; Cranelift APIs are not stable. | Selected host and build graph. Keep unsafe code out of frontend/session code. Evaluate backend APIs separately. |
| Go | Fast toolchain iteration, mature runtime, integrated scheduler/collector, simple cross-compilation, and strong HTTP support. | Embedding VJ execution in Go would inherit Go's collector/scheduler behavior and may make low-level value/layout or JIT control harder. A Go-hosted interpreter does not itself provide native VJ execution. | Rejected as the first host because it couples VJ runtime policy to Go before workload evidence justifies it. |
| Swift | Strong typed compiler design and an existing LLVM-backed toolchain; available on this host. | Product delivery and toolchain parity beyond Apple platforms would need separate validation; using Swift's own compiler pipeline does not provide reusable APIs for VJ semantics or runtime. | Rejected for the initial portable engine. |
| Zig | Native compilation and C interoperability are available in the repository. | The existing build-tool path has repeatedly depended on version-sensitive standard-library/build APIs; keeping Zig would preserve an unwanted project dependency without evidence it is superior for the replacement. | Rejected as the replacement build graph. |
| C++ | Mature native performance and access to LLVM/OS libraries. | It would keep the current implementation language and its manual lifetime/concurrency risks while providing no demonstrated advantage over Rust for this replacement. | Rejected for the first replacement owner. |

## Mature implementation mechanisms and transfer

Rust's ownership model provides memory-safety guarantees without a tracing collector in the compiler host. The compiler will represent long-lived graph references with typed integer IDs into session-owned vectors, rather than references into reallocating containers. This keeps mutation and lifetime ownership in the compilation session. The model does not dictate VJ's object semantics or collector.

Go's compiler separates parsing, type checking, and construction of backend-oriented Unified IR. Swift similarly separates a type-checked AST from SIL. VJ adopts the explicit phase boundary, not either compiler's IR or package architecture. V8 separates compact bytecode execution from later baseline compilation; that suggests a backend seam worth measuring after the source frontend exists, but does not select lazy semantic checking or a VJ tiered engine.

Cranelift is a production code generator with JIT and object backends and broad native target support. Its API evolves, and published performance comparisons are not VJ application results. If selected after an equivalent-workload experiment, isolate its API behind the backend boundary and record the exact crate version.

Sources: [Rust ownership](https://doc.rust-lang.org/book/ch04-00-understanding-ownership.html), [Cargo workspaces](https://doc.rust-lang.org/cargo/reference/workspaces.html), [Cranelift overview](https://github.com/bytecodealliance/wasmtime/blob/main/cranelift/README.md), [Go compiler phases](https://go.dev/src/cmd/compile/README), [Swift compiler architecture](https://www.swift.org/documentation/swift-compiler/), [V8 Ignition](https://v8.dev/blog/ignition-interpreter).

## Build and ownership contract

- `engine/` owns the new Rust package and its Cargo lockfile.
- The package builds an independent replacement executable/library. It does not include files from `src/`, `include/vj/`, the old Zig build graph, or legacy generated artifacts.
- Rust `unsafe` is prohibited in the source graph, parser, semantic analysis, diagnostics, and module resolver. Any future backend/FFI unsafe boundary needs an isolated owner and a documented safety invariant.
- The engine uses explicit phase-owned values. A source graph failure drops the entire session and cannot publish a partially checked program.
- Dependency versions are pinned in `Cargo.lock`; product release reproducibility requires recording Rust target, profile flags, and native dependencies.
- The ordinary CLI remains the legacy product command until the replacement can correctly execute the selected application path. The replacement will be wired as the sole owner for each component only after its required gates; temporary development binaries are not permanent alternate product paths.

## Migration and validation

1. Build the session-owned source graph in Rust without calling legacy compiler code.
2. Add the source parser and language contract required to feed it; do not preserve old AST/type interfaces.
3. Complete eager semantic checking and deterministic diagnostics before adding execution effects.
4. Evaluate candidate checked-program lowering/execution backends against the same full-equivalence applications and cold/hot gates.
5. Route ordinary `vj run app.vj` through the replacement only after correctness and workload gates pass; then delete the corresponding legacy production owner.

The language choice is not a claim of runtime speed. The choice is validated only when the compiled replacement, using the actual ordinary launch path and equivalent application workloads, passes correctness and the independent performance metrics.
