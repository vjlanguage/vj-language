# VJ Runtime Superset: package cache clean Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the `pm_cache_clean` package-tool boundary on 2026-08-31.

## Boundary

`pm_cache_clean` removes the project package cache and recreates its empty
directory. It is a C++ package-tool API, not a VJ standard-library function,
so no VM/native VJ fixture applies.

## Result representation

The public API returns `VJPackageCacheCleanResult`:

- `value` is true when the cache is absent, empty, or cleaned successfully.
- `removed_entries` reports the entries removed and is zero for no-op success.
- `error` classifies invalid manager input, cache inspection/scanning failure,
  removal failure, and cache-directory recreation failure.
- `message` carries the exact diagnostic and is null on success.

The CLI consumes the structured result and exits non-zero for cache setup or
cleanup failures. It no longer prints a success line after a failed cleanup.

## Verification

`zig build test-vjpm` passed 65/65 CLI tests, including missing-cache no-op,
one-entry cleanup with returned count, invalid cache-path negative coverage,
and the existing CLI cleanup path. This does not close cancellation, fatal
error expansion, or the aggregate P3-01 evidence gate.
