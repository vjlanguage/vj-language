# VJ startup-image size and mapping policy

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

This contract applies to both linked v3 `.vjimg` files and prepared v3
`.vjimg` files. `VJ_STARTUP_IMAGE_MAX_SIZE` is a hard 512 MiB limit on the
complete on-disk image, including its fixed header. The payload budget is the
remaining bytes after that format's header; header size is never added after a
payload has been accepted.

Writers must reject an image whose bytecode plus state plus header exceeds the
budget before opening the output file. Readers must reject a file larger than
the budget before allocating a vector or calling `mmap`, and must validate the
declared section sizes against both the actual file length and the remaining
budget before deserialization. Size arithmetic is checked without unsigned
wraparound.

On Unix hosts, linked v3 images use a read-only, private file mapping
(`PROT_READ | MAP_PRIVATE`). The descriptor is closed immediately after the
mapping is created. Header, target, checksum, size, and payload validation runs
against the mapping before the canonical deserializer receives the payload.
The deserialized module owns the backing mapping until module destruction;
rejected images are unmapped immediately. The mapping is never writable or
executable, and no process-local VM, GC, file descriptor, socket, mutex,
thread, or request state is represented by it.

Prepared v3 images are intentionally read through a read-only file mapping;
their state section is copied into fresh process-owned memory before restore.
They obey the same total-file budget and checksum boundary; legacy prepared v2
images remain accepted through the compatibility reader.

The adjacent `vj run <source>` selector has an additional trusted-local-cache
mode after it has validated the current source graph, compiler identity, target,
manifest identity, image header, and bytecode structure. That mode retains the
read-only mapping and all bounds/structure checks but skips the second full
payload CRC scan at process start. Direct public image reads and explicit image
paths remain strict and perform the complete payload checksum. The trusted
mode is an artifact-publication boundary, not a general-purpose image
validation API; callers must not use it for unverified external files.

The focused gate
`scripts/checks/stages/check_vj_startup_image_size_policy.py` proves valid linked VM startup, valid prepared
restore, source/native semantic control, and sparse oversized-image rejection
without entering VM creation or dependency execution.
