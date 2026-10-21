# Five-tier managed root and durable continuation qualification

Status: acceptance design before implementation, 2026-10-19.

## Confirmed gap and decision

The maintained GC fixture executes two typed-slot and two native-baseline cases.
The five-tier partial-call fixture uses integers. Neither proves that a reference
survives collection with an actual JIT/trace/AOT activation paused, or that code
retirement resumes that same rooted cursor. This is a coverage defect; no runtime
corruption or performance bottleneck has been reproduced.

[LLVM statepoints](https://www.llvm.org/docs/Statepoints.html) explicitly associate
live references with a continuation. [V8 Liftoff](https://v8.dev/blog/liftoff)
maintains value locations across baseline execution. VJ already has canonical
checked slots, initialized flags and a durable cursor, and prohibits collection
inside a native borrow. Validate that existing owner at its supported idle
boundaries; do not introduce machine-stack scanning, a second root registry or a
new backend. Collection inside running native machine code is not this contract.

## Boundaries and invariants

Use the existing maintained GC target. Preserve its original cases. A new checked
String caller retains its argument while executing a three-instruction scalar
prefix, function identity, an unsupported scalar conversion and a String identity
call. The prefix can be traced; the reference-producing neighbor bounds the trace.
Execute typed-slot, baseline, JIT, trace and checked AOT-image lanes. Ordinary lanes
also roundtrip checked artifacts. AOT must encode/decode its native image and bind
the restored checked owner, not just set an AOT boolean on an unrelated catalog.

For each lane, run normal continuation and optional-code retirement after the
first three committed instructions. Collection before execution must reclaim an
unrelated String and retain the input. After an exact three-unit Yield, collect
again, assert the live String and scalar 42, and optionally retire the tier owner.
Resume one checked unit at a time through function identity and IntToFloat; assert
cursor positions, conversion bits and no prefix replay. Native lanes require real
per-function entry/instruction diagnostics; trace requires completed trace units.
Retirement must prevent further native entry while preserving checked execution.

At managed child entry and child return, collect and verify the String. After
parent return, collect while its result remains rooted, verify the same handle,
then pop and collect to prove reclamation. All values use the production
ComponentHeap/reference policy; the original ValueStore cases remain historical
regressions rather than the new fixture's value owner.

## Lifetimes, concurrency, failures and fallback

The execution owner alone advances frames and collects. Metadata/native catalogs
may be prepared synchronously in the fixture to pin each mechanism; actual entry
is independently observed and this diagnostic setup has no performance credit.
AOT uses its checked packaged code without synthetic hot feedback. The profile
stream outlives its heap-allocated profile. Idle collection leases authenticate
root maps before enumeration. Root lifetime is frame-owned, not a C++ local handle
or a shared_ptr to a value. Native helpers cannot collect; managed continuation
and optional-code retirement retain exact slots, flags, checked body and cursor.

Bad admission, unsupported required tiers, malformed artifact/image, wrong actual
entry, premature reclamation, retained garbage, replayed cursor, wrong output or
bounded-turn exhaustion fail the test. Do not turn them into passing skips or
relax semantic assertions. No production migration or runtime change is intended.
If a runtime defect appears, retain the failing fixture and define its owning
repair before changing production code and reacquiring affected product evidence.

## Acceptance and scope

Acquisition: `docs/plan/evidence/tier-root-continuation-20261019T053936Z`.
Budgets are 1 GiB evidence, 2 GiB generated increment and 16 MiB fixture input,
using the shared guarded roots and 35/20 GiB watermarks. Bind source and all
ordinary products before/after Fast/Safe fixture builds. Authenticate the sealed
parent, preserve every failed acquisition and exact test producer. Test-only
source differences may preserve ordinary qualification only by explicit identity.

This host-runtime integration test benefits backend/automation reliability and
agent diagnosis. Complexity is a bounded cross-tier matrix in an existing fixture,
with no public API, selector, adapter or runtime owner. Passing it qualifies these
root/continuation cases, not all package/L5 obligations, G4/G5, release platforms,
startup or any performance metric. No Node comparison is permitted.

## Review and fixture admission correction

The first acquisition failed at link: complete runtime admission requires the
canonical ComponentJson and SqliteConnection implementations. Add those two
existing source files to this GC test target only; preserve the remainder of the
build recipe and all ordinary products. This is a test link dependency, not a
production runtime defect. Preserve the failed terminal acquisition and source.

Ordinary native lanes explicitly heat both caller and identity callee, while AOT
uses its packaged catalog. Normal native cases must use the borrowed identity;
typed and retired cases must expose ManagedCall. Record and assert the distinction:
11 of the 18 cases collect with a managed child both active and returned; seven
normal native cases collect at parent boundaries. No collection inside a borrowed
native activation is claimed. Check target bounds/executable ownership before
indexing the managed child's descriptor. This makes the coverage claim exact.

The second acquisition reached fixture execution and rejected runtime admission:
the standalone String identity was incorrectly used as the product entry despite
requiring an argument. Add a valid parameterless main and retain identity/caller
as functions 1/2. This corrects the fixture to the ordinary product admission
contract. Preserve the rejected executable, source, guard receipts and logs; no
runtime defect or passing acquisition is attributed to this setup failure.

The third acquisition reached a legitimate cold managed call but the fixture
inspected the callee target before lazy admission. Follow the scheduler's owning
boundary: validate the target index, call ensure_function_plan at the reached
ManagedCall, then validate/use the target. Preserve the rejected executable and
source. This is a fixture omission; no runtime admission guard is weakened.

## Executed results

Final v4 Fast and Safe guarded GC gates each pass all 18 new matrix cases and the
original four GC cases, together with the existing root-liveness/environment
prerequisites. Independent raw replay confirms the expected 11 managed-child and
seven borrowed-child cases per configuration. The trace prefix commits three
specialized instructions. Every retired native case records exactly three rooted
native instructions and one entry before typed continuation. Normal native cases
record IntToFloat handoff attempts and complete the checked conversion; attempts
are diagnostics, not repeated effects or performance measurements.

The runtime implementation and all nine ordinary products per configuration are
unchanged. The named GC fixture and exactly two GC-target link inputs are the only
new implementation/build differences. Parent workload results remain qualified by
explicit identity, not fresh acquisition. Full G4/G5 and all six performance metrics
remain unaccepted. Raw commands, failures, archives, profiles, source identities,
reviews and verification are retained in the acquisition directory.
