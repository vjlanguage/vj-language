# Final-goal audit: module initialization graph core

Date: 2026-10-18 Asia/Singapore. Status: RED, full replacement incomplete.

[Current indicators](metrics/CURRENT.md) and
[authenticated acquisition](evidence/initializer-graph-core-20261018T004706Z/acceptance-scoped.json) (unavailable)
are the current evidence boundary. The implementation decision precedes this
change: [initialization graph](../design/vj-module-initialization-graph-2026-10-18.md).

The core owns module witnesses, ordered dependencies and initializers. It validates
all retained rows, independent storage membership, cycles, conflicts and bounds,
then computes an iterative dependency postorder for one root. Fast/Safe maintained
product suites each pass18 negative catalog controls and45 admission+5 scheduling
allocation failures. Product/database R4, current Fast I4 and registered C12 pass.
Exact source inputs, producers, test executables, receipts and raw acquisitions
are authenticated; performance remains unknown.

This is an intermediate implementation boundary, not product-path acceptance.
No runtime selector was added. Source compilation, checked provider loading,
complete storage units, root metadata and artifact restoration still require graph
construction and transport before the new core can replace the old flat schedules.
Both ordinary product defects reproduce on the current exact producers.

| Original final requirement | Current result | Missing proof / contradiction |
|---|---|---|
| Legacy architecture no longer owns ordinary execution | Incomplete | Ordinary compiler still publishes the legacy provider flat schedule |
| Express and Blog use one unified package/runtime model | Scoped integration passes; final condition unproven | Broader semantics, lifecycle and tier matrix incomplete |
| All five mechanisms are coordinated tiers | Unproven | Full representative tier-transition/fallback evidence absent |
| Packages, artifacts, promotion, fallback and invalidation correct | Contradicted | Source/checked initializer order and consumer reachability differ; graph transport and portable templates incomplete |
| Lifecycle, cancellation, GC, effects and shutdown pass | Incomplete | Registered controls pass; original reset attribution and full gate remain open |
| Source-cold and artifact startup independently pass | Unknown | No authorized current equivalent Node measurements |
| Throughput, p95, CPU and memory independently pass | Unknown | No accepted current quantitative measurements |
| Every result has current reproducible equivalent evidence | Incomplete | Current scoped evidence is retained; full final workload evidence absent |

G0/8, R4/4, I4/4, C12/12, B2 open, P0 accepted/6 unknown. Populations overlap
and must not be summed or weighted. No expected speedup, remaining duration or
completion percentage is claimed. No Node comparison ran.

The next implementation boundary is source/provider graph capture and authenticated
storage/artifact transport, including modules with no executable bodies and public
re-export roots. Then remove the old schedule publishers and re-run equivalent
ordinary source/program/AOT failures and the complete package matrix. Do not close
B2 from core unit tests or this limited service acquisition. B1 remains open for
original reset acknowledgement attribution and broader lifecycle acceptance.
