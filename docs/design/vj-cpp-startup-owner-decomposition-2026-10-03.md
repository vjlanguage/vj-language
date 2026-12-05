# C++ startup owner decomposition

## Status

Diagnostic evidence on the retained demand-loaded native-compiler product; no new
startup speedup is claimed. The historical approximately 75 ms generic-IR stage
was already replaced before these measurements. Full static checking of the
transitive source graph, including uncalled bodies, remains mandatory.

Three serial ordinary-source acquisitions each qualify 10,000 public-read
responses, including bodies, headers and normal shutdown. Only the third has
independently byte-counted complete stdout/stderr capture. The first canonical
benchmark result retains only its final 20,000 stderr characters; the second
passive capture did not independently check partial-write completion. Neither
is used as the complete module-table evidence.

The retained binaries and installed resources match their frozen identities.
The only changed input in that prior manifest is engine/cpp/CMakeLists.txt: an
independent routing test target was added after product acquisition. All other
7,346 frozen inputs remain identical. New route-component files are not linked
into the measured product. This is not a current-worktree performance result.

## Accepted launch observations

The complete launch has 51 module setup records, 153 semantic-pass records and
51 parse records for 223,054 bytes. The original command remains ordinary
`vj run app.vj` through the canonical benchmark launcher. A Node preload observes
spawned child streams; it forwards arguments unchanged and preserves the child
and existing benchmark stream listeners. Synchronous diagnostic writes add
overhead. Therefore these timings are diagnostic wall intervals, not a score.

| Owner / interval | Observed milliseconds | Interpretation |
| --- | ---: | --- |
| Overall semantic-analysis interval | 18.402 | Includes source-graph preparation; not exclusive type checking |
| Source-interface preparation | 17.854 | Nested in semantic analysis |
| Graph preparation record | 17.838 | 8.444 parse/graph discovery plus 9.394 checking/publication |
| Module loading during graph discovery | 5.407 | Nested in parse/graph discovery |
| Individual module parses, sum | 3.836 | Nested in loading; 51 source modules |
| Edge scan | 2.507 | Nested in graph discovery; 168 canonical edges |
| Resolution observations | 2.151 | Nested in edge scanning |
| Builtin registration, sum | 0.278 | Cannot explain most of this launch's startup work |
| Declaration / type / validation pass sums | 1.577 / 1.859 / 4.295 | Diagnostic pass observations, not additional disjoint time |
| Checked CFG construction | 5.907 | Separate top-level construction owner |
| Typed program setup | 3.844 | Separate admission/layout owner |

External health readiness is 49.375 ms in this instrumented acquisition. Its
clock origin differs from the compiler trace. Do not subtract them to claim an
exclusive pre-main cost. The old 213/251 ms launch tails were not captured here
and remain unresolved. The sample size does not establish stable tail behavior.

## Root-cause decisions

1. Reject repeated builtin registration as the primary remedy for this workload:
   its observed cost is small. Do not introduce a global mutable type universe
   merely because another compiler shares predeclared declarations.
2. Investigate source-graph discovery and checking/publication separately. The
   existing owner parses unique source modules and already uses dependency-first
   Kahn ordering. The evidence does not support claiming a quadratic graph walk
   or repeated full parsing as the current bottleneck.
3. Preserve one canonical module and declaration identity per compilation
   session. Trace any conversion, import rebinding or repeated proof across
   checking, CFG construction and execution admission before selecting a rewrite.
4. Correlate launcher spawn/exec and compiler entry in an actual slow launch.
   Current module intervals do not explain the unresolved external startup tail.

[Go's checker](https://go.dev/src/cmd/compile/internal/types2/check.go) distinguishes
package-lifetime objects/import identities from per-check and per-object state.
Its [predeclared universe](https://go.dev/src/cmd/compile/internal/types2/universe.go)
is a useful ownership reference, but the measured VJ builtin cost does not justify
that optimization as the next major startup change. Adopt canonical ownership
and explicit lifetimes where VJ evidence supports them; copying a structure
without establishing its cost is not progress.

The next startup design gate is an exclusive breakdown of discovery/resolution,
checked-program publication and execution admission, plus a captured slow launch.
A selected replacement must preserve cycle rejection, imported nominal identity,
uncalled-body diagnostics and failure-before-effects. It must then pass the same
ordinary-source applications and uninstrumented predecessor/Node comparisons.

## Evidence

[Acquisition scripts, raw capture, qualifications and module tables](../plan/evidence/cpp-semantic-owner-diagnostic-2026-10-03/qualified-summary.json) (unavailable)
retain the three attempts and their different completeness boundaries. The
preceding comparative baseline remains
[the native-compiler result](vj-cpp-native-codegen-results-2026-10-03.md).
No Rust/Cargo change, commit, push or overall goal completion is claimed.
