# C++ Telemetry Value Representation: Current Cost Owners

Status: ordinary-source correctness and diagnostic ownership verified. A replacement value representation is not yet implemented or performance-qualified.

## Current architecture, rather than historical timings

The ordinary C++ frontend already lowers fully admitted source bodies directly to checked CFG. The historical approximately 75 ms generic-IR stage does not exist on this path. Historical startup ratios cannot select the next component. The expression-context owner also fixes contextual empty-array assignment without changing backend checks or Rust/Cargo. Five ReleaseFast builds and 175 ordinary-source gates qualify the listed semantic subset; complete language parity remains unknown.

The new stateless telemetry service exercises JSON parsing, schema rejection, string validation, typed projections, loops, enum matching and response construction. It uses ordinary `vj run` and Node built-in HTTP, with identical request bodies and required status/body/header contracts. Each sampled native process qualifies 26 corpus cases, 40,000 unique load responses and normal shutdown. Input/product identities and the predecessor seal are frozen. These instrumented processes do not establish comparative or sustained performance.

## Request ownership

An independent resolver authenticates loaded JIT ranges, source bindings and publication/removal/transfer lifetimes against code-event prefixes captured around the sample. It requires one executable generation to remain valid throughout the conservative capture window. No cross-clock epoch conversion is assumed. Unknown addresses remain unknown.

The mapped sample contains 1,466 main-thread wall stacks. The following partitions are disjoint; child rows partition their parent. Two blocked background threads are excluded from this table. Counts are not active CPU percentages, benchmark scores or guaranteed savings.

| Owner | Wall-stack count | Children |
| --- | ---: | --- |
| `parseJsonValue` | 415 | Typed-value construction 370; yyjson parsing 42; other parse work 3 |
| `aggregate` | 743 | `decodeEvent` 510; `validBatchId` 116; other aggregation 117 |
| Other request/runtime paths | 308 | HTTP handling, scheduling, collection and other work |

The underlying text parser is a small child of the parse path in this observation. Replacing yyjson or changing the C++ host language is therefore not selected. Event decoding contains required validation and arithmetic as well as runtime overhead; its inclusive count cannot establish that those operations are redundant.

## A structural amplification with an exact independent model

The current `JsonValueHost::decode` first reads a yyjson document, then constructs a separate VJ graph. Every JSON node gets a heap `Variant`; strings get another heap string; arrays and objects get typed-array payloads; every object property gets a heap key string and a heap `JsonField` record. This is a source-confirmed representation mechanism, rather than a guessed allocation hotspot.

One actual loaded batch has 324 JSON nodes. The independent model predicts exactly 910 VJ logical heap entries:

| Kind | Entries per loaded batch | Cause |
| --- | ---: | --- |
| Variant | 324 | One wrapper for every node, including scalar nodes |
| Array | 98 | Array payloads and object-field arrays |
| String | 293 | 98 string values plus 195 property names |
| Record | 195 | One `JsonField` record per property |

Forty thousand loaded batches contribute 36,400,000 entries. The 22 actual corpus parse calls contribute another 7,955. The independent model's **36,407,955** exactly equals the host census, across **40,022** parse calls. The corpus model preserves duplicate properties and models invalid JSON as the current null variant.

The full process records 45,360,650 logical allocations, including startup, qualification, application execution and shutdown. It also records 97,021,334 copy operations and zero backing detachments. Copies authenticate and return handles; these are not deep copies. Logical entries are not native `malloc` calls or allocated bytes. Allocation shares are not CPU shares. The separate wall-stack sample and lifecycle census must not be merged into a causal CPU percentage.

## Mature mechanisms and choices

| Mechanism | Mature reference | Fit and cost for VJ |
| --- | --- | --- |
| Shared field descriptors and indexed property storage | [V8 fast properties](https://v8.dev/blog/fast-properties) | Avoid per-value schema metadata and support predictable projections. Arbitrary input keys still need bounded lifetime and duplicate/order semantics. Dynamic shape metadata must not become an immortal unbounded cache. |
| Direct typed deserialization | [Go JSON decoder](https://github.com/golang/go/blob/master/src/encoding/json/decode.go), [Serde deserialization](https://serde.rs/impl-deserialize.html) | Known record schemas can receive decoded fields directly. This requires explicit missing/unknown/duplicate-field policies and general compiler-owned type metadata. Adding a telemetry-specific decoder is rejected. |
| Layout-driven enum storage | [Swift type layout](https://github.com/swiftlang/swift/blob/main/docs/ABI/TypeLayout.rst) | Scalar enum payloads need not imply a heap wrapper. Recursive references still require indirection. Slot size, tracing, foreign-value admission and generated-code ABI must be compared before choosing packing. |

The next design target is the common typed aggregate/value boundary: enum payload storage, record field storage and decoding into final runtime values. A fast lexer or another execution-language migration cannot remove this representation work. A partial JSON shortcut or an adapter that permanently preserves both value graphs is not selected.

Before implementing a replacement, specify one canonical layout owner, alignment and slot sizes, collector tracing, untrusted admission, checked projection invariants, ownership/lifetime and failure rollback. Unpublished construction must retain all live child references at legal collection points; publication must be atomic with respect to failure. Cross-policy code generation and ABI consumers must share the same layout contract. No type check may be dropped merely because the benchmark values happen to be valid.

Compare compact tagged values, typed record decoding and indexed generic objects against retained ordinary workloads, including independent JSON/enum/array behavior. Preserve malformed input, duplicate-last-wins behavior, Unicode, unknown nested properties, correct outputs and normal resource release. Rebuild all five C++ policies after a production layout change. A causal speedup requires unchanged equivalent work, frozen old/new products and repeated uninstrumented pairs. No numeric speedup is promised by these counts.

## Measurement defect found and fixed

The apparent 778–882 ms native all-cases-ready delay is outside the request handlers: first observer invocation blocks the driver for roughly 750–846 ms while its raw accounting query takes approximately 0.005–0.014 ms. No corpus request in those captures has latency above 5 ms. The OS reason for the first executable launch delay is not established.

Two fresh acquisitions admit and validate the measurement helper on the driver process **before any application launch**. Helper admission takes 793.504250 ms and 842.370125 ms respectively. Native all-cases-ready is 35.733042 ms and 31.986625 ms. Application first-response clocks and source commands are unchanged. This fixes the experimental owner; it is not an engine speedup. The shared implementation now applies to telemetry and VJBlog drivers and records its raw self-process proof, command and elapsed time. Missing/malformed observers fail before application launch. Thirty-eight resource/oracle/statistics checks pass with zero skips. Two ten-process diagnostic cohorts independently qualify 5,120 load responses, 520 corpus responses and normal exits.

Old raw captures remain sealed and retain their perturbation. Older VJBlog results remain generation/workload-specific; corrected instrumentation does not transfer their scores to the expression-context generation. Sustained telemetry ratios, causal value-layout gains, full language parity, warm artifacts and complete resource-lifetime acceptance remain unknown.

## Evidence

- [Mapped request sample and independent ownership](../plan/evidence/cpp-telemetry-mapped-profile-2026-10-03/README.md) (unavailable).
- [Complete lifecycle census](../plan/evidence/cpp-telemetry-value-census-2026-10-03/README.md) (unavailable).
- [Independent allocation model](../plan/evidence/cpp-observer-admission-owner-2026-10-03/allocation-model.json) (unavailable).
- [First corrected measurement cohort](../plan/evidence/cpp-telemetry-observer-admission-2026-10-03/README.md) (unavailable).
- [Shared owner integration](../plan/evidence/cpp-telemetry-shared-observer-2026-10-03/README.md) (unavailable).
- [Semantic owner and initial diagnostic](vj-cpp-expression-context-telemetry-results-2026-10-03.md).
