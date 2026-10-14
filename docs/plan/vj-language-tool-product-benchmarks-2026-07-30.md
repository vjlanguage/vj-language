# VJ Compiler-Tool Product Benchmarks

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-022.4`  
**Status:** Tool scan, parse-shaped, and parallel-work benchmark lanes added.
Result tables remain `022.5`.

## Scope

Add a host-local compiler-tool product benchmark program that exercises three
measurable lanes without claiming QPS, portability, or hard-real-time GC.

Environment and measurement commands remain owned by
`docs/plan/vj-language-product-perf-environment-2026-07-30.md` (`022.1`).

## Canonical program

| Item | Path |
|---|---|
| Benchmark | `benchmarks/product/toolScanParseParallelBench.vj` |
| Product fixture (minimum input set) | `tests/misc/testToolProductFixture.vj` |

## Lanes

| Marker | Work | Iterations |
|---|---|---|
| `TOOL_BENCH_SCAN` | `fs.exists` / `fs.fileSize` over repo inputs | 48 |
| `TOOL_BENCH_PARSE` | parse-shaped path/size checks (not full front-end) | 32 |
| `TOOL_BENCH_PARALLEL` | `task.spawn` multi-file scan batches | 24 |

Rules:

1. Lanes are deterministic and checked into the repository.
2. Wall-clock evidence uses `/usr/bin/time -p` per `022.1`; the program prints
   lane markers only.
3. Do not derive Throughput/QPS from these markers alone.
4. Separate VM `vj run` from native build and native exec timings.
5. Keep `tests/misc/testToolProductFixture.vj` as the minimum product input
   from `022.1`; this benchmark is the dedicated suite for `022.4`.
6. `TOOL_BENCH_PARSE` is explicitly parse-shaped product work, not a claim that
   `vj lex`/`vj parse` latency is measured inside the fixture.

## Measurement

```bash
/usr/bin/time -p $VJ_ARTIFACT_ROOT/bin/vj run benchmarks/product/toolScanParseParallelBench.vj
```

Native:

```bash
/usr/bin/time -p $VJ_ARTIFACT_ROOT/bin/vj build benchmarks/product/toolScanParseParallelBench.vj --emit exe -o <temp>/tool-bench
/usr/bin/time -p <temp>/tool-bench
```

## Verification

`scripts/checks/language/check_vj_tool_product_benchmarks_vm_native.sh` runs VM and native
paths and requires the three lane markers plus `TOOL_BENCH_OK`.
