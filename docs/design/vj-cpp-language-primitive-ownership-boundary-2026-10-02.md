# C++ language primitives and ownership boundary

## Status and scope

The first typed record/array primitive boundary is implemented and measured; the broader ownership-verifier contract remains a proposal. See the [implementation, correctness gates and measured result](vj-cpp-language-primitive-five-result-2026-10-02.md). It follows the [implemented continuation boundary](vj-cpp-checked-continuation-compilation-2026-10-02.md). C++ is the implementation scope; Rust and Cargo remain unchanged. The ordinary product path, complete static checking and observable value semantics remain acceptance requirements.

## Two independent costs

The historical 44 ms semantic / 75 ms generic-IR / 6 ms lowering sample describes a retired pipeline. Current direct checked-CFG preparation has a separate diagnostic sample of 17.168 ms semantic analysis, including 16.655 ms dependency preparation, followed by 6.183 ms CFG lowering and 4.082 ms typed admission. These nested timings are not additive. The graph contains 51 modules and 168 edges; each dependency is parsed once. Module count alone does not prove repeated rebuilding. The continuation replacement has no established readiness improvement in paired measurements.

Startup investigation must attribute exclusive graph discovery, package resolution, parsing, declaration publication, type resolution and body checking costs before choosing a replacement. A canonical checked program remains the single frontend owner. Eliminate competing traversals and repeated metadata conversion where measured; do not postpone invalid uncalled bodies until execution. Request execution must be investigated independently.

## Current request evidence

[Archived diagnostics and manifests](../plan/evidence/cpp-primitive-boundary-attribution-2026-10-02/summary.json) (unavailable) describe the frozen `cpp-direct-cfg-continuation-2026-10-02` native product, not a new binary.

| Observation | Result | Interpretation limit |
| --- | ---: | --- |
| Generic host calls | 7,880,016 | One 10,000-response census also includes startup and qualification |
| Synchronous logical heap-entry allocations | 3,307,760 | Not malloc calls, allocated bytes or deep-copy counts |
| Array/record reads and copies | 2,255,365 allocations; 68.18% of the above | Includes synchronous nested work; excludes asynchronous post-return allocations |
| Host root-list materializations | 0 in each of three fresh runs | Does not measure lazy root enumeration or collector work |
| Spawn root-list materialization CPU | 23.253–23.509 ms per run | Each run validates 10,000 responses; diagnostic instrumentation is enabled |
| Coordinated collections | 881–882 successful attempts per run | Counts do not measure collection cost |

An independent running-only profile contains 16,881 samples. Inclusive known-stack attribution finds `call_continuation_host` in 11.93% of sample weight, `execute_host_instruction` in 11.17%, record helpers in 4.00%, array helpers in 3.13%, root tracing in 3.72% and sweeping in 2.62%. These overlap and must never be added. Generated or unresolved frames prevent exact boundary-cost attribution. No predicted application speedup follows from these percentages.

Current aggregate copies already share backing storage through copy-on-write while allocating distinct logical heap entries. Blindly returning the same handle for independent mutable values changes semantics. The source lowerer already borrows suitable access-chain receivers and transfers some owned temporaries. Parenthesized access chains are not handled uniformly by that proof, but extending its AST cases alone would retain the underlying ownership design and is not selected as the replacement.

## Mature mechanisms and their limits

- [Lua's VM](https://www.lua.org/source/5.4/lvm.c.html) implements field and table access as language instructions with normal runtime handling for slow cases. VJ can adopt the internal-operation boundary; Lua's reference semantics do not establish VJ's aggregate-copy semantics.
- [Rust MIR](https://rustc-dev-guide.rust-lang.org/mir/index.html) represents places, projections, copies and moves explicitly. VJ can adopt explicit data flow without requiring its users to adopt Rust's ownership language.
- [Swift ownership SIL](https://github.com/swiftlang/swift/blob/main/docs/SIL/Ownership.md) distinguishes owned and guaranteed values and bounded borrow lifetimes. VJ needs similarly verifiable lifetime facts before removing logical copies.
- [Go's compiler pipeline](https://github.com/golang/go/blob/master/src/cmd/compile/README.md) distinguishes runtime lowering and compiler intrinsics. A typed primitive need not become a foreign call merely because its implementation is written in C++.

## Proposed owning design

### Checked language operations

Represent record projection, array indexing/length, aggregate construction, value copy, move and mutation as typed language operations in the checked program. Each operation carries canonical layout and result identities. Foreign host calls remain a separate effectful boundary. Backend selection must not change source semantics.

Interpretation and compiled continuation execution consume the same operation descriptors and one instance-owned ValueStore. Internal operations do not pack generic foreign-call arguments or rediscover their module/ordinal contract. They retain runtime bounds, handle-generation and owner checks. Canonical type/layout admission happens once; dynamically supplied values still require runtime validation. A direct operation is a replacement owner, not a second selectable implementation beside the old host dispatch.

### Ownership and lifetime

Distinguish owned values, borrowed projections and mutable places. A place records its base and checked field/index projections; it is not an independently mutable copied handle. Borrowed results cannot escape through return, closure capture, heap storage or suspension without conversion to an owned value. An owned value may transfer only when subsequent uses and shared captures cannot observe the source. Copy remains explicit when independent mutation is observable.

Grouping preserves ownership facts. Phi edges carry ownership transfers and borrow origins; mutually exclusive predecessors must not imply simultaneous ownership. Mutation requires exclusive access or canonical copy-on-write detachment and nested writeback. Shared closure cells and globals are observable storage owners. Await spills only values whose lifetime is explicitly valid across suspension. GC maps must retain owning bases for live projections; no borrowed raw pointer may outlive heap movement or mutation invalidation.

The first implementation keeps the current heap representation to isolate removal of the generic boundary. Removing logical aggregate-copy entries is a separate change requiring the ownership verifier. Flattened records or a different collector remain alternatives requiring representative evidence; neither is justified by allocation counts alone.

### Failures and concurrency

Preserve bounds errors, invalid/stale/foreign handles, failed allocation, layout mismatch, cancellation and host exceptions. Publish the canonical execution cursor at every collecting or failing operation. Collection remains coordinated by the scheduler owner unless a new safepoint contract is established. Internal synchronous primitives cannot call user code or suspend implicitly. External I/O continues to settle through the existing task owner.

## Alternatives and decision gates

| Alternative | Benefit | Reason to reject or defer |
| --- | --- | --- |
| More generic-host fast paths | Small implementation change | Retains argument packing, duplicated contracts and hidden ownership |
| Replace all reads with borrowed handles | Fewer allocations | Incorrect without escape, mutation and lifetime proof |
| Router-only rewrite | May reduce route traversal work | Does not repair general primitive/value boundaries; route patterns are already precompiled |
| Typed primitives, then explicit ownership verification | Removes a general architecture boundary while preserving value semantics | First primitive boundary implemented; ownership verification remains pending |
| Immediate new value representation and collector | Potentially larger reduction | Changes too many owners at once before primitive and allocation costs are isolated |

## Implementation and acceptance order

1. Inventory every C++ interpreter, native/JIT/AOT generator, descriptor validator, root-map builder and program admission consumer. Establish the internal-operation schema without changing Rust source or silently invalidating an ABI consumer.
2. Replace record and array operations end to end, using the current copy semantics and heap owner. Remove their old production generic-host lowering and dispatch after all five backends accept the replacement. No benchmark selector or permanent compatibility path is allowed.
3. Check independent mutation, nested writeback, bounds/layout failures, foreign and stale handles, phi transfers, closure cells, collecting operations and suspend/resume behavior. Prove internal calls have stopped crossing the foreign boundary with a separate diagnostic census.
4. Run ordinary-source equivalence checks and alternating application comparisons for all five flags. Publish absolute readiness, throughput, CPU/valid response, p95 and memory, variation and intervals. Keep instrumented attribution separate from benchmark results.
5. Introduce an ownership verifier before reducing logical copies. Repeat the same correctness and benchmark gates. Reject results that reduce actual application work or change observable values.
6. Continue exclusive frontend admission attribution in parallel as an investigation, with serialized builds and measurements. A request improvement must not be presented as a startup improvement.

The largest unique remaining root cause is not yet established. This evidence selects a concrete architecture boundary to replace and rejects a stale per-host root-rebuild hypothesis; it does not close the overall goal.
