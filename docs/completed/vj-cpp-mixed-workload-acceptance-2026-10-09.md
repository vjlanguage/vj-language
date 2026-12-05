# C++ mixed-workload acceptance — 2026-10-09

## Accepted scope

The exact C++ product generation below passed the fixed, semantically equivalent D14K mixed workload through ordinary source and artifact product run paths. Ten rounds passed every independent threshold against both Node.js comparison modes. This completes the mixed-workload stage; overall language acceptance still requires the remaining startup, representative-workload, installation, and lifecycle gates.

- Product SHA-256: `9f9d47605effea77469f29c3c028b4061d4c99e273fc9938f3f8e5ecf7b8b258`
- Platform, compiler flags, Node version, application, dataset, commands, and byte identities are retained in the linked acquisition files.
- Runtime changes were confined to C++; evidence scripts and project documentation were updated separately.
- Two native workers and two file connections remain the independent resource limits.

## Ten-round measurements

Values are medians with observed minimum–maximum in parentheses. Startup is launch to first validated health capture, including evidence I/O. Separate listen readiness and filesystem page-cache coldness are not measured by this stage.

| Variant | Startup ms | Write p95 ms | CPU ms/valid response | Peak RSS MiB | Requests/s |
|---|---:|---:|---:|---:|---:|
| vj-source | 60.281 (57.745–69.693) | 70.810 (68.697–76.718) | 1.765 (1.755–1.883) | 53.789 (53.391–54.922) | 782.510 (714.460–790.350) |
| vj-artifact | 51.321 (44.984–65.320) | 73.189 (70.938–82.827) | 1.776 (1.754–1.976) | 34.828 (34.469–35.312) | 778.902 (691.613–792.666) |
| node-sync | 79.953 (69.000–127.585) | 50.970 (46.224–62.252) | 1.717 (1.596–1.778) | 103.828 (97.578–104.375) | 565.443 (549.889–613.166) |
| node-workers | 87.042 (80.614–91.393) | 115.432 (112.475–127.040) | 1.863 (1.776–2.092) | 131.492 (122.234–131.922) | 630.044 (545.185–692.608) |

Write p95 is accepted separately, without compensation from faster throughput or lower memory:

| Comparison | Median paired write ratio | Worst paired write ratio |
|---|---:|---:|
| vj-source/node-sync | 1.3826× | 1.5228× |
| vj-source/node-workers | 0.6178× | 0.6416× |
| vj-artifact/node-sync | 1.4134× | 1.6327× |
| vj-artifact/node-workers | 0.6352× | 0.7034× |

All 320 per-round floors passed: startup, aggregate p95, write p95, lifecycle-read p95, background-read p95, CPU per valid response, peak RSS, and throughput. The full-precision absolute values, variation, and individual round ratios are in the analysis JSON. No average offsets a failed round or metric.

## Correctness and ownership evidence

- 121 semantic commands passed. Source admission requires complete validation of every transitive source owner, including uncalled bodies, before lowering and execution.
- 1,116 read qualification responses and 32 write/failure cases passed. Transaction failure checks preserved atomic state.
- Fourteen exact selected ASan/UBSan component gates passed, including cancellation/retirement, connection and worker ownership, HTTP rejection/close/drain, and scheduler/host lifecycle.
- Ten rounds validated 560,000 responses, 16,000 lifecycles, and 96,000 revisions, including persistence checks before and after shutdown. All 80 client/server process groups across 40 lanes retired with exit 0.
- Final runtime/build source pins, product binary, workload inputs, and artifact execution pins were authenticated.

## Root cause and implementation

Historical same-workload traces localized write tails to database admission rather than write CPU. The cost inventory identified 2,400 search statements consuming about 20.1 seconds of native CPU, while native writer stack samples were dominated by SQLite default BUSY sleeps. These are historical diagnostic costs; their overlapping wall sums are not exclusive HTTP latency or new-generation causal fractions.

The replacement boundary is one pool-owned FIFO writer execution intent. It publishes readiness under the same mutex as read admission, waits outside native workers, preserves exact ticket and lease generation ownership, and retains cleanup authority through retirement acknowledgement. Query preparation, synchronous queries, and retained-frame stepping share an atomic publication gate. Ordinary Execute, classified standalone write Query, and COMMIT use the same product policy. Deferred BEGIN and ROLLBACK retain their lifecycle contracts. No SQL text, route, dataset, prepared benchmark lane, larger pool, or reduced durability selects the policy.

The first integration failed real response correctness: Ready parked both old connection owners before an unbound writer could acquire a slot. The corrected state requires both native read-lock readiness and a real healthy connection before an unbound writer becomes Ready. A bound COMMIT uses its own connection. The two-connection cycle has a regression; the failed acquisition remains archived and was never treated as a performance score.

## Reproduction and retained evidence

- [Ten-round analysis](../plan/evidence/cpp-writer-connection-budget-ten-rounds-20261008T154836Z/acceptance-analysis.json) (unavailable)
- [Requirement-by-requirement audit](../plan/evidence/cpp-writer-connection-budget-ten-rounds-20261008T154836Z/completion-audit.json) (unavailable)
- [Workload command](../plan/evidence/cpp-writer-connection-budget-ten-rounds-20261008T154836Z/mixed-command.json) (unavailable)
- [Independent replay command](../plan/evidence/cpp-writer-connection-budget-ten-rounds-20261008T154836Z/replay-command.json) (unavailable)
- [Product build command](../plan/evidence/cpp-writer-connection-budget-product-20261008T154309Z/build-command.json) (unavailable)
- [Product source identities and snapshot](../plan/evidence/cpp-writer-connection-budget-product-20261008T154309Z/source-identities.json) (unavailable)
- [Exact component population](../plan/evidence/cpp-writer-connection-budget-components-20261008T154309Z/population-check.json) (unavailable)
- [Design and failed-candidate history](../design/vj-bounded-native-execution-turn-2026-10-08.md)

To reacquire, copy the retained acquisition script into a new unique directory under `docs/plan/evidence/`, preserving its authenticated product/workload references, then execute it. Completed directories are immutable inputs, not reusable output locations. Rebuilding requires a new prefix and fresh binary identities. Use a separate copy of an archive for replay so retained reports are not overwritten.

Other execution strategies, workloads, operating systems, installations, separate readiness measurements, and new-generation exclusive cost attribution remain outside this stage. No universal Node.js superiority or full-language acceptance is claimed.
