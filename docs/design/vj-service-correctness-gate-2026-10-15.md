# Real service correctness acquisition

Status: the acquisition below is a historical scoped checkpoint. The stronger
current cancellation gate fails; see [the cancellation boundary](vj-http-blocked-effect-cancellation-2026-10-15.md). This gate does not authorize
Node.js comparisons or establish quantitative acceptance.

The maintained product suite proves compiler/runtime boundaries but is insufficient
for complete application acceptance. This acquisition uses the actual Express-shaped
typed HTTP consumer and the complete VJ Blog migration, API and worker entrypoints,
through ordinary `vj run`. Source, checked-program and optional AOT acquisitions
retain distinct directories, process traces, artifacts and fresh databases.

## Contract and evidence

Each response remains unvalidated until its status, unique required headers, UTF-8
body, JSON structure or exact text and relevant persisted effects pass. A status-only
readiness probe is insufficient. Invalid JSON constants, duplicate object keys,
missing/duplicate content types and failed side effects must fail closed. Requests,
responses, command/environment identities and process exits are retained before
reporting acceptance. No execution selector, prepared runtime, reduced API or
cache-only result is permitted. Trace events distinguish source admission from
authenticated artifact loading; they do not substitute for response validation.

Blog coverage includes readiness/schema state, seeded public reads and visibility,
malformed/error responses, authentication and forged tokens, post mutation and
stored HTML, taxonomy/page/settings mutations, refresh rotation/replay/logout,
worker due/future publication, continued API service, and graceful shutdown with
reopened database integrity checks. The existing Blog heading-ID and trailing-
newline normalization is the HTML contract, not raw CommonMark output. Remaining
uncertain cases must stay explicitly unverified, including request cancellation
under blocked effects and complete five-tier workload coverage.

The Express-shaped application's existing valid-JSON echo semantics are recorded
as input evidence. The initial ordinary listener reproduced missing Content-Type on successful JSON
responses. The application now explicitly emits JSON UTF-8 headers; the initial
failing acquisition and final passing responses are retained. Wider VJ/Node input, body-limit and header equivalence is a
separate prerequisite before any performance comparison; do not silently drop
missing/non-string names or primitive/malformed input cases from that audit.

## Ownership and failure

The acquisition owns each subprocess group, port selection, isolated runtime root
and evidence directory. Every failure preserves output and terminates/reaps owned
processes. Forced termination fails lifecycle acceptance. It never removes the only
copy of reports or writes the developer's application database. Artifact production
and consumption use the same authenticated binary and installed package generation.
Test configuration uses documented application settings and test-issued credentials.

The harness belongs in product checks: it benefits backend and automation repair by
turning real request, database and lifecycle failures into reproducible evidence.
It adds no language feature or runtime owner. Complexity is bounded process/HTTP
orchestration plus explicit application oracles. Unit tests target false-positive
acceptance paths; real listener checks remain independently required. All startup,
latency, throughput, CPU, memory and Node.js ratios remain unknown here.

## Current acquisition (2026-10-15)

`docs/plan/evidence/real-product-correctness-20261015T025740Z/gate-final-v3/`
contains the final acquisition. Each of source, checked-program and AOT passed
8 Express-shaped and 69 Blog validated responses. All 20 owned process exits were
clean, including artifact producers and concurrent API/worker shutdown. AOT requires
native-image decoding, runtime AOT execution and native optimized publication;
authenticated artifact lanes must not re-enter source parsing/lowering.

The harness opts out of automatic environment files with the product `--no-env`
flag and inherits only an explicit system environment whitelist. Test application
settings are recorded with each command. It archives and verifies 3,816 input
identities, including the binary, source superset, package manifests and both
installed standard-library trees. All eight generated program/AOT artifacts are
hashed. Final input and artifact stability checks passed. These hashes identify
this acquisition, not a future rebuilt producer.

Acceptance uses type-preserving JSON equality, strict JSON decoding and unique
required headers. Login and rotation require actual active persisted token rows;
rotated access is exercised through session verification. Replay revokes a known,
nonempty family. Logout uses an independent active family and verifies its stored
revocation. Upload response ID, storage path, MIME and size must match the persisted
PNG and exact on-disk bytes before counting; deletion verifies that actual row and
file disappear. Database probes close connections explicitly. Seven false-positive
oracle unit tests passed; this is not a claim of full harness branch coverage.

Earlier acquisitions preserve a missing-header failure, corrected HTML/error-code
oracle assumptions and an invalid AOT command (`--emit aot`). The maintained AOT
contract is `build --emit program --aot`. These failures are historical evidence,
not runtime AOT defects or final acceptance. Scoped Python review found no remaining
blockers after authentication, media, identity and process-race fixes.

This does not establish blocked-effect request cancellation, complete input/error
and Node workload equivalence, full five-tier service coverage/invalidation, or
quantitative acceptance. All metrics and ratios remain unknown. The full
replacement gate remains false and Node.js comparisons remain prohibited.
