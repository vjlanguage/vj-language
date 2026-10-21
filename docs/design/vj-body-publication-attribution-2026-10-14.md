# Checked body fact publication attribution

Date: 2026-10-14. Status: implemented, reviewed and verified with scoped ordinary-product evidence.

The isolated module call-registry reset costs about 0.43 ms in current Blog
startup, insufficient to explain the dominant type-validation scope. Attribute
checked body fact publication before selecting a representation redesign.

## Boundary and invariants

Under the existing semantic detail switch and module filter, measure the existing
publish_checked_body_fact owner after a real active summary is selected. Count
attempts, new records and refreshes separately. Inclusive monotonic wall time
covers fact copying, indexing, structure publication and type/root metadata. It
excludes recursive semantic expression checking performed before publication.
Refresh counts are semantic observations, not proof of unnecessary rechecking.

Keep counters in the thread-confined TypeChecker; use only trivial scalar fields
because its current init/destroy lifecycle clears the aggregate. The RAII timer
retains the checker until return/unwind, includes exceptional publication attempts
and never owns source/heap references. Configure observation when source context
is set; reset clears counts, destroy reports before clearing state. Disabled
observation reads no clock and emits no output. No global aggregation, selector,
root, cache, serialized field or admission permission is introduced. Semantic
mutation, allocation failure and package completion retain their current owner.

## Acceptance and disposition

Run guarded Fast product/build, owner/compiler-owner, middleware and Blog GA
before ordinary source acquisition. C++ review checks scalar lifecycle, disabled
clocks, RAII and counts. Retain exact source/binary/config and failures. Separate
detailed diagnostic and source/artifact startup cohorts. Fine timing adds clock
overhead and must not establish speed, CPU per response or Node parity.

Compiler diagnostic placement supports backend startup investigation and agent
repair. Complexity is a few trivial checker counters and one local scope. Only
confirmed cost justifies subsequent owning representation changes. Full language,
five-tier, lifecycle and performance acceptance remain independent requirements.

## Result and next boundary

Evidence: `../plan/evidence/body-publication-attribution-20261014T130311Z/`.
Every detailed round has 21,176 application publication attempts, 16,202 inserted
records and 4,974 refreshed records. Inclusive wall totals are 3.284943,
3.380795 and 3.331810 ms. The scope includes entry and dependency analyzers;
these are not dependency-only totals or uninstrumented cost estimates.

Source inspection confirms a completion replay: type_check_expr_with_expected
can delegate to type_check_expr, which publishes, then adjust the expected
conversion and publish the same expression again. Contextual adjustment may
require a final refresh. Compare suppressing only that delegating expression's
intermediate publication with preserving immediate child publication; do not
skip checking or infer that all refreshes are redundant. The next redesign needs
nested/contextual/lambda/call/conversion ownership and failure proofs first.

Guarded Fast product/build, owner/compiler-owner, middleware and Blog GA pass.
Five normal source runs validate 325 complete responses and exit zero, without
publication diagnostic output. C++ review has no findings. Current source and
fresh artifact startup are independently reacquired; full performance and every
Node ratio remain unknown. No Node comparisons ran.
