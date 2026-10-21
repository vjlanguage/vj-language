# Final expected-expression publication boundary

Date: 2026-10-14. Status: implemented, reviewed and verified with scoped source/artifact and ordinary Blog evidence.

Current Blog attribution has 21,176 body-fact publications and 4,974 refreshes
with 3.332 ms median inclusive wall cost. In delegating expected-type cases,
the ordinary checker publishes before the wrapper records its final conversion;
the wrapper must then refresh the same expression. Fix the completion owner,
without skipping semantic checks or discarding contextual evidence.

[Rust's coercion documentation](https://rustc-dev-guide.rust-lang.org/hir-typeck/coercions.html)
keeps adjustment evidence in in-progress type-check results and later makes it
explicit in THIR. VJ similarly keeps checked conversions and publishes its final
structure to checked CFG. This is a design comparison, not Rust semantic parity.
Compare a global suppression flag, an AST-identity cache and an explicit internal
completion parameter. Select the parameter: it identifies only the expression
being checked and requires no mutable checker-wide state or restored pointer.

## Boundaries and invariants

One internal expression checker performs the ordinary semantic work. Public
ordinary checking requests final publication; expected-type delegation requests
completion by its caller. Recursive child calls retain their ordinary or own
expected completion contracts. Registration still precedes recursion, preserving
stable preorder positions. Final inferred types, callable completion, semantic
roots, conversion checks and errors still execute. The expected wrapper records
its final adjustment before publishing. Specialized contextual lambda/call/array/
match/grouping handling continues to publish at that wrapper boundary.

The parameter changes no semantic eligibility or runtime tier. It is internal,
not a product selector or cached permission. No collector, scheduler, ownership,
thread or native ABI changes. Each recursion owns its parameter by value; no
pending publication queue crosses a nested function checker. Failures prevent
package sealing as before; allocation failure cannot expose a deferred body to
execution. Legitimate rechecks retain refreshed final evidence. Persisted package
schema is unchanged, but producers and artifacts are reacquired after source change.

## Acceptance and disposition

Use ordinary source and checked-artifact tests for numeric return conversion,
child/grouping preservation, contextual captured lambda and array elements. Reject
an invalid child in an uncalled body before main output. Product/compiler owner,
Fast product, middleware and Blog GA must pass before current ordinary Blog and
separate source/artifact acquisitions. Compare publication counts with equal
configuration while retaining semantic visits and exact response/shutdown oracles.
Report timing variation; neither fewer publications nor instrumented CPU proves
full throughput, memory or Node acceptance. C++ and test harness reviews apply.

Compiler-core placement removes replay for backend/automation startup and gives
agents an explicit completion boundary. Complexity is one internal parameter;
no second cache, global state or compatibility owner is introduced.

## Acceptance-discovered artifact boundary gap

The grouped numeric source case succeeds, but its fresh artifact is rejected by
CheckedFunctionCertificateCodec::valid_opcode: the certificate decoder bounds
opcodes by EqualFloat (32), although the checked CFG/runtime already admits
IntToFloat (33). This is an existing certificate coverage gap discovered by the
new source/artifact conversion gate. Expand the closed known-opcode bound to
IntToFloat; do not accept unknown values or bypass structural/type admission.
Wire layout and producer authentication remain unchanged. Test valid conversion
round-trip, reject the next unknown opcode, and rerun current product/artifact
checks. This owning-boundary repair is required for the stated artifact contract.


The next artifact run passes certificate admission and returns the correct value,
but prepends a CLI strategy/path banner to program stdout while source execution
is quiet. The exact-output oracle catches this independent ordinary-path mismatch.
Remove the legacy banner in explicit artifact and checked-cache routes so normal
program stdout has one contract. Diagnostics/errors retain stderr ownership;
no silent-output selector is added. The same source/artifact oracle verifies it.


A more explicit failure diagnostic also reveals source execution prints phase
banners. The initial statement that source was quiet was incorrect: its prior
oracle counted the output marker, not full stdout. Remove the remaining source
parse/execute progress banners as well, retaining requested lex/debug/build
outputs. The exact-output gate must use program output only for both ordinary
run lanes; this is a product output contract repair, not an output-filtering test.


The Blog GA invalidation harness used CLI banner text as evidence of artifact
selection. Replace that retired output coupling with authenticated startup trace
checks: valid/explicit artifact launches must report positive digest validation
and no source admission/lowering; stale source launches must parse and lower,
with exact expected program stdout. Keep both dependency mutations and immutable
explicit artifact checks. A preliminary VJ-only startup acquisition attempted an
old artifact after GA stopped early; its incompatible-producer rejection is
retained as failed evidence. Rebuild through the corrected GA before reacquisition.

## Current verified result

Evidence: `../plan/evidence/expression-completion-20261014T130955Z/`.
The internal by-value completion owner removes only the delegating expression's
intermediate publication. Three current ordinary detailed runs each retain 16,202
inserted records, 13,368 expression visits and 3,469 statement visits. Publications
are 17,154 and refreshes 952, versus historical 21,176 and 4,974: 4,022 fewer
publication attempts without fewer semantic visits. Remaining refreshes are not
assumed redundant. Inclusive publication wall median is 3.018080 ms (range
3.003972–3.135581, sample SD 0.072257). Historical diagnostic median was 3.331810;
no whole-startup speed or isolated uninstrumented gain is inferred.

Fast/Safe product checks pass, including conversion certificate round-trip and
unknown opcode rejection. Ten compiler-owner cases pass; three conversion cases
verify exact source/artifact program stdout and successful execution, while the
uncalled invalid child requires its exact missingValue diagnostic before effects.
Owner, middleware, revised invalidation and full Blog GA pass. C++ and Python
reviews have no remaining findings. Five current ordinary runs validate 325 full
responses; the distinct long limiter window validates 2,049 responses, four
collection attempts, unchanged logical database contents and shutdown exit zero.

Source-cold and fresh artifact cohorts are separate. Their current listener
medians are 48.221 and 11.934 ms with retained variation; whole-application-ready,
first response and all independent performance acceptance remain unknown. The
current producer makes earlier cohorts historical. No Node comparisons ran.
