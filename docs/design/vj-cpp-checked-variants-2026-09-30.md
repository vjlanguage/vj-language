# Checked C++ variant values

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: design and runtime implementation in progress. Source enum execution and
source database integration are not qualified.

## Root problem and target boundary

The existing frontend emits VARIANT_NEW and payload extraction, but the C++
execution/value owner has no checked variant descriptor. Treating enums as records
with erased payload pointers cannot validate SqlValue or recursive JsonValue.
This is a language/runtime boundary problem rather than a SQLite implementation
choice. Every C++ strategy must consume the same checked nominal enum schema.

A variant schema owns distinct signed discriminants and an optional exact payload
type for each alternative. A unit alternative has no payload; a tuple or named
multi-field alternative uses an exact checked aggregate payload. Schema identity
is store-local and is derived from the defining enum, not from a spelling or a
payload shape. Recursive edges may refer to schemas in the same publication batch.

The runtime value owns its schema identity, active discriminant, and optional
payload. Construction validates the schema, tag, payload presence, and exact
payload type before publication. Values are immutable. Construction copies mutable
aggregate headers, and extraction returns a value-semantic copy; immutable variant
headers can consequently be shared. Extraction requires the expected active tag,
so a caller cannot reinterpret another alternative's payload. Collection follows
the active payload only. No parser/semantic pointer survives into runtime storage.

## Mature mechanism and tradeoffs

The [Rust enum contract](https://doc.rust-lang.org/reference/items/enumerations.html)
combines a nominal type, constructors, a discriminant, and unit/tuple/named variants.
VJ adopts those semantic distinctions, while retaining its existing checked value
semantics and collector ownership. The initial implementation uses an immutable
heap entry, not a fixed native union; this supports recursive payloads and shared
runtime ownership but may cost an allocation. It is a correctness foundation,
not a performance conclusion. Layout optimizations must be judged against the
same source semantics and representative application evidence.

## Integration gates

1. Owned runtime schemas, typed construction/extraction, COW isolation, wrong-tag
   rejection, owner/stale-handle rejection, and collector traversal.
2. Complete checked enum metadata captured from semantic declarations, including
   imported aliases, explicit tags, payload types, and recursive identities.
3. IR/CFG construction, matching, payload extraction, and all five execution
   strategies. Reject erased payload pointers rather than making adapters.
4. Ordinary source enum and database host tests; equivalent application benchmarks
   remain Unknown until the complete workload runs through the product command.

## Runtime storage qualification checkpoint

The shared ValueStore implements variant schema batches, discriminant/payload
validation, immutable construction, expected-tag extraction, NullableVariant,
value-semantic aggregate payload copies, and collector traversal. The focused
runtime test passes under all five CMake selections; B's complete suite passes
23 tests. Coverage includes unit and Bool/Int/Float/String payloads, embedded NUL,
exact scalar bits, array payload isolation at construction and extraction,
2,000 nested recursive values, nullable payload presence distinct from a unit,
nominal layout mismatch, foreign owner rejection, duplicate/invalid schema
rollback, and stale handles after collection.

These schemas currently originate from runtime test inputs. Compiler publication
of complete checked enum declarations and CFG admission remain incomplete. The
ordinary source fixture cppCheckedVariantSource.vj passes static checking and
IR construction, then fails on unsupported IR opcode 57 in main. The initial
fixture additionally exposed the checker's inability to infer return completeness
from a match with returns in every alternative; its explicit fallback follows the
current application shape rather than claiming that checker defect is fixed.

The semantic enum owner currently creates a zero-field nominal struct and stores
constructors separately in symbols. IR enum multi-field tuple construction can
erase heterogeneous payloads to Any. The next compiler change must publish the
complete checked alternative table, preserve the defining declaration and exact
payload tuples, and remove that erasure in the C++ pipeline before admitting
variant instructions. Runtime storage alone cannot establish source safety.

[All-five build commands, hashes, and the remaining source failure](../plan/evidence/cpp-checked-variant-values-2026-09-30.json)
record the qualification boundary. Review found no actionable issues in the
runtime delta. Complete application metrics remain Unknown; no Rust edits or
builds were performed.

## Checked source schema and helper checkpoint

The C++ frontend now publishes an owned alternative table in IR and captures it
in the checked type graph. Recursive arrays preserve enum identity; heterogeneous
tuple payloads preserve exact field types. A single record payload stays a record
rather than becoming an incomplete wrapper. Constructor signatures are published
after top-level declaration signatures, fixing forward references such as
`JsonValue::Object([JsonField])` when `JsonField` follows the enum declaration.

The frontend regression passes both the positive recursive schema case and three
negative cases in uncalled bodies: wrong forward-declared nominal payload, wrong
heterogeneous tuple element, and wrong recursive array element. Static checking
rejects these cases before execution. Nested namespace enums remain unqualified:
the existing module collector registers qualified enum symbols without complete
type and constructor publication. They do not acquire the new top-level Unknown
placeholders; recursive namespace declaration publication still needs work.

`variant_runtime.hpp` defines compiler-owned construction, tag reading,
expected-tag extraction, and copying through the shared ValueStore. Module 12
is registered in the product runtime. The B component test passes negative-tag
round trips, extraction/copy, unit-payload rejection, tag mismatch, invalid tag
metadata, invalid arity, unknown operations, and invalid layout rejection.
Read-only C++ review found no actionable issue in this helper delta.

CFG lowering is not yet wired to these helpers. Ordinary source enum execution
therefore remains incomplete, and all five complete-application performance
results remain Unknown. These checks establish correctness boundaries and do not
constitute a startup or throughput improvement. No Rust or Cargo files were
changed by this checkpoint.

## Source execution integration

The C++ lowering owner now admits construction, discriminant comparison, tag
reading, and expected-tag payload extraction. It requires complete owned enum
schemas, schema-declared tags, exact payload types, and agreement between the
instruction's declared type and its result type. Enum parameter, capture, local
value, and explicit copies select the variant helper, while record field
operations reject enum layouts. All extraction emitters carry their expected tag
explicitly; runtime extraction cannot reinterpret a different active alternative.

Ordinary match execution exposed two frontend defects. Returning arm bodies had
an extra jump appended after their return terminator. Also, a discarded match
statement generated a result local and load without any store when its arms were
statement bodies. The trace verifier correctly rejected that uninitialized local.
The frontend now emits merge jumps only for unterminated arms and uses an explicit
discarded-result mode for match statements. That mode still evaluates subjects
and arm computations but creates no unused result storage. Value-producing match
expressions retain their result path. Arm translation errors propagate rather
than silently leaving malformed control flow.

The ordinary source checks exercise primitive alternatives, a heterogeneous
Bool/Int/String tuple, a single forward-declared record payload, unit matching,
parameter copies, and the imported recursive JsonValue object schema. Results
and strategy-specific builds are recorded in
[source execution evidence](../plan/evidence/cpp-variant-source-execution-2026-09-30.json).
The initial attempt is retained, including D's verifier failure, separately from
the corrected revalidation. Component tests under all five CMake selections also
reject malformed declared types, absent discriminants, and missing payloads;
see [component evidence](../plan/evidence/cpp-variant-lowering-components-2026-09-30.json).

The complete VJBlog command still fails during static import preparation on
`intrinsic.db`. No listener or equivalent workload starts in that probe:
[application integration evidence](../plan/evidence/cpp-variant-application-probe-2026-09-30.json).
Source enum correctness does not qualify database pooling, source SqlValue Float
execution, generic/nested enum coverage, full-app execution, or performance.
