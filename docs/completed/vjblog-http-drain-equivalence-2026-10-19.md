# Blog native-write drain equivalence

The current ordinary Blog API now preserves an admitted write on normal
shutdown in both VJ and the Node application. The baseline proved a concrete
policy mismatch: after three native writer-lock witnesses and SIGTERM, VJ
returned 201 and retained a post/revision; Node aborted the request, returned
500 and retained neither. The failure, exact owner source and observation
helper identities are preserved.

The existing Node application shutdown owner now stops admission and waits for
HTTP drain before database close. Client disconnect still cancels the request.
Fatal causes are recorded and cancel requests before joining the existing
shutdown promise, including a fatal failure arriving during graceful drain.
No VJ compiler or runtime source changed in this checkpoint. The design and
official Node HTTP reference are recorded in the
[boundary decision](../design/vjblog-http-drain-equivalence-2026-10-19.md).

Acceptance on the pinned macOS/arm64 ReleaseFast and ReleaseSafe products and
Node.js v24.14.1:

| Population | Current result |
|---|---|
| Source/program/AOT pending insertion: complete drain, client cancellation, cancellation during drain | 18 matching case pairs, zero differences |
| Completed drained post responses | Six matching pairs; 201, exact body, required headers and post/revision effects validated |
| Native pending-write cancellation | Twelve matching pairs; exact rollback, database/file/schema state and exclusive lock release validated |
| Current Express/Blog API after application change | 250 matching pairs, 500 validated responses, zero differences; 42 Blog route patterns |
| Current publication worker after application change | 36 matching case pairs, zero differences |
| Current owned subprocess receipts across these populations | 126 terminal, expected exits, no forced retirement |
| Node lifecycle/startup controls | Six pass, including native read completion, disconnect during drain and fatal escalation |
| Node database controls | Fourteen pass |
| New drain oracle controls | Six pass |
| Existing Blog/worker oracle regressions | Ten and six pass |

Three consecutive external SQLite busy probes establish pending native write
ownership before action; a ready socket or sent request alone is insufficient.
Actual listener refusal is required. Handshake timeouts and resets remain
inconclusive. Failed response headers/body and incomplete body bytes are retained
before semantic validation. A retained acquisition that encountered a listener
handshake timeout was superseded by fresh runs using the corrected observer.

Python and JavaScript review covered the new checker, optional artifact entry
argument, shutdown owner and lifecycle tests. The evidence sealer authenticates
current sources, commands, producer identities and accepted-record joins; the
maintained acquisition checkers own semantic validation. The payload manifest
includes raw output, state, receipts, failures and selected archived source bytes.
No old sealed cohort was modified. Repeated API/worker qualifications replace
their current identity scope rather than increasing their population counts.

The change belongs to the workload application and validation tools. It improves
backend deployment correctness and makes shutdown behavior independently
inspectable by agents. The complexity cost is the existing shutdown error list,
one application branch, a bounded native-work fixture and explicit evidence
oracles. It introduces no product execution selector or duplicate runtime.

Application filesystem and computation pending-work lifecycle equivalence remain
unaccepted. All six performance metrics and Node ratios remain unknown; the
finite SQL barrier is correctness evidence and is excluded from performance.
The full goal remains active and incomplete, with no newly closed final-goal
condition inferred from these fixed-population counts.

[Verification](../plan/evidence/http-drain-20261019T081859Z/verification.json) (unavailable)
· [Seal](../plan/evidence/http-drain-20261019T081859Z/seal.json) (unavailable)
· [Progress board](../plan/metrics/CURRENT.md)
