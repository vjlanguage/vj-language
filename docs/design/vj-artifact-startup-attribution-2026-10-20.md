# Checked Artifact Startup Attribution

The current ReleaseFast Blog API acquisition attributes checked-artifact startup
before any Node comparison is admitted. The acquisition uses the exact producer,
package, workload, and binary recorded by the service-correctness evidence.

| Lane | Complete-unit decode | Catalog decode | Storage link | Optimized publish | Tables re-encode | Artifact load |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Program | 36.423 ms | 13.733 ms | 8.113 ms | 0 ms | 8.756 ms | 51.459 ms |
| AOT | 56.189 ms | 14.075 ms | 8.729 ms | 18.086 ms | 9.564 ms | 73.193 ms |

The table re-encode is now split into `tables-encode` and `tables-compare`.
The current program sample is 8.756ms encode plus 0.497ms compare; AOT is
9.564ms encode plus 0.440ms compare. AOT optimized publication is further
split into a 14.613ms optimized publish pass, 0.568ms metadata rebuild, and
2.630ms baseline republish. These are single startup samples from the current
service acquisition, not performance acceptance results. Node values and ratios
remain unknown.

The current optimized publish pass batches forwarding, leaf, and region
rewrites before one final admission. The rewrite phases are small (0.194ms,
0.294ms, and 0.310ms); the remaining 14.613ms pass is the combined publish
and final admission cost. The repeated per-rewrite admission root cause has
therefore been addressed; decode and complete-unit construction remain the
largest checked-artifact startup costs.

## Boundary and invariant

`CheckedStorageUnit::link` reconstructs the canonical complete-unit graph.
For an AOT artifact, `republish_optimized` then reconstructs the optimized
generation from that authenticated graph. The loader re-encodes the derived
tables and compares them byte-for-byte with the artifact tables, and checks the
linked metadata layout. This proves that the persisted execution image is the
result of the retained complete-unit construction rather than an independently
trusted selector.

The current design therefore does not remove optimized publication or table
re-encoding based on timing alone. Any optimization must preserve:

1. producer and package identity admission;
2. complete-unit graph, initialization, and capture ownership;
3. optimized-tier publication from the same checked program;
4. byte/layout authentication before runtime publication;
5. typed-slot fallback when optimized materialization fails.

The next implementation experiment is to introduce an authenticated derived
tables digest in the artifact format, then compare its cost and failure behavior
with the existing byte re-encode. That change requires a format-version,
negative-validation, and source/program/AOT service requalification before it
can replace the current check.

The second baseline republish now reuses the immutable optimized generation's
admitted type facts and function graphs while retaining capture, body, host,
storage, relocation, and metadata checks. On the next current producer this
reduced baseline republish from 6.670ms to 2.278ms; the optimized publish pass
remained 25.665ms. Source/program/AOT service correctness and tier coverage
were requalified after the change.

The following change batches forwarding, leaf, and region table rewrites before
one final optimized admission. The rewrite phases remain individually measured
(0.161ms, 0.237ms, and 0.257ms), while the single final re-admission is
6.217ms. The optimized publish pass fell from 25.665ms to 13.593ms in the
current service acquisition, with the same source/program/AOT correctness and
tier checks.

Evidence: `docs/plan/evidence/startup-cost-attribution-releasefast-current9-20261020T/report.json`.
