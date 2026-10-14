# VJ Server Product Benchmarks

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-022.2`  
**Status:** Server request, connection, and database benchmark lanes added.
Game and tool suites remain `022.3`/`022.4`. Result tables remain `022.5`.

## Scope

Add a host-local server product benchmark program that exercises three
measurable lanes without claiming QPS, portability, or hard-real-time GC.

Environment and measurement commands remain owned by
`docs/plan/vj-language-product-perf-environment-2026-07-30.md` (`022.1`).

## Canonical program

| Item | Path |
|---|---|
| Benchmark | `benchmarks/product/serverRequestConnectionDbBench.vj` |
| Product fixture (minimum input set) | `tests/misc/testServerProductFixture.vj` |
| Memory isolation regression | `tests/misc/testDbMemoryConnectIsolation.vj` |

Private `sqlite::memory:` connections are unpooled on VM and native so
connect/close cycles do not reuse dirty schema across lanes.

## Lanes

| Marker | Work | Iterations |
|---|---|---|
| `SERVER_BENCH_CONNECTIONS` | `db.connect` / `db.close` on `sqlite::memory:` | 32 |
| `SERVER_BENCH_DATABASE` | schema/seed + insert/query/`resultFree` on one connection | 64 |
| `SERVER_BENCH_REQUESTS` | `task.spawn` request handlers + `waitFor`/`close` with DB query | 24 |

Rules:

1. Lanes are deterministic and checked into the repository.
2. Wall-clock evidence uses `/usr/bin/time -p` per `022.1`; the program prints
   lane markers only.
3. Do not derive Throughput/QPS from these markers alone.
4. Separate VM `vj run` from native build and native exec timings.
5. Keep `tests/misc/testServerProductFixture.vj` as the minimum product input
   from `022.1`; this benchmark is the dedicated suite for `022.2`.

## Measurement

```bash
/usr/bin/time -p $VJ_ARTIFACT_ROOT/bin/vj run benchmarks/product/serverRequestConnectionDbBench.vj
```

Native:

```bash
/usr/bin/time -p $VJ_ARTIFACT_ROOT/bin/vj build benchmarks/product/serverRequestConnectionDbBench.vj --emit exe -o <temp>/server-bench
/usr/bin/time -p <temp>/server-bench
```

## Verification

`scripts/checks/language/check_vj_server_product_benchmarks_vm_native.sh` runs VM and native
paths and requires the three lane markers plus `SERVER_BENCH_OK`.
