# C++ Nullable Reference Layout

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented nullable heap-reference transport and source environment
lookup. General union representations, narrowing, nullable globals and the
complete application remain incomplete. No performance result is claimed.

## Root cause and selected mechanism

The common source bridge previously erased optional function signatures into
Any, even after other type conversion paths retained Nullable nodes. Function
signature conversion now preserves Nullable and Union shapes in C++ builds.
An ignored non-Void source call also retains its typed SSA result definition:
ignoring a value does not change the callee's signature into Void.

The execution slots were unable to distinguish a missing reference from a
present reference. Valid ValueStore heap handles are nonzero. `NullableHandle`
uses the invalid zero handle for the empty alternative and the existing handle
payload for a present value. Its checked machine slot is 64 bits; the public
tagged ABI remains the existing 16-byte VjValue. No optional wrapper allocation
or extra indirection is introduced.

[Rust Option representation](https://doc.rust-lang.org/std/option/#representation)
uses invalid representations for supported non-null payload types.
[Swift single-payload enum layout](https://github.com/swiftlang/swift/blob/main/docs/ABI/TypeLayout.rst)
similarly permits an empty case to use a payload's extra inhabitants. VJ applies
this mechanism to its own nonzero handles, not raw pointers. It does not apply
zero-as-null to integers: zero is a valid integer and would lose information.
Numeric optionals and general unions require a separate representation.

## ABI and execution invariants

- Existing type codes retain their values; code 8 is NullableHandle.
- Slot zero crosses the ABI as `{Null, 0, 0}`.
- A nonzero slot crosses as `{HeapHandle, executionOwner, handle}`.
- Entry arguments and host results reject inconsistent tags, owners and null
  payloads. A HeapHandle with zero payload is not a valid present optional.
- Direct calls, locals and phi values retain the slot payload. Native emission
  reconstructs dynamic tags and owners at ABI and root boundaries.
- Nullable slots participate in precise safepoint liveness. Interpreter root
  snapshots omit the empty alternative; native and trace snapshots may contain
  canonical Null, which ValueStore does not trace as a handle.
- Handle generation and arena validation remain ValueStore responsibilities.
  Collection must preserve live present values across nested calls and host I/O.
- Void remains absence of an SSA result, not an optional reference.

`slot_value.hpp` owns interpreter and trace ABI reconstruction and validation.
Native code emits the equivalent checks and conditional tag/owner values.
The tiered strategy uses these interpreter and native contracts; AOT emits the
same native program lowering into an object and loads it normally.

## Source boundary

The source adapter currently maps Nullable(String) and an exact two-alternative
String/Null IR union to this layout. This is a layout rule, not permission to
erase alternative identity or relax language assignability. Source checking
must validate the actual semantic relation; conversion between independently
spelled optional and union types is not established by this checkpoint.

The compiler-owned EnvironmentLookup declaration now binds to the existing
real C++ EnvironmentHost Lookup operation. Its result signature is checked as
Nullable(String), with a distinct host result identity. Set/Get/Remove behavior
and process-snapshot ownership are retained.

The three source fixtures return lookup results through an ordinary nullable
parameter and function: present nonempty, present empty and missing. Trace
output verifies that both present cases return a nonzero HeapHandle and the
missing case returns canonical Null. This is focused product correctness,
not a qualified application benchmark or a content comparison of returned
source strings after program-owner destruction.

## Validation

The maintained CMake regression runs through the selected implementation.
It covers nested direct calls, host transport, forced collection, empty and
nonempty content, null, malformed entry values and malformed host results.
The tiered test requires native execution after promotion; the AOT test emits
and loads an object. Trace transport is tested without claiming trace promotion
for this non-loop workload. Indirect and suspended-task nullable transport
remain coverage gaps.

The first full regression pass exposed unconditional context reads in primitive
trace entry/return transport. Pure scalar execution may omit the value context;
managed execution may not. Entry/return reconstruction now uses zero owner IDs
when the context is absent, while managed-function validation still requires
an owner. The raw failed pass is retained in
`../plan/evidence/cpp-nullable-source-first-pass-2026-09-30.json`; the current
evidence records the corrected rerun.

Commands, outputs, result contracts and hashes are retained in
`../plan/evidence/cpp-nullable-source-2026-09-30.json`. All five build flags remain
separate. This change modifies C++ source, ABI declarations, build registration
and fixtures only; Rust implementation and FFI are untouched.

## Remaining application gate

Nullable source tests and narrowing, records, arrays, bytes, capabilities,
async production I/O and the missing intrinsic facilities remain required.
The full semantic/effect owner and graph-to-execution identities are not
complete. This checkpoint does not explain the historical 2.34 CPU ratio.
Application cold/hot startup, throughput, p95, CPU and memory remain Unknown.
