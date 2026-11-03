# Linux ARM64 producer SHA-256 candidate

Status: design under validation; no performance or release acceptance is implied.

The ordinary Blog source startup profile for Linux ARM64 producer
`30c49660388c3492ab806e50cef19cdc9160e8e37a2611d4ee999b51f17adcbf`
shows a 16.6 ms producer-identity stage across four instrumented starts. A
separate diagnostic observed 7,798,864 bytes and 123 reads of the executable,
with 1.85 ms mean process-wide `pread` wall time. Those reads are not scoped
exclusively to the identity phase and the remainder is not a measurement of
hash CPU time. See `docs/plan/evidence/aarch64-linux-producer-io-attribution-20261102-local/`.

The current ELF identity hashes the domain, full ELF header, complete program
header table, and each `PT_LOAD` file range in table order with SHA-256. Compare
(1) retaining libsodium unchanged, (2) the already vendored Mbed TLS SHA-256
with its runtime ARMv8 crypto-extension detection and software fallback, and
(3) OpenSSL EVP, which adds a new product dependency. Only option 2 is a
candidate; its effect on the real startup path is unmeasured. Mbed TLS's
configuration documents the runtime detection and fallback in
`src/vendor/mbedtls/include/mbedtls/mbedtls_config.h`; OpenSSL's provider-based
EVP digest contract is documented at https://docs.openssl.org/3.4/man3/EVP_DigestInit/.

Invariants and boundaries:

- Input bytes, ordering, SHA-256 digest, artifact encoding, producer identity,
  ELF validation, error handling and full-file fallback remain identical.
- The candidate affects only Linux AArch64 checked-host builds; x86 and other
  targets retain their separately built implementation and caches.
- Hardware instructions are executed only after runtime feature detection;
  unsupported hosts use the software SHA-256 path. No mutable process-wide
  digest state is shared between independent identity operations. The vendored
  detector caches its first result in non-atomic C statics; a thread-safe C++
  one-time compression must complete before any producer digest enters it.
  The selected checked host must not expose another caller that bypasses that
  initialization boundary.
- Digest failure is reported rather than publishing a partial identity.
  Malformed ELF and read failures retain the existing checked fallback.
- Source, program and AOT must reject altered producer identities and retain
  prior artifacts when bytes and identity remain unchanged. Concurrent runs
  must not mix digest state; cancellation, GC, host effects and runtime tier
  ownership do not move.
- First validate known digest vectors and identical incremental input streams,
  including ELF load images and malformed-file fallback. Then run the current
  targeted ARM64 build and package/invalidation/representative correctness
  checks. Only after correctness can matched ordinary startup acquisitions
  compare the unchanged and candidate producers; neither instrumented startup
  nor warm filesystem state is source-cold acceptance.
- If the implementation changes bytes or platform support, reject it. If
  representative measurements do not show improvement, do not claim a benefit.
  Preserve current evidence and isolate candidate toolchain, caches and outputs.

This is an internal compiler/runtime implementation choice. Its benefit is
faster backend and automation startup if verified; it adds one small digest
implementation to the checked host and must remain transparent to agents and
VJ programs. No new language or standard-library API is introduced.
