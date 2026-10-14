# C++ Startup Validation Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: scoped lambda checking repair implemented and verified. The executable
pipeline replacement remains a proposal; no performance improvement is claimed.

[Repair, five-strategy measurements, and current limits](vj-cpp-lambda-validation-result-2026-10-02.md).

## Current attribution

Three instrumented ordinary-command runs of the retained typed-slot product
measured complete semantic analysis at 29.873–31.076 ms, generic IR generation
at 16.250–17.389 ms, and checked-CFG lowering at 6.441–6.710 ms. These are
diagnostic observations, not an uninstrumented paired benchmark. Source-interface
preparation is nested inside semantic analysis and must not be added again.

Evidence is retained under
`zig-out/performance/cpp-startup-owner-attribution-2026-10-02/` in
`startup-diagnostic.json` and `graph-diagnostic.json`. Detailed semantic output
was truncated by the harness; it cannot establish complete per-pass costs.
Historical 44/75/6 ms figures do not describe this revision.

## Reproduced defect

The ordinary product accepts this uncalled body:

```vj
func requireInt(value: int) -> int { return value; }
func unused() -> int {
    let callback = (value: int) => requireInt("wrong");
    return 0;
}
func main() -> int { return 42; }
```

The retained typed-slot binary exits successfully and reaches execution.
`lambda-validation-probe.json` records the command output and exit status.
In `src/semantic/type_checker.cpp`, `type_check_lambda` returns an existing
inferred signature after checking defaults, without validating the body.
Inference therefore incorrectly serves as evidence of completed validation.
This violates the selected pre-execution checking contract. Prior public-read
response checks remain evidence for those responses, but do not prove complete
static validation.

## Ownership and implementation requirements

The implemented repair establishes that an inferred signature supplies
contextual parameter and return types; it is
not a completed-body marker. Unify lambda body validation for inferred and
uninferred signatures. Preserve contextual parameters, validate expression and
block bodies, and restore enclosing scope and function state. A naive removal
of contextual inference would break legitimate callback checking.

Required regressions include invalid expression and block bodies in uncalled
functions, imported uncalled bodies, valid contextual callbacks, nested captures,
defaults, and rejection before entry-point side effects. Validate the real
application before repeating startup measurements. All five C++ strategies share
this frontend boundary. Rust sources remain outside this work.

The replacement frontend should publish checked facts under stable module,
definition, expression, and body identities, with an explicit completed-body
state. The executable producer consumes these facts instead of resolving names
or inferring signatures again. This is the prerequisite for deleting the
generic-IR handoff; it is not permission to omit validation.

## Mature implementation comparison

[Rust THIR](https://rustc-dev-guide.rust-lang.org/thir.html) makes types and
resolved operations explicit after checking and retains each body only as long
as needed. Borrow the ownership and explicit-fact principles; neither Rust's
number of representations nor its implementation language guarantees VJ speed.

[V8 preparsing](https://v8.dev/blog/preparser) defers full parsing and compilation
of functions while collecting necessary syntax and scope information. Its
syntax-validation contract differs from VJ's complete static-checking contract.
For VJ, executable materialization may be deferred only after required body
validation; this mechanism needs its own equivalent benchmark and must account
for first-request costs. The earlier reachability experiment did not establish
an end-to-end gain.

## Acceptance

Fix the validation owner first, then measure the corrected ordinary path.
Compare a canonical checked-program producer against that corrected baseline.
Report startup, first valid request, throughput, latency, CPU, and memory
separately. Remove replaced production stages only after language coverage and
equivalent benchmark gates pass. No gain estimate is justified by this probe.
