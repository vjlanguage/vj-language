# Final-goal audit: reset probe validity

Date: 2026-10-17 Asia/Singapore. Overall RED. Full goal remains active.
No registered blocker closes in this checkpoint. The original historical failure
remains an unresolved failed acquisition, not a proved native propagation defect.

| Original final condition | Disposition | Current evidence / limit |
|---|---|---|
| 1. Legacy ordinary-path retirement | Unproven | Complete transitive ownership audit absent. |
| 2. Express/Blog shared package/runtime | Scoped integration pass | Fresh source/program/AOT gates validate 240 responses; full equivalence remains incomplete. |
| 3. Five coordinated mechanisms | Unproven | Prior six promotion cases remain valid for unchanged producer; full tier matrix incomplete. |
| 4. Packages/artifacts/invalidation | Unproven | Prior source/build qualification remains scoped; full matrix incomplete. |
| 5. Lifecycle/cancellation/GC/effects/shutdown | Historical failed acquisition unresolved | Current C12 passes. Original pre-reset request lifetime remains unproven. No unique historical cause claimed. |
| 6. Source-cold/artifact startup | Unproven | No accepted measurements. |
| 7. Throughput/p95/CPU/memory | Unproven | Six categories and Node ratios unknown. |
| 8. Complete current equivalent evidence | Unproven | Current scoped cohort authenticated; final coverage incomplete. |

## Retained executable and controlled attribution

Cohort: `docs/plan/evidence/reset-ack-attribution-20261017T134544Z/`.
The historical executable is copied byte-for-byte from the failed acquisition's
input archive. Its SHA-256 is 5753defe5fd4b29d3f4ef0d8c774c4b794fb899e17c1d4273c32e2cc4aac697d.
No current-header reconstruction or production compatibility selector is used.

The relocated historical source replay fails migration with a missing HTTP nominal
anchor; that failure is retained and does not establish a cancellation result.
The same-generation explicit checked packages do replay: quiet Blog execution
passes 71 validated responses. These are historical package observations, not a
source replay, current acceptance, or performance comparison.

A 100 ms delay after observing database parking lets both historical and current
requests finish with HTTP500 before the initial cancellation check. The configured
SQLite busy budget is 100 ms. A controlled historical 150 ms delay after the initial
pending check then reproduces the exact missing-abort error while retaining an
HTTP500 response peeked before RST. In the subsequent wait, all 801 sampled owner
stacks are in HostLoop/us_loop_run/kevent; worker stacks wait on condition variables.
That reproduction is an expired-probe false attribution, not owner-thread SQL
blocking. The initial blocking hypothesis is rejected for this reproduction.

The original source-lane acquisition has neither a pre-reset completion witness
nor reset timestamps. Matching a symptom and trace shape cannot uniquely prove
that original cause. Its failure remains retained, its blocker remains open, and
passing retries do not close it. No claim of complete cancellation correctness is
made from these diagnostics.

## Implemented evidence correction

Design, invariants and acceptance were recorded before maintained changes in
`docs/design/vj-reset-probe-validity-2026-10-17.md`.
The checker now rechecks the socket after trace parsing/record writing and directly
before configuring deliberate RST/closing. A readable final check retains bytes,
its timestamp and an exact raw completion witness. It fails the probe with
resetAttempted=false; cleanup closure is not claimed to have a particular wire
packet shape. An authenticated completed-before-reset observation leaves the two
cancellation nodes unknown. It cannot count as cancellation success.

The existing post-attempt completion witness remains because a final peek cannot
atomically order remote completion and local close. No runtime patch, timeout
extension, retry-until-pass acquisition, fabricated completion event, benchmark
selector or weaker response/side-effect check is introduced.

The current negative control injects the same 150 ms client-record delay and is
correctly rejected before deliberate reset: setup 2 observed, cancellation 2 unknown.
Its retained failure is expected negative evidence, never a successful workload
response. The new witness-forgery test checks identity, timestamp ordering, raw
event presence, and a false attempt flag. All 13 reporter and 8 response-oracle tests
pass; Python review has no scoped findings.

Placement is product verification. Backend and automation development benefit
from accurate lifecycle diagnosis. Agent verification distinguishes terminal
responses from lost cancellation. Complexity adds one final socket check and an
explicit non-attempt state; performance improvement remains unknown.

## Current product evidence and quantitative disposition

The installed producer remains 76705a2db33edbb56aa2b51395e57afe6bb5952507cfccdc7de590e36cc86fc0,
with matching retained bytes and compiler alias. Runtime/compiler/build/application
input bytes are unchanged from native dependency qualification; the exact source
identity set and reuse limit are retained in suite-reuse-proof.json and
unchanged-runtime-inputs.json. Fast/Safe suite records are reused only for that
unchanged scope, not represented as newly executed builds.

Fresh services-final validates 8 Express and 72 Blog responses per lane across
source/program/AOT, including headers/status/body, database effects, cancellation,
independent progress and shutdown. All 240 pass with stable declared inputs. C12
passes. Cancelled and negative-control responses count zero. Supplemental manifests
bind current checker/reporter/test bytes and unchanged native build tooling.

G remains 1 scoped pass, 1 historical failed acquisition, 6 unproven; R4/I4/C12 pass;
B remains 1 unresolved observation; P remains 0 accepted and 6 unknown. No new Node.js
comparison or overall completion/duration estimate is produced. Full semantic,
lifecycle and ownership qualification remains required, alongside the historical
probe's unresolved original lifetime.
