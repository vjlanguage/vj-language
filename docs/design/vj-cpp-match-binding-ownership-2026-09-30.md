# Match binding storage ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Confirmed defect

Pattern binding previously looked up IR storage across every active scope using
symbol identity and then spelling. An arm payload named value could therefore
reuse the storage of an outer enum parameter named value. Storing an Int, Bool,
or String payload into that enum slot violated the checked storage contract.
The source reproduction fails with a checked store mismatch before the repair.

## Implemented ownership rule

A Match binding requires an active owning IR scope. Existing slots may be reused
only above that scope's symbol and local-name watermarks. This permits OR paths
within one arm to share storage. A new arm binding receives its own slot; scope
pop removes its mappings and restores outer bindings. Assignment behavior is
unchanged. No backend type gate has been relaxed.

## Verification and remaining work

The B frontend build and checked-type graph tests pass. The source fixture covers
three same-named payload types and checks that an outer local survives arm exit;
it returns 42. Before and after evidence is recorded under
`docs/plan/evidence/cpp-match-binding-shadow-{before,after}-2026-09-30.json`.
Read-only C++ review found no actionable issues. OR and guard scope behavior was
reviewed in source but is not covered by this new fixture. All five flag-selected builds pass the source regression, recorded in
`docs/plan/evidence/cpp-match-binding-five-source-2026-09-30.json`.

The complete B VJBlog source probe advances past adminReadRoutes::text and stops
on ordered string comparisons in publicArchiveRoutes::validYear. This is a new
observed integration boundary, not a performance result. All complete-application
metrics remain Unknown; Rust source and Cargo builds remain untouched.
