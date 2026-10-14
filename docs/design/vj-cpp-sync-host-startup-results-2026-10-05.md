# Tiered C++ startup after synchronous host convergence

Status: measured for the pinned macOS ARM64 VJBlog startup scenarios only.

Node 26.10.0 / V8 14.6.202.34-node.34 / Express 5.2.1 uses SQLite 3.53.4,
with the same SQLite source ID as the C++ product. Both run the fixed populated
VJBlog response fixture under rollback-full, with ten alternating pairs at
concurrency 16 and 1,000 validated load requests per process. Setup/migration
completes before each child timer. Source caching, adjacent artifacts, startup/tier
traces and client diagnostics are disabled. External Mach process accounting is
admitted before measured application launch.

The source command is ordinary `vj run --sqlite-profile=rollback-full vjblog/api.vj`.
The explicit artifact command runs the public `vj build --emit program` output
with the same executable that produced it. These inputs are separate cohorts.
Artifact filesystem page-cache warmth is not controlled; this is not a cold
artifact result or automatic artifact selection by a source invocation.

Each cell is median [minimum, maximum] across ten observations. Ratios are
computed per pair before taking their median. The first cold-source Node cohort
includes a 113.65 ms health-ready outlier, retained in all ranges and calculations.

| Input / metric | VJ | Node | Paired VJ / Node | Every individual ratio <= 2 |
|---|---:|---:|---:|---|
| coldSource: First valid health (ms) | 44.084 [41.950, 53.653] | 59.320 [56.252, 113.649] | 0.761730 [0.369123, 0.943136] | Yes |
| coldSource: All sampled paths ready (ms) | 46.874 [45.718, 56.440] | 62.793 [59.749, 117.276] | 0.764361 [0.391966, 0.935496] | Yes |
| coldSource: CPU through first valid health (ms) | 45.268 [39.654, 53.217] | 65.668 [64.657, 76.658] | 0.685594 [0.517281, 0.813912] | Yes |
| coldSource: CPU through sampled paths ready (ms) | 48.112 [40.229, 55.889] | 67.442 [66.302, 78.355] | 0.711762 [0.513419, 0.831701] | Yes |
| coldSource: Observed peak RSS through short load (MiB) | 65.391 [65.078, 66.047] | 97.539 [95.500, 98.766] | 0.669716 [0.660228, 0.685046] | Yes |
| validArtifact: First valid health (ms) | 57.662 [55.605, 60.293] | 58.715 [56.411, 60.885] | 0.971565 [0.921718, 1.035962] | Yes |
| validArtifact: All sampled paths ready (ms) | 60.458 [58.388, 63.048] | 62.183 [59.885, 64.345] | 0.963613 [0.934061, 1.022759] | Yes |
| validArtifact: CPU through first valid health (ms) | 58.609 [57.073, 59.216] | 65.565 [64.594, 70.300] | 0.890008 [0.838376, 0.910472] | Yes |
| validArtifact: CPU through sampled paths ready (ms) | 61.263 [60.154, 61.617] | 67.316 [66.335, 72.111] | 0.904774 [0.853627, 0.922746] | Yes |
| validArtifact: Observed peak RSS through short load (MiB) | 48.984 [48.734, 49.422] | 97.141 [96.344, 99.078] | 0.503737 [0.494244, 0.511564] | Yes |

## Evidence boundary

Forty comparative application processes validate 40,000 load responses. Both
cohorts have ten qualified pairs and no rejected pairs. Response status, headers
and content are checked by the pinned tested harness; first-health responses and
raw integer process resource conversions are independently replayed. Independent
Python replay recomputes medians, ranges and every paired startup ratio. It does
not independently regenerate every load response or bootstrap confidence interval.
Final cohort database/sidecar bytes are archived and separately copied for an
independent SQLite integrity check. These are final states of two cohorts, not
archives of all forty per-process database states.

This meets the initial twofold startup boundary in these two tiered-JIT scenarios.
It does not prove a causal improvement from any one change: no matched old-owner
A/B acquisition exists. The sampled routes do not establish complete application
differential parity or whole-language acceptance. The 1,000-request startup cohort
does not qualify sustained throughput, sustained p95, CPU per sustained response,
or steady-load memory; those current metrics remain unknown. Other four actual
CLI products have not been refreshed for the synchronous-host source generation.
REPL/debug, broader artifact/type mapping, default-owner and release gates remain
open. No Rust implementation change or fallback is justified by this startup result.

## Reproduction and provenance

Raw evidence: `docs/plan/evidence/cpp-sync-host-real-application-20261005T064524Z/`.
Use its `acquire.py`, `setup.py`, `compare.py`, per-cohort command/environment JSON,
source/Rust/binary/provider/runtime pins and `replay.py`. Replay creates fresh
database verification directories and should be run in a copied evidence tree.
Generated executable products live separately under `zig-out/performance/`.
Scored startup measurements must not run concurrently with compiler builds.
The prior missing CryptoLoadVerificationKey acquisition is retained as failed
evidence and supplies no qualified performance ratio.
