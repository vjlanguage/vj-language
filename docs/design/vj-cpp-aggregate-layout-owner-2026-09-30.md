# C++ Aggregate Layout Owner

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Boundary and selected mechanism

Records and typed arrays use one immutable, store-local layout registry. A row
has a Record or Array kind. Record rows contain ordered field descriptors;
Array rows contain exactly one element descriptor. Descriptors retain primitive
kind or a referenced aggregate row. All record and array identities are assigned
before resolving descriptor edges, so mutual recursion does not require recursive
expansion or a second type owner.

This extends the owned checked type graph boundary. Compiler pointers remain
transient during lowering. Runtime values carry owner/generation handles and
immutable aggregate identities. Layout shape equality does not grant nominal
record identity. Declared fixed array extents remain part of the descriptor. An explicit IR flag
distinguishes fixed length zero from a dynamic array, which the former length
field alone could not express. Construction requires the exact extent and
append cannot change a fixed array length. Indexed replacement remains valid.

[Go's reflection type implementation](https://go.dev/src/reflect/type.go) keeps
kind-specific element, length and indexed field metadata distinct from type
identity. VJ uses that separation with owned descriptors and validated references;
it does not adopt Go's native layout. A descriptor lookup costs a table access,
and COW mutation can copy fields or elements. Neither cost is currently attributed
to full application performance by a qualified profile.

## Publication and lifetime

Registration validates every row, reference identity and referenced aggregate
kind across existing and staged rows before publishing. All descriptor copies,
identity allocation and registry capacity preparation finish before mutation.
Rejected registration consumes no identities. Records and arrays share this
publication operation; record-specific registration is only a builder for record
rows in the same registry.

A typed array has a nonzero Array identity. Dynamic runtime arrays may retain
identity zero, but they cannot satisfy a typed Array descriptor. Construction,
append and replacement validate the declared element descriptor before mutation.
Copying creates a distinct aggregate header sharing backing storage. Detachment
copies nested aggregate headers. Record fields referencing arrays validate their
array identity, and array elements referencing records validate record identity.
Collection follows elements and fields without recursively expanding types.

Only nullable reference fields are supported at this boundary. Numeric optionals,
general unions, dynamic source types and executable closures require their own
representation decisions. No unvalidated typed-array shim is permitted.

## Acceptance and remaining work

Tests must cover record/array mutual recursion, nominal mismatches, nested COW,
wrong kinds, dynamic arrays rejected as typed arrays, foreign/stale values,
registration atomicity and store moves. The compiler-owned binding replaces the
record-only binder; both aggregate shapes have one owner.

This storage boundary alone does not implement source array CFG operations,
HTTP transport or application benchmarks. Those integrations remain required in
all five C++ strategies. Rust files are outside this work.

Source array signature equivalence and canonicalization across separately
constructed compiler types remain required before general source transport. The
current binder assigns graph-node identities without claiming that all
structurally equivalent array nodes have already been canonicalized. Fixed
metadata is retained through one checked array-type constructor used by semantic
and both annotation paths.
