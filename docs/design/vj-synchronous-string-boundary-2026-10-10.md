# Synchronous String Result Ownership

Status: implemented and verified for fixed ordinary telemetry; overall language goal remains open.

## Evidence and root mechanism

The paired coalesced diagnostic consistently attributes approximately 52% of
function-window CPU to `decodeEvent` and 18% to `durationNumber`. Its first version
still times high-frequency generic Host boundaries and perturbs CPU by 38–39%.
Those observations identify candidates, not final uninstrumented CPU shares.
The corrected acquisition must verify the ranking with fewer clock reads.

Source inspection identifies a common mechanism in these real functions:
String primitives allocate a `ValueConstruction` and its storage, validate a
one-word result on write, and validate it again on frame commit. Even equality,
byte length and index lookup use this independent root/result transaction.
The String owner is explicitly noncollecting and never calls source code. The
registered input frame and final result frame already own the required lifetime.

## Alternatives and mature mechanisms

| Mechanism | Benefit | Cost / disposition |
| --- | --- | --- |
| Special-case equality/length | Removes some transactions | Reject: retains two result protocols inside the same synchronous owner |
| Return one checked String-operation word and publish once | Applies to all String primitives through one lifetime contract | Select: exact owner/type checks and no safepoint before frame publication |
| Replace all Host completion protocols at once | Could simplify more owners | Defer: database effects, Tasks and recursive JSON have distinct admission/rollback contracts; current evidence does not justify combining them |

[Lua's equality owner](https://www.lua.org/source/5.4/lvm.c.html) returns the
comparison result directly. [V8's String builtins](https://chromium.googlesource.com/v8/v8/+/refs/heads/main/src/builtins/builtins-string-gen.cc)
return Boolean constants or tagged integer results for comparisons. These
implementations distinguish a primitive result from constructing a separately
owned heap object. VJ uses its existing canonical word representation and does
not adopt either language's coercion, metamethod or encoding rules.

## Boundary, invariants and failure

String evaluation accepts the exact bound heap reference authority, admitted
operation identity, operands and canonical result type word. It validates the
result category against the compiler contract before work. A stack word receives
the complete successful result; failure leaves that word unchanged. New String
or array handles are synchronous borrows until publication. Heap allocation does
not collect; evaluation cannot reenter, suspend or invoke a callback. The Host
executor publishes through the registered frame before another collection point.

One private synchronous activation publication capability replaces the former
aggregate-only spelling and is available only to the aggregate and Host owners.
It requires a pending result boundary, validates/stages the frame value, advances
only after success, and clears authenticated native selection after indirect
completion. Managed calls, Tasks and effectful Hosts retain their own protocols.
No String operation keeps the old construction path or an alternate selector.

Nonallocating String operations must perform no C++ allocation in Host completion.
Allocating String operations retain necessary immutable backing allocations, not
temporary result/root transactions. Allocation, type, authority and UTF-8/range
failure cannot publish a destination or advance the cursor.

## Acceptance and expected effect

Retain Unicode scalar slicing, combining characters, case conversion, empty/NUL
strings, split/replace, signed integer limits, negative/out-of-range rejection,
direct/indirect call behavior, immediate GC and allocation-failure recovery.
Add exact cloned-authority and wrong-result-category rejection, unchanged failure
word assertions, and allocation-disabled completion for a scalar String Host.
Run normal and sanitizer owner regressions, ordinary source/artifact qualification
and independent replay of three paired real telemetry rounds. Business source,
dataset and response contract stay fixed. Measure startup and RSS as well as CPU,
throughput and p95; all unsupported or unknown metrics remain explicit.

Expected direction: lower CPU and allocation pressure by removing two temporary
result allocations and duplicate validation per String primitive. No numeric
overall speedup is inferred from profile percentages. A failed product comparison
must revise this attribution before selecting further implementation changes.

This core Host ownership change benefits backend/automation parsing and validation.
Agents can inspect one synchronous publication rule and verify it with allocation
and failure tests. It introduces no new language or standard-library feature.
Complexity cost is explicit result-type validation and a borrowed result word;
the old String construction/root/commit protocol is removed.

## Verified result and disposition

The corrected function-boundary diagnostic reads approximately 2.8 million clocks
per five-second run instead of timing every small instruction. Its same-binary
controls show 11.8–12.8% CPU perturbation. The post-String diagnostic shows 10.0–11.8%
perturbation and a stable approximately 50% decodeEvent share of function-window
CPU. These timings remain excluded from performance scoring.

Eight normal and eight ASan/UBSan regression targets pass, including all String
semantics, native call authentication, allocation-disabled scalar Host completion
and immediate collection. The ordinary source/build/artifact and pre-effect
semantic checks pass. The initial normal/sanitizer acquisitions fail at link time:
the strengthened String test instantiates the native Host owner, but its target
omitted the execution library. The owning target now declares that dependency;
those failed logs and source archives remain distinct from final acceptance.

Three independently replayed ordinary telemetry rounds show source CPU 0.458165 ms
per valid response (0.454009–0.460616), throughput 2,172.330 responses/s
(2,156.922–2,193.555), and p95 8.037 ms (7.785–8.086). The predecessor medians are
0.498036 ms, 1,998.309 responses/s, and 8.606 ms. The gain is real but modest;
temporary String results explain about 8% of predecessor CPU, not the complete
16.10× Node gap. Continue with a comparison of the common execution/frame model,
not a claim that this boundary completes the language performance goal.
