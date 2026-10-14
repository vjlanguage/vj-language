# C++ String Host Contract

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: partial implementation foundation; product intrinsic registration and
complete String operations remain unimplemented.

## Contract and implementation order

The existing `std.string` API distinguishes byte length from Unicode scalar
length and specifies scalar positions for slicing and search results. Preserve
this observable contract for equivalent application comparisons. Rust's
[char](https://doc.rust-lang.org/std/primitive.char.html) and
[str](https://doc.rust-lang.org/stable/core/primitive.str.html) documentation
provide the applicable distinction: scalar values differ from grapheme clusters,
and character iteration must retain byte boundaries for slicing.

The shared C++ UTF-8 scanner validates encodings and counts scalars in one
allocation-free linear scan. Scalar offset lookup validates the complete input
before returning any boundary; it uses constant auxiliary space and a second
bounded scan. This is an implementation foundation, not a claim that all stored
VJ String values are currently validated. Existing environment validation now
uses this same owner and independently rejects embedded NUL for OS operations.

Next, connect the full intrinsic API through compiler-owned capability identities
and exact signatures. Scalar slicing and replace need three arguments, so the
shared host signature registry must support that arity. Split returns a typed
String array and must use the checked result's owned aggregate layout, not an
untyped array or arbitrary integer layout. Validate all input handles before
allocation. New strings and arrays belong to the invocation ValueStore and
must remain reachable through existing host safepoints and result publication.

Unicode casing and whitespace handling require an explicit Unicode data version
and consistent behavior across build selections. Locale-dependent `tolower`
or ASCII-only casing cannot implement an undocumented substitute. Empty needles,
empty delimiters, reversed or invalid slice ranges, and malformed UTF-8 need
explicit consistent contracts before runtime implementation. No dummy source
exports may be used to pass the static import gate.

## Verified checkpoint

Eight B backend test suites passed. Regression cases cover multibyte boundaries,
embedded NUL, malformed encodings and out-of-range positions. C++ review approved.
Evidence: `../plan/evidence/cpp-string-utf8-foundation-2026-09-30.json`.
Full application import admission still stops at `intrinsic.string`; no product
String host performance or application benchmark is established. No Rust code
was modified.


## Host signature and aggregate result checkpoint

The shared compiler host registry now supports three parameters and exact Int
and dynamic String-array types. Semantic publication and runtime declaration
matching share these categories. Aggregate-returning host bindings explicitly
request the checked result layout; lowering resolves it from the program-owned
type graph and validates the call result against the declaration before emitting
the host instruction. Primitive result identities retain their existing meaning.
This enables a typed split result without hardcoding a layout ID or constructing
an untyped array.

All five backend builds and forty CTest suites passed. The new regression lowers
a three-argument array-returning host and confirms that placeholder identity999
is replaced by a valid owned typed-array layout. This is a descriptor/lowering
check, not proof of source String host registration or runtime String behavior.
B product/frontend rebuilt and ordinary Void await still passes. C++ review
approved. Evidence: `../plan/evidence/cpp-string-host-boundary-2026-09-30.json`.
No Rust changes or application performance measurements were made.

For the remaining Unicode casing implementation, compare Go's
[String API](https://pkg.go.dev/strings) and utf8proc's
[scalar casing API](https://juliastrings.github.io/utf8proc/doc/utf8proc_8h.html).
These references support evaluating scalar mappings and Unicode whitespace;
they do not establish VJ's selected behavior or an implemented dependency.


## Core runtime checkpoint

The C++ String runtime now implements eleven operations over owner-validated
String handles: byte/scalar length, scalar slicing, concatenation, containment,
prefix/suffix checks, scalar-index search, replacement, typed split and signed
base-ten formatting. Inputs must be valid UTF-8; embedded NUL remains ordinary
String content. Negative, reversed and out-of-range slice positions fail rather
than clamp. Missing search returns -1; an empty needle matches at scalar zero.
Replacement processes all nonoverlapping occurrences. An empty replacement
needle inserts the replacement at each scalar boundary, including both ends.
An empty split separator emits one String per scalar; empty input yields an empty
array. A nonempty separator preserves empty leading/trailing/intermediate parts.
These are selected C++ core behaviors pending ordinary product integration.

Split checks the exact dynamic String-array layout before creating parts,
including for empty output. A generic ValueStore descriptor query supplies this
check; Int, nullable String and fixed-zero array layouts are rejected. Array
construction uses the existing typed owner and collector traces its elements.
A regression verifies split Strings after collection with only the array rooted.
Result publication occurs only after successful construction. Allocation failure
may leave unreachable intermediate values for later collection; no result is
published. The existing product exception boundary must remain active when this
helper is connected to host dispatch.

B's eight backend suites passed. This checkpoint does not register source
intrinsics or implement trim/casing. The full application's first admission gap
remains `intrinsic.string`; application metrics remain Unknown.
Evidence: `../plan/evidence/cpp-string-runtime-core-2026-09-30.json`.


## Ordinary source integration checkpoint

All fourteen String intrinsic exports now use compiler-owned private capabilities
and real C++ runtime dispatch. B's ordinary core source probe exercises all
fourteen, including typed split and three-argument operations, and returns42.
B product/frontend build and eight backend suites passed. Review approved the
integration; its coverage correction was resolved by adding explicit concat.

Unicode trim follows White_Space. Vendored utf8proc Unicode17.0.0 provides
locale-independent simple scalar casing: no normalization, full case folding,
context-sensitive casing or multi-scalar expansion. C++ builds require this
backend; no ASCII fallback is admitted. CMake builds the vendored dependency;
Zig links the existing Unicode owner plus the new C++ helper. Unit tests verify
all-space trim, Greek/Latin mappings and embedded NUL.

The original comprehensive probe remains failing on unsupported opcode14 in
main. The core probe preserves its individual assertions using supported
conditions; it is not proof of complete operator coverage. Diagnostics now
include opcode and owning function. VJBlog advances to missing `intrinsic.url`.
Other four product binaries were not rebuilt; application metrics remain Unknown.
No Rust changes were made. Evidence:
`../plan/evidence/cpp-string-source-integration-2026-09-30.json`.


## Comparison gap resolved for validated source (2026-09-30)

The original comprehensive source fixture now passes unchanged, superseding the
preceding unsupported-opcode finding. Common lowering covers signed I64 NE, LE,
GT and GE using equality/less-than, operand swapping and a typed Bool negation
operation. Logical NOT has its own Bool input/result instruction in the C++ ABI;
all five backends validate and execute it, and liveness tracks its operand.
No Bool-to-Int coercion or additional control-flow paths are used. This does not
claim Bool equality, arbitrary numeric widths or full language coverage.

All five backend builds and forty suites passed. A selected-product unit case
verifies true/false inversion under every strategy. Four B ordinary source probes
pass, including the unchanged original String fixture, a signed comparison
fixture and repeated Void awaits. Other CLI binaries were not rebuilt.
Evidence: `../plan/evidence/cpp-integer-comparisons-2026-09-30.json`.

Correction: the original all-strategy claim for the newly added Bool negation case used stale test binaries. A subsequent fresh build exposed an invalid test field (`constant.i64`), corrected to `constant.u`. All five strategies were then rebuilt and passed eight tests each. The authoritative replacement evidence is `../plan/evidence/cpp-url-and-fresh-strategy-validation-2026-09-30.json`; the source CLI results above remain separate evidence.
Full application support and startup/runtime benchmarks remain incomplete.
