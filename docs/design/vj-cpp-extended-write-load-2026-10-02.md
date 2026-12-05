# C++ extended authenticated write load

## Status and scope

Five unchanged frozen C++ products each completed three alternating Node pairs
with 100,000 measured writes per process at concurrency 16: 3,000,000 qualified
comparative responses. Five separate 10,000-write root-publication diagnostic
runs add 50,000 qualified responses. Every response status, body and relevant
header, persistent state before/after graceful shutdown, and natural process exit
passed. This is a larger fixed backend workload, not full-application acceptance.

The ordinary source command remains `vj run app.vj`; no application artifacts or
prepared execution path were used. Source cold does not mean cold OS filesystem
cache. Node is v24.14.1. The same Apple M4 macOS host and database-write frozen
products were used. No production, build, Rust or Cargo input changed.
Each strategy is selected at build time with `-Dcpp-solution=<strategy>` and
`-Doptimize=ReleaseFast` through `scripts/maintenance/vj_build.sh`; the retained
database-write build records contain the exact commands and binary identities.

## Absolute medians

Cells show VJ / paired Node medians. All values and each round are retained in
[the summary](../plan/evidence/cpp-extended-write-load-2026-10-02/summary.json) (unavailable).
End RSS is not peak memory. Load durations range from roughly 26 to 55 seconds
per process across both runtimes; this is not a long-duration soak.

| Build flag | Ready, ms | All paths ready, ms | Valid responses/s | p95, ms | CPU/response, ms | End RSS, MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `cpp-native-baseline` | 57.796 / 61.844 | 112.950 / 135.207 | 3808.970 / 3407.533 | 4.960 / 8.158 | 0.3352 / 0.2625 | 84.156 / 111.328 |
| `cpp-typed-slot-interpreter` | 48.727 / 59.877 | 106.535 / 137.307 | 3366.081 / 3335.374 | 5.212 / 8.336 | 0.3633 / 0.2668 | 45.078 / 111.562 |
| `cpp-tiered-jit` | 76.469 / 61.786 | 130.695 / 138.434 | 2317.504 / 1888.978 | 8.724 / 15.900 | 0.3405 / 0.2741 | 104.172 / 111.156 |
| `cpp-trace-jit` | 65.809 / 106.698 | 123.719 / 190.926 | 2147.284 / 1960.917 | 9.620 / 10.231 | 0.3699 / 0.2695 | 60.938 / 111.469 |
| `cpp-whole-program-aot` | 63.937 / 101.262 | 126.392 / 176.006 | 2145.484 / 1934.288 | 7.618 / 10.250 | 0.3353 / 0.2671 | 83.219 / 111.359 |

## Paired ratio medians and observed ranges

Each cell is median [minimum, maximum] of the three VJ/Node pair ratios.
Throughput is better when higher; all other listed metrics are better when lower.
Three pairs provide low statistical confidence. These ranges are observed values,
not confidence intervals. No round or adverse outlier was removed.

| Build flag | Ready | All paths ready | Throughput | p95 | CPU/response | End RSS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `cpp-native-baseline` | 0.9346 [0.5437, 0.9449] | 0.8282 [0.6423, 0.8434] | 1.1199 [1.0871, 1.1284] | 0.6053 [0.5973, 0.6287] | 1.2707 [1.2651, 1.2998] | 0.7560 [0.7559, 0.7574] |
| `cpp-typed-slot-interpreter` | 0.7701 [0.7412, 0.8783] | 0.7413 [0.7395, 0.8502] | 1.0092 [0.9440, 1.0915] | 0.6276 [0.6019, 1.5022] | 1.3617 [1.3610, 1.3705] | 0.4041 [0.4025, 0.4048] |
| `cpp-tiered-jit` | 1.0233 [0.8154, 2.5873] | 0.8906 [0.7748, 1.5822] | 1.1926 [1.0926, 1.7242] | 0.4682 [0.4056, 0.6252] | 1.2626 [1.2422, 1.2638] | 0.9372 [0.9333, 0.9514] |
| `cpp-trace-jit` | 0.6168 [0.3783, 3.0529] | 0.6480 [0.4947, 2.0805] | 1.0746 [1.0692, 1.1635] | 0.9740 [0.6863, 1.0019] | 1.3725 [1.3722, 1.3857] | 0.5477 [0.5433, 0.5478] |
| `cpp-whole-program-aot` | 0.5827 [0.3182, 0.9664] | 0.6600 [0.4026, 0.8945] | 1.1397 [1.0883, 1.1601] | 0.6920 [0.6574, 0.7715] | 1.2449 [1.2011, 1.2567] | 0.7468 [0.4378, 0.7693] |

## Unresolved startup violations

Median values do not establish stable acceptance. Two retained source readiness
samples exceed the 2x initial threshold:

- Tiered JIT, round 2: 159.855 ms versus Node 61.786 ms, ratio 2.5873.
  Source parsing is 4.99 ms; complete semantics is 23.95 ms.
- Trace JIT, round 2: 300.286 ms versus Node 98.361 ms, ratio 3.0529.
  Source parsing is 12.18 ms; complete semantics is 40.48 ms.
  All-path readiness also exceeds the threshold at ratio 2.0805.

The available parse/check intervals do not explain the complete readiness delay.
They are rounded diagnostic wall durations with different boundaries and cannot
be subtracted to obtain an exact exclusive cost. The next investigation must
capture process creation, compiler/runtime setup, application initialization and
listener readiness, including CPU, waiting and scheduling. Do not label these
samples environmental noise without evidence. No new stable-startup claim passes.

CPU/response remains higher in all strategies: ratio medians 1.2449–1.3725.
Write throughput medians are 1.0092–1.1926. Higher throughput does not offset the
CPU difference. This run contains no production change and establishes no
before/after speedup.

## Root-publication findings

Each complete diagnostic process records 50,090 spawn root publications,
70,128 visited frames and 4,748,444 emitted roots. Their aggregate logical byte
volume is 75,975,104 bytes; this is not resident memory or newly allocated bytes.
Each publication has a valid thread-CPU timing sample. Cumulative spawn CPU is
27.348–28.634 ms across strategies, including timing overhead. Snapshot, host
and direct publication sites record no calls in this workload. Coordinated
collection succeeds in 592–593 attempts per process.

This rejects repeated per-host full-root snapshots as a current ordinary-product
explanation. It does not measure all cached frame roots, host-root validation,
collection, allocation or reclamation. Counts include startup, authentication,
warmup, writes and final reads, so they are not pure per-request costs.

The remaining shared representation deserves measured investigation. Current
arrays use persistent nodes and separate native allocations; records use shared
storage and field vectors. Current copies retain immutable identities rather than
deep-copying. [V8 young-generation collection](https://v8.dev/blog/trash-talk) and
[Go allocation/GC guidance](https://go.dev/doc/gc-guide) suggest examining object
lifetime, allocation rate and collector work together. They do not justify
replacing the collector or increasing heap limits on these counts alone.

## Verification, provenance and next gate

Postchecks independently verify 7,328 frozen inputs, 15 product binaries and
100 runtime resources. The standalone summarizer rechecks selected application,
migration and product paths, backend identity, complete response qualification,
finite metrics and root counter consistency. Read-only C++ evidence review
approves this descriptive scope. This is measurement tooling for backend service
validation and agent diagnosis; it adds no language-core feature or runtime path.

`run_five.as-executed.py` is the exact acquisition driver retained before review
hardening. `run_five.py` adds strict inherited VJ/Node override guards, pins the
repository, verifies reported input paths and derives inventory counts for future
runs. That revised acquisition driver has not been rerun. Current reports select
the frozen repository and products; relevant inherited overrides were observed
absent. All acquisition files must be fresh for a rerun. The summarizer requires
the original frozen database-write product stage; the archive checksum manifest
can be verified independently.

[Retained evidence and checksums](../plan/evidence/cpp-extended-write-load-2026-10-02/SHA256SUMS.json) (unavailable)
include all reports, logs, command records, root counters, both driver versions,
the summarizer and identity postchecks. Full application differential parity,
normal warm artifacts, peak memory, long-duration lifecycle behavior and other
platforms remain unqualified. The overall goal remains active. Prioritize the
unexplained startup-to-readiness delays, then refine common execution/value CPU
attribution before selecting the next owning implementation replacement.
