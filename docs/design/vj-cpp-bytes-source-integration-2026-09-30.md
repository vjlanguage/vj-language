# C++ binary source integration

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Implemented product boundary

The compiler-owned registry now publishes seven exact Bytes host signatures and a NullableInt result identity. Semantic builtins are owned by `std.bytes`; the virtual `intrinsic.bytes` module uses normal parsing, complete static checking, module identity, and IR linking. Public `std.bytes` remains unchanged. Neither source spelling nor an imported alias grants a host capability.

The C++ product dispatcher validates the host module, function identity, result identity, and arena. Operations validate input owners and kinds. A tagged optional Int result is converted to the selected immutable option representation according to its declared host contract before publication; allocation failure publishes no partial result. This is ordinary typed host-result conversion, not a benchmark path.

For checked nullable Bool/Int, C++ `if let` emits a presence instruction before branching and an unwrap instruction inside the successful branch. Presence tests the variant rather than numeric truthiness, so Some(0) and Some(false) enter the successful branch. Unwrap returns the exact inner type. Instruction allocation is sequential, and block ownership is established before allocating each result so failure cleanup retains the instruction.

## Current evidence

All five ordinary product binaries were rebuilt with their explicit `-Dcpp-solution` flag. `cppBytesSource.vj` and `cppBytesZeroAndMissing.vj` return Int(42) through A–E. The fixtures exercise every public operation, immutable slice construction, exact/ASCII search, ordinary calls, nullable ByteAt, zero bytes, out-of-range indices, and negative indices. B additionally executes `cppBytesAsyncSource.vj`, transporting Bytes and optional Int through two awaits, and returns Int(42).

B rejects `cppBytesSliceRejected.vj` with the precise host range failure before the subsequent stdout effect. Complete static checking rejects an unused function passing String to Bytes in `cppBytesArgumentRejected.vj` before entry effects. All five CMake builds pass eight CTests each (40 total), and the B frontend test/build passes. Read-only review approved the registry, dispatcher, narrowing, and allocation ownership fix. See raw results (unavailable retained target: `../plan/evidence/cpp-bytes-source-integration-2026-09-30.json`).

| Fixture | SHA-256 |
| --- | --- |
| cppBytesSource.vj | f1ac46b672beb7511c712e09ba0921a670d0ff5c5055fda1f2748f53bc2abbbc |
| cppBytesZeroAndMissing.vj | f55e2d0e8b16e6076920daca8913ba36b718f92fe02b5519a341d1c8f09d0a6a |
| cppBytesAsyncSource.vj | ee2c2cb2dd77c899f1ac34c891e34ebab81fcbeb4c54c3b91d69afa350072261 |
| cppBytesSliceRejected.vj | fcf1179f854f826482b226339b6405bd92f9eb0f9b23d12e0aa7c82ffe6db6fa |
| cppBytesArgumentRejected.vj | d0bfaeb41353e1e7880111eef76a1d12b3055c4f0f8b9ed96e99107a63334aae |

Rebuild with `/opt/homebrew/opt/zig/bin/zig build vj-compiler -Dcpp-solution=<strategy>` from the repository root. Use the printed artifact root's `bin/vj-compiler run /Users/linkworld01/lab/vj/tests/fixtures/<fixture>` from `/private/tmp`, with `VJ_CPP_EXECUTION_TRACE=1` to inspect the result. Trace is diagnostic only. Expected successful results are tag 3, payload 42; rejection fixtures must exit 1 and must not execute their subsequent stdout effect.

## Evidence limits and next product gate

These are short correctness fixtures in Debug builds. Their diagnostic timings are not startup or throughput benchmarks, and do not rank the five strategies. Async source validation above applies only to B; other strategies' async product coverage is not implied by synchronous success.

A fresh ordinary B run of the complete VJBlog API still fails while resolving `intrinsic.http` during static graph preparation. Real HTTP services, handler callable ownership, scheduling/transport integration, remaining application hosts, and complete equivalent applications are still required. Every A–E application startup/runtime metric remains Unknown. This checkpoint changes no Rust source, FFI, Cargo configuration, or Rust build path.
