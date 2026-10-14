# Persistent Native Package Boundary

## Problem

The checked VJ package already removes source parsing, semantic analysis, and
checked-program lowering from ordinary artifact startup. Before this design,
ordinary and AOT packages still paid a process-local native-code admission
cost: `ComponentBaselineCode::compile` emits
AArch64 code with asmjit and allocates a process-local executable mapping during
admission. The mapping contains process addresses and cannot be copied into an
artifact safely.

Persisting those bytes without changing their ownership model would be a
relocation bug. A raw function pointer, helper callback, operation descriptor,
or unwind registration address is valid only in the process that created it.

## Design decision

The artifact will contain a **relocatable native image**, not a raw executable
mapping. The image is an authenticated section of the checked package with:

1. target identity: architecture, ABI, pointer width, byte order, and emitter
   format version;
2. one immutable code byte range per admitted function;
3. function ranges and unwind instructions expressed relative to image offset;
4. relocation records that name stable package data or runtime helper slots;
5. the checked-program identity and emitter fingerprint used to produce it;
6. a digest over the complete package, including the native section.

At startup the loader validates the target identity, package identity, bounds,
relocation kinds, and code-range alignment before it allocates executable
memory. It then copies the image into a fresh `DirectCodeMemory` allocation,
applies only the declared relocations, registers unwind metadata, and publishes
one immutable code owner. The checked program remains the source of truth for
all frame layouts and operation plans.

## Relocation rules

The emitter must not persist process addresses. Each embedded address is
replaced by a typed relocation:

- operation and transfer descriptors resolve through the loaded checked
  program and a bounded function/instruction index;
- runtime helper calls resolve through a fixed native ABI table owned by the
  process;
- relative branches and local jump tables remain image-relative and need no
  process relocation;
- unknown, external, or writable targets are rejected during image creation;
- relocation writes are performed before publication while the mapping is
  writable, then the mapping is made executable according to the platform
  policy.

The image is immutable after publication. A relocation cannot point into a
temporary compiler object, a mutable vector whose address can change, a frame
activation, or another package.

## Ownership and failure model

- The package owns serialized bytes and their authentication metadata.
- The loaded code owner owns executable memory, relocation results, unwind
  registration, and the package reference that keeps descriptor storage alive.
- An activation borrows the code owner for its call and never owns code or
  descriptors.
- Any validation, allocation, relocation, or unwind-registration failure
  rejects the image and falls back to the checked typed-slot/native-baseline
  path. It must not execute partially relocated code.
- Code-owner destruction deregisters unwind metadata before releasing the
  executable mapping.

## Migration order

1. Add a versioned native-image section and decoder limits without changing the
   existing checked sections.
2. **Implemented:** the direct-code owner now exposes byte-oriented
   `admit_serialized` admission. It validates relative function ranges, applies
   fixed-width AArch64 pointer patches while the mapping is writable, registers
   unwind metadata, and publishes entries only after the mapping is executable.
3. **Implemented:** the emitter records typed operation, operation-batch, and
   CFG-transfer relocation sites. Pointer materialization uses fixed-width
   four-instruction sequences so the loader can patch it without asmjit.
4. **Implemented:** `vj build --emit program` and
   `vj build --aot --emit program` emit the native image in artifact version
   12; the existing artifact digest authenticates the image.
5. **Implemented:** ordinary `vj run <artifact>` validates the image, resolves
   semantic indexes against the loaded checked program, applies relocations,
   and publishes the image as the native baseline without invoking asmjit.
   AOT publishes the same owner as the optimized tier. Incompatible images
   fall back to checked native compilation after rejecting the image.
6. Preserve lazy promotion for optional JIT and trace tiers; package reuse and
   tier policy remain separate contracts.

## Acceptance

The implementation is complete only when:

- an AOT artifact contains a non-empty native image and no process address;
- a fresh process loads it without invoking asmjit emission;
- traces show image validation, relocation, and optimized-tier publication;
- an ordinary non-AOT package loads the same image as its baseline tier without
  invoking asmjit emission;
- corrupted bytes, mismatched targets, package identities, and emitter versions
  are rejected before execution;
- the existing HTTP and VJ Blog correctness gates still pass;
- source-cold, checked-artifact, AOT, and steady-state measurements remain
  separate and reproducible.

The persistent-image checks are covered by
`docs/plan/evidence/2026-10-12-persistent-native-image/`. The broader VJ goal
remains open because language, platform, and long-run product acceptance are
larger than this AOT boundary.
