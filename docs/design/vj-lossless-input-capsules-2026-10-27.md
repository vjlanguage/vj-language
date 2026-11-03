# Lossless correctness-input capsules

Status: implementation in progress; no current service or performance acceptance.

The current candidate differs from the prior sealed core in seven existing files
and two additions; 3,858 core inputs are unchanged. A new monolithic gzip archive
would repeat the unchanged inputs and exceed the remaining evidence budget. The
owning problem is source-evidence storage, not language execution or benchmark
semantics.

Placement: development verification tooling, outside the language core and
standard library. The backend/automation benefit is reproducible qualification
without copying unchanged inputs for every producer. Explicit byte ownership,
bounded decoding, durable decoder snapshots and negative tests make the evidence
understandable and repairable by agents. Complexity is one archive verifier and
an existing standard codec; application behavior and runtime tier policy do not
change.

Use an explicit immutable base archive plus authenticated overlays. A capsule
contains the complete current absolute-path/SHA-256 inventory, the exact base
archive and inventory references, and exactly the changed/added byte payloads.
Small overlays use gzip. Large changed files can use Zstandard reference
compression against the matching authenticated base member. The official
[patching design](https://github.com/facebook/zstd/wiki/Zstandard-as-a-patching-engine)
and [stable dictionary APIs](https://github.com/facebook/zstd/blob/v1.5.7/lib/zstd.h)
provide the codec; this does not introduce a VJ execution selector.

## Boundaries and invariants

- The base is a byte dependency, never correctness admission for its producer.
  The reconstructed current producer, stdlib package/interface and all other
  current inputs must each match their current declared digest.
- Validate the entire base archive, every member and its exact inventory before
  using any retained member as a dictionary. Reject duplicates, non-regular
  members, noncanonical paths, bad checksums, missing members and substitutions.
- Overlay names must equal the complete current/base digest difference. The full
  current inventory is required; unchanged inputs cannot disappear implicitly.
- Bound JSON, compressed payloads, entry counts, individual expanded members and
  total expanded bytes. Reject extra codec frames and unexpected decoded sizes.
- Read and validate actual retained bytes, not only an encoder's in-memory input.
  Detect file-generation changes during reads. Corruption or unavailable base or
  codec fails closed; never accept a summary in place of reconstructed bytes.
- Capsule payloads and controls are durable evidence in their acquisition owner.
  Any optional full materialization is a separately budgeted disposable view of
  those authenticated bytes, not the sole evidence copy. No source, Git data,
  runtime, architecture environment or existing archive is modified.

The host encoder and native Linux ARM decoder may use different installed codec
versions only after actual cross-environment full-byte reconstruction succeeds.
This proves byte portability, not VJ performance or cross-ISA qualification.

## Migration and acceptance

First implement and test the standalone capsule owner and its negative controls.
Acquire the real current core as a capsule, fully reconstruct and verify every
current identity, then repeat decoding on native Linux ARM. Only after that may
the maintained service archive producer and evidence readers adopt the capsule
contract. Existing gzip records remain immutable historical evidence. The
current gate's source/package/producer checks must remain equally strict; no new
Node performance acquisition precedes the complete current correctness gate.

## Service archive adoption

The service collector may reference the verified program-input capsule instead
of copying another full archive. Its `input-archive.json` v2 record must retain
the exact capsule byte reference and all acquisition-only source overlays. The
three historical acquisition owners remain excluded only from program identity,
as in the existing evidence contract; their bytes remain acquired and retained.

One evidence-reader function resolves either a historical full gzip reference or
the v2 capsule record. The capsule path validates the complete current program
inventory, every base/payload byte and all acquisition overlays, then registers
every external dependency with the existing publication-time drift checks.
Reject ambiguous ownership (both a full gzip and a capsule declaration), unknown
schemas, mismatched producers/sources, missing overlays and escaping paths.
Retained source references must continue binding the same current producer,
source inventory and service acquisition. Application commands, response/trace
checks, side effects and retirement requirements are unchanged.
