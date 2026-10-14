# Stage 9 Benchmark Evidence Archive

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status**: Canonical benchmark evidence archive for the current Stage 9 release lane  
**Scope**: Parser/front-end, runtime throughput, runtime startup, memory usage, and Express/web slow-path comparison evidence

This document is the stable archive path for the benchmark-owner commands that currently count as tracked Stage 9 benchmark evidence.

It is an index of named owner lanes and their checked-in baseline artifacts, not a substitute for rerunning the commands when fresh release evidence is required.

## Required Evidence Lanes

| Evidence lane | Canonical command | Baseline artifact | Current role |
| --- | --- | --- | --- |
| Parser/front-end compile latency | `zig build bench-parser -- --generated -f json -o <local-comparison.json> --baseline benchmarks/benchmark_parser_cpp20.json` | `benchmarks/benchmark_parser_cpp20.json` | Published Stage 9 baseline target and C++20 migration comparison |
| Runtime throughput | `zig build bench-runtime -- --throughput -f json -o <local-comparison.json> --baseline benchmarks/benchmark_runtime_cpp20.json` | `benchmarks/benchmark_runtime_cpp20.json` | Published Stage 9 baseline target and C++20 migration comparison |
| Runtime startup overhead | `zig build bench-runtime -- --startup -f json -o <local-comparison.json> --baseline benchmarks/benchmark_runtime_startup_cpp20.json` | `benchmarks/benchmark_runtime_startup_cpp20.json` | Published Stage 9 baseline target and C++20 migration comparison |
| Memory usage | `zig build -Dmimalloc=true bench-memory -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_memory_cpp20.json` | `benchmarks/benchmark_memory_cpp20.json` | Published Stage 9 baseline target and C++20 migration comparison |
| Express/web slow-path comparison | `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` | `benchmarks/benchmark_express_cpp20.json` | Internal-only Express/web slow-path release evidence |

## Ownership Rules

- The commands above are the only benchmark lanes that currently count as tracked Stage 9 benchmark evidence.
- Keep the archive synchronized with `docs/project/RELEASE.md` and `docs/CONTRIBUTING.md` whenever any command, artifact path, or role changes.
- Do not replace this archive with `scripts/loop/stage9-loop-state.md`, PR descriptions, local shell history, `benchmarks/results/`, or perf-lab manifests such as `benchmarks/express_performance_manifest.json`.
- When fresh measured results are needed, rerun the named owner command and update this archive in the same change instead of writing a one-off note elsewhere.

## Current Snapshot

Snapshot date: `2026-08-26`

### Parser/front-end compile latency

- Canonical command: `zig build bench-parser -- --generated -f json -o /tmp/vj-stage9-bench/parser.json --baseline benchmarks/benchmark_parser_cpp20.json`
- Snapshot status: clear, with all 5 tracked workloads green.
- Current RC/GA gate status: clear, because the RC/GA-blocking workloads `parser/1000_declarations` and `parser/500_calls` are both currently green.
- Current watchpoints: `parser/nested_50`, `parser/binary_chain_100`, and `parser/comparisons_50` are currently green; these parser watchpoints stay archived here but do not add a second independent RC/GA gate beyond the centralized threshold owner.
- Current comparison summary:
  - `parser/1000_declarations`: `548820.85 ns` vs `548339.59 ns` baseline, `+0.09%`, `ok`
  - `parser/500_calls`: `333170.42 ns` vs `337130.82 ns` baseline, `-1.17%`, `ok`
  - `parser/nested_50`: `184895.41 ns` vs `183332.91 ns` baseline, `+0.85%`, `ok`
  - `parser/binary_chain_100`: `101500.83 ns` vs `102098.36 ns` baseline, `-0.59%`, `ok`
  - `parser/comparisons_50`: `122616.25 ns` vs `122830.01 ns` baseline, `-0.17%`, `ok`

### Runtime throughput

- Canonical command: `zig build bench-runtime -- --throughput -f json -o /tmp/vj-stage9-bench/runtime-throughput.json --baseline benchmarks/benchmark_runtime_cpp20.json`
- Snapshot status: clear, with 3 `ok` workloads and 1 improvement.
- Current RC/GA gate status: clear, because all RC/GA-blocking runtime throughput workloads are currently green.
- Current watchpoints: none outside the centralized RC/GA threshold owner on this lane; `Nursery allocation (64 bytes)`, `Small alloc (32 bytes)`, and `Property lookup` are `ok`, and `Push/Pop throughput` is `improved`.
- Current comparison summary:
  - `Nursery allocation (64 bytes)`: `2985.29 ns` vs `2896.80 ns` baseline, `+3.05%`, `ok`
  - `Small alloc (32 bytes)`: `833.21 ns` vs `860.92 ns` baseline, `-3.22%`, `ok`
  - `Property lookup`: `3234.29 ns` vs `3161.37 ns` baseline, `+2.31%`, `ok`
  - `Push/Pop throughput`: `1111.54 ns` vs `1244.08 ns` baseline, `-10.65%`, `improved`

### Runtime startup overhead

- Canonical command: `zig build bench-runtime -- --startup -f json -o /tmp/vj-stage9-bench/runtime-startup.json --baseline benchmarks/benchmark_runtime_startup_cpp20.json`
- Snapshot status: clear on the only tracked startup workload.
- Current RC/GA gate status: clear, because the only RC/GA-blocking workload `Runtime core bootstrap` is currently green.
- Current watchpoints: none on this lane; the startup lane is a single-workload RC/GA gate today.
- Current comparison summary:
  - `Runtime core bootstrap`: `1328.66 ns` vs `1307.26 ns` baseline, `+1.64%`, `ok`

### Memory usage

- Canonical command: `zig build -Dmimalloc=true bench-memory -- -f json -o /tmp/vj-stage9-bench/memory.json --baseline benchmarks/benchmark_memory_cpp20.json`
- Snapshot status: all 7 tracked memory workloads match the checked-in baseline within the current threshold.
- Current RC/GA gate status: clear, because the RC/GA-blocking workloads `large(64KB)`, `mixed(8B-64KB)`, and `frag(interleaved-32B)` are all currently `ok`.
- Current watchpoints: `small(32B)`, `medium(1KB)`, `calloc(64B)`, and `realloc(grow-32B->256B)` also remain `ok`; they stay archived as benchmark context but do not block RC/GA on the current threshold owner.
- Current comparison summary:
  - `small(32B)`: `16384` RSS delta bytes vs `16384` baseline, `0.00%`, `ok`
  - `medium(1KB)`: `16384` RSS delta bytes vs `16384` baseline, `0.00%`, `ok`
  - `large(64KB)`: `131072` RSS delta bytes vs `131072` baseline, `0.00%`, `ok`
  - `mixed(8B-64KB)`: `147456` RSS delta bytes vs `147456` baseline, `0.00%`, `ok`
  - `calloc(64B)`: `0` RSS delta bytes vs `0` baseline, `0.00%`, `ok`
  - `realloc(grow-32B->256B)`: `0` RSS delta bytes vs `0` baseline, `0.00%`, `ok`
  - `frag(interleaved-32B)`: `3686400` RSS delta bytes vs `3686400` baseline, `0.00%`, `ok`

### Express/web slow-path comparison

- Canonical command: `zig build bench-express -- -i 5 -f json -o /tmp/vj-stage9-bench/express.json --baseline benchmarks/benchmark_express_cpp20.json`
- Snapshot status: clear for the owned same-host measurement contract. The baseline was refreshed on 2026-07-16 from source commit `ee0d888e77814bcb43c0862a62563238b4c5c58b` with five measured iterations, two warmups, fixture and benchmark-owner SHA-256 values, exact command/build mode, host identity, Zig version, and collection time. The separate same-host five-sample slow-path comparison passed.
- Current RC/GA gate status: clear for this Express performance lane, because `express/run_small_prod_app_cycle` and `express/run_nested_router_error_cycle` stayed green in `make check-release-express-slow-path-comparison`. This does not clear unrelated Express release requirements.
- Current watchpoints: `express/run_router_profile_matrix` is green on the internal-only perf-lab watchpoint lane and does not block RC/GA by itself on the current release contract.
- Current comparison summary:
  - `express/run_router_profile_matrix`: latest five-sample same-host comparison `ok`
  - `express/run_small_prod_app_cycle`: latest five-sample same-host comparison `improved`
  - `express/run_nested_router_error_cycle`: latest five-sample same-host comparison `ok`
