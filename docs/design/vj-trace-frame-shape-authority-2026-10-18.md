# Trace scalar shape authority

Status: decision before implementation.

## Evidence and root cause

`trace-structure-20261018T135552Z/inspect-before.stdout` records actual checked
Blog response, queryInteger and safeRequestId functions from the current program
artifact. The trace scalar predicate indexes layouts with `value_type_roots[value]`.
Those roots are canonical one-based type words. `frame_from_type_words` explicitly
converts them to zero-based shapes. For example, Blog integer root10 is shape9;
the trace predicate reads neighboring shape10 and rejects the integer as containing
references. The inverse ordering can incorrectly admit a reference local.

The read-only inspection tool uses the existing artifact decoder; it does not
execute application work or provide an alternative product backend. Its earlier
link failures are retained. Its initial `refs` column deliberately reproduces the
faulty direct indexing and must not be interpreted as the actual value's layout.

## Compared designs

LLVM's CodeView TypeIndex distinguishes type references from array indices with
an explicit conversion:
https://www.llvm.org/doxygen/TypeIndex_8h_source.html

Subtracting one in the trace predicate would fix the offset but duplicate the
frame's type-word conversion. Use the already admitted function frame's value
ranges instead. The frame has already resolved canonical type words, missing
state holes and serialized layout admission. This is the same authority used by
native operands; it introduces no eligibility cache, adapter or runtime owner.

## Boundaries and invariants

- Scalar checks accept only SSA value IDs within the body value count, never the
  appended local range. Require a present frame range and an in-range shape.
- Missing roots remain invalid frame holes. Reference-containing values remain
  excluded. Read reference facts from the retained checked layout owner.
- The plan/frame/layout owners already share the checked program lifetime.
  No allocation, concurrency, wire format, publication or retirement rule changes.
- Calls, allocation, host effects, async-body exclusion, shared-local exclusion,
  contiguous-region length, feedback thresholds and fallback remain unchanged.
- Existing typed-slot execution is the fallback if no admissible region exists.
- This core repair benefits backend promotion and agent verification. Complexity
  is one authority substitution plus layout-order regressions, not a new subsystem.

## Acceptance and migration

First demonstrate the old predicate fails an integer-local region with an adjacent
reference layout. Require reference-local rejection under the opposite ordering.
Exercise both layout orders to avoid depending on incidental graph numbering.
Then run Fast/Safe product/database suites and replay the same real Blog/Express
source/program/AOT workload. Require exact responses/effects and inspect actual
trace execution, not publication alone. Retain bounded-budget fallback tests.
Old producer results remain historical after rebuilding. No Node comparison,
speedup or G3 closure follows from this repair alone.
