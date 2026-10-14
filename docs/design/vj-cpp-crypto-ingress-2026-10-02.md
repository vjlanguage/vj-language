# C++ Authentication Crypto Host

Status: implemented and component-qualified on macOS ARM64; complete application
and performance acceptance remain pending.

## Purpose and placement

Ordinary VJBlog login reaches the C++ host boundary but bcrypt verification is
missing. A write benchmark cannot establish language performance until normal
login, authorization, mutation, persistence, and shutdown all work. These are
standard-library host services, not compiler instructions or benchmark helpers.
Rust sources and the checked frontend remain untouched.

## Mature implementation references

[Node crypto](https://nodejs.org/api/crypto.html) separates expensive asynchronous
crypto work from the event-loop owner. [Openwall crypt_blowfish](https://www.openwall.com/crypt/)
provides the bundled bcrypt algorithm. [bcrypt.js](https://github.com/dcodeIO/bcrypt.js/blob/main/index.js)
is the equivalent application's provider; its UTF-8 byte handling and 72-byte
bcrypt limit require explicit comparison. VJ reuses its native worker admission
mechanism and libsodium primitives; it does not implement cryptographic algorithms.

## Ownership and lifecycle

A bcrypt service owns checked boolean completion identity, an owner-only map of
source Tasks, and a lazily created bounded worker queue (two workers, 256 total
queued, active, or undrained jobs). It creates no worker threads before the first
bcrypt invocation. Workers own fixed-size, detached password and hash buffers;
they never access values, the scheduler, or source Tasks. Password buffers are
wiped on moves and destruction. Owner callbacks settle each Task and retire its
loop work exactly once. Failed publication records a terminal service failure and
attempts Task rejection. Destruction marks queued work cancelled, joins workers,
rejects remaining Tasks, and unregisters its callback before scheduler destruction.
Active native calls are not interruptible; shutdown waits for at most the active
calls, rather than evaluating the queued backlog.

## Domain contract and resource bounds

The provider accepts C strings. Passwords containing NUL are explicitly rejected
before admission; silently authenticating a truncated prefix is forbidden. The
first 72 UTF-8 bytes of NUL-free passwords are detached, matching bcrypt's byte
limit. No normalization is performed. This is a documented domain restriction,
not a claim of complete bcrypt.js string equivalence.

Hashes must contain exactly 60 ASCII bcrypt characters and use 2a, 2b, or 2y.
Malformed hashes produce false. Costs 4 through 16 are admitted; larger valid costs
are explicitly rejected as a host resource limit, never misreported as a password
mismatch. The ceiling bounds active shutdown work, but is not a wall-clock deadline.
Hash comparison uses libsodium's constant-time comparator. Provider failure rejects
the Task; a valid password mismatch settles false.

SHA-256 consumes length-aware source string bytes, including NUL, and returns
64 lowercase hex characters. Random tokens use libsodium random bytes and URL-safe
base64 without padding. Requested entropy is 0 through 1 MiB; negative or larger
requests fail explicitly. Output is published only after allocation succeeds.
Base64url encoding is unpadded. Decoding accepts canonical URL-safe unpadded
text only and returns absence for malformed encoding or invalid decoded UTF-8.
Embedded decoded NUL is preserved. This deliberately strict host contract does
not establish equivalence to Node Buffer permissive decoding on malformed inputs.
These inexpensive primitives remain synchronous. Their temporary entropy buffer
is wiped before release.

## Acceptance

Known SHA vectors, binary strings, token lengths/alphabet, bcrypt vectors and
variants, UTF-8/72-byte boundaries, explicit NUL and cost rejection, admission
capacity, publication failure, scheduler cancellation, and destruction must pass.
The C++ review must inspect detached ownership and shutdown races. Fresh ordinary
products must then pass normal application login and category writes, exact
responses, independent persisted state, and graceful termination. Performance is
unknown until equivalent application measurements on the resulting frozen source
and products are complete. Correctness work alone does not establish a speedup.

## Executed qualification

The retained stage is `zig-out/performance/cpp-crypto-ingress-2026-10-02`.
Its final bundle freezes 7,326 inputs, 15 product binaries, and 100 standard-library
resources. The delta from the JSON stage changes three existing production/build
files and adds four implementation/test files; no Rust or Cargo input changes.

- Five fresh ReleaseFast products retain the five existing execution flags.
- Eight components execute in each C++ configuration: 40/40 pass.
- Fifteen ordinary source contracts execute in each product: 75/75 pass.
- Native full CMake/CTest: 40/40 pass.
- Native ASan/UBSan: crypto ingress, JSON ingress, immutable aggregates and value
  store all pass. Both C and C++ compiler flags include sanitizers, so the bundled
  bcrypt C provider is instrumented. Generated machine code is not instrumented.
- Independent bcrypt.js 3.0.3 vectors, using Node 24.14.1, match password, Unicode,
  72-byte truncation and truncation inside a multibyte UTF-8 character. These are
  correctness vectors, not application performance measurements.
- Owner tests cover full admission, mismatch/malformed hashes, signature resource
  rejection, duplicate settlement, scheduler cancellation, admitted-job destruction,
  and a cancelled queued backlog that must skip cost-31 work. Cancellation already
  visible before worker entry is proven; arbitrary live cancellation race coverage
  and allocator fault injection remain open.
- Read-only C++ review approves the detached ownership, exceptional admission cleanup,
  base64url boundaries and lifecycle. clang-tidy/cppcheck were not run.

The first products built before the base64url source audit are preserved under
`pre-base64` with their own identities. They are not the final qualified products.
No measurements from one bundle are attributed to the other.

## Application result and owning next boundary

All five normal source application probes execute the unmodified `category-edit`
contract with source cache disabled. They pass the former bcrypt boundary, then
fail at `DbExecute` (host ordinal 51), with natural exit code 1 and no signal or
forced termination. Each report contains zero qualified results and no paired
performance summary. This proves the missing crypto host is no longer the immediate
login blocker; it does not prove complete login, JWT authorization, or writes.

The source audit confirms the root is the database Task service's incomplete
operation/typed-completion boundary: it admits only open, query and close, although
its native SQLite worker already supports execute. Login persists a refresh token
with execute; category editing also needs nullable affected-row completion. Other
application routes require pinned transaction leases and commit/rollback. Bypassing
these operations would reduce the workload and invalidate comparison.

The next component must define one checked database host binding, detached statement
admission, affected-row and nullable completion identities, transaction lease ownership,
terminal commit/rollback, error mapping, and close/cancellation retirement. It must
verify atomicity and isolation before persistent application edits qualify. Adding
only an ordinal-51 handler would leave the same incomplete owner behind.

No startup, throughput, latency, CPU/response or memory gain is claimed for this
revision. Earlier read-only performance results remain evidence for their frozen
products only. Startup exclusive checking attribution remains a separate open
work item after application correctness permits trustworthy comparisons.

## Reproduction and evidence

Run sequentially from the repository root:

```sh
python3 zig-out/performance/cpp-crypto-ingress-2026-10-02/build_five.py
python3 zig-out/performance/cpp-crypto-ingress-2026-10-02/qualify_sources.py
python3 zig-out/performance/cpp-crypto-ingress-2026-10-02/component_five.py
python3 zig-out/performance/cpp-crypto-ingress-2026-10-02/native_checks.py full
python3 zig-out/performance/cpp-crypto-ingress-2026-10-02/native_checks.py asan
python3 zig-out/performance/cpp-crypto-ingress-2026-10-02/probe_five.py
```

`probe_five.py` confirms the expected application failure; it is not a passing
application benchmark gate. After implementing database operations, replace that
expectation with the normal successful response/persistence/shutdown contract and
freeze fresh source and products.

Small records, command logs, source delta snapshots and reproduction tools are
archived under `docs/plan/evidence/cpp-crypto-ingress-2026-10-02`. Its SHA manifest
protects that archive. Large product binaries remain in the retained stage.
