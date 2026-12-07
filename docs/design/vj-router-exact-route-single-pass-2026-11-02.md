# Route exactness during construction

`compileRoute` builds `parameterSegmentIndices` from route segments that start
with `:` and sets `exact` when that list is empty. The array is the owner of
parameter positions and also supplies exactness; route construction does not
need a second route-pattern scan.

The implementation is in [`httpRouter.vj`](../../engine/stdlib/std/httpRouter.vj) (unavailable).
[`routeIndexBoundaries.vj`](../../tests/integration/routeIndexBoundaries.vj)
checks overlapping exact and parameter routes, empty route tables, trailing and
empty segments, a bare colon, percent-encoded paths, and method mismatches. The
fixture is registered in the native pipeline test suite.

The 2026-11-02 performance and service acquisitions cited by the earlier
candidate report are absent from this checkout. They do not establish current
performance or full product qualification.
