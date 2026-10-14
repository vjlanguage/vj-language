# VJ Game Product Benchmarks

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-022.3`  
**Status:** Game frame, resource-load, and state-update benchmark lanes added.
Tool suite remains `022.4`. Result tables remain `022.5`.

## Scope

Add a host-local game product benchmark program that exercises three
measurable lanes without claiming FPS, portability, or hard-real-time GC.

Environment and measurement commands remain owned by
`docs/plan/vj-language-product-perf-environment-2026-07-30.md` (`022.1`).

## Canonical program

| Item | Path |
|---|---|
| Benchmark | `benchmarks/product/gameFrameResourceStateBench.vj` |
| Product fixture (minimum input set) | `tests/misc/testGameProductFixture.vj` |

## Lanes

| Marker | Work | Iterations |
|---|---|---|
| `GAME_BENCH_FRAMES` | cancel + `task.pump` frame drain | 96 |
| `GAME_BENCH_RESOURCES` | `task.spawn` load + poll/`pump` until ready | 32 |
| `GAME_BENCH_STATE` | background load then per-frame state updates | ≤64 updates |

Rules:

1. Lanes are deterministic and checked into the repository.
2. Wall-clock evidence uses `/usr/bin/time -p` per `022.1`; the program prints
   lane markers only.
3. Do not derive FPS/Throughput from these markers alone.
4. Separate VM `vj run` from native build and native exec timings.
5. Keep `tests/misc/testGameProductFixture.vj` as the minimum product input
   from `022.1`; this benchmark is the dedicated suite for `022.3`.

## Measurement

```bash
/usr/bin/time -p $VJ_ARTIFACT_ROOT/bin/vj run benchmarks/product/gameFrameResourceStateBench.vj
```

Native:

```bash
/usr/bin/time -p $VJ_ARTIFACT_ROOT/bin/vj build benchmarks/product/gameFrameResourceStateBench.vj --emit exe -o <temp>/game-bench
/usr/bin/time -p <temp>/game-bench
```

## Verification

`scripts/checks/language/check_vj_game_product_benchmarks_vm_native.sh` runs VM and native
paths and requires the three lane markers plus `GAME_BENCH_OK`.
