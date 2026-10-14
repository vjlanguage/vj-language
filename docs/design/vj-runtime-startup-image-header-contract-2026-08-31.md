# VJ linked startup-image header contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** v3 header implemented and authenticated — 2026-08-31

The linked startup-image format is a distinct `VJIM` container. Its fixed
104-byte little-endian header is serialized explicitly; host struct padding is
never part of the wire format.

| Offset | Size | Field | Rule |
|---:|---:|---|---|
| 0 | 4 | magic | `0x564A494D` (`VJIM`) |
| 4 | 2 | version | `3`; unknown versions fail closed |
| 6 | 2 | header size | `104` |
| 8 | 1 | endian | `1`, canonical little-endian |
| 9 | 1 | word size | current host pointer width |
| 10 | 2 | reserved | zero |
| 12 | 4 | runtime ABI | exact runtime ABI `1` |
| 16 | 4 | stdlib ABI | exact stdlib ABI `1` |
| 20 | 8 | capability mask | zero for linked bytecode images; prepared capabilities are a separate format |
| 28 | 2 | target length | length of the target triple |
| 30 | 2 | module count | non-zero linked module/initializer count |
| 32 | 32 | target triple | target-qualified VJ build triple |
| 64 | 16 | module fingerprint | deterministic fingerprint of the linked payload |
| 80 | 8 | payload size | exact bytes after the header, bounded by the image limit |
| 88 | 4 | payload CRC32 | checksum of the linked bytecode payload |
| 92 | 4 | header CRC32 | checksum of the header with this field zeroed |
| 96 | 4 | flags | linked-bytecode capability only |
| 100 | 4 | reserved | zero |

The v3 reader validates every identity field, the payload size, module
fingerprint, payload checksum, and header checksum before passing bytes to the
canonical bytecode deserializer. It does not compile source or accept a
prepared-state payload. Prepared startup images are explicit v3 containers
with one CRC over the contiguous bytecode-plus-state payload and target
identity. The reader retains v2 prepared-image compatibility and does not parse
prepared state as a linked v3 image.

The positive and negative evidence is in
`scripts/checks/product/check_vj_startup_image_contract.py` and
`scripts/checks/stages/check_vj_startup_image_header_fields.py`: a valid image
runs in a clean `vj-server` process, while mutations of all nine identity or
checksum cases fail before VM creation. Native executable parity is tracked by
the separate artifact-class gate because native binaries do not consume this
VM image header.

The normal adjacent-source selector may use the trusted local artifact reader
only after the sidecar source/dependency graph and compiler identity have been
authenticated. This skips a redundant full payload scan while retaining header,
size, bytecode-structure, function-contract, and lazy-body checks. Explicit
image execution continues to use the strict payload-checking reader, so the
public image contract and its corruption tests remain fail-closed.

## Embedded startup execution index

Prepared bytecode payloads append a versioned `VJXI` section after the artifact
manifest and before the optional native-tier input and call-type graph sections.
Its layout is:

| Field | Size | Rule |
|---|---:|---|
| marker | 4 | `0x564A5849` (`VJXI`) |
| section size | 4 | exact size of the following index section |
| index version | 4 | `1` |
| function count | 4 | exact bytecode function-table count |
| function record | 16 each | serialized offset, body size, eager flag, reserved zero |

The deserializer validates the section size, function count, ranges, eager
flags, and reserved field against the authenticated function table. Mapped
images retain the section as a borrowed read-only view; owned deserializations
copy it into module-owned storage. Startup selection and lazy-body admission
consume this fixed-width index without allocating or scanning the textual
manifest.

The textual `startup-index` manifest remains diagnostic metadata and is the
compatibility path for artifacts produced before `VJXI`. A present but malformed
`VJXI` section is rejected; it never silently falls back to text.
