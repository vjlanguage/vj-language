# C++ optional primitive representation

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Problem and design scope

All five current C++ strategies transport execution-slot payloads as a single 64-bit word. Every bit pattern is a valid Int payload; zero is a valid byte and cannot double as absence. Floating-point payloads also require explicit presence if NaN bit patterns are preserved. Optional references can use a zero handle because valid owned handles are nonzero. Applying that reference mechanism directly to Int would corrupt semantics.

The selected representation is canonical Null for absence and an immutable owner-checked scalar box for presence. The box contains an exact Bool, Int, or Float kind and a canonical tagged scalar value. This is a general primitive representation, not a ByteAt-specific encoding. It preserves all integer and floating payload bits, including integer zero, signed extremes, and NaN payloads. Bool(false) remains distinct from absence.

## Alternatives and mature implementation evidence

[Rust Option's representation guarantees](https://doc.rust-lang.org/std/option/index.html#representation) restrict same-size null-pointer optimization to types with a valid niche, including references, boxes, and nonzero integers. VJ's unrestricted Int has no such niche. Rust's optional owned-box example is the relevant mechanism for the selected boxed representation; it does not imply that Rust boxes all primitive options.

[Go's interface conversion implementation](https://github.com/golang/go/blob/master/src/runtime/iface.go) separates type information from stored data and uses typed conversion paths. That supports keeping type validation independent of payload width; VJ's option boxes do not copy Go interface semantics, static tables, or ownership.

| Candidate | Correctness and cost | Decision |
| --- | --- | --- |
| Reserved integer sentinel | Removes a valid Int payload; cannot represent the full contract | Rejected |
| Inline presence plus payload | No box allocation; requires a wider execution value and matching call, host, phi, spill, root-map, JIT, trace, and AOT ABI | Eligible future representation; not implemented |
| Exact immutable scalar box | Full payload preserved; stable owner handle fits existing A–E transport; adds an allocation and indirection for each present construction | Selected current representation |

The allocation cost is real and must be measured in complete workloads. This choice does not establish a performance improvement or exempt optional-heavy workloads from acceptance. If measurements attribute a material cost to these allocations, replace this representation across all affected owners with the inline pair design; do not add a ByteAt shortcut or benchmark-specific unboxing path.

## Ownership, invariants, and failure behavior

ValueStore owns boxes and validates arena, slot, generation, heap kind, and inner scalar kind. Boxes are immutable; copying a box shares its handle. No VJ references exist inside a primitive box, so it is an opaque collector leaf. Existing aggregate traversal retains it through parent-only roots. Canonical Null requires zero auxiliary and payload bits. Invalid kinds, malformed tags, foreign owners, stale generations, and moved-from owners fail without publishing a value.

Checked aggregate descriptors include NullableBool, NullableInt, and NullableFloat. They accept canonical Null or a matching scalar box, and reject raw primitives or boxes of another kind. Checked CFG signatures admit optional primitive wrappers and either-order two-member Null unions as NullableHandle, preserving exact inner IR type at parameter, load, store, call-result, phi, and return boundaries.

The scalar-value retrieval API returns a tagged canonical Null for an absent option; callers implementing unwrap must explicitly reject absence. It does not silently invent a default value. Producer and unwrap/null-test CFG operations, host-result conversion, and suspension integration remain to be implemented before source API admission.

## Evidence and next acceptance gates

All five CMake strategies freshly rebuild and pass eight CTest cases each (40 total). Tests cover all integer boundary patterns, zero, false, NaN payload preservation, immutable copying, exact-kind rejection, nullable aggregate construction, parent-only GC roots, stale/foreign handles, slot reuse, and moves. Checked signature tests admit optional Bool/Int/Float identity functions and reject text mismatches. An old nullable-Int rejection assertion was replaced by positive boxed/null construction and negative raw-Int/nullable-Void tests. Raw results (unavailable retained target: `../plan/evidence/cpp-optional-scalar-storage-2026-09-30.json`) cover this component only.

Next, implement generic optional producer, presence, and unwrap operations and connect the complete intrinsic bytes module. Verify unchanged ordinary source and asynchronous optional transport across A–E. Complete HTTP applications and their startup/runtime benchmarks remain outstanding; every application performance metric remains Unknown. No Rust source, FFI, Cargo configuration, or Rust build path is changed.

## Execution component checkpoint

Compiler-owned IR_OPTIONAL_NONE, IR_OPTIONAL_WRAP, IR_OPTIONAL_HAS, and IR_OPTIONAL_UNWRAP now lower to one shared C++ optional runtime module. The host identity is compiler-owned; source names do not grant it. The lowerer validates the declared instruction type, checked result type, optional inner type, exact operand types, and arity before emitting a call. Presence does not use payload truthiness. Unwrap rejects absence instead of returning a default. Existing host-call liveness and root publication carry the boxed operand through the call.

The production dispatcher now routes this module to the owner-backed helper. Synthetic checked Int programs execute through the selected A–E product backend, round-trip zero and signed extremes, test canonical absence, and fail when unwrapping absence. A malformed marker declaring String while producing optional Int is rejected. Tagged runtime tests additionally validate Bool(false), NaN payloads, wrong inner identities, invalid operations/arity, and unchanged output on failure. All five final builds and 40 CTests pass; see execution evidence (unavailable retained target: `../plan/evidence/cpp-optional-execution-2026-09-30.json`).

Ordinary source emission and the complete intrinsic bytes registry are not yet connected. Nonnullable Float execution remains unsupported by the scalar CFG; Float helper tests prove tagged runtime behavior only. Async optional spill/settlement and complete HTTP application execution remain unverified. No source-level or full-application performance result is claimed.
