# C++ compiled continuation action contract

Date: 2026-10-03

Status: the first action protocol is implemented and component-tested. Complete invocation/service ownership, full application AOT and current-generation performance qualification remain incomplete.

## Problem and scope

The earlier compiled continuation returned a generic success value and an instruction cursor. The common runtime recovered the operation from that cursor. This left the compiler/runtime boundary implicit and did not prove complete native coverage. The action protocol makes that handoff explicit; it does not establish that this boundary is the largest remaining startup or request cost.

The historical semantic-checking and generic-IR timings do not describe the current direct checked-CFG source generation. They must not be used to attribute current costs or predict this change's benefit.

## Implemented contract

- A compiled entry synchronously borrows the canonical activation. No second frame owner is introduced.
- Successful exits return one of ten bounded actions: direct invocation, indirect invocation, shared-local load/store, global load/store, closure creation, resume-value decoding, return or suspension.
- Native codegen ABI version 3 requires this protocol. Values zero and one are not successful actions; old cursor-only providers are rejected without an adapter.
- The facade rejects a null entry, an invalid action, oversized block/predecessor words and a returned cursor that still claims block entry is pending.
- After the compiled borrow ends, the runtime checks the action against the exact checked instruction or return/suspend terminator. A mismatch fails before the requested operation runs.
- Existing call validation, value ownership, argument conversion, Task lifecycle, liveness spills and failure handling remain under the common runtime owner. Named actions currently authenticate that handoff; they do not replace every operation handler with a dedicated native service.
- Generated unshared locals and supported arithmetic/control flow remain native. Deferred operations must have an explicit action case. The compiler rejects an unhandled opcode instead of emitting a generic cursor fallback.

## Correctness evidence

Native Debug passed 60/60; typed-slot Debug passed 58/58. Both builds and test runs exited zero with assertions active. The public scheduler fixture is now registered for every other C++ policy as well; the six existing HTTP Task/lifecycle checks are enabled for every UNIX policy. Registration is not execution evidence for the remaining three policies.

Emission fixtures exercise all ten actions, continuation resume, rejection of the old return value, malformed cursor words and null entries. Some fixtures intentionally isolate emission and are not complete admitted programs. Existing shared scheduler and HTTP lifecycle checks provide separate runtime evidence. None of these proves that full application async work reaches every generated entry.

Exactly eight C++ files differ from the predecessor's 7,389 source identities. Rust/Cargo and workloads are unchanged. C++ review approved the protocol and acceptance wiring. [Retained logs, flags, source hashes and candidate snapshots](../plan/evidence/cpp-continuation-action-owner-2026-10-03/README.md) (unavailable).

## Remaining work and acceptance

1. Implement immutable checked invocation/site descriptors and dedicated action ownership, preserving one activation/root owner and explicit failure publication. Remove replaced dispatch only after parity.
2. Qualify indirect/recursive calls, closures/shared cells, nested async work, phi resume, host collection, failure/retry, cancellation and teardown through generated entries.
3. Emit and load application object/resume entries before effects for full AOT. Runtime compilation after 64 entries remains unchanged and does not meet that requirement.
4. Rebuild and qualify all five products, frontend and ordinary-source gates. Separate executed native coverage from policy names.
5. Compare ordinary cold source and valid-artifact startup separately, including checking, compilation, loading and first-route demand. Run equivalent read/write workloads and disclose CPU, throughput, p95 and memory with paired variation.

No new performance result is claimed. Previous benchmarks belong to the frozen spawn root-source generation. Full application AOT, compatible hot artifacts, default-product parity and broader application/platform acceptance remain open.
