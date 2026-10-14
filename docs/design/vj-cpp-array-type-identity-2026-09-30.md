# C++ array type identity

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented; all five C++ backend suites passed (40 checks). Source array execution remains incomplete.

## Contract

One checked program owns a pointer-free type graph. Array descriptors use structural identity: equal element identity, element nullability, and fixed-length policy imply one layout identity. Dynamic arrays and fixed zero-length arrays differ. Primitive kinds remain distinct, including integer widths. Records retain their checked graph-node identity; structurally similar records are not merged.

The binding assigns identities before constructing descriptors, then publishes the complete validated batch through the value store. An unsupported representation must publish no layout. Compiler pointers are not retained.

## Algorithm

Initial partitions separate observable array labels and terminal identities. Reverse element edges drive iterative partition refinement. A split schedules both parts when its previous partition was already queued; otherwise it schedules the smaller part. Final array partitions select their lowest graph node as representative. This handles recursive array cycles without recursive expansion and avoids repeated full-graph scans for nested chains.

Nullable wrappers and exact two-alternative null unions normalize to the same nullable element edge. General unions remain unsupported by the aggregate runtime binding. Distinct record terminals prevent merging arrays of unrelated nominal records.

## Validation and limits

Maintained checks cover duplicate primitive and nested array shapes, dynamic versus fixed zero-length arrays, nominal records, self and two-node recursive cycles, distinct recursive extents, and a 20,000-node nested chain. These are correctness checks, not evidence of application throughput or startup performance. Complete application metrics remain unknown until ordinary product execution supports the full equivalent workload.

This replaces per-array-node layout assignment within the existing shared aggregate owner. It introduces no alternate execution path and changes no Rust source or build configuration.

Evidence: `docs/plan/evidence/cpp-array-type-identity-2026-09-30.json`. A read-only C++ review found no actionable correctness issues; its nullable-equivalence coverage suggestion was added before the final five-suite run. Ordinary product builds and source array execution were not validated in this increment.
