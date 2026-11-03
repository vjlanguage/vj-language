# VJ UUID Entropy Cache Design

## Scope

This change optimizes the active C++ component host implementation of
`std.crypto.uuid()`. It does not change the VJ API, UUID format, package
identity, checked host-effect admission, or response policy.

The VJ Blog public-read benchmark omits both request-id headers. Its ordinary
policy path therefore generates one UUID for each request. The active host
handler currently asks libsodium for 16 random bytes on every call. The
retained ARM64 diagnostic profile measured 69.7 ms in native-host operations
over 6,145 requests; that aggregate is not UUID-exclusive, so the performance
effect of this change must be measured rather than inferred from it.

Node.js documents a per-process entropy cache sufficient for 128 UUIDs by
default: <https://nodejs.org/api/crypto.html#cryptorandomuuidoptions>.
VJ adopts the same batch size while using thread-local state to avoid shared
locks in the host call path.

## Ownership and lifetime

- The active owner is `ComponentHostExecutor`'s `CryptoUuid` handler.
- A cache belongs to one native thread and contains exactly 128 UUID-sized
  entropy blocks (2,048 bytes). It contains no VJ values, roots, handles, or
  package state.
- A thread refills its cache from libsodium when exhausted. Consumed bytes are
  erased immediately after copying each 16-byte block out.
- Every call checks the process ID. If it changed, as after `fork`, the
  inherited remainder is discarded and replaced from libsodium before use.
- Thread exit releases the cache with the thread-local object. No cache crosses
  process restarts, package generations, or host-runtime invalidation.

## Invariants

1. Every successful call consumes one fresh, non-overlapping 16-byte block
   returned by libsodium. No UUID is derived by incrementing or reusing prior
   output.
2. The handler continues to set RFC 4122 version 4 and variant bits and returns
   the same lowercase, hyphenated 36-character representation.
3. `sodium_init`, checked signature admission, host-effect failure handling,
   heap allocation, and result publication remain in their existing order.
4. The entropy cache is thread-local; no lock, shared mutable buffer, or
   cross-runtime value ownership is introduced.
5. A PID change invalidates all inherited buffered entropy before a child
   process can consume it.
6. VJ-level cancellation is observed at the same checked host-effect boundary;
   this synchronous call does not add an uninterruptible loop.

## Failure and fallback behavior

- Invalid admitted signature remains a checked host failure before entropy is
  consumed.
- `sodium_init` failure keeps the existing error path.
- Heap allocation or result publication failure keeps the existing checked
  failure path. Any already-consumed entropy is discarded, as in the current
  implementation.
- There is no weaker random-source fallback. Cache refill uses the same
  libsodium `randombytes_buf` source as the current per-call implementation.
- No JIT, trace, AOT, or scheduler boundary changes. All tiers continue to call
  the same admitted host effect and use the same checked fallback behavior.

## Acceptance

- Unit checks cover UUID format/version/variant, uniqueness across multiple
  128-item refills, concurrent thread-local use, and fork invalidation on
  POSIX targets.
- Express-shaped HTTP and VJ Blog source/program/AOT correctness must remain
  valid on the exact rebuilt ARM64 producer.
- A no-instrumentation, interleaved control/candidate VJ-only acquisition uses
  the pinned public-read fixture, ports, concurrency, warmup, response
  validation, database checks, and shutdown contract from T180.
- Report application-ready time and p50/p95/p99 independently with sample
  variation and 95% intervals. Throughput, CPU, memory, and Node ratios remain
  unknown unless measured in separate admissible cohorts.
- This local ARM64 result cannot qualify the x86 GA1 producer. Do not compare
  with Node until the complete replacement correctness gate for the measured
  producer is verified.
