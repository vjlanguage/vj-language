# Current correctness prerequisite and final acceptance

The pre-comparison prerequisite and the final replacement goal have separate
contracts. This distinction follows the existing G1–G5 acceptance inventory;
it does not remove any final requirement.

The current prerequisite accepts the sixteen declared P1–P8 and L1–L8
obligations for the pinned macOS/arm64 ReleaseFast and ReleaseSafe products.
Its evidence includes the current guarded builds, 124 maintained qualification
jobs, 128 process-entry checks, six worker populations, eight native host-service
control configurations, and 36 five-tier root configurations. Requalification
does not enlarge those fixed populations.

The refresh repairs two evidence joins: affected observer consumers point to
their post-repair executions, and the installed-input inventory includes four
previously omitted semantic standard-library artifacts. It also binds the actual
test executables to the guarded build commands that executed them.

The prerequisite seal authenticates an immutable payload manifest covering raw
native outputs, commands, terminal receipts, debugger scripts, verification code,
and archived executables. The parent build and qualification evidence remains
bound through its existing sealed manifest. A workload checker verifies the new
manifest and every payload before launching comparisons and again at completion.
Source and installed-product identities remain independently checked.

Passing this prerequisite admits fixed ordinary-path equivalence acquisitions.
It does not establish complete workload equivalence, performance, portability,
or the eight-condition final goal. Performance scoring still requires equivalent
input handling, business logic, output, errors, side effects, background work,
cancellation, and shutdown for the exact measured workload. Each performance
metric and startup lane remains independent; missing evidence remains unknown.

Current evidence: [sealed prerequisite](../plan/evidence/correctness-refresh-20261019T075513Z/correctness-prerequisite-seal.json) (unavailable)
and [accepted obligations](../plan/evidence/correctness-refresh-20261019T075513Z/accepted-obligations.json) (unavailable).
