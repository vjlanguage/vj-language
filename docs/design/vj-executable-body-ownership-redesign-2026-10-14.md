# VJ Executable Body Ownership Redesign

## Status

Design authority for the next C++ runtime change. This document records the
replacement boundary; it is not a performance result.

## Confirmed problem

Historical source traces requested 299 distinct deferred function bodies
because ordinary `vj run` also had a hidden artifact publisher. That publisher
has been removed. The current representative source run requests 58 bodies
through the real entry and initialization call chain. Each first target entry
still lowers the checked source AST into a `CheckedFunctionTables` body before
execution. The persistent compiler pool reduces thread creation overhead, but
it cannot remove this second AST-to-CFG traversal or the allocation work
attached to each body.

The current owners mix three different products:

1. checked semantic facts owned by `CheckedSourceProgram`;
2. executable body tables produced by `CheckedExpressionCfg`;
3. frame, operation, native, and call-site plans owned by
   `CheckedComponentProgram`.

The runtime must not force product 3 merely to authenticate a call edge, and
the compiler must not rebuild product 2 from source when a checked generation
already owns it.

The repository already has `CheckedBodySummary` and `CheckedBodyFact` indexes.
They successfully remove repeated semantic-discovery scans, but they are
metadata only: `CheckedExpressionCfg::lower_function` still walks the checked
AST and creates a new executable body at first runtime entry. The replacement
must therefore extend the same semantic publication seam to executable-body
ownership; treating the existing fact index as the final solution would leave
the measured lowering cost unchanged.

## Replacement contract

### Typed body product

The semantic owner must publish a typed body product before it publishes the
package graph. This is not another AST wrapper and it is not a second runtime
IR. It is a compact, immutable compiler product with stable indices:

```text
TypedBody {
    generation, function, body_fingerprint
    parameters: [TypedSlot]
    locals: [TypedSlot]
    captures: [TypedCapture]
    values: [TypedValue]
    operations: [TypedOperation]
    blocks: [TypedBlock]
    terminators: [TypedTerminator]
    literals: [TypedLiteralRef]
    calls: [TypedCallFact]
}
```

Every value and operation references a typed slot or an immutable type
identity. Calls reference an authenticated function identity and signature;
closures reference an authenticated capture layout. The product contains no
`AST*`, `Type*`, analyzer, parser, or mutable symbol-table pointer. Its only
source lifetime dependency is the generation identity used to reject stale
publication. `CheckedFunctionTables` is the executable lowering of this
product, not the product's semantic owner.

The first implementation cut should build `TypedBody` while the checker is
already walking a function. The existing `CheckedBodyFact` index remains a
validation ledger, while the typed body becomes the lowering input. The
lowerer then performs one linear conversion from typed operations to checked
CFG tables. A compatibility assertion may compare the new output with the
existing AST lowerer during migration, but the assertion path must be removed
before performance acceptance.

The current type checker still runs a completion visitor after `type_check_stmt`
to fill gaps in `CheckedBodyFact`. That visitor is acceptable as temporary
validation evidence, but it must not become the typed-body implementation: the
new publisher belongs at the semantic operation boundaries themselves, with
explicit handling for contextual aggregate and implicit nodes. Once coverage
is complete, the completion visitor can be deleted and its traversal cost can
be measured as a separate removal.

This follows the relevant V8 boundary rather than copying its JavaScript
parser: V8's preparser records enough scope and function-entry metadata to
skip full parsing of lazy functions, and the full parser is invoked only when
that function is compiled. VJ already performs complete semantic validation,
so its equivalent product must carry typed bindings and execution facts at
that boundary instead of reparsing or re-walking the checked AST. Reference:
<https://chromium.googlesource.com/v8/v8/+/main/docs/parsing/parser-and-ast.md>.

### Semantic body certificate

The semantic graph publishes one immutable `CheckedBodyCertificate` per
function. It contains:

- the authenticated package/function identity and generation digest;
- canonical signature, completion, capture, and local type roots;
- direct, closure, and indirect edge facts;
- the checked source ownership token;
- an optional executable-body handle.

The certificate contains no runtime frame pointer, scheduler pointer, AST
pointer, or mutable analyzer state. It is safe to share across tiers and
across concurrent readers.

### Executable body

The executable body is an immutable, relocatable `CheckedFunctionTables`
generation. It is produced once by the owning compiler transaction and
published through the body job registry. Source lowering and linked-package
relocation are separate stages, but both publish the same certificate-keyed
body handle. A runtime miss may request this handle; it must never invoke an
AST walk through a frame or call-site constructor.

### Runtime plans

`ComponentFrameLayout`, `ComponentCallTarget`, `ComponentOperationTable`,
native instruction storage, and call-site publication are runtime plans. They
are derived from an authenticated executable body and may remain lazy. A
direct-call admission check uses only the certificate and the immutable body
handle. The target frame is created only after the call has been admitted and
the body handle is available for actual execution.

## Invariants

- A certificate is immutable after package publication.
- A body handle is keyed by package generation and function identity; stale
  generations cannot be reused.
- No runtime path retains an AST, semantic analyzer, or mutable type view.
- Body publication is idempotent and serialized per generation; readers see
  either no body or one complete body with coherent literal/capture resources.
- Frame and operation plans may be published after body publication, never
  before it.
- Direct-call validation must not call `ensure_function_plan` as an
  authentication side effect.
- Async classification, signature validation, and relocation validation must
  be available from the certificate without materializing a target frame.
- Failure to publish a body settles the owning task with a typed compiler or
  allocation failure; it must not leave a half-published frame or call site.

## Migration steps

1. Introduce `CheckedBodyCertificate` beside the existing admitted function
   tables and populate it during source/package publication.
2. Move body-job lookup and generation authentication behind the certificate
   key. Preserve the existing registry as the first implementation.
3. Change direct call-site construction to retain certificate facts and an
   optional body handle, without constructing `ComponentCallTarget`.
4. Change the scheduler to request the body handle at the actual execution
   boundary, then build the target frame/operation plan once from that body.
5. Delete direct-call admission paths that call `ensure_function_plan` only to
   inspect async/signature/relocation facts.
6. Route closure creation through the same certificate. Capture publication
   must use certificate capture layout facts and defer target frame allocation
   until invocation.
7. Retire the old source path only after Express-shaped and VJBlog workloads
   pass lifecycle, cancellation, GC, host-effect, and shutdown gates.

## Acceptance checks

- A trace of ordinary `vj run vjblog/api.vj` shows no
  `ensure_function_plan` call during direct-call authentication.
- The first execution of a function publishes exactly one body and one frame
  plan for that generation.
- All validated HTTP responses remain byte- and header-equivalent to the
  previous accepted VJ result.
- Source-cold and checked-artifact startup are measured separately.
- Any performance claim is made only after multiple equivalent rounds with
  current source, package identity, build, and runtime metadata.

## Expected effect

The redesign removes the architectural dependency that currently couples every
direct call to full callee-plan admission. It does not claim a speedup until
the implementation passes the acceptance checks and the ordinary VJBlog
workload is rerun.

## Current semantic boundary audit (2026-10-13)

The semantic checker currently publishes `CheckedBodySummary`,
`CheckedBodyFact`, and `CheckedCallFact`. These are useful admission indexes:
they contain canonical type roots, checked conversions, callable uses, lambda
identities, host signatures, and authenticated call targets. They are not yet a
typed body because they do not encode statement order, basic-block edges, local
slot allocation, terminators, or executable operation operands.

The next implementation must extend the semantic publication record with those
missing execution facts. The record should be built while the checker already
visits the body and then sealed before source publication. `CheckedExpressionCfg`
may remain as a compatibility decoder during migration, but it must consume the
sealed record first. A source function without that record must fail admission
in the replacement path; it must not silently fall back to a second AST walk.

This separates two concerns that were previously conflated:

- semantic admission authenticates and seals a typed body;
- execution publication relocates that body into package-owned literal, capture,
  and type tables, then derives lazy frame and operation plans.

The existing body registry and source-generation in-flight futures now enforce
single-owner publication. They are concurrency and lifetime mechanisms, not a
substitute for the missing semantic typed-body product.

## Statement-order publication step (2026-10-13)

`CheckedBodySummary` now records the unique statement sequence while the
semantic checker is completing the function body. The sequence is immutable
source ownership metadata and is deduplicated by statement identity. It does
not change execution yet; it is the first control-flow input for the typed-body
publisher and gives the migration a measurable seam before replacing the AST
lowerer.

ReleaseFast build validation passed after this publication change. No runtime
or benchmark improvement is claimed until an execution consumer uses the
published sequence and semantic equivalence is verified.

## Eager frame and call-site hypothesis disposition (2026-10-13)

The current evidence does not support moving more work out of frame or
call-site admission as the next optimization. Source publication creates
stable call-site slots but defers the authenticated site and function plan
until a real entry crosses that boundary. In the checked-artifact lane,
call-site index restoration measured approximately 0.089 ms and the 97
function-plan materializations measured approximately 0.235 ms, with zero
deferred-body lowering events. In the source-cold lane, the remaining cost is
the first lowering of approximately 58 functions, about 15 ms in aggregate.

The owning redesign is therefore the typed-body boundary: semantic checking
must seal bindings, control-flow, storage identities, call targets, captures,
and literals once; executable publication must decode and relocate that
sealed product. Frame and call-site plans remain demand-driven consumers of
that product. No additional eager or lazy selector should be added to hide a
second AST lowering pass.

## Sealed typed-body owner (2026-10-14)

The replacement Rust engine provides the intended shape: semantic checking
produces `TypedProgram`, and CFG lowering consumes it as `TypedCfgProgram`
without source-name resolution. The C++ path now has the first equivalent
ownership boundary in `CheckedTypedBody`. It seals the checked statement
structure and expression facts, including final types, bindings, call targets,
and instantiated call signatures. Source deferred bodies must retain a sealed
owner before lowering is admitted; a missing owner is an admission error.

The current C++ CFG producer still consumes AST nodes internally, so this is a
migration boundary and not yet a performance result. The next implementation
step is to replace those AST reads with typed-body IDs and immutable operation
records, then compare the generated CFG against the existing checked product
before removing the AST producer.

The first consumer seam is now active: CFG expression type lookup, binding
lookup, call-target lookup, and instantiated call-signature lookup prefer the
sealed typed-body record. AST fields remain only as a compatibility fallback
for non-source aggregate inputs and syntax structure. This changes semantic
ownership; it does not yet remove the structural AST walk or claim a speedup.

Pattern binding is now on the same seam. Loop, conditional, and match lowering
prefer the sealed pattern type and binding records instead of reading checked
pattern fields from the AST. The AST remains available for pattern shape and
source structure while the operation-record migration is incomplete.

The semantic publisher also no longer performs a second post-check AST walk to
reconstruct type roots. The owner-indexed facts are refreshed after checking
and are now the sole input to summary construction. This removes duplicate
semantic traversal; it does not remove the separate AST-to-CFG operation
lowering pass yet.

The component freeze boundary was also corrected: lazy function declarations
are no longer inserted into the executable-body registry as completed bodies.
Only a concrete CFG may be published there; a lazy declaration remains on the
demand lowerer path. This prevents a registry hit from bypassing lowering with
the `UINT32_MAX` lazy entry sentinel.

## Unified owner admission (2026-10-14)

The package, component, and artifact boundaries now use one
`CheckedSourceProgram::body_owner_complete()` predicate. An executable source
owner is accepted when either its immutable executable tables are fully
admitted or its deferred lowering context contains every checked function
instance and its sealed typed body. A non-null lowering context without those
products is rejected consistently; it cannot enter a package closure and be
completed later by a second semantic pass.

This closes three previously separate admission paths:

- dependency package admission no longer treats `lowering_context()` as proof
  of a complete owner;
- deferred lowering remains legal, but only after semantic publication has
  sealed all function bodies needed by the owner;
- component and artifact publication apply the same owner rule as package
  publication.

The rule preserves the intended split: semantic checking is complete before
execution, while executable CFG lowering remains demand-driven. It does not
claim a performance improvement by itself. ReleaseFast build and
`make check-vj-component-tiers` passed after the change.
