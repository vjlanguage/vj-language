# C++ String Equality Contract

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: source equality and inequality are integrated through compiler-owned runtime declarations. Full application acceptance remains incomplete.

## Confirmed defect

The checked source frontend accepts String equality. The C++ scalar lowering
currently maps IR_CMP_EQ unconditionally to EqualInt. Backend validators reject
String operands, so `cppProgramEnvironmentSet.vj` cannot validate actual
written content. Comparing string handle payloads would also be incorrect:
independent allocations may contain equal strings.

## Semantic and ownership contract

String equality compares exact byte sequences, including embedded NUL, with
no implicit Unicode normalization. Validate both operands through their owning
ValueStore before any identity shortcut or content comparison. Foreign-owner,
collected, non-string, malformed, and moved-from inputs fail rather than compare
equal. Empty strings compare equal. Equal content in distinct allocations must
compare equal; common prefixes with differing length must compare unequal.

`ValueStore::strings_equal` now implements this operation using validated
length-aware string views. It neither allocates a language value nor mutates
the heap or invokes collection on the successful path. Validation errors remain
explicit. Owner lifetime and single-owner execution remain caller obligations.
No process-global owner lookup or raw pointer embedded in a language value is
introduced.

## Remaining execution boundary

Lowering must select comparison operations from checked operand types, rejecting
mixed or unsupported types before backend compilation. The byte-content
primitive belongs to the runtime value owner. Backend execution needs a shared,
versioned primitive boundary that carries that owner explicitly; a native
comparison cannot dereference opaque handles or assume an arena is a pointer.
Do not duplicate content lookup logic across the five strategies. Interpreter,
trace fallback and native code must propagate invalid-value failures consistently.
Native compiled comparisons must preserve the same semantics as fallback.

Before selecting a transport, compare a dedicated pure runtime primitive callback
against extending the explicit execution context with its borrowed value owner.
Account for standalone C++ and existing ABI consumers. Do not route source
comparisons through benchmark-only functions, magic names or prepared programs.
A nonallocating comparison does not require a collection safepoint; future
allocating operations must separately publish live roots.

## Acceptance

The value-owner regression covers distinct equal allocations, unequal binary
content, unequal prefix length, empty strings, foreign owners, non-string
operands, collected equal handle bits, and moved-from stores. Evidence is in
`../plan/evidence/cpp-string-value-equality-2026-09-30.json`.

Backend acceptance remains pending: all five source paths must pass the exact
Set/Get/Remove lifecycle fixture and independent equality/inequality cases,
including invalid ABI operands. Full application startup and throughput remain
Unknown. These unit checks are not a performance benchmark. Rust source was
not modified for this primitive.

## Selected transport and implementation

The compiler lowers checked String EQ and NE into private runtime declarations
with explicit compiler identities StringEqual and StringNotEqual. Private IR
names begin with `@` and cannot be source bindings. Existing declarations must
have matching identity and external declaration status. No source-visible
wrapper or name-based capability is introduced. Non-String comparisons retain
their existing lowering.

The existing versioned runtime callback transport binds these operations in a
separate value module. Binding verifies two String parameters and a Bool result.
The product context borrows the stable program ValueStore and dispatches to
`strings_equal`; inequality negates only a successful comparison. All five
strategies use their normal checked call mechanism. There is no Rust change or
ABI layout extension. String-only programs need a value context but do not
capture the process environment. Mixed programs share the same owner with the
environment snapshot.

This reuses the current conservative call/safepoint contract. It does not yet
provide a specialized pure native operation: trace recording currently stops
at these runtime calls. Whether that cost matters must be measured in the
equivalent application before changing its execution boundary. No performance
improvement is claimed for this correctness integration.

The original Set/Get/Remove fixture now verifies the exact stored string
contents and their disappearance after removal. A separate source fixture
checks equality through ordinary function arguments, embedded NUL, differing
bytes after NUL, unequal prefix lengths, empty strings and equal-content
inequality. Evidence is recorded in
`../plan/evidence/cpp-source-string-equality-2026-09-30.json`.

The earlier sections describing pending integration are historical diagnosis
and design context; this checkpoint supersedes their implementation status.
