# Job-owned stack investigation

Status: source-confirmed ownership investigation; design proposal, not implemented.

## Evidence and rejected premise

The synchronous capability intervention regressed equivalent source CPU 4.99%
and artifact CPU 5.78%, despite passing correctness. It was restored to the
preceding accepted generation. This rejects that implementation's net speedup,
not the need for safe ownership. Do not replace it with another per-helper trust
flag, capability dispatcher, or cached selector.

The current session creates a separate ComponentFrame, RegisteredComponentFrame,
ComponentCall and ComponentActivation for every managed synchronous call. Frame
and registration also acquire shared ownership. Return publishes the complete
result before callee root retirement and pops the activation/call item. Frame
construction scans admitted ranges for traversal depth and initializes one
canonical buffer. The optional promoted-cell vector is separate. The old claim
of multiple independent frame buffers does not describe this source.

There are explicit object/storage creation sites and shared ownership conversions;
this is not an authenticated count of malloc calls or allocated bytes. The prior
family diagnosis counts about 152 calls and 153 returns per valid response, with
startup/qualification included. Sampled phases overlap and have clock overhead.
Do not multiply them into an exclusive CPU share or predict a speedup.

[Source snapshot](../plan/evidence/managed-stack-source-audit-1791597799817940000/audit.json).

## Mature mechanisms and tradeoffs

- [Lua CallInfo](https://www.lua.org/source/5.4/lstate.h.html) separates call metadata
  such as stack positions, saved PC and continuation from the thread value stack.
  Borrow that separation; do not import Lua dynamic values or longjmp semantics.
- [Go stack management](https://go.dev/src/runtime/stack.go) owns stacks per goroutine
  and explicitly adjusts references when copying them. A copied VJ stack would
  require equivalent pointer/closure/host audits. Stable segments avoid relocation
  at a memory/fragmentation cost; they do not make escaped aliases safe.
- [V8 Sparkplug](https://v8.dev/blog/sparkplug) shares interpreter-compatible frames
  across execution tiers, supporting stack walking and avoiding frame translation.
  Keep one VJ typed layout/root-map contract across reference/native execution.
  Do not infer V8's call cost or adopt its GC representation without evidence.

## Candidate comparison

| Candidate | Common cost addressed | Open cost and risk |
| --- | --- | --- |
| General direct typed lowering | Helper dispatch and repeated static decoding | Architecture-specific emitter growth and dynamic-reference correctness |
| Job-owned segmented execution stack | Per-call object/control ownership, frame construction and retirement | Escapes, suspension, cancellation, generation reuse and root lifetime |
| Native C++ recursion for source calls | Outer call dispatch | Reject as default: unbounded source recursion, suspension and cleanup need retained state |
| Reuse old frame shared_ptr objects from a pool | Some allocations | Reject: retained aliases can observe reused headers; preserves the ownership split |

## Proposed ownership contract

A job owns stable frame segments and a logical activation stack. Records retain
function/PC, parent coordinate, return destination and immutable layout. Frame
references authenticate job identity, slot and generation. Synchronous push/pop
uses this owner; spawn creates another job and await retains the entire job.
Source calls must not recursively consume the native C++ stack.

No raw frame reference escapes collection, suspension, job switch or retirement.
Closures capture promoted environment cells, not frame addresses. Callback and
terminal result consumers must explicitly retain job lifetime or move results to
a separately rooted result owner; they cannot retain a recycled frame header.
Generation exhaustion fails before reuse. Root enumeration visits all active
frames with the exact PC root maps and retained promoted cells.

Growth occurs only at a safe boundary, before publishing a callee. Failure leaves
caller arguments, receiver state and logical stack unchanged. Return validates
and publishes before callee retirement; cancellation retires deepest first and
retains native cleanup authority. Segments remain stable until no logical frame
or exported result lease owns them. Physical helper scratch cannot cross a job
switch or reentry. Thread checks precede mutable state inspection.

Retire the old production call/frame ownership path after the replacement passes
all gates. Do not keep permanent shared_ptr adapters or a workload selector. A
standalone foreign ABI must have its own genuine admission contract.

## Required next evidence and implementation order

1. Acquire bounded ordinary-workload counts and allocation bytes by construction,
   registration, call issuance, activation creation, transfer and retirement.
   Verify responses and report instrumentation perturbation; exclude diagnostic
   throughput from scoring. Preserve the uninstrumented product baseline.
2. Compare those costs with the remaining literal/String/tagged helper families.
   Choose the next implementation from measured explanatory power; the stack
   proposal is not yet selected as the dominant bottleneck.
3. Define frame handles, result/closure escapes, root enumeration and failure
   atomicity together, then migrate the owning modules as one contract.
4. Validate recursion, direct/indirect calls, native/reference parity, wide/zero
   results, GC at nested frames, capture, spawn/await, callbacks, cancellation,
   failed growth, stale generation and exception cleanup.
5. Run ordinary source/artifact/Node equivalence and the unchanged multi-round
   benchmark. Report startup, CPU, throughput, p95 and memory independently.
   Reject weak or regressing interventions instead of adding corrective layers.

This is core backend/automation runtime work. Explicit job/frame ownership helps
agents understand and repair lifecycle faults, but adds handle and root-protocol
complexity. No Rust edits, source-language feature or platform feature is proposed.

## Split-phase probe preparation

A temporary six-phase probe now scopes frame storage construction, registration,
call issuance, synchronous activation creation, nested return commit and stack
pop. Injected-clock unit coverage passed and readonly C++ review approved it.
Frame storage excludes shared_ptr control-block conversion; registration includes
its own owner conversion. Return scopes cover nested synchronous returns only.
Attempted admissions count even when rejected. No allocation totals are inferred.

The diagnostic product build is running under an exact source snapshot. It must
pass ordinary outputs and before-effects rejection before a reversed-order
control/profile acquisition. Report perturbation, clock calibration and overlapping
scopes. Restore all three probe files byte-for-byte after terminal closeout;
do not retain this instrumentation as a production optimization.

Evidence: [source](../plan/evidence/managed-call-split-probe-source-1791597919082275000/probe.json),
[unit](../plan/evidence/managed-call-split-probe-unit-1791597958188333000/validation.json).

## Closed split-phase diagnosis

Two reversed five-second control/profile pairs passed qualification, complete
response replay and process retirement. Profile/control CPU ratios were
0.9852 and 1.0334: disturbance/noise spans approximately -1.48% to +3.34%.
Call counts are about 152.07 and returns 153.07 per timed valid response;
startup and qualification are included in counters.

| Phase | Sample mean inclusive ns, pair 1 / pair 2 |
| --- | --- |
| Frame storage | 164.70 / 169.65 |
| Registration | 123.55 / 128.61 |
| Call issuance | 166.59 / 169.35 |
| Activation creation | 124.59 / 130.84 |
| Return commit | 142.74 / 146.26 |
| Stack pop | 169.20 / 176.58 |

Clock-read calibration is 83 ns in both pairs, a large fraction of these intervals.
Parent Call and Return scopes overlap these children. Raw multiplication or clock
subtraction is not an exclusive CPU attribution. The costs are distributed; no
single allocation site is established as the dominant cause, and a job-stack
speedup cannot yet be predicted. All three temporary source files were restored
byte-for-byte after terminal acquisition. No production optimization remains.

[Derived owner intervals](../plan/evidence/managed-call-split-diagnostic-1791598152009812000/owner-phase-attribution.json),
[replayed acquisition](../plan/evidence/managed-call-split-diagnostic-1791598152009812000/validation.json),
[restoration](../plan/evidence/managed-call-split-probe-source-1791597919082275000/probe.json).

Next obtain allocation-event counts and requested bytes rather than another
sub-100-ns phase subtraction. `xcrun xctrace list templates` confirms an Allocations
template is installed. This is tool availability only: launch permission, actual
capture, workload correctness, overhead and exported event coverage remain
unverified. Keep diagnostic and product performance acceptance separate.

## Allocation capture tool boundary

[Tool capability acquisition](../plan/evidence/allocation-tool-probe-1791598523439525000/probe.json)
failed to attach to an owned allocation fixture. DevToolsSecurity reports disabled
developer mode. A separate ad-hoc-signed fixture with get-task-allow then failed
recorder launch with permission denied. These observations do not uniquely prove
which authorization/signing gate failed. No allocation counts were acquired.
Failed trace bundles and logs are retained; generated fixtures were retired.
System authorization settings and VJ product signing were not changed.

Do not repeat this tool path or block the language goal on it. Next use an
in-process temporary allocation probe under the ordinary product path. Its
coverage is C++ allocation requests and requested bytes, not all native malloc,
resident memory, retained heap size or exclusive CPU.

### In-process probe requirements

- Establish a lexical, thread-local diagnostic accounting owner at admitted
  runtime phases. Record allocation counts/bytes in bounded counters without
  allocating, formatting logs, collecting, invoking source code or acquiring locks
  inside the allocator callback.
- Preserve ordinary allocation failure/new-handler, zero-size and alignment
  semantics. Report uninstrumented allocator families explicitly. Do not silently
  count a malloc implementation call and its C++ wrapper twice.
- Distinguish innermost exclusive event attribution from inclusive parent scope
  counts. Failed attempts, successful allocations, releases and requested bytes
  are separate quantities; requested bytes are not live-memory measurements.
- Disable capture outside explicit diagnostic execution. Do not retain diagnostic
  replacement allocation code in the scored production generation.
- Validate nesting, independent owners, foreign threads, exceptions, failed
  allocation, counter overflow and source/output equivalence. Then run bounded
  reversed control/profile pairs with independent response replay.
- Pin the actual product, allocator probe, workload and collector before capture.
  Retain complete commands and failures, restore all temporary source bytes and
  release only terminal experiment-owned generated products.

The probe is an engineering diagnostic, not a new source-language feature or a
production allocator selection. Its results must choose or reject the next
ownership redesign rather than become another permanent execution layer.

## Allocation ledger correctness prerequisite

A temporary fixed-capacity TLS ledger now records supplied successful allocation
requests/bytes, failed attempts/bytes, and release events separately. Exclusive
attribution uses the innermost active owner; inclusive attribution visits only
that owner's ancestors and deduplicates repeated phase labels. Foreign owner
events do not leak into another session's totals. Callbacks perform no allocation
or I/O. Releases are events during a scope, not proof of original allocation
ownership or freed byte quantities.

Normal and ASan/UBSan checks pass for inactive scopes, independent threads,
exception restoration, repeated labels, A-B-A ownership, zero requested bytes,
null release, foreign-thread rejection and overflow. The C++ review approved the
ledger and requested the added nesting cases, which passed.
[Retained checks](../plan/evidence/allocation-ledger-nesting-regression-1791599256115408000/validation.json).

Real allocator hooks, failure/new-handler integration, product equivalence and
workload event acquisition remain pending. No actual VJ allocation count, CPU
share or performance gain is established. The temporary header/test are not a
production allocator or source-language API; remove them after diagnostic closeout.

## Actual C++ allocator hook qualification

The temporary ordinary unaligned replacement `operator new`/`new[]` and
ordinary/array/sized delete hooks passed explicit real allocation calls, zero-byte
requests, throwing new-handler failure, and failure with no new-handler. A build
without hooks failed the expected accounting assertion; normal and ASan/UBSan
hooked builds passed. Leak detection was disabled on this macOS acquisition.
The reviewed source hashes were rechecked before qualifying integration.
[Qualification receipt](../plan/evidence/allocation-hook-validation-1791599508588213000/integration-qualification.json).

This supersedes only the pending hook-correctness prerequisite above. Aligned,
placement, native malloc and platform nothrow forwarding remain outside verified
coverage. No VJ workload allocation total or allocator CPU fraction is measured.

### Temporary integration boundary

Use one out-of-line hook definition in the product runner translation unit, with
exact pre-edit source custody. The session owns the ledger on its immutable owner
thread. Cover admitted drive execution with an outer Other scope and nested frame
storage, registration, call issue, activation, return commit and pop scopes.
Include conversion to shared ownership inside the frame-storage scope so its
control-block request is not omitted. Attribute each event exclusively to one
innermost phase and retain deduplicated inclusive counts separately. Native worker
threads and allocations outside these explicit scopes are excluded.

Open an experiment-owned regular output file before effects, with close-on-exec
and nonblocking open flags followed by regular-file verification. Emit bounded
ledger counters only after active scopes retire; callback code must never format,
allocate or write output. Output failure invalidates diagnostic acquisition.
Report shutdown events separately from request-normalized execution totals.
A paired same-binary control run disables ledger scopes but still uses the hook;
therefore it measures ledger perturbation only, not all hook overhead. Neither
lane is a scored product performance result.

Before capture, verify ordinary source/artifact response equivalence, owner and
unwind behavior, and output failure handling. Capture reversed bounded pairs and
replay every response independently. Restore all edited production bytes and
remove temporary diagnostic sources after terminal acquisition. Counts determine
where ownership costs occur; selecting a stack redesign additionally requires
real workload CPU improvement and preserved lifecycle semantics.

## Ordinary-product allocation acquisition

[Two reversed control/profile pairs](../plan/evidence/allocation-runtime-diagnostic-1791600101450796000/allocation-attribution.json)
completed with independent response replay and graceful process retirement. Each
lane used the same diagnostic binary, ordinary source execution, five-second load
and concurrency 16. Fifteen source/build/artifact commands preserved application
output equivalence; uncalled-body rejection preceded effects.

The profiled owner scopes recorded 39,623,303 and 40,516,688 successful ordinary
unaligned C++ allocation requests. Frame storage, registration, call issue and
activation creation account for 58.36% of covered requests and 85.77–85.78% of
covered requested bytes. Return commit recorded no allocations; nested call pop
recorded 23,123,513 and 23,644,873 release events. Release events are not freed byte
quantities or proof of allocation ownership.

Whole-session totals divided by load-valid response counts are about 1,824
requests and 292 KB of requested bytes. They include startup/qualification work
and are not isolated steady-state per-request measurements. Native malloc,
aligned allocation, verified nothrow forwarding, worker threads, outside-scope
work and shutdown are outside coverage. The outer drive scope and explicit frame
factory scopes have slightly different coverage; use exclusive sums for totals.

Profile/control CPU ratios are 1.0310 and 1.0322. Both lanes use replacement hooks,
so this measures ledger perturbation only. Neither is a scored product result.
Counts establish that call construction dominates covered allocation traffic,
not its CPU fraction or the entire Node gap. This supports testing a job-owned
stack intervention; an unchanged-workload CPU gain is still required to establish
causality and acceptance.

Production source bytes were restored exactly, temporary diagnostic sources
archived and removed, and terminal experiment-owned generated products retired.
Raw response logs, commands, hashes, counters and source custody remain retained.
