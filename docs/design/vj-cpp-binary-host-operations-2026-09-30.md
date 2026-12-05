# C++ binary host operations

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.

## Scope and current evidence

`src/semantic/bytes_builtin_contracts.hpp` defines the current ordinary `std.bytes` builtin signatures, registered by the semantic analyzer and declared for LLVM lowering. The runtime implementation is in `src/runtime/vj_native_bytes.cpp`; C++ ValueStore host operations are separately defined in `engine/cpp/include/vj/bytes_runtime.hpp`. The September 2026 CTest and A–E build claims below describe that earlier component snapshot only; their raw evidence is unavailable in this checkout. They do not qualify current source integration, async transport, HTTP completion, or performance.

## Contract and ownership

The owner validates the exact heap kind, arena, slot, and generation before a borrowed view is read. Views do not escape the synchronous call. FromString copies a valid UTF-8 String's bytes exactly, including embedded NUL. It rejects invalid UTF-8 rather than publishing an invalid String conversion. Slice copies the half-open range into a new immutable owner; it rejects negative, reversed, or out-of-bounds ranges. It does not retain a borrowed source pointer or a large parent allocation.

Length returns an Int within the signed language range. ByteAt returns canonical Int for a byte in 0..255 and canonical Null outside the sequence. Int(0) and Null have distinct tags and are never represented by a shared sentinel. Arguments with malformed integer metadata fail. Wrong arity, unknown operations, wrong kinds, stale handles, foreign owners, invalid ranges, non-ASCII search needles, and allocation failures return failure without modifying the caller's result.

Exact prefix and substring matching operate on raw bytes; payloads need not be UTF-8. Empty prefixes and needles match, including empty inputs. ASCII-insensitive search accepts an ASCII String needle, folds only A..Z, and leaves every other payload byte unchanged. The ASCII-only needle rule is explicit; it is not locale-sensitive Unicode casing.

## Mechanism comparison and algorithm

[Rust slice `get`](https://doc.rust-lang.org/std/primitive.slice.html#method.get) returns an optional reference for checked access. Its separation of absence from the element informs ByteAt's tagged result; VJ does not copy Rust's representation or borrow lifetime into a host ABI. [Rust ASCII equality](https://doc.rust-lang.org/std/primitive.slice.html#method.eq_ignore_ascii_case) treats ASCII case separately from Unicode. VJ applies that separation to raw payload matching and additionally requires the text needle to be ASCII.

[Node Buffer slicing](https://nodejs.org/api/buffer.html#bufslice-start-end) exposes shared-memory views. VJ's existing source API promises a copy and its immutable owner model retains that behavior. A shared view would require an explicit parent/lifetime design and evidence that retention and copying costs justify changing the public contract.

Substring search uses KMP: build one prefix-fallback table in O(m) time and O(m) memory, then scan the n-byte input in O(n) time. Exact and ASCII-insensitive modes share the same algorithm, including folded prefix comparisons. This prevents repeated-prefix inputs from producing a quadratic scan. It is an algorithmic bound, not measured application speedup. The exhaustive short binary oracle checks correctness against STL search; the repeated-prefix case exercises fallback. Future alternatives must preserve the contract and be evaluated using representative HTTP payloads.

## Current contract boundary

The public source API is defined by `stdlib/std/bytes.vj` and `src/semantic/bytes_builtin_contracts.hpp`. Runtime operations use registered byte objects, copy input for construction and slicing, return `-1` for invalid `get`, return `null` for invalid construction/slice ranges, and compare byte payloads in `equals`. `set` mutates the resolved byte object and validates index and byte range. These implementation facts do not imply cross-backend, async transport, HTTP workload, or performance qualification. The detailed September 2026 ValueStore contract remains applicable only to that scoped host component; its owner and generation guarantees must not be generalized to the ordinary native runtime.
