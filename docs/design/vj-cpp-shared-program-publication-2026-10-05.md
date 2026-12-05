# Shared C++ program publication

Status: implemented and accepted for the retained Native source correctness scope.
This is the executable-data publication
boundary; it is not the complete artifact format, ordinary artifact loader, or
an authenticated source cache.

## Owning problem

Source compilation validated complete numeric CFG data in the product runner,
then constructed a shared const source owner. Decoded transport tables had no
corresponding publication boundary. The public instance factory also accepted a
nonempty owner without requiring complete executable-data admission. These were
ownership and correctness gaps in engine product integration.

## Contract and data flow

Both source construction and decoded owned tables now converge on
`CheckedSourceProgram::publish_tables`. Source construction transfers its tables
through the consuming `publish` method. Publication performs complete metadata,
function-body, capture, program-call, aggregate-layout, host-call, exact type-flow
and required-type-completeness admission. It derives aggregate layouts from the
checked type graph and returns shared const ownership only on success. Failure
releases the private construction data and creates no runtime values or hosts.

`admit_program_functions` validates complete callable graphs. The verified entry
may take parameters for an embedding invocation. `admit_program_cfg` additionally
requires the zero-argument, nonclosure product entry; the existing transport codec
continues to use that stricter admission. Publication derives both admission
properties from verified functions. Neither property has a public setter.

`CheckedProgramInstance::instantiate` requires executable-data admission before
binding a fresh store, layouts or literals. Product compile and run additionally
require product-entry admission before runtime setup or user effects. A lowered,
nonempty source construction object therefore cannot bypass publication through
the public instance API. Parameterized embedding graphs receive full body/type
validation and cannot acquire product-launch authority merely by being nonempty.

All five C++ strategies consume this common representation. The build flags
continue to choose execution strategy, not different checking semantics.

## Trust and failure boundaries

Executable-data admission does not authenticate an artifact producer, compilation
identity, source graph or host nominal declaration provenance. The future outer
artifact owner must check its compatibility/integrity contract and establish its
trust policy before publishing decoded data. A direct artifact is that program;
a valid payload alone does not prove equality to independently supplied source.
No automatic source reuse is enabled by this change.

Publication may allocate and can report allocation failure through the existing
product compilation exception boundary. Runtime instantiation failure leaves the
shared program and other instances unchanged. Views retain their immutable table
owner and instance-bound storage until they retire.

## Product disposition

This boundary supports backend and automation applications by making compiler
output shareable without retaining frontend or process-local resources. It gives
agents one admission boundary to inspect and verify. Its placement is the C++
compiler/engine core, not a standard-library or platform feature. Complexity is
one shared publication factory, one consuming source method, and separate private
callable/product-entry admission properties. Existing duplicated runner-side
publication is removed; no legacy execution adapter or new product selector is
introduced. Rust is outside this change.

## Acceptance and remaining integration

Acceptance uses complete frontend tests, fresh Native ordinary source cases and
representative application read/write correctness. The lifetime regression
publishes source data, destroys the frontend, encodes/decodes and republishes,
checks deterministic encoding and malformed/empty rejection, and binds independent
stores with cross-arena rejection and stable views across movement and owner release.
The instance gate has a regression for a valid nonempty unpublished source owner.

No startup or throughput improvement is inferred. The prior five-strategy
comparison qualifies its recorded binary generation, not this modified generation.
Fresh comparative performance is required before assigning those ratios here.

The remaining product work is the bounded artifact envelope and trust/provenance
contract, atomic writing/loading in ordinary build/run, broader entry-point parity,
five-strategy fresh product gates and equivalent cold/warm performance acquisition.
The default product cutover and the overall goal remain unaccepted.

## Accepted generation

Evidence: [`cpp-shared-program-publication-retry-2-2026-10-05`](../plan/evidence/cpp-shared-program-publication-retry-2-2026-10-05/README.md) (unavailable).
The final frontend suite passes, including direct callable/product-entry assertions.
A fresh Native product passes 12 source cases and 210 valid application responses
(190 reads, 20 persisted edits). Final storage rows are independently queried.
The executed authenticator checks exact frontend/build commands, product flags,
all CPP-BUILD runtime files, negative effects, report contracts and lifecycle.
All 18 owned command groups are retired; 44 Rust/Cargo identities remain unchanged.
General and C++ read-only review have no remaining actionable source findings.

The first generation is excluded after the instance-gate review correction and
controlled cancellation. Retry-1 records the pre-assertion accepted generation;
retry-2 binds the final source. Their records are retained separately.
No additional throughput/startup score or five-product artifact acceptance follows
from these correctness acquisitions. The direct runner rejection branch is checked
by source review; the frontend assertions exercise the same admission properties
and stricter transport gate, without linking the full runner into that test.
