# Current correctness prerequisite and bounded equivalence

The current macOS/arm64 ReleaseFast and ReleaseSafe products pass the sixteen
declared VJ correctness obligations. This prerequisite admits equivalent-workload
correctness acquisitions; it does not accept the eight-condition final goal.
See the [boundary decision](../design/vj-correctness-prerequisite-evidence-2026-10-19.md).

The audit bound 56 installed inputs, 26 actually executed test products, eight
native service control configurations and 36 five-tier root configurations to
the sealed current builds. The existing qualification population remains 124
jobs, 128 entry checks and six worker lane populations; repeated verification
does not increase those counts. Four semantic artifacts were added to the new
gate inventory, and affected observer consumers now reference post-repair jobs.
Historical sealed evidence was preserved.

The ordinary Blog worker matches Node.js v24.14.1 in 36 case pairs across
source, program and AOT entry paths and both build configurations. Cases cover
missing schema, due publication, repeat idempotence, two loop iterations,
observable SQL failure and active native cancellation. There are 30 matching
JSON result pairs, 72 terminal worker processes and zero differences. The
seven-post dataset includes future, null-time, draft, archived and already
published exclusions. Validation checks full logical database/schema state,
owned files, actual exits and post-cancellation lock release. Only publication
timestamps first proven within the observed commit window are normalized.

Current Express-shaped HTTP and Blog API acquisitions also pass: 53 Express
and 72 Blog case pairs per configuration, totaling 250 pairs and 500 validated
responses with zero differences. Blog covers 42 route patterns. Status, body,
required headers and business effects are validated by the maintained acquisition
checkers. Supplemental verifiers check producer identities, exact invocation
vectors, terminal ownership, accepted-record joins and sealed payload bytes;
they do not independently rerun all semantic oracles.

The worker oracle has six passing unit controls, including rejection of modified
raw prerequisite evidence. Python review accepted its semantic checks and the
supplemental invocation verification. A stdout polling race found during review
was removed by parsing the same complete captured snapshot.

These are backend and automation validation tools, outside the language core.
Their benefit is reproducible deployment-failure, publication and lifecycle
evidence that agents can inspect and repair. The complexity cost is bounded
fixture/oracle code and explicit provenance manifests; no runtime execution
selector or alternate application path was introduced in this checkpoint.

The goal remains active and incomplete. Pending-work database, filesystem and
computation cancellation and full application shutdown equivalence still need
acceptance. Source-cold, checked-artifact, baseline, promoted, AOT and steady-state
performance remain separate future acquisitions. All six performance values and
Node.js ratios remain unknown. No final-goal condition is newly declared closed.

Evidence:

- [Prerequisite and worker verification](../plan/evidence/correctness-refresh-20261019T075513Z/verification.json) (unavailable)
  and [seal](../plan/evidence/correctness-refresh-20261019T075513Z/seal.json) (unavailable).
- [Current HTTP verification](../plan/evidence/current-http-equivalence-20261019T081447Z/verification.json) (unavailable)
  and [seal](../plan/evidence/current-http-equivalence-20261019T081447Z/seal.json) (unavailable).
- [Quantitative decision board](../plan/metrics/CURRENT.md).
