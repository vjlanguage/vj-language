# Admitted operation execution

Date: 2026-10-09
Status: descriptor ownership and callback binding implemented; typed leaf
lowering and full performance acceptance remain pending.
Scope: selected C++ ordinary source and checked-artifact execution. Rust is outside scope.

## Evidence and owning problem

The residual sample of the qualified forwarding product is retained in
`../plan/evidence/telemetry-residual-profile-1791517989846651000/`.
The ordinary application passed all 26 correctness cases before a ten-second
validated load. A two-second sample targeted the owned server PID during load.
The server and client exited normally and their retirement receipts were
independently audited. The original one-off collector has cancellation and
failure-enforcement defects recorded in `closeout-audit.json`; it must not be
reused. This successful diagnostic is not a reusable collector acceptance.
The compressed sample restores the recorded original hash. Approximately
1.28 MB of evidence is retained; borrowed product storage remains retained.

The main thread has 1,466 observations. The report also includes sleeping
worker threads, so the all-thread leaf total is not a CPU denominator.
Selected top-of-stack symbol observations are:

| Symbol | Observations |
| --- | ---: |
| call_continuation_runtime | 90 |
| SessionHostCatalogue::dispatch | 90 |
| execute_host_instruction | 71 |
| decode_execution_value | 58 |
| execute_primitive_instruction | 34 |
| JsonValueHost::decode | 22 |

These observations do not measure exclusive CPU durations or prove that one
symbol explains the full gap. They corroborate the source-level architectural
path: compiled operations still call a callback with block/instruction indices;
the callback retrieves the instruction, distinguishes operation families,
reconstructs tagged argument vectors, dispatches another generic owner, and
decodes the result back into canonical slots. JSON materialization and heap
allocation are real additional costs, not a complete explanation.

The measured value-flow diagnostic separately records 1,115 logical heap
allocations per 32-event response. `ValueStore::copy` returns an authenticated
handle rather than recursively copying data. Neither a new host language nor
prebuilding the application removes these execution-boundary costs.

## Mature mechanisms and tradeoffs

- [V8 Sparkplug](https://v8.dev/blog/sparkplug) removes bytecode decoding and
  dispatch while retaining compatible frames. Transfer the separation between
  compile-time operation selection and runtime value checks; do not duplicate
  the interpreter instruction decoder inside a compiled helper.
- [V8 Maglev](https://v8.dev/blog/maglev) uses known types to operate on unboxed
  values, boxing when required. VJ already has checked scalar/layout metadata;
  its internal operation ABI can consume canonical payload slots. Dynamic and
  external values still need runtime validation.
- [Swift's generics design](https://download.swift.org/docs/assets/generics.pdf)
  discusses concrete specialization eliminating abstract value manipulation.
  VJ can specialize operation metadata without introducing application-name
  rules. More descriptors/code increase build, startup and memory cost, which
  must be measured rather than hidden.

## Alternatives and selection

| Design | Benefit | Cost or unresolved requirement |
| --- | --- | --- |
| Retain index-based generic callbacks | Existing semantics and code remain easy to share | Repeats instruction selection and tagged argument packing |
| Bind immutable operation descriptors | Moves operation/signature/operand selection to admission | Descriptor ownership and lifetime; does not alone eliminate packing |
| Generate calls to concrete typed operation helpers | Removes decoding and argument vectors from compiled leaf operations | Native ABI, code size, error paths and root maps require validation |
| Replace all heap representation immediately | Could reduce JSON materialization overhead | Counts do not establish exclusive cost; broad ownership/GC risks |

Select immutable descriptors as the shared admitted boundary, with native
lowering to concrete helpers. Do not ship descriptor dispatch as a second
permanent compatibility path around the current callback. Preserve one
semantic operation owner, consumed by both interpretation and compilation.
Defer a heap representation replacement until allocation/collection cost is
attributed independently. No expected speedup factor is established yet.

## Contract before implementation

1. Full static graph checking and checked-function admission happen before
   publication or effects. Descriptor construction is transactional and cannot
   retain frontend pointers or references to unpublished candidates.
2. The immutable admitted function owns descriptors for its entire executable
   lifetime. A descriptor records operation family, exact layout/signature,
   operand/result slot identities, source location and effect class. Executable
   storage cannot outlive its descriptor owner.
3. Canonical slots remain the only activation values. Leaf helpers consume
   payloads from those slots and publish the result there; there is no shadow
   stack, separately retained argument vector or independent root owner.
4. Aggregate leaf operations may allocate but cannot collect, call user code
   or suspend. They validate owner, generation, bounds and applicable layout
   once at the owning heap operation. Static proof must not authorize accepting
   foreign or stale handles.
5. Collecting host operations publish the same checked cursor and complete
   roots before entering the host. Suspension, cancellation, shared cells,
   managed calls and code publication retain explicit scheduler boundaries.
6. Helpers return explicit status without throwing across generated code.
   Errors retain source location and existing observable operation behavior.
   Allocation failure cannot leave a result slot marked initialized.
7. Immutable source/artifact admitted metadata is shared by executions;
   mutable execution state is owner-thread local. Background compilation reads
   admitted metadata and publishes code only at the existing safe boundary.
8. Artifact data stores checked operations, never process-local pointers.
   Loading reconstructs descriptors after normal compatibility/full admission.

## Replacement and acceptance

Implement descriptor ownership and structural verification first. Lower
Record/Array primitives through it, then the noncollecting typed host helpers,
then evaluate managed-call cost separately. Remove replaced index-based
primitive callbacks once interpretation/native/source/artifact gates pass;
do not preserve alternate selectors or workload-specific names.

Required correctness gates include foreign/stale handles, layout mismatch,
bounds, mutation isolation, nested aggregates, initialized-slot failure,
collection after returned handles, source/artifact equivalence and host error
provenance. Required workload gates include all telemetry cases, the accepted
database workload, task lifecycle and resource release. Use fresh binary
identities and ordinary product paths for repeated predecessor/candidate/Node
controls. Measure startup cost, code/descriptor memory, CPU per response, p95
and throughput independently. Client capacity qualification remains necessary.

Backend benefit: ordinary field/array/library operations spend less time in
generic dispatch. Agent benefit: one admitted descriptor and one operation
owner make proof obligations and failures inspectable. Placement: compiler
admission plus internal runtime ABI, not a new user API or benchmark package.
Complexity is justified only if the replacement passes correctness and lowers
equivalent application cost without unacceptable startup/resource regressions.

## First implementation stage

The compiled continuation callback ABI now receives an immutable
`AdmittedContinuationOperation` rather than block/instruction indices.
The emitter copies the instruction, including its owned argument vectors and
source metadata, into stable individual allocations. These descriptors are
transferred to the executable allocation before entries are published and
retired after executable storage. Runtime callbacks no longer retrieve the
instruction from the original function's block table. There is no alternate
selector or serialized process-local pointer.

Evidence: `../plan/evidence/admitted-operation-candidate-1791518242465720000/`.
Product SHA-256 is `6b331c996c9c9f95acf7a4e028cc0905b204f471807fb0abe0d975b4a68928d3`.
The guarded ReleaseFast product build and checked frontend target passed.
Focused native continuation and owner tests passed, including register
preservation, CFI unwinding, managed handoff and reading nonempty argument
vectors after original function destruction. C++ source review found no
blocking ownership or ABI issue. Ordinary source VJ and Node each passed all
26 telemetry cases and exited normally. Completed focused build storage was
released after retaining test logs and binary identities; the product binary
remains leased.

Source identities were captured after this build; they do not independently
attest immutability throughout compilation. Performance scoring is disabled.
Artifact application validation, sustained controls and database regression
remain pending. Descriptor copying introduces compilation allocations and
retained metadata that require measurement.

This stage replaces instruction lookup only. Argument packing and generic
operation dispatch still exist. Continue with concrete typed leaf helper
lowering and shared operation ownership; do not declare the full execution
boundary redesign complete or infer a speedup from this structural change.

## Aggregate leaf binding stage

Record/Array operation bodies now have compile-time operation parameters.
Dynamic ingress selects those same semantic owners; compiled descriptors
bind the concrete function once and retain each argument's scalar type.
Emitter admission rejects invalid operation shapes rather than substituting
another execution path. Fixed-arity primitives use stack storage for at most
three tagged values; larger construction retains activation-owned scratch.
No heap, bounds, mutation-isolation or result-decoding checks were removed.
The internal tagged heap boundary remains; this is not complete unboxed native
lowering or elimination of the outer continuation callback.

The first focused link exposed an undeclared ValueStore dependency.
`ValueStoreOwner.cmake` now provides one shared CMake target, consumed by
execution strategies and direct code ownership. Duplicate execution source
ownership was removed. The original failure, repaired test results and
generation supersession remain recorded under
`../plan/evidence/aggregate-leaf-candidate-1791518568171845000/`.
ASan/UBSan value-flow tests, both native continuation tests and C++ review
passed. Completed focused storage was released, reclaiming 16,035,244 bytes.

The fresh owner-recipe product is tracked under
`../plan/evidence/aggregate-leaf-owner-candidate-1791518802772018000/`.
Its guarded product build and checked frontend regression passed with source
identities captured before compilation and verified afterward. Source and
ordinary artifact telemetry each passed all 26 cases. Sustained performance
acquisition is separate; no acceptance or speedup follows from these gates.

The later sustained diagnostic is closed at
`../plan/evidence/telemetry-sustained-1791518984452312000/`: all 601,221
responses independently replayed, source/artifact CPU 0.144009/0.148211
ms per response against Node 0.028040 ms (5.14x/5.29x). Node client capacity
remains unqualified. This one round does not establish a causal gain; the
initial bound is still missed. Aggregate binding is therefore insufficient
to explain or remove the overall runtime gap. Keep this distinction explicit
when selecting the next owning redesign.

## Residual string algorithm investigation

Current `call_string_runtime` validates complete text before each operation.
`SliceScalars` then invokes `utf8_scalar_offset` twice, and each invocation
also validates/counts the complete text before scanning its requested prefix.
Thus each successful slice performs three full validation scans plus prefix
walks and creates a new string. Repeated character slicing performs quadratic
scan work as input length grows. `ValueStore::make_string` currently stores
unchecked bytes, so dropping these checks is not justified.

[Rust String](https://doc.rust-lang.org/std/string/struct.String.html) maintains
valid UTF-8 as an invariant, with checked byte conversion at ingress.
[Go strings](https://go.dev/blog/strings) instead allow arbitrary bytes and
distinguish byte indexing from rune traversal. These are different contracts;
neither permits silently assuming VJ's current heap text is already valid.
Investigate encoding validity, scalar/byte indexing, iteration and ingress
ownership together before changing helpers. Invalid-input timing, external
hosts, JSON and artifact/literal construction need explicit migration gates.
Its exclusive CPU contribution and expected overall benefit remain unknown.
