# C++ string ordering

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Design and implementation

String ordering compares owned, length-delimited byte sequences lexicographically.
The first differing unsigned byte determines order; otherwise length determines
order. Embedded NUL bytes participate in comparison. This is byte ordering,
not locale collation or Unicode normalization.

Go uses the same mechanism and a compiler-emitted runtime comparison returning a
signed order: https://go.dev/src/internal/bytealg/compare_generic.go . VJ's existing
VM also uses bounded memcmp followed by a length comparison. This preserves its
existing observable string contract.

The checked C++ source owner publishes private StringCompare identity 88 with
Int(String, String) signature in module 2. Runtime validates both owned String
handles and uses string_view::compare, normalizing to -1, 0, or 1. The IR builder
then applies its normal integer comparison against zero for LT, LE, GT, and GE.
No source name grants the private capability. No allocation occurs between
acquiring views and comparing them. Runtime-call overhead remains unmeasured.

## Verification

B compiler/frontend build succeeds and checked-type graph tests pass. The source
fixture returns 42 and covers all four operators for equal strings, empty strings,
prefixes, digits, embedded NUL, and UTF-8 high bytes. Read-only review found no
actionable issue. Evidence: `docs/plan/evidence/cpp-string-ordering-source-2026-10-01.json`.
The complete VJBlog probe advances through lowering into Runtime execution, where
crypto module 14, ordinal 68 (Ed25519 keypair generation) is rejected; the
value arena matches. Exact evidence is recorded in
`docs/plan/evidence/cpp-runtime-dispatch-source-2026-10-01.json`. All five flag-selected builds pass the same string ordering source fixture:
`docs/plan/evidence/cpp-string-ordering-five-source-2026-10-01.json`.
Complete application host-service integration remains ongoing. All complete-app
performance metrics remain Unknown; these fixtures are correctness evidence only.
