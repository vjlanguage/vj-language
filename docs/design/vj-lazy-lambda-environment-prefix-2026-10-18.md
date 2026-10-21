# Publish the lazy lambda environment prefix

Status: implemented and qualified for the identified prefix defect; full replacement acceptance remains unproven.

## Failure and owning boundary

The retained v5 product test fails during a concurrent nested link with
`targetSlot=1/1` after seven preceding runs passed. The parent body already
contains MAKE_CLOSURE, while the target lambda still has a parameter-only lazy
descriptor. This is a valid locked partial-publication state; the source catalog
omits the captured-local prefix that its own lowerer will reserve.
Evidence: `../plan/evidence/dependency-binding-20261017T173624Z/` records
`publication-repeat-v5-7.*` and the exact retained `product-v5-fast` identity.

The source lowerer reserves parameters first, then every ordered capture index,
including holes for globals. Constructors use parameter_count + capture_index.
These positions are already checked semantic facts, not work discovered by
execution. Publish that minimum frame prefix in the lazy lambda descriptor.

## Comparison and invariants

This follows the shared-frame principle used in
[V8 baseline code](https://v8.dev/blog/sparkplug): the compiler should preserve
the established frame contract across execution states. VJ's concrete capture
order is defined by its own checked lambda facts and existing lowerer.
Adding lock scope cannot repair a valid intermediate shape. Deferring target-slot
validation would add a new completion obligation despite having the necessary
layout information; reject that alternative and keep the validator strict.

Local count is at least parameters + all capture indices, with overflow checked
before allocation/narrowing. Nonglobal capture roots use the lambda's concrete
type substitution and checked capture order. Global holes keep zero roots.
SSA value count remains parameter-only; capture loads and remaining body locals
are deferred. A completed body cannot shrink the published minimum local extent.
No frame, value, scheduler, GC, cancellation or host-effect implementation is
added. All tiers and artifact admission retain the same strict capture rules.

## Lifetimes, concurrency, failure and migration

Prefix vectors own canonical type words and retain no new source pointers.
Checked lambda/source generation owners already outlive deferred lowering.
Construction allocates before source publication; failed type/overflow checks
discard the unpublished candidate. Runtime materialization may interleave with
linking because both snapshots now describe the same capture prefix. Existing
publication locks and body transactions remain unchanged. No compatibility
adapter or environment selector is introduced; changed producers invalidate
earlier packages under the existing exact-generation policy.

## Acceptance

A deterministic regression materializes only the parent, proves its lambda is
still lazy, links that partial source, then completes/exercises it and validates
the result. Forged source/target capture slots must still reject. Also retain
the failing acquisition and run the original concurrency case, generic captured
types, globals and closure/resource gates in Fast/Safe and representative apps.
Passing repeated schedules does not prove all concurrency behavior.

Backend and automation code benefit because valid closure-containing packages
remain linkable during promotion. Agent repair gets an explicit deterministic
state, rather than relying on repeated scheduling. Placement is compiler source
declaration publication; cost is one already-required environment-prefix vector.
Numeric startup/performance improvement is unknown and requires separate evidence.

## Partial-link scalar admission boundary

The v7 strict canonical capture check passes after publishing the prefix, but
partial linking still rejects: structural scalar admission reconstructs lazy
locals from parameters only and drops the published capture-root storage types.
Retain this failure in `prefix-link-diagnostic-v7.*`. At the common program
admission boundary, reconstruct each nonzero lazy prefix root into its canonical
scalar storage type before checking closure layouts. Require dense extent,
valid nonvoid storage and consistency with existing parameter storage; globals
remain absent zero-root holes. Both raw and internal relocated-certificate
admission use this boundary. Complete bodies continue deriving storage from CFG.
This transfers existing checked facts; it creates no execution or eligibility
cache and does not infer authority from closure constructors.

## Verified acquisition

`prefix-final-fast-v10.*` and `prefix-final-safe-v10.*` pass all six requested
suites. The deterministic parent-only link, forged-slot rejection, global zero
hole, concrete Int/String generic captures, malformed extent/root/parameter
rejections and original eight publication races pass. The malformed Void-root
fixture's initial missing type failure is retained; a real global initializer
makes its rejection premise explicit. Ordinary service240, separate diagnostic240,
computation9/42, import78, initializer30, authority10, promotion6 and generic
source/program/AOT five-command checks pass on the retained v10 producer.
See the dated lambda-prefix requirement audit and metrics checkpoint. This closes
the identified B3 defect, not complete concurrency or overall goal acceptance.
