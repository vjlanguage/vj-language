# C++ Array Construction Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: compiler construction contract implemented and checked; execution
integration remains incomplete.

## Application requirement

HTTP Request and Response contain arrays of declared records, including Header
and MultipartPart. Preserving those element types is required before host I/O
can transport a checked application request. A numeric or erased element type
inferred from the first IR operand does not preserve that contract.

## Construction and failure rules

A checked array literal retains its semantic array type, evaluates elements in
source order, and emits one complete `IR_ARRAY_INIT` with every initialized
element as an operand. No partially filled array becomes a source value. Empty
arrays retain their checked element type; the compiler must not invent Int as
the default element type. An expression failure propagates and prevents
publication. Operand ownership belongs to the compiler module and instruction.
Spread construction needs a separate variable-length builder contract and is
rejected until that contract is implemented in the selected C++ product.

[Rust Vec's documented invariants](https://doc.rust-lang.org/std/vec/struct.Vec.html)
distinguish initialized length from spare capacity. VJ adopts the initialization
boundary, not Rust's ownership or allocation representation. Unlike a literal
expanded into allocation and setter calls, complete construction gives the
runtime a single place to validate element types and establish roots before
publishing a handle.

## Required runtime owner

The C++ aggregate owner must bind both record and array shapes from the owned
checked type graph. Array descriptors must preserve element identities across
recursive record/array edges. A shared array header retains its store owner,
generation and checked element descriptor. Construction and replacement validate
every element; reads and copies follow aggregate value semantics. Nested writes
must commit through array and record access chains. Collection traces reachable
elements. Descriptor publication must validate the whole graph before mutation.

Array storage already exists, but its untyped vector API does not establish this
source contract. It must be integrated with the same descriptor owner as records,
not wrapped in an unchecked source-specific transport. Backend signatures and
host parameters must validate that descriptor rather than only the Handle tag.

## Migration and acceptance

1. Normalize source literal construction and test order, complete operands,
   checked types, empty arrays, wide arrays, and retained compiler failures.
2. Extend the shared checked aggregate descriptor owner and storage validation.
3. Lower construction, reads, writes, length and copies through every selected
   C++ backend; test nested copy/writeback and forced collection.
4. Transport HTTP records containing arrays through real host implementations,
   then run equivalent ordinary application benchmarks.

Compiler IR checks are not source execution evidence. These steps do not change
Rust files and do not establish any application performance metric.

## Validation scope

The maintained compiler test checks source call order, complete five-element
operand ownership, typed empty String arrays, typed empty record arrays inside
a record, retained expression failure without construction publication, and a
300-element operand table. Array initialization is named, dispatched by the IR
visitor, and classified as effectful so allocation and validation are retained.
Allocation failure guards in the empty record-field path have source review;
fault injection was not performed.

The validation record is `../plan/evidence/cpp-array-construction-2026-09-30.json`.
Ordinary execution probes deliberately stop at the unsupported runtime boundary;
they do not count as successful array executions or performance measurements.

The aggregate-owner implementation now retains declared fixed extents with an
explicit fixed-length flag, including length zero. Runtime source integration
and structural array identity across equivalent compiler types remain separate
acceptance gates.
