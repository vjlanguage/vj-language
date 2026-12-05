# Historical Startup-Owner Investigation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** October 2026 investigation record. Current product routing and admission are owned by the [architecture map](vj-current-architecture-2026-11-09.md) and [checked-program artifact boundary](vj-cpp-checked-program-artifact-decision-2026-10-04.md).

The original diagnostics, candidate migration chronology, and release-transition
notes belong to the 2026-10-04 source generation. Their cited acquisition
directories are unavailable in this checkout; their timing values and
acceptance receipts are not current product qualification.

## C++ warm-artifact path audit

The investigation described checked-program artifact admission and ordinary
selection as future work. Current source writes and validates adjacent package
manifests, replays import resolution, admits matching checked artifacts, and
falls through to source when validation fails. See the current artifact
boundary for implementation owners and the unqualified warm-start performance
scope.

## Default-build transition boundary

The investigation reported a `legacy` build default. The maintained runtime
graph now selects `component-runtime` and excludes the legacy VM; see
[`build/runtime.zig`](../../build/runtime.zig) and the current architecture map.

### Required final state: production product cutover

This heading is retained for historical links. Current release and product
acceptance criteria belong to the maintained release contracts and checks.
