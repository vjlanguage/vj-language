# VJ Language: C++20 Migration Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

> **Status (2026-08-22):** Project-owned C elimination is complete for
> implementation sources. The public embedding surface is being completed as
> a C++20-only API; vendor C remains private and is not part of the migration.

## Default build is C++20

No migration flags required:

```bash
zig build          # C++20 (default)
zig build test     # 281 aggregate test steps, C++20 pipeline
```

## What changed (summary)

| Configuration | Before migration | Now |
|---|---|---|
| `zig build` | C11 + optional C++ twins | **C++20 only** (project code) |
| `-Dcpp20_*` compiler-core flags | Selected C vs C++ per module | **Removed** (Wave 4kp) |
| `-Dlegacy_c_mode` / `-Dcpp20_migration` | Rollback escape hatches | **Removed** |
| Public embedding API | C declarations and raw ownership | **C++20 views, guards, and typed adapters; final deletion gates remain** |

## Migration steps for downstream code

If your code only invokes the VJ compiler binary, no source port is required.
Source embedders must follow the [C++20 embedding guide](../../api/cpp20-embedding.md):
compile as C++20, include `.hpp` headers directly, use move-only ownership
guards, and replace callback casts with typed adapters. The breaking public
API deletion is tracked in the authoritative purge matrix and is not complete
until its B9/B10 gates pass.

If you embed or vendor VJ source code:

1. Implementations are C++20 under `src/**/*.cpp`.
2. Headers in `include/vj/` use `#if __cplusplus >= 202002L` guards for C++20 features where needed.
3. Do not expect project-owned `.c` twins — only vendor/third-party C remains.

## C++20 wrapper smoke tests

Always available (included in `zig build test`):

| Step | Purpose |
|---|---|
| `zig build test-cpp20-semantic` | Semantic view wrappers |
| `zig build test-cpp20-vm` | VM view wrappers |
| `zig build test-cpp20-runtime` | Runtime/GC view wrappers |
| `zig build test-cpp20-test-framework` | `test.hpp` macro smoke tests |
| `zig build test-cpp20-ir` | IR view wrappers |

## Feature flags (unchanged)

| Flag | Description |
|---|---|
| `-Dzstd=true` | Enable zstd bytecode/cache compression |
| `-Dasan=true` | AddressSanitizer (Clang) |
| `-Dubsan=true` | UndefinedBehaviorSanitizer |
| `-Dtsan=true` | ThreadSanitizer (incompatible with asan) |
| `-Dyyjson=true` | yyjson JSON backend |
| `-Dutf8proc=true` | utf8proc Unicode normalization |
| `-Dlibsodium=true` | libsodium crypto |
| `-Dre2=true` | re2 regex backend |

## Quality gates

| Script | Purpose |
|---|---|
| `scripts/benchmarks/bench_regression.sh` | Fail CI if benchmark regresses >15% |
| `scripts/quality/sca_scan.sh` | License compliance + CVE scan |
| `scripts/build/tooling/vendor_phase92.sh` | Download network-blocked vendor sources |

```bash
make sca
make bench-regression-update
```

## Related docs

- [cpp-single-track-implementation-plan.md](../../plan/cpp-single-track-implementation-plan.md) — execution log
- [MIGRATION_LOG.md](MIGRATION_LOG.md) — chronology
- [architecture-overview.md](../../design/architecture-overview.md) — current architecture
