# Linux ARM64 checked artifact SHA-256 candidate

Status: restored as a provisional candidate, not a full-gate or release
acceptance. It was initially rejected after a source-workload p99 signal; that
finding remains recorded in [the original result](../plan/evidence/aarch64-linux-artifact-sha-candidate-20261102-local/summary.json) (unavailable).
Subsequent checked-artifact Blog HTTP measurements showed a 21.9% first-valid
response improvement in four matched blocks, while an independent eight-block
source p99 confirmation was inconclusive. Scoped lifecycle, invalidation,
digest, artifact admission, component and GC-stress checks passed. The earlier
p99 signal, full replacement gate, Node comparison, native Linux hardware and
source-cold acceptance remain unresolved.

## Evidence and design

Eight instrumented ordinary Blog source starts on Linux ARM64 measured the artifact file SHA-256 portion at 1.848 ms mean and the independent admitted-file fingerprint at 0.946 ms. Timings are diagnostic and include added clock reads; see [the acquisition](../plan/evidence/aarch64-linux-artifact-digest-split-20261102-local/summary.json) (unavailable). The existing producer-image identity owner already uses the vendored Mbed TLS SHA-256 implementation with runtime ARM feature detection and software fallback. The artifact reader still uses libsodium for the same SHA-256 algorithm.

Reuse the existing `ProducerImageSha256` streaming owner for artifact content on builds with `VJ_PRODUCER_FAST_SHA256`; retain the existing Apple and other-target implementations. Mbed TLS documents [runtime ARM crypto detection and C fallback](https://mbed-tls.readthedocs.io/projects/api/en/v4.2.0/api/file/crypto__config_8h/). This proposal changes no artifact wire format, digest bytes, authenticated ranges, fingerprint, or producer identity contract.

## Boundaries and checks

Hash exactly bytes `[0,56)` followed by `[88,end)` in the same order. Fingerprint the entire admitted file independently, retain its comparison, content digest comparison, complete-unit derivation and byte-for-byte execution layout comparison. No unchecked artifact or native path is introduced. The existing one-time initialization serializes Mbed TLS's feature probe. Unsupported ARM hardware follows the existing software SHA implementation. Hash initialization, update or finish failure must reject admission before decode, without publishing a partial program. File truncation, altered content, stale producer and malformed wire remain errors; source, checked artifact and AOT retain their current fallback and invalidation boundaries. Build caches and products remain target-isolated.

Before accepting, compare digests against libsodium for real artifact bytes and corrupted/truncated cases, validate forced software fallback and concurrent first use, run artifact and product component regressions plus source/program/AOT service GC stress, then compare equivalent ordinary source and artifact starts against the baseline. Record independently the phase delta and first valid response; no source-cold or Node claim without the corresponding gates. Reject the candidate if correctness fails or matched measurements do not establish a benefit.
