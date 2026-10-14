# C++ Void Call Contract

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for synchronous source Direct and Host Void calls across all five selected backends; native Indirect Void calls also have explicit regression coverage. Full runtime and application acceptance remain incomplete.

## Evidence and scope

A temporary product binding connected the existing two-string EnvironmentSet
implementation to its checked Void declaration. All five selected compiler
builds succeeded, but every source lifecycle run failed. The experimental
binding was withdrawn. Exact commands and outputs are in
`../plan/evidence/cpp-environment-set-product-2026-09-30.json`.
The source fixture also contains String equality. Its comparison currently
lowers to EqualInt, causing a separate interpreter validation failure. These
failures do not measure application performance or explain the historical
Node.js CPU ratio.

## Root cause

The checked source frontend already represents a Void call with no result and
IR_RET_VOID with no operand. Lowering publishes UINT32_MAX as the absent result
identity. The execution backends do not consistently preserve that distinction:

- Typed-slot result discovery exempts Void Direct and Indirect calls, but not
  Host calls. Host execution maps Void to INT and writes a result slot.
- Native program validation requires instruction value types and allocates
  forward values for every instruction except local stores. Void calls and
  Void function returns need explicit non-value handling; allowing Void as a
  general scalar would violate the value model.
- Trace validation allocates a result for Host and Direct calls. Host return
  conversion maps Void to INT and writes its result slot.
- Tiered execution inherits interpreter and native validation. AOT inherits
  native validation and emission. Fixing only the product binding cannot fix
  these owners.

## Required invariant

Void describes the absence of a language value. It is not a scalar value or an
integer zero. No result SSA identity, storage slot, phi input, local, argument,
or GC root may represent a Void value.

A Void Direct, Indirect, or Host call has result identity UINT32_MAX. All other
value-producing instructions must have a valid unique result identity. Call
argument signatures remain checked normally, and failures propagate before the
caller continues. Void calls remain effectful instructions and safepoints even
without a result; liveness must use instruction identity rather than result ID.

A Void Return has no operand. LLVM emission uses the existing status/payload
execution convention with an ignored zero payload, without constructing a
language result. The host ABI carries completion as NULL with auxiliary zero
and payload zero. Backends validate this representation and skip result-slot
writes. Reject malformed result identities and malformed host results.

## Implementation boundaries

1. Normalize absent-result validation in typed CFG decoding, native validation,
   trace validation, and liveness discovery. Do not relax scalar type checks.
2. Implement Void language-function return, direct and indirect call completion
   without forward SSA values or destination slots.
3. Implement Void host completion in interpreter, native code, and trace
   fallback. Host calls remain outside compiled traces under the current trace
   contract.
4. Bind EnvironmentSet only after every selected backend passes these contracts.
5. Implement String equality separately using owned UTF-8 byte content, never
   handle identity or integer equality. Embedded NUL and distinct allocations
   with equal content require explicit tests.

## Acceptance

Exercise nested Void functions, indirect Void calls, host calls with live
managed arguments, caught/reported failures according to the selected runtime
contract, and malformed CFG/ABI rejection. Verify that returning from a Void
callee neither corrupts caller slots nor loses live roots. Then run the source
Set/Get/Remove lifecycle fixture through each product build. Also run a fixture
without String comparisons to isolate Void completion from equality semantics.
Record the five schemes separately. These focused checks establish correctness
only; the full equivalent application remains the performance acceptance gate.

## Mature implementation reference

LLVM distinguishes Void call instructions from value-producing calls and
provides `ret void`; use the installed LLVM IR definitions and verifier as the
native backend contract. The language-level decision above preserves this
absence of a value through the VJ ABI rather than inventing a dummy scalar.
Official reference: https://llvm.org/docs/LangRef.html#call-instruction and
https://llvm.org/docs/LangRef.html#ret-instruction. The web fetch failed in this
session; the installed LLVM 18 headers are available for implementation review.

## Implementation checkpoint

The production EnvironmentSet binding is now enabled after all five selected
compiler builds executed `cppProgramVoidHostCall.vj` successfully. This separate
fixture isolates Void completion from the still unsupported String equality
in `cppProgramEnvironmentSet.vj`. It exercises a nested Void wrapper, multiple
two-string Set calls, Get, positive and negative Remove, and an integer caller
return. It does not verify the exact Get string contents.

Interpreter and trace decode Void calls without result slots and validate
canonical NULL host completion. Native validation and emission preserve absent
results and Void returns. Native host temporary allocations are keyed by
instruction identity, allowing multiple Void calls to share the absent-result
sentinel. Liveness does not define a Void value.

The two-argument source call exposed an independent native ABI layout defect:
a two-index LLVM GEP selected a struct field rather than the next array element.
A single element index now advances by the whole native value layout. The new
native regression checks both full argument values, repeated Void host calls,
nested Direct and Indirect Void completion, failure propagation, nonzero NULL
payload, wrong tag, wrong auxiliary identity, and invalid destination rejection.

All five schemes passed the three source product checks and their six CTest
entries. Evidence: `../plan/evidence/cpp-void-call-validation-2026-09-30.json`.
These are correctness checks, not throughput or startup results. Trace does
not gain general indirect-call support through this change. Source async,
nullable values, aggregates, remaining hosts, and full product packaging are
still separate integration gates. Rust source was not modified.
