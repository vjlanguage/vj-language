# Named Type Pattern Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: canonical design adopted; implementation remains open for broader
lifecycle coverage. Batch 540 verified recursive nested-aggregate closure
ownership snapshots for JSON sidecar entries. Batch 539 verified JSON wrapper
serializable dynamic-sidecar clone/merge tree conversion. Batch 538 verified JSON wrapper dynamic-sidecar closure
value retain/release. Batch 537 verified named dynamic-object closure field read
ownership for registered raw environments. Batch 536 verified bounded indexed typed-object closure
field read ownership for registered raw environments. Batch 535 verified typed dynamic-object closure field
retain/release. Batch 524 verified non-escaping callable-parameter
reclamation. Batch 523 verified dead-local closure automatic
reclamation. Batch 522 verified discarded returned closure automatic
reclamation. Batch 521 verified returned closure automatic reclamation
after an immediate native call. Batch 520 verified local alloca-backed automatic
reclamation after immediate native closure calls. Batch 519 verified direct
immediate-call reclamation. Batch 518 verified discarded native non-escaping
closures. Batch 515 verified comptime materialization of a
captured closure inside a cross-module generic `any` field. Batch 516 also
verified typed-struct JSON conversion through that boundary.

## Surface

Named type patterns use the existing pattern payload shape:

```vj
match value {
    int(number) => number + 1,
    string(text) => text.length,
    _ => 0
}
```

The grammar form is `pattern_qualified_name ( pattern [ , pattern ]* )`.
It does not introduce an `is` token and does not reactivate `typeof` or
`instanceof`.

Enum variants remain distinct and use a qualified name:

```vj
match signal {
    Signal::Value(number) => number,
    Signal::Empty => 0
}
```

`TypeName { fields }` remains the existing typed struct-pattern form.

## Resolution

Semantic analysis resolves an unqualified name as a type pattern when it names
a builtin, alias, struct, or union member type. A qualified `Owner::Variant`
remains an enum variant pattern. An unresolved or ambiguous name is a
diagnostic, never a runtime fallback.

## Narrowing and payload binding

For a subject of type `A | B`, `A(binding)` selects the `A` member and narrows
the binding to `A` in the arm. The false path excludes the selected member
only where the surrounding control-flow contract can prove that exclusion.
Multiple payload patterns must match the resolved type's declared payload
shape. Named type patterns are not enum exhaustiveness evidence.

## Required implementation evidence

The design is not implementation completion. The implementation task must add
one AST owner and complete all of these paths:

- RD and LL(*) parser parity and malformed-name diagnostics.
- AST clone, compare, visitor, formatter, visualizer, and inventory ownership.
- Semantic name resolution, payload typing, branch narrowing, and diagnostics.
- IR lowering with VM/native parity and cross-module type identity.
- Positive, negative, generic, nullable, union, formatter, and cross-module
  product tests.

No compatibility spelling, hidden builtin, or `typeof`/`instanceof` fallback
is part of this contract.

## Implementation split

The first executable slice must establish a real runtime type-identity owner.
`IR_VARIANT_IS` is only an enum-tag operation and cannot be reused for named
type patterns. The implementation must add a typed identity operation (the
current planned owner is `IR_TYPE_IS`) with matching bytecode and native
lowering, then define the identity representation for primitive, alias,
struct, union, nullable, and cross-module values before enabling the pattern.

## Runtime identity slice

The runtime identity owner now exists for the current scalar/container IDs:
VM values expose `vj_value_runtime_type_id`, native lowering exposes
`vj_rt_value_is_type`, and `IR_TYPE_IS` lowers through `BC_TYPE_IS` in the
VM and through the native runtime helper. The first product slice now uses the
existing `PATTERN_VARIANT` lifecycle with an explicit type-pattern flag for
`int(binding)` and `string(binding)`, including parser, semantic binding,
`IR_TYPE_IS` lowering, VM/native execution, and unknown-type rejection.
Primitive aliases now reuse the underlying runtime identity. Union subjects now
support member narrowing through primitive named patterns. Nullable subjects now
support a non-null primitive named-pattern arm plus an explicit `null` arm in
the VM/native product paths. A cross-module primitive alias now resolves to
the same underlying runtime identity in both product paths. Cross-module union
subjects now support primitive member matching through the same identity owner.
Cross-module struct subjects now recover their typed object identity in native
as well as VM execution. Cross-module generic struct subjects now preserve the
applied field types for bindings and use the concrete applied IR identity. A
generic nullable payload can now be bound through a cross-module named type
pattern and matched through both its `null` and primitive arms with VM/native
parity. Generic union payloads inside an applied cross-module struct now also
support nested primitive named-pattern narrowing with VM/native parity. The
same path now covers a nullable union payload with `null`, primitive, and
string branches across the module boundary. A generic `any` payload also
preserves runtime identity for `int`, `string`, and `null` values across
that boundary. A mutable local copy of an imported generic any-bearing struct
can also be changed, returned through an imported echo function, and still
matched by the nested named-pattern identity owner.
Return-context IR lowering now preserves the applied
`ImportedMaybeBox<int>` identity when a nullable literal field cannot infer the
generic argument, so direct cross-module nullable construction also matches
the named-pattern identity contract. Generic `any` scalar and `null` payloads
also preserve their dynamic runtime identity through JSON stringify/parse
round-trips. Broader struct JSON conversion, clone/merge ownership,
closure/comptime, and lifecycle combinations remain open.

## Batch 510 evidence: generic any JSON scalar/null round-trip

The cross-module generic `any` field contract now includes JSON
`stringifyValue`/`parseValue` round-trips for `int`, `string`, `null`, object,
and array payloads. Named-pattern matching and native JSON accessors observe
the same dynamic runtime identity after conversion on both VM and native
product paths. Struct-level conversion, clone/merge ownership,
closure/comptime transport, and broader lifecycle combinations remain outside
this verified slice.

## Batch 511 evidence: generic any object/array JSON round-trip

The cross-module generic `any` contract now covers object and array payloads
through JSON stringify/parse, including nested object fields and array `null`
elements. Generic `any` object values also have verified deep-clone isolation
and independent merge-result ownership on VM and native product paths.
Struct-level conversion, closure/comptime transport, and broader lifecycle
combinations remain open.

## Batch 512 evidence: generic any clone/merge ownership

The cross-module generic `any` object contract now verifies deep clone
isolation, immutable merge inputs, and independent mutation of the merged
result on both VM and native product paths. Struct-level conversion,
captured-closure transport is now also verified through a generic `any` field;
callable serialization, closure reclamation, comptime transport, and broader
lifecycle combinations remain open.

## Batch 513 evidence: generic any captured-closure transport

A captured closure stored in a cross-module generic `any` field can be extracted
and dynamically invoked with its environment intact on VM and native paths;
JSON serialization and clone explicitly reject the callable without destroying
that identity. Reclamation, comptime transport, and broader lifecycle
combinations remain open.

## Batch 514 evidence: generic any captured-closure rejection

The generic `any` captured-closure contract now explicitly rejects JSON
serialization with an empty string and cloning with `null`, while preserving
callability after both operations on VM and native paths. Reclamation,
comptime transport, and broader lifecycle combinations remain open.

## Comptime generic `any` closure evidence

`ComptimeValue` retains struct identity while materializing comptime results,
so an imported generic struct containing an `any` captured closure remains a
struct at the IR boundary rather than degrading to a dynamic object. The
contract is covered by
`tests/misc/testComptimeImportedGenericAnyClosureContract.vj` on VM and native
paths. Closure reclamation and broader lifecycle ownership remain separate
open work.

## Typed struct JSON evidence

Typed `VjObject` values stored in a generic `any` field now participate in the
same recursive JSON conversion contract as anonymous objects. Declared field
names are preserved through stringify/parse, with cycle rejection retained.
This is covered by
`tests/misc/testNamedTypePatternCrossModuleGenericAnyStructJsonContract.vj` on
VM and native paths. Broader aggregate ownership and closure reclamation remain
open.

## Batch 517: Closure ownership evidence

Native closure environments now have explicit retain/release ownership, and
shared capture cells are reclaimed when the final owning environment is
released. The focused native runtime lifecycle contract passes `11/11`, while
the cross-module generic `any` closure contract remains green on VM and native
paths. Automatic GC integration and escape analysis remain separate open work.

## Batch 518: discarded closure reclamation evidence

Native lowering now releases the initial owner for a captured closure whose
result is discarded. Returned, stored, argument, and dynamic/`any` closure
flows remain escape-sensitive and are not covered by this narrow rule.

## Batch 520: local alloca-backed reclamation evidence

Native lowering releases a closure environment after a single indirect call
when the closure reaches that call through exactly one stack-local store/load
alias chain. Additional uses remain escape-sensitive and are not covered.

## Batch 521: returned closure reclamation evidence

A callable/pointer result produced by another native `IR_CALL` is released
after its only indirect-call use. Returned closures that bind, store, or cross
dynamic/`any` boundaries remain escape-sensitive and are not covered.

## Batch 522: discarded returned closure evidence

When the caller discards a callable result from a native function call, native
lowering materializes the result and releases it immediately after the call.
Returned closures with any observable owner remain outside this rule.

## Batch 523: dead-local closure evidence

When a closure result is stored only into a direct stack-local alloca and that
slot has no later use, native lowering releases the environment after the
store. Slot reads and escapes remain outside this rule.

## Batch 524: callable-parameter reclamation evidence

A closure argument is released after a direct call only when the callee
parameter has one local store, one load, and one indirect-call use, and the
caller has no other use of the argument. Forwarding and storage remain outside
this rule.

## Batch 519: immediate-call reclamation evidence

When the packed closure register has exactly one use and that use is the
indirect call, native lowering releases the environment immediately after the
call. Escaped closure flows remain outside this rule.
## Batch 525 lifecycle evidence (2026-07-13)

The named-type and generic composition evidence now includes the native
callable-parameter forwarding boundary. A closure owner passed through a
bounded chain of known call-only helpers is reclaimed only at the outer owning
call site; intermediate parameters remain borrowed. VM and native execution
passed for the forwarding regression. Broader callable escape and aggregate
ownership semantics remain outside this slice.

## Batch 526 lifecycle evidence (2026-07-13)

The callable composition evidence now covers an ownership escape through a
returned callable parameter. The returned closure remains usable after the
helper returns in both VM and native execution, while the call-only native
release summary conservatively declines reclamation. Broader dynamic and
aggregate ownership remains outside this slice.

## Batch 527 lifecycle evidence (2026-07-13)

Callable composition evidence now covers a parameter that is both indirectly
invoked and returned. The returned closure remains usable after the helper
returns in VM and native execution, while the conservative native summary
avoids reclaiming an escaping owner. Unknown and aggregate callable ownership
remain outside this slice.

## Batch 528 lifecycle evidence (2026-07-13)

Callable composition evidence now covers local aliasing before indirect
invocation. The closure remains valid in VM and native execution, while the
conservative ownership path avoids reclaiming a value whose alias flow is not
summarized. Alias-aware and aggregate lifecycle ownership remain outside this
slice.

## Batch 529 lifecycle evidence (2026-07-13)

Callable composition evidence now includes a bounded local-alloca alias
ownership summary. A value stored and loaded exactly once before terminal
indirect invocation can be reclaimed at the owning call site; extra uses and
escape paths remain conservative. VM and native execution passed for the alias
fixture.

## Batch 530 lifecycle evidence (2026-07-13)

Callable composition evidence now covers two local alloca alias hops before
terminal indirect invocation. The bounded recursive ownership summary remains
safe and verified in VM/native execution; broader alias and aggregate
lifecycle ownership remain outside this slice.

## Batch 531 lifecycle evidence (2026-07-13)

Cross-module aggregate callable evidence now reaches native execution. The
prebuilt stdlib bundle boundary no longer hides non-bundled modules such as
`std.fnTestLib`; imported aggregate functions and closure fields are emitted
into application native IR. VM and native verification passed, while broader
aggregate lifecycle ownership remains open.

## Batch 532 lifecycle evidence (2026-07-13)

Cross-module aggregate callable evidence now includes an imported Route value
containing a handler closure and dispatching it across module boundaries. VM and
native execution passed; general aggregate lifecycle ownership remains outside
this verified slice.

## Batch 533 lifecycle evidence (2026-07-13)

External callable ownership evidence now includes calls into the prebuilt
Express bundle. The object-backed stdlib module allowlist prevents duplicate
definitions, while external callable parameters remain conservative and do not
consume caller-owned closures. VM and native execution passed for the route
builder fixture.

## Batch 534 lifecycle evidence (2026-07-13)

External aggregate evidence now includes a captured local handler passed to
prebuilt `routeGet`, retained in a returned route value, and invoked by
dispatch. VM and native execution passed; general closure escape reclamation
and aggregate lifecycle ownership remain outside this slice.

## Batch 535 lifecycle evidence (2026-07-13)

Typed aggregate lifecycle evidence now includes closure field retain/release:
object writes retain registered closure environments, replacement and cleanup
release them, and the captured external Route fixture remains callable in VM
and native execution. `any`/JSON and general aggregate GC ownership remain
outside this slice.

## Batch 536 lifecycle evidence (2026-07-13)

Indexed typed-object reads now retain registered raw closure environments. The
native release pass reclaims only an `IR_TYPE_PTR` read used solely by one
indirect call, while tagged `IR_TYPE_FUNCTION` values remain outside closure
environment reclamation. Runtime verification passed 13/13, and focused
cross-module function-field and Route/handler aggregate VM/native fixtures
passed. `any`/JSON reads, nested aggregate ownership, and the larger native
route-builder callable ABI path remain outside this verified slice.

## Batch 537 lifecycle evidence (2026-07-13)

Named dynamic-object reads now retain registered raw closure environments. The
dynamic-object branch of JSON object lookup inherits the same ownership
boundary through the named-read helper. Native runtime verification passed
14/14, and the focused cross-module Route/handler aggregate VM/native fixture
passed. True JSON-tree clone/serialization ownership, nested aggregate graphs,
and general lifecycle remain outside this verified slice.

## Batch 538 lifecycle evidence (2026-07-13)

JSON wrapper dynamic-sidecar values now retain on insertion and named read,
release on replacement, and release during boxed-object cleanup. Callable
values remain explicitly non-serializable, so clone/stringify conversion does
not reconstruct a closure. Native runtime verification passed 15/15, and the
focused cross-module Route/handler aggregate VM/native fixture passed. True
JSON-tree clone/serialization ownership, nested aggregate graphs, and general
lifecycle remain outside this verified slice.

## Batch 539 verification boundary

JSON wrapper dynamic sidecars now follow an explicit conversion contract. A
serializable sidecar is folded into the cloned JSON object during clone/merge;
recursive wrapper graphs, array-shaped sidecars, and callable sidecars remain
rejected. The focused native runtime suite passed `16/16`. Broader nested
aggregate and automatic lifecycle coverage remains open.

## Batch 540 verification boundary

JSON sidecar entries now snapshot recursively reachable closure owners instead
of rescanning mutable nested aggregates at cleanup. Registered dynamic-object
handles remain aggregate handles across `any` normalization, and callable
classification excludes them from ordinary `VjObj` probing. Boxed arrays,
legacy arrays, dynamic objects, and JSON dynamic values are traversed with cycle
guards. Focused runtime verification passed `17/17`; `zig build` also passed.

## Batch 541 lifecycle evidence (2026-07-13)

The route-builder native callable regression exposed a backend storage defect rather than a language-level ownership rule defect. A closure with multiple captures was allocated as one `i64` stack slot; indexed capture stores therefore overwrote adjacent locals, corrupting the captured route path and handler state. The fix in `src/codegen/llvm_backend.cpp` lowers the capture buffer as its actual LLVM array type and applies the correct leading-zero GEP index. `src/codegen/lambda_opt.cpp` also keeps an alloca-loaded capture as an initial value instead of incorrectly marking it as an owned cell.

Evidence: the capture probe printed `after=42:/captured:9`; `tests/express/testAppRouteBuilderContract.vj` built and executed successfully; `zig build test-native-runtime-strings` passed `17/17`; and `python3 scripts/checks/language/check_vj_language_grammar_contract.py` passed. This evidence does not close the broader `VJLANG-GAP-033` escape-analysis or automatic-lifecycle work.

## Batch 542 lifecycle evidence (2026-07-13)

Discarded native callable-result reclamation now follows the static return type of the call expression rather than the representation of the callee value. This covers an indirect factory call returning a captured closure, including function-valued references whose implementation may be external or otherwise unavailable to the local summary. The regression `discardIndirectReturned` passed in VM and native execution; native runtime lifecycle tests passed `17/17`; and the grammar contract checker passed. Unknown-callee parameter escapes and automatic lifecycle integration remain open.

## Batch 543 lifecycle evidence (2026-07-13)

Native dynamic-object fields now carry a per-field recursive closure ownership snapshot. A field containing a nested JSON wrapper keeps the wrapper's callable sidecar alive even when the wrapper-side value is replaced; the field snapshot is released on replacement or dynamic-object cleanup. The new nested dynamic-object/JSON lifecycle regression passed, the native runtime suite passed `18/18`, and VM/native product verification passed. Automatic object/array lifetime integration and unknown-callee parameter escapes remain open.

## Batch 544 lifecycle evidence (2026-07-13)

Legacy native dynamic arrays now carry per-element recursive closure ownership snapshots. Array insertion, replacement, slicing, popping, reversing, and final cleanup keep nested JSON wrapper ownership balanced. The nested dynamic-array/JSON lifecycle regression passed, the native runtime suite passed `19/19`, and project/contract verification passed. Automatic object/array lifetime integration, boxed-array parity, and unknown-callee parameter escapes remain open.

## Runtime ownership note: boxed arrays (2026-07-13)

Boxed VjArray values retain a recursive NativeDynamicValueOwnership snapshot for each element. Element replacement, removal, reads that escape to native callers, JSON access, and runtime cleanup must preserve the same ownership contract. When a JSON wrapper dynamic field is replaced by a JSON-convertible value, its stale dynamic sidecar is released and removed.
