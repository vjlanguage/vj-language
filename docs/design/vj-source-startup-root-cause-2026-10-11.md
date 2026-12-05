# VJ Source Startup Root Cause: Runtime Compilation Pipeline

## Evidence

The current source-cold VJ Blog product path was measured with the ordinary
component runtime, one process, one concurrency, one validated health response,
and startup tracing enabled. The run passed the response contract and exited
with code 0.

Evidence: [`summary-source-cold-current.json`](../plan/evidence/vj-artifact-startup-20261011/summary-source-cold-current.json) (unavailable).

| Phase | Duration |
| --- | ---: |
| Source parse | 4.403 ms |
| Legacy semantic analysis | 145.123 ms |
| C++ checked-program lowering | 110.112 ms |
| Initial checked-program admission | 57.764 ms |
| Listener ready | 362.070 ms elapsed |
| Qualified health response | 444.253 ms elapsed |

The artifact lane confirms the same structural problem from a different
angle. The artifact stores raw checked tables, then startup decodes them and
runs the complete checked-program admission again. Its initial admission took
59.067 ms in the corresponding diagnostic run.

## Type-fact image slice (diagnostic, not completion)

Artifact format version 2 now carries the bounded type-transfer facts produced
by package admission. The loader still validates CFG structure, bodies,
captures, host contracts, and layouts, but it no longer recomputes the same
type-transfer fixed point. Two ordinary artifact runs passed the populated
health-response contract and exited cleanly:

| Evidence | Type-transfer admission | Initial admission | Listener ready | Startup end |
| --- | ---: | ---: | ---: | ---: |
| [`summary-execution-image-transfer-v2.json`](../plan/evidence/vj-artifact-startup-20261011/summary-execution-image-transfer-v2.json) (unavailable) | 1.097 ms | 42.919 ms | 145.716 ms | 190.854 ms |
| [`summary-execution-image-transfer-v3.json`](../plan/evidence/vj-artifact-startup-20261011/summary-execution-image-transfer-v3.json) (unavailable) | 1.035 ms | 42.566 ms | 143.800 ms | 184.903 ms |

The earlier diagnostic artifact run measured 17.318 ms for type transfer. This
is evidence that one repeated derived fact can be removed safely, not evidence
of overall Node.js parity. These version-2 and early version-3 measurements
are historical slices; the later function certificate removes additional
repeated function work. All listed runs are single-round diagnostics and must
not be treated as stable performance ratios.

## Function certificate slice

Artifact format version 3 now carries a pointer-free function admission
certificate. The loader bounds and decodes the section, then compares its
dimensions, scalar fields, CFG edges, operands, captures, closure ownership,
and anchored types with the canonical tables before using it for publication.
The source semantic analyzer and the full function/body admission pass are not
called on this verified artifact path. Aggregate/layout, host-binding, and
runtime-session construction still remain in the startup path.

The first valid diagnostic run after this change passed the populated health
response and exited with code 0:

| Evidence | Function admission | Initial admission | Listener ready | Startup end |
| --- | ---: | ---: | ---: | ---: |
| [`summary-function-certificate-v3.json`](../plan/evidence/vj-artifact-startup-20261011/summary-function-certificate-v3.json) (unavailable) | 7.131 ms | 17.703 ms | 147.885 ms | 191.785 ms |
| [`summary-function-certificate-v5.json`](../plan/evidence/vj-artifact-startup-20261011/summary-function-certificate-v5.json) (unavailable) | 0.759 ms | 1.475 ms | 17.978 ms | 41.412 ms |

The earlier artifact diagnostic measured 24.838 ms for function admission and
42.566 ms for initial admission. This is a single-round diagnostic result, not
Node.js parity evidence. Aggregate/layout and runtime session construction
remain in the startup path, and the certificate still needs multi-round
correctness coverage before it can be treated as a stable performance result.

The version-3 release build also removes a duplicate full table decode. The
previous codec parsed the same bounded section once for preflight and again for
materialization. The one-pass decoder keeps the per-field and aggregate limits
and produced a valid artifact run with 1.688 ms of table decoding in
`summary-function-certificate-v5.json`. The v3 and v5 rows use different build
configurations and are diagnostic evidence, not a controlled before/after
performance claim; a controlled multi-round comparison is still required.

## Root Cause

VJ treats a source launch and an artifact launch as runtime compilation jobs.
The source path runs the legacy semantic analyzer over the complete import
graph, lowers the complete graph into checked execution tables, and admits it
again before user effects. The artifact path avoids parsing but stores only raw
tables, so it still repeats semantic execution admission at startup.

This explains why changing the native implementation language did not remove
the large gap: the dominant work occurs above the execution backend. The
current pipeline performs whole-program compiler work on every process launch,
while mature runtimes either load an already verified executable package or
defer expensive function compilation behind a cheap module representation.

## Mature implementation comparison

V8 explicitly separates startup parsing from function compilation and defers
inner-function compilation until invocation when startup does not need it. Its
snapshot format also deserializes prepared runtime state instead of rebuilding
that state for every isolate. See [V8 lazy parsing](https://v8.dev/blog/preparser)
and [V8 lazy deserialization](https://v8.dev/blog/lazy-deserialization).

Go separates package compilation from downstream package loading. Export data
contains the declarations and compiler facts an importer needs, and the unified
format supports indexed lazy decoding. See the [Go compiler export-data
documentation](https://go.dev/src/cmd/compile/README).

The VJ implication is concrete: a source launch may still require complete
static diagnostics, but the normal runtime must consume a package-level checked
image. It must not reconstruct the compiler's intermediate ownership graph from
raw tables on every launch.

## Architectural Decision

The replacement package must have one producer-owned, immutable checked
execution image. Its format must contain the admitted program contract needed
by the component runtime, rather than raw source tables that require
`publish_tables` and full admission again. Loading must perform bounded wire
validation, producer compatibility, integrity validation, and an independent
structural verifier for the serialized execution image. It must not rerun the
source semantic analyzer or rebuild the same checked CFG facts.

The source path must use the same image producer. Full static diagnostics remain
mandatory before user-visible effects, but they belong to package production;
the launch path must load the verified image. No cache-only benchmark path or
unchecked bypass is acceptable.

## Next Implementation Boundary

1. Define the complete serialized execution-image schema and its invariants.
2. Add a producer that serializes the already admitted and frozen component
   program, including layouts, type-transfer facts, operation plans, captures,
   host bindings, and entry metadata.
3. Add a bounded loader verifier that reconstructs the shared immutable owners
   without rerunning source semantic analysis or raw-table admission.
4. Switch ordinary source launch to produce or load that image through the
   normal product path, then verify behavior against the current path.
5. Re-measure source-cold, artifact, and first-response startup separately.

Until this image boundary exists, local improvements to the execution tier do
not address the largest startup cost and must not be presented as Node.js
parity progress.

The source-side replacement boundary for the recursive module compiler is
specified in
[`vj-package-declaration-index-2026-10-11.md`](vj-package-declaration-index-2026-10-11.md).

## Source-cold declaration-collection attribution

The source lane was rerun with the ordinary ReleaseFast product binary and a
diagnostic-only semantic pass counter. It passed the populated health response,
validated all 30 responses, and exited cleanly. The pass breakdown was:

| Phase | Duration |
| --- | ---: |
| Semantic analysis | 25.173 ms |
| Declaration collection | 24.899 ms |
| Type resolution | 0.068 ms |
| Validation | 0.168 ms |
| Source parsing | 0.812 ms |
| First qualified response | 58.430 ms |

This changes the root-cause priority: the dominant source-front-end cost is
declaration collection and module loading, not type resolution or validation.
The current loader creates and analyzes many module-local semantic owners while
the entry declaration collection traverses imports. A mature package compiler
would publish compact declaration/export interfaces once and let the importer
consume indexed identities, instead of rebuilding equivalent declaration
ownership during every source launch. The next design boundary is therefore a
package-level declaration index with authenticated dependency identities and a
single source-session owner; it must preserve complete body checking before
effects and cannot become an unchecked source cache.

Evidence: [`summary-source-semantic-pass-v1.json`](../plan/evidence/vj-artifact-startup-20261011/summary-source-semantic-pass-v1.json) (unavailable).

## Direct import attribution

The next diagnostic run profiled the real `applicationRoutes.vj` import edge
and its declaration bindings. The entry module has nine imports, but the
expensive work is not path resolution: each resolved-path lookup and cache
lookup was approximately 0.01 ms. Eight direct business-module imports then
performed their own complete source semantic analyses before the entry module
could finish declaration collection. Their measured semantic-analysis costs
sum to 11.743 ms, while the entry module's declaration-collection pass took
12.857 ms in the same ReleaseFast run.

This establishes the owning boundary: the importer is acting as a synchronous
recursive compiler driver. The module cache prevents duplicate loading, but it
does not prevent each module from creating and executing an independent
semantic owner during the same source launch. Replacing the cache lookup or
changing the native execution backend cannot remove this cost.

The replacement design must separate package graph discovery and authenticated
declaration/export indexing from body checking. A source session should build
one package-owned identity graph, publish each module interface once, and then
run complete body checking over that graph before user-visible effects. Merely
enabling deferred bodies in the existing per-module loader is insufficient,
because it would either violate the complete-static-check contract or retain
the same duplicated ownership model during hydration.

Evidence: [`summary-source-import-binding-v1.json`](../plan/evidence/vj-artifact-startup-20261011/summary-source-import-binding-v1.json) (unavailable).

## Current declaration-level checkpoint

The latest source-cold product trace reached the populated health contract in
63.548 ms and passed response validation. Its semantic phases were:

| Phase | Duration |
| --- | ---: |
| Source parsing | 2.292 ms |
| Declaration collection | 27.784 ms |
| Type resolution | 0.077 ms |
| Validation | 0.216 ms |

Declaration-level tracing attributes 19.784 ms of the declaration phase to the
entry import of `applicationRoutes`. That import synchronously loads and
semantically owns the route module's dependency closure. The route module's own
declarations account for 2.195 ms; the remaining direct imports are below
0.1 ms each in this run. This confirms that the dominant source bottleneck is
recursive import ownership at the entry boundary, rather than type resolution,
validation, or parser throughput.

The next source redesign must make package graph discovery and declaration
interface publication explicit before body checking. It must remove the
entry-import synchronous recursive compiler driver while retaining complete
static checking before user-visible effects. The diagnostic output is retained
as evidence, not as a source-cache shortcut.

Evidence: [`source-declaration-detail-20261011.json`](../plan/evidence/vjblog-startup-lazy-20261011/source-declaration-detail-20261011.json) (unavailable).

## Import-loader ownership profile

A loader-level profile confirms that the expensive work is inside the
`applicationRoutes` module's declaration pass. Its own source parse took
0.029 ms, while its semantic load took 12.771 ms; pass 0 (declaration
collection) accounted for 12.651 ms. The imported route modules were loaded
individually, with the largest complete loads being `publicApplicationRoutes`
at 3.244 ms, `authLoginRoutes` at 2.083 ms, and `pageMutationRoutes` at
2.023 ms. Path resolution and cache lookup for the direct imports were each
below 0.13 ms.

The evidence rules out filesystem path resolution and confirms that the
current import implementation performs a depth-first semantic owner
construction while collecting the importing module's declarations. A valid
replacement must publish the whole package declaration graph first, then
perform body and type checking against that graph; changing the resolver cache
or adding another runtime selector would leave the dominant cost in place.

Evidence: [`source-module-load-profile-full-20261011.json`](../plan/evidence/vjblog-startup-lazy-20261011/source-module-load-profile-full-20261011.json) (unavailable).
