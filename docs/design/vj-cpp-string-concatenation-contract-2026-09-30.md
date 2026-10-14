# C++ String Concatenation Contract

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Problem and ownership

Dynamic source concatenation previously produced a `_string_concat` reference
without a selected C++ implementation. The source compiler now publishes a
private, checked `StringConcat` capability. Spelling, imports and aliases do not
grant that identity. Comparison and concatenation share one declaration builder
with exact parameter and result signatures. Constant folding remains an ordinary
compiler transformation; validation uses parameter-dependent concatenation.

The product owns host binding, result-type validation and the value arena.
Every backend uses its normal checked call machinery. The shared value store
owns immutable strings; operands must be live string handles from that store.
There is no legacy VM call or alternate benchmark entry point.

## Mechanism and alternatives

[V8's string representation documentation](https://chromium.googlesource.com/v8/v8.git/+/refs/heads/main/docs/objects/strings.md)
describes sequential and cons strings: cons nodes defer copying, with flattening
needed by consumers requiring contiguous content. This demonstrates why string
concatenation belongs to the string owner rather than to integer arithmetic or
source-name dispatch.

The current C++ host APIs consume contiguous byte views. This integration uses
one fully materialized immutable result, with checked combined length and
reserved capacity. It preserves embedded NUL bytes and copies both operands
before publishing a heap entry, because publication can relocate inline string
storage. Operand strings remain unchanged. A rejected owner, kind, generation,
length or allocation produces a failure; no invalid result is published.

This is a correctness integration, not a finding that flat strings are optimal.
Flat concatenation costs O(left bytes + right bytes); repeated appending can be
quadratic. Cons strings would require graph tracing and a flattening/lifetime
contract across every consumer. That change remains open until a representative
application profile attributes meaningful cost to concatenation and compares
allocation, retention and flattening costs. Neither representation establishes
an application performance result without equivalent measurements.

## Lifecycle and validation

Public string reads reject a moved-from store before dereferencing its owner.
The regression covers that API directly and through concatenation, as well as
the surviving destination store. Tests also cover binary bytes, empty strings,
self-concatenation, foreign handles, wrong value kinds, heap-table relocation,
retention of a concatenated result after collecting its operands, and stale
operands.

Source validation invokes a parameter-dependent `join` function and compares
actual content after nested concatenations. Backend selection remains a build
flag. Trace host calls remain trace boundaries; source checks do not prove that
this operation executes inside a native trace or promoted tier.

Validation evidence is maintained at
`../plan/evidence/cpp-source-string-concat-2026-09-30.json`. The first-pass record
retains the moved-from failure. Full application startup, throughput, latency,
CPU per valid response and memory remain unmeasured for the five C++ strategies.
No Rust implementation or build files were changed in this work.
