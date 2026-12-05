# One checked body for instance discovery and lowering

Status: implementation contract, 2026-10-18. Portable body/reference encoding and
all six checked generic consumer cases remain open. This change does not close
that acceptance gate.

## Baseline and owning cause

The preceding sealed checkpoint is checked-callable-entry-20261018T065107Z.
Its six checked consumers fail at authenticated external callable admission.
CheckedExecutionInstances still copies every source CheckedBodySummary, discovers
calls and closures from it, then separately seals a CheckedTypedBody for deferred
lowering. Discovery dereferences expression AST locations. typed_body_for requires
an analyzer even when the checked payload itself has already been published.
A decoded typed body could not enter this collection boundary without recreating
an analyzer-shaped summary owner. That would preserve a replaced architecture.
Timing and memory improvement are unknown; no speedup or Node comparison is
claimed by this structural attribution.

## Selected boundary and alternatives

Use the same immutable CheckedTypedBody for discovery, specialization metadata
and deferred lowering. Seal only reached function bodies when discovery requests
them; do not eagerly seal every uncalled body. Semantic checking still checks the
complete transitive source graph before effects. Initializers already own their
sealed bodies and pass them directly to discovery. Delete retained summary copies
and the scan_summary execution interface. Summary remains temporary semantic
publisher input, not an additional execution authority.

Copy discovery roots, host signatures, exact bindings and callable expression IDs
at seal time. Closure identity and diagnostic source offsets belong to the sealed
structure. Discover calls before function-valued expressions, preserving generic
instantiation ordering. An immutable body cache joins later requests for the same
declaration and retains source-generation types/bindings as before.

A duplicate decoded summary, fake AST body or another generic evaluator is
rejected. This follows the shared typed control-flow representation described in
[Rust MIR](https://rustc-dev-guide.rust-lang.org/mir/index.html) and the separation
of generic bodies and concrete instances in
[Rust monomorphization](https://rustc-dev-guide.rust-lang.org/backend/monomorph.html).
It does not claim the full Rust architecture or implemented portable encoding.

## Invariants, lifetime, concurrency and failures

- The semantic publisher validates one complete body before collection. Referenced
  callable expression IDs must be unique, in bounds and have checked bindings.
  Host signatures retain compiler contract validation. Root and binding snapshots
  use checked records, never a rewalk of executable syntax.
- Discovery and deferred jobs share the immutable body cache.
  `typed_body_for` checks the cache under its mutex. On a miss it materializes
  a body from the package store when available, or seals a source analyzer
  summary. [Body cache](../../engine/cpp/include/vj/checked_execution_instances.hpp) ·
  [Retained-body fixture](../../engine/cpp/tests/support/checked_callable_entry.hpp)
- Source declaration, type and binding pointers remain generation provenance.
  They are not durable wire IDs; the portable codec must replace/authenticate
  those edges. No source-free package acceptance is claimed here.
- Sealing failure publishes no cache entry. Malformed callable metadata, missing
  summaries, bad roots and conflicting host identities fail before user effects.
  Existing diagnostics propagate through collection. Complete allocation-failure
  qualification remains open.
- No scheduler, value, GC/root, ownership, host-effect, cancellation, shutdown,
  promotion, deoptimization or concrete CFG acceptance boundary changes.
  There is no fallback to source traversal or another runtime.

## Migration and acceptance

1. Extend sealed metadata, then replace summary-based discovery and call scans.
2. Remove the collector's summary copy/index and redundant post-collection
   analyzer requirement. Keep exact declaration registration for first publication.
3. Prove ordinary and syntax-poisoned programs retain their results after source
   summary storage is removed. Rescan the retained immutable body after source
   AST location poisoning; roots, bindings, host signatures and lambda locations
   must remain unchanged. Keep malformed-entry rejection controls.
4. Qualify guarded Fast/Safe product/database, generic roots, numeric/signature,
   package re-export, ordinary async source/program/AOT and representative service
   regressions. Preserve six required portable-template failures explicitly.
5. Record final-condition and blocker-family closure as zero until their complete
   acceptance contracts pass. No new Node comparison is allowed before complete
   replacement correctness.

Backend/automation benefit: one execution metadata owner can later be transported
with checked packages. Agent benefit: one explicit publication/cache and failure
boundary. Placement: compiler checked-body core. Complexity: small owned discovery
vectors/maps, offset by removing retained whole semantic-summary copies. Performance
improvement and remaining effort are unknown.
