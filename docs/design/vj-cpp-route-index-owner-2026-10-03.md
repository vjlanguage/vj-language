# C++ immutable route index ownership

## Status and selection evidence

The immutable index and ordinary-product replacement are implemented. Its
106,398 differential and ownership checks pass under optimized compilation and
ASan/UBSan. The resource-binding component also passes ASan/UBSan, and the full
native CMake suite passes 46/46. All five rebuilt
C++ products pass 100 source gates and 130 predecessor/new HTTP contract
responses. Read-only review found no remaining source blocker. Comparative
acquisition qualifies 4,000,000 responses; see the
[measured results](vj-cpp-route-index-results-2026-10-03.md). This is a routing-algorithm replacement, not a
confirmed explanation of the entire Node CPU gap. No Rust/Cargo change is
authorized.

The frozen read census qualifies 10,000 public-read responses per C++ strategy.
All five runs have 1,282,802 logical allocations and identical aggregate traffic.
Typed interpretation records 220,088 routeMatches entries; native/AOT record
217,646/214,236 native successes plus 2,442/5,852 interpreted entries for that
function. Counts cover setup, warmup, authentication and the measured requests;
they are not measured per-response allocation costs or CPU percentages.

The predecessor owner is engine/stdlib/std/httpRouter.vj: dispatch scans every route,
checks method/segment shape and selects by pairwise strict specificity. Exact
literal matches still scan the remainder. Native compilation reduces execution
dispatch while preserving this repeated algorithmic work. The preceding read CPU
sample identifies common execution/value work, but cannot isolate routing CPU.
The candidate's first expected effect is fewer route-table/segment inspections;
no predicted overall speedup percentage is asserted.

## Mature mechanism and semantic difference

[Go's routing tree](https://go.dev/src/net/http/routing_tree.go) partitions method
and consecutive path segments, with literal and wildcard branches and backtracking.
Its registration policy rules out overlapping patterns that VJ currently accepts.
A literal-first traversal returning the first dynamic match would change VJ
semantics for /:x/b versus /a/:y. Adopt immutable indexing and candidate pruning;
preserve VJ's registration-order reduction over incomparable matches.

## Component and invariants

HttpRouteIndex owns copied method/pattern metadata and an indexed node arena.
Construction is transactional: allocation failure publishes no index. The object
is immutable after construction. It owns no VJ handler, ValueStore, scheduler or
socket. Original route indices remain the bridge to the application-owned handler
table; handlers and middleware execute in the ordinary VJ runtime.

A method root leads to literal-segment edges and one single-segment parameter
edge. Empty leading/interior/trailing segments are retained. Parameters must have
a nonempty name and cannot match empty segments. Methods and literals compare
exactly; no HEAD fallback, slash normalization, wildcard extension, case folding
or early URL decoding is added. Invalid bare-colon patterns remain unmatchable.

An all-literal terminal is maximally specific and can return immediately; duplicate
shapes retain the earliest registration. Otherwise enumerate only matching tree
leaves, order candidates by their original index, and apply the existing strict
specificity relation. The relation is a partial order, not a parameter-count or
lexicographic score. Parameter decoding occurs after selection, preserving the
existing 400 response instead of falling back to a different route on bad input.

Lookup scratch belongs to the caller and is reusable. It borrows request path
segments only during lookup. Concurrent readers require separate scratch owners;
no lock or global request state is added. Matching invokes no user callback and
cannot suspend. A host boundary must end every borrow before VJ handlers run.

## Integration contract and migration

1. Qualify the independent C++ matcher against the existing linear semantics,
   including duplicates, incomparable patterns, methods, empty segments, Unicode
   and raw percent-encoded segments.
2. Bind the index through an arena-authenticated native resource owned by the
   compiled Router value. Do not expose a forgeable integer registry token.
   Validate original route count and resource type before returning an index.
3. Compile the immutable index during ordinary router construction. Replace the
   production linear matcher; retain its reference only in correctness tests.
   Preserve handler roots, parameter decoding, middleware, 404/400 and shutdown.
4. Rebuild all five guarded C++ flags, validate full static checking and route
   behavior, then freeze new inputs/products/resources before comparison.
5. Compare the same public reads and authenticated writes with the retained
   predecessor, then fresh Node pairs. Startup construction cost, first request,
   CPU/response, throughput, p95 and memory must all be disclosed. Failed or
   neutral results require revising the causal judgment, not declaring success.

Component tests do not establish product integration or performance. Existing
performance records remain tied to their preceding frozen inputs. No new selector,
cache, prepared application path or Rust fallback is part of this design.

## Implemented ownership and admission

The router retains VJ handler values and an arena-authenticated native record.
The record carries an immutable NativeResource containing copied routing metadata;
its integer routeCount field alone grants no authority. Compile admission verifies
both checked string-array layouts and equal lengths. Match admission verifies the
checked nominal layout, arena, native resource kind and immutable route count.
ProductRuntime owns reusable lookup scratch. Lookup cannot call user code or
suspend, and borrowed segments end before handlers execute.

The production linear routeMatches/moreSpecific dispatch was removed. Its
reference remains only in differential tests. VJ continues to own middleware,
parameter decoding, handlers and error responses. Route construction uses the
same product host boundary as other standard-library services.

Two rejected integration attempts have no qualified benchmark responses:

- The first used module ID 20, already owned by integer primitives. The runtime
  module table now checks uniqueness and nonzero identities at compile time,
  including record/array primitive owners that are excluded from host admission.
  A controlled duplicate-ID compile is rejected by that invariant.
- The second passed component tests but failed ordinary source checking because
  private builtin ownership was inferred from the _vjHttp name prefix. Compiler
  host publication now derives the source owner from its explicit module contract
  and rejects missing owners. Prefix inference for compiler hosts was removed.
  An uncalled private-access fixture verifies rejection before user effects.

The final candidate freezes 7,356 non-Rust inputs, 15 product binaries and 109
installed resources. Seven predecessor files and nine additions define its delta;
all predecessor source snapshots are authenticated by the earlier frozen hashes.
The application, data contracts and canonical benchmark inputs are unchanged.
The standard-library routing implementation changes intentionally; the same
before/after HTTP application verifies its externally visible semantics.

## Retained evidence

- [Five-strategy boundary census](../plan/evidence/cpp-read-boundary-census-2026-10-03/summary.json) (unavailable)
  retains acquisition scripts, raw counters, response qualifications and hashes.
- [Component qualification](../plan/evidence/cpp-route-index-component-2026-10-03/qualification.json) (unavailable)
  records exact commands, compiler identity, input hashes and the independent
  differential/ownership gate. No ordinary-product benchmark is attached.
