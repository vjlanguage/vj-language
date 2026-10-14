# C++ trace compiler ownership: implementation and equivalent measurements

## Implemented boundary

The trace strategy now executes checked code without directly linking LLVM.
Its LLVM emitter is the installed `vj_cpp_trace_codegen` provider. The first
actual hot-trace compilation creates a session; that session owns native code
and retains the module until entries retire. Runtime values, roots, frames,
scheduling and checked-program ownership remain with the execution owner.
This is the ordinary `cpp-trace-jit` product, not a prepared or benchmark path.
No Rust/Cargo input was edited.

The root guarded build and CMake build both produce the provider. The root trace
compiler's `otool -L` direct dependency list has no LLVM dependency. Native, tiered and AOT still
directly depend on LLVM; the typed interpreter does not. The installed macOS
provider defines one project query, twelve standard allocation/deallocation
operators and two linker metadata symbols. No otherwise-empty export table or
cross-platform runtime acceptance is claimed.

See [the boundary and lifecycle decision](vj-cpp-trace-codegen-owner-2026-10-03.md)
and [preceding startup attribution](vj-cpp-startup-readiness-attribution-2026-10-02.md).
The selected mechanism is demand-driven executable materialization, as described
in [V8's design](https://v8.dev/blog/preparser), combined with native-session
ownership from [LLVM ORC](https://llvm.org/docs/ORCv2.html). Complete checking of
uncalled imported bodies remains before effects. LLVM loading and compilation
are distinct costs; moving this dependency does not establish the cause of every
historical delayed startup sample.

## Correctness and build evidence

Five fresh root products use `-Doptimize=ReleaseFast` and the five existing
`-Dcpp-solution` flags. Postchecks verify 7,334 source inputs, 15 binaries and
101 resources, including the required trace provider and 100 stdlib files.
The frozen input change consists of four existing build/trace/test files and six
new component/test files. Application, stdlib and benchmark inputs are unchanged.

All 85 ordinary-source semantic/application checks pass. Trace CMake CTest
passes 43/43. Hot-trace and provider-lifetime/error fixtures also pass under
ASan/UBSan: genuine native traces, two overlapping sessions, execution after
retiring one session, renewed session creation, invalid compilation input,
missing provider and ABI mismatch. Assertions are explicitly enabled. A separate
component test uses the actual installed Zig provider with a trace consumer and
passes genuine compilation/lifetime checks; it is correctness evidence only,
not an ordinary-product performance result. Sanitizer coverage is bounded to
these components and does not establish whole-product sanitizer acceptance.

The two source-review findings were fixed before scoring: allocating fallback
diagnostics inside `noexcept`, and CMake Windows/multi-config naming/layout.
The first pre-assertion-fix identity list is retained as an acquisition record;
all reported final checks use the final assertion-enabled source identities.

## Controlled before/after trace comparison

Ten alternating pairs each run 10,000 authenticated category edits at concurrency
16 through ordinary `vj run vjblog/api.vj`. Both products complete identical
source input, response/header validation, persisted writes and graceful shutdown.
All 200,000 measured responses qualify. Source-artifact reuse is disabled;
macOS filesystem caches are not claimed to be flushed. Old and new binaries and
resources are independently authenticated. Every round, including slow load
rounds, is retained.

| Metric | Before median | After median | Paired after/before median | Bootstrap 95% interval |
| --- | ---: | ---: | ---: | ---: |
| Validated health readiness (ms) | 61.792 | 48.606 | 0.7868 | 0.7710–0.7978 |
| All paths ready (ms) | 118.789 | 106.008 | 0.8922 | 0.8806–0.9019 |
| Valid writes/s | 3618.340 | 3676.337 | 1.0138 | 0.9882–1.0358 |
| p95 (ms) | 5.062 | 5.009 | 0.9900 | 0.9599–1.0310 |
| CPU/response (ms) | 0.372 | 0.369 | 0.9987 | 0.9812–1.0054 |
| End RSS (MB, decimal) | 63.652 | 47.178 | 0.7403 | 0.7389–0.7437 |

Observed readiness ranges are 59.442–62.862 ms before and 47.056–49.074 ms after.
The paired readiness improvement is approximately 21.3%; end RSS decreases
approximately 26.0%. These are workload-specific effects of the complete
component split, not exclusive measurements of normal LLVM loader CPU.
Throughput, p95 and CPU intervals cross the unchanged ratio of one; no gain is
established for those metrics. Both lanes include substantial load variability:
throughput minima 2331.951 before and 2199.264 after; p95 maxima 23.227 ms before
and 22.058 ms after. Favorable medians do not remove those rounds.

The before inputs for the four changed files were reconstructed and accepted
only after matching their preexisting frozen SHA-256 values byte-for-byte. The
four exact before inputs and ten after inputs are retained with the manifests;
shared source inputs have identical hashes. No workspace source was overwritten
for this recovery. This supports inspection of the actual component delta,
rather than reconstructing a guessed predecessor from the current Git base.

## Current five-flag Node comparison

Each strategy completes ten alternating Node pairs of 10,000 writes at concurrency
16. All 1,000,000 comparative responses qualify, including persistence and normal
exit. The application, native Node database mode, data contract and validation
remain the authenticated-category-edit-v1 baseline. Environment and package/build
information are retained with the reports. Timings below are uninstrumented
ordinary-source product measurements; the component tests above are not scores.

Absolute medians and paired ratio medians are separate statistics:

| Strategy | Ready VJ / Node (ms) | Valid writes/s VJ / Node | p95 VJ / Node (ms) | CPU/response VJ / Node (ms) | End RSS VJ / Node (MB) |
| --- | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | 57.412 / 60.343 | 3796 / 3349 | 4.834 / 8.283 | 0.345 / 0.277 | 87.507 / 99.467 |
| cpp-typed-slot-interpreter | 45.663 / 60.459 | 3685 / 3286 | 4.948 / 8.444 | 0.363 / 0.283 | 47.120 / 99.615 |
| cpp-tiered-jit | 58.103 / 60.765 | 3773 / 3257 | 4.925 / 8.538 | 0.372 / 0.284 | 109.191 / 99.353 |
| cpp-trace-jit | 50.649 / 60.821 | 3623 / 3232 | 5.076 / 8.576 | 0.367 / 0.287 | 47.210 / 99.459 |
| cpp-whole-program-aot | 57.957 / 60.059 | 3764 / 3222 | 4.893 / 8.579 | 0.342 / 0.288 | 88.318 / 99.443 |

| Strategy | Ready | All paths ready | Throughput | p95 | CPU/response | End RSS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | 0.9610 | 0.8542 | 1.1258 | 0.5916 | 1.2450 | 0.8809 |
| cpp-typed-slot-interpreter | 0.7574 | 0.7440 | 1.1186 | 0.5897 | 1.2816 | 0.4745 |
| cpp-tiered-jit | 0.9698 | 0.8489 | 1.1525 | 0.5754 | 1.3076 | 1.0992 |
| cpp-trace-jit | 0.8394 | 0.7841 | 1.1251 | 0.5884 | 1.2765 | 0.4744 |
| cpp-whole-program-aot | 0.9649 | 0.8641 | 1.1743 | 0.5694 | 1.1834 | 0.8864 |

All thirty median/interval initial gates pass in this short workload batch.
The maximum observed paired readiness ratios by strategy are 0.9681, 0.8665,
1.0277, 0.8778 and 1.0923 respectively. Every absolute round, relative round and
bootstrap interval is retained in the reports and summaries. Intervals use ten
pairs and 10,000 deterministic bootstrap resamples; they do not prove future
stability, long-soak behavior or a universal performance bound.

CPU/response remains 18–31% above Node at paired medians. The compiler split does
not solve that separate sustained-execution gap. Before/after results belong to
the trace strategy only; do not attribute five-way throughput differences or
changes in the other four products to this mechanism. All root products were
rebuilt and frozen; their binary hashes differ from prior builds, so unchanged
source semantics must not be described as identical binaries.

## Remaining work and next owner

The preceding 100,000-write study's tiered 2.5873x and trace 3.0529x readiness
failures remain historical failing evidence. This batch does not reproduce them.
The trace split proves a narrower startup dependency improvement; it does not
establish the complete cause of those 160–300 ms failures. Native/tiered/AOT
compiler dependency ownership remains to be redesigned and tested, with worker,
code-version and continuation lifetimes defined before moving their implementation.
Do not add a listener-specific delayed-compiler shortcut.

Next use this proven demand-loading boundary to evaluate the other C++ compiler
owners, then repeat the extended equivalent workload and obtain scheduling/wait
attribution if delayed readiness recurs. Sustained CPU ownership remains an
independent investigation. Warm artifacts, peak memory, long-soak behavior,
broad semantic/application parity and other platforms remain open. No Rust
fallback or overall-goal completion is selected.

## Reproduction and retained evidence

Archive: `docs/plan/evidence/cpp-trace-codegen-owner-2026-10-03`.
Local executable owner: `zig-out/performance/cpp-trace-codegen-owner-2026-10-03`.
The before product remains in `cpp-database-writes-2026-10-02`. Reports contain
ordinary command selection, exact requests/concurrency, backend markers, source
cache configuration, correctness and shutdown results. The archive retains
commands, helpers, source/resource/binary hashes, explicit old/new source inputs,
all reports and summaries, component/sanitizer logs and postchecks.

Build with the guarded entry point, for example:

```sh
scripts/maintenance/vj_build.sh -Dcpp-solution=cpp-trace-jit -Doptimize=ReleaseFast
```

The stage helpers require an unused output owner and the matching frozen inputs;
inspect them before reproduction. `build_five.py` builds and retains all five
products plus the trace provider. `qualify_sources.py` runs the 85 source checks.
`compare_five.py` runs ten Node pairs per flag; `summarize_five.py` retains ratios
and intervals. `compare_trace_before_after.py` requires both authenticated product
owners and fresh reports/logs, then runs the ten alternating trace pairs. Do not
run builds, source mutations or profilers during either measured workload. Actual
source/report/cache modes are recorded; no warm-artifact score is inferred from
this source-cold batch.
