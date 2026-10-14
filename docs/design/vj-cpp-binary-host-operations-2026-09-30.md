# C++ binary host operations

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope and current evidence

`bytes_runtime.hpp` implements all seven operations imported by `std.bytes` at the C++ ValueStore tagged host boundary. A–E were freshly rebuilt and passed eight CTest cases each. The value-store case covers all 256 byte values, embedded NUL, valid and invalid UTF-8 String encoding, empty inputs, range failures, exact prefix/search behavior, repeated prefixes, foreign owners, stale handles, and a short exhaustive search oracle. See raw evidence (unavailable retained target: `../plan/evidence/cpp-binary-host-operations-2026-09-30.json`).

This component is not yet registered in the ordinary source host registry. It does not establish source-level `std.bytes`, asynchronous binary transport, HTTP service completion, or performance. Every complete-application A–E metric remains Unknown. No Rust code is part of this change.

## Contract and ownership

The owner validates the exact heap kind, arena, slot, and generation before a borrowed view is read. Views do not escape the synchronous call. FromString copies a valid UTF-8 String's bytes exactly, including embedded NUL. It rejects invalid UTF-8 rather than publishing an invalid String conversion. Slice copies the half-open range into a new immutable owner; it rejects negative, reversed, or out-of-bounds ranges. It does not retain a borrowed source pointer or a large parent allocation.

Length returns an Int within the signed language range. ByteAt returns canonical Int for a byte in 0..255 and canonical Null outside the sequence. Int(0) and Null have distinct tags and are never represented by a shared sentinel. Arguments with malformed integer metadata fail. Wrong arity, unknown operations, wrong kinds, stale handles, foreign owners, invalid ranges, non-ASCII search needles, and allocation failures return failure without modifying the caller's result.

Exact prefix and substring matching operate on raw bytes; payloads need not be UTF-8. Empty prefixes and needles match, including empty inputs. ASCII-insensitive search accepts an ASCII String needle, folds only A..Z, and leaves every other payload byte unchanged. The ASCII-only needle rule is explicit; it is not locale-sensitive Unicode casing.

## Mechanism comparison and algorithm

[Rust slice `get`](https://doc.rust-lang.org/std/primitive.slice.html#method.get) returns an optional reference for checked access. Its separation of absence from the element informs ByteAt's tagged result; VJ does not copy Rust's representation or borrow lifetime into a host ABI. [Rust ASCII equality](https://doc.rust-lang.org/std/primitive.slice.html#method.eq_ignore_ascii_case) treats ASCII case separately from Unicode. VJ applies that separation to raw payload matching and additionally requires the text needle to be ASCII.

[Node Buffer slicing](https://nodejs.org/api/buffer.html#bufslice-start-end) exposes shared-memory views. VJ's existing source API promises a copy and its immutable owner model retains that behavior. A shared view would require an explicit parent/lifetime design and evidence that retention and copying costs justify changing the public contract.

Substring search uses KMP: build one prefix-fallback table in O(m) time and O(m) memory, then scan the n-byte input in O(n) time. Exact and ASCII-insensitive modes share the same algorithm, including folded prefix comparisons. This prevents repeated-prefix inputs from producing a quadratic scan. It is an algorithmic bound, not measured application speedup. The exhaustive short binary oracle checks correctness against STL search; the repeated-prefix case exercises fallback. Future alternatives must preserve the contract and be evaluated using representative HTTP payloads.

## Remaining source integration gate

The scalar CFG currently represents nullable heap references, but cannot encode every optional Int by mapping zero to Null: zero is a valid byte, and every signed Int payload must remain representable. Registering ByteAt requires a general optional primitive representation with checked inner identity, storage, calls, returns, phi nodes, null checks, unwrapping, suspension spill/reload, and A–E backend parity. The tagged host result is ready for that contract; no ByteAt-specific representation is introduced.

After that gate, register the complete intrinsic module using exact compiler-owned signatures and connect the production dispatcher. Verify unchanged public `std.bytes` source through ordinary `vj run`, binary aggregate transport, asynchronous results, and errors before claiming integration. Then proceed to HTTP services and equivalent full-application measurements.
